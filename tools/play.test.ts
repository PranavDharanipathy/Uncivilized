// Player tests: bots that use only what a person has (keys, mouse, time). A pass here is a claim until the judge confirms it.
//   npm run verify                       the verdict
//   node --test tools/play.test.ts       just the claims, while developing
import assert from 'node:assert/strict';
import type { Player, State, Vec } from './driver.ts';
import { aim, dist, face, heading, menuTo, onSeg, open, play, reach, stepIs, swingLeap, walkTo } from './bots.ts';

await play('menus', async g => {
  await g.step(5); await menuTo(g, 'settings'); assert.equal(g.s.screen, 'settings');
  await g.click(3, 3); assert.equal(g.s.focus, '', 'pressing on empty space lets go of the highlight');
  await g.tap('Tab'); assert.equal(g.s.focus, 'set:sens', 'Tab picks the first row again'); await g.tap('Tab'); assert.notEqual(g.s.focus, 'set:sens', 'and moves on');
  for (let i = 0; i < 30 && g.s.focus !== 'set:sens'; i++) await g.tap('Up');
  await g.tap('Right'); await g.tap('Right'); assert.equal(g.s.controls!.sens.value, '1.10×', 'arrow keys change a setting'); await g.tap('Esc'); assert.equal(g.s.screen, 'title');
  await menuTo(g, 'howto'); assert.equal(g.s.screen, 'howto'); await g.tap('Esc');
  await open(g, 'free'); await g.wait(1.5); const own = 2 * Math.atan(Math.tan(57 * Math.PI / 180) * 500 / 800) * 180 / Math.PI;   // 114 degrees across, not a setting
  assert.ok(Math.abs(g.s.fov - own) < 0.3, `the view should be ${own} degrees high, was ${g.s.fov}`);
  await g.tap('P'); assert.equal(g.s.screen, 'pause');
  const t = g.s.t; await g.wait(1); assert.equal(g.s.t, t, 'time stands still while paused');
  await menuTo(g, 'settings'); await g.tap('Esc'); assert.equal(g.s.screen, 'pause');
  await menuTo(g, 'resume'); assert.equal(g.s.screen, 'game');
  await g.tap('Esc'); await menuTo(g, 'quit'); assert.equal(g.s.screen, 'title');
});

await play('training', async g => {
  await open(g, 'training'); for (let i = 0; i < 90 && g.s.step < 1; i++) { g.mouse(40, 0); await g.step(1); }
  await stepIs(g, 1, 2, 'look around'); await walkTo(g, g.s.objPos!, 0.9); await stepIs(g, 2, 3, 'reach the tree');
  await aim(g, g.s.objPos!); g.keys('Q', 'E'); await stepIs(g, 3, 3, 'grab the trunk');
  g.keys('Q', 'E', 'W'); await stepIs(g, 4, 10, 'climb'); g.keys('Q', 'E');
  for (let i = 0; i < 14; i++) {   // shuffle round the trunk to the side the branch grows from
    const a = Math.atan2(g.s.body[2] + 6, g.s.body[0]) * 180 / Math.PI; if (Math.abs(a) < 35) break;
    g.keys('Q', 'E', a > 0 ? 'D' : 'A'); await g.wait(0.25);
  }
  g.keys('Q'); await aim(g, g.s.objPos!); g.keys('Q', 'E'); await stepIs(g, 5, 3, 'grab the branch');
  g.keys('E'); await stepIs(g, 6, 3, 'hang from the branch');
  await aim(g, g.s.objPos!); g.keys('E', 'Shift', 'W'); await stepIs(g, 7, 8, 'hand over hand'); g.keys('E');
  await face(g, heading(g.s.body, [6.6, 0, -6]), 5); g.keys('E', 'W'); await stepIs(g, 8, 12, 'pump the swing');
  g.keys('Q', 'E'); await swingLeap(g, g.s.objPos!, 35); await stepIs(g, 9, 3, 'catch the vine');
  g.keys(); assert.ok(await g.until(s => s.state === 'done', 6), 'land');
  assert.ok(g.s.sounds.grip > 3 && g.s.sounds.step > 2, 'sound effects were triggered');
  await g.wait(2); assert.equal(g.s.screen, 'result');
});

