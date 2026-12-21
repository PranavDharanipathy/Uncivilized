// Lab experiments: measure the running game and compare it with real-world formulas worked out here, independently of the game's code.
// These use lab powers (teleport, set the clock), so they show that a mechanism is right, never that the game can be played.
import assert from 'node:assert/strict';
import fs from 'node:fs';
import path from 'node:path';
import { test } from 'node:test';
import { Lab, root, type State } from './driver.ts';

const G = 9.80665, DEG = Math.PI / 180;
const results: { name: string; measured: number; expected: number; unit: string; error: number; limit: number }[] = [];
function compare(name: string, measured: number, expected: number, unit: string, limit: number) {
  const error = Math.abs(measured - expected) / Math.max(Math.abs(expected), 1e-9);
  results.push({ name, measured, expected, unit, error, limit });
  assert.ok(error <= limit, `${name}: measured ${measured.toFixed(4)} ${unit}, expected ${expected.toFixed(4)} (${(error * 100).toFixed(1)}% off, limit ${limit * 100}%)`);
}
async function experiment(name: string, body: (g: Lab) => Promise<void>) {
  await test(name, { timeout: 120_000 }, async () => { const g = await Lab.open(); try { await body(g); } finally { await g.close(); } });
}

await experiment('lab: free fall follows gravity with quadratic air drag', async g => {
  g.send('start free'); g.send('teleport -95 45 62 0'); await g.step(1);   // 40 m above the lake, nothing in the way
  const y0 = g.s.body[1], v0 = g.s.vel[1], t0 = g.s.t; await g.step(90); const t = g.s.t - t0;
  const vt = Math.sqrt(7 * G / 0.08), u = Math.atanh(-v0 / vt);   // 7 kg, drag 0.08 v^2
  compare('fall distance', y0 - g.s.body[1], vt * vt / G * Math.log(Math.cosh(G * t / vt + u) / Math.cosh(u)), 'm', 0.01);
  compare('fall speed', -g.s.vel[1], vt * Math.tanh(G * t / vt + u), 'm/s', 0.01);
});

await experiment('lab: a hanging body swings with the period of a real pendulum', async g => {
  g.send('start vines'); g.keys('Q', 'E'); await g.wait(1);
  for (let i = 0; i < 200 && g.s.swingAmp < 22; i++) { g.keys('Q', 'E', 'W'); await g.step(2); }
  g.keys('Q', 'E'); await g.wait(1);
  const crossings: number[] = [], lengths: number[] = []; let last: State = g.s, amp = 0;
  for (let i = 0; i < 1200 && crossings.length < 7; i++) {
    await g.step(1); const off = (s: State) => s.body[0] - s.pivot[0];
    if (off(last) < 0 !== off(g.s) < 0) { const f = off(last) / (off(last) - off(g.s)); crossings.push(last.t + f * (g.s.t - last.t)); }
    if (crossings.length) { lengths.push(Math.hypot(...g.s.body.map((v, k) => v - g.s.pivot[k]))); amp = Math.max(amp, g.s.swingAmp); } last = g.s;
  }
  assert.ok(crossings.length >= 7, 'it keeps swinging');
  const L = lengths.reduce((a, b) => a + b) / lengths.length, a = amp * DEG, period = (crossings[6] - crossings[0]) / 3;
  compare('pendulum period', period, 2 * Math.PI * Math.sqrt(L / G) * (1 + a * a / 16), 's', 0.04);
});

await experiment('lab: a swing left alone never gains energy', async g => {
  g.send('start vines'); g.keys('Q', 'E'); await g.wait(0.5); g.keys('Q', 'E', 'W'); await g.until(s => s.swingAmp > 45, 10); g.keys('Q', 'E'); await g.wait(0.3);
  const start = g.s.swingAmp; let peak = 0; for (let i = 0; i < 60; i++) { await g.step(10); peak = Math.max(peak, g.s.swingAmp); }
  assert.ok(peak <= start + 1.5, `amplitude rose from ${start} to ${peak}`); assert.ok(g.s.swingAmp < start, 'it slowly dies down');
});

