// What the game costs the machine, against its budget.   npm run budget               measure, and show each figure beside its ceiling
//                                                        npm run budget -- --tighten  also lower every ceiling the game is now well under
// The measuring is done by the two "budget" lab experiments; the ceilings live in tools/verify/budget.json and may only go down.
// Raising one is loosening a check: it needs the owner's agreement, like any other (docs/verification.md).
import { spawnSync } from 'node:child_process';
import fs from 'node:fs';
import path from 'node:path';
import { root } from './driver.ts';

// how far above a measurement its ceiling sits: the card tally is exact, the rest moves a little from run to run, and time moves most
const ROOM: Record<string, number> = { cardHeldMB: 1.03, cardMB: 1.15, heapMB: 1.15, memoryMB: 1.15, cpuMs: 2 };
const MEANS: Record<string, string> = { cardHeldMB: 'video memory the game itself asked for', cardMB: 'video memory Windows counts for it', heapMB: "the game's own memory",
  memoryMB: 'all memory committed, drivers included', cpuMs: 'processor time per frame (best of three)' };
const file = path.join(root, 'tools', 'verify', 'budget.json'), report = path.join(root, 'reports', 'budget.json'), tighten = process.argv.includes('--tighten');
type Table = Record<string, Record<string, number>>;
fs.rmSync(report, { force: true });
spawnSync(process.execPath, ['--test', '--test-name-pattern', 'budget$', path.join(root, 'tools', 'lab.test.ts')], { encoding: 'utf8' });
if (!fs.existsSync(report)) { console.error('Nothing was measured: is the game built? (build.ps1)'); process.exit(1); }
const now: Table = JSON.parse(fs.readFileSync(report, 'utf8')), limits: Table = fs.existsSync(file) ? JSON.parse(fs.readFileSync(file, 'utf8')) : {};
let over = 0, lowered = 0;
for (const [label, m] of Object.entries(now)) {
  console.log(`\n${label}`); limits[label] ??= {};
  for (const [k, v] of Object.entries(m)) {
    const round = (x: number) => k === 'cpuMs' ? Math.ceil(x * 100) / 100 : Math.ceil(x), fit = round(v * ROOM[k]), old = limits[label][k];
    if (tighten && (old === undefined || fit < old)) { limits[label][k] = fit; lowered++; }
    const cap = limits[label][k], bad = cap === undefined || v > cap; if (bad) over++;
    const was = old !== undefined && old !== cap ? `  (was ${old})` : '';
    console.log(`  ${bad ? 'OVER ' : 'ok   '} ${k.padEnd(11)} ${v.toFixed(2).padStart(8)}  of ${String(cap ?? 'none').padStart(7)}${was}   ${MEANS[k]}`);
  }
}
if (lowered) { fs.writeFileSync(file, JSON.stringify(limits, null, 1) + '\n');
  console.log(`\n${lowered} ceilings lowered in tools/verify/budget.json. It is a locked file: npm run approve -- "<reason>".`); }
process.exit(over ? 1 : 0);