await play('climb', async g => {
  await open(g, 'climb'); await walkTo(g, g.s.objPos!, 1.25, true); await aim(g, g.s.objPos!);
  g.keys('F'); assert.ok(await g.until(s => s.move === 'climb', 3), 'start climbing');
  g.keys('F', 'Shift', 'W'); assert.ok(await g.until(s => s.state === 'done', 25), 'reach the flag');
  await g.wait(2); assert.equal(g.s.screen, 'result');
});

await play('bananas', async g => {   // the ground-level ones only: this does not prove the whole mission
  await open(g, 'bananas');
  for (let i = 0; i < 4; i++) {
    const low = g.s.goldLeft.filter(b => b[1] - g.s.body[1] < 1.3).sort((a, b) => dist(a, g.s.body) - dist(b, g.s.body));
    if (!low.length) break;
    const n = g.s.gold; await walkTo(g, low[0], 0.45, true); await g.until(s => s.gold > n, 1);
  }
  assert.ok(g.s.gold >= 3, `collected ${g.s.gold}`);
});

await play('canopy', async g => {
  await open(g, 'canopy'); g.keys('Q', 'E'); await g.wait(0.3);
  const bars = ['C0', 'C1', 'C2', 'C3', 'CV', 'C4', 'C5'];
  for (let i = 0; i < 6; i++) {
    const seg = bars[i], next = bars[i + 1], over = (s: State) => onSeg(s, next) || s.state === 'fail';
    assert.ok(onSeg(g.s, seg), `on ${seg}, holding ${g.s.grips}`);
    if (seg === 'CV') {   // wait for the marker to move on to the next bar, or the leap is aimed at the vine in hand
      assert.ok(await g.until(s => s.objPos![0] > s.pivot[0] + 5, 2), 'the marker moves on'); await swingLeap(g, g.s.objPos!, 40, 20);
    }
    else {
      await face(g, 90, 10); g.keys('Q', 'E', 'Shift', 'W');
      await g.until(s => s.grips.some((x, k) => k < 2 && x === seg && s.gripT[k] > 0.93), 8, () => g.look(90, 10, 4)); g.keys('Q', 'E');
      await face(g, g.s.objPos && g.s.objPos[0] > g.s.body[0] + 0.8 ? heading(g.s.body, g.s.objPos) : 90, 18);
      await g.until(s => s.vel[0] > -0.2 && Math.abs(s.vel[2]) < 0.6, 3); await g.tap('Space');
    }
    await g.until(s => over(s) || (s.move !== 'air' && s.grips.slice(0, 2).some(Boolean)), 3);
    for (let k = 0; k < 3 && !over(g.s); k++) {   // caught a side branch: move or hop along to the bar
      if (g.s.objPos) await face(g, heading(g.s.body, g.s.objPos), k ? 30 : 10);
      if (k) { await g.tap('Space'); await g.until(over, 3); } else { g.keys('Q', 'E', 'Shift', 'W'); await g.until(over, 3); g.keys('Q', 'E'); }
    }
    assert.ok(g.s.state !== 'fail' && onSeg(g.s, next), `reach ${next}`);
  }
  await face(g, 90, 5); g.keys('Q', 'E', 'Shift', 'W');
  assert.ok(await g.until(s => s.state === 'done', 9, () => g.look(90, 5, 4)), 'finish');
});

await play('vines', async g => {
  await open(g, 'vines'); g.keys('Q', 'E'); await g.wait(0.3);
  for (let i = 1; i < 7; i++) {
    await swingLeap(g, g.s.objPos!, 40);
    assert.ok(await g.until(s => s.vine >= i || s.state !== 'play', 3) && g.s.state !== 'fail', `vine ${i}`);
  }
  assert.ok(await g.until(s => s.state === 'done', 2), 'finish');
});

