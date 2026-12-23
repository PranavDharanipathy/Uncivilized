// Listening. An agent cannot hear, so this measures a recording the way an ear and a sound engineer would judge it, and draws it as a picture to look at.
// It works on any .wav: what the game played (Player.listen / heard), or a recording of the real thing to compare against.
//   npm run hear -- <file.wav> [more.wav ...]                     measure recordings
//   npm run hear -- --scene "start free; set hour 6" [--seconds 12] [--name dawn]     record the game doing that, then measure it
//   npm run hear -- --effect "splash 1.2" [--name splash]          record one effect on its own
import fs from 'node:fs';
import path from 'node:path';
import { Lab, root } from './driver.ts';
import { blank, label, writePng, type Pic } from './pictures.ts';

export interface Sound { rate: number; left: Float32Array; right: Float32Array }
export function readWav(file: string): Sound {
  const b = fs.readFileSync(file); let at = 12, format = 1, channels = 2, rate = 48000, bits = 16;
  while (at + 8 <= b.length) {
    const id = b.toString('latin1', at, at + 4), size = b.readUInt32LE(at + 4), from = at + 8;
    if (id === 'fmt ') { format = b.readUInt16LE(from); channels = b.readUInt16LE(from + 2); rate = b.readUInt32LE(from + 4); bits = b.readUInt16LE(from + 14); }
    if (id === 'data') {
      const bytes = bits / 8, n = Math.floor(Math.min(size, b.length - from) / (bytes * channels)), left = new Float32Array(n), right = new Float32Array(n);
      const one = (o: number) => format === 3 ? (bits === 64 ? b.readDoubleLE(o) : b.readFloatLE(o)) : bits === 8 ? (b[o] - 128) / 128 : bits === 16 ? b.readInt16LE(o) / 32768
        : bits === 24 ? b.readIntLE(o, 3) / 8388608 : b.readInt32LE(o) / 2147483648;
      for (let i = 0; i < n; i++) { left[i] = one(from + i * bytes * channels); right[i] = channels > 1 ? one(from + i * bytes * channels + bytes) : left[i]; }
      return { rate, left, right };
    }
    at = from + size + (size & 1);
  }
  throw new Error(`${file} holds no sound`);
}
/** in place; the length is a power of two */
export function fft(re: Float32Array, im: Float32Array) {
  const n = re.length;
  for (let i = 1, j = 0; i < n; i++) { let bit = n >> 1; for (; j & bit; bit >>= 1) j ^= bit; j ^= bit; if (i < j) { [re[i], re[j]] = [re[j], re[i]];
    [im[i], im[j]] = [im[j], im[i]]; } }
  for (let len = 2; len <= n; len <<= 1) {
    const ang = -2 * Math.PI / len, wr = Math.cos(ang), wi = Math.sin(ang);
    for (let i = 0; i < n; i += len) {
      let cr = 1, ci = 0;
      for (let k = 0; k < len / 2; k++) {
        const a = i + k, b = a + len / 2, xr = re[b] * cr - im[b] * ci, xi = re[b] * ci + im[b] * cr;
        re[b] = re[a] - xr; im[b] = im[a] - xi; re[a] += xr; im[a] += xi; [cr, ci] = [cr * wr - ci * wi, cr * wi + ci * wr];
      }
    }
  }
}
const dB = (power: number) => 10 * Math.log10(Math.max(power, 1e-12));
const mean = (a: ArrayLike<number>) => { let s = 0; for (let i = 0; i < a.length; i++) s += a[i]; return s / Math.max(1, a.length); };
const spread = (a: ArrayLike<number>) => { const m = mean(a); let s = 0; for (let i = 0; i < a.length; i++) s += (a[i] - m) ** 2; return Math.sqrt(s / Math.max(1, a.length)); };
const round = (v: number, d = 2) => +v.toFixed(d);
const WIN = 2048, HOP = 512;
const BANDS: [string, number, number][] = [['sub', 20, 80], ['bass', 80, 250], ['lowMid', 250, 800], ['mid', 800, 2500], ['presence', 2500, 6000], ['air', 6000, 20000]];

