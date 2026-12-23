# Commands

Everything you can run, and what each one tells you. Needs Windows, Node 24 or later, and Visual Studio 2022 Build Tools with the C++ workload.

## Play
| Command | What it does |
| --- | --- |
| `uncivilized` | Starts the game from any terminal. It first rebuilds if any source is newer than the program, so it always runs the current code. `-Check` says whether it is up to date and starts nothing |
| `powershell -ExecutionPolicy Bypass -File install-command.ps1` | Sets the `uncivilized` command up, once. Removes the launcher for the old name, `monkey` |
| `dist\Uncivilized.exe` | The launcher itself. Keep the `dist` folder together; it can be copied anywhere |

How it holds together: the installed command calls `uncivilized.cmd` here, which runs `start.ps1`. `build.ps1` re-points an installed command at this folder on every
build, and the window test checks that the command reaches the starter. If the game is open, `start.ps1` does not rebuild; it says so.

## Build
| Command | What it does |
| --- | --- |
| `powershell -ExecutionPolicy Bypass -File build.ps1` | Builds shaders, game and launcher into `dist/`. About 20 seconds |
| `... build.ps1 -GameOnly` | Skips the launcher |
| `... build.ps1 -Assets` | Also regenerates the icon and fonts with the freshly built game |
| `... build.ps1 -Out <folder>` | Builds somewhere else, to see that the code compiles while the game in `dist` is open. Tests and the pipeline only ever use `dist` |

The build cannot replace a program that is running. Close the game and launcher first, or use `-Out` to check that it compiles.

## Check
| Command | Time | What it tells you |
| --- | --- | --- |
| `npm run check` | seconds | The sources follow the rules: approvals, architecture, test audit, physics ledger, research notes. **Nothing about whether the game works** |
| `npm run verify` | about 25 minutes | The whole pipeline, 13 stages. The only basis for saying "verified". One run at a time; it refuses to start while the game is open |
| `npm run play` | 5 minutes | The player tests: bots using only keys and mouse |
| `npm run lab` | 4 minutes | The lab experiments: mechanisms against real formulas, and the budget |
| `npm run parity` | 15 seconds | The island against the original JavaScript |
| `npm run judge` | 5 minutes | Replays every recorded player test and confirms it |
| `powershell -ExecutionPolicy Bypass -File launcher/test.ps1` | 25 seconds | The real launcher and game windows, through UI Automation. `-Shots <folder>` takes pictures |

While developing, run one test, not a stage: `node --test --test-name-pattern "<name>" tools/play.test.ts` (or `tools/lab.test.ts`). To see that a test notices a broken
game, set `MONKEY_FAULT=<fault>` first; the faults are listed in `tools/verify/sabotage.ts`.

## Measure
| Command | What it does |
| --- | --- |
| `npm run budget` | What the game costs in processor time, memory and video memory, beside its ceilings. `-- --tighten` lowers the ceilings it is now well under |
| `npm run analyze` | Code size, dense lines, dependencies, physics sourcing, test count and stage times. `-- --bench` adds frame rate; `-- --save` records it |
| `npm run ledger` | Checks the physics constants against `physics/ledger.json` |
| `npm run toolcost` | How a test's time and processor use divide between the tools (Node) and the game, and what not drawing saves. See `research/2026-12-21-tooling-language.md` |

## Look, play and listen as a person does
These are how an agent finds out what tests cannot: whether the game looks real, moves like a living place and sounds right. The method is in the
`play-like-a-human` skill. None of them touches the real keyboard or pointer, and none changes the game.