async function climbPalm(g: Player) {
  const top = g.s.objPos!; await walkTo(g, [top[0] - 0.9, 0, top[2] - 0.4], 1.4); await aim(g, [top[0] - 0.9, g.s.pos[1] + 0.6, top[2] - 0.4]);
  g.keys('F'); assert.ok(await g.until(s => s.move === 'climb', 3), 'hold the palm'); await face(g, g.s.yaw, 60); g.keys('F', 'W');
}
await play('skills', async g => {
  await open(g, 'skills'); await walkTo(g, g.s.objPos!, 1.1); await stepIs(g, 1, 4, 'banana plant');
  assert.ok(await reach(g, 'banana'), 'banana in reach'); await g.tap('E'); await stepIs(g, 2, 2, 'pick');
  await g.tap('R'); await stepIs(g, 3, 2, 'eat'); await g.tap('E'); await stepIs(g, 4, 2, 'drop the peel'); await g.wait(0.6);
  const peel = g.s.objPos!;
  for (let k = 0; k < 5 && g.s.step < 5; k++) {
    g.keys('S'); await g.wait(0.9); g.keys(); const yaw = heading(g.s.body, peel); await face(g, yaw, 0);
    g.keys('W'); await g.until(s => s.step >= 5, 2, () => g.look(yaw, 0, 3)); g.keys();
  }
  await stepIs(g, 5, 3, 'slip on the peel'); await g.wait(2);
  await climbPalm(g); await stepIs(g, 6, 15, 'climb the palm'); g.keys('F');
  assert.ok(await reach(g, 'coconut', 8), 'coconut in reach'); g.keys('F'); await g.tap('E'); await stepIs(g, 7, 2, 'pick a coconut');
  await g.tap('E'); await stepIs(g, 8, 4, 'it splits open'); g.keys(); await g.until(s => s.move === 'ground' || s.move === 'down', 6); await g.wait(1.8);
  await walkTo(g, g.s.objPos!, 0.9); assert.ok(await reach(g, 'coconut'), 'broken coconut in reach');
  await g.tap('E'); await g.tap('R'); await stepIs(g, 9, 2, 'eat the meat'); await g.tap('E');
  await climbPalm(g); await g.until(s => s.body[1] > s.objPos![1] - 1.8, 15); g.keys('F'); assert.ok(await reach(g, 'coconut', 8), 'second coconut');
  g.keys('F'); await g.tap('E'); g.keys(); await stepIs(g, 10, 8, 'bring it down whole'); await g.wait(1.6);
  await walkTo(g, g.s.objPos!, 1.75); await aim(g, g.s.objPos!); for (let i = 0; i < 7 && g.s.step < 11; i++) { await g.tap('R'); await g.wait(0.25); }
  await stepIs(g, 11, 2, 'crack it on the rock'); await g.tap('R'); await stepIs(g, 12, 2, 'drink'); await g.tap('R'); await g.tap('E');
  const bar = g.s.objPos!; let hung = false;
  for (let k = 0; k < 4 && !hung; k++) {
    await walkTo(g, [bar[0] + 0.55, 0, bar[2]], 0.3); await aim(g, bar); await g.tap('Space'); g.keys('Q', 'E');
    await g.until(s => !!s.grips[0] && !!s.grips[1], 2); hung = g.s.grips[0] === 'BAR' && g.s.grips[1] === 'BAR';
    if (!hung) { g.keys(); await g.wait(1.5); }
  }
  assert.ok(hung, 'hang from the bar'); g.keys('Q', 'E', 'Z', 'C'); assert.ok(await g.until(s => !!s.grips[2] || !!s.grips[3], 4), 'feet up');
  g.keys('Z', 'C'); await stepIs(g, 13, 4, 'upside down'); assert.ok(g.s.upY < 0, 'the view is inverted'); g.keys(); await g.wait(1.5);
  await walkTo(g, [g.s.objPos![0] - 10.5, 0, g.s.objPos![2]], 1); g.keys('W');
  await stepIs(g, 14, 40, 'swim across', s => { if (s.objPos) g.look(heading(s.body, s.objPos), 0, 5); });
  await g.until(s => s.step >= 15 || !s.objPos || dist(s.body, s.objPos) < 1.2, 12, s => { if (s.objPos) g.look(heading(s.body, s.objPos), 0, 6); });
  await stepIs(g, 15, 8, 'dive', s => g.look(s.yaw, -70, 8));
  g.keys('W'); assert.ok(await g.until(s => s.state === 'done', 25, s => g.look(heading(s.body, [-2, 0, 9]), 0, 6)), 'climb out');
});

await play('survival', async g => {
  await open(g, 'survival'); await g.wait(1); const start = { food: g.s.food, water: g.s.water };
  await g.wait(8); assert.ok(g.s.food < start.food - 0.5 && g.s.water < start.water - 0.5, 'hunger and thirst grow'); assert.equal(g.s.predators.length, 3);
  const food = () => g.s.nearFood as Vec | undefined; assert.ok(food(), 'a banana plant is near the start');
  await walkTo(g, food()!, 0.95); assert.ok(await reach(g, 'banana', 16, food), 'banana in reach');
  await g.tap('E'); const before = g.s.food; await g.tap('R'); assert.ok(g.s.food > before + 4, 'eating feeds you'); await g.tap('T');
  await g.wait(10); assert.ok(g.s.alive);
});