/** power in each frequency bin, window after window */
function frames(x: Float32Array): Float32Array[] {
  const hann = Float32Array.from({ length: WIN }, (_, i) => 0.5 - 0.5 * Math.cos(2 * Math.PI * i / WIN)), out: Float32Array[] = [];
  for (let at = 0; at + WIN <= x.length; at += HOP) {
    const re = new Float32Array(WIN), im = new Float32Array(WIN); for (let i = 0; i < WIN; i++) re[i] = x[at + i] * hann[i];
    fft(re, im); const p = new Float32Array(WIN / 2); for (let i = 0; i < WIN / 2; i++) p[i] = (re[i] * re[i] + im[i] * im[i]) / (WIN * WIN / 4 * 0.375);
    out.push(p);
  }
  return out;
}
export interface Heard {
  seconds: number; peakDb: number; loudDb: number; crestDb: number; quietestDb: number; loudestDb: number;
  bandsDb: Record<string, number>; centreHz: number; centreMovesHz: number; noisiness: number; eventsPerSecond: number; eventSpacingSpread: number;
  stereoAlike: number; repeatsAfterS: number; repeatAlike: number; pureToneShare: number; flutterHz: number; flutterSharpness: number; clipped: number;
  notes: string[];
}
/**
 * What an engineer would say about a recording. The notes are the marks of synthetic sound that a listener hears as fake:
 * a loop that comes round again, the same sound in both ears, bare steady tones, a tremolo at one exact rate, events on a metronome, and a level that never moves.
 * The levels at which a note is raised are warning levels chosen here, not measurements of nature: to judge a sound, measure a real recording of the same thing with
 * this tool and compare the two reports.
 */
