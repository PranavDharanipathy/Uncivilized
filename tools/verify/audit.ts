// Reads the test code itself and rejects the ways a test can be made to look good.
import { finding, read, type Finding } from './common.ts';

const strip = (s: string) => s.replace(/\/\*[\s\S]*?\*\//g, '').replace(/(^|[^:'"])\/\/.*$/gm, '$1');
const PLAYER_IMPORTS = new Set(['node:assert/strict', './driver.ts', './bots.ts']);
const RULES: [string, RegExp, string][] = [
  ['T2', /\bLab\b|\.send\(|\.command\(|\.bench\(/, 'uses lab powers; player tests may only press keys'],
  ['T3', /\b(eval|Function|require|process|globalThis|fetch)\b|import\(/, 'reaches outside the player API'],
  ['T4', /\.(skip|only|todo)\b|\b(skip|only|todo)\s*:/, 'skips or singles out tests'],
  ['T5', /\bcatch\s*[({]/, 'swallows failures'],
  ['T6', /Math\.random|Date\.now|performance\.now/, 'is not repeatable'],
  ['T7', /claimedPass|rec\.|reports|EVIDENCE|MONKEY_/, 'touches the recording or the judge'],
  ['T8', /assert\.(ok|equal)\(\s*(true|1|!0)\s*[,)]/, 'asserts a constant'],
];
export function auditPlayerTests(src: string, name = 'play.test.ts'): Finding[] {
  const code = strip(src), out: Finding[] = [];
  for (const m of code.matchAll(/from\s+['"]([^'"]+)['"]/g)) if (!PLAYER_IMPORTS.has(m[1])) out.push(finding('T1', `${name} imports ${m[1]}`));
  for (const [c, re, why] of RULES) { const m = code.match(re); if (m) out.push(finding(c, `${name} ${why}: "${m[0]}"`)); }
  for (const b of code.split(/await play\(/).slice(1)) if (!/assert\.|stepIs\(/.test(b)) out.push(finding('T9', `${name}: ${b.slice(0, 20)} checks nothing`));
  return out;
}
/** lab tests may use lab powers but must say so, and must not pose as player tests */
export function auditLabTests(src: string, name = 'lab.test.ts'): Finding[] {
  const code = strip(src), out: Finding[] = [];
  for (const c of ['T4', 'T5', 'T8']) { const r = RULES.find(x => x[0] === c)!, m = code.match(r[1]); if (m) out.push(finding(c, `${name} ${r[2]}: "${m[0]}"`)); }
  if (/\bplay\(|bots\.ts/.test(code)) out.push(finding('T10', `${name} records itself as a player test`));
  for (const m of code.matchAll(/await (?:test|experiment)\(\s*['"`]([^'"`]+)/g)) if (!m[1].startsWith('lab: ')) out.push(finding('T11', `${name}: "${m[1]}" is not labelled "lab: "`));
  return out;
}
export const checkTests = (): Finding[] => [...auditPlayerTests(read('tools/play.test.ts')), ...auditLabTests(read('tools/lab.test.ts'))];