await experiment('lab: the sun is where astronomy puts it', async g => {
  g.send('start free');
  for (const hour of [6, 8, 10, 12, 15, 17]) {   // latitude 10 N, solar declination -4
    g.send(`set hour ${hour}`); await g.step(2); const h = (hour - 12) * 15 * DEG, lat = 10 * DEG, dec = -4 * DEG;
    const want = Math.asin(Math.sin(lat) * Math.sin(dec) + Math.cos(lat) * Math.cos(dec) * Math.cos(h)) / DEG;
    assert.ok(Math.abs(g.s.sunElev - want) < 0.01, `${hour}:00 sun at ${g.s.sunElev}, expected ${want}`);
      if (hour === 12) compare('noon sun elevation', g.s.sunElev, want, 'deg', 0.001);
  }
});

await experiment('lab: a body lighter than water floats and settles', async g => {
  g.send('start free'); g.send('teleport -95 5 62 0'); await g.wait(8);
  assert.equal(g.s.move, 'swim'); assert.ok(Math.abs(g.s.vel[1]) < 0.15, `still bobbing at ${g.s.vel[1]} m/s`);
    assert.ok(Math.abs(g.s.headDepth) < 0.3, `head is ${g.s.headDepth} m under`);
});

await experiment('lab: holding Space rises faster than one stroke', async g => {   // one press gives a stroke, so only the difference proves the hold
  const rise = async (hold: boolean) => {
    g.send('start free'); g.send('teleport -95 0.5 62 0'); await g.wait(1.5); assert.equal(g.s.move, 'swim'); const y = g.s.body[1];
    g.key('Space', true); await g.step(3); if (!hold) g.key('Space', false); await g.wait(1.2); g.key('Space', false); return g.s.body[1] - y;
  };
  const tap = await rise(false), hold = await rise(true); assert.ok(g.s.headDepth > 0.35, `still under water (${g.s.headDepth})`);
  assert.ok(hold > tap + 0.4, `held: rose ${hold.toFixed(2)} m, tapped: ${tap.toFixed(2)} m`);
});

await experiment('lab: survival rules for lake water, nightfall and drowning', async g => {
  g.send('start survival'); g.send('teleport -90 -999 25 180'); await g.step(2);
  await g.until(s => s.move === 'swim', 8, s => { g.lookAt([-95, s.pos[1], 62], 8); g.key('W', true); }); assert.equal(g.s.move, 'swim');
  g.keys(); await g.wait(1); const w = g.s.water; await g.tap('R'); assert.ok(g.s.water > w + 8, 'lake water quenches thirst');
  g.send('set time 18.4'); await g.wait(25); assert.ok(g.s.sunElev < 0, 'the sun sets');
  g.send('set oxy 0.02'); g.keys('W'); assert.ok(await g.until(s => !s.alive, 40, s => g.look(s.yaw, -60, 8)), 'running out of air is fatal');
  g.keys(); await g.wait(2); assert.equal(g.s.screen, 'dead');
});

await experiment('lab: a vine stretches and bounces like a spring', async g => {
  const K = 620, M = 7;   // the stiffness the physics ledger declares, and the monkey's mass
  g.send('start vines'); g.keys('Q', 'E'); let peak = 0; const late: number[] = [];
  for (let i = 0; i < 420; i++) { await g.step(1); peak = Math.max(peak, g.s.vineStretch); if (i > 360) late.push(g.s.vineStretch); }
  const rest = late.reduce((a, b) => a + b) / late.length; compare('vine sag', rest, M * G / K, 'm', 0.05);
  assert.ok(peak > rest * 1.15, `catching it should overshoot (${peak.toFixed(3)} against ${rest.toFixed(3)} m)`);
  assert.ok(Math.max(...late) - Math.min(...late) < 0.02, 'and then settle');
});

