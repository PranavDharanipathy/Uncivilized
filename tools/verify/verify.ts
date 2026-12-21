// The whole pipeline, in order.   npm run verify   everything; the only thing that may be reported as "verified"
//                                 npm run check    the fast source checks only; never a verdict on the game
import { spawnSync } from 'node:child_process';
import fs from 'node:fs';
import { checkArch } from './architecture.ts';
import { checkTests } from './audit.ts';
import { at, finding, writeReport, type Finding } from './common.ts';
import { checkPhysicsLedger } from './ledger.ts';
import { checkLock, currentLock, savedLock } from './lock.ts';
import { checkNotes } from './research.ts';

const quick = process.argv.includes('--quick');
// One full run at a time, and never over a running game: two runs fight over the same files, and a running program cannot be rebuilt. Both once cost a 25-minute run each.
const LOCKFILE = at('reports/verify.pid'), alive = (pid: number) => { try { process.kill(pid, 0); return true; } catch { return false; } };
if (!quick) {
  const other = fs.existsSync(LOCKFILE) ? Number(fs.readFileSync(LOCKFILE, 'utf8')) : 0;
  if (other && other !== process.pid && alive(other)) { console.error(`Another full run is already going (process ${other}). Wait for it; do not start a second.`);
    process.exit(2); }
  const open = spawnSync('tasklist', ['/FO', 'CSV', '/NH'], { encoding: 'utf8' }).stdout.split(/\r?\n/).filter(l => /^"Uncivilized(Game)?\.exe"/i.test(l)).map(l => l.split(',')[1]?.replace(/"/g, ''));
  if (open.length) { console.error(`Uncivilized is running (process ${open.join(', ')}). Close it first: the build cannot replace a running program.`); process.exit(2); }
  fs.mkdirSync(at('reports'), { recursive: true }); fs.writeFileSync(LOCKFILE, String(process.pid)); process.on('exit', () => fs.rmSync(LOCKFILE, { force: true }));
}
function run(code: string, command: string, args: string[], show?: RegExp): Finding[] {
  const r = spawnSync(command, args, { cwd: at(), encoding: 'utf8', maxBuffer: 1 << 28 }), text = `${r.stdout ?? ''}${r.stderr ?? ''}`;
  for (const l of text.split(/\r?\n/)) if (show?.test(l)) console.log(`  ${l.trim().slice(0, 170)}`);
  return r.status === 0 ? [] : [finding(code, text.split(/\r?\n/).filter(l => /error|✖|FAIL|mismatch|threw|failed/i.test(l)).slice(0, 6).join(' | ').slice(0,
    900) || `exit code ${r.status}`)];
}
const node = (code: string, file: string, show?: RegExp, ...flags: string[]) => () => run(code, process.execPath, [...flags, file], show);
const STAGES: [name: string, proves: string, f: () => Finding[] | Promise<Finding[]>][] = [
  ['approvals', 'the checks themselves were not changed without approval', () => checkLock(savedLock(), currentLock())],
  ['architecture', 'allowed languages, no browser, layering, line budget', checkArch],
  ['test audit', 'the test code takes no shortcuts', checkTests],
  ['physics ledger', 'constants match the ledger and their sources', checkPhysicsLedger],
  ['research', 'notes are complete, sourced and not overconfident', checkNotes],
  ['build', 'the game and launcher compile from these sources', () => run('S1', 'powershell', ['-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', 'build.ps1'])],
  ['windows', 'the launcher and game window behave like proper applications',
    () => run('S5', 'powershell', ['-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', 'launcher/test.ps1'], /FAIL|behave/)],
  ['parity', 'same island as the original JavaScript, and the physics that was meant to stay the same', node('S2', 'tools/parity.ts')],
  ['lab', 'mechanisms match real-world formulas (uses lab powers)', node('S3', 'tools/lab.test.ts', /measured .* theory/, '--test')],
  ['play', 'bots using only keys and mouse claim to finish', () => { fs.rmSync(at('reports/runs'), { recursive: true, force: true });
    return run('S4', process.execPath, ['--test', 'tools/play.test.ts'], /^✖/); }],
  ['judge', 'every claim confirmed by replaying its key presses', async () => (await (await import('./judge.ts')).judgeAll()).findings],
  ['sabotage', 'the tests fail when the game is broken on purpose', async () => (await import('./sabotage.ts')).sabotage()],
  ['self-test', 'every rule catches a planted cheat', async () => { const r = await (await import('./selftest.ts')).selfTest();
    console.log(`  ${r.planted - r.missed} of ${r.planted} planted cheats and mistakes caught`); return r.problems.map(p => finding('X1', p)); }],
];
const rows: { stage: string; proves: string; result: string; seconds: number; findings: Finding[] }[] = [];
for (const [stage, proves, f] of quick ? STAGES.slice(0, 5) : STAGES) {
  console.log(`== ${stage}`); const t = performance.now(); let findings: Finding[];
  try { findings = await f(); } catch (e) { findings = [finding('S0', `the stage crashed: ${(e as Error).message}`)]; }
  for (const x of findings) console.log(`  ${x.code} ${x.msg}`);
  rows.push({ stage, proves, result: findings.length ? 'FAIL' : 'ok', seconds: Math.round((performance.now() - t) / 100) / 10, findings });
}
console.log(); for (const r of rows) console.log(`${r.result.padEnd(5)} ${r.stage.padEnd(15)} ${String(r.seconds).padStart(6)} s  ${r.proves}`);
const failed = rows.filter(r => r.result !== 'ok').length;
const verdict = failed ? `NOT VERIFIED: ${failed} of ${rows.length} stages failed` : quick ? 'Source checks pass. The game itself was not tested.'
  : `VERIFIED: all ${rows.length} stages passed`;
writeReport(quick ? 'check.json' : 'verify.json', { when: new Date().toISOString(), verdict, rows }); console.log(`\n${verdict}`); process.exit(failed ? 1 : 0);
