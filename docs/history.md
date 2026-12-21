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
| Rapid jumps in render resolution, made every two seconds, looked like the picture re-drawing itself | The scaler now waits and moves in small steps |
| The launcher was drawn by hand, so nothing in it behaved like Windows | `docs/app-design.md`; standard controls |
