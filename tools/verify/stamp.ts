// Ties dist/UncivilizedGame.exe to the sources it was built from. Only build.ps1 runs this, right after compiling.
import fs from 'node:fs';
import { at, finding, isMain, listFiles, readJson, sha, type Finding } from './common.ts';

export interface Stamp { sources: string; exe: string }
const built = /^(game\/|launcher\/|assets\/|build\.ps1$)/;
export const currentStamp = (): Stamp => ({
  sources: sha(listFiles().filter(f => built.test(f)).map(f => `${f} ${sha(fs.readFileSync(at(f)))}`).join('\n')),
  exe: fs.existsSync(at('dist/UncivilizedGame.exe')) ? sha(fs.readFileSync(at('dist/UncivilizedGame.exe'))) : 'missing',
});
export function checkStamp(saved: Stamp | null, now: Stamp): Finding[] {
  if (!saved) return [finding('B1', 'there is no build stamp: run build.ps1')];
  const out: Finding[] = [];
  if (saved.exe !== now.exe) out.push(finding('B2', 'the game executable is not the one build.ps1 produced'));
  if (saved.sources !== now.sources) out.push(finding('B3', 'the sources changed after the last build, so the executable being tested is out of date'));
  return out;
}
export const savedStamp = (): Stamp | null => fs.existsSync(at('build/stamp.json')) ? readJson<Stamp>('build/stamp.json') : null;
if (isMain(import.meta.url)) fs.writeFileSync(at('build/stamp.json'), JSON.stringify(currentStamp()));
