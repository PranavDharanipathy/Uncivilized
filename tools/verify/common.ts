import crypto from 'node:crypto';
import fs from 'node:fs';
import path from 'node:path';
import { root } from '../driver.ts';

/** One problem found by a check. `code` names the rule, so the self-test can prove that each rule fires. */
export interface Finding { code: string; msg: string }
export const finding = (code: string, msg: string): Finding => ({ code, msg });
export const at = (...p: string[]) => path.join(root, ...p);
export const read = (rel: string) => fs.readFileSync(at(rel), 'utf8');
export const readJson = <T>(rel: string): T => JSON.parse(read(rel)) as T;
export const sha = (data: string | Buffer) => crypto.createHash('sha256').update(data).digest('hex');
/** text files hash the same with either kind of line ending */
export const shaText = (s: string) => sha(s.replace(/\r\n/g, '\n'));

const SKIP = new Set(['.git', 'node_modules', 'build', 'dist', 'reports']);
export function listFiles(dir = ''): string[] {
  return fs.readdirSync(at(dir), { withFileTypes: true }).filter(e => !SKIP.has(e.name)).flatMap(e => {
    const rel = dir ? `${dir}/${e.name}` : e.name;
    return e.isDirectory() ? listFiles(rel) : [rel];
  }).sort();
}
export function writeReport(name: string, data: unknown) { fs.mkdirSync(at('reports'), { recursive: true }); fs.writeFileSync(at('reports', name), JSON.stringify(data, null, 1)); }
export const isMain = (url: string) => !!process.argv[1] && path.resolve(process.argv[1]) === path.resolve(new URL(url).pathname.replace(/^\/([A-Za-z]:)/, '$1'));
