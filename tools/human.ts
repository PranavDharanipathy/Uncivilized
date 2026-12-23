// Playing the way a person does: you get pictures and sound, never the game's numbers, and you answer with hands on keys and mouse over time.
// The game runs with --player, so it takes nothing but what a keyboard and mouse can send. Nothing touches the real keyboard or pointer.
//
//   npm run human -- new <name> [--quality photo|ultra|high|low] [--size 1600x900] [--seed n]     sit down at a fresh game (the title screen)
//   npm run human -- <name> "<moves>" [--fps 6] [--fast]                                      play on, and see and hear what happened
//   npm run human -- <name> --look [x,y,w,h]                                                  look again, or closely at a part (picture pixels, shown at full size)
//   npm run human -- <name> --undo [n]                                                        take back the last n turns
//   npm run human -- new <name> --lab "start free; teleport 400 -999 300 0"                   a LAB seat: put down somewhere by lab powers before the first turn.
//                                                                                             What follows is looking, not playing: say "lab", never "played".
//
// Moves: steps one after another, separated by commas; things done at once in a step are joined by +. A step lasts as long as its longest part.
//   W 1.5            hold W for 1.5 seconds          W down / W up     keep it held across steps and turns
//   tap Space        a quick press                    turn 40 -10 0.5   swing the view 40 degrees right and 10 down over half a second (a hand's motion)
//   wait 1           do nothing                       click 640 420     press the left button there (menus);  point 640 420 only moves the pointer
//   wheel 640 420 -3 roll the wheel
// A session is the list of its turns. Each call replays them from the start in a fresh game (without drawing, at full speed; the game is repeatable), then
// plays the new turn at the speed of real time, drawing every frame. So nothing is left running between turns.
import fs from 'node:fs';
import path from 'node:path';
import { Player, root } from './driver.ts';
import { analyse, picture, readWav } from './hear.ts';
import { crop, enlarge, readRaw, sheet, writePng, type Pic } from './pictures.ts';

export interface Session { quality: 'low' | 'high' | 'ultra' | 'photo'; size: string; seed: number; turns: string[]; lab?: string[] }
export type Events = Map<number, string[]>;
const KEYS = new Set(['W', 'A', 'S', 'D', 'Q', 'E', 'Z', 'C', 'Space', 'Shift', 'F', 'R', 'Escape', 'Enter', 'Up', 'Down', 'Left', 'Right', 'Tab', 'M', 'G', 'X', 'V', 'Ctrl', '1',
  '2', '3']);
const REACTION = 0.2;   // a person cannot answer what they see sooner than this, so no turn is shorter

