// Lab experiments: measure the running game and compare it with real-world formulas worked out here, independently of the game's code.
// These use lab powers (teleport, set the clock), so they show that a mechanism is right, never that the game can be played.
import assert from 'node:assert/strict';
import fs from 'node:fs';
import os from 'node:os';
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

await experiment('lab: tall grass grows thick where the land dips and water gathers, in every open country', async g => {
  // Ground water and run-off gather in a long hollow, so its bed is too wet for most trees and the grass there stands tall and close (a dambo, a vlei, a wet meadow). The same
  // probe that counts tufts near a spot is read at nine spots on the bed and at nine beyond the hollow's end.
  g.send('start free'); await g.step(10);
  for (const [land, x, z] of [['savanna', -4114, 503], ['monsoon', -2291, -2532], ['temperate', -1723, -3125], ['cloud forest', -497, -4047], ['taiga', -3482, -3807]] as const) {
    const q = await g.probe(`hollow ${x} 60 ${z}`) as { x: number, z: number, ox: number, oz: number, mid: { cover: number }, out: { cover: number } }, bulk: number[] = [];
    for (const [px, pz] of [[q.x, q.z], [q.ox, q.oz]]) { g.send(`teleport ${px} -999 ${pz} 0`); await g.step(90); let sum = 0;
      for (let k = 0; k < 9; k++) sum += (await g.probe(`grass ${px + (k % 3 - 1) * 7} 2.6 ${pz + (Math.floor(k / 3) - 1) * 7}`) as { bulk: number }).bulk; bulk.push(sum); }
    assert.ok(bulk[0] > 1.8 * bulk[1], `${land}: the bed carries ${(bulk[0] / Math.max(bulk[1], 1)).toFixed(2)} times the grass of the land beyond it`);
    assert.ok(q.mid.cover < 0.1 && q.mid.cover <= q.out.cover, `${land}: trees keep off the wet bed (${q.mid.cover} against ${q.out.cover})`); }
});

await experiment('lab: a vine leans with the wind, and swings home at the rate of a hanging rope', async g => {
  // Still air pushes on nothing. In a wind the push is half rho C d u^2 per metre against a weight of rho_w pi r^2 g per metre, so a vine of length L hangs out by L times
  // their ratio: with fresh wood of 700 kg/m3 (C 1.2, air 1.2) the ratio is 0.000655 u^2 / (r g). A rope hung from one end swings at w = 1.2024 sqrt(g / L).
  type Vine = { n: number, x: number, y: number, z: number, tx: number, ty: number, tz: number, mx: number, my: number, mz: number, len: number, r: number };
  g.send('start vines'); g.send('set rain 0'); g.send('set wind 1'); await g.step(30); let pick = -1, v!: Vine; const me = g.s.pos;
  for (let k = 0; k < 200; k++) { const q = await g.probe('vine ' + k) as Vine; if (!q || q.len === undefined) break;
    const away = Math.hypot(q.x - me[0], q.z - me[2]); if (away > 2 && away < 30 && q.len < 12 && q.len > (v?.len ?? 3)) { v = q; pick = k; } }   /* not the one in hand */
  assert.ok(pick >= 0, 'a long free vine hangs near the start'); let ox = 0, oz = 0, px = 0, pz = 0, n = 0;
  for (let i = 0; i < 3000; i++) { await g.step(1); if (i < 300) continue;
    const q = await g.probe('vine ' + pick) as Vine, u = await g.probe(`wind ${q.mx} ${q.my} ${q.mz}`) as { x: number, z: number };
    const s = Math.hypot(u.x, u.z); ox += q.tx - q.x; oz += q.tz - q.z; px += s * u.x; pz += s * u.z; n++; }
  const lean = 0.000655 / v.r * v.len / G; compare('how far the wind holds the tip out', Math.hypot(ox, oz) / n, lean * Math.hypot(px, pz) / n, 'm', 0.15);
  g.send('set wind 0'); const at: number[] = []; let was = 0; const side = (q: Vine) => ((q.tx - q.x) * ox + (q.tz - q.z) * oz) / Math.hypot(ox, oz);
  for (let i = 0; i < 2400 && at.length < 5; i++) { await g.step(1); const d = side(await g.probe('vine ' + pick) as Vine);
    if (i > 60 && was > 0 !== d > 0) at.push(i + was / (was - d)); was = d; }
  assert.ok(at.length > 2, 'once the wind drops the vine swings through its rest'); const span = at.length - 1 - (at.length - 1) % 2;
  compare('time of one swing', (at[span] - at[0]) / 60 / (span / 2), 2 * Math.PI / (1.2024 * Math.sqrt(G / v.len)), 's', 0.06);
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
  let turn = 0; for (const [x, z, height] of await trunks(g, [[0, -6], [-14, 15], [-900, -600], [-1800, -3300]])) for (let side = 45 * (turn++ % 2); side < 360; side += 90) {
    const a = side * DEG, d = 1.1, toTrunk = (s: State) => (Math.atan2(x - s.body[0], s.body[2] - z) / DEG + 360) % 360;
    g.keys(); g.send(`teleport ${x + Math.sin(a) * d} -999 ${z + Math.cos(a) * d} ${side}`); await g.step(10); const y0 = g.s.body[1];
    for (let k = 0; k < 25; k++) { g.lookAt([x, g.s.pos[1] + 0.3, z]); await g.step(1); }
    g.keys('F'); await g.wait(0.5); for (let k = 0; k < 30; k++) { g.look(toTrunk(g.s), 65, 8); await g.step(1); }
    g.keys('F', 'W'); let best = g.s.body[1], still = 0;
    while (still < 45) { await g.step(2); if (g.s.body[1] > best + 0.05) { best = g.s.body[1]; still = 0; } else still++; }
    if (Math.abs(g.s.pitch - 65) > 4) stuck.push(`tree at ${x},${z} from ${side}: the view was dragged from 65 to ${g.s.pitch.toFixed(0)} degrees`);   // the cause of the old stall
    if (best - y0 < height * 0.85 - 0.5) stuck.push(`tree at ${x},${z} from ${side}: ${(best - y0).toFixed(1)} of ${height} m`);
  }
  assert.deepEqual(stuck, []);
});

// Where the tree nearest to each place stands, and how tall it is. Trees grow where the game puts them, so a test asks rather than assumes.
async function trunks(g: Lab, places: number[][]) {
  const out: number[][] = []; for (const [x, z] of places) { g.send(`teleport ${x} -999 ${z} 0`); await g.step(30); let best: any = null;
    for (let k = 0; k < 12 && !best; k++) { const t = await g.probe('tree ' + k); if (t.h > 11 && t.sp !== 'banyan') best = t; }
    assert.ok(best, `a tall tree stands near ${x}, ${z}`); out.push([best.x, best.z, best.h, best.r]); }
  return out;
}

// regression: looking up and holding W on a trunk used to carry the body round it, or off along the first branch a hand found.
await experiment('lab: looking up and climbing goes up the tree, not round it', async g => {
  g.send('start free'); g.send('set hour 11'); await g.step(5); const bad: string[] = []; let turnedAll = 0, runs = 0;
  for (const [x, z, tall] of await trunks(g, [[0, -6], [-14, 15]])) for (const [side, off, pitch] of [[20, 0, 60], [110, 25, 45], [200, -35, 70], [300, 12, 80]]) {
    const height = Math.min(tall * 0.85, 15), a = side * DEG, turn = (b: number) => ((b + 540) % 360) - 180, round = async (was = 0) => { const c = await g.probe('climb');
      return c.seg < 0 ? was : c.a as number; };   // round the wood in hand, which leans
    g.keys(); g.send(`teleport ${x + Math.sin(a) * 3.2} -999 ${z + Math.cos(a) * 3.2} ${side}`); await g.step(12); const y0 = g.s.body[1];
    g.keys('W', 'Shift'); await g.step(14); g.keys('W', 'Shift', 'F', 'Space'); await g.step(4); g.keys('W', 'F');   // run, jump at it and hold on
    let best = g.s.body[1], last = await round(), net = 0, lo = 0, hi = 0, turned = 0;
    for (let i = 0; i < 270 && best - y0 < height - 3; i++) { g.look(side + off, pitch, 8); await g.step(3); const b = await round(last);
      if (g.s.body[1] > y0 + 1.2) { net += turn(b - last); lo = Math.min(lo, net); hi = Math.max(hi, net); } last = b; if (g.s.body[1] > best) { best = g.s.body[1];
        turned = hi - lo; } }
    turnedAll += turned; runs++; if (best - y0 < height - 3) bad.push(`tree at ${x},${z} from ${side}: ${(best - y0).toFixed(1)} of ${height} m`);
    if (turned > 135) bad.push(`tree at ${x},${z} from ${side}: went ${turned.toFixed(0)} degrees round it`);
  }
  assert.deepEqual(bad, []); assert.ok(turnedAll / runs < 75, `went ${(turnedAll / runs).toFixed(0)} degrees round the trunk on average`);
});

// regression: with all four limbs on one leaning arm of a fork, or with one still on the boulder beside the tree, W while looking up did nothing at all.
await experiment('lab: a climber goes on past a leaning fork, and off a boulder on to the tree', async g => {
  g.send('start free'); g.send('set hour 11'); await g.step(5); const low: string[] = [];
  for (const [what, x, z, tall, side, off, pitch, least] of [['a forked acacia', -2400, -300, 9.26, 300, 12, 80, 0.4], ['a pine by a boulder', -3600, -4500, 14.51, 200, -35, 70,
    0.8]] as const) {
    g.keys(); g.send(`teleport ${x} -999 ${z} 0`); await g.step(20); let t: any;
    for (let k = 0; k < 40 && !t; k++) { const q = await g.probe('tree ' + k); if (q && Math.abs(q.h - tall) < 0.02) t = q; }
    assert.ok(t, `${what} ${tall} m tall stands near ${x}, ${z}`); const a = side * DEG;
    g.send(`teleport ${t.x + Math.sin(a) * 3.2} -999 ${t.z + Math.cos(a) * 3.2} ${side}`); await g.step(12); const y0 = g.s.body[1]; let best = y0, from = g.s.body, gone = 0;
    g.keys('W', 'Shift'); await g.step(14); g.keys('W', 'Shift', 'F', 'Space'); await g.step(4); g.keys('W', 'F');
    for (let i = 0; i < 300; i++) { g.look(side + off, pitch, 8); await g.step(3); best = Math.max(best, g.s.body[1]);
      // 1.2 s of climbing brings it to the fork; from there on it has to get somewhere
      if (i < 24) from = g.s.body; else gone = Math.max(gone, Math.hypot(...g.s.body.map((v, k) => v - from[k]))); }
    console.log(`${what}: ${(best - y0).toFixed(1)} of ${tall} m, ${gone.toFixed(1)} m on`); if (gone < 2) low.push(`${what}: stood still`);
      if (best - y0 < tall * least) low.push(`${what}: only ${(best - y0).toFixed(1)} of ${tall} m`);
  }
  assert.deepEqual(low, []);
});

