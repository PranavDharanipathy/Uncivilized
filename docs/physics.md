# Real-world physics

How a fact about the world becomes behaviour in the game, and how we know it got there.

## The path
1. **Ask.** What does the real thing do, in numbers? Start a note: `npm run research -- new <slug> "<question>"`.
2. **Source.** Read the source itself. Add it to `research/sources.json` with a grade (see `docs/research.md`).
3. **Model.** Write the formula and its assumptions. Prefer forces, torques and energy to scripted motion.
4. **Record.** Add each constant to `physics/ledger.json`.
5. **Build.** Put it in `step()` or the relevant system.
6. **Measure.** Add an experiment to `tools/lab.test.ts`. It must measure the running game and work out the expected answer itself, never copy the game's formula or result.
7. **Break it.** Add a fault (`Fault` in `core.h`, a case in `tools/verify/sabotage.ts`) and see the experiment fail.

## Ledger status
| Status | Meaning | Needs |
| --- | --- | --- |
| `law` | A physical law or published formula | Source graded A or B, value within tolerance |
| `measured` | Lies in a measured real range | Source graded A or B, value in range |
| `tuned` | Chosen for play | The reason |
| `unsourced` | Nobody has checked | What is needed. The number of these may only go down |

Realism and fun sometimes disagree. Fun may win, but it is then `tuned` and says why.

## What is measured today
Free fall with drag, pendulum period, energy never appearing from nowhere, sun elevation, floating, and underwater rise, and the sag and bounce of a vine under the monkey. Results are written to `reports/physics.json`.

Also: how far a branch sags and at what load it breaks, wind against height and in the lee of a boulder, phases of the moon, raindrop speeds, the fall of an animal,
blood spreading in water, snow through the year, and daylight inside a cave.

Not yet measured: water drag and currents, friction, the spin limit, coconut impacts, tiredness, bird and fish motion, light colour through the atmosphere, tree sway
against wind speed, healing and illness rates, animal senses. Wood stiffness and strength are tuned, not real: see the ledger.

## Where the models are
Body, limbs, swing, swimming: `player.cpp`. Vines: the pull on the body is a damped spring that can only pull (`VINE_K`, `VINE_C` in `player.cpp`); the visible rope is a chain of links (`simulateRope` in `world.cpp`). Dropped items: `items.cpp`. Sun, sky, eye adaptation: `updateSky` in `scene.cpp`.
Water surface and currents: `waterInfo` in `world.cpp`.
- **Branches and trunks** (`forest.cpp`): each limb is a damped spring at the end of a tapering cantilever, carried by its parent. Loads come from `loadSeg`: the monkey, climbing
  cats, wind on leaves, rain, snow, and the limbs it carries. A limb passes its pull down to its parent as a push and a twist. Bending and twisting stress together decide when it breaks.
- **Wind** (`climate.cpp`): a slowly turning large-scale wind, gusts carried along by it, a logarithmic profile over height, faster over crests, slower behind hills, boulders, trunks and leaves.
- **Weather and seasons** (`climate.cpp`): temperature from distance, height, time of year and hour decides rain or snow. The year is 24 days.
- **Water** (`waves.cpp`, `PS_Water`): a wave equation on a 16 m patch that follows the player, pushed by bodies, strokes, splashes and raindrops, and felt by whatever floats.
  Light through water follows Beer-Lambert with the measured absorption of pure water plus what each body of water carries; reflection uses Fresnel for n = 1.33, and from below
  only Snell's window shows the world above. Sunlight on a bed is dimmed by the water above it and focused into caustics.
- **Wounds** (`vital.cpp`): part, kind and force. Blood clots, dirty wounds may fester, damaged parts mend, lost ones do not. A safe landing speed falls with mass.
