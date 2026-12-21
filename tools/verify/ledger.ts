// The physics ledger: every physical constant the game uses, where it lives in the code, and what reality says about it.
import { finding, isMain, read, readJson, type Finding } from './common.ts';

export interface Source { id: string; title: string; url: string; accessed: string; grade: 'A' | 'B' | 'C'; read: 'full' | 'partial' | 'snippet'; says: string }
export interface Entry {
  id: string; unit: string; file: string; find: string; value: number; status: 'law' | 'measured' | 'tuned' | 'unsourced';
  real?: number; tolerance?: number; range?: [number, number]; source?: string; why?: string;
}
export interface Ledger { maxUnsourced: number; entries: Entry[] }

export function checkSources(sources: Source[]): Finding[] {
  const out: Finding[] = [], seen = new Set<string>();
  for (const s of sources) {
    if (seen.has(s.id)) out.push(finding('R1', `source ${s.id} is listed twice`)); seen.add(s.id);
    if (!/^https?:\/\//.test(s.url) || !/^\d{4}-\d\d-\d\d$/.test(s.accessed) || !s.says) out.push(finding('R1', `source ${s.id} needs a url, an access date and what it says`));
    if (s.read === 'snippet' && s.grade !== 'C') out.push(finding('R2', `source ${s.id} was only seen as a search snippet, so it can only be grade C`));
  }
  return out;
}
export function checkLedger(ledger: Ledger, sources: Source[], readFile: (f: string) => string): Finding[] {
  const out: Finding[] = [], add = (c: string, e: Entry, m: string) => out.push(finding(c, `${e.id}: ${m}`));
  for (const e of ledger.entries) {
    const hits = [...readFile(e.file).matchAll(new RegExp(e.find, 'g'))], src = sources.find(s => s.id === e.source);
    if (hits.length !== 1) { add('P1', e, `expected one match in ${e.file}, found ${hits.length}`); continue; }
    if (Number(hits[0][1]) !== e.value) add('P2', e, `the code says ${hits[0][1]}, the ledger says ${e.value}`);
    if (e.source && !src) add('P3', e, `unknown source ${e.source}`);
    if (e.status === 'law' || e.status === 'measured') {
      if (!src || src.grade === 'C') add('P4', e, `"${e.status}" needs a source that was actually read (grade A or B)`);
      const [lo, hi] = e.range ?? [(e.real ?? NaN) - (e.tolerance ?? 0), (e.real ?? NaN) + (e.tolerance ?? 0)];
      if (!(e.value >= lo && e.value <= hi)) add('P5', e, `${e.value} is outside the real range ${lo} to ${hi}`);
    } else if (!e.why) add('P6', e, `"${e.status}" must say why`);
  }
  const n = ledger.entries.filter(e => e.status === 'unsourced').length;
  if (n > ledger.maxUnsourced) out.push(finding('P7', `${n} unsourced constants; the limit is ${ledger.maxUnsourced} and may only go down`));
  return out;
}
export const checkPhysicsLedger = () => { const s = readJson<Source[]>('research/sources.json'); return [...checkSources(s), ...checkLedger(readJson<Ledger>('physics/ledger.json'), s, read)]; };
if (isMain(import.meta.url)) {
  for (const e of readJson<Ledger>('physics/ledger.json').entries) console.log(`${e.status.padEnd(10)} ${e.id.padEnd(20)} ${String(e.value).padStart(9)} ${e.unit.padEnd(6)} ${e.real ?? e.range?.join(' to ') ?? ''}  ${e.source ?? e.why}`);
  const f = checkPhysicsLedger(); for (const x of f) console.log(`FAIL ${x.code} ${x.msg}`); process.exit(f.length ? 1 : 0);
}