| Command | What it does |
| --- | --- |
| `npm run human -- new <seat> [--quality photo\|ultra\|high\|low] [--size 1600x900] [--seed n]` | Sits down at the title screen. A seat is a list of turns in `reports/human/<seat>/` |
| `npm run human -- <seat> "<moves>"` | Plays one turn at real speed with keys and mouse only, and saves a strip of time-stamped frames, the last frame full size, and the turn's sound with its picture and notes. Moves: `"W 2.5 + turn 50 0 1.5, tap Space, wait 0.6"`, also `click x y`, `point x y`, `wheel x y n`, `W down`, `W up` |
| `npm run human -- <seat> --look [x,y,w,h]` | The view now, or a part of it enlarged, without acting |
| `npm run human -- <seat> --undo [n]` | Takes turns back |
| `npm run human -- new <seat> --lab "start free; teleport x y z yaw"` | A **lab seat**: put down somewhere by lab powers. Looking from it is lab work, not playing, and every line it prints says so |
| `npm run alive -- <seat> [--seconds 4]` | Standing still: how much of the view moves, whether it keeps one beat, one rate or moves all together, and anything that pops |
| `npm run alive -- <seat> --moves "<moves>"` | Moving: plays the moves twice, as the player sees them and with nothing left to load and everything in full detail, and shows where the two pictures differ |
| `npm run alive -- <lab seat> --glide "x0 z0 x1 z1 seconds [height]" [--name n]` | Lab: the eye alone is carried along a straight line at a steady speed (after a second and a half at the start, so the world there has arrived). Nothing moves the picture but the world coming closer, so every pop it reports is detail being swapped. Twenty seconds take about seven minutes |
| `npm run hear -- <file.wav>` | Measures a sound: loudness, spectrum, repeats, how alike the two ears are, bare tones, event timing; draws its spectrogram |
| `npm run hear -- --effect "<name> [strength] [material]"` | One effect on its own (lab) |
| `npm run hear -- --scene "<lab commands; ...>" [--seconds 8] [--name n]` | The sound of a place (lab) |

The warning levels in `alive` and `hear` were chosen in this project, not measured from nature: they find what is mechanical, not what is beautiful. An agent
cannot hear; `hear` measures and draws.

## Research and approvals
| Command | What it does |
| --- | --- |
| `npm run research` | Checks the notes in `research/`. `-- new <slug> "<question>"` starts one |
| `npm run approve -- "<reason>"` | Approves a change to a locked check, with a written reason logged in `docs/APPROVALS.md`. Read "Changing the checks" in `docs/verification.md` first |

## Looking at the game from a script
`tools/driver.ts` starts the game and talks to it: `Player` may only press keys and move the mouse; `Lab` may also teleport, set the clock and ask the game questions
(`probe`). `shot(file)` saves a picture. Player tests and lab experiments are built on these.

**The game does not draw unless asked.** The driver starts it with `--undrawn`: the simulation runs exactly as it would, and no frame is drawn, which makes a step
about five times faster on the island (`npm run toolcost`). `shot` and `bench` still draw what they need. Open with `{ draw: true }` when the thing measured is
drawing (the budget, `analyze --bench`, key art), or switch with `draw(true)`. `grab(file, shrink)` saves the last drawn frame, `catchup()` lets background
world-building finish as real time would have, `listen()` and `heard(file)` record the sound. All of these are open to `Player`, because none can change the game:
`lab: drawing, looking and listening change nothing in the game` compares every state of a drawn, watched and heard game with an undrawn one.

`probe passes` gives, for each pass of the drawing at any level, the card's own time in ms, millions of triangles and draw calls, averaged since it was last asked: ask
once, `bench 120`, ask again, with `draw 1`. Other programs using the card make every pass slower. `probe light` gives the photographic level's sunlight, skylight, haze
and exposure, and at every level the direction of the sun.

`draw(2)` waits each frame until nothing is left to load; `draw(3)` also draws every shape in its finest form however far away (shadows are still cast by the
usual shapes). That is the picture `alive` compares the real one with. Lab only: `cam x y z yaw pitch fov` puts the eye somewhere without the body (`fov 0` keeps the
monkey's own; a `y` of -900 or less means that many metres above the ground or the sea: -901.2 is 1.2 m up), and `cam off` gives it back. `morph 0` makes shapes change places at once instead of sliding into one another (`morph 1` puts it back):
a seat made with it in its `--lab` list shows what the sliding is worth ("Detail that does not pop" in `docs/architecture.md`).