await play('jump-level', async g => {   // regression: moving jumps used to flip the view over
  await open(g, 'free');
  for (const how of [['W'], ['W', 'Shift'], ['W', 'D'], ['S'], []]) {
    g.keys(...how); await g.wait(0.8); g.key('Space', true); let worst = 0, up = 1, flew = 0;
    for (let i = 0; i < 60; i++) { await g.step(1); worst = Math.max(worst, Math.abs(g.s.roll)); up = Math.min(up, g.s.upY); if (g.s.move === 'air') flew++; }
    g.key('Space', false); assert.ok(flew > 10, `${how} left the ground`); assert.ok(worst < 6 && up > 0.9, `${how}: rolled ${worst} degrees`); g.keys(); await g.wait(0.6);
  }
});

await play('swing-control', async g => {   // regression: W / A / D must keep swinging, S must brake, hands must stay put
  await open(g, 'canopy'); g.keys('Q', 'E'); await g.wait(0.5);
  for (const [key, yaw] of [['W', 90], ['W', 0], ['D', 90]] as const) {
    await face(g, yaw, 0); const t0 = [...g.s.gripT], dir = (key === 'D' ? yaw + 90 : yaw) * Math.PI / 180; let turns = 0, last = 0;
    g.keys('Q', 'E', key);
    for (let i = 0; i < 180; i++) {
      g.look(yaw, 0, 3); await g.step(2); const v = g.s.vel[0] * Math.sin(dir) - g.s.vel[2] * Math.cos(dir);
      if (Math.abs(v) > 0.5) { if (last && Math.sign(v) !== last) turns++; last = Math.sign(v); }
    }
    assert.ok(turns >= 4, `${key} facing ${yaw}: only ${turns} reversals`); assert.ok(g.s.swingAmp > 35, `${key}: ${g.s.swingAmp} degrees`);
    assert.ok(Math.abs(g.s.gripT[0] - t0[0]) < 0.06, 'hands stay put');
    g.keys('Q', 'E', 'S'); assert.ok(await g.until(s => s.swingAmp < 8, 8), `S brakes (${g.s.swingAmp})`); g.keys('Q', 'E'); await g.wait(0.5);
  }
});

await play('boulder-stand', async g => {   // regression: the camera used to sink into rocks
  await open(g, 'skills'); const rock: Vec = [-24, 0, 5]; await walkTo(g, rock, 1.75); await face(g, heading(g.s.body, rock), 10); const y0 = g.s.body[1];
  g.keys('F', 'W'); assert.ok(await g.until(s => s.move === 'climb', 3), 'hold the rock');
  assert.ok(await g.until(s => s.move === 'ground' && s.body[1] > y0 + 0.6, 12, s => g.look(heading(s.body, rock), 30, 4)), 'top out');
  g.keys(); await g.wait(0.6); const top = g.s.body; for (let i = 0; i < 36; i++) { g.look(g.s.yaw + 10, i < 18 ? 0 : -60, 10); await g.step(4); }
  assert.equal(g.s.move, 'ground'); assert.ok(dist(g.s.body, top) < 0.4 && g.s.body[1] > y0 + 0.6, 'stays on top');
});