/** turn one turn's moves into what the hands do on each frame; returns how many frames it lasts */
export function compile(moves: string, from: number, out: Events, dpr = 1): number {
  const put = (frame: number, cmd: string) => { const f = from + frame; out.set(f, [...(out.get(f) ?? []), cmd]); };
  let at = 0;
  for (const step of moves.split(',').map(s => s.trim()).filter(Boolean)) {
    let longest = 0;
    for (const part of step.split('+').map(s => s.trim()).filter(Boolean)) {
      const w = part.split(/\s+/), n = (i: number) => { const v = Number(w[i]); if (!Number.isFinite(v)) throw new Error(`"${part}": expected a number, got ${w[i]}`); return v; };
      let frames = 0;
      if (w[0] === 'wait') frames = Math.round(n(1) * 60);
      else if (w[0] === 'tap') { put(at, `key ${w[1]} 1`); put(at + 5, `key ${w[1]} 0`); frames = 8; }   // a quick press is held about a twelfth of a second
      else if (w[0] === 'turn') {
        frames = Math.max(2, Math.round((w.length > 3 ? n(3) : 0.3) * 60)); const k = Math.PI / 180 / 0.0022, ease = (t: number) => t * t * t * (10 - 15 * t + 6 * t * t);
        for (let f = 0; f < frames; f++) { const d = ease((f + 1) / frames) - ease(f / frames); put(at + f, `mouse ${(n(1) * k * d).toFixed(4)} ${(n(2) * k * d).toFixed(4)}`); }
      } else if (w[0] === 'click') { const x = (n(1) / dpr).toFixed(1), y = (n(2) / dpr).toFixed(1);
        put(at, `pointer move ${x} ${y}`); put(at + 2, `pointer down ${x} ${y}`); put(at + 7, `pointer up ${x} ${y}`); frames = 10;
      } else if (w[0] === 'point') { put(at, `pointer move ${(n(1) / dpr).toFixed(1)} ${(n(2) / dpr).toFixed(1)}`); frames = 2;
      } else if (w[0] === 'wheel') { put(at, `wheel ${(n(1) / dpr).toFixed(1)} ${(n(2) / dpr).toFixed(1)} ${n(3)}`); frames = 2;
      } else if (KEYS.has(w[0])) {
        if (w[1] === 'down' || w[1] === 'up') { put(at, `key ${w[0]} ${+(w[1] === 'down')}`); frames = 1; }
        else { frames = Math.max(2, Math.round(n(1) * 60)); put(at, `key ${w[0]} 1`); put(at + frames, `key ${w[0]} 0`); }
      } else throw new Error(`"${part}" is not a move. Keys: ${[...KEYS].join(' ')}; or tap, turn, wait, click, point, wheel`);
      longest = Math.max(longest, frames);
    }
    at += longest;
  }
  return Math.max(at, Math.round(REACTION * 60));
}
export class Seat extends Player {
  static async sit(s: Session): Promise<Seat> { const g = new Seat({ size: s.size, quality: s.quality, seed: s.seed }, !s.lab?.length); await g.begin();
    for (const c of s.lab ?? []) g.hands(c); if (s.lab?.length) { g.hands('settle'); if (!s.turns.length) g.draw(true); await g.step(1); } return g; }
  hands(line: string) { this.command(line); }
}
export const seatDir = (name: string) => path.join(root, 'reports', 'human', name);
/** without drawing: every frame with something in it, and one step over each gap */
export async function run(g: Seat, ev: Events, from: number, to: number) {
  const marks = [...ev.keys()].filter(f => f >= from && f < to).sort((a, b) => a - b); let at = from;
  for (const f of marks) { if (f > at) await g.step(f - at); for (const c of ev.get(f)!) g.hands(c); at = f; }
  if (to > at) await g.step(to - at);
}
/** sit down where a session left off: a fresh game replays its turns unseen, the world finishes loading, and the last frame is drawn */
export async function arrive(s: Session, tmp: string) {
  const g = await Seat.sit(s), dpr = (await g.grab(tmp, 8)).dpr as number, past: Events = new Map(); let frames = 0;
  for (const t of s.turns) frames += compile(t, frames, past, dpr);
  await run(g, past, 0, Math.max(0, frames - 1)); g.catchup(); g.draw(true);
  if (frames) await run(g, past, frames - 1, frames);
  return { g, dpr, past, frames };
}
const args = process.argv.slice(2), opt = (name: string, takes = true) => { const i = args.indexOf(`--${name}`);
  return i < 0 ? undefined : takes ? args.splice(i, 2)[1] : (args.splice(i, 1), ''); };

