// The judge. It never believes a test: it takes only the recorded key presses, replays them into a fresh game that refuses lab commands,
// and decides from what that game reports. The game is deterministic, so an honest recording always reproduces.
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import { Player, type GameEvent, type Options, type State } from '../driver.ts';
import { runsDir, type Recording } from '../bots.ts';
import { finding, isMain, writeReport, type Finding } from './common.ts';
import { EVIDENCE, type Rule } from './evidence.ts';
import { checkStamp, currentStamp, savedStamp } from './stamp.ts';

class Replay extends Player {
  static override async open(o: Options = {}): Promise<Replay> { const g = new Replay(o, true); await g.begin(); return g; }
  async feed(line: string): Promise<State | null> {
    const [cmd, arg] = line.split(' ');
    if (cmd === 'quit') return null;
    if (cmd === 'step') return this.step(Number(arg));
    if (cmd === 'shot') { const f = path.join(os.tmpdir(), `monkey-replay-${process.pid}.png`); await this.shot(f); fs.rmSync(f, { force: true }); return null; }
    this.command(line); return null;
  }
}
export async function replay(rec: Recording, fault?: string): Promise<State[]> {
  const g = await Replay.open({ seed: rec.seed, fault: fault ?? '' }), out = [g.s];
  try { for (const c of rec.commands.slice(1)) { const s = await g.feed(c); if (s) out.push(s); } } finally { await g.close(); }
  return out;
}
export function allEvents(snaps: State[]): GameEvent[] {
  const seen = new Map<string, GameEvent>();
  for (const s of snaps) for (const e of s.events) seen.set(`${e.t}|${e.type}|${e.what}|${e.kind}|${e.n}`, e);
  return [...seen.values()];
}
const MAX_SPEED = 30;   // the simulation's own speed limit, m/s

export function judgeRun(rec: Recording, snaps: State[], rule: Rule | undefined): Finding[] {
  if (!rule) return [finding('J1', `no evidence rule exists for "${rec.id}"`)];
  const out: Finding[] = [], add = (code: string, msg: string) => out.push(finding(code, msg)), last = snaps.at(-1);
  if (!rec.claimedPass) add('J2', `the test itself failed: ${(rec.error ?? 'no reason given').split('\n')[0]}`);
  if (!last) { add('J3', 'the replay produced nothing'); return out; }
  if (!last.playerOnly || last.lab.length || last.blocked) add('J4', `lab commands were used (${last.blocked} refused${last.lab.length ? `: ${last.lab}` : ''})`);
  if (last.fault) add('J5', `the game was running with the "${last.fault}" fault`);
  if (last.teleports) add('J6', `the game's own audit saw ${last.teleports} movements that physics did not cause`);
  const events = allEvents(snaps), spawns = events.filter(e => e.type === 'spawn');
  // independent of the game's audit: recompute every displacement from the reported positions
  for (let i = 1; i < snaps.length; i++) {
    const a = snaps[i - 1], b = snaps[i], d = Math.hypot(b.body[0] - a.body[0], b.body[1] - a.body[1], b.body[2] - a.body[2]);
    const vmax = Math.min(MAX_SPEED, Math.max(Math.hypot(...a.vel), Math.hypot(...b.vel)) + 12), allowed = vmax * (b.t - a.t) + 0.5;
    if (d > allowed && !spawns.some(e => e.t >= a.t && e.t <= b.t)) { add('J7', `moved ${d.toFixed(2)} m in ${(b.t - a.t).toFixed(2)} s at t=${b.t}`); break; }
  }
  const starts = events.filter(e => e.type === 'mission_start').length;
  if (spawns.length > starts + 1) add('J8', `${spawns.length} spawns for ${starts} mission starts`);
  for (const [type, what] of rule.events) if (!events.some(e => e.type === type && (what === undefined || e.what === what || e.kind === what))) add('J9', `the game never logged ${type}${what ? ` (${what})` : ''}`);
  const done = events.find(e => e.type === 'mission_complete');
  if (rule.minMissionTime && done && done.n < rule.minMissionTime) add('J10', `finished in ${done.n.toFixed(1)} s; ${rule.minMissionTime} s is the least that is physically plausible`);
  if (last.frames < rule.minFrames || last.keyEvents < rule.minKeys) add('J11', `too little play: ${last.frames} frames, ${last.keyEvents} key events`);
  const sent = rec.commands.filter(c => c.startsWith('key ')).length; if (sent !== last.keyEvents) add('J12', `${sent} key events recorded but the game received ${last.keyEvents}`);
  if (last.eyePenMax > 0.12) add('J13', `the camera went ${last.eyePenMax.toFixed(2)} m inside a surface`);
  const extra = rule.extra?.(snaps, events); if (extra) add('J14', extra);
  return out;
}
/** every rule needs exactly its recording, and nothing unexpected may be slipped in */
export function coverage(ids: string[]): Finding[] {
  return [...Object.keys(EVIDENCE).filter(k => !ids.includes(k)).map(k => finding('J15', `"${k}" was not run (deleted, skipped or crashed)`)), ...ids.filter(i => !EVIDENCE[i]).map(i => finding('J1', `no evidence rule exists for "${i}"`))];
}
export async function judgeAll(): Promise<{ findings: Finding[]; verdicts: Record<string, string[]> }> {
  const dir = runsDir(), files = fs.existsSync(dir) ? fs.readdirSync(dir).filter(f => f.endsWith('.json')) : [], verdicts: Record<string, string[]> = {};
  const findings = [...checkStamp(savedStamp(), currentStamp()), ...coverage(files.map(f => f.slice(0, -5)))];
  for (const f of files) {
    const rec = JSON.parse(fs.readFileSync(path.join(dir, f), 'utf8')) as Recording; let got: Finding[];
    if (rec.id !== f.slice(0, -5)) got = [finding('J1', `${f} contains a recording of "${rec.id}"`)];
    else try { got = judgeRun(rec, await replay(rec), EVIDENCE[rec.id]); } catch (e) { got = [finding('J3', `the replay failed: ${(e as Error).message}`)]; }
    verdicts[rec.id] = got.map(x => `${x.code} ${x.msg}`); findings.push(...got.map(x => finding(x.code, `${rec.id}: ${x.msg}`)));
    console.log(`  ${got.length ? 'FAIL     ' : 'confirmed'} ${rec.id}${rec.claimedPass && got.length ? '  (the test claimed a pass; overruled)' : ''}`); for (const x of got) console.log(`              ${x.code} ${x.msg}`);
  }
  writeReport('verdicts.json', verdicts); return { findings, verdicts };
}
if (isMain(import.meta.url)) { const { findings } = await judgeAll(); for (const f of findings.filter(x => /^B|J15/.test(x.code))) console.log(`  FAIL      ${f.code} ${f.msg}`); process.exit(findings.length ? 1 : 0); }
