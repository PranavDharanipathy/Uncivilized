// Lock-step control of the real game executable over stdin / stdout.
//
//   Player  can only press keys, move the mouse, let time pass and take pictures. The game itself refuses anything else.
//   Lab     can also teleport, set the clock and so on. For experiments only: a lab result is never evidence that the game can be played.
//
// Every command is recorded. tools/verify/judge.ts replays the recording and decides the verdict; tests do not.
import { spawn, type ChildProcessWithoutNullStreams } from 'node:child_process';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';

export type Vec = [number, number, number];
export interface GameEvent { type: string; t: number; n: number; what: string; kind: string }
export interface Control { box: [number, number, number, number]; value: string }
export interface State {
  scroll?: number; scrollMax?: number; thumb?: number[]; list?: [number, number]; controls?: Record<string, Control>;   // settings screen only
  t: number; screen: string; focus: string; mode: string; state: string; missionTime: number; objective: string; step: number;
  objPos?: Vec; nearFood?: Vec; pos: Vec; body: Vec; vel: Vec; camF: Vec; yaw: number; pitch: number; roll: number; upY: number; fov: number;
  move: string; onBranch: boolean; crouched: boolean; low: number;
  onLeaves: boolean; hidden: number; shore: Vec; mainland: Vec; nearBug?: Vec; nearBush?: Vec; inWater: boolean; headDepth: number;
    stamina: number; oxygen: number;
  vineStretch: number; canMount: boolean; tree?: Vec; swingAmp: number; pivot: Vec; grips: (string | null)[]; gripT: number[]; reach: boolean[]; held: (string | null)[];
    itemReach: (string | null)[];
  rings: number; vine: number; gold: number; goldLeft: Vec[]; predators: string[]; time: number; sunElev: number; exposure: number;
  day: number; health: number; food: number; water: number; alive: boolean;
  teleports: number; maxCorr: number; eyePenMax: number; spinPeak: number; steps: number; fps: number; gpu: string;
  fault: string; frames: number; keyEvents: number; mouseEvents: number; blocked: number; playerOnly: boolean; lab: string[];
  sounds: Record<string, number>; events: GameEvent[];
}
/** draw: draw every frame, as a measurement of the drawing needs. Without it the game draws only menus and the frames that are looked at; what it simulates is identical. */
export interface Options { size?: string; seed?: number; fault?: string; log?: (command: string) => void;
  exe?: string; draw?: boolean; quality?: 'low' | 'high' | 'ultra' | 'photo' }

export const root = path.join(import.meta.dirname, '..');
export const gameExe = path.join(root, 'dist', 'UncivilizedGame.exe');
const clampTo = (v: number, m: number) => Math.max(-m, Math.min(m, v));

export class Player {
  #p: ChildProcessWithoutNullStreams;
  #buf = '';
  #waiting: ((line: string) => void)[] = [];
  #lines: string[] = [];
  #log?: (command: string) => void;
  #down = new Set<string>();
  readonly #dir: string;
  s!: State;

