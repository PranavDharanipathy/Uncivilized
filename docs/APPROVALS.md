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