// A great kapok stands on plank roots: walls of wood that a climber meets before the trunk. They have to lead up on to it.
await experiment('lab: the plank roots of a great tree lead a climber up on to its trunk', async g => {
  g.send('start free'); g.send('set hour 11'); g.send('teleport -900 -999 -600 0'); await g.step(30); const low: string[] = []; let great: any;
  for (let k = 0; k < 400 && !great; k++) { const q = await g.probe('tree ' + k); if (q && q.sp === 'kapok' && q.h > 40) great = q;
    } assert.ok(great, 'a great kapok stands in the rainforest');
  for (const side of [0, 135, 180, 315]) { const a = side * DEG, d = 4 + great.r;
    g.keys(); g.send(`teleport ${great.x + Math.sin(a) * d} -999 ${great.z + Math.cos(a) * d} ${side}`); await g.step(12); const y0 = g.s.body[1]; let best = y0;
    g.keys('W', 'F'); for (let i = 0; i < 260 && best < y0 + 12; i++) { g.look(side, i < 20 ? 10 : 70, 8); await g.step(3); best = Math.max(best, g.s.body[1]); }
    if (best < y0 + 12) low.push(`from ${side}: only ${(best - y0).toFixed(1)} m up`); }
  assert.deepEqual(low, []);
});

await experiment('lab: a trunk stops the body before the eye reaches the wood, and its bark slows a body that rubs past', async g => {
  g.send('start free'); g.send('set hour 11'); let near = 9; const left: number[] = [], [[tx, tz, , r]] = await trunks(g, [[0, -6]]);
  for (const side of [20, 140, 260]) for (const off of [0, r * 0.55]) {   // sprint straight at the trunk, then past it so that a shoulder rubs along the bark
    const a = side * DEG, x = tx + Math.sin(a) * 3.5 + Math.cos(a) * off, z = tz + Math.cos(a) * 3.5 - Math.sin(a) * off; g.keys(); g.send(`teleport ${x} -999 ${z} ${side}`);
      await g.step(15);
    g.keys('W', 'Shift'); let top = 0, low = 99; for (let i = 0; i < 40; i++) { await g.step(3); const v = Math.hypot(g.s.vel[0], g.s.vel[2]);
      top = Math.max(top, low === 99 ? v : 0);
      if (Math.hypot(g.s.body[0] - tx, g.s.body[2] - tz) < r + 0.5) low = Math.min(low, v); near = Math.min(near, (await g.probe('eye')).near); }
    if (off) left.push(low / top);
  }
  const corner = 0.035 * Math.hypot(1, Math.tan(57 * DEG) * Math.hypot(1, 0.625));   // the near edge of what the eye draws, at the corner of an 8:5 window
  assert.ok(near > corner * 0.95, `the eye came within ${near.toFixed(3)} m of the wood, and anything closer than ${corner.toFixed(3)} m is seen through`);
  assert.ok(Math.max(...left) < 0.15, `rubbing past a trunk left ${left.map(v => v.toFixed(2)).join(', ')} of the speed`);
});

await experiment('lab: limbs do not pass through each other, and crossed arms turn the body back', async g => {
  g.send('draw 1'); g.send('start free'); g.send('set wind 0'); g.send('teleport -95 -999 -20 0'); let worst = 0;
  const watch = async (n: number, each = () => {}) => { for (let i = 0; i < n; i++) { each(); await g.step(2); worst = Math.max(worst, (await g.probe('eye')).limbs); } };
  await g.step(30); g.keys('W'); await watch(50); g.keys('W', 'Shift'); await watch(40); g.keys('Q'); await watch(20); g.keys(); await g.tap('Ctrl'); g.keys('W');
    await watch(50); g.keys(); await g.tap('Ctrl');
  assert.ok(worst < 0.03, `on the move two limbs were ${(worst * 100).toFixed(1)} cm into each other`);
  g.send('start canopy'); g.keys('Q', 'E'); await g.wait(1); let last = g.s.yaw, net = 0; const add = () => { net += ((g.s.yaw - last + 540) % 360) - 180; last = g.s.yaw; };
  for (let k = 0; k < 90; k++) { g.look(g.s.yaw + 60, 0, 6); await g.step(4); add(); }   // hanging by both hands, keep turning the same way
  assert.ok(net > 120 && net < 190, `crossed arms should stop the turn at about half a circle, and it went to ${net.toFixed(0)} degrees`);
  const wound = net; for (let k = 0; k < 60; k++) { await g.step(4); add(); } assert.ok(g.s.grips[0] && g.s.grips[1], 'still holding');
  assert.ok(net < wound - 60, `hanging still, crossed arms should turn the body back (${wound.toFixed(0)} to ${net.toFixed(0)} degrees)`);
});

await experiment('lab: turning the chest and pushing the shoulder out makes a reaching arm longer', async g => {
  g.send('start free'); let far = 0;
  for (let d = 2.2; d > 0.6 && !far; d -= 0.02) { g.keys(); g.send(`teleport 0 -999 ${-6 + d} 0`); await g.step(12); g.lookAt([0, g.s.pos[1], -6]); await g.step(4); g.keys('Q');
    await g.step(24);
    if (g.s.grips[0]) far = d; }

  assert.ok(far > 1.79, `one hand reaches bark ${far.toFixed(2)} m from the middle of the trunk; with a stiff chest it was 1.76`);
});

