// Who checks the checker? Plants one cheat or mistake of every kind and requires the matching rule to fire.
// Also requires the honest originals to be clean, so a check that simply rejects everything fails too.
import fs from 'node:fs';
import path from 'node:path';
import { Player, type State } from '../driver.ts';
import { runsDir, type Recording } from '../bots.ts';
import { read, readJson, type Finding } from './common.ts';
import { checkArchitecture, type Arch } from './architecture.ts';
import { auditLabTests, auditPlayerTests } from './audit.ts';
import { EVIDENCE } from './evidence.ts';
import { coverage, judgeRun, replay } from './judge.ts';
import { checkLedger, checkSources, type Ledger, type Source } from './ledger.ts';
import { checkLock } from './lock.ts';
import { checkResearch } from './research.ts';
import { checkStamp } from './stamp.ts';

export async function selfTest(): Promise<{ planted: number; missed: number; problems: string[] }> {
  const problems: string[] = []; let planted = 0, missed = 0;
  const expect = (what: string, found: Finding[], code: string) => { planted++; const ok = found.some(f => f.code === code); if (!ok) missed++, problems.push(`${what}: ${code} did not fire (got ${found.map(f => f.code).join(', ') || 'nothing'})`); };
  const clean = (what: string, found: Finding[]) => { if (found.length) problems.push(`${what} should be clean but raised ${found.map(f => `${f.code} ${f.msg}`).join('; ')}`); };

  // ---- the judge, on a real recording
  const rec = JSON.parse(fs.readFileSync(path.join(runsDir(), 'climb.json'), 'utf8')) as Recording, rule = EVIDENCE.climb;
  const snaps = await replay(rec); clean('the honest climb', judgeRun(rec, snaps, rule));
  const copy = () => structuredClone(snaps) as State[], edit = (f: (s: State[]) => void) => { const c = copy(); f(c); return c; }, last = (s: State[]) => s.at(-1)!;
  const inject = async (line: string) => { const c = [...rec.commands]; c.splice(Math.floor(c.length / 2), 0, line); return judgeRun({ ...rec, commands: c }, await replay({ ...rec, commands: c }), rule); };
  expect('teleport smuggled into the key presses', await inject('teleport -15 28 -14 0'), 'J4');
  expect('skipping straight to another mission', await inject('start climb'), 'J4');
  expect('game that wins by itself', judgeRun(rec, await replay(rec, 'free_win'), rule), 'J10');
  expect('teleport that hides from the game\'s own audit', judgeRun(rec, await replay(rec, 'warp'), rule), 'J7');
  expect('run on a sabotaged game', judgeRun(rec, await replay(rec, 'gravity'), rule), 'J5');
  expect('keys never actually pressed', judgeRun({ ...rec, commands: rec.commands.filter(c => c.startsWith('step')) }, await replay({ ...rec, commands: rec.commands.filter(c => c.startsWith('step')) }), rule), 'J9');
  expect('failed test presented for judging', judgeRun({ ...rec, claimedPass: false }, snaps, rule), 'J2');
  expect('empty replay', judgeRun(rec, [], rule), 'J3');
  expect('test nobody wrote a rule for', judgeRun({ ...rec, id: 'easy' }, snaps, undefined), 'J1');
  expect('movement the game flagged', judgeRun(rec, edit(s => { last(s).teleports = 1; }), rule), 'J6');
  expect('respawning mid-run', judgeRun(rec, edit(s => { for (let i = 0; i < 3; i++) last(s).events.push({ type: 'spawn', t: last(s).t - i * 0.1, n: 0, what: '', kind: '' }); }), rule), 'J8');
  expect('almost no play', judgeRun(rec, edit(s => { last(s).frames = 30; }), rule), 'J11');
  expect('key counts that disagree', judgeRun(rec, edit(s => { last(s).keyEvents += 5; }), rule), 'J12');
  expect('camera inside a rock', judgeRun(rec, edit(s => { last(s).eyePenMax = 0.4; }), rule), 'J13');
  expect('goal of the test not met', judgeRun({ ...rec, id: 'bananas' }, snaps, { ...rule, extra: EVIDENCE.bananas.extra }), 'J14');
  expect('deleted test', coverage(Object.keys(EVIDENCE).filter(k => k !== 'skills')), 'J15'); expect('unknown extra test', coverage([...Object.keys(EVIDENCE), 'easy']), 'J1'); clean('full coverage', coverage(Object.keys(EVIDENCE)));
  const refused = await Player.open(); (refused as unknown as { command(l: string): void }).command('teleport 0 50 0 0'); const y = refused.s.body[1]; await refused.step(2); planted++;
  if (refused.s.blocked !== 1 || Math.abs(refused.s.body[1] - y) > 0.5) { missed++; problems.push('the game obeyed a teleport in player mode'); } await refused.close();

  // ---- build stamp and approval lock
  expect('no stamp', checkStamp(null, { sources: 'a', exe: 'b' }), 'B1'); expect('swapped executable', checkStamp({ sources: 'a', exe: 'b' }, { sources: 'a', exe: 'c' }), 'B2');
  expect('sources edited after the build', checkStamp({ sources: 'a', exe: 'b' }, { sources: 'z', exe: 'b' }), 'B3'); clean('matching stamp', checkStamp({ sources: 'a', exe: 'b' }, { sources: 'a', exe: 'b' }));
  expect('weakened judge', checkLock({ 'judge.ts': '1' }, { 'judge.ts': '2' }), 'L1'); expect('deleted check', checkLock({ 'judge.ts': '1' }, {}), 'L1'); clean('untouched lock', checkLock({ a: '1' }, { a: '1' }));

  // ---- test code
  const t = read('tools/play.test.ts'), lab = read('tools/lab.test.ts'); clean('play.test.ts', auditPlayerTests(t)); clean('lab.test.ts', auditLabTests(lab));
  for (const [what, code, line] of [['lab import', 'T1', "import { x } from './lab.ts';"], ['node:fs import', 'T1', "import fs from 'node:fs';"], ['lab powers', 'T2', "const g = await Lab.open();"], ['raw command', 'T2', "g.send('teleport 0 0 0');"],
    ['hidden import', 'T3', "const x = await import('node:child_process');"], ['eval', 'T3', "eval('1');"], ['skipped test', 'T4', "test.skip('climb');"], ['only one test', 'T4', "test.only('climb');"], ['swallowed failure', 'T5', 'try { f(); } catch {}'],
    ['random input', 'T6', 'const r = Math.random();'], ['forged claim', 'T7', 'rec.claimedPass = true;'], ['constant assert', 'T8', 'assert.ok(true);'], ['test that checks nothing', 'T9', "await play('easy', async g => { await g.step(1); });"]] as const) expect(what, auditPlayerTests(`${t}\n${line}`), code);
  expect('lab test posing as a player test', auditLabTests(`${lab}\nawait play('climb', f);`), 'T10'); expect('unlabelled lab test', auditLabTests(`${lab}\nawait experiment('climbs the tree', f);`), 'T11');

  // ---- architecture
  const arch = readJson<Arch>('tools/verify/architecture.json'), plant = (f: string, text: string) => checkArchitecture(new Map([[f, text]]), arch);
  expect('Python file', plant('tools/x.py', ''), 'A1'); expect('Python call', plant('build.ps1', 'python build'), 'A1'); expect('embedded browser', plant('launcher/Web.cs', 'using Microsoft.Web.WebView2;'), 'A2'); expect('file outside the layer map', plant('game/src/misc.cpp', ''), 'A3');
  expect('flat grass card', plant('game/src/scene.cpp', 'Geo g = gPlane(1, 1);'), 'A7');
  expect('cut-out leaves', plant('game/shaders/shaders.hlsl', 'if (c.a < 0.5) discard;'), 'A7');
  clean('a flat surface with a reason', plant('game/src/scene.cpp', 'Geo g = gPlane(1, 1);   // surface: water'));
  expect('core depending on the game', plant('game/src/core.cpp', '#include "game.h"'), 'A4');
  expect('Direct3D outside the renderer', plant('game/src/items.cpp', '#include <d3d11_1.h>'), 'A5'); expect('new unreadable line', plant('tools/new.ts', 'x'.repeat(200)), 'A6');

  // ---- physics ledger, sources and research notes
  const L = readJson<Ledger>('physics/ledger.json'), S = readJson<Source[]>('research/sources.json'), change = (id: string, o: object): Ledger => ({ ...L, entries: L.entries.map(e => e.id === id ? { ...e, ...o } : e) }), led = (x: Ledger) => checkLedger(x, S, read);
  clean('the ledger', led(L)); clean('the sources', checkSources(S)); expect('constant not found in code', led(change('gravity', { find: 'nothing ([0-9]+)' })), 'P1'); expect('code and ledger disagree', led(change('gravity', { value: 9.5 })), 'P2'); expect('invented source', led(change('gravity', { source: 'made-up' })), 'P3');
  expect('"measured" from a search snippet', led(change('coconut-density', { status: 'measured', source: 'coconut-isae', range: [600, 700] })), 'P4'); expect('outside the real range', led(change('body-mass', { range: [1, 2] })), 'P5'); expect('tuned without a reason', led(change('jump-speed', { why: '' })), 'P6'); expect('too many unsourced', led({ ...L, maxUnsourced: 1 }), 'P7');
  expect('source without details', checkSources([{ ...S[0], url: 'a book' }]), 'R1'); expect('snippet graded as read', checkSources([{ ...S[5], grade: 'A' }]), 'R2');
  const note = read('research/2026-12-18-monkey-locomotion.md'), res = (s: string) => checkResearch(s, 'note.md', S); clean('the research note', res(note)); expect('missing section', res(note.replace('## Gaps', '## Other')), 'R3'); expect('claim with an unknown source', res(note.replace('rhesus-wiki', 'made-up')), 'R4');
  expect('overconfident claim', res(note.replace(/\| coconut-isae \| low \|/, '| coconut-isae | high |')), 'R5');
  expect('swallowed promise', auditPlayerTests(`${t}\nf().catch(() => {});`), 'T5');
  return { planted, missed, problems };
}
