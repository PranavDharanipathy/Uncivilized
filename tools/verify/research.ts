// Checks research notes: complete, every claim sourced, and no more confident than its sources allow.
//   node tools/verify/research.ts                          check all notes
//   node tools/verify/research.ts new <slug> "<question>"  start a note from the template
import fs from 'node:fs';
import { at, finding, isMain, listFiles, read, readJson, type Finding } from './common.ts';
import type { Source } from './ledger.ts';

const SECTIONS = ['Question', 'What it decides', 'Method', 'Claims', 'Disagreements', 'Gaps', 'Conclusion', 'What changed'];
export function checkResearch(text: string, name: string, sources: Source[]): Finding[] {
  const out: Finding[] = [];
  for (const s of SECTIONS) { const m = text.match(new RegExp(`^## ${s}\\s*\\n([\\s\\S]*?)(?=^## |$(?![\\s\\S]))`, 'm')); if (!m || !m[1].trim() || /TODO/.test(m[1])) out.push(finding('R3', `${name}: "${s}" is missing or empty`)); }
  const rows = [...text.matchAll(/^\| (C\d+) \| (.+?) \| (.+?) \| (high|medium|low) \|\s*$/gm)];
  if (!rows.length) out.push(finding('R3', `${name}: there are no claims`));
  for (const [, id, , ids, confidence] of rows) {
    const found = ids.split(',').map(x => sources.find(s => s.id === x.trim())), grades = found.map(s => s?.grade);
    if (found.includes(undefined)) { out.push(finding('R4', `${name} ${id}: unknown source in "${ids}"`)); continue; }
    const best = grades.includes('A') || grades.filter(g => g === 'B').length >= 2 ? 'high' : grades.includes('B') ? 'medium' : 'low', rank = { low: 0, medium: 1, high: 2 };
    if (rank[confidence as 'low'] > rank[best as 'low']) out.push(finding('R5', `${name} ${id}: "${confidence}" confidence, but its sources only support "${best}"`));
  }
  return out;
}
export const notes = () => listFiles('research').filter(f => /\/\d{4}-\d\d-\d\d-.*\.md$/.test(f));
export const checkNotes = () => notes().flatMap(f => checkResearch(read(f), f, readJson<Source[]>('research/sources.json')));
if (isMain(import.meta.url)) {
  if (process.argv[2] === 'new') {
    const [, , , slug, question] = process.argv, file = `research/${new Date().toISOString().slice(0, 10)}-${slug}.md`;
    if (!/^[a-z0-9-]+$/.test(slug ?? '') || !question) { console.error('usage: new <slug> "<question>"'); process.exit(1); }
    fs.writeFileSync(at(file), read('research/TEMPLATE.md').replace('TITLE', question).replace('QUESTION', question), { flag: 'wx' }); console.log(file);
  } else { const f = checkNotes(); for (const x of f) console.log(`FAIL ${x.code} ${x.msg}`); console.log(`${notes().length} notes, ${f.length} problems`); process.exit(f.length ? 1 : 0); }
}