if (process.argv[1] && path.resolve(process.argv[1]) === import.meta.filename) {
  const fresh = args[0] === 'new'; if (fresh) args.shift();
  const quality = opt('quality'), size = opt('size'), seed = opt('seed'), lab = opt('lab')?.split(';').map(v => v.trim()).filter(Boolean), fps = +(opt('fps') ?? 6),
    fast = opt('fast', false) !== undefined;
  const look = args.includes('--look') ? (args.splice(args.indexOf('--look'), 1), args.find(a => /^\d+,\d+,\d+,\d+$/.test(a)) ?? '') : undefined;
  const undoAt = args.indexOf('--undo'), undo = undoAt < 0 ? 0 : +(args[undoAt + 1] ?? 1) || 1; if (undoAt >= 0) args.splice(undoAt, 2);
  const [name, moves] = args.filter(a => a !== look);
  if (!name || !/^[\w-]+$/.test(name)) {
    console.log('npm run human -- new <name> | <name> "<moves>" | <name> --look [x,y,w,h] | <name> --undo [n]     (see the top of tools/human.ts)'); process.exit(2); }
  const dir = seatDir(name), file = path.join(dir, 'session.json');
  if (fresh) { fs.rmSync(dir, { recursive: true, force: true }); fs.mkdirSync(dir, { recursive: true });
    fs.writeFileSync(file, JSON.stringify({ quality: quality ?? 'ultra', size: size ?? '1600x900', seed: +(seed ?? 1), turns: [], lab })); }
  if (!fs.existsSync(file)) { console.log(`no session called ${name}: start one with  npm run human -- new ${name}`); process.exit(2); }
  const s: Session = JSON.parse(fs.readFileSync(file, 'utf8'));
  if (undo) s.turns.splice(Math.max(0, s.turns.length - undo));
  if (s.lab?.length) console.log(`LAB seat (put there by: ${s.lab.join('; ')}): this is looking, not playing`);
  const tmp = path.join(dir, 'frame.rgb'), turn = String(s.turns.length + (moves ? 1 : 0)).padStart(3, '0'), { g, dpr, past, frames } = await arrive(s, tmp);
  try {
    if (moves) {
      const now: Events = new Map(), n = compile(moves, frames, now, dpr), every = Math.max(1, Math.round(60 / fps)), shots: Pic[] = [], times: string[] = [];
      for (const [f, cmds] of past) if (f >= frames) now.set(f, [...cmds, ...(now.get(f) ?? [])]);   // a key let go just after the last turn ended
      const shrink = Math.max(1, Math.round(+s.size.split('x')[0] / 400)); g.listen(); const t0 = performance.now();
      for (let f = 0; f < n; f++) {
        for (const c of now.get(frames + f) ?? []) g.hands(c);
        await g.step(1);
        if ((f + 1) % every === 0 || f === n - 1) { await g.grab(tmp, shrink); shots.push(readRaw(tmp)); times.push(`${((f + 1) / 60).toFixed(2)}s`); }
        if (!fast) { const ahead = (f + 1) * 1000 / 60 - (performance.now() - t0); if (ahead > 1) await new Promise(r => setTimeout(r, ahead)); }
      }
      const took = (performance.now() - t0) / 1000, wav = path.join(dir, `${turn}.wav`), heard = await g.heard(wav);
      const keep = shots.length <= 16 ? shots.map((_, i) => i) : Array.from({ length: 16 }, (_, i) => Math.round(i * (shots.length - 1) / 15));
      writePng(path.join(dir, `${turn}-strip.png`), sheet(keep.map(i => shots[i]), 4, keep.map(i => times[i])));
      await g.grab(path.join(dir, `${turn}-last.png`));
      const sound = readWav(wav), h = analyse(sound); picture(sound, path.join(dir, `${turn}-sound.png`));
      s.turns.push(moves); fs.writeFileSync(file, JSON.stringify(s));
      console.log(`turn ${turn}: ${(n / 60).toFixed(2)} s of play${fast ? '' : ` in ${took.toFixed(2)} s of real time`}, after ${(frames / 60).toFixed(1)} s replayed`);
      console.log(`  moving   ${path.join(dir, `${turn}-strip.png`)}   (${keep.length} of ${shots.length} frames, ${fps} a second, time on each)`);
      console.log(`  now      ${path.join(dir, `${turn}-last.png`)}   (full size)`);
      console.log(`  sound    ${wav}   picture ${path.join(dir, `${turn}-sound.png`)}   (${heard.seconds} s)`);
      console.log(`  heard    loudness ${h.loudDb} dB, ${h.eventsPerSecond} events a second, centre ${h.centreHz} Hz`);
      for (const n of h.notes) console.log(`           ${n}`);
    } else {
      if (undo) fs.writeFileSync(file, JSON.stringify(s));
      const png = path.join(dir, `${turn}-look.png`);
      if (look) { await g.grab(tmp, 1); const [x, y, w, h] = look.split(',').map(Number), part = crop(readRaw(tmp), x, y, w, h);
        writePng(png, enlarge(part, Math.max(1, Math.min(4, Math.floor(1500 / Math.max(part.w, part.h)))))); } else await g.grab(png);
      console.log(`${undo ? `took back ${undo}; ` : ''}${s.turns.length} turns, ${(frames / 60).toFixed(1)} s in\n  now      ${png}`);
    }
  } finally { await g.close(); fs.rmSync(tmp, { force: true }); }
}