await play('settings-pointer', async g => {   // settings behave like any good application when used with a mouse
  await g.step(5); await menuTo(g, 'settings'); const c = (k: string) => g.s.controls![k], mid = (k: string): [number, number] => [(c(k).box[0] + c(k).box[2]) / 2,
      (c(k).box[1] + c(k).box[3]) / 2];
  const [l, , r] = c('sens').box, y = mid('sens')[1], knob = l + (r - l) * (1 - 0.3) / 2.2;
  await g.drag([knob, y], [l + (r - l) * 0.75, y + 90]);   // the pointer wanders off the slider on the way
  assert.equal(c('sens').value, '1.95×', 'the slider follows the pointer until it is let go');
  g.pointer('move', l + 5, y); await g.step(3); assert.equal(c('sens').value, '1.95×', 'and stays put afterwards');
  await g.click(l + (r - l) * 0.25, y); assert.equal(c('sens').value, '0.85×', 'clicking the track goes there');

  const on = c('inv').value, [sx, sy] = mid('inv'); assert.equal(on, 'Off');
  await g.click(sx, sy); assert.equal(c('inv').value, 'On', 'a click flips a switch');
  await g.drag([sx + 12, sy], [sx - 30, sy]); assert.equal(c('inv').value, 'Off', 'dragging the knob over turns it off');
  await g.drag([sx - 12, sy], [sx - 8, sy]); assert.equal(c('inv').value, 'Off', 'a small nudge springs back');
  for (let i = 0; i < 9 && c('freeTime').box[3] > g.s.list![1]; i++) { g.wheel(l, y, -1); await g.step(30); }   // scroll it into sight
  assert.ok(g.s.scroll! > 0 && c('freeTime').box[3] <= g.s.list![1], 'the wheel brings the next rows into sight'); const pick = mid('freeTime');
  await g.drag([pick[0] + 34, pick[1]], [l - 200, pick[1] - 60]); assert.equal(c('freeTime').value, 'Cycle', 'letting go elsewhere is not a click');
  const [gl, , gr] = c('freeTime').box; await g.click(gl + (gr - gl) * 0.88, mid('freeTime')[1]); assert.equal(c('freeTime').value, 'Night', 'click the choice you want');
  await g.click(gl + (gr - gl) * 0.12, mid('freeTime')[1]); assert.equal(c('freeTime').value, 'Cycle');

  assert.ok(g.s.scrollMax! > 100, 'the list is longer than the window'); const from = g.s.scroll!; g.wheel(l, y, -1); await g.step(2); const first = g.s.scroll!; await g.step(30);
  assert.ok(first > from && first < g.s.scroll! - 5, `the wheel glides (${first} then ${g.s.scroll})`); assert.equal(c('sens').value, '0.85×', 'the wheel never changes a setting');
  const t = g.s.thumb!, tx = (t[0] + t[2]) / 2; await g.drag([tx, (t[1] + t[3]) / 2], [tx - 150, 480]); await g.step(20);
  assert.ok(Math.abs(g.s.scroll! - g.s.scrollMax!) < 1, 'dragging the bar reaches the end');
});

await play('steady-view', async g => {   // regression: walking, jumping, climbing and swimming used to tilt the view by themselves
  await open(g, 'skills'); let worst = 0, what = '';
  const hold = async (name: string, frames: number, ...keys: string[]) => {
    g.keys(...keys); const p = g.s.pitch;
    for (let i = 0; i < frames; i++) { await g.step(1); const off = Math.max(Math.abs(g.s.pitch - p), Math.abs(g.s.roll)); if (off > worst) { worst = off; what = name; } }
  };
  await face(g, 180, 25); await hold('walk', 60, 'W'); await hold('strafe', 60, 'D'); await hold('back', 50, 'S'); await hold('gallop', 50, 'A', 'Shift');
    await hold('jump', 60, 'W', 'Space'); g.keys(); await g.wait(0.5);
  const rock: Vec = [-24, 0, 5]; await walkTo(g, rock, 1.75); await face(g, heading(g.s.body, rock), 10); g.keys('F');
    assert.ok(await g.until(s => s.move === 'climb', 3), 'hold the rock');
  await g.wait(0.3); await hold('climb', 50, 'F', 'W'); g.keys(); await g.wait(1);
  assert.ok(worst < 1, `the view moved by itself: ${worst.toFixed(1)} degrees during ${what}`);
});

await play('branch-run', async g => {   // pull up onto a branch, stand, sprint along it and leap to the next one
  await open(g, 'canopy'); g.keys('Q', 'E'); await g.wait(0.5); await face(g, 90, 55); assert.ok(g.s.canMount, 'the branch overhead can be climbed onto');
  await g.tap('Space'); g.keys(); assert.ok(await g.until(s => s.move === 'ground' && s.onBranch, 3), 'stand on the branch');
  await g.wait(0.6); assert.ok(g.s.onBranch && Math.hypot(...g.s.vel) < 0.3, 'balance without help');
  await face(g, 270, -10); const x0 = g.s.body[0]; g.keys('W'); await g.until(s => s.body[0] < x0 - 1.2, 3); g.keys(); await g.wait(0.4);
    assert.ok(g.s.onBranch, 'walk back along it');
  await face(g, 90, 0); const [x, fast] = [g.s.body[0], { v: 0 }]; g.keys('W', 'Shift');
  await g.until(s => s.body[0] > 19.7 || !s.onBranch, 4, s => { if (s.onBranch) fast.v = Math.max(fast.v, Math.hypot(...s.vel)); g.look(90, 0, 4); });
  assert.ok(g.s.body[0] > x + 2 && fast.v > 4.5, `sprint along it (${fast.v.toFixed(1)} m/s)`);
  await g.tap('Space'); g.keys('W', 'Q', 'E'); assert.ok(await g.until(s => onSeg(s, 'C1') || s.state === 'fail', 3) && g.s.state !== 'fail', 'leap and catch the next bar');
});

