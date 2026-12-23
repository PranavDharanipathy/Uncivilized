// Project analytics.   npm run analyze                    print the current state
//                      npm run analyze -- --bench --save   also measure frame rate, and append to analytics/history.jsonl
import fs from 'node:fs';
import { Lab } from './driver.ts';
import { at, listFiles, read, readJson } from './verify/common.ts';
import { EVIDENCE } from './verify/evidence.ts';
import type { Ledger, Source } from './verify/ledger.ts';

const code = listFiles().filter(f => /^(game|launcher|tools)\//.test(f) && /\.(cpp|h|hlsl|cs|ts)$/.test(f)), count = (a: string[]) => a.reduce((o, k) => ({ ...o, [k]: (o[k] ?? 0) + 1 }), {} as Record<string, number>);
const modules = code.map(f => { const text = read(f), lines = text.split('\n'); return { file: f, lines: lines.length, kb: +(text.length / 1024).toFixed(1), long: lines.filter(l => l.length > 180).length, includes: [...text.matchAll(/^#include "([^"]+)"/gm)].map(m => m[1]) }; });
const usedBy = count(modules.flatMap(m => m.includes)), ledger = readJson<Ledger>('physics/ledger.json'), sources = readJson<Source[]>('research/sources.json');
const report = (name: string): any => { try { return readJson(`reports/${name}`); } catch { return null; } };
const size = (f: string) => fs.existsSync(at(f)) ? Math.round(fs.statSync(at(f)).size / 1024) : 0, verify = report('verify.json');
const m: Record<string, unknown> = {
  date: new Date().toISOString().slice(0, 10), codeKb: Math.round(modules.reduce((a, x) => a + x.kb, 0)), longLines: modules.reduce((a, x) => a + x.long, 0), gameExeKb: size('dist/MonkeyGame.exe'), playerTests: Object.keys(EVIDENCE).length,
  physicsConstants: count(ledger.entries.map(e => e.status)), sourceGrades: count(sources.map(s => s.grade)), lastVerify: verify ? { when: verify.when, verdict: verify.verdict, seconds: Object.fromEntries(verify.rows.map((r: any) => [r.stage, r.seconds])) } : 'never run',
};
if (process.argv.includes('--bench')) {   // the GPU changes clock speed by itself, so one reading means little
  const g = await Lab.open({ size: '1920x1080', draw: true }), fps: number[] = []; g.send('set quality ultra'); g.send('start canopy'); await g.step(60);
  for (let i = 0; i < 15; i++) fps.push((await g.bench(200)).fps);
  fps.sort((a, b) => a - b); m.ultra1080p = { medianFps: fps[7], lowest: fps[0], highest: fps[14], runs: fps.length, gpu: g.s.gpu }; await g.close();
}
console.log('Largest modules (KB, lines, lines over 180 characters, files that include its header)');
for (const x of [...modules].sort((a, b) => b.kb - a.kb).slice(0, 10)) console.log(`  ${x.file.padEnd(32)} ${String(x.kb).padStart(5)} ${String(x.lines).padStart(5)} ${String(x.long).padStart(4)} ${String(usedBy[x.file.split('/').at(-1)!.replace('.cpp', '.h')] ?? 0).padStart(4)}`);
console.log(JSON.stringify(m, null, 1));
if (process.argv.includes('--save')) { fs.mkdirSync(at('analytics'), { recursive: true }); fs.appendFileSync(at('analytics/history.jsonl'), JSON.stringify(m) + '\n'); console.log('Saved to analytics/history.jsonl'); }