// regression: the body used to drag the view off the trunk, and "up" was then no longer up. These two trees are where it stalled.
await experiment('lab: a climber never gets stuck below the top of a tree', async g => {
  g.send('start free'); g.send('set hour 11'); await g.step(5); const stuck: string[] = [];
  for (const [x, z, r, height] of [[0, -6, 0.45, 13], [-18.6, 15.2, 0.36, 15]]) for (let side = 0; side < 360; side += 45) {
    const a = side * DEG, d = r + 0.55, toTrunk = (s: State) => (Math.atan2(x - s.body[0], s.body[2] - z) / DEG + 360) % 360;
    g.keys(); g.send(`teleport ${x + Math.sin(a) * d} -999 ${z + Math.cos(a) * d} ${side}`); await g.step(10); const y0 = g.s.body[1];
    for (let k = 0; k < 25; k++) { g.lookAt([x, g.s.pos[1] + 0.3, z]); await g.step(1); }
    g.keys('F'); await g.wait(0.5); for (let k = 0; k < 30; k++) { g.look(toTrunk(g.s), 65, 8); await g.step(1); }
    g.keys('F', 'W'); let best = g.s.body[1], still = 0;
    while (still < 45) { await g.step(2); if (g.s.body[1] > best + 0.05) { best = g.s.body[1]; still = 0; } else still++; }
    if (Math.abs(g.s.pitch - 65) > 4) stuck.push(`tree at ${x},${z} from ${side}: the view was dragged from 65 to ${g.s.pitch.toFixed(0)} degrees`);   // the cause of the old stall
    if (best - y0 < height - 1.5) stuck.push(`tree at ${x},${z} from ${side}: ${(best - y0).toFixed(1)} of ${height} m`);
  }
  assert.deepEqual(stuck, []);
});

// ---- the wider world. `set wind 0` stills the air where wind is not what is being measured.
const at = (p: { x: number; y: number; z: number }) => `${p.x} ${p.y} ${p.z}`;

await experiment('lab: a branch bends like a tapering beam, and breaks when the wood is overstressed', async g => {
  const E = 0.9e9, STRENGTH = 52e6;   // the values the physics ledger declares
  g.send('start free'); g.send('set wind 0'); await g.step(240); const rest = await g.probe('seg B1'), L = rest.len, r = rest.r, I = Math.PI * r ** 4 / 4;
  let sum = 0; for (let i = 0; i < 2000; i++) { const u = (i + 0.5) / 2000; sum += u * u / (0.2 + 0.8 * u) ** 4 / 2000; }   // deflection of a cantilever that thins to a fifth
  g.send('push B1 1 20'); await g.step(900); const bent = await g.probe('seg B1'); compare('branch sag, 20 kg', rest.by - bent.by, 20 * G * L ** 3 * sum / (E * I), 'm', 0.06);
  const breaks = STRENGTH * I / (L * r) / G; g.send(`push B1 1 ${breaks * 0.8}`); await g.step(400);
    assert.equal((await g.probe('seg B1')).gone, false, 'it holds at 80% of its strength');
  g.send(`push B1 1 ${breaks * 1.25}`); await g.step(400); assert.equal((await g.probe('seg B1')).gone, true, 'and breaks at 125%');
});

await experiment('lab: wind follows the logarithmic profile and drops in the lee of a boulder', async g => {
  g.send('start free'); await g.step(30); const land = await g.probe('land'), x = (land.x + land.fx) / 2 , z = (land.z + land.fz) / 2; g.send(`teleport ${x} -999 ${z} 0`);
    await g.step(20);
  // the crest of the open sandbar
  let best = { h: -99, x, z }; for (let d = -60; d <= 60; d += 4) { const ux = land.z - land.fz, uz = land.fx - land.x, n = Math.hypot(ux, uz), px = x + ux / n * d,
    pz = z + uz / n * d, c = await g.probe(`clime ${px} ${pz}`); if (c.h > best.h) best = { h: c.h, x: px, z: pz }; }
  const s = async (up: number) => (await g.probe(`wind ${best.x} ${best.h + up} ${best.z}`)).shelter as number, Z0 = 0.04;
  compare('wind at 3 m over 9 m', await s(3) / await s(9), Math.log(1 + 3 / Z0) / Math.log(1 + 9 / Z0), '', 0.03);
  const rock = [-24, 5], y = (await g.probe('clime -24 5')).h + 0.6, w = await g.probe(`wind -24 ${y + 3} 5`), n = Math.hypot(w.x, w.z),
    side = (k: number) => g.probe(`wind ${rock[0] + w.x / n * k} ${y} ${rock[1] + w.z / n * k}`);
  const lee = (await side(1.7)).shelter, front = (await side(-1.7)).shelter; assert.ok(lee < front * 0.6, `behind the boulder ${lee}, in front of it ${front}`);
});