await play('canopy-top', async g => {   // climb a tree, push up through its crown, and stand out on top of the leaves
  await open(g, 'free'); const trunk: Vec = [0, 0, -6]; await walkTo(g, trunk, 1.15); await aim(g, [0, g.s.pos[1] + 0.3, -6]); const y0 = g.s.body[1];
  g.keys('F'); assert.ok(await g.until(s => s.move === 'climb', 3), 'hold the trunk'); await face(g, heading(g.s.body, trunk), 65); g.keys('F', 'W');
  assert.ok(await g.until(s => s.canMount && s.body[1] > y0 + 8, 20, s => g.look(heading(s.body, trunk), 60, 5)), `the crown is in reach (${(g.s.body[1] - y0).toFixed(1)} m up)`);
  g.keys('F'); await g.tap('Space'); g.keys(); assert.ok(await g.until(s => s.onLeaves && s.move === 'ground', 5), 'come out on top');
  for (let i = 0; i < 30; i++) { await g.step(4); assert.ok(g.s.onLeaves, 'it keeps bearing the weight'); }
  assert.ok(g.s.onLeaves && g.s.body[1] > y0 + 9, `the leaves carry it (${g.s.move}, ${(g.s.body[1] - y0).toFixed(1)} m up)`);
});

await play('bug-snack', async g => {   // take an insect out of the air and eat it
  await open(g, 'free'); const caught = () => g.s.events.some(e => e.type === 'catch');
  for (let i = 0; i < 2400 && !caught(); i++) {
    const b = g.s.nearBug; if (b) { const off = g.lookAt(b, 16), d = Math.hypot(b[0] - g.s.body[0], b[2] - g.s.body[2]); g.key('W', d > 0.8 && off < 30); } else g.key('W', false);
    await g.step(1); if (g.s.itemReach[1] === 'bug') await g.tap('E', 2);
  }
  g.keys(); assert.ok(caught(), 'caught one'); await g.step(5); await g.tap('R'); assert.ok(g.s.events.some(e => e.type === 'eat' && e.what === 'bug'), 'and ate it');
});

await play('hide', async g => {   // sit still inside a bush and you can no longer be seen; stand up and walk off and you can
  await open(g, 'survival'); await g.wait(0.5); assert.ok(g.s.nearBush, 'there is a bush near by'); assert.ok(g.s.hidden < 0.1, 'in the open at first'); const bush = g.s.nearBush!;
  await walkTo(g, bush, 0.35); g.keys(); await g.wait(2.5); assert.ok(g.s.hidden > 0.8, `hidden ${g.s.hidden}`);
  g.keys('W', 'Shift'); await g.wait(1.5); g.keys(); await g.step(2); assert.ok(g.s.hidden < 0.5, 'running out gives you away');
});

await play('crouch', async g => {   // one press goes down and stays down with no key held; a second press, or a jump, stands up
  await open(g, 'free'); await face(g, 90, 0);   // away from the tree in front
  const pace = async () => { g.keys('W'); await g.wait(1); const a = [...g.s.body]; await g.wait(1); g.keys();
    const v = Math.hypot(g.s.body[0] - a[0], g.s.body[2] - a[2]); await g.wait(0.6); return v; };
  const walk = await pace(); await g.tap('Ctrl'); await g.wait(0.8); assert.ok(g.s.crouched && g.s.low > 0.9, 'down, and nobody is holding the key');
  const creep = await pace(); assert.ok(g.s.crouched, 'still down after a walk');
    assert.ok(creep > 0.3 && creep < walk * 0.75, `crept at ${creep.toFixed(2)} m/s, walked at ${walk.toFixed(2)}`);
  await g.tap('Ctrl'); await g.wait(0.8); assert.ok(!g.s.crouched && g.s.low < 0.05, 'the second press stands up');
  await g.tap('Ctrl'); await g.wait(0.6); assert.ok(g.s.crouched); await g.tap('Space'); await g.wait(1.5); assert.ok(!g.s.crouched, 'a jump stands the body up');
});