await experiment('lab: crouching is a switch: lower, slower, and a deeper push for the jump', async g => {
  g.send('start free'); g.send('set wind 0'); g.send('teleport -4200 -999 600 0'); await g.step(60);
  const pace = async () => { g.keys('W'); await g.step(60); const a = g.s.body; await g.step(60); const b = g.s.body; g.keys(); await g.step(40);
    return Math.hypot(b[0] - a[0], b[2] - a[2]); };
  const high = async () => { const y = g.s.body[1]; g.tap('Space'); let top = y; for (let i = 0; i < 45; i++) { await g.step(1); top = Math.max(top, g.s.body[1]);
    } await g.step(40); return top - y; };
  const walk = await pace(), jump = await high(), stand = g.s.body[1]; g.tap('Ctrl'); await g.step(60);
  assert.ok(g.s.crouched && stand - g.s.body[1] > 0.07, `one press goes down and stays down (${(stand - g.s.body[1]).toFixed(3)} m lower)`);
  const creep = await pace(); assert.ok(g.s.crouched && creep < walk * 0.7, `crouched ${creep.toFixed(2)} m/s, walking ${walk.toFixed(2)}`);
  const spring = await high(); compare('jump out of a crouch', spring - jump, jump * 0.10 / 0.30, 'm', 0.1); assert.ok(!g.s.crouched, 'a jump stands the body up');
  g.tap('Ctrl'); await g.step(30); assert.ok(g.s.crouched); g.tap('Ctrl'); await g.step(40); assert.ok(!g.s.crouched && g.s.low < 0.05, 'a second press stands up again');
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

await experiment('lab: under a closed canopy the ground is litter, and grass keeps to the clearings', async g => {
  // Cause, not noise: the ground asks the same numbers that plant the trees how closed the canopy is, and grass grows where light reaches it.
  g.send('start free'); await g.step(5); const shut: number[] = [], open: number[] = [];
  for (let x = -1100; x <= -500; x += 24) for (let z = -700; z <= -150; z += 24) { const c = await g.probe(`clime ${x} ${z}`);
    if (c.bio !== 'Rainforest' || c.h < 3.5 || c.snow > 0) continue; if (c.cover > 0.9) shut.push(c.grass); else if (c.cover < 0.1) open.push(c.grass); }
  const mean = (a: number[]) => a.reduce((s, v) => s + v, 0) / a.length;
  assert.ok(shut.length >= 20 && open.length >= 5, `the rainforest has both thickets and clearings (${shut.length} closed spots, ${open.length} open)`);
  assert.ok(mean(shut) < 0.35 * mean(open), `grass under closed canopy ${mean(shut).toFixed(3)} against ${mean(open).toFixed(3)} in clearings`);
});

await experiment('lab: a pond shelves into its water: the ground rises gently through the waterline, with no step', async g => {
  // Still water has a shelving margin. Walk outward from the middle of each mid-sized lowland lake along sixteen bearings and measure the ground every half
  // metre for three metres either side of the waterline. A lake cut into the land as a box (the bed hollowed, the rim raised, as it was) shows up as a
  // riser: the ground climbs three quarters of a metre or more through the waterline on every bearing. A headland may be as steep as the land is, so the
  // typical shore is judged by the median, and every shore by its steepest half metre. Mountain lakes are left out because the land round them is steep
  // in its own right, and so is a bearing that meets a stream, whose cut bank is the stream's own shape.
  g.send('start free'); await g.step(5); const lakes: { y: number, x: number, z: number, area: number }[] = [];
  for (let k = 0; k < 400 && lakes.length < 8; k++) { const L = await g.probe(`lake ${k}`); if (!L || L.y === undefined) break;
    if (L.area >= 4000 && L.area <= 40000 && L.y < 40) lakes.push(L); }
  assert.ok(lakes.length >= 6, `the mainland has mid-sized lowland lakes to measure (${lakes.length})`);
  const h = async (x: number, z: number) => (await g.probe(`clime ${x} ${z}`)).h as number; let jump = 0, where = ''; const rise: number[] = [];
  for (const L of lakes) { if (await h(L.x, L.z) >= L.y) continue;
    for (let b = 0; b < 16; b++) { const ux = Math.cos(b * Math.PI / 8), uz = Math.sin(b * Math.PI / 8); let d = 0;
      while (d < 400 && await h(L.x + ux * (d + 4), L.z + uz * (d + 4)) < L.y) d += 4;
      if (d >= 400) continue; while (await h(L.x + ux * (d + 0.5), L.z + uz * (d + 0.5)) < L.y) d += 0.5;   // d: the last wet half metre
      if (d < 6) continue; let last = NaN, stream = false, worst = 0, at = 0, low = 0, high = 0;
      for (let s = d - 3; s <= d + 3.01 && !stream; s += 0.5) { const c = await g.probe(`clime ${L.x + ux * s} ${L.z + uz * s}`), y = c.h as number;
        stream = c.water === 'river'; if (Math.abs(y - last) > worst) { worst = Math.abs(y - last); at = s; }
        if (Math.abs(s - d + 1.5) < 0.01) low = y; if (Math.abs(s - d - 2) < 0.01) high = y; last = y; }
      if (stream) continue; rise.push(high - low);
      if (worst > jump) { jump = worst; where = `${(L.x + ux * at).toFixed(1)}, ${(L.z + uz * at).toFixed(1)}`; } } }
  assert.ok(rise.length >= 60, `enough bearings reach a shore without meeting a stream (${rise.length})`); rise.sort((a, b) => a - b);
  const typical = rise[rise.length >> 1]; console.log(`    typical rise through the waterline ${typical.toFixed(3)} m; steepest half metre ${jump.toFixed(3)} m at ${where}`);
  assert.ok(typical < 0.45, `the typical shore climbs ${typical.toFixed(3)} m from 1.5 m inside the waterline to 2 m outside it (limit 0.45)`);
  assert.ok(jump < 0.3, `steepest half metre within three metres of a waterline: ${jump.toFixed(3)} m at ${where} (limit 0.3)`);
});

await experiment('lab: dead leaves lie loose where the canopy sheds them: many under closed forest, none in the open or on the mud at the water', async g => {
  // The forest floor is not a sheet: loose dead leaves and twigs lie on it in patches, each a thing of its own. Where they lie has causes. They fall from the
  // canopy, so closed forest has many and open ground has none; the soaked margin of a pond is mud, washed by the water, so none lie there. Round the
  // pond, on a grid, count the patches within three metres of each spot and set the count against the tree cover there. The count of patches on a
  // water's margin is made by the game apart from the rule that places them, so it is not zero by construction: with the rule taken out it was 652.
  g.send('start free'); await g.step(5); const L = await g.probe('lake 15'); g.send(`teleport ${L.x} -999 ${L.z} 0`); g.send('settle'); await g.step(30);
  const forest: number[] = [], open: number[] = [];
  for (let dz = -84; dz <= 84; dz += 12) for (let dx = -84; dx <= 84; dx += 12) { const x = L.x + dx, z = L.z + dz, c = await g.probe(`clime ${x} ${z}`);
    if (c.water !== 'none' || c.h < L.y + 1) continue; const n = (await g.probe(`litter ${x} 3 ${z}`)).n as number;
    // open, and open all round it: a leaf falls a few metres from its tree
    assert.ok(n >= 0, `the ground at ${x}, ${z} is there to be counted`); if (c.cover >= 0.9) forest.push(n); else if (c.cover <= 0.05) {
      let most = 0; for (const [ox, oz] of [[6, 0], [-6, 0], [0, 6], [0, -6]]) most = Math.max(most, (await g.probe(`clime ${x + ox} ${z + oz}`)).cover);
      if (most <= 0.05) open.push(n); } }
  assert.ok(forest.length >= 20 && open.length >= 3, `there is closed forest (${forest.length} spots) and open ground (${open.length}) round the pond to compare`);
  forest.sort((a, b) => a - b); const typical = forest[forest.length >> 1], stray = Math.max(...open), all = await g.probe(`litter ${L.x} 90 ${L.z}`);
  console.log(`    patches within 3 m: typically ${typical} under closed forest, at most ${stray} in the open; ${all.n} round the pond, ${all.mud} on its mud`);
  assert.ok(typical >= 12, `under closed forest a spot has ${typical} patches of loose leaves within three metres (at least 12)`);
  assert.ok(stray <= 1, `open ground has at most ${stray} within three metres (limit 1)`);
  assert.ok(all.n > 3000 && all.mud === 0, `of ${all.n} patches within 90 m of the pond, ${all.mud} lie on the soaked margin of the water (none may)`);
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

await experiment('lab: rain stands on clay first, on loam later and never on the forest floor, and what cannot soak in runs off', async g => {
  // Soil takes water only so fast (research note 2026-12-21-grass-soil-rain, C100 to C104): clay a few mm an hour, loam some tens, sand and the leaf mat of a
  // forest faster than any rain here falls. So in one storm a clay pan is in puddles and running within seconds, loam beside it follows about a minute later,
  // and the forest floor only darkens. The probe reads the weather's own account and what kind of ground a place is; it does not look at the picture.
  g.send('start free'); g.send('teleport -4188 -999 546 30'); await g.step(120); const at = async (x: number, z: number) => await g.probe(`ground ${x} 0 ${z}`);
  const pan = await at(-4188, 546), loam = await at(-4260, 552), floor = await at(-2364, -288), sum = (a: number[]) => a.reduce((s, v) => s + v, 0);
  assert.ok(pan.kind[0] > 0.9 && loam.kind[1] > 0.9 && floor.kind[3] > 0.9, `a clay pan, loam and a forest floor: ${pan.kind[0]}, ${loam.kind[1]}, ${floor.kind[3]}`);
  assert.ok(sum(pan.pond) === 0 && sum(pan.flow) === 0 && pan.here === 0, 'nothing stands or runs before it rains');
  g.send('set rain 1'); await g.step(1200); const a = await at(-4188, 546), a1 = await at(-4260, 552);   // 20 s of storm
  assert.ok(a.mmh > 15, `it is raining hard (${a.mmh} mm/h)`);
  assert.ok(a.pond[0] > 5 && a.here > 0.8 && a.run > 5, `the clay pan is full and running after 20 s: ${a.pond[0]} mm, ${a.run} mm/h`);
  assert.ok(a.pond[1] < 1 && a1.here < 0.2 && a1.run < 0.5, `loam is still drinking: ${a.pond[1]} mm standing`);
  await g.step(3000); const b = await at(-4260, 552), c = await at(-2364, -288);   // 70 s of storm
  assert.ok(b.pond[1] > 5 && b.here > 0.8 && b.run > 3, `loam is full and running after 70 s: ${b.pond[1]} mm, ${b.run} mm/h`);
  assert.ok(b.flow[0] > b.flow[1], `clay sheds more than loam: ${b.flow[0]} against ${b.flow[1]} mm/h`);
  assert.ok(b.pond[2] === 0 && b.pond[3] === 0 && b.flow[2] < 0.01 && b.flow[3] < 0.01 && c.here === 0 && c.run < 0.01, 'sand and the forest floor take all of it');
});

await experiment('lab: each country grows its own grasses, and shade changes them', async g => {
  // A grass's growth form follows the country, the light and the water (research note 2026-12-21-grass-soil-rain): bunch grasses in open, seasonally dry
  // country; turf where it is mild; broad-leaved grasses under forest; wiry tussocks and sedges in the cold. The probe counts the plants of each form that
  // stand within 20 m by running the same rule that plants them; it does not look at the picture.
  g.send('start free'); await g.step(30); const kinds = ['turf', 'bunch', 'forest', 'wiry', 'sedge', 'cane'];
  const at = async (x: number, z: number, within = 20) => { g.send(`teleport ${x} -999 ${z} 30`); await g.step(120); const t = await g.probe(`grass ${x} ${within} ${z}`);
    assert.ok(t.ok === 1, `the country at ${x}, ${z} is loaded`); const n = kinds.reduce((s, k) => s + t[k], 0); assert.ok(n > 300, `grass grows at ${x}, ${z} (${n} plants)`);
    return Object.fromEntries(kinds.map(k => [k, t[k] / n])) as Record<string, number>; };
  const savanna = await at(-4200, 600), meadow = await at(-1800, -3300), jungle = await at(-900, -600), taiga = await at(-6000, -3000, 40);   // deep in the taiga
  const monsoonOpen = await at(-2400, -2400), monsoonShade = await at(-2400, -300), say = (s: Record<string, number>) => kinds.map(k => `${k} ${s[k].toFixed(2)}`).join(', ');
  assert.ok(savanna.bunch > 0.55 && savanna.forest === 0 && savanna.cane > 0, `open savanna is bunch grass with stands of cane: ${say(savanna)}`);
  assert.ok(meadow.turf > 0.6 && meadow.turf > 2 * meadow.bunch, `a temperate meadow is mostly turf: ${say(meadow)}`);
  assert.ok(jungle.forest > 0.8, `under rainforest the grasses are the broad-leaved ones of the shade: ${say(jungle)}`);
  assert.ok(taiga.wiry + taiga.sedge > 0.7 && taiga.bunch < 0.05, `under taiga it is wiry tussocks and sedges: ${say(taiga)}`);
  assert.ok(monsoonOpen.forest === 0 && monsoonShade.forest > 0.25,
    `in one country the shade brings its own grass: ${say(monsoonOpen)} in the open, ${say(monsoonShade)} under trees`);
  // The island keeps its plants where the web version put them, and each is the grass its place calls for: the light there is what the island's own crowns leave.
  const isle = async (x: number, z: number, r: number) => { const t = await g.probe(`grass ${x} ${r} ${z}`), n = kinds.reduce((s, k) => s + t[k], 0);
    assert.ok(n > 25, `grass grows on the island at ${x}, ${z} (${n} plants)`); return Object.fromEntries(kinds.map(k => [k, t[k] / n])) as Record<string, number>; };
  const grove = await isle(30, -40, 20), clearing = await isle(0, 80, 20);
  assert.ok(grove.forest > 0.6 && clearing.forest < 0.3 && clearing.turf + clearing.bunch > 0.6,
    `on the island, shade grass under the grove and sun grasses in the clearing: ${say(grove)} under the trees, ${say(clearing)} in the open`);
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
  // Beside the limb, not onto it: a body that lands on the wood bends it whether or not leaves and twigs give. So seven falls past its outer half, and the middle one counts.
  const fall = async (along: number, beside: number) => { g.send('start free'); g.send('set wind 0'); await g.step(300); const r = await g.probe('seg B1'); let low = 0;
    const dx = r.bx - r.ax, dz = r.bz - r.az, n = Math.hypot(dx, dz);
    g.send(`teleport ${r.ax + dx * along - dz / n * beside} ${r.by + 3} ${r.az + dz * along + dx / n * beside} 0`);
    for (let i = 0; i < 70; i++) { await g.step(1); low = Math.min(low, (await g.probe('seg B1')).by - r.by); } return -low; };
  const falls: number[] = []; for (const [a, b] of [[0.8, -1.2], [0.8, -0.9], [1, -0.9], [0.9, -0.6], [0.8, -0.6], [1, 0.9], [0.9, 0.6]] as const) falls.push(await fall(a, b));
  const moved = [...falls].sort((a, b) => a - b)[3]!; console.log(`  the branch gave ${falls.map(v => (v * 100).toFixed(1)).join(', ')} cm`);
  assert.ok(moved > 0.01, `the branch moved only ${(moved * 100).toFixed(1)} cm as the body fell through its leaves`);
});

// ---- Heat, air and water (research/2026-12-21-water-air-heat.md). Every law is worked out here again, from the source named beside it.
const vapourAt = (t: number) => 610.78 * Math.exp(17.27 * t / (t + 237.3));   // Pa, over water (density-air-wiki)
const airDensity = (t: number, vapour: number, pressure: number) => (pressure - vapour) / (287.058 * (t + 273.15)) + vapour / (461.495 * (t + 273.15));
const seaDensity = (t: number) => { const T = [0, 4, 10, 20, 30], D = [999.84, 999.97, 999.70, 998.21, 995.65], i = Math.max(1, T.findIndex(v => v >= t));   // water-data-wiki
  return D[i - 1] + (D[i] - D[i - 1]) * (t - T[i - 1]) / (T[i] - T[i - 1]); };
/** wave height and period in a wind that has blown long enough over so much water (Sverdrup, Munk and Bretschneider: smb-height, smb-period) */
const windSea = (U: number, fetch: number) => [U * U / G * 0.283 * Math.tanh(0.0125 * (G * fetch / (U * U)) ** 0.42),
  7.54 * U / G * Math.tanh(0.077 * (G * fetch / (U * U)) ** 0.25)];

await experiment('lab: the day warms and cools along the measured curve', async g => {
  g.send('start free'); await g.step(2); const T: number[] = [], hours = Array.from({ length: 48 }, (_, k) => k / 2);
  for (const h of hours) { g.send(`set hour ${h}`); await g.step(2); T.push((await g.probe('heat -200 -999 -900')).open); }
  // Parton and Logan, as fitted to air 1.5 m up (trenchr-sineexp, pmc5874280): a sine by day, a dying curve by night. The sun of latitude 10, declination -4
  const half = Math.acos(-Math.tan(10 * DEG) * Math.tan(-4 * DEG)) * 12 / Math.PI, rise = 12 - half, set = 12 + half, a = 1.86, b = 2.2, c = -0.17, day = set - rise;
  const sine = (h: number) => Math.sin(Math.PI * (h - rise - c) / (day + 2 * (a - c))), curve = (h: number) => { if (h >= rise + c && h <= set) return sine(h);
    const n = h > set ? h - set : h + 24 - set, e = Math.exp(-b); return sine(set) * (Math.exp(-b * n / (24 - day + c)) - e) / (1 - e); };
  const law = hours.map(curve), lo = Math.min(...T), hi = Math.max(...T), l0 = Math.min(...law), l1 = Math.max(...law);
  const turn = async (from: number, sign: number) => { let best = from, most = -Infinity; for (let h = from; h < from + 2; h += 0.1) { g.send(`set hour ${h}`); await g.step(2);
    const v = sign * (await g.probe('heat -200 -999 -900')).open; if (v > most) { most = v; best = h; } } return best; };
  compare('hour of the warmest air', await turn(13, 1), 12 + a, 'h', 0.015); compare('hour of the coldest air', await turn(5, -1), rise + c, 'h', 0.03);
  assert.ok(hi - lo > 6 && hi - lo < 11, `the forest air warms by ${(hi - lo).toFixed(1)} degrees in a day`);   // Manaus: 7.5 wet, 9.6 dry
  for (const h of [2, 9, 12, 18, 22]) compare(`share of the day's warming at ${h} h`, (T[h * 2] - lo) / (hi - lo) + 1, (law[h * 2] - l0) / (l1 - l0) + 1, '', 0.02);
});

await experiment('lab: air cools with height, and thins with height and warmth as a gas does', async g => {
  g.send('start free'); g.send('set hour 12.5'); await g.step(2); const at = async (up: number) => { const y = up + ground, q = await g.probe(`heat 2000 ${y} 3000`);
    return { ...q, y }; }, ground = 0;   // over the open sea, where nothing shades the air
  const low = await at(20), high = await at(420);
  compare('cooling of rising air by day', (low.air - high.air) / 0.4, 9.8, 'K/km', 0.05);   // lapse-rate-wiki, dry
  const p = (y: number) => 101325 * (1 - 0.0065 * y / 288.15) ** (G * 0.0289652 / (8.31446 * 0.0065));
  for (const q of [low, high]) { compare(`air pressure at ${q.y} m`, q.pressure, p(q.y), 'Pa', 0.001);
    compare(`air density at ${q.y} m`, q.rho, airDensity(q.air, q.damp * vapourAt(q.air), p(q.y)), 'kg/m3', 0.002); }
});

await experiment('lab: thin air holds a falling body back less than thick air', async g => {
  // The drag is worked back out of how far the body falls; cold and warm air must differ in it exactly as they differ in density
  g.send('start free'); g.send('set wind 0'); const drag = async (x: number, z: number) => {
    g.send(`teleport ${x} -999 ${z} 0`); await g.step(30); const y = (await g.probe(`clime ${x} ${z}`)).h + 95; g.send(`teleport ${x} ${y} ${z} 0`); await g.step(90);
    const y0 = g.s.body[1], v0 = -g.s.vel[1], t0 = g.s.t, q = await g.probe(`heat ${x} ${y0 - 20} ${z}`); await g.step(120); const t = g.s.t - t0, fell = y0 - g.s.body[1];
    let a = 0.01, b = 0.3; for (let i = 0; i < 60; i++) { const k = (a + b) / 2, vt = Math.sqrt(7 * G / k), u = Math.atanh(v0 / vt);
      if (vt * vt / G * Math.log(Math.cosh(G * t / vt + u) / Math.cosh(u)) > fell) a = k; else b = k; }
    return { k: a, rho: airDensity(q.air, q.damp * vapourAt(q.air), q.pressure), air: q.air }; };
  const warm = await drag(1400, 1200), cold = await drag(-4000, -4000); assert.ok(cold.air < warm.air - 20, `${cold.air} and ${warm.air} degrees`);
  compare('drag in cold air over drag in warm air', cold.k / warm.k, cold.rho / warm.rho, '', 0.02);
  const area = warm.k / (0.5 * warm.rho); assert.ok(area > 0.08 && area < 0.2, `drag area ${area} m2`);
});

await experiment('lab: the breeze blows from the sea by day and from the land by night', async g => {
  g.send('start free'); g.send('teleport -703 -999 -358 0'); await g.step(30); let sx = 0, sz = 0; for (let k = 0; k < 24; k++) { const a = k * Math.PI / 12;
    if ((await g.probe(`clime ${-703 + 400 * Math.cos(a)} ${-358 + 400 * Math.sin(a)}`)).h < 0) { sx += Math.cos(a); sz += Math.sin(a); } } const n = Math.hypot(sx, sz);
  for (const [hour, way] of [[15, -1], [5, 1]] as const) {
    g.send(`set hour ${hour}`); await g.step(5400); const w = await g.probe('wind -703 10 -358'), land = (await g.probe('heat -703 -999 -358')).open,
      sea = (await g.probe('heat -503 -999 -158')).water, out = (w.bx * sx + w.bz * sz) / n;
    assert.equal(Math.sign(sea - land), way, `at ${hour} h the land is at ${land}, the sea at ${sea}`);
      assert.equal(Math.sign(out), way, `at ${hour} h ${out} m/s towards the sea`);
    assert.ok(Math.abs(out) > 0.5 && Math.abs(out) < 6, `a breeze of ${out} m/s`); }   // lake-breeze-utah: about 5 at most
});

await experiment('lab: gusts are as strong, and as large, as the measured spectrum of the wind', async g => {
  // Over open water at 10 m, by night, when no warm ground stirs the air. Kaimal: n S / u*2 = 105 f / (1 + 33 f)^(5/3), f = 10 m / wavelength, variance 6 u*2 (simiu-2019)
  g.send('start free'); g.send('teleport 1400 1 1200 0'); g.send('set hour 3'); await g.step(120); const speed = async (x: number, z: number) => {
    const w = await g.probe(`wind ${x} 10 ${z}`); return [w.x, w.z, w.open]; }, U: number[][] = [], D: number[][] = [], N = 700, R = 25;
  for (let i = 0; i < N; i++) { const a = i * 2.39996, r = 1500 * Math.sqrt(i / N), x = 2600 + r * Math.cos(a), z = 3600 + r * Math.sin(a), b = i * 1.7; U.push(await speed(x, z));
    D.push(await speed(x + R * Math.cos(b), z + R * Math.sin(b))); }
  const m = [0, 1].map(k => U.reduce((s, q) => s + q[k], 0) / N), mean = Math.hypot(...m), along = (q: number[]) => (q[0] * m[0] + q[1] * m[1]) / mean;
  const s2 = U.reduce((s, q) => s + (along(q) - mean) ** 2, 0) / N, d2 = U.reduce((s, q, i) => s + (along(q) - along(D[i])) ** 2, 0) / N;
  compare('strength of the gusts over water', Math.sqrt(s2) / mean, Math.sqrt(6) * 0.4 / Math.log(10 / 0.0002), 'of the wind', 0.15);
  // how much of that is still different 25 m away, for eddies of 6 to 900 m that lie in every direction
  let all = 0, far = 0; for (let i = 0; i < 400; i++) { const l = 900 * (6 / 900) ** ((i + 0.5) / 400), f = 10 / l, e = 105 * f / (1 + 33 * f) ** (5 / 3); let j = 0;
    for (let k = 0; k < 64; k++) j += Math.cos(2 * Math.PI * R / l * Math.cos((k + 0.5) * Math.PI / 64)) / 64; all += e; far += e * 2 * (1 - j); }
  compare('change of the wind over 25 m', Math.sqrt(d2 / s2), Math.sqrt(far / all), 'of its strength', 0.15);
});

await experiment('lab: long waves on the sea outrun short ones, each at its own speed', async g => {
  // The moving surface is sampled over 120 m and 12 s, and waves of the lengths that are there are fitted to it, all of them k times as fast as sqrt(g k) says (deep water,
  // dispersion-water-wiki). The k that fits best has to be 1.
  g.send('start free'); g.send('teleport -703 -999 -358 0'); await g.step(1800); const waves: { kx: number; kz: number; k: number }[] = [];
  for (let k = 0; k < 40; k++) { const q = await g.probe(`wave ${k}`); if (q.a > 0.006) waves.push(q); } const X = 2000, Z = 3000, at: number[][] = [], t0 = g.s.t;
  for (let j = 0; j < 40; j++) { await g.step(18); for (let i = 0; i < 24; i++) { const n = j * 24 + i, x = (n * 0.754877) % 1 * 120, z = (n * 0.56984) % 1 * 120;
    at.push([x, z, g.s.t - t0, (await g.probe(`water ${X + x} ${Z + z}`)).y]); } }
  const rest = (s: number) => {   // what is left of the surface after the best fit
    const M = waves.length * 4 + 1, A = Array.from({ length: M }, () => new Float64Array(M + 1)), row = new Float64Array(M + 1); let total = 0;
    for (const [x, z, t, y] of at) { row[0] = 1; waves.forEach((q, i) => { const p = q.kx * x + q.kz * z, w = s * Math.sqrt(G * q.k) * t;
      row[4 * i + 1] = Math.cos(p - w); row[4 * i + 2] = Math.sin(p - w); row[4 * i + 3] = Math.cos(p + w); row[4 * i + 4] = Math.sin(p + w); }); row[M] = y; total += y * y;
      for (let a = 0; a < M; a++) for (let b = a; b <= M; b++) A[a][b] += row[a] * row[b]; }
    for (let a = 0; a < M; a++) { A[a][a] += 1e-3 * at.length; for (let b = 0; b < a; b++) A[a][b] = A[b][a]; } const B = A.map(r => r[M]);
    for (let a = 0; a < M; a++) for (let r = a + 1; r < M; r++) { const f = A[r][a] / A[a][a]; if (f) for (let c = a; c <= M; c++) A[r][c] -= f * A[a][c]; }
    const c = new Float64Array(M); for (let a = M - 1; a >= 0; a--) { let v = A[a][M]; for (let b = a + 1; b < M; b++) v -= A[a][b] * c[b]; c[a] = v / A[a][a]; }
    return 1 - B.reduce((v, q, i) => v + q * c[i], 0) / total; };
  let best = 0, left = 9; for (let s = 0.7; s < 1.75; s += 0.01) { const r = rest(s); if (r < left) { left = r; best = s; } }
  assert.ok(waves.length > 8 && left < 0.1, `${waves.length} waves explain all but ${(left * 100).toFixed(1)}% of the surface`);
    compare('speed of the waves over sqrt(g k)', best, 1, '', 0.021);
});

await experiment('lab: the wind raises waves as high as its strength and the open water allow', async g => {
  g.send('start free'); for (const [name, x, z] of [['lake', -800, -420], ['sea', -703, -358]] as const) for (const wind of [0.7, 2.5]) {
    g.send(`teleport ${x} -999 ${z} 0`); g.send(`set wind ${wind}`); await g.step(120); const s = await g.probe('sea'), [h, t] = windSea(s.wind, s.fetch);
    compare(`waves on the ${name} in a wind of ${s.wind.toFixed(1)} m/s`, s.height, h, 'm', 0.02); compare(`their period on the ${name}`, s.period, t, 's', 0.02); }
  // and the surface itself: four times its standard deviation is the height of the higher third of the waves, the swell from far away included
  await g.step(3600); const y: number[] = [], w0 = (await g.probe('sea')); for (let i = 0; i < 900; i++) y.push((await g.probe(`water ${2000 + (i * 0.754877) % 1 * 900} ${3000 +
    (i * 0.56984) % 1 * 900}`)).y);
  const m = y.reduce((a, b) => a + b) / y.length, sd = Math.sqrt(y.reduce((a, b) => a + (b - m) ** 2, 0) / y.length);
  compare('height of the sea as it stands', 4 * sd, Math.hypot(windSea(w0.wind, w0.fetch)[0], w0.swell), 'm', 0.15);
});

await experiment('lab: a stream runs as fast as its slope, depth and bed allow', async g => {
  g.send('start free'); await g.step(2); for (const [k, i] of [[8, 93], [8, 3], [7, 84], [10, 21]]) { const r = await g.probe(`reach ${k} ${i}`),
    q = await g.probe(`river ${r.x} ${r.z}`);
    // Manning with n = 0.045, a natural stream with some stones and weeds (manning-wiki, txdot-manning); the mean depth of a rounded bed is two thirds of the middle's, and
    // the middle runs a quarter faster than the whole
    const mean = q.depth * 0.67, R = 2 * q.w * mean / (2 * q.w + 2 * mean);
    compare(`stream ${2 * q.w} m wide, ${q.depth} m deep, falling ${(q.slope * 1000).toFixed(2)} m/km`, q.speed, 1.25 / 0.045 * R ** (2 / 3) * Math.sqrt(q.slope), 'm/s', 0.05); }
});

await experiment('lab: water that is disturbed is moved, not made or lost', async g => {
  g.send('start free'); g.send('teleport -10 -999 1 0'); await g.step(120); const before = (await g.probe('sea')).standing; g.send('probe stir -10 6.9 7'); await g.reply();
  const moved = 0.05 * Math.PI * 0.25 ** 2; let worst = 0, high = 0; for (let i = 0; i < 30; i++) { await g.step(3);
    worst = Math.max(worst, Math.abs((await g.probe('sea')).standing - before));
    high = Math.max(high, Math.abs((await g.probe('ripple -8.5 7')).h)); }
  assert.ok(high > 0.001, 'the water did move');
    assert.ok(worst < 0.05 * moved, `${(worst * 1000).toFixed(2)} litres came or went, of ${(moved * 1000).toFixed(1)} that were moved`);
});

await experiment('lab: a body under water has to move the water round it too', async g => {
  // let go at rest 12 m down, twelve times over because the swell still stirs the water a little there, first up, then down in the sea:
  // what lifts it speeds up the body and half the water it displaces (added-mass-wiki, a sphere)
  g.send('start free'); await g.step(30); let a = 0, v = 0, dt = 0; for (let i = 0; i < 12; i++) { await g.step(37); g.send('teleport 1400 -12 1200 0');
    await g.step(1); const v0 = g.s.vel[1], t = g.s.t; await g.step(6); a += (g.s.vel[1] - v0) / (g.s.t - t) / 12; v += v0 / 12; dt = g.s.t - t; }
  const water = (await g.probe('heat 1400 -12 1200')).water,
    pushed = seaDensity(water) * 1.025 * 0.0072, pull = (pushed * 1.04 - 7) * G, mass = 7 + pushed / 2;
  const slow = 9 / mass;   // and the thin film that clings to it holds it back, 9 N for each m/s
  compare('acceleration on the way up', a, (pull / mass - slow * v) * (1 - Math.exp(-slow * dt)) / (slow * dt), 'm/s2', 0.08);
});

await experiment('lab: a floating body sinks in until it has pushed its own weight of water aside', async g => {
  g.send('start free'); g.send('teleport -95 5 62 0'); await g.wait(9); let under = 0, held = 0; for (let i = 0; i < 90; i++) { await g.step(2);
    under += (await g.probe('float')).under / 90;
    held += 7 * 3.2 * Math.min(0.5, Math.max(0, g.s.headDepth + 0.12)) / 0.5 / 90; }   // the strokes that keep the head out carry a part of it
  const water = (await g.probe('heat -95 6 62')).water; compare('share of the body under water', under, (7 * G - held) / (seaDensity(water) * 0.0072 * 1.04 * G), '', 0.03);
});

await experiment('lab: cold water takes the warmth out of a body faster than colder air', async g => {
  g.send('start survival'); const cools = async (x: number, y: number, z: number, how: string) => { g.send(`teleport ${x} ${y} ${z} 0`); await g.step(120);
    const a = await g.probe(`heat ${x} ${y} ${z}`), t = g.s.t; await g.step(600); assert.equal(g.s.move, how);
      return { a, rate: (a.core - (await g.probe(`heat ${x} ${y} ${z}`)).core) / (g.s.t - t) }; };
  const air = await cools(-4000, -999, -4000, 'ground'), sea = await cools(-4000, 0, -6760, 'swim'), wet = await cools(-4000, -999, -4000, 'ground');
    assert.ok(air.a.air < 5 && sea.a.water < 5, `${air.a.air} and ${sea.a.water} degrees`);
  assert.ok(air.rate > 0 && wet.rate > 1.2 * air.rate && sea.rate > 1.3 * wet.rate && sea.rate > 2 * air.rate,
    `per hour: ${(sea.rate * 3600).toFixed(1)} degrees in water, ${(wet.rate * 3600).toFixed(1)} wet from it in air, ${(air.rate * 3600).toFixed(1)} dry in air`);
});

// ---- Birds and insects. What they are doing is read from the game; what they should be doing is written here, from research/2026-12-21-birds-and-insects.md.
type Animal = Record<string, any>;
const ISLAND = [-60, -40], TAIGA = [-4040, -3512], SAVANNA = [-890, -1412], MONSOON = [-1190, -812];
async function visit(g: Lab, hour: number, [x, z]: number[]) { g.send('set hour ' + hour); g.send(`teleport ${x} -999 ${z} 60`); await g.step(120); }
/** Visits places and looks at every animal there again and again; `see` gets each one twice, `gap` frames apart. */
async function census(g: Lab, what: 'bird' | 'bug', places: [number, number[]][], looks: number, gap: number, see: (a: Animal, b: Animal, dt: number) => void, done = () => false) {
  g.send('start free');
  for (const [hour, at] of places) { await visit(g, hour, at);
    for (let i = 0; i < looks && !done(); i++) { await g.step(40); const t = g.s.t, was: Animal[] = await g.probe(what + ' -1'); await g.step(gap);
      const now: Animal[] = await g.probe(what + ' -1');
      for (const a of was) { const b = now.find(o => o.id === a.id && o.kind === a.kind); if (b) see(a, b, g.s.t - t); } } }
}
const names = async (g: Lab, what: 'bird' | 'bug', hour: number, at: number[]) => { const out = new Set<string>();
  await census(g, what, [[hour, at]], 12, 2, a => out.add(a.name)); return [...out].sort(); };
/** How far wing angle `y` runs ahead of the beat, in degrees, and half its swing in radians: the sine wave that fits best. */
function wave(phase: number[], y: number[]) {
  const mean = y.reduce((a, b) => a + b) / y.length; let ss = 0, cc = 0, sc = 0, ys = 0, yc = 0;
  phase.forEach((p, i) => { const s = Math.sin(2 * Math.PI * p), c = Math.cos(2 * Math.PI * p), v = y[i] - mean; ss += s * s; cc += c * c; sc += s * c; ys += v * s;
    yc += v * c; });
  const d = ss * cc - sc * sc, a = (ys * cc - yc * sc) / d, b = (yc * ss - ys * sc) / d; return { ahead: Math.atan2(b, a) / DEG, half: Math.hypot(a, b) };
}

await experiment('lab: birds beat their wings at the rates measured on real ones', async g => {
  const best: Record<string, number> = {}, looks: Record<string, number> = {};
  const see = (a: Animal, b: Animal, dt: number) => { if (a.now === 'fly' && b.now === 'fly' && b.ph > a.ph) { best[a.name] = Math.max(best[a.name] ?? 0, (b.ph - a.ph) / dt);
    looks[a.name] = (looks[a.name] ?? 0) + 1; } };
  await census(g, 'bird', [[12, TAIGA]], 60, 6, see, () => looks.robin >= 8); let egret: Animal | undefined;
  await census(g, 'bird', [[12, ISLAND]], 160, 6, (a, b, dt) => { see(a, b, dt); if (b.name === 'great egret') egret = b;
    }, () => looks['ruby-throated hummingbird'] >= 8 && !!egret);
  assert.ok(egret, 'an egret by the water'); const id = egret.id;
  g.send(`teleport ${egret.x + 3} -999 ${egret.z} 60`); await g.step(90);
    for (let i = 0; i < 20 && !best['great egret']; i++) { const t = g.s.t, a: Animal[] = await g.probe('bird -1'); await g.step(30);
    const b: Animal[] = await g.probe('bird -1'), p = a.find(o => o.id === id), q = b.find(o => o.id === id); if (p && q) see(p, q, g.s.t - t); }   // come too near and it leaves
  for (const k of ['robin', 'ruby-throated hummingbird', 'great egret']) assert.ok(best[k], `no ${k} was seen flying, only ${Object.keys(best)}`);
  compare('robin wing beats', best.robin, (14.1 + 15.5) / 2, 'Hz', 0.05);                       // Hedenstrom 2006, wind tunnel
  compare('ruby-throated hummingbird wing beats', best['ruby-throated hummingbird'], 42, 'Hz', 0.05);   // Song 2014, hovering
  compare('great egret wing beats', best['great egret'], 2, 'Hz', 0.15);                        // a popular page, not a measurement
});

await experiment('lab: a perched bird stands on its perch with its wings folded', async g => {
  const seen = new Set<string>(); let far = 0, open = 0, worst = '';
  await census(g, 'bird', [[12, ISLAND], [12, TAIGA]], 24, 60, (a, b) => { if (a.now !== 'perch' || b.now !== 'perch' || b.hop) return;
    seen.add(b.name); if (Math.abs(b.gap) > Math.abs(far)) far = b.gap;
    // 5: a vulture spreading its wings to the sun. A robin flicks its wings for about 0.03 s, so a wing is open only if both looks, 0.25 s apart, find it so.
    const out = (o: Animal) => !(o.fold > 0.95 && o.flap < -0.9); if (b.doing !== 5 && a.doing !== 5 && out(a) && out(b)) { open++;
      worst = `${b.name}: fold ${b.fold}, wing at ${b.flap}`; } });
  assert.ok(seen.size >= 3 && seen.has('robin'), 'only these were seen perched: ' + [...seen]);
  assert.ok(Math.abs(far) < 0.005, `the feet are ${(far * 100).toFixed(1)} cm from what the bird stands on`); assert.equal(open, 0, 'wings not folded, ' + worst);
});

await experiment('lab: each bird lives only where it belongs', async g => {
  const taiga = await names(g, 'bird', 12, TAIGA), island = await names(g, 'bird', 12, ISLAND);
  assert.ok(taiga.includes('robin') && island.includes('scarlet macaw') && island.includes('toco toucan'), `taiga: ${taiga}; island: ${island}`);
  for (const k of ['scarlet macaw', 'toco toucan', 'ruby-throated hummingbird', 'turkey vulture']) assert.ok(!taiga.includes(k), k + ' in the taiga');
  assert.ok(!island.includes('robin'), 'a robin in the rainforest');
});

await experiment('lab: insects beat their wings at the rates measured on real ones', async g => {
  // Between bouts of beating an insect glides, so one look says little: the full rate is the fastest of at least 25 looks at each kind in flight.
  const best: Record<string, number> = {}, looks: Record<string, number> = {};
  const see = (a: Animal, b: Animal, dt: number) => { if (a.now === 'fly' && b.now === 'fly' && b.ph > a.ph) { best[a.name] = Math.max(best[a.name] ?? 0, (b.ph - a.ph) / dt);
    looks[a.name] = (looks[a.name] ?? 0) + 1; } };
  const REAL: [string, number, number][] = [['monarch butterfly', 9.9, 10.9], ['blue morpho', 6.1, 6.5], ['dragonfly', 27, 29], ['damselfly', 16, 16], ['rhinoceros beetle', 32,
    32], ['honeybee', 230, 230],
    ['cicada', 47, 47], ['hawkmoth', 26, 26]];
  for (const [hour, at, want] of [[12, ISLAND, ['blue morpho', 'dragonfly', 'damselfly', 'honeybee']], [12, SAVANNA, ['monarch butterfly', 'cicada']], [21, ISLAND,
    ['rhinoceros beetle', 'hawkmoth']]] as const)
    await census(g, 'bug', [[hour, [...at]]], 160, 6, see, () => want.every(k => looks[k] >= 25));
  for (const [k] of REAL) assert.ok(best[k], `no ${k} was seen flying, only ${Object.keys(best)}`);
  for (const [k, lo, hi] of REAL) compare(k + ' wing beats', best[k], (lo + hi) / 2, 'Hz', 0.06);
});

await experiment('lab: the four wings of a dragonfly beat out of step, a morpho flaps its two pairs as one', async g => {
  g.send('start free'); const rows: Record<string, { ph: number[]; fore: number[]; hind: number[] }> = {};
  for (const at of [ISLAND, MONSOON]) { await visit(g, 12, at);
    for (let i = 0; i < 400; i++) { await g.step(1);
      for (const a of await g.probe('bug -1') as Animal[]) { if (a.now !== 'fly' || (a.name === 'blue morpho' && a.fore === a.hind)) continue;
      const r = rows[a.name] ??= { ph: [], fore: [], hind: [] }; r.ph.push(a.ph); r.fore.push(a.fore); r.hind.push(a.hind); } } }
  const lead = (k: string) => { const r = rows[k]; assert.ok(r && r.ph.length > 60, 'too few looks at a flying ' + k); const f = wave(r.ph, r.fore), h = wave(r.ph, r.hind);
    return { half: f.half, ahead: ((h.ahead - f.ahead + 540) % 360) - 180 }; };
  compare('dragonfly: hind wings ahead of the front ones', lead('dragonfly').ahead, (77 + 103) / 2, 'deg', 0.145);   // a globe skimmer climbing, 2022
  assert.ok(Math.abs(lead('blue morpho').ahead) < 20, 'a butterfly holds its wings together');
});

await experiment('lab: an insect at rest stands on something real, in the posture of its kind', async g => {
  const seen = new Set<string>(); let far = 0, who = ''; const wrong: string[] = [];
  const POSTURE: Record<string, (a: Animal) => boolean> = {
    // shut above the back; flat out; shut over the tail
    'owl butterfly': a => a.fore > 1.2, dragonfly: a => Math.abs(a.fore) < 0.25 && Math.abs(a.sweep) < 0.3, damselfly: a => a.fore > 1.2 && a.sweep > 0.7,
    // drawn back along the body
    cicada: a => a.sweep > 1.2, honeybee: a => a.sweep > 0.9, grasshopper: a => a.sweep > 1.2 };
  await census(g, 'bug', [[12, ISLAND], [12, SAVANNA], [12, MONSOON]], 14, 6, (a, b) => { if (a.now !== 'sit' || b.now !== 'sit') return;
    if (Math.abs(b.gap) > Math.abs(far)) { far = b.gap; who = b.name; } const ok = POSTURE[b.name]; if (ok) { seen.add(b.name);
      if (!ok(b)) wrong.push(`${b.name}: wing at ${b.fore}, swept ${b.sweep}`); } });
  assert.ok(seen.size >= 5, 'only these were seen at rest: ' + [...seen]); assert.ok(Math.abs(far) < 0.012, `a ${who} rests ${(far * 1000).toFixed(1)} mm off the surface`);
  assert.deepEqual([...new Set(wrong)], [], 'rests like another kind');
});

await experiment('lab: insects keep to their hours, their warmth and their country', async g => {
  const NIGHT = ['rhinoceros beetle', 'hawkmoth', 'firefly'], noon = await names(g, 'bug', 12, ISLAND), cold = await names(g, 'bug', 12, TAIGA), dry = await names(g, 'bug', 12,
    SAVANNA), dark = await names(g, 'bug', 21, ISLAND);
  assert.ok(noon.length >= 4 && dark.length >= 2 && dry.length >= 3, `noon: ${noon}; night: ${dark}; savanna: ${dry}`);
  for (const k of NIGHT) assert.ok(!noon.includes(k), k + ' at noon'); for (const k of dark) assert.ok(NIGHT.includes(k), k + ' after dark');
  assert.deepEqual(cold, [], 'too cold for them in the taiga'); assert.ok(!dry.includes('blue morpho'), 'a rainforest butterfly in the savanna');
});

// ---- Looking and listening change nothing. Tests play without drawing (the driver passes --undrawn), which is only honest if a game that is drawn, looked at,
// caught up, shown settled or in full detail, and listened to passes through exactly the same states as one that is not. Three games, one tour, every snapshot compared.
await test('lab: drawing, looking and listening change nothing in the game', { timeout: 240_000 }, async () => {
  const dir = path.join(root, 'reports', 'same'); fs.mkdirSync(dir, { recursive: true });
  async function tour(how: 0 | 1 | 2) {   // 2: every frame shown settled (draw 2), then also in full detail (draw 3); both are slow, so they share a tour
    const g = await Lab.open(how ? { draw: true } : {}), out: State[] = [], t0 = performance.now();
    try {
      if (how) { g.draw(how); g.listen(); }
      const note = async () => { out.push(structuredClone(g.s)); if (how) { await g.grab(path.join(dir, 'look.rgb'), 4); g.catchup(); } };
      g.send('start free'); await g.step(30); await note();
      g.key('W', true); for (let i = 0; i < 12; i++) { g.mouse(18, i % 5 - 2); await g.step(12); await note(); }
      g.send('teleport -800 -999 -420 250'); await g.step(20); await note();   // the mainland, where the world is built in the background as you move
      g.key('Shift', true); for (let i = 0; i < 12; i++) { if (how === 2 && i === 6) g.draw(3); g.mouse(-25, 1); await g.step(12); await note(); } g.key('Shift', false);
      if (how === 2) g.draw(true);
      await g.tap('Space'); await g.step(40); await note(); await g.tap('Escape'); await g.step(10); await note(); await g.tap('Escape'); await g.step(20); await note();
      if (how) assert.ok((await g.heard(path.join(dir, `tour-${how}.wav`))).seconds > 5, 'the tour was listened to');
    } finally { await g.close(); }
    console.log(`the tour ${['undrawn', 'drawn', 'drawn settled, then in full detail'][how]}: ${((performance.now() - t0) / 1000).toFixed(1)} s`); return out;
  }
  const plain = await tour(0); assert.ok(Math.hypot(plain.at(-1)!.body[0] + 800, plain.at(-1)!.body[2] + 420) > 3, 'the tour went somewhere');
  for (const how of [1, 2] as const) {
    const seen = await tour(how), differ = new Set<string>(); assert.equal(seen.length, plain.length);
    seen.forEach((s, i) => { for (const k of Object.keys(s) as (keyof State)[]) if (JSON.stringify(s[k]) !== JSON.stringify(plain[i][k])) differ.add(`${k} (snapshot ${i})`); });
    assert.deepEqual([...differ].slice(0, 6), [], `${how === 1 ? 'drawing' : 'showing it settled or in full detail'} changed the game`);
  }
});

// ---- The photographic level (docs/architecture.md, "The photographic level"). Each test compares its picture, or the light it was drawn with, with a law of nature
// or with Ultra. They open the game with drawing on; the camera is a lab camera, so none of this is playing.
type Picture = { w: number; h: number; l: Float32Array; blue: Float32Array };
const photoTest = (name: string, body: () => Promise<void>) => test(name, { timeout: 170_000 }, body);
async function photo<T>(quality: string, hour: number, body: (g: Lab, rest: () => Promise<Picture>, look: () => Promise<Picture>) => Promise<T>): Promise<T> {
  const g = await Lab.open({ draw: true, quality: quality as 'photo', size: '960x540' }), file = path.join(os.tmpdir(), `monkey-look-${process.pid}-${quality}.rgb`);
  const look = async (): Promise<Picture> => {   // the last frame as it was drawn: the brightness of every pixel, 0 to 255
    await g.grab(file); const b = fs.readFileSync(file), w = b.readUInt32LE(0), h = b.readUInt32LE(4), l = new Float32Array(w * h), blue = new Float32Array(w * h);
    for (let i = 0; i < w * h; i++) l[i] = 0.2126 * b[8 + i * 3] + 0.7152 * b[9 + i * 3] + 0.0722 * b[10 + i * 3];
    for (let i = 0; i < w * h; i++) blue[i] = b[10 + i * 3] - b[8 + i * 3]; return { w, h, l, blue }; };
  const rest = async () => { await g.shot(`${file}.png`); return look(); };   // a shot first draws frames until the picture has settled; the lab's own settle draws nothing
  try { g.send('start free'); await g.step(30); g.send('draw 3'); g.send('set clock 0'); g.send(`set hour ${hour}`); return await body(g, rest, look); }
  finally { await g.close(); for (const f of [file, `${file}.png`]) fs.rmSync(f, { force: true }); }
}
const change = (a: Picture, b: Picture) => { let sum = 0, many = 0; for (let i = 0; i < a.l.length; i++) { const d = Math.abs(a.l[i] - b.l[i]); sum += d; if (d > 12) many++; }
  return { mean: sum / a.l.length, share: many / a.l.length }; };
const FOREST = 'teleport -1800 -999 -3300 30', FOREST_EYE = (x: number, yaw: number) => `cam ${x} -901 -3300 ${yaw} -5 0`;

await photoTest('lab: the photographic level can be chosen in the menu, is saved, and gives its memory back', async () => {
  const saved = () => fs.readdirSync(os.tmpdir()).filter(d => /^monkey-\w{6}$/.test(d)).filter(d => { const f = path.join(os.tmpdir(), d, 'settings.cfg');
    return fs.existsSync(f) && /^quality=photo\s*$/m.test(fs.readFileSync(f, 'utf8')); });
  const before = saved(), g = await Lab.open({ draw: true, size: '960x540', quality: 'ultra' }); try {
    await g.step(30); assert.equal((await g.probe('light')).level, 2, 'a file that says ultra still opens Ultra'); g.send('screen settings'); await g.step(20);
    const c = () => g.s.controls!.quality; for (let i = 0; i < 12 && c().box[3] > g.s.list![1]; i++) { g.wheel(c().box[0], (g.s.list![0] + g.s.list![1]) / 2, -1);
      await g.step(30); }
    const held = async () => { await g.step(90); return Object.values(await g.probe('held') as Record<string, number>).reduce((a, b) => a + b, 0); };
    const pick = async (at: number) => { const [l, t, r, b] = c().box; await g.click(l + (r - l) * at, (t + b) / 2); await g.step(5); return c().value; };
    const plain = await held();
    for (let k = 0; k < 2; k++) {
      assert.equal(await pick(0.12), 'Photographic'); await g.step(20); assert.equal((await g.probe('light')).level, 3, 'the level is really drawn');
        assert.ok(saved().length > before.length, 'and saved');
      assert.equal(await pick(0.37), 'Ultra'); await g.step(20); assert.equal((await g.probe('light')).level, 2, 'and Ultra comes back'); }
    const after = await held(); assert.ok(after < plain + 8, `the card holds ${plain.toFixed(0)} MB on Ultra before and ${after.toFixed(0)} MB after`);
  } finally { await g.close(); }
  const h = await Lab.open({ draw: true, size: '960x540', quality: 'photo' }); try { await h.step(30);
    assert.equal((await h.probe('light')).level, 3, 'a saved choice is there next time'); } finally { await h.close(); }
});

await photoTest('lab: photographic sunlight reddens with the air it crosses', async () => {
  // Beer and Lambert: of blue and red light, exp(-(difference in optical depth) x air mass) is left. Air mass after Kasten and Young (1989); depths from Hillaire (2020).
  await photo('photo', 12, async g => {
    const at = async (h: number) => { g.send(`set hour ${h}`); await g.step(12); const p = await g.probe('light'); assert.equal(p.level, 3, 'the photographic level is on');
      const e = Math.asin(p.dir[1]) / DEG; return { ratio: Math.log(p.sun[2] / p.sun[0]), mass: 1 / (Math.sin(e * DEG) + 0.50572 * (e + 6.07995) ** -1.6364) }; };
    const noon = await at(12), low = await at(7), depth = (33.1 - 5.802) * 8000e-6 + (0.085 - 0.650) * 15000e-6 + (1.294 - 0.757) * 1.45e-4 * 1200;
    compare('blue lost against red, noon to 7 h', noon.ratio - low.ratio, depth * (low.mass - noon.mass), '', 0.1);
  });
});

await photoTest('lab: a photographic shadow softens with distance as the size of the sun makes it', async () => {
  // An eagle crosses the sun at 1 m and at 14 m; the smooth front edge of its shadow is measured on bare sand. The sun is 0.53 degrees across, so a shadow is between a
  // quarter and three quarters full over 0.404 of (distance x 0.0093), square to the edge. The edge slants across the rows of the picture, so its slant is measured and taken
  // off; and a low sun draws the soft edge out along the ground by one over the sine of its height, but only in the sun's own direction.
  const band = (up: number) => photo('photo', 10, async (g, rest) => {
    const X = -200, Z = -120, c = 4; g.send(`teleport ${X} -999 ${Z} 30`); await g.step(60);
      const y = g.s.pos[1] - 0.45, d = (await g.probe('light')).dir as number[], away = up / d[1];
    g.send(`cam ${X} ${y + 1} ${Z} 0 -89 60`); await g.step(1); const off = await rest();
    g.send(`beast 1 ${X + d[0] * away} ${y + up} ${Z + d[2] * away} 3.4`); await g.step(1); const on = await rest(), { w, h } = on;
    const dark = (px: number, py: number) => { let v = 0; for (let j = -c; j <= c; j++) for (let i = -c; i <= c; i++) { const k = (py + j) * w + px + i;
      v += (off.l[k] - on.l[k]) / (off.l[k] + 1); }
      return v / (2 * c + 1) ** 2; };
    const full: number[] = []; for (let py = 340; py < h - 10; py += 3) for (let px = 440; px < 560; px += 3) full.push(dark(px, py));
    full.sort((a, b) => a - b); const top = full[Math.floor(full.length * 0.9)]; assert.ok(top > 0.3, `the bird throws a shadow (${top.toFixed(2)})`);
    const rows: { y: number; mid: number; wide: number }[] = []; for (let py = 340; py < h - 10; py++) { let px = 500;
      const go = (to: number) => { while (px > 20 && dark(px, py) / top > to) px--; return px; }; const a = go(0.75), mid = go(0.5); rows.push({ y: py, mid, wide: a - go(0.25) });
        }
    const n = rows.length, my = rows.reduce((s, r) => s + r.y, 0) / n, mx = rows.reduce((s, r) => s + r.mid, 0) / n;
    const slant = rows.reduce((s, r) => s + (r.y - my) * (r.mid - mx), 0) / rows.reduce((s, r) => s + (r.y - my) ** 2, 0), square = 1 / Math.hypot(1, slant);
    const along = square * (d[0] - slant * d[2]) / Math.hypot(d[0], d[2]), drawn = Math.sqrt((along / d[1]) ** 2 + 1 - along * along);
    const wide = rows.map(r => r.wide).sort((a, b) => a - b)[n >> 1]; return { cm: wide * square * 200 * Math.tan(30 * DEG) / h, sun: 0.404 * 100 * away * 0.0093 * drawn }; });
  const near_ = await band(1), high = await band(14); compare('soft edge under a bird 14 m up', high.cm, high.sun, 'cm', 0.15);
  assert.ok(high.cm > near_.cm * 1.8, `sharp close by, soft far off: ${near_.cm.toFixed(1)} and ${high.cm.toFixed(1)} cm`);
});

await photoTest('lab: the photographic sea is lit right up to the shore', async () => {
  // The spit of sand has sea on both sides at midday. No part of the picture may be without light: a fault in the sums of the water shows as pure black.
  await photo('photo', 10, async (g, rest) => { g.send('teleport -200 -999 -120 30'); g.send('cam -212 -903 -128 70 -14 0'); await g.step(60); const p = await rest();
    let black = 0; for (const l of p.l) if (l < 4) black++; assert.ok(black / p.l.length < 0.002, `${(100 * black / p.l.length).toFixed(1)}% of the picture is black`); });
});

// The part of a piece of a picture made of single pixels darker by `deep` than the pixels on both sides of them, along the row and down the column alike.
const specks = (p: Picture, x0: number, y0: number, x1: number, y1: number, deep: number) => { let n = 0; const at = (x: number, y: number) => p.l[y * p.w + x];
  for (let y = Math.max(1, y0); y < Math.min(p.h - 1, y1); y++) for (let x = Math.max(1, x0); x < Math.min(p.w - 1, x1); x++)
    if (at(x, y) < Math.min(at(x - 1, y) + at(x + 1, y), at(x, y - 1) + at(x, y + 1)) / 2 - deep) n++;
  return n / ((x1 - x0) * (y1 - y0)); };
await photoTest('lab: the ground has no dark dashes where two pieces of it meet', async () => {
  // Ground beside the sea once took the height of the water from its neighbour across the seam, and drew a dashed black line of drowned pixels along it.
  await photo('high', 10, async (g, rest) => { g.send('teleport -200 -999 -120 30'); g.send('cam -200 4 -120 27 0 0'); await g.step(60); const p = await rest();
    const part = specks(p, 0, 300, 240, 420, 20); console.log(`  dark dashes: ${(100 * part).toFixed(2)}% of the seam`);
      assert.ok(part < 0.004, `${(100 * part).toFixed(2)}% of the ground along the seam is black specks`); });
});
await photoTest('lab: mountains far away fade into the colour of the sky behind them', async () => {
  // Haze is the colour of the sky low down. Fog of one fixed blue once made the farthest range a flat blue cut-out, bluer than the sky it stood against.
  await photo('high', 10, async (g, rest) => { g.send('teleport -3600 -999 -4500 0'); g.send('cam -3600 -901.5 -4500 30 0 0'); await g.step(60); const p = await rest();
    const mean = (x0: number, y0: number, x1: number, y1: number) => { let s = 0; for (let y = y0; y < y1; y++) for (let x = x0; x < x1; x++) s += p.blue[y * p.w + x];
      return s / (x1 - x0) / (y1 - y0); };
    const range = mean(840, 185, 950, 230), sky = mean(840, 60, 950, 105); console.log(`  blue over red: far range ${range.toFixed(0)}, sky above it ${sky.toFixed(0)}`);
    assert.ok(range - sky < 5, `the far range is ${(range - sky).toFixed(0)} levels bluer than the sky above it`); });
});
await photoTest('lab: a trunk is one piece, with no ring where two lengths of it meet', async () => {
  // Every length of wood ends in a disc. The bark is furrowed inwards and the disc was not, so its rim stood out of the trunk as a thin dark ring at every joint.
  await photo('photo', 10, async (g, rest) => { g.send('teleport -2355 -999 -2532 0'); g.send('cam -2353.5 -901.6 -2532.5 20 10 0'); await g.step(60); const p = await rest();
    let cut = 0;
    const at = (x: number, y: number) => p.l[y * p.w + x]; for (let x = 375; x < 450; x++) { let deep = 0; for (let y = 230; y < 256; y++)
      deep = Math.max(deep, Math.min(at(x, y - 3), at(x, y + 3)) - at(x, y)); if (deep > 12) cut++; }
    console.log(`  ring: ${cut} of 75 columns`); assert.ok(cut < 25, `a dark ring crosses ${cut} of the 75 columns of the trunk`); });
});
await photoTest('lab: a leaf held close has veins on it, not specks', async () => {
  // Four kilometres from the middle of the map a place in the world is only good to half a millimetre, more than a pixel covers on a leaf at arm's length. The slope
  // of the leaf was worked out from such places, so every pixel faced its own way: the leaf was speckled grey and black.
  await photo('ultra', 10, async (g, rest) => { g.send('set wind 0'); g.send('teleport -4260 -999 552 60'); g.send('cam -4260 -900.6 552 260 10 0');
    await g.step(240); const p = await rest();
    const part = specks(p, 270, 30, 360, 120, 20); console.log(`  specks: ${(100 * part).toFixed(2)}% of the leaf`);
      assert.ok(part < 0.02, `${(100 * part).toFixed(2)}% of the leaf is specks`); });
});

const WAVY = 0.03;
await photoTest('lab: the photographic sea has waves on it when a game begins at that level', async () => {
  // The squares the small waves are summed into were once made only for the other levels, so a game begun at this one had a sea like a sheet of glass.
  await photo('photo', 10, async (g, rest) => { g.send('teleport -200 -999 -120 30'); g.send('cam -212 -903 -128 70 -14 0'); await g.step(60); const p = await rest();
    let steps = 0, sum = 0, n = 0; for (let y = 200; y < 330; y++) for (let x = 4; x < 160; x++) { const a = p.l[y * p.w + x], b = p.l[(y + 2) * p.w + x];
      steps += Math.abs(a - b); sum += a; n++; }
    const detail = steps / sum; assert.ok(detail > WAVY, `neighbouring points of open water differ by ${(100 * detail).toFixed(2)}% of its brightness`); });
});

await photoTest('lab: the photographic picture stands still when nothing moves', async () => {
  await photo('photo', 10, async (g, rest, look) => { g.send(FOREST); g.send(FOREST_EYE(-1800, 30)); await g.step(60); let worst = { mean: 0, share: 0 }, last = await rest();
    for (let k = 0; k < 4; k++) { await g.step(1); const p = await look(), c = change(p, last); last = p;
      worst = { mean: Math.max(worst.mean, c.mean), share: Math.max(worst.share, c.share) }; }
    assert.ok(worst.mean < 2 && worst.share < 0.02, `from one frame to the next ${worst.mean.toFixed(2)} of 255, ${(worst.share * 100).toFixed(1)}% of the picture clearly`); });
});

await photoTest('lab: the photographic picture leaves no trail when the eye turns', async () => {
  await photo('photo', 10, async (g, rest, look) => { g.send(FOREST); g.send(FOREST_EYE(-1800, 10)); await g.step(60);
    for (let k = 1; k <= 20; k++) { g.send(FOREST_EYE(-1800, 10 + k)); await g.step(1); }
    const moving = await look(), c = change(moving, await rest());   // the same view once it has come to rest
    assert.ok(c.mean < 5 && c.share < 0.09, `turning a degree a frame differs from rest by ${c.mean.toFixed(2)} of 255, ${(c.share * 100).toFixed(1)}% clearly`); });
});

await photoTest('lab: photographic light keeps detail in the sun where Ultra burns out', async () => {
  const bright = (q: string) => photo(q, 10, async (g, rest, look) => { g.send(FOREST); g.send(FOREST_EYE(-1800, 30)); await g.step(60); const l = (await rest()).l;
    let hot = 0, black = 0;
    for (const v of l) { if (v > 215) hot++; if (v < 6) black++; } return { hot: hot / l.length, black: black / l.length }; });
  const u = await bright('ultra'), p = await bright('photo'), say = `near white: Ultra ${(u.hot * 100).toFixed(1)}%, photographic ${(p.hot * 100).toFixed(1)}%;
    black ${(p.black * 100).toFixed(2)}%`;
  assert.ok(p.hot < u.hot * 0.25 && p.black < 0.005, say);
});

await test('lab: the first picture after the loading screen already has its ground and its trees', { timeout: 60_000 }, async () => {
  const g = await Lab.open({ size: '960x540', draw: true }), dir = fs.mkdtempSync(path.join(os.tmpdir(), 'monkey-first-'));
  try {
    const look = async (n: string) => { const f = path.join(dir, n); await g.grab(f, 4); return fs.readFileSync(f); };
    const off = (a: Buffer, b: Buffer) => { let n = 0; for (let i = 8; i < b.length; i += 3)
      if (Math.abs(a[i] - b[i]) + Math.abs(a[i + 1] - b[i + 1]) + Math.abs(a[i + 2] - b[i + 2]) > 60) n++; return n / ((b.length - 8) / 3); };
    await g.step(1); const first = await look('first.rgb'); g.catchup(); await g.step(1); const whole = await look('whole.rgb'); await g.step(1);
      const next = await look('next.rgb');
    const jump = off(first, whole), usual = off(whole, next);   // the view glides and the leaves stir, so any two pictures differ a little
    console.log(`first picture: ${(jump * 100).toFixed(1)}% of it differs from the finished world; one ordinary frame changes ${(usual * 100).toFixed(1)}%`);
    assert.ok(jump < usual + 0.05, `${(jump * 100).toFixed(1)}% of the first picture is not there yet (an ordinary frame changes ${(usual * 100).toFixed(1)}%)`);
  } finally { await g.close(); fs.rmSync(dir, { recursive: true, force: true }); }
});

// Two pictures a sixtieth of a second apart, over and over: what share of the view jumps, and how much it changes on average. The middle value, so that a prompt appearing or
// a bird passing does not count. The strip with the controls at the bottom is left out.
async function restless(g: Lab, dir: string, frames: number) {
  let last: Buffer | null = null; const jump: number[] = [], change: number[] = [];
  for (let k = 0; k < frames; k++) { await g.step(1); const f = path.join(dir, 'now.rgb'); await g.grab(f, 1); const b = fs.readFileSync(f), end = 8 + 960 * 380 * 3;
    if (last) { let n = 0, s = 0; for (let i = 9; i < end; i += 3) { const d = Math.abs(b[i] - last[i]); s += d; if (d > 12) n++; } jump.push(300 * n / (end - 8));
      change.push(3 * s / (end - 8)); }
    last = b; }
  const mid = (v: number[]) => v.sort((a, b) => a - b)[v.length >> 1]; return { jump: mid(jump), change: mid(change) };
}
await test('lab: leaves stir no faster after an hour of play than in the first minute', { timeout: 60_000 }, async () => {
  const g = await Lab.open({ size: '960x540', draw: true, quality: 'low' }), dir = fs.mkdtempSync(path.join(os.tmpdir(), 'monkey-stir-'));
  try {
    g.send('start free'); g.send('set hour 10'); g.send('teleport -740 -999 -362 60'); g.send('settle'); await g.step(60);
    g.send('set clock 0'); await g.step(2); const early = (await restless(g, dir, 24)).change; g.send('set clock 3600'); await g.step(2);
      const late = (await restless(g, dir, 24)).change;
    console.log(`leaves stirring: the picture changes by ${early.toFixed(2)} a frame in the first minute, ${late.toFixed(2)} after an hour`);
    assert.ok(early > 0.1, 'nothing stirs at all'); assert.ok(late < early * 2.5, `${(late / early).toFixed(1)} times as restless after an hour`);
  } finally { await g.close(); fs.rmSync(dir, { recursive: true, force: true }); }
});
await test('lab: shadows lie still while the sun creeps over a still forest', { timeout: 60_000 }, async () => {
  const g = await Lab.open({ size: '960x540', draw: true, quality: 'ultra' }), dir = fs.mkdtempSync(path.join(os.tmpdir(), 'monkey-still-'));
  try {
    g.send('start free'); g.send('set wind 0'); g.send('set time 9'); g.send('teleport -740 -999 -362 60'); g.send('settle'); await g.step(150);
    const { jump } = await restless(g, dir, 40); console.log(`still forest: ${jump.toFixed(2)}% of the view jumps from one frame to the next`);
    assert.ok(jump < 0.55, `${jump.toFixed(2)}% of a windless view jumps every frame`);
  } finally { await g.close(); fs.rmSync(dir, { recursive: true, force: true }); }
});

// ---- What the game costs the machine. The same tour on fixed settings, measured by the game itself (probe resources, held, cost) and held to the ceilings in
// tools/verify/budget.json. Ceilings only ever go down (npm run budget -- --tighten); raising one is loosening a check and needs the owner.
await test('lab: country left behind is given back to the machine, and is the same on return', { timeout: 120_000 }, async () => {
  const g = await Lab.open(); try {
    g.send('start free'); const places = [[-740, -362], [-3000, -1500], [-4260, 552]], seen: number[] = [], look = async (x: number, z: number) => {
      g.send(`teleport ${x} -999 ${z} 0`); await g.step(240); return (await g.probe(`clime ${x} ${z}`)).h; };
    for (const [x, z] of places) seen.push(await look(x, z)); const most = (await g.probe('wood')).tiles;
    let kept = most; for (let k = 0; k < 6 && kept > 100; k++) { await g.step(400); kept = (await g.probe('wood')).tiles; }
    console.log(`  height tiles after three places: ${most}, once settled ${kept}`); assert.ok(kept < 100, `${kept} of ${most} height tiles are still kept`);
    assert.equal(await look(places[0][0], places[0][1]), seen[0], 'the ground came back different');
  } finally { await g.close(); }
});

await test('lab: frames never pile up in front of the card, so the driver needs no memory for them', { timeout: 60_000 }, async () => {
  const g = await Lab.open({ size: '1600x900', draw: true }); try {   // the card has far more to do than the processor here, so it falls behind at once
    g.send('set quality ultra'); g.send('start free'); await g.step(30); g.send('teleport -740 -999 -362 0'); await g.step(240);
    const { waiting } = await g.probe('resources');
    console.log(`  at most ${waiting} frames waiting for the card`); assert.ok(waiting <= 2, `${waiting} frames were waiting for the card at once`);
  } finally { await g.close(); }
});

const BUDGET_FILE = path.join(root, 'tools', 'verify', 'budget.json'), measuredBudget: Record<string, Record<string, number>> = {};
async function budget(label: string, quality: string, size: string) {
  await test(`lab: ${label} graphics stays inside its memory, video-memory and processor budget`, { timeout: 180_000 }, async () => {
    const g = await Lab.open({ size, draw: true });   // the cost of drawing is what is being measured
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
      const all_ = JSON.stringify(m, (_k, v) => typeof v === 'number' ? +v.toFixed(2) : v);   // the whole picture, to tell a driver hiccup from a real leak
      for (const [k, v] of Object.entries(m)) assert.ok(v <= limits[k], `${label} ${k}: ${v.toFixed(2)} is over its budget of ${limits[k]} ${all_}`);
    } finally { await g.close(); }
  });
}
await budget('Low', 'low', '800x500');
await budget('Ultra', 'ultra', '1600x900');
await budget('Photo', 'photo', '1600x900');

fs.mkdirSync(path.join(root, 'reports'), { recursive: true });
fs.writeFileSync(path.join(root, 'reports', 'physics.json'), JSON.stringify(results, null, 1));
for (const r of results) console.log(`${r.name.padEnd(22)} measured ${r.measured.toFixed(4)} ${r.unit}, theory ${r.expected.toFixed(4)}, off by ${(r.error * 100).toFixed(2)}%`);