await experiment('lab: the moon goes through its phases', async g => {
  g.send('start free'); for (const day of [0, 4, 8, 12, 17, 24]) {
    g.send(`set day ${day}`); g.send('set hour 12'); await g.step(2); const m = await g.probe('moon'), phase = ((day + 9) % 29.530589) / 29.530589 * 2 * Math.PI,
      want = (1 - Math.cos(phase)) / 2;
    assert.ok(Math.abs(m.lit - want) < 0.04, `day ${day}: ${m.lit} lit, expected ${want}`);
  }
});

await experiment('lab: raindrops fall at realistic terminal speeds', async g => {
  // figures from source rain-wiki
  for (const [mm, speed] of [[0.5, 2], [5, 9]]) compare(`${mm} mm raindrop`, (await g.probe(`drop ${mm}`)).v, speed, 'm/s', 0.05);
});

await experiment('lab: a fall hurts a jaguar as it hurts a monkey', async g => {
  const drop = async (height: number) => { g.send('start free'); g.send('set wind 0'); await g.step(5); const h = (await g.probe('clime 20 2')).h;
    g.send(`beast 0 20 ${h + height} 2`); await g.step(150); return (await g.probe('beast 0')).health as number; };
  const low = await drop(2), high = await drop(13); assert.equal(low, 100, 'a 2 m drop is nothing to a cat'); assert.ok(high < 80, `13 m left it at ${high}`);
});

await experiment('lab: blood spreads through water by diffusion', async g => {
  // still water: the pond
  const D = 0.012, S0 = 0.02; g.send('start free'); await g.step(5); g.send('blood -10 7.5 9 50'); await g.step(600); const a = (await g.probe('scent -10 7.5 9')).ml;
    await g.step(3000); const b = (await g.probe('scent -10 7.5 9')).ml;
  compare('dilution from 10 s to 60 s', b / a, ((S0 + 2 * D * 10) / (S0 + 2 * D * 60)) ** 1.5, '', 0.03);
});

await experiment('lab: a shark follows blood to its source', async g => {
  g.send('start survival'); await g.step(5); const spot = { x: 420, y: -2, z: 420 }; g.send('teleport 420 0 480 0'); await g.step(5); g.send(`blood ${at(spot)} 400`);
    await g.step(120); g.send(`beast 7 ${spot.x - 4} -2 ${spot.z + 3}`); await g.step(5); const away = async () => { const s = await g.probe('beast 7');
    return Math.hypot(s.x - spot.x, s.z - spot.z); };
  let closest = await away(); const from = closest; for (let i = 0; i < 30; i++) { g.send(`blood ${at(spot)} 30`); await g.step(20); closest = Math.min(closest, await away()); }
    assert.ok(closest < from * 0.5, `from ${from.toFixed(1)} m to ${closest.toFixed(1)} m`);
  assert.ok(g.s.events.some(e => e.type === 'shark_scent'), 'it noticed the blood, not the swimmer');
});

