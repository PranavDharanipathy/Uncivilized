// What do the tools themselves cost? Measures how a test's time and processor use divide between Node (these TypeScript tools) and the game it drives.
//   npm run toolcost      about 15 seconds; needs a built game. The answer is the basis of research/2026-12-21-tooling-language.md
import { spawnSync } from 'node:child_process';
import fs from 'node:fs';
import path from 'node:path';
import { Lab, root } from './driver.ts';

const STEPS = 600, ms = (u: NodeJS.CpuUsage) => (u.user + u.system) / 1000;
// Tests run without drawing; first see what that saves: the same steps in a game that draws nothing and in one that draws every frame.
async function plain(draw: boolean) { const q = await Lab.open({ draw }); q.send('start free'); await q.step(60); const t = performance.now(); await q.step(STEPS);
  const ms = (performance.now() - t) / STEPS;
  await q.close(); return ms; }
const undrawn = await plain(false);
const t0 = performance.now(), g = await Lab.open({ draw: true }), open = performance.now() - t0;
g.send('start free'); await g.step(60);
const gameCpu = async () => (await g.probe('resources')).cpu * 1000;
async function measure(run: () => Promise<unknown>) {
  const c = await gameCpu(), n = process.cpuUsage(), t = performance.now(); await run();
  return { wall: (performance.now() - t) / STEPS, game: (await gameCpu() - c) / STEPS, node: ms(process.cpuUsage(n)) / STEPS };
}
const batch = await measure(() => g.step(STEPS)), single = await measure(async () => { for (let i = 0; i < STEPS; i++) await g.step(1); });
await g.probe('cost'); await g.step(300); const own = await g.probe('cost'); await g.close();
const startNode = () => { const t = performance.now(); spawnSync(process.execPath, ['-e', '0']); return performance.now() - t; }, starts = [startNode(), startNode(), startNode()];
const row = (name: string, x: typeof batch) => console.log(`${name.padEnd(34)} ${x.wall.toFixed(2).padStart(6)} ms a step   game ${x.game.toFixed(2).padStart(6)} ms cpu`
  + `   Node ${x.node.toFixed(3).padStart(6)} ms cpu`
  + `   Node's share of the processor ${(100 * x.node / (x.node + x.game)).toFixed(1)}%`);
console.log(`starting the game: ${(open / 1000).toFixed(2)} s     starting Node: ${starts.map(x => x.toFixed(0)).join(', ')} ms`);
row(`${STEPS} steps asked for at once`, batch); row(`${STEPS} steps asked for one by one`, single);
console.log(`the game's own timers, share of a step spent drawing: ${(100 * own.draw / (own.sim + own.wild + own.draw)).toFixed(0)}% `);
console.log(`a step when nothing is drawn (how tests run): ${undrawn.toFixed(2)} ms, against ${batch.wall.toFixed(2)} ms drawn: ${(batch.wall / undrawn).toFixed(1)} times faster`);
const report = path.join(root, 'reports', 'verify.json');
if (fs.existsSync(report)) {
  const rows = JSON.parse(fs.readFileSync(report, 'utf8')).rows as { stage: string; seconds: number }[], all = rows.reduce((a, r) => a + r.seconds, 0);
  const pure = rows.filter(r => ['approvals', 'architecture', 'test audit', 'physics ledger', 'research'].includes(r.stage)).reduce((a, r) => a + r.seconds, 0);
  console.log(`last full pipeline: ${all.toFixed(0)} s, of which the checks that are only TypeScript took ${pure.toFixed(1)} s (${(100 * pure / all).toFixed(2)}%)`);
}
