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
  ['spiral', 'lab.test.ts', 'lab: looking up and climbing goes up the tree, not round it', 'climbing carries the body round the trunk or off along a branch'],
  ['spiral', 'lab.test.ts', 'lab: a climber goes on past a leaning fork, and off a boulder on to the tree', 'climbing stops for good on a leaning arm or half on a boulder'],
  ['spiral', 'lab.test.ts', 'lab: the plank roots of a great tree lead a climber up on to its trunk', 'a climber stays on the root and never reaches the trunk'],
  ['slick_bark', 'lab.test.ts', 'lab: a trunk stops the body before the eye reaches the wood, and its bark slows a body that rubs past', 'bark is as smooth as a wall'],
  ['see_through', 'lab.test.ts', 'lab: a trunk stops the body before the eye reaches the wood, and its bark slows a body that rubs past', 'the eye can look through a trunk'],
  ['ghost_limbs', 'lab.test.ts', 'lab: limbs do not pass through each other, and crossed arms turn the body back', 'limbs pass through each other'],
  ['no_crouch', 'play.test.ts', 'crouch', 'crouching does nothing'],
  ['no_crouch', 'lab.test.ts', 'lab: crouching is a switch: lower, slower, and a deeper push for the jump', 'crouching does nothing'],
  ['stiff_torso', 'lab.test.ts', 'lab: turning the chest and pushing the shoulder out makes a reaching arm longer', 'the chest never helps a reach'],
  ['climb_tilt', 'lab.test.ts', 'lab: a climber never gets stuck below the top of a tree', 'the body drags the view off the trunk while climbing (a bug the owner found)'],
  ['no_photo', 'lab.test.ts', 'lab: the photographic level can be chosen in the menu, is saved, and gives its memory back', 'the photographic level silently draws Ultra'],
  ['flat_sea', 'lab.test.ts', 'lab: the photographic sea has waves on it when a game begins at that level', 'the squares the small waves are summed into are never made'],
  ['even_grass', 'lab.test.ts', 'lab: tall grass grows thick where the land dips and water gathers, in every open country',
    'the land and its water have no say in where grass grows tall'],
  ['still_vines', 'lab.test.ts', 'lab: a vine leans with the wind, and swings home at the rate of a hanging rope', 'the wind passes the vines by'],
  ['dark_seam', 'lab.test.ts', 'lab: the ground has no dark dashes where two pieces of it meet', 'the edge of a piece of ground takes a wrong water height'],
  ['blue_hills', 'lab.test.ts', 'lab: mountains far away fade into the colour of the sky behind them', 'far fog has one fixed colour instead of that of the sky'],
  ['leaf_specks', 'lab.test.ts', 'lab: a leaf held close has veins on it, not specks', 'slopes are worked out from world places too coarse for a near leaf'],
  ['cut_rings', 'lab.test.ts', 'lab: a trunk is one piece, with no ring where two lengths of it meet', 'the disc that ends each length of wood stands out of the bark'],
  ['black_sea', 'lab.test.ts', 'lab: the photographic sea is lit right up to the shore', 'water reads shadow maps that the photographic level does not have'],
  ['no_photo', 'lab.test.ts', 'lab: photographic sunlight reddens with the air it crosses', 'the photographic level silently draws Ultra'],
  ['no_photo', 'lab.test.ts', 'lab: photographic light keeps detail in the sun where Ultra burns out', 'the photographic level silently draws Ultra'],
  ['bare_start', 'lab.test.ts', 'lab: the first picture after the loading screen already has its ground and its trees', 'the loading screen gives way before the land is there'],
  ['no_pace', 'lab.test.ts', 'lab: frames never pile up in front of the card, so the driver needs no memory for them', 'the game draws on however far the card has fallen behind'],
  ['keep_land', 'lab.test.ts', 'lab: country left behind is given back to the machine, and is the same on return', 'every height tile ever worked out is kept for good'],
  ['clock_wind', 'lab.test.ts', 'lab: leaves stir no faster after an hour of play than in the first minute',
    'every small gust shakes the leaves harder the longer the game has run'],
  ['shadow_hops', 'lab.test.ts', 'lab: shadows lie still while the sun creeps over a still forest',
    'the shadow grid turns about the middle of the world, so every shadow edge hops'],
  ['hard_shadows', 'lab.test.ts', 'lab: a photographic shadow softens with distance as the size of the sun makes it', 'every shadow is equally soft'],
  ['no_history', 'lab.test.ts', 'lab: the photographic picture stands still when nothing moves', 'each frame is shown raw, so fine leaves shimmer'],
  ['no_motion', 'lab.test.ts', 'lab: the photographic picture leaves no trail when the eye turns', 'the last picture is not moved along, so everything smears'],
  ['flat_day', 'lab.test.ts', 'lab: the day warms and cools along the measured curve', 'every hour of the day is as warm as the last'],
  ['no_lapse', 'lab.test.ts', 'lab: air cools with height, and thins with height and warmth as a gas does', 'the air is as warm high up as on the ground'],
  ['thin_air', 'lab.test.ts', 'lab: thin air holds a falling body back less than thick air', 'the air weighs the same everywhere'],
  ['no_breeze', 'lab.test.ts', 'lab: the breeze blows from the sea by day and from the land by night', 'warm land and cool sea move no air'],
  ['no_gusts', 'lab.test.ts', 'lab: gusts are as strong, and as large, as the measured spectrum of the wind', 'the wind blows without gusts'],
  ['fast_waves', 'lab.test.ts', 'lab: long waves on the sea outrun short ones, each at its own speed', 'waves run half as fast again as water allows'],
  ['stale_waves', 'lab.test.ts', 'lab: the wind raises waves as high as its strength and the open water allow', 'the waves take no notice of the wind'],
  ['flat_rivers', 'lab.test.ts', 'lab: a stream runs as fast as its slope, depth and bed allow', 'a stream runs by its slope alone, however deep it is'],
  ['leaky_water', 'lab.test.ts', 'lab: water that is disturbed is moved, not made or lost', 'a tenth of the water that flows into a hollow is lost'],
  ['no_added_mass', 'lab.test.ts', 'lab: a body under water has to move the water round it too', 'a body speeds up in water as if there were nothing round it'],
  ['flat_float', 'lab.test.ts', 'lab: a floating body sinks in until it has pushed its own weight of water aside', 'water is a tenth lighter than it is'],
  ['warm_water', 'lab.test.ts', 'lab: cold water takes the warmth out of a body faster than colder air', 'water takes no more warmth than wet fur in the air'],
  ['slow_beat', 'lab.test.ts', 'lab: birds beat their wings at the rates measured on real ones', 'birds flap in slow motion'],
  ['floating_feet', 'lab.test.ts', 'lab: a perched bird stands on its perch with its wings folded', 'birds hover above their branch'],
  ['open_wings', 'lab.test.ts', 'lab: a perched bird stands on its perch with its wings folded', 'birds sit with their wings spread'],
  ['any_bird', 'lab.test.ts', 'lab: each bird lives only where it belongs', 'every bird lives everywhere'],
  ['slow_bugs', 'lab.test.ts', 'lab: insects beat their wings at the rates measured on real ones', 'insects flap in slow motion'],
  ['same_wings', 'lab.test.ts', 'lab: the four wings of a dragonfly beat out of step, a morpho flaps its two pairs as one', 'all four wings of a dragonfly beat together'],
  ['same_wings', 'lab.test.ts', 'lab: an insect at rest stands on something real, in the posture of its kind', 'every insect rests with its wings the same way'],
  ['floating_bugs', 'lab.test.ts', 'lab: an insect at rest stands on something real, in the posture of its kind', 'insects rest on air'],
  ['any_bug', 'lab.test.ts', 'lab: insects keep to their hours, their warmth and their country', 'every insect is everywhere at every hour'],
];
export function sabotage(): Finding[] {
  const out: Finding[] = [], log: Record<string, string> = {};
  for (const [fault, file, name, breaks] of CASES) {
    const runs = fs.mkdtempSync(path.join(os.tmpdir(), 'monkey-sabotage-')), pattern = `^${name.replace(/[.*+?^${}()|[\]\\]/g, '\\$&')}$`;
    const env = { ...process.env, MONKEY_FAULT: fault, MONKEY_RUNS: runs }; delete (env as Record<string, unknown>).NODE_TEST_CONTEXT;
    const r = spawnSync(process.execPath, ['--test', '--test-reporter=tap', '--test-name-pattern', pattern, path.join(root, 'tools', file)], { env, encoding: 'utf8' });
    fs.rmSync(runs, { recursive: true, force: true });
    const ran = new RegExp(`^\\s*(not )?ok \\d+ - ${name.replace(/[.*+?^${}()|[\]\\]/g, '\\$&')}\\s*$`, 'm').exec(r.stdout),
      noticed = !!ran?.[1] && !/the game exited/.test(r.stdout);
    log[`${fault} / ${name}`] = !ran ? 'did not run' : noticed ? 'noticed' : 'missed';
    console.log(`  ${noticed ? 'noticed' : 'MISSED '}  ${name}: ${breaks}`);
    if (!noticed) out.push(finding('M1', `"${name}" does not notice that ${breaks}${ran ? '' : ' (the test did not run)'}`));
  }
  writeReport('sabotage.json', log); return out;
}
if (isMain(import.meta.url)) process.exit(sabotage().length ? 1 : 0);