await experiment('lab: one kind of country turns into the next gradually', async g => {
  g.send('start free'); await g.step(5); const land = await g.probe('land'), seen = new Set<string>(); let last: number[] | null = null, jump = 0;
  for (let d = 0; d < 6000; d += 10) { const c = await g.probe(`clime ${land.x - d * 0.72} ${land.z - d * 0.69}`); if (c.h < 2) { last = null; continue; }
    if (Math.max(...c.w) > 0.6) seen.add(c.bio); if (last) jump = Math.max(jump, ...c.w.map((v: number, i: number) => Math.abs(v - last![i]))); last = c.w; }
  assert.ok(seen.size >= 5, `only ${[...seen]}`); assert.ok(jump < 0.3, `a biome changed by ${(jump * 100).toFixed(0)}% within ten metres`);
});

await experiment('lab: snow comes and goes with the seasons in the north, and never in the tropics', async g => {
  g.send('start free'); await g.step(5); const cold = await g.probe('find Taiga'), snow = async (day: number, x: number, z: number) => { g.send(`set day ${day}`); await g.step(1);
    return (await g.probe(`clime ${x} ${z}`)).snow as number; };
  const winter = await snow(1, cold.x, cold.z), summer = await snow(13, cold.x, cold.z); assert.ok(winter > 0.8 && summer < 0.1, `winter ${winter}, summer ${summer}`);
    assert.equal(await snow(1, 0, 0), 0);
});

await experiment('lab: daylight fades inside a cave', async g => {
  g.send('start free'); await g.step(5); for (const k of [0, 5, 20]) { const c = await g.probe(`cave ${k}`);
    assert.ok(c.shade > 0.85 && Math.abs(c.shade - (1 - Math.exp(-(c.depth - 2) / 6.5))) < 0.06, `cave ${k}: ${c.shade} at ${c.depth} m`); }
});

await experiment('lab: wounds bleed and mend, a lost limb stays lost, and the right plant helps', async g => {
  g.send('start survival'); g.send('set wind 0'); await g.step(10); g.send('wound 0 2 0.8'); g.send('wound 0 4 0.5'); await g.step(2); const hurt = await g.probe('body');
    assert.ok(hurt.bleed > 0.5 && hurt.use[2] < 0.5 && hurt.legs < 0.85, JSON.stringify(hurt));
  g.send('treat 7'); await g.step(1); assert.ok((await g.probe('body')).bleed < hurt.bleed * 0.5, 'yarrow slows the bleeding'); g.send('set health 100'); g.send('wound 0 2 1');
    g.send('wound 0 2 1'); await g.step(2); const lost = await g.probe('body'); assert.equal(lost.lost, 1, 'a limb bitten to pieces is lost');
  g.send('ill 0.5 0.5 0.5 0'); g.send('treat 8'); g.send('treat 4'); g.send('treat 6'); await g.step(1);
    assert.ok((await g.probe('body')).ill.slice(0, 3).every((v: number) => v < 0.05), 'turmeric, bitterleaf and cinchona each cure their own illness');
  for (let i = 0; i < 12; i++) { g.send('set health 100'); await g.step(300); } const later = await g.probe('body');
    assert.ok(later.use[4] > lost.use[4] + 0.1 || later.use[4] === 1, 'the hurt leg mends'); assert.equal(later.use[2], 0, 'the lost arm does not');
});

await experiment('lab: the eye is never inside its own body', async g => {
  let worst = 0; const watch = async (frames: number, pitch: number) => { for (let i = 0; i < frames; i++) { g.look(g.s.yaw + 3, pitch, 6); await g.step(1);
    worst = Math.max(worst, (await g.probe('eye')).inside); } };
  g.send('start free'); await g.step(10); await watch(60, -85); g.keys('W'); await watch(40, -60); g.keys();
  g.send('start canopy'); g.keys('Q', 'E'); await g.wait(0.5); await watch(60, -80); await watch(30, 70); g.keys();
  g.send('tree 3 0'); await g.step(5); g.keys('F'); await watch(30, 40); g.keys('F', 'W'); await watch(60, -70); g.keys();
  assert.ok(worst <= 0, `the eye went ${(worst * 100).toFixed(1)} cm inside the body`);
});

