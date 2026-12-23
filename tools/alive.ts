// Is the world alive, and does it hold together while you watch? A picture cannot tell: this watches every frame for some seconds and measures the motion.
//
//   npm run alive -- <session> [--seconds 4] [--moves "<moves>"] [--name n]
//
// <session> is a seat from `npm run human`: the game is brought to where that session stands (replayed, unseen), then watched. With no moves the body
// keeps still, so whatever changes on screen is the world moving. With --moves (the same words as npm run human) it is watched while it moves. Then
// the same moves are played twice: once as a player gets it, in real time, and once with every frame drawn as it should be (nothing still loading,
// everything in full detail). The two games are the same game; where the two pictures differ, the player is being shown a stand-in. Nothing is added
// to the session.
//
// Standing still, it measures:
//   movingShare   how much of the view moves at all. Outdoors something always does: leaves, grass, water, insects, light through the canopy.
//   toneShare     how much of each moving part's motion sits at one single rate. Wind is gusty and broadband; a sine wave in a shader is one pitch.
//   rateSpread    how different the main rates of the parts are. One shared rate everywhere is a machine.
//   unisonFar     how alike far-apart parts move. Real gusts travel: near things move together, far things do not.
//   pops          a part of the picture that jumps in a single frame and stays changed, with nothing moving there before or after: something appeared,
//                 vanished or swapped its level of detail.
// Moving, it measures:
//   offShare      how much of the view is not what it should be (mean and worst frame): late loading and distant stand-ins.
//   pops          a part where that difference jumps in a single frame: the stand-in was swapped for the real thing (or back) in front of the player.
//                 A jump where the ideal picture jumps too is not counted: something passed in front there, or came out from behind, and where the stand-in
//                 behind it differs steadily from the real thing the difference jumps with it. (A swap at that very place and frame is missed.)
// The warning levels in notes() are chosen here, not measured from nature. To judge a number, film the real thing and measure it the same way.
import fs from 'node:fs';
import path from 'node:path';
import { root } from './driver.ts';
import { fft } from './hear.ts';
import { arrive, compile, seatDir, type Events, type Session } from './human.ts';
import { blank, box, crop, enlarge, label, luma, paste, readRaw, writePng, type Pic } from './pictures.ts';

export interface Pop { second: number; x: number; y: number; w: number; h: number; jump: number; frame: number }
export interface Alive {
  seconds: number; still: boolean; movingShare: number; movingTop: number; movingMiddle: number; movingBottom: number;
  toneShare: number; rateHz: number; rateSpread: number; unisonNear: number; unisonFar: number; offShare: number; offWorst: number; offWorstFrame: number; pops: Pop[];
    notes: string[];
}
const B = 5;   // a part is 5 by 5 points of the shrunk picture
const round = (v: number, n = 2) => +v.toFixed(n);

