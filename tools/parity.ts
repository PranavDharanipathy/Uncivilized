// Compares the C++ port with the original JavaScript: same seeded island, same physics trajectories.   node tools/parity.ts
import { spawnSync } from 'node:child_process';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import { reference } from './reference.ts';

// Where the owner asked for something better than the original, the runs differ on purpose. They are still printed, but no longer have to match.
const CHANGED: Record<string, string> = {
  walk_jump: 'the view no longer tilts by itself, and it steers the body', shimmy: 'gentler collisions and a steadier view', vine_leap: 'vines stretch like springs',
  trunk_climb: 'the view stays on the trunk while climbing', swim_dive: 'the view stays where you point it', boulder_drop: 'nothing rights the body in mid-air (owner, 2026-12-20)',
};
const exe = path.join(import.meta.dirname, '..', 'dist', 'UncivilizedGame.exe'), out = path.join(os.tmpdir(), `monkey-parity-${process.pid}.txt`);
const r = spawnSync(exe, ['--parity', out, '--data', path.join(os.tmpdir(), 'monkey-parity-data')]); if (r.status !== 0) { console.error('game exited with', r.status); process.exit(1); }
const ours = fs.readFileSync(out, 'utf8').trim().split(/\r?\n/), ref = reference().split('\n'); fs.rmSync(out); let bad = 0;
for (let i = 0; i < ref.length; i++) {
  const a = ref[i].split(' '), b = (ours[i] ?? '').split(' '), name = a[0] === 'run' ? `run ${a[1]}` : a[0]; let worst = 0, at = -1, text = '';
  for (let k = 1; k < Math.max(a.length, b.length); k++) { const x = Number(a[k]), y = Number(b[k]); if (Number.isNaN(x) || Number.isNaN(y)) { if (a[k] !== b[k]) text = `${a[k]} vs ${b[k]}`; continue; } const d = a[0] === 'run' ? Math.abs(x - y) : Math.abs(x - y) / Math.max(1, Math.abs(x)); if (d > worst) { worst = d; at = k; } }
  const limit = a[0] === 'run' ? 0.02 : 1e-9, ok = worst <= limit && !text;
  const meant = !ok && a[0] === 'run' && CHANGED[a[1]]; if (!ok && !meant) bad++;
  console.log(`${ok ? 'ok  ' : meant ? 'new ' : 'FAIL'} ${name.padEnd(18)} max difference ${worst.toExponential(2)}${a[0] === 'run' ? ' m' : ''}${ok ? '' : meant
    ? `  on purpose: ${meant}` : `  at ${at} ${text}`}`);
}
console.log(bad ? `${bad} mismatches` : 'The island matches the original exactly. Runs marked "new" differ on purpose.'); process.exit(bad ? 1 : 0);