await experiment('lab: ripples spread across water at the speed of the waves', async g => {
  g.send('start free'); g.send('teleport -10 -999 1 0'); await g.step(30); g.send('probe stir -10 6.9 7'); await g.reply(); const peak = [{ t: 0, h: 0 }, {
    t: 0, h: 0 }], t0 = g.s.t;
  for (let i = 0; i < 150; i++) { await g.step(1); for (const [k, r] of [[0, 1], [1, 2]] as const) { const h = Math.abs((await g.probe(`ripple ${-10 + r} 7`)).h);
    if (h > peak[k].h) peak[k] = { t: g.s.t - t0, h }; } }
  assert.ok(peak[1].h > 0.001, 'a ring reached 2 m away'); compare('ripple speed', 1 / (peak[1].t - peak[0].t), 1.0, 'm/s', 0.25);
});

await experiment('lab: leaves give way, and the branch that carries them moves', async g => {
  const fall = async () => { g.send('start free'); g.send('set wind 0'); await g.step(120); const rest = (await g.probe('seg B1')).by; g.send(`teleport 4.9 ${rest + 3} -6 0`);
    let low = 0;
    for (let i = 0; i < 70; i++) { await g.step(1); low = Math.min(low, (await g.probe('seg B1')).by - rest); } return -low; };
  const moved = await fall(); assert.ok(moved > 0.01, `the branch moved only ${(moved * 100).toFixed(1)} cm as the body fell through its leaves`);
});

// ---- What the game costs the machine. The same tour on fixed settings, measured by the game itself (probe resources, held, cost) and held to the ceilings in
// tools/verify/budget.json. Ceilings only ever go down (npm run budget -- --tighten); raising one is loosening a check and needs the owner.
const BUDGET_FILE = path.join(root, 'tools', 'verify', 'budget.json'), measuredBudget: Record<string, Record<string, number>> = {};
async function budget(label: string, quality: string, size: string) {
  await test(`lab: ${label} graphics stays inside its memory, video-memory and processor budget`, { timeout: 180_000 }, async () => {
    const g = await Lab.open({ size });
    try {
      // deep in the rainforest
      g.send(`set quality ${quality}`); await g.step(30); g.send('start free'); await g.step(120); g.send('teleport -740 -999 -362 0'); await g.step(240);
      let cpu = Infinity; for (let k = 0; k < 3; k++) { await g.probe('cost'); await g.step(120); const c = await g.probe('cost'); cpu = Math.min(cpu, c.sim + c.wild + c.draw); }
      const held = await g.probe('held'), r = await g.probe('resources');
      const m = { cardHeldMB: Object.values(held as Record<string, number>).reduce((a, b) => a + b, 0), cardMB: r.vram, heapMB: r.heap, memoryMB: r.ram, cpuMs: cpu };
      measuredBudget[label] = m; fs.mkdirSync(path.join(root, 'reports'), { recursive: true });
      const file = path.join(root, 'reports', 'budget.json'), all = fs.existsSync(file) ? JSON.parse(fs.readFileSync(file, 'utf8')) : {};
      all[label] = m; fs.writeFileSync(file, JSON.stringify(all, null, 1));
      const limits = (fs.existsSync(BUDGET_FILE) ? JSON.parse(fs.readFileSync(BUDGET_FILE, 'utf8')) : {})[label];
      assert.ok(limits, `no budget for ${label}: run npm run budget -- --tighten`);
      for (const [k, v] of Object.entries(m)) assert.ok(v <= limits[k], `${label} ${k}: ${v.toFixed(2)} is over its budget of ${limits[k]}`);
    } finally { await g.close(); }
  });
}
await budget('Low', 'low', '800x500');
await budget('Ultra', 'ultra', '1600x900');

fs.mkdirSync(path.join(root, 'reports'), { recursive: true });
fs.writeFileSync(path.join(root, 'reports', 'physics.json'), JSON.stringify(results, null, 1));
for (const r of results) console.log(`${r.name.padEnd(22)} measured ${r.measured.toFixed(4)} ${r.unit}, theory ${r.expected.toFixed(4)}, off by ${(r.error * 100).toFixed(2)}%`);
