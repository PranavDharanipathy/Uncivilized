// Runs the original web game's own source headlessly (real three.js maths, stubbed DOM and WebGL) and returns the generated world
// and scripted physics runs in the same format as `UncivilizedGame.exe --parity`. This is the golden reference for the C++ port.
import fs from 'node:fs';
import path from 'node:path';
import vm from 'node:vm';

const web = path.join(import.meta.dirname, '..', 'reference', 'web');

export function reference(): string {
  const noop: any = new Proxy(function () {}, { get: (_t, k) => (k === Symbol.toPrimitive ? () => 0 : k === 'length' ? 0 : noop), apply: () => noop, set: () => true });
  const element = (): any => ({ style: {}, dataset: {}, classList: { add() {}, remove() {}, toggle() {} }, addEventListener() {}, querySelector: element, querySelectorAll: () => [], appendChild() {}, getContext: () => noop, width: 1, height: 1, innerHTML: '', firstChild: { style: {} } });
  const ctx: any = {
    console, Math: Object.create(Math, { random: { value: () => 0.5 } }), performance: { now: () => 0 }, setTimeout() {}, requestAnimationFrame() {}, addEventListener() {}, innerWidth: 1440, innerHeight: 900, devicePixelRatio: 1, navigator: {},
    matchMedia: () => ({ matches: false }), localStorage: { getItem: () => null, setItem() {} }, document: { getElementById: element, createElement: element, createElementNS: element, querySelectorAll: () => [], addEventListener() {}, body: element(), hasFocus: () => true },
  };
  ctx.window = ctx.self = ctx.globalThis = ctx; vm.createContext(ctx);
  vm.runInContext(fs.readFileSync(path.join(web, 'vendor', 'three.min.js'), 'utf8'), ctx);
  vm.runInContext(`THREE.WebGLRenderer = function () { return { shadowMap: {}, capabilities: { getMaxAnisotropy: () => 1 }, setSize() {}, setPixelRatio() {}, render() {} } }`, ctx);
  let src = fs.readdirSync(path.join(web, 'src')).filter(f => f.endsWith('.js')).sort().map(f => fs.readFileSync(path.join(web, 'src', f), 'utf8') + `\n;__mark(${JSON.stringify(f)}, seed);`).join('\n');
  src = src.slice(0, src.indexOf('/* ================= main loop'));   // the render loop is not needed
  const seeds: Record<string, number> = {}; ctx.__mark = (f: string, s: number) => { seeds[f] = s; };
  src = src.replace('/* ================= world meshes', ';__mark("world", seed);\n/* ================= world meshes');
  const test = `
  const out = []; const num = v => String(+(+v).toPrecision(15));
  let hs = 0; for (const h of HG) hs += h; const t = ['terrain', num(hs)]; for (let k = 0; k < HG.length; k += 23011) t.push(num(HG[k])); out.push(t.join(' '));
  let ss = 0, bs = 0; for (const s of segs) ss += s.a.x + s.a.y * 2 + s.a.z * 3 + s.b.x * 5 + s.b.y * 7 + s.b.z * 11 + s.r; for (const [p, r] of blobs) bs += p.x + p.y * 2 + p.z * 3 + r;
  __out.head = out; __out.counts = ['counts', segs.length, blobs.length, PALMS.length, BPLANTS.length, BOULDERS.length].join(' '); __out.sums = ['segsum ' + num(ss), 'blobsum ' + num(bs)];
  const runs = []; const reset = () => { Object.assign(IN, { lx: 0, ly: 0, hold: [false, false, false, false], src: [0, 0, 0, 0], jump: false, jumpHeld: false, release: false, sprint: false, brach: false, yawD: 0, pitD: 0 }); };
  const run = (name, secs, f) => { const o = ['run', name], n = secs * 240 | 0; reset(); P.rear = 0; P.rel.copy(neckFrame(_nf).invert().multiply(P.gaze));  /* the original leaks the rearing pose across spawns; the port resets it */ head.copy(P.x); for (let i = 0; i < n; i++) { if (i % 4 === 0) { updateGaze(IN.yawD, IN.pitD, 0, false, 1 / 60); head.copy(i ? camera.position : P.x) } IN.jump = false; f(i / 240); step(H_STEP); gameTime += H_STEP; if (i % 4 === 3) { updateVines(1 / 60); updateCamera(1 / 60) } if (i % 30 === 29) o.push(num(P.x.x), num(P.x.y), num(P.x.z)) } o.push(P.mode); runs.push(o.join(' ')) };
  const once = (t, at) => t >= at && t < at + 0.004, hands = () => { IN.hold = [true, true, false, false] };
  gameTime = 0; MISSIONS.training.spawn(); run('walk_jump', 3, t => { IN.ly = 1; IN.sprint = t > 1; IN.jump = once(t, 2) });
  MISSIONS.canopy.spawn(); run('bar_swing', 4, () => { hands(); IN.ly = 1 }); MISSIONS.canopy.spawn(); run('shimmy', 3, () => { hands(); IN.ly = 1; IN.sprint = IN.brach = true });
  MISSIONS.vines.spawn(); run('vine_leap', 4, t => { hands(); IN.ly = 1; IN.jump = once(t, 2.5) });
  spawn(new V(0, H(0, -5) + 0.5, -5), 0, 0.9); run('trunk_climb', 4, t => { IN.hold = [true, true, true, true]; IN.ly = t > 0.5 ? 1 : 0 });
  spawn(new V(POND.x, POND_Y - 0.1, POND.z), 1, -0.6); run('swim_dive', 4, () => { IN.ly = 1 }); spawn(new V(JS.rock.x, JS.rock.y + 3, JS.rock.z), 0.5, 0); run('boulder_drop', 3, () => { IN.lx = 0.5 });
  __out.runs = runs;`;
  ctx.__out = {}; vm.runInContext(`(()=>{'use strict';\n${src}\n${test}\n})()`, ctx);
  const o = ctx.__out; return [...o.head, `seed_textures ${seeds['01_core.js']}`, `seed_world ${seeds['world']}`, o.counts, ...o.sums, `seed_meshes ${seeds['03_world.js']}`, `seed_all ${seeds['07_creatures.js']}`, ...o.runs].join('\n');
}