/** frames: brightness (0 to 255) of every point of every frame, all w by h; scale: how many screen points one of them covers */
export function measure(frames: Float32Array[], w: number, h: number, scale: number, map?: Float32Array, truth?: Float32Array[]): Alive {
  const bw = Math.floor(w / B), bh = Math.floor(h / B), nb = bw * bh, n = frames.length, still = !truth;
  const parts = (fs_: Float32Array[]) => { const s = Array.from({ length: nb }, () => new Float32Array(n));
    fs_.forEach((f, t) => { for (let by = 0; by < bh; by++) for (let bx = 0; bx < bw; bx++) { let a = 0;
      for (let y = 0; y < B; y++) for (let x = 0; x < B; x++) a += f[(by * B + y) * w + bx * B + x]; s[by * bw + bx][t] = a / (B * B); } }); return s; };
  const s = parts(frames); let offShare = 0, offWorst = 0, offWorstFrame = 0, ideal: Float32Array[] | undefined;
  if (truth) { const tr = parts(truth); ideal = tr;   // from here on a part's number is how far it is from what it should be
    for (let t = 0; t < n; t++) { let off = 0; for (let b = 0; b < nb; b++) { s[b][t] = Math.abs(s[b][t] - tr[b][t]); if (s[b][t] > 12) off++; }
      offShare += off / nb / n; if (off / nb > offWorst) { offWorst = off / nb; offWorstFrame = t; } if (map && t === 0) map.fill(0); }
    if (map) for (let b = 0; b < nb; b++) map[b] = s[b][offWorstFrame] / 12; }
  // pops: a jump far above how that part usually changes from frame to frame, and which lasts
  const pops: Pop[] = [], med = (v: number[]) => v.sort((a, b) => a - b)[v.length >> 1], avg = (v: Float32Array, a: number, b: number) => { let x = 0; for (let i = a; i < b;
    i++) x += v[i]; return x / (b - a); };
  for (let t = 5; t < n - 4; t++) {
    const hit = new Uint8Array(nb), size = new Float32Array(nb);
    for (let b = 0; b < nb; b++) { const v = s[b], jump = Math.abs(v[t] - v[t - 1]); if (jump < 10) continue;
      if (ideal && Math.abs(ideal[b][t] - ideal[b][t - 1]) > 0.5 * jump) continue;   // the ideal picture jumped here too: no swap, something passed by
      const near: number[] = []; for (let i = Math.max(1, t - 6); i <= Math.min(n - 1, t + 6); i++) if (i !== t) near.push(Math.abs(v[i] - v[i - 1]));
      if (jump > 6 * (med(near) + 0.5) && Math.abs(avg(v, t, t + 4) - avg(v, t - 4, t)) > 0.6 * jump) { hit[b] = 1; size[b] = jump; } }
    for (let b = 0; b < nb; b++) { if (hit[b] !== 1) continue;   // join the parts that touch into one pop
      let x0 = bw, x1 = 0, y0 = bh, y1 = 0, count = 0, big = 0; const todo = [b]; hit[b] = 2;
      while (todo.length) { const c = todo.pop()!, cx = c % bw, cy = (c / bw) | 0; count++; big = Math.max(big, size[c]);
        x0 = Math.min(x0, cx); x1 = Math.max(x1, cx); y0 = Math.min(y0, cy); y1 = Math.max(y1, cy);
        for (let dy = -1; dy <= 1; dy++) for (let dx = -1; dx <= 1; dx++) { const nx = cx + dx, ny = cy + dy, q = ny * bw + nx;
          if (nx >= 0 && ny >= 0 && nx < bw && ny < bh && hit[q] === 1) { hit[q] = 2; todo.push(q); } } }
      let quiet = 0; if (still) for (let i = t - 3; i <= t + 3; i++) { if (i === t || i < 1 || i >= n) continue; let d = 0, k = 0;   // was anything moving there?
        for (let y = Math.max(0, y0 - 1); y <= Math.min(bh - 1, y1 + 1); y++) for (let x = Math.max(0, x0 - 1); x <= Math.min(bw - 1, x1 + 1);
          x++) { d += Math.abs(s[y * bw + x][i] - s[y * bw + x][i - 1]); k++; }
        quiet = Math.max(quiet, d / k); }
      if (count >= 2 && quiet < 0.12 * big) pops.push({ second: round(t / 60), x: x0 * B * scale, y: y0 * B * scale, w: (x1 - x0 + 1) * B * scale, h: (y1 - y0 + 1) * B * scale,
        jump: round(big, 0), frame: t }); }
  }
  const out: Alive = { seconds: round(n / 60), still, movingShare: 0, movingTop: 0, movingMiddle: 0, movingBottom: 0, toneShare: 0, rateHz: 0, rateSpread: 0, unisonNear: 0,
    unisonFar: 0,
    offShare: round(offShare, 3), offWorst: round(offWorst, 3), offWorstFrame, pops, notes: [] };
  if (still) {
    // take the mean and any steady drift (the sun moving, a cloud's shadow) out of each part, so what is left is motion
    const moving: number[] = [], third = [0, 0, 0], rates: number[] = []; let size = 1; while (size < n) size *= 2; let tone = 0;
    for (let b = 0; b < nb; b++) { const v = s[b]; let mx = 0, my = 0, sxy = 0, sxx = 0;
      for (let t = 0; t < n; t++) { mx += t; my += v[t]; } mx /= n; my /= n;
      for (let t = 0; t < n; t++) { sxy += (t - mx) * (v[t] - my); sxx += (t - mx) * (t - mx); }
      let dev = 0; for (let t = 0; t < n; t++) { v[t] -= my + sxy / sxx * (t - mx); dev += v[t] * v[t]; } dev = Math.sqrt(dev / n);
      if (map) map[b] = dev;
      if (dev < 1.2) continue;
      moving.push(b); third[Math.min(2, (((b / bw) | 0) * 3 / bh) | 0)]++;
      const re = new Float32Array(size), im = new Float32Array(size); for (let t = 0; t < n; t++) re[t] = v[t] * (0.5 - 0.5 * Math.cos(2 * Math.PI * t / (n - 1)));
      fft(re, im); let all = 0, top = 0, at = 2; const p = (k: number) => re[k] * re[k] + im[k] * im[k];
      for (let k = 2; k < size / 2; k++) { all += p(k); if (p(k) > top) { top = p(k); at = k; } }
      let peak = 0; for (let k = Math.max(2, at - 2); k <= Math.min(size / 2 - 1, at + 2); k++) peak += p(k);   // a windowed pure tone spreads over these bins
      tone += peak / (all + 1e-9); rates.push(at * 60 / size);
    }
    out.movingShare = round(moving.length / nb, 3); const per = nb / 3;
    out.movingTop = round(third[0] / per, 3); out.movingMiddle = round(third[1] / per, 3); out.movingBottom = round(third[2] / per, 3);
    if (moving.length >= 20) {
      out.toneShare = round(tone / moving.length); rates.sort((a, b) => a - b); const q = (f: number) => rates[Math.floor(f * (rates.length - 1))];
      out.rateHz = round(q(0.5)); out.rateSpread = round((q(0.9) - q(0.1)) / (q(0.5) + 1e-9));
      let seed = 12345, near = 0, nn = 0, far = 0, nf = 0; const dice = () => (seed = (seed * 1103515245 + 12345) & 0x7fffffff) / 0x7fffffff;
      const alike = (a: Float32Array, b: Float32Array) => { let ab = 0, aa = 0, bb = 0; for (let t = 0; t < n; t++) { ab += a[t] * b[t]; aa += a[t] * a[t]; bb += b[t] * b[t];
        } return ab / Math.sqrt(aa * bb + 1e-9); };
      for (let i = 0; i < 4000 && (nn < 400 || nf < 400); i++) { const a = moving[(dice() * moving.length) | 0], b = moving[(dice() * moving.length) | 0];
        const d = Math.hypot(a % bw - b % bw, ((a / bw) | 0) - ((b / bw) | 0)); if (a === b) continue;
        if (d <= 2 && nn < 400) { near += alike(s[a], s[b]); nn++; } else if (d >= bw / 4 && nf < 400) { far += Math.abs(alike(s[a], s[b])); nf++; } }
      out.unisonNear = round(nn ? near / nn : 0); out.unisonFar = round(nf ? far / nf : 0);
    }
    if (out.movingShare < 0.02) out.notes.push(`almost nothing moves (${(out.movingShare * 100).toFixed(1)}% of the view): a photograph, not a place`);
    if (moving.length >= 20 && out.toneShare > 0.6)
      out.notes.push(`what moves keeps one beat (${Math.round(out.toneShare * 100)}% of each part's motion at one rate, about ${out.rateHz} Hz): a sine wave, not wind`);
    if (moving.length >= 20 && out.rateSpread < 0.3)
      out.notes.push(`every part moves at the same rate (spread ${out.rateSpread}): big and small things should swing at different rates`);
    if (moving.length >= 20 && out.unisonFar > 0.5)
      out.notes.push(`far-apart parts move as one (${out.unisonFar} alike): the whole world sways together; real gusts travel and arrive at different times`);
  }
  if (truth && out.offShare > 0.02)
    out.notes.push(`${(out.offShare * 100).toFixed(1)}% of the view is not what it should be (worst ${(out.offWorst * 100).toFixed(1)}% at ${round(offWorstFrame / 60)} s): `
      + 'late loading or far stand-ins');
  if (pops.length)
    out.notes.push(`${pops.length} pop${pops.length > 1 ? 's' : ''}: part of the picture changed in a single frame and stayed changed (first at ${pops[0].second} s)`);
  return out;
}

