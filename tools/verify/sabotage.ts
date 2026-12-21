// Do the tests notice a broken game? Each fault below breaks one thing on purpose; the named test must then fail.
// A test that still passes is not testing what it claims to.
import { spawnSync } from 'node:child_process';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import { root } from '../driver.ts';
import { finding, isMain, writeReport, type Finding } from './common.ts';

const CASES: [fault: string, file: string, test: string, breaks: string][] = [
  ['gravity', 'lab.test.ts', 'lab: free fall follows gravity with quadratic air drag', 'gravity is halved'],
  ['gravity', 'lab.test.ts', 'lab: a hanging body swings with the period of a real pendulum', 'gravity is halved'],
  ['no_rise', 'lab.test.ts', 'lab: holding Space rises faster than one stroke', 'holding Space under water does nothing (a bug the web version shipped with)'],
  ['no_break', 'play.test.ts', 'skills', 'coconuts never break'],
  ['no_pump', 'play.test.ts', 'swing-control', 'W / A / D do not swing you'],
  ['no_pump', 'play.test.ts', 'vines', 'W / A / D do not swing you'],
  ['no_drain', 'play.test.ts', 'survival', 'hunger and thirst never grow'],
  ['flip', 'play.test.ts', 'jump-level', 'every jump is a somersault (a bug the web version once had)'],
  ['look_drift', 'play.test.ts', 'steady-view', 'moving about slowly tilts the view (a bug the owner found)'],
  ['no_drag', 'play.test.ts', 'settings-pointer', 'sliders and switches cannot be dragged'],
  ['no_mount', 'play.test.ts', 'branch-run', 'there is no way up onto a branch'],
  ['stiff_vine', 'lab.test.ts', 'lab: a vine stretches and bounces like a spring', 'vines are stiff rods'],
  ['no_canopy', 'play.test.ts', 'canopy-top', 'the tops of trees do not bear any weight'],
  ['no_catch', 'play.test.ts', 'bug-snack', 'insects can never be caught'],
  ['no_hide', 'play.test.ts', 'hide', 'bushes hide nobody'],
  ['no_bar', 'play.test.ts', 'mainland', 'there is no sandbar to the mainland'],
  ['steel_trees', 'lab.test.ts', 'lab: a branch bends like a tapering beam, and breaks when the wood is overstressed', 'branches do not bend'],
  ['no_shelter', 'lab.test.ts', 'lab: wind follows the logarithmic profile and drops in the lee of a boulder', 'nothing shelters you from the wind'],
  ['full_moon', 'lab.test.ts', 'lab: the moon goes through its phases', 'the moon is always full'],
  ['no_fall_harm', 'lab.test.ts', 'lab: a fall hurts a jaguar as it hurts a monkey', 'falling hurts no one'],
  ['no_drift', 'lab.test.ts', 'lab: blood spreads through water by diffusion', 'blood does not spread in water'],
  ['no_heal', 'lab.test.ts', 'lab: wounds bleed and mend, a lost limb stays lost, and the right plant helps', 'medicinal plants do nothing'],
  ['air_right', 'play.test.ts', 'upside-fall', 'the body and view right themselves in mid-air'],
  ['eye_inside', 'lab.test.ts', 'lab: the eye is never inside its own body', 'the eye can sink into the body'],
  ['no_ripple', 'lab.test.ts', 'lab: ripples spread across water at the speed of the waves', 'water never ripples'],
  ['no_brush', 'lab.test.ts', 'lab: leaves give way, and the branch that carries them moves', 'leaves and twigs are rigid'],
  ['waste_memory', 'lab.test.ts', 'lab: Low graphics stays inside its memory, video-memory and processor budget', '96 MB of memory is held for nothing'],
  ['waste_card', 'lab.test.ts', 'lab: Low graphics stays inside its memory, video-memory and processor budget', '64 MB of video memory is held for nothing'],
  ['waste_time', 'lab.test.ts', 'lab: Low graphics stays inside its memory, video-memory and processor budget', 'every frame wastes 12 ms of processor time'],
  ['climb_tilt', 'lab.test.ts', 'lab: a climber never gets stuck below the top of a tree', 'the body drags the view off the trunk while climbing (a bug the owner found)'],
];
export function sabotage(): Finding[] {
  const out: Finding[] = [], log: Record<string, string> = {};
  for (const [fault, file, name, breaks] of CASES) {
    const runs = fs.mkdtempSync(path.join(os.tmpdir(), 'monkey-sabotage-')), pattern = `^${name.replace(/[.*+?^${}()|[\]\\]/g, '\\$&')}$`;
    const env = { ...process.env, MONKEY_FAULT: fault, MONKEY_RUNS: runs }; delete (env as Record<string, unknown>).NODE_TEST_CONTEXT;
    const r = spawnSync(process.execPath, ['--test', '--test-reporter=tap', '--test-name-pattern', pattern, path.join(root, 'tools', file)], { env, encoding: 'utf8' });
    fs.rmSync(runs, { recursive: true, force: true });
    const ran = new RegExp(`^\\s*(not )?ok \\d+ - ${name.replace(/[.*+?^${}()|[\]\\]/g, '\\$&')}\\s*$`, 'm').exec(r.stdout), noticed = !!ran?.[1] && !/the game exited/.test(r.stdout);
    log[`${fault} / ${name}`] = !ran ? 'did not run' : noticed ? 'noticed' : 'missed';
    console.log(`  ${noticed ? 'noticed' : 'MISSED '}  ${name}: ${breaks}`);
    if (!noticed) out.push(finding('M1', `"${name}" does not notice that ${breaks}${ran ? '' : ' (the test did not run)'}`));
  }
  writeReport('sabotage.json', log); return out;
}
if (isMain(import.meta.url)) process.exit(sabotage().length ? 1 : 0);