await play('mainland', async g => {   // leave the island on foot, over the sandbar
  await open(g, 'free'); const beach = g.s.shore, land = g.s.mainland; let last = [...g.s.body], stuck = 0;
  const go = (to: Vec, radius: number, seconds: number) => g.until(s => dist(s.body, to) < radius, seconds, s => {
    const moved = Math.hypot(s.body[0] - last[0], s.body[2] - last[2]); stuck = moved < 0.05 ? stuck + 1 : Math.max(0, stuck - 1); last = [...s.body];
    const round = stuck > 8 ? 70 : 0; if (stuck > 30) stuck = 0; g.look(heading(s.body, to) + round, 0, 12); g.key('W', true); g.key('Shift', true);
      g.key('Space', stuck > 4 && stuck % 12 < 4);
  });
  assert.ok(await go(beach, 12, 120), `reach the beach (${dist(g.s.body, beach).toFixed(0)} m short)`);
    const n = Math.hypot(land[0] - beach[0], land[2] - beach[2]), bend: Vec = [(beach[0] + land[0]) / 2 - (land[2] - beach[2]) / n * 34, 0,
    (beach[2] + land[2]) / 2 + (land[0] - beach[0]) / n * 34];
  assert.ok(await go(bend, 12, 80), 'halfway along the sandbar'); assert.ok(await go(land, 12, 80), 'the mainland'); g.keys(); await g.wait(1); assert.equal(g.s.move, 'ground');
    assert.ok(g.s.body[1] > 1.5, 'on dry land');
});

await play('upside-fall', async g => {   // let go while hanging upside down: nothing turns you the right way up on the way down
  await open(g, 'skills'); const bar = g.s.objPos!; await walkTo(g, g.s.objPos!, 1.1); let hung = false;
  const barAt: Vec = [-19, 0, -2.8];
  for (let k = 0; k < 4 && !hung; k++) {
    await walkTo(g, [barAt[0] + 0.55, 0, barAt[2]], 0.3); await aim(g, [barAt[0], g.s.pos[1] + 1.4, barAt[2]]); await g.tap('Space'); g.keys('Q', 'E');
    await g.until(s => !!s.grips[0] && !!s.grips[1], 2); hung = g.s.grips[0] === 'BAR' && g.s.grips[1] === 'BAR'; if (!hung) { g.keys(); await g.wait(1.5); }
  }
  assert.ok(hung && !!bar, 'hang from the bar'); g.keys('Q', 'E', 'Z', 'C'); assert.ok(await g.until(s => !!s.grips[2] || !!s.grips[3], 4), 'feet up');
  g.keys('Z', 'C'); assert.ok(await g.until(s => s.upY < -0.9, 4), 'upside down'); await g.wait(1.2); g.keys(); const ups: number[] = [];
  for (let i = 0; i < 60; i++) { await g.step(1); if (g.s.move === 'air') ups.push(g.s.upY); }
  assert.ok(ups.length >= 16, `fell for ${ups.length} frames`); assert.ok(ups.slice(0, 16).every(u => u < -0.85),
    `the view righted itself in the air: ${ups.slice(0, 16).map(u => u.toFixed(2))}`);
});

await play('soak', async g => {   // five minutes of mashing must never break the simulation
  await open(g, 'free'); const K = ['W', 'A', 'S', 'D', 'Q', 'E', 'Z', 'C', 'F', 'Space', 'Shift', 'R', 'T', 'X'];
  let seed = 12345; const r = () => (seed = (seed * 1103515245 + 12345) % 2147483648) / 2147483648;
  for (let i = 0; i < 900; i++) {
    for (const k of K) if (r() < 0.16) g.key(k, r() < (k === 'W' ? 0.8 : 0.45));
    g.mouse((r() - 0.5) * 900, (r() - 0.5) * 300); await g.step(20);
    assert.ok(g.s.pos.every(Number.isFinite) && g.s.body[1] > -18 && g.s.body[1] < 140, `body at ${g.s.body}`); assert.equal(g.s.screen, 'game');
  }
});