if (process.argv[1] && path.resolve(process.argv[1]) === import.meta.filename) {
  const args = process.argv.slice(2), opt = (name: string) => { const i = args.indexOf(`--${name}`); return i < 0 ? undefined : args.splice(i, 2)[1]; };
  const seconds = Math.min(8, +(opt('seconds') ?? 4)), glide = opt('glide')?.split(/[\s,]+/).map(Number), moves = glide ? 'glide' : opt('moves'),
    given = opt('name'), [seat] = args;
  const file = seat ? path.join(seatDir(seat), 'session.json') : '';
  if (!seat || !fs.existsSync(file)) { console.log('npm run alive -- <session> [--seconds 4] [--moves "<moves>"] [--glide "x0 z0 x1 z1 seconds [height]"] [--name n]'
    + '     (a session comes from npm run human; a glide needs a lab seat)'); process.exit(2); }
  const s: Session = JSON.parse(fs.readFileSync(file, 'utf8'));
  if (glide && (!s.lab?.length || glide.length < 5 || glide.some(Number.isNaN))) { console.log('a glide is "x0 z0 x1 z1 seconds [height]" and needs a lab seat'); process.exit(2); }
  const name = given ?? `${seat}-${s.turns.length}${moves ? '-moving' : ''}`, dir = path.join(root, 'reports', 'alive');
  fs.mkdirSync(dir, { recursive: true }); const tmp = path.join(dir, `${name}.rgb`), shrink = Math.max(1, Math.round(+s.size.split('x')[0] / 400)), t0 = performance.now();
  const watch = async (ideal: boolean) => {   // play it once and keep every frame; ideal: each frame drawn as it should be, at whatever pace that takes
    const { g, dpr, past, frames } = await arrive(s, tmp), pics: Pic[] = [], states: string[] = [];
    try { const now: Events = new Map(), n = glide ? Math.round(glide[4] * 60) : moves ? compile(moves, frames, now, dpr) : Math.round(seconds * 60), t1 = performance.now();
      if (ideal) g.draw(3);
      if (glide) {   // lab: the eye alone carried along a straight line at a steady speed, so that what changes in the picture is the world arriving and nothing else
        const [x0, z0, x1, z1, , up = 1.2] = glide, yaw = Math.atan2(x0 - x1, z0 - z1) * 180 / Math.PI;
        for (let f = 0; f < n; f++) now.set(frames + f, [`cam ${x0 + (x1 - x0) * f / n} ${-900 - up} ${z0 + (z1 - z0) * f / n} ${yaw} 0 0`]);
        g.hands(`cam ${x0} ${-900 - up} ${z0} ${yaw} 0 0`); await g.step(90); }
        // a second and a half at the start, unwatched: the world there has arrived before the eye sets off
      for (const [f, cmds] of past) if (f >= frames) now.set(f, [...cmds, ...(now.get(f) ?? [])]);
      for (let f = 0; f < n; f++) { for (const c of now.get(frames + f) ?? []) g.hands(c); const st = await g.step(1) as unknown as { fps?: number }; await g.grab(tmp, shrink);
        pics.push(readRaw(tmp));
        states.push(JSON.stringify({ ...st, fps: 0 })); const ahead = (f + 1) * 1000 / 60 - (performance.now() - t1);
          if (!ideal && ahead > 1) await new Promise(r => setTimeout(r, ahead)); }
    } finally { await g.close(); fs.rmSync(tmp, { force: true }); }
    return { pics, states };
  };
  {
    const lum = (ps: Pic[]) => ps.map(p => luma(p).map(v => v * 255)), { pics: seen, states } = await watch(false), ideal = moves ? await watch(true) : undefined;
    if (ideal && ideal.states.some((v, i) => v !== states[i])) {
      console.log('the two runs were not the same game, so their pictures cannot be compared: drawing changed the game. That is a bug to fix first.'); process.exit(1); }
    const { w, h } = seen[0], bw = Math.floor(w / B), bh = Math.floor(h / B), map = new Float32Array(bw * bh), a = measure(lum(seen), w, h, shrink, map, ideal && lum(ideal.pics));
    fs.writeFileSync(path.join(dir, `${name}.json`), JSON.stringify(a, null, 1)); const made: string[] = [];
    if (ideal) {   // the worst frame: what the player got, what it should have been, and where they differ
      const pic = blank(w * 3 + 8, h, 20), heat = blank(w, h); paste(pic, seen[a.offWorstFrame], 0, 0); paste(pic, ideal.pics[a.offWorstFrame], w + 4, 0);
      for (let y = 0; y < bh * B; y++) for (let x = 0; x < bw * B; x++) { const v = Math.min(255, map[((y / B) | 0) * bw + ((x / B) | 0)] * 120), i = (y * w + x) * 3;
        heat.px[i] = v; heat.px[i + 1] = v * 0.5; heat.px[i + 2] = v * 0.2; }
      paste(pic, heat, w * 2 + 8, 0); label(pic, '1', 4, 4); label(pic, '2', w + 8, 4);
          /* 1: what the player got, 2: what it should have been, then where they differ */ writePng(path.join(dir, `${name}-off.png`), pic);
            made.push(path.join(dir, `${name}-off.png`));
    }
    if (!moves) {   // where the motion is: the view, and beside it the same view with each part as bright as it moves
      const pic = blank(w * 2 + 4, h, 20), heat = blank(w, h); paste(pic, seen[0], 0, 0);
      for (let y = 0; y < bh * B; y++) for (let x = 0; x < bw * B; x++) { const v = Math.min(255, map[((y / B) | 0) * bw + ((x / B) | 0)] * 12), i = (y * w + x) * 3;
        heat.px[i] = v; heat.px[i + 1] = v * 0.8; heat.px[i + 2] = v * 0.3; }
      paste(pic, heat, w + 4, 0); writePng(path.join(dir, `${name}-motion.png`), pic); made.push(path.join(dir, `${name}-motion.png`));
    }
    // each pop, with the place marked: the frame before, the frame after and, when moving, what that frame should have been
    a.pops.slice(0, 6).forEach((p, k) => {
      const x = Math.max(0, p.x / shrink - 40), y = Math.max(0, p.y / shrink - 30), cw = Math.min(w - x, p.w / shrink + 80), ch = Math.min(h - y, p.h / shrink + 60);
      const cut = (f: Pic) => { const c = crop(f, x, y, cw, ch); box(c, p.x / shrink - x, p.y / shrink - y, p.w / shrink, p.h / shrink, [255, 60, 60]); return enlarge(c, 3); };
      const before = cut(seen[p.frame - 1]), after = cut(seen[p.frame]), pic = blank(before.w * (ideal ? 3 : 2) + (ideal ? 12 : 6), before.h, 20);
      paste(pic, before, 0, 0); paste(pic, after, before.w + 6, 0); if (ideal) paste(pic, cut(ideal.pics[p.frame]), before.w * 2 + 12, 0);
      label(pic, `${p.second}s`, 4, 4); writePng(path.join(dir, `${name}-pop-${k + 1}.png`), pic); made.push(path.join(dir, `${name}-pop-${k + 1}.png`)); });
    const { pops, notes, ...numbers } = a;
    console.log(`watched ${a.seconds} s ${moves ? 'while moving' : 'standing still'} (${((performance.now() - t0) / 1000).toFixed(1)} s of real time)\n${JSON.stringify(numbers)}`);
    for (const p of pops.slice(0, 12)) console.log(`  pop at ${p.second} s: ${p.w}x${p.h} at ${p.x},${p.y}, jump ${p.jump}`);
    if (ideal) console.log('  the off picture shows the worst frame three times: 1 what the player got, 2 what it should have been, then where they differ');
    for (const m of notes) console.log(`  ! ${m}`); for (const m of made) console.log(`  ${m}`);
  }
}