export function analyse(s: Sound): Heard {
  const n = s.left.length, mono = new Float32Array(n); let peak = 0, sq = 0, lr = 0, ll = 0, rr = 0, clipped = 0;
  for (let i = 0; i < n; i++) {
    const l = s.left[i], r = s.right[i]; mono[i] = (l + r) / 2; peak = Math.max(peak, Math.abs(l), Math.abs(r)); sq += (l * l + r * r) / 2; lr += l * r; ll += l * l; rr += r * r;
    if (Math.abs(l) > 0.999 || Math.abs(r) > 0.999) clipped++;
  }
  const F = frames(mono), hz = s.rate / WIN, level = F.map(p => { let e = 0; for (const v of p) e += v; return dB(e); });
  const loud = dB(sq / Math.max(1, n)), sorted = [...level].sort((a, b) => a - b), pick = (q: number) => sorted[Math.min(sorted.length - 1, Math.floor(q * sorted.length))] ?? -120;
  const bandsDb: Record<string, number> = {}; for (const [name, lo, hi] of BANDS) { let e = 0; for (const p of F) for (let i = Math.ceil(lo / hz); i < hi / hz && i < p.length;
    i++) e += p[i];
    bandsDb[name] = round(dB(e / Math.max(1, F.length)), 1); }
  const centre: number[] = [], flat: number[] = [], flux: number[] = []; let pure = 0, heardFrames = 0;
  F.forEach((p, f) => {
    let e = 0, ef = 0, logs = 0, top = 0, rise = 0; const from = Math.ceil(60 / hz);
    for (let i = from; i < p.length; i++) { e += p[i]; ef += p[i] * i * hz; logs += Math.log(p[i] + 1e-14); top = Math.max(top, p[i]);
      if (f) rise += Math.max(0, Math.sqrt(p[i]) - Math.sqrt(F[f - 1][i])); }
    flux.push(rise); if (dB(e) < -70) return;
    heardFrames++; centre.push(ef / e); flat.push(Math.exp(logs / (p.length - from)) / (e / (p.length - from)));
    let lobe = 0; const at = p.indexOf(top); for (let i = Math.max(from, at - 2); i <= at + 2 && i < p.length; i++) lobe += p[i];   // one tone fills a five-bin lobe
    if (lobe > 0.7 * e) pure++;
  });
  // events: moments where the sound suddenly gains energy, well above the usual rise
  const usual = [...flux].sort((a, b) => a - b)[flux.length >> 1] ?? 0; const when: number[] = [];
  for (let f = 2; f < flux.length - 2; f++) if (flux[f] > usual * 4 + 1e-4 && flux[f] >= flux[f - 1] && flux[f] > flux[f + 1] && flux[f] >= flux[f - 2] && flux[f] > flux[f + 2])
    when.push(f);
  const events = when.length, gaps = when.slice(1).map((f, i) => f - when[i]), eventSpacingSpread = gaps.length > 4 ? spread(gaps) / mean(gaps) : 1;
  // a loop: the very same waveform coming round again. Looked for on the sound slowed to 6 kHz, between a quarter of a second and five seconds.
  const step = Math.max(1, Math.round(s.rate / 6000)), slow = new Float32Array(Math.floor(n / step));
  for (let i = 0; i < slow.length; i++) { let a = 0; for (let k = 0; k < step; k++) a += mono[i * step + k]; slow[i] = a / step; }
  let repeatAlike = 0, repeatsAfterS = 0; const r6 = s.rate / step, size = 1 << Math.ceil(Math.log2(Math.max(2, slow.length * 2))), ar = new Float32Array(size),
    ai = new Float32Array(size);
  ar.set(slow); fft(ar, ai); for (let i = 0; i < size; i++) { ar[i] = ar[i] * ar[i] + ai[i] * ai[i]; ai[i] = 0; } fft(ar, ai);   // how alike it is to itself at every delay at once
  for (let lag = Math.round(0.25 * r6); lag < Math.min(5 * r6, slow.length / 2); lag++) {
    const a = ar[lag] / (ar[0] + 1e-20) * slow.length / (slow.length - lag); if (a > repeatAlike) { repeatAlike = a; repeatsAfterS = lag / r6; }
  }
  // flutter: how the loudness of the top of the spectrum (insects, leaves, rain) wobbles, and whether it wobbles at one exact rate
  const env = F.map(p => { let e = 0; for (let i = Math.ceil(2500 / hz); i < p.length; i++) e += p[i]; return Math.sqrt(e);
    }), M = 1 << Math.floor(Math.log2(Math.max(2, env.length)));
  let flutterHz = 0, flutterSharpness = 0;
  if (M >= 64) {
    const m = mean(env.slice(0, M)), re = Float32Array.from(env.slice(0, M), v => v - m), im = new Float32Array(M); fft(re, im);
    const mag = Array.from({ length: M / 2 }, (_, i) => Math.hypot(re[i], im[i])), eHz = s.rate / HOP / M, from = Math.ceil(3 / eHz), rest = mag.slice(from);
    const top = Math.max(...rest), mid = [...rest].sort((a, b) => a - b)[rest.length >> 1] || 1e-9;
    flutterHz = (rest.indexOf(top) + from) * eHz; flutterSharpness = top / mid;
  }
  const o: Heard = {
    seconds: round(n / s.rate), peakDb: round(dB(peak * peak), 1), loudDb: round(loud, 1), crestDb: round(dB(peak * peak) - loud, 1), quietestDb: round(pick(0.1), 1),
    loudestDb: round(pick(0.95), 1), bandsDb, centreHz: Math.round(mean(centre)), centreMovesHz: Math.round(spread(centre)), noisiness: round(mean(flat), 3),
    eventsPerSecond: round(events / Math.max(0.01, n / s.rate)), eventSpacingSpread: round(eventSpacingSpread), stereoAlike: round(lr / Math.sqrt(ll * rr + 1e-20)),
      repeatsAfterS: round(repeatsAfterS, 3),
    repeatAlike: round(repeatAlike), pureToneShare: round(pure / Math.max(1, heardFrames)), flutterHz: round(flutterHz, 1), flutterSharpness: round(flutterSharpness, 1),
    clipped, notes: [],
  };
  if (o.loudDb < -70) o.notes.push('silence: nothing was playing');
  if (o.repeatAlike > 0.3)
    o.notes.push(`repeats itself every ${o.repeatsAfterS} s (${o.repeatAlike} alike): a short loop, heard as a pattern; real ambience never comes round again`);
  if (o.stereoAlike > 0.95 && o.loudDb > -70)
    o.notes.push(`both ears hear the same thing (${o.stereoAlike} alike): there is no space in it; two ears a head apart never hear the same wave`);
  if (o.pureToneShare > 0.25)
    o.notes.push(`${Math.round(o.pureToneShare * 100)}% of it is one bare tone at a time: animal and wood sounds have harmonics, noise and a moving pitch`);
  if (o.flutterSharpness > 12)
    o.notes.push(`the high end throbs at exactly ${o.flutterHz} Hz (${o.flutterSharpness}x above the rest): a tremolo on a machine, not a chorus of insects`);
  if (o.eventSpacingSpread < 0.08)
    o.notes.push(`its ${events} events come evenly spaced (spread ${o.eventSpacingSpread}): a metronome; steps, drips and calls are never that regular`);
  if (o.loudestDb - o.quietestDb < 3 && o.seconds > 4 && o.loudDb > -70)
    o.notes.push(`the level moves only ${round(o.loudestDb - o.quietestDb, 1)} dB: a held drone; wind, water and insects swell and fade`);
  if (o.clipped > 4) o.notes.push(`${o.clipped} samples hit full scale: it clips`);
  return o;
}
/** time runs left to right, pitch upwards from 40 Hz to 20 kHz an octave at a time, brightness is loudness over a 80 dB range */
export function picture(s: Sound, file: string) {
  const mono = Float32Array.from(s.left, (v, i) => (v + s.right[i]) / 2), F = frames(mono), H = 360, W = Math.min(1500, Math.max(200, F.length)), hz = s.rate / WIN,
    p: Pic = blank(W + 56, H + 14);
  const ramp = (t: number): [number, number, number] => [255 * Math.min(1, t * 2.2), 255 * Math.max(0, Math.min(1, t * 2 - 0.7)), 255 * Math.max(0, Math.min(1,
    t < 0.4 ? t * 1.6 : t * 3 - 2))];
  for (let x = 0; x < W; x++) {
    const a = Math.floor(x * F.length / W), b = Math.max(a + 1, Math.floor((x + 1) * F.length / W));
    for (let y = 0; y < H; y++) {
      const lo = 40 * (500 ** ((H - 1 - y) / H)), hi = 40 * (500 ** ((H - y) / H)); let e = 0, c = 0;
      for (let f = a; f < b && f < F.length; f++) for (let i = Math.max(1, Math.floor(lo / hz)); i <= Math.min(WIN / 2 - 1, Math.max(Math.floor(lo / hz), Math.ceil(hi / hz) - 1));
        i++) { e += F[f][i]; c++; }
      p.px.set(ramp(Math.max(0, Math.min(1, (dB(e / Math.max(1, c)) + 100) / 80))), ((y + 0) * p.w + x + 56) * 3);
    }
  }
  for (const f of [100, 1000, 10000]) { const y = Math.round(H - 1 - H * Math.log(f / 40) / Math.log(500)); label(p, f >= 1000 ? `${f / 1000}kHz` : `${f}Hz`, 0, y - 4, 1);
    for (let x = 56; x < p.w; x += 6) p.px.set([90, 90, 90], (y * p.w + x) * 3); }
  const secs = mono.length / s.rate, tick = secs > 30 ? 10 : secs > 8 ? 2 : secs > 2 ? 1 : 0.25;
  for (let t = 0; t <= secs; t += tick) label(p, `${round(t)}s`, 56 + Math.min(W - 30, Math.round(t / secs * W)), H + 3, 1);
  writePng(file, p);
}
export function report(file: string, png?: string): Heard {
  const s = readWav(file), h = analyse(s); picture(s, png ?? file.replace(/\.wav$/i, '') + '.png');
  return h;
}

