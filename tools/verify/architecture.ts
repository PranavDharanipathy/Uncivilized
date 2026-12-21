// Structure rules: languages, no browser, module layering, where system APIs may be used, and a ratchet on over-long lines.
import { finding, listFiles, read, readJson, type Finding } from './common.ts';

export interface Arch { includes: Record<string, string[]>; systemOnlyIn: Record<string, string[]>; maxLine: number; longLines: Record<string, number> }
export type Tree = Map<string, string>;
const CODE = /^(game|launcher|tools)\/.*\.(cpp|h|hlsl|cs|ts|ps1)$|^build\.ps1$/;
const BROWSER = /WebView2|CefSharp|libcef|ElectronApp|require\(['"]electron|msedge\.exe|chrome\.exe|mshtml|System\.Windows\.Forms\.WebBrowser/i;

export function checkArchitecture(tree: Tree, arch: Arch): Finding[] {
  const out: Finding[] = [];
  for (const [f, text] of tree) {
    if (/\.(py|pyw|ipynb)$/.test(f) || /^(requirements\.txt|pyproject\.toml)$/.test(f)) out.push(finding('A1', `${f}: Python is not allowed in this project`));
    if (!CODE.test(f)) continue;
    const self = f.startsWith('tools/verify/');
    if (!self && /\bpython3?\b(?!-)/i.test(text)) out.push(finding('A1', `${f} refers to Python`));
    if (!self && BROWSER.test(text)) out.push(finding('A2', `${f} uses a browser engine: ${text.match(BROWSER)![0]}`));
    const name = f.split('/').at(-1)!;
    if (f.startsWith('game/src/')) {
      const allowed = arch.includes[name];
      if (!allowed) out.push(finding('A3', `${f} has no entry in architecture.json: decide which layer it belongs to`));
      else for (const m of text.matchAll(/^#include "([^"]+)"/gm)) if (!allowed.includes(m[1])) out.push(finding('A4', `${f} may not include ${m[1]}`));
      for (const [api, files] of Object.entries(arch.systemOnlyIn)) if (new RegExp(`#include <${api}`).test(text) && !files.includes(name)) out.push(finding('A5', `${f} uses ${api}; only ${files} may`));
    }
    if (f.startsWith('game/') && !f.endsWith('geo.cpp') && !f.endsWith('gfx.h')) {   // everything in the world is solid: no flat cards, no pictures of leaves
      if (/alpha_?test|alphaCut|\bdiscard\b/i.test(text)) out.push(finding('A7', `${f} cuts shapes out of a picture; build them as geometry (foliage.h)`));
      const lines = text.split('\n');
      lines.forEach((l, i) => {
        if (/\bg(Plane|Circle)\(/.test(l) && !/surface:/.test(l + (lines[i - 1] ?? '')))
          out.push(finding('A7', `${f}:${i + 1} draws a flat shape; make it solid, or say why in a "surface:" comment`));
      });
    }
    const long = text.split('\n').filter(l => l.length > arch.maxLine).length, budget = arch.longLines[f] ?? 0;
    if (long > budget) out.push(finding('A6', `${f} has ${long} lines over ${arch.maxLine} characters (limit ${budget}; it may only go down)`));
  }
  return out;
}
export const loadTree = (): Tree => new Map(listFiles().filter(f => !f.startsWith('reference/') && !f.startsWith('assets/')).map(f => [f, read(f)]));
export const checkArch = () => checkArchitecture(loadTree(), readJson<Arch>('tools/verify/architecture.json'));