  protected constructor(o: Options, playerOnly: boolean) {
    this.#dir = fs.mkdtempSync(path.join(os.tmpdir(), 'monkey-'));
    this.#log = o.log;
    fs.writeFileSync(path.join(this.#dir, 'settings.cfg'), `quality=${o.quality ?? 'low'}\n`);   // a setting any player can choose; low keeps bots fast
    const args = ['--drive', '--size', o.size ?? '800x500', '--seed', String(o.seed ?? 1), '--data', this.#dir];
    if (playerOnly) args.push('--player');
    if (!o.draw) args.push('--undrawn');
    const fault = o.fault ?? process.env.MONKEY_FAULT;
    if (fault) args.push('--fault', fault);
    this.#p = spawn(o.exe ?? gameExe, args);
    this.#p.stdout.on('data', d => {
      this.#buf += d;
      for (let i; (i = this.#buf.indexOf('\n')) >= 0;) {
        const line = this.#buf.slice(0, i); this.#buf = this.#buf.slice(i + 1);
        const w = this.#waiting.shift(); if (w) w(line); else this.#lines.push(line);
      }
    });
    this.#p.on('exit', code => { for (const w of this.#waiting.splice(0)) w(JSON.stringify({ dead: code })); });
  }
  static async open(o: Options = {}): Promise<Player> { const g = new Player(o, true); await g.begin(); return g; }
  protected async begin() { await this.reply(); await this.step(1); }
  protected command(line: string) { this.#log?.(line); this.#p.stdin.write(line + '\n'); }
  protected async reply(): Promise<any> {
    const line = this.#lines.shift() ?? await new Promise<string>(r => this.#waiting.push(r));
    const o = JSON.parse(line);
    if ('dead' in o) throw new Error(`the game exited (code ${o.dead}); log: ${this.#gameLog()}`);
    return o;
  }
  #gameLog() { try { return fs.readFileSync(path.join(this.#dir, 'game.log'), 'utf8'); } catch { return 'none'; } }

  // ---- what a person can do
  async step(frames: number): Promise<State> { this.command(`step ${frames}`); return this.s = await this.reply(); }
  wait(seconds: number) { return this.step(Math.max(1, Math.round(seconds * 60))); }
  key(k: string, down: boolean) {
    if (down === this.#down.has(k)) return;
    if (down) this.#down.add(k); else this.#down.delete(k);
    this.command(`key ${k} ${+down}`);
  }
  /** hold exactly these keys */
  keys(...want: string[]) { for (const k of [...this.#down]) if (!want.includes(k)) this.key(k, false); for (const k of want) this.key(k, true); }
  async tap(k: string, frames = 3) { this.key(k, true); await this.step(frames); this.key(k, false); return this.step(2); }
  mouse(dx: number, dy: number) { this.command(`mouse ${dx.toFixed(4)} ${dy.toFixed(4)}`); }
  /** the menu pointer, in the same units as the boxes in `controls` */
  pointer(what: 'move' | 'down' | 'up', x: number, y: number) { this.command(`pointer ${what} ${x.toFixed(1)} ${y.toFixed(1)}`); }
  wheel(x: number, y: number, notches: number) { this.command(`wheel ${x.toFixed(1)} ${y.toFixed(1)} ${notches}`); }
  /** press at one place, move over there, let go */
  async drag(from: [number, number], to: [number, number], frames = 12) {
    this.pointer('move', ...from); await this.step(1); this.pointer('down', ...from); await this.step(1);
    for (let i = 1; i <= frames; i++) { this.pointer('move', from[0] + (to[0] - from[0]) * i / frames, from[1] + (to[1] - from[1]) * i / frames); await this.step(1); }
    this.pointer('up', ...to); return this.step(2);
  }
  click(x: number, y: number) { return this.drag([x, y], [x, y], 1); }
  /** move the mouse toward a heading, at most `max` degrees; returns how far off it was */
  look(yaw: number, pitch: number, max = 14) {
    const dy = ((yaw - this.s.yaw + 540) % 360) - 180, dp = pitch - this.s.pitch, k = Math.PI / 180 / 0.0022;
    this.mouse(clampTo(dy, max) * k, -clampTo(dp, max) * k);
    return Math.hypot(dy, dp);
  }
  lookAt(p: Vec, max = 14) {
    const d = [p[0] - this.s.pos[0], p[1] - this.s.pos[1], p[2] - this.s.pos[2]], deg = 180 / Math.PI;
    return this.look((Math.atan2(d[0], -d[2]) * deg + 360) % 360, Math.atan2(d[1], Math.hypot(d[0], d[2])) * deg, max);
  }
  async until(cond: (s: State) => boolean, seconds: number, each?: (s: State) => void): Promise<boolean> {
    for (let i = 0; i < seconds * 30; i++) { if (cond(this.s)) return true; each?.(this.s); await this.step(2); }
    return cond(this.s);
  }
  async shot(file: string) { this.command(`shot ${path.resolve(file)}`); return this.reply(); }
  // ---- what a person sees and hears of it. None of these changes the game (lab.test.ts: "drawing and listening change nothing").
  /** draw every frame from now on, or stop */
  draw(on: boolean | 2 | 3) {   // 2: every frame shows the world with nothing still loading; 3: and in full detail however far (for comparing)
  this.command(`draw ${+on}`); }
  /** the frame as it was last drawn, with no extra frame: a .png, or (any other name) width, height and RGB bytes shrunk `shrink` times */
  async grab(file: string, shrink = 1) { this.command(`grab ${shrink} ${path.resolve(file)}`); return this.reply(); }
  /** let the background work finish that real time would have finished by now */
  catchup() { this.command('catchup'); }
  listen() { this.command('hear start'); }
  /** save what was heard since listen() as a .wav */
  async heard(file: string): Promise<{ ok: boolean; seconds: number }> { this.command(`hear ${path.resolve(file)}`); return this.reply(); }
  async close() {
    this.command('quit');
    await new Promise(r => { this.#p.once('exit', r); setTimeout(() => { this.#p.kill(); r(0); }, 4000); });
    // Windows lets go of a folder a moment after the program that used it has gone, and a game that had to be killed is not gone yet: try again for a while
    for (let k = 0; ; k++) try { fs.rmSync(this.#dir, { recursive: true, force: true }); return; } catch (e) { if (k > 60) throw e; await new Promise(r => setTimeout(r, 150)); }
  }
}

export class Lab extends Player {
  static override async open(o: Options = {}): Promise<Lab> { const g = new Lab(o, false); await g.begin(); return g; }
  /** start, teleport, set, cam, screen, ... (see driveLoop in game/src/main.cpp) */
  send(line: string) { this.command(line); }
  /** ask the game a read-only question about its world (see probe in game/src/main.cpp) */
  async probe(question: string): Promise<any> { this.command(`probe ${question}`); return this.reply(); }
  async bench(frames: number): Promise<{ fps: number; ms: number }> { this.command(`bench ${frames}`); return this.reply(); }
}
