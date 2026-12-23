---
name: game-physics
description: Model, build and test physics in Uncivilized from first principles - bodies and limbs, swinging, contact and friction, branches and vines that bend and break, wind, water, waves, buoyancy, rain, and the physics of light (reflection, refraction, absorption, scattering, glare). Use before adding or changing anything physical, before choosing a constant, and when writing a lab experiment.
---

# Game physics

The core principle is that the body, the forces and the world behave as they really do. That is a claim about numbers, so it has to be earned with numbers.
Read `docs/physics.md` first: it has the path every physical change follows and where each model lives.

## The path, in short
1. **Name the phenomenon and find its law.** Not "make the vine swing nicely": *a pendulum of this length and mass, with this damping, driven by a body that shifts its weight*.
2. **Source every constant** (`docs/research.md`; grades A to C) and put it in `physics/ledger.json`. A constant with no source is *tuned*: say so, in the ledger and in the report. Never call a tuned number realistic.
3. **Work out what the law predicts**, by hand or in the test, independently of the game's code: a period, a terminal speed, a float line, an angle.
4. **Build the model**, at the fixed 240 Hz step, deterministic (no wall clock, no unordered iteration, `rnd()` not `R()`).
5. **Measure the running game against the prediction** in `tools/lab.test.ts` with `compare(name, measured, expected, unit, limit)`.
6. **Prove the test can fail**: a `MONKEY_FAULT` that breaks the model must make the test fail (`docs/verification.md`).
7. **Play it** (`play-like-a-human`). Correct physics that cannot be controlled is not finished; control that needs faked physics is not allowed. When they conflict, improve the controls, not the law.

## Checks that catch most mistakes
- **Units.** Write them beside every constant. A formula whose two sides have different units is wrong, whatever it looks like in play.
- **Energy.** With no input and no loss, kinetic plus potential energy stays put. With friction or drag it only falls. If it rises, the integrator or a constraint is adding energy.
- **Limits.** Set mass very large, length very short, speed zero. The model should turn into the simpler case you already trust.
- **Step size.** Halve the step in a scratch run. If the answer changes much, the answer is the integrator's, not nature's.
- **Scale.** A monkey is small. Drag, surface tension and gusts matter more to a 7 kg body than to a person, and a fall takes the same time but ends differently.

## Stepping
- Semi-implicit (symplectic) Euler: update velocity from force, then position from the new velocity. It keeps energy bounded for swinging and orbiting where plain Euler gains it.
- A spring of angular frequency ω is only stable for steps shorter than about 2/ω. Stiff things (short limbs, taut vines) need constraints, not stiffer springs.
- Ropes, vines and chains: position-based constraints with compliance (XPBD), so stiffness does not depend on the step or the number of passes.
- Contacts: resolve penetration without adding speed, then friction inside the Coulomb cone (|tangential| ≤ μ × normal). Static and kinetic μ differ; wet bark is not dry bark.
- Never right, steer or slow a body in the air unless a force does it (standing rule).

## Laws worth having to hand
Figures here are reminders of what to look up. **Take the value from a source into the ledger before using it.**

**Swinging and falling**
- Small-swing pendulum period: T = 2π√(L/g). Larger swings take longer. Swing is pumped by moving the body's mass along the vine at the right moments, not by a push from nowhere.
- Drag: F = ½ ρ C_d A v². Terminal speed is where it equals weight. Limbs spread change A, which is how a falling animal steers and slows.
- Impact: what injures is the change of speed over the stopping distance. Soft ground, a bending branch and bent legs all lengthen the stop.

**Bending and breaking**
- A branch is a cantilever beam. Stiffness goes with the fourth power of diameter and falls with the cube of length, so twigs give and boughs do not.
- Its natural sway rate rises with diameter and falls with length squared: every size of branch moves at its own rate. Green wood is heavily damped.
- It breaks where bending stress (moment × radius / second moment of area) passes the wood's strength: usually near the base, or at a defect.

**Wind**
- Mean speed rises with height above the ground and is much lower inside the canopy than above it. Gusts are turbulence: a wide spread of rates with more
  energy in slow ones, moving downwind at about the wind's speed. One sine wave is not wind.

**Water**
- Buoyancy equals the weight of water displaced. A body floats where that equals its own weight; lungs full or empty moves the line.
- Moving through water also moves water: the body behaves as if heavier (added mass), and drag is hundreds of times that in air.
- Surface waves: ω² = g k tanh(k h). In deep water long waves run faster than short ones; in shallow water all run at √(g h), slow down as it shelves, steepen and break.
- Ripples shorter than about 1.7 cm are held by surface tension and run faster the shorter they are. No ripple travels slower than about 23 cm/s, which is why a slow-moving stem leaves no wake.
- Flow follows the bed: fast and smooth in the deep outside of a bend, slow and depositing on the inside, eddies behind every rock.

**Rain**
- Drops are not tears. Small ones are spheres; large ones flatten underneath; above about 5 to 6 mm they break up.
- Each size falls at its own terminal speed, from about 2 m/s for drizzle to about 9 m/s for the largest. Rain is a mix of sizes, with far more small drops than large, and heavier rain has more large ones (Marshall-Palmer).
- Wind tilts the streaks, more for small drops. Under a canopy rain is late, patchy and falls as big drips from leaf tips long after it stops.
- A drop meeting water makes a crater, a crown, a jet and a ring that spreads; meeting a leaf it knocks the leaf down and it springs back; meeting soil it splashes soil and darkens it. Puddles form in hollows, run downhill, and soak in.

**Light** (see also `real-time-3d`)
- *Least time.* Of all the paths light could take between two points, what you see is carried by the paths whose travel time is stationary: neighbouring
  paths there arrive in step and add up; everywhere else they cancel. That one idea gives straight rays, the mirror law and Snell's law, and it tells you **where
  on a surface a reflection or a refraction is visible**: exactly where the surface is tilted to send light from the source to the eye. On rippled water that
  happens at many small facets at once, so the sun's reflection breaks into a moving path of glints, long toward the sun when it is low.
- *Refraction*: n₁ sin θ₁ = n₂ sin θ₂, water about 1.33. Things under water look shallower and bent at the surface. From below, the whole sky is squeezed into a
  cone about 97° wide (Snell's window); outside it the surface is a mirror of the bed.
- *Reflection strength* depends on angle (Fresnel): looking straight down into water about 2% reflects and you see the bed; at a glancing angle nearly all reflects and you see the sky.
- *Absorption*: water takes red first, so depth turns things green-blue and dark (Beer-Lambert: an equal share is lost in every metre). Mud and tannin change the colour and the distance.
- *Caustics*: the curved surface focuses sunlight into moving bright lines on the bed and on anything under water.
- *Colour of light*: the sun is yellow-white overhead and red when low because blue has been scattered out of the beam; that scattered blue is the sky, and
  it is what lights every shadow. Under leaves the light is green, because it has been through them.
- *Glare* is in the eye, not the scene: a source far brighter than its surroundings scatters in the eye, veils nearby detail and takes time to recover from. Model
  it from the brightness that reaches the eye, in physical units, not as a flare stuck on the sun.

## Honesty about limits
The game cannot trace every path of light or every eddy of water in real time. When a model approximates, write down what it ignores and how big the error is
where the player will see it, in the note and beside the code. An approximation with a stated error is physics. A look tuned by eye is a guess, and the report says so.