if (process.argv[1] && path.resolve(process.argv[1]) === import.meta.filename) {
  const args = process.argv.slice(2), opt = (name: string) => { const i = args.indexOf(`--${name}`); return i < 0 ? undefined : args.splice(i, 2)[1]; };
  const scene = opt('scene'), effect = opt('effect'), seconds = +(opt('seconds') ?? (effect ? 3 : 12)), name = opt('name') ?? (effect ? effect.split(' ')[0] : 'scene');
  const files = args.filter(a => !a.startsWith('--'));
  if (scene !== undefined || effect !== undefined) {
    const dir = path.join(root, 'reports', 'hear'), wav = path.join(dir, `${name}.wav`); fs.mkdirSync(dir, { recursive: true });
    const g = await Lab.open();
    try {
      for (const c of (scene ?? 'start free').split(';').map(c => c.trim()).filter(Boolean)) { g.send(c); await g.step(2); }
      await g.step(effect ? 30 : 240); g.listen(); await g.step(effect ? 6 : 1);   // let the place load and its sounds start before listening
      if (effect) g.send(`sound ${effect}`);
      await g.step(Math.round(seconds * 60)); await g.heard(wav); files.push(wav);
    } finally { await g.close(); }
  }
  if (!files.length) { console.log('npm run hear -- <file.wav> | --scene "<lab commands; ...>" [--seconds n] [--name n] | --effect "<name> [strength] [material]"');
    process.exit(2); }
  for (const f of files) { const h = report(f); console.log(`${f}\n  picture ${f.replace(/\.wav$/i, '')}.png\n${JSON.stringify(h, null, 1)}`); }
}
