// What the GAME must show for each player test to count. Tests cannot see or choose this. A test without a rule here fails,
// and a rule without a recording fails, so tests can be neither added quietly nor dropped quietly.
import type { GameEvent, State } from '../driver.ts';

export interface Rule { events: [type: string, what?: string][]; minMissionTime?: number; minFrames: number; minKeys: number;
  extra?: (snaps: State[], events: GameEvent[]) => string | null }
const steps = (names: string[]): [string, string][] => names.map(n => ['step_complete', n]);
const travelled = (s: State[]) => s.reduce((d, x, i) => i && x.screen === 'game' && s[i - 1].screen === 'game' ? d + Math.hypot(x.body[0] - s[i - 1].body[0],
    x.body[2] - s[i - 1].body[2]) : d, 0);

export const EVIDENCE: Record<string, Rule> = {
  menus: { events: [['screen', 'settings'], ['screen', 'howto'], ['screen', 'pause'], ['mission_start', 'free']], minFrames: 120, minKeys: 30 },
  training: {
    minFrames: 420, minKeys: 20, minMissionTime: 7,   // 6.7 m walk at 3 m/s + 4.4 m climb at 1.5 m/s + 3 m hand over hand at 1.6 m/s = 7 s
    events: [...steps(['Look around', 'Walk to the tree', 'Grab the trunk with both hands', 'Climb up to the branch', 'Grab the branch', 'Let go of the trunk', 'Shimmy to the end',
      'Build a swing', 'Leap and catch the vine', 'Drop to the ground']), ['leap'], ['mission_complete', 'training']],
  },
  climb: { events: [['hold', 'climb'], ['mission_complete', 'climb']], minMissionTime: 8, minFrames: 480, minKeys: 8 },   // about 19 m at 2.4 m/s at best
  bananas: { events: [['mission_start', 'bananas'], ['banana']], minFrames: 180, minKeys: 10, extra: s => s.at(-1)!.gold >= 3 ? null : `only ${s.at(-1)!.gold} bananas` },
  canopy: { events: [['leap'], ['hold', 'swing'], ['mission_complete', 'canopy']], minMissionTime: 10, minFrames: 600, minKeys: 20 },
      // 32 m: about 20 m hand over hand at 2.4 m/s plus gaps at 7 m/s
  vines: { events: [['leap'], ['hold', 'swing'], ['mission_complete', 'vines']], minMissionTime: 2.8, minFrames: 170, minKeys: 15,
      // 19.8 m between the first and last vine at a 7 m/s leap
    extra: (_s, e) => new Set(e.filter(x => x.type === 'vine').map(x => x.n)).size === 6 ? null : 'a vine was skipped' },
  skills: {
    minFrames: 2400, minKeys: 60, minMissionTime: 40,
    events: [['pick', 'banana'], ['eat', 'banana'], ['slip'], ['pick', 'coconut'], ['coconut_break'], ['eat', 'coconut'], ['coconut_crack', 'smash'], ['drink', 'coconut'],
      ...steps(['Hang upside down', 'Swim across the pond', 'Dive to the bottom', 'Climb out']), ['mission_complete', 'skills']],
    extra: s => s.some(x => x.upY < 0 && x.move === 'swing') ? null : 'the view was never upside down',
  },
  survival: {
    events: [['mission_start', 'survival'], ['pick', 'banana'], ['eat', 'banana']], minFrames: 1100, minKeys: 12,
    extra: s => { const a = s.filter(x => x.mode === 'survival');
      return a.length && a.every(x => x.alive) && a.at(-1)!.water < a[0].water - 3 ? null : 'died, or thirst did not grow'; },
  },
  'jump-level': { events: [['jump']], minFrames: 450, minKeys: 20,
      extra: s => Math.max(...s.filter(x => x.screen === 'game').map(x => Math.abs(x.roll))) < 6 ? null : 'the view rolled over during a jump' },
  'swing-control': { events: [['hold', 'swing']], minFrames: 1000, minKeys: 12,
      extra: s => Math.max(...s.map(x => x.swingAmp)) > 35 && s.at(-1)!.swingAmp < 25 ? null : 'no big swing followed by a braked one' },
  'boulder-stand': { events: [['grab', 'rock'], ['hold', 'climb']], minFrames: 250, minKeys: 8, extra: s => s.at(-1)!.move === 'ground' ? null : 'did not end up standing' },
  'settings-pointer': {
    events: [['setting', 'sens'], ['setting', 'inv'], ['setting', 'freeTime']], minFrames: 100, minKeys: 4,
    extra: s => { const c = s.flatMap(x => x.controls ? [x.controls] : []);
      return new Set(c.map(x => x.sens.value)).size > 5 && s.at(-1)!.scroll! > 100 ? null : 'no slider was dragged, or nothing was scrolled'; },
  },
  'steady-view': {   // while the body moves and nobody touches the mouse, pitch must not change and the horizon must stay level
    events: [['jump'], ['hold', 'climb']], minFrames: 300, minKeys: 14,
    extra: s => { let run = 0, best = 0; s.forEach((x, i) => {
      run = i && Math.hypot(...x.vel) > 1 && Math.abs(x.pitch - s[i - 1].pitch) < 0.01 && Math.abs(x.roll) < 1 ? run + 1 : 0; best = Math.max(best, run); });
      return best > 100 ? null : `only ${best} steady frames in a row`; },
  },
  'branch-run': {
    events: [['mount'], ['mounted'], ['jump'], ['hold', 'swing']], minFrames: 150, minKeys: 10,
    extra: s => s.some(x => x.onBranch && x.move === 'ground' && Math.hypot(x.vel[0], x.vel[2]) > 4.5) ? null : 'never sprinted on a branch',
  },
  'canopy-top': {   // at least 8 m of trunk at 1.5 m/s
    events: [['hold', 'climb'], ['emerge'], ['mounted', 'canopy']], minFrames: 320, minKeys: 8,
    extra: s => { const on = s.filter(x => x.onLeaves && x.move === 'ground');
      return on.length > 10 && Math.max(...on.map(x => x.body[1])) > s[0].body[1] + 8 ? null : 'never stood on top of a crown'; },
  },
  'bug-snack': { events: [['catch'], ['pick', 'bug'], ['eat', 'bug']], minFrames: 60, minKeys: 8 },
  hide: {
    events: [['mission_start', 'survival']], minFrames: 200, minKeys: 8,
    extra: s => { const k = s.findIndex(x => x.hidden > 0.8); return k > 0 && s.slice(0,
      k).some(x => x.hidden < 0.1) && s.at(-1)!.hidden < 0.5 ? null : 'was not seen, then hidden, then seen again'; },
  },
  crouch: {   // down, up, down again, then a jump: about 10 s
    events: [['crouch', 'down'], ['crouch', 'up'], ['crouch', 'down'], ['jump']], minFrames: 480, minKeys: 8,
    // The judge sees one state per step command, and one command can be many frames, so the time down is counted in the game's own frames. Standing up in between ends it.
    extra: (s, e) => { let from = -1, best = 0, prev = s[0]!; const rose = (a: number, b: number) => e.some(v => v.type === 'crouch' && v.what === 'up' && v.t > a && v.t <= b);
      for (const x of s) { const down = x.low > 0.9 && x.move === 'ground'; if (!down) from = -1; else if (from < 0 || rose(prev.t, x.t)) from = x.frames;
        if (down) best = Math.max(best, x.frames - from); prev = x; }
      return best >= 100 && s.at(-1)!.low < 0.1 ? null : `stayed down for only ${best} frames, or did not stand up again`; },
  },
  mainland: {   // some 750 m; at a 7 m/s gallop that is 107 s, or 6400 frames
    events: [['mission_start', 'free']], minFrames: 6000, minKeys: 8,
    extra: s => { const e = s.at(-1)!; return travelled(s) > 700 && Math.hypot(e.body[0] - e.mainland[0],
      e.body[2] - e.mainland[2]) < 25 && e.move === 'ground' ? null : `did not get there (${travelled(s).toFixed(0)} m travelled)`; },
  },
  'upside-fall': {   // hang, swing the feet up, let go: about 6 s of moves
    events: [['hold', 'swing'], ['release']], minFrames: 300, minKeys: 10,
    extra: s => { let run = 0, best = 0; for (const x of s) { run = x.move === 'air' && x.upY < -0.85 ? run + 1 : x.move === 'air' ? 0 : run; best = Math.max(best, run); }
      return best >= 16 ? null : `upside down for only ${best} frames of the fall`; },
  },
  soak: { events: [['mission_start', 'free']], minFrames: 18000, minKeys: 800, extra: s => travelled(s) > 100 ? null : `only moved ${travelled(s).toFixed(0)} m` },
};
