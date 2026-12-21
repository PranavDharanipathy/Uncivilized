// The approval lock. The files that decide pass or fail are fingerprinted; changing any of them fails verification until the change is
// approved with a written reason, which is added to docs/APPROVALS.md where it shows up in review.
//   node tools/verify/lock.ts                      what changed since the last approval
//   node tools/verify/lock.ts approve "<reason>"   only after the owner has agreed (see AGENTS.md)
import fs from 'node:fs';
import { at, finding, isMain, listFiles, read, readJson, shaText, type Finding } from './common.ts';

const LOCK = 'tools/verify/lock.json', LOG = 'docs/APPROVALS.md';
const guarded = (f: string) => f !== LOCK && (/^tools\/.*\.(ts|json)$/.test(f) || f === 'physics/ledger.json' || f === 'research/sources.json' || /^reference\/web\/(src\/|vendor\/three)/.test(f) || f === 'package.json' || f === 'launcher/test.ps1');
export type Lock = Record<string, string>;
export const currentLock = (): Lock => Object.fromEntries(listFiles().filter(guarded).map(f => [f, shaText(read(f))]));
export function checkLock(saved: Lock, now: Lock): Finding[] {
  const names = [...new Set([...Object.keys(saved), ...Object.keys(now)])].sort();
  return names.filter(f => saved[f] !== now[f]).map(f => finding('L1', `${f} was ${!now[f] ? 'deleted' : !saved[f] ? 'added' : 'changed'} without approval`));
}
export const savedLock = (): Lock => fs.existsSync(at(LOCK)) ? readJson<Lock>(LOCK) : {};
if (isMain(import.meta.url)) {
  const changed = checkLock(savedLock(), currentLock());
  if (process.argv[2] === 'approve') {
    const reason = process.argv[3]?.trim() ?? '';
    if (reason.length < 20) { console.error('Give a real reason: what changed, why, and who agreed.'); process.exit(1); }
    if (!changed.length) { console.log('Nothing to approve.'); process.exit(0); }
    const files = changed.map(c => c.msg.split(' ')[0]), shown = files.slice(0, 12).join(', ') + (files.length > 12 ? ` and ${files.length - 12} more` : '');
    fs.writeFileSync(at(LOCK), JSON.stringify(currentLock(), null, 1) + '\n');
    fs.appendFileSync(at(LOG), `\n## ${new Date().toISOString().slice(0, 10)}\n${reason}\n\nFiles: ${shown}\n`);
    console.log(`Approved ${files.length} files. Logged in ${LOG}.`);
  } else { for (const c of changed) console.log(`  ${c.code} ${c.msg}`); console.log(changed.length ? `${changed.length} unapproved changes` : 'No unapproved changes.'); process.exit(changed.length ? 1 : 0); }
}
