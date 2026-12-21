// Player skills shared by the bots, and play(): run a bot as a test and record its key presses for the judge.
import assert from 'node:assert/strict';
import fs from 'node:fs';
import path from 'node:path';
import { test } from 'node:test';
import { Player, root, type State, type Vec } from './driver.ts';

export interface Recording { id: string; seed: number; claimedPass: boolean; error?: string; commands: string[] }
export const runsDir = () => process.env.MONKEY_RUNS ?? path.join(root, 'reports', 'runs');

/** A player test. Its result is only a claim: tools/verify/judge.ts replays the recording and gives the verdict. */
export async function play(id: string, body: (g: Player) => Promise<void>) {
  await test(id, { timeout: 240_000 }, async () => {
    const rec: Recording = { id, seed: 1, claimedPass: false, commands: [] };
    const g = await Player.open({ seed: rec.seed, log: c => rec.commands.push(c) });
    try {
      await body(g);
      rec.claimedPass = true;
    } catch (e) {
      const picture = path.join(root, 'reports', `fail-${id}.png`);
      rec.error = (e as Error).message;
      fs.mkdirSync(path.dirname(picture), { recursive: true });
      await g.shot(picture).catch(() => {});
      (e as Error).message += `\n  at ${JSON.stringify({ ...g.s, events: g.s.events?.slice(-6), sounds: undefined })}\n  picture ${picture}`;
      throw e;
    } finally {
      await g.close();
      fs.mkdirSync(runsDir(), { recursive: true });
      fs.writeFileSync(path.join(runsDir(), `${id}.json`), JSON.stringify(rec));
    }
  });
}

export const dist = (a: Vec, b: Vec) => Math.hypot(a[0] - b[0], a[2] - b[2]);
export const heading = (from: Vec, to: Vec) => (Math.atan2(to[0] - from[0], -(to[2] - from[2])) * 180 / Math.PI + 360) % 360;
export const turn = (from: number, to: number) => ((to - from + 540) % 360) - 180;
export const onSeg = (s: State, seg: string) => s.grips.slice(0, 2).includes(seg);

export async function menuTo(g: Player, id: string) {
  for (let i = 0; i < 24 && g.s.focus !== id; i++) await g.tap('Down');
  assert.equal(g.s.focus, id);
  await g.tap('Enter');
}
export async function open(g: Player, id: string) {
  await g.step(5);
  assert.equal(g.s.screen, 'title');
  if (['climb', 'bananas', 'canopy', 'vines'].includes(id)) { await menuTo(g, 'missions'); await menuTo(g, `mission:${id}`); } else await menuTo(g, id);
  if (id !== 'free') { assert.equal(g.s.screen, 'brief'); await menuTo(g, 'start'); }
  assert.equal(g.s.screen, 'game');
}
export async function face(g: Player, yaw: number, pitch: number) { for (let i = 0; i < 90; i++) { if (g.look(yaw, pitch) < 1.2) return; await g.step(1); } }
export async function aim(g: Player, p: Vec) { for (let i = 0; i < 90; i++) { if (g.lookAt(p) < 1.5) return; await g.step(1); } }
export async function walkTo(g: Player, p: Vec, radius: number, sprint = false, seconds = 40) {
  const arrived = await g.until(s => dist(s.body, p) <= radius, seconds, s => {
    g.look(heading(s.body, p), Math.max(-20, Math.min(20, s.pitch)), 9);
    g.key('W', Math.abs(turn(s.yaw, heading(s.body, p))) < 50);
    g.key('Shift', sprint && dist(s.body, p) > 4);
  });
  g.key('W', false); g.key('Shift', false);
  assert.ok(arrived, `could not walk to ${p}`);
  await g.step(6);
}
export const stepIs = async (g: Player, i: number, seconds: number, what: string, each?: (s: State) => void) =>
  assert.ok(await g.until(s => s.step >= i || s.state === 'done', seconds, each), what);

/** pump the swing toward the target, then let go part-way up the forward arc */
export async function swingLeap(g: Player, target: Vec, amp: number, pitch = 12, frac = 0.55) {
  await face(g, heading(g.s.body, target), pitch);
  g.key('W', true);
  const pumped = await g.until(s => s.swingAmp >= amp, 8, s => g.look(heading(s.body, target), pitch, 4));
  assert.ok(pumped, `holding W only built a ${g.s.swingAmp.toFixed(0)} degree swing`);
  g.key('W', false);
  const ready = (s: State) => {
    const dx = target[0] - s.pivot[0], dz = target[2] - s.pivot[2], n = Math.hypot(dx, dz) || 1;
    const ahead = ((s.body[0] - s.pivot[0]) * dx + (s.body[2] - s.pivot[2]) * dz) / n, speed = (s.vel[0] * dx + s.vel[2] * dz) / n;
    return Math.atan2(ahead, Math.max(0.05, s.pivot[1] - s.body[1])) * 180 / Math.PI >= frac * s.swingAmp && speed > 0.5;
  };
  for (let i = 0; i < 300 && !ready(g.s); i++) await g.step(1);
  await g.tap('Space');
}
/** look at the marker (or `at`) and inch closer until the right hand can take `kind` */
export async function reach(g: Player, kind: string, tries = 14, at?: () => Vec | undefined) {
  for (let i = 0; i < tries; i++) {
    const p = at ? at() : g.s.objPos;
    if (p) await aim(g, p);
    await g.step(4);
    if (g.s.itemReach[1] === kind) return true;
    g.key('W', true); await g.wait(0.12); g.key('W', false);
    await g.step(4);
  }
  return false;
}
