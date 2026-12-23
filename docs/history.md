# How it got here, and what it taught us

| Stage | What happened |
| --- | --- |
| v1 (web) | First playable. The owner found it buggy and unpolished, and asked for a cheat detector |
| v2 to v3 | Rebuilt with menus, training and missions; input-only bots and a detector |
| v4 | Rigid-body physics, island, food, animals, survival |
| v5 | Boulders, spinning, hold modes, swing control and sound fixed |
| Native app | Rewritten in C++ with a C# launcher, checked number by number against the web version |
| This system | Player mode, replay judge, sabotage, approval lock, ledger and research checks |
| Proper app | Real window and controls, solid foliage, spring vines, walking on branches. The owner agreed that the game is "evolving past" the web version, so its physics no longer has to match |

| The wide world | An 8 km mainland with biomes, seasons, wind, caves, elastic trees, wounds and illness, nine kinds of large animal. Plus Jakarta Sans replaced Inter |

## Mistakes worth remembering
| What went wrong | What now prevents it |
| --- | --- |
| Early tests teleported the monkey next to a tree | Player mode refuses lab commands |
| The old detector once passed a test that had itself failed | Rule J2 |
| The native survival test teleported to the lake and set oxygen, while the report said "only key presses" | Player and lab tests are separate and labelled |
| Three regression tests were dropped in the native port without saying so | Restored; rule J15 notices a missing test |
| "Holding Space rises under water" was said to have a test, but that test passed with the feature broken | Sabotage; it now compares a hold with a tap |
| The vine test passed with swinging disabled | Sabotage; the bot now checks that the swing builds |
| A dangling string lost menu events, unnoticed | The judge requires the game's own log |
| Every moving jump was a somersault, found by the owner | `jump-level` |
| Climbing stalled on some trees. Code to dodge branches was added and credited with the fix; with that code off, nothing stalled. The real cause was the body dragging the view, so "up" was no longer up | Put the old bug back before believing a fix. The dodging code was removed |
| Softer neck limits left the view stuck on its side when hanging by the feet | `skills` caught it |
| A window test moved the real mouse while the owner was working, and dragged across their windows | `launcher/test.ps1` needs no mouse; `-Mouse` stops if another window is in the way |
| Branches could never break: once bent to its limit, a limb stopped feeling the rest of its load | The lab test hangs 80% and then 125% of the breaking load on a branch |
| A wrong constant for how a tapering branch bends (5.4 instead of 5) | The lab test works the integral out for itself |
| Leaf lumps came back as the far level of detail of the new leaves | Look at the picture at every distance, not just close up |
| A line comment added in the middle of a packed line silently removed the code after it, five times | One more reason to keep lines short; build after every wrap |
| Water first came out milky: far too much light scattered back out of it | Look at every body of water, from above and below |
| The launcher kept a field-of-view slider after the setting was removed from the game, and nothing checked it | The window test now checks it is gone. Remove a setting everywhere it is shown |
| The game was renamed from Monkey Simulator to Uncivilized (owner, 2026-12-21) | Saves move from the old folder by themselves; the web version keeps its old name |
| The `monkey` command stopped opening the app after the rename, because the installed launcher called a file that no longer existed | The installer now makes launchers for both names, each says what is missing instead of failing silently, `monkey.cmd` stays as a forwarder, build.ps1 re-points installed launchers, the starter rebuilds stale sources, and the window test checks all of it |
| Two full pipeline runs started at once fought over temp files, and a launcher left open blocked the build: two 25-minute runs wasted | The pipeline refuses a second run and refuses to start while the game is open |
| A comment added in the middle of a line swallowed the code after it, a sixth time (gfx.h) | In a packed line use `/* */`, never `//` |
| The owner chose `uncivilized` as the one launch command (2026-12-21) | `monkey` is retired; installing removes its old launcher |
| Asked whether another language would make the tools faster: measured, and no. Node is at most 7% of a test; the game drawing every unseen step is two thirds of it | See `research/2026-12-21-tooling-language.md` before proposing a rewrite |
| A window check that posted a mouse press passed or failed depending on where the owner's pointer happened to be | The launcher raises the press itself for the test; see "Checking them" in `docs/app-design.md` |
| Rapid jumps in render resolution, made every two seconds, looked like the picture re-drawing itself | The scaler now waits and moves in small steps |
| The launcher was drawn by hand, so nothing in it behaved like Windows | `docs/app-design.md`; standard controls |
| A rule that kept dead leaves off a lake's mud did nothing (652 patches lay on it) and nobody knew until the rule was undone and nothing changed | Undo every new rule once and see the test fail; a test that passes either way tests nothing |
| A tan block under every tussock was read as "not the mound I added"; it was. Dark bands on wet ground were blamed on the ground mesh; they were the new runoff lanes | Before blaming old code for a fault that appeared with new code, paint the new part a loud colour and look |
| A pond's stepped waterline was diagnosed wrongly five times by reasoning from the code | Look at the picture and bisect; do not reason a cause into being |
| Near leaves were speckled. Four edits to the leaf shader were called the fix, and the specks stayed: the slope was taken from world positions, which are too coarse 5 km out | A picture test that fails with the old way; find the cause before touching the look |
| Dark rings round trunks: first blamed on the swelling at a joint and the fading of relief, both only partly to blame. The rest was a hidden end disc without the furrows of its wall | The same: a picture test, and the old fault put back |
| Far mountains stood out blue, and a dark dashed line ran along the shore where two meshes met. Both had been "looked at" and passed | Picture tests; look at the horizon and at every border, not only at the new thing |
| On Photographic the sea was black near the shore, then flat, because its shadow and its waves came from the level the game had started at | Lab tests start on one level and change to another |
| "Climbing always reaches the top" was tested on two trees. Forks, boulders against trunks and plank roots each stopped a climber for good | Tests on the kinds of place that differ, not more trees of one kind |
| Tests of birds and insects failed now and then: they stopped after one look, or measured an animal that faced a random way | A test takes a fixed least number of looks, and sets what it measures |
| Leaves shook a little harder with every minute played, because the shader multiplied the wind of the moment by the whole running time; an hour in, they were four times as restless | Never multiply a changing rate by total time: add up the distance as it goes (`FP.blown`). A picture test at 0 s and at 3600 s |
| The loading screen gave way to bare land that filled in over the next seconds, and the far forest arrived in lumps once a second | `settleWild` waits for the far forest too, and the far forest looks again every frame while it is still growing. A test of the very first picture |
| Far from the middle of the world every shadow edge hopped as the sun moved, because the shadow grid turned about a point kilometres away | The grid hangs from the last place the map was centred. A picture test on a windless forest |
| Leaves whose light changes in steps were blamed on the shadow grid, then on leaves shading themselves. The second fix changed nothing measurable and was taken out. Still open | Measure before and after; keep only what moves the number |
| Height tiles of country the player had left were kept for good: some 8 MB more with every place visited. It showed only when Photographic went 1.3 MB over its ceiling | `landRest` gives back what nobody has asked for in 600 frames. When a ceiling is hit, map what the heap holds and find the owner of it; do not raise the ceiling |
| A vine already within arm's reach slipped past the hand, because for 0.35 s after a leap only things half a metre ahead could be gripped | The recorded vine run and the judge. The guard now holds for the trunk just left, not for vines |
| After the trees were replaced, three tests no longer noticed their own fault (limbs passing through each other, leaves giving way, specks on a near leaf): two were aimed at things that had moved, one never waited for its key press | Run the sabotage stage after every change to the world, not only after changes to the tests |
| The memory check on Low failed now and then: 460 MB one day, 560 the next, against 533 | The tests draw frames without showing them, and over twenty at a time waited for the card, each with its own copy in the driver's memory. A step now waits while more than two are unfinished (`gfxPace`), and the ceiling stayed where it was. A check that fails at random has a cause: map the memory of a good and a bad run and compare |
| The rule that judges the crouch counted samples as if each were one frame, so it could never have passed | It counts the game's own frames. Judge a new rule on a real recording the day it is written |
