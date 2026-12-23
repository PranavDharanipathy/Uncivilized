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

Heat, air and water: the day's temperature curve, cooling and thinning with height, how thin air slows a fall less, which way the breeze blows, the strength and size of
gusts, the speed of each sea wave against its length, wave height and period against wind and open water, stream speed against slope and depth, that disturbed water is
moved and not made or lost, the start of a rise against lift and carried water, the float line, and how fast cold water chills a body.

Not yet measured: water drag, eddies and breaking waves on a body, slope winds, thermals, mist, ground and water temperature against real records, friction on rock and soil, the spin limit, coconut impacts, tiredness, bird and fish motion, light colour through the atmosphere, tree sway
against wind speed, healing and illness rates, animal senses. Wood stiffness and strength are tuned, not real: see the ledger.

## Where the models are
Body, limbs, swing, swimming: `player.cpp`. Vines: the pull on the body is a damped spring that can only pull (`VINE_K`, `VINE_C` in `player.cpp`); the visible rope is a chain of links (`simulateRope` in `world.cpp`). Dropped items: `items.cpp`. Sun, sky, eye adaptation: `updateSky` in `scene.cpp`.
Where water lies at rest and its currents: `waterInfo` in `world.cpp`; its waves: `wavesAt` in `water.cpp`.
- **Climbing** (`climbLimbs`, `climbedWood`, `stepPast`, `stepFork`, `alongSlope`, `player.cpp`): the wood being climbed is the one most limbs hold, weighted by where the eyes point.
  "Forward" is taken along that wood. A limb whose hold has fallen behind the shoulder steps on, back to the wood being climbed, unless you are looking at that hold. At a fork, on a
  boulder and on a plank root it steps to the wood that leads on. Slung under a sloping limb, looking up means going up along it. Every limb can still be placed by hand anywhere.
- **Rubbing** (`player.cpp`): a body pressed against bark is slowed by Coulomb friction (`skin-on-bark` in the ledger); wood steeper than `bark-steepness` does not carry a foot.
  The head is kept out of wood by its own radius, so the eye cannot enter a trunk.
- **The body's own limits** (`armTo`, `limbRoot`, `player.cpp`; `partLimbs`, `body.cpp`): turning and leaning the chest carries the shoulders, which lengthens a reach to that side and
  shortens one behind the back. Limbs keep a hand's breadth apart. Hanging by both hands, crossed arms wind up like a spring and turn the body back; that torque is tuned.
- **Hanging vines** (`world.cpp`): each vine is a hanging rope with the drag of its thickness in the wind where it hangs, swinging at the rate of a rope of its length.
- **Branches and trunks** (`forest.cpp`): each limb is a damped spring at the end of a tapering cantilever, carried by its parent. Loads come from `loadSeg`: the monkey, climbing
  cats, wind on leaves, rain, snow, and the limbs it carries. A limb passes its pull down to its parent as a push and a twist. Bending and twisting stress together decide when it breaks.
- **Wind** (`climate.cpp`): a slowly turning large-scale wind, gusts carried along by it, a logarithmic profile over height, faster over crests, slower behind hills, boulders, trunks and leaves.
- **Weather and seasons** (`climate.cpp`): temperature from distance, height, time of year and hour decides rain or snow. The year is 24 days. Rain that reaches the ground soaks in at the rate its soil allows, fills the hollows, then runs off (one account for each of four ground kinds; see "Soil and rain on the ground" in `architecture.md`).
- **Heat** (`heat.cpp`): `heatAt(p)` gives air, ground and water temperature, damp, dew point, pressure, density and thickness of the air, and mist, at a point; `probe heat x y z`
  prints it. The air follows a measured day curve; five kinds of ground gain and lose heat by force-restore (sun, sky, air, drying, the soil below), an hour in 50 s as in the
  game's day; water follows late and little, the more so the deeper it is stirred. The body makes and loses heat to the air and faster to water (survival mode).
  The body reads air density for its drag. The mist drawn is the damp of the air where the player is, not a field that flows.
- **Air that warmth moves** (`stirAir`, `windAt`, `climate.cpp`): sea breeze by day and land breeze by night, wind up warm slopes and down cold ones, columns over warm ground,
  still clear nights, eddies shed behind trunks and boulders. Gusts follow the measured spectrum. All of it is a set of formulas read at a point; the air is not a simulated fluid.
  On the picture, gusts travel over the plants with the distance the wind has blown so far, and each plant swings at its own rate while the wind sets only how far. Those swing rates are tuned, not measured.
- **Waves** (`water.cpp`): the sea and the lakes are 112 sine waves, each moving at the speed of its length; how high they stand comes from the wind and the open water before it.
  Swell slows, steepens and turns towards the shore as the bed rises and breaks at 0.78 of the depth. The body and the picture read the same waves.
- **Streams** (`riverSpeed`, `water.cpp`): Manning's formula from slope, depth and width, faster in the middle; standing waves where the water nearly outruns its own waves.
- **Water near the player** (`waves.cpp`, `PS_Water`): the shallow-water equations on a 16 m patch that follows the player: height and flow. Bodies, strokes, splashes and raindrops push
  it, it runs round rocks and trunks and up the bank and back, and it carries whatever floats. Its ripples all run at 1 m/s (tuned): real ones differ by length.
  Drops, jets, drips and seeds in the wind are `splash.cpp`, with dice of their own.
- **A body in water** (`waterForces`, `player.cpp`): lift for each part against the moving surface, drag by the square of the speed and by how the body lies, the water it has to carry
  along (half of what it displaces), and the push of current and waves.
  Light through water follows Beer-Lambert with the measured absorption of pure water plus what each body of water carries; reflection uses Fresnel for n = 1.33, and from below
  only Snell's window shows the world above. Sunlight on a bed is dimmed by the water above it and focused into caustics.
- **Wounds** (`vital.cpp`): part, kind and force. Blood clots, dirty wounds may fester, damaged parts mend, lost ones do not. A safe landing speed falls with mass.
