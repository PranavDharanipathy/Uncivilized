# Approvals

Every change to the files that decide pass or fail, newest last. Written by `npm run approve`. See `docs/verification.md`.

## 2026-12-19
First lock of the new verification system, made by the agent that wrote it. The owner asked for the system but has not yet reviewed these files. Time limits in evidence.ts were set from distances and speeds after first guesses proved wrong.

Files: package.json, physics/ledger.json, reference/web/src/00_head.html, reference/web/src/01_core.js, reference/web/src/02_terrain.js, reference/web/src/03_world.js, reference/web/src/04_water.js, reference/web/src/05_player.js, reference/web/src/06_items.js, reference/web/src/07_creatures.js, reference/web/src/08_body.js, reference/web/src/09_input.js and 23 more

## 2026-12-19
Rule T5 now matches catch blocks and .catch( calls instead of the bare word, because it fired on the message 'catch the vine'. A planted .catch( was added to the self-test. The self-test also reports missed cheats separately. Made by the agent during setup; not yet reviewed by the owner.

Files: tools/verify/audit.ts, tools/verify/selftest.ts, tools/verify/verify.ts

## 2026-12-19
analyze.ts reports frame rate as a median and range of 15 runs, because single readings of one build ranged from 125 to 333. No pass or fail rule is affected. Made by the agent during setup; not yet reviewed by the owner.

Files: tools/analyze.ts

## 2026-12-19
Added and tightened only, for the owner's request for proper windows and controls, steady view, standing on branches, spring vines, climbing fix and solid plants. New player tests settings-pointer, steady-view, branch-run; new lab tests for vines and climbing; five new planted bugs; rule A7 (solid geometry); a windows stage; the lock also guards launcher/test.ps1; line budget lowered from 828 to 493. The canopy bot now waits for the goal marker to move on before leaping. The gravity-vines ledger entry points at the rewritten rope code; vine stiffness and damping added as tuned. New files foliage and the audio header for ui.cpp were added to the layer map. Made by the agent; not yet reviewed by the owner. The looser parity check is NOT part of this approval.

Files: launcher/test.ps1, physics/ledger.json, tools/driver.ts, tools/keyart.ts, tools/lab.test.ts, tools/play.test.ts, tools/verify/architecture.json, tools/verify/architecture.ts, tools/verify/evidence.ts, tools/verify/lock.ts, tools/verify/sabotage.ts, tools/verify/selftest.ts and 1 more

## 2026-12-19
Corrected the new branch-run rule: a jump made standing on a branch is logged as 'jump', not 'leap' (leap is only for letting go while hanging). The replay shows mounted, then jump at 4.20 s, then the catch at 4.28 s. The rule now also requires 'mounted'. Made by the agent; not yet reviewed by the owner. The looser parity check is still NOT approved.

Files: tools/verify/evidence.ts

## 2026-12-19
LOOSENED, agreed by the owner: five of the seven physics runs in tools/parity.ts (walk_jump, shimmy, vine_leap, trunk_climb, swim_dive) are still printed but no longer have to match the web version. Asked directly, the owner answered: yes, we are evolving past the Claude Artifact. The island, bar_swing and boulder_drop must still match.

Files: tools/parity.ts

## 2026-12-19
Added and tightened only, for the owner's request for a bigger living world. New player tests canopy-top, bug-snack, hide, mainland with evidence rules; eleven new lab tests; ten new planted bugs; line budget lowered from 493 to 95; new files added to the layer map; driver gains read-only probes. Ledger: jaguar-charge, eagle-dive and three sky entries point at the files their code moved to; new sourced and tuned constants; eight sources. No limit was widened and no test removed. Made by the agent; not yet reviewed by the owner.

Files: physics/ledger.json, research/sources.json, tools/driver.ts, tools/lab.test.ts, tools/play.test.ts, tools/verify/architecture.json, tools/verify/evidence.ts, tools/verify/sabotage.ts

## 2026-12-19
Tightened only. The climbing test now also fails if the view is dragged off the trunk, because bending branches mean that old bug no longer causes a stall and the test had stopped noticing it. canopy-top checks the footing over two seconds instead of once, and hide lets the last key release be processed. relief.cpp added to the layer map. Made by the agent; not yet reviewed by the owner.

Files: tools/lab.test.ts, tools/play.test.ts, tools/verify/architecture.json

## 2026-12-21
For the owner's request of 2026-12-20. Field of view removed from the settings at the owner's request: menus and settings-pointer now use the sensitivity slider, the Invert switch and the Free roam time choice instead of the field of view, the speed kick and the grip choice; their evidence rule names the new settings. Added: player test upside-fall, lab tests for the eye, ripples and leaves, four planted faults, ledger entries for the eye field, water absorption, Fresnel and ripple speed, and two sources. Parity: boulder_drop is now marked as changed on purpose, because the owner asked that nothing rights a falling body. Nothing else was loosened. Made by the agent; not yet reviewed by the owner.

Files: physics/ledger.json, research/sources.json, tools/lab.test.ts, tools/parity.ts, tools/play.test.ts, tools/verify/architecture.json, tools/verify/evidence.ts, tools/verify/sabotage.ts

## 2026-12-21
The owner renamed the game to Uncivilized (2026-12-21): exe names, the tools package name and the paths in launcher/test.ps1, tools/driver.ts, parity.ts, reference.ts and stamp.ts change with it, nothing else. Added: a window check that the launcher has no field-of-view setting (the slider had been left there by mistake). Nothing loosened. Made by the agent.

Files: launcher/test.ps1, package.json, tools/driver.ts, tools/parity.ts, tools/reference.ts, tools/verify/stamp.ts

## 2026-12-21
The terminal command: launcher/test.ps1 gains checks that the uncivilized and monkey commands (and one installed before the rename) reach the game's starter, which also reports whether the program is current. The earlier installed monkey command broke when monkey.cmd was renamed; this stops it recurring. Added only, nothing loosened. Made by the agent.

Files: launcher/test.ps1

## 2026-12-21
The owner asked for a system that keeps the game light on processor, memory and video memory (2026-12-21). Added: two budget lab experiments and their ceilings (tools/verify/budget.json, new), tools/budget.ts and its npm script, three waste faults in sabotage.ts that each budget gate must catch. verify.ts now refuses a second full run and refuses to start while the game is open. Added and tightened only; nothing loosened. Made by the agent.

Files: package.json, tools/budget.ts, tools/lab.test.ts, tools/verify/budget.json, tools/verify/sabotage.ts, tools/verify/verify.ts

## 2026-12-21
Owner's requests of 2026-12-21. (1) The launch command is uncivilized only: the window test no longer checks the retired monkey command (removed at the owner's request) and instead checks that installing removes its old launcher. (2) Added: the menus player test checks that pressing on empty space removes the highlight and that Tab moves it; the window test checks the same in the launcher. (3) Added tools/toolcost.ts and its npm script (a measurement, not a check), and research sources for the tooling note. Nothing else loosened. Made by the agent.

Files: launcher/test.ps1, package.json, research/sources.json, tools/play.test.ts, tools/toolcost.ts

## 2026-12-21
Added (nothing loosened): tools to look at, play, watch and listen to the game as a person does (human.ts, alive.ts, hear.ts, pictures.ts; scripts human, alive, hear). driver.ts: the game is started undrawn unless draw:true, with draw/grab/catchup/listen/heard open to players because they cannot change the game. lab.test.ts: new test 'lab: drawing, looking and listening change nothing in the game'; the budget test, analyze.ts, keyart.ts and toolcost.ts open the game with draw:true because drawing is what they measure; budget failure message reworded. Agent approval; the owner approved the no-drawing test mode on 2026-12-21.

Files: package.json, tools/alive.ts, tools/analyze.ts, tools/driver.ts, tools/hear.ts, tools/human.ts, tools/keyart.ts, tools/lab.test.ts, tools/pictures.ts, tools/toolcost.ts

## 2026-12-21
alive: lab glide, cam, warm-up, and a pop is not counted where the ideal picture jumps too (this lowers the count it reports; it is a measuring tool, not a gate); lab test: the drawn tour also switches sliding off (morph 0), which must change nothing in the game

Files: tools/alive.ts, tools/lab.test.ts

## 2026-12-21
lab test: took the morph 0 line out again (the game rightly records it as a lab power, so the tour's records differed); the test is as it was before

Files: tools/lab.test.ts

## 2026-12-21
driver: removing the game's temporary folder on close retries for up to 3 s (EPERM failed a lab test when the game was slow to quit after a full-detail tour); no check is changed

Files: tools/driver.ts

## 2026-12-21
research note on real trees, lianas and banks: 57 sources added to sources.json

Files: research/sources.json

## 2026-12-21
added a lab test: grass keeps to clearings and the ground under closed canopy is litter (tightening)

Files: tools/lab.test.ts

## 2026-12-22
lab test added: a pond shelves into its water (ground rises gently through the waterline of mid-sized lowland lakes, no step); probe clime reports the kind of water. Adds a check, loosens none.

Files: tools/lab.test.ts

## 2026-12-22
lab test added: loose dead leaves lie under closed canopy, none in the open or on a lake's mud band (new behaviour, a tightening)

Files: tools/lab.test.ts

## 2026-12-22
85 new sources for the grass, soil and rain research note (research/2026-12-21-grass-soil-rain.md)

Files: research/sources.json

## 2026-12-22
Two lab tests added (nothing loosened): rain stands and runs off by ground kind; each country and the island grow their own grasses and shade changes them. Both fail when the rule they test is undone.

Files: tools/lab.test.ts

## 2026-12-22
Wrapped one over-long line in the grass lab test; no change to what it checks.

Files: tools/lab.test.ts

## 2026-12-22
Ledger: six constants of the rain-and-soil water balance added (four intake rates as measured ranges with sources, heaviest rain and puddle storage as tuned). Nothing loosened.

Files: physics/ledger.json

## 2026-12-23
By the agent, additions and tightenings only. New: tests and sabotage rows for climbing, forks, boulders, plank roots, friction, crouch, limbs, trees, vines, grass, birds, insects, air, heat, water, the Photographic level, the first picture, wind over a long game and creeping shadows; ledger entries and sources for them; driver, human and architecture entries for the new files. New first ceilings for the Photographic level (its heap ceiling is 142 because 138, never approved, left no margin over a measured 138.5). Tighter: soft-shadow limit 25% to 15%; wing-beat tests need at least 25 or 8 looks. Changed: the perched-bird test asks for two looks, because a perched bird now flicks its wings for 0.03 s.

Files: physics/ledger.json, research/sources.json, tools/driver.ts, tools/human.ts, tools/lab.test.ts, tools/play.test.ts, tools/verify/architecture.json, tools/verify/budget.json, tools/verify/evidence.ts, tools/verify/sabotage.ts

## 2026-12-23
Leaf-speck and falling-leaf tests re-aimed after the trees were replaced (the leaf-speck limit tightened from 5% to 2%); the limbs test waits for its key presses; the crouch rule counts game frames, not samples; new test and sabotage row: country left behind is given back

Files: tools/lab.test.ts, tools/verify/evidence.ts, tools/verify/sabotage.ts

## 2026-12-23
New test and sabotage row: frames that are drawn but not shown never pile up in front of the card (the cause of the Low memory check failing at random). No ceiling was raised

Files: tools/lab.test.ts, tools/verify/sabotage.ts

## 2026-12-23
Line break only in the new test

Files: tools/lab.test.ts
