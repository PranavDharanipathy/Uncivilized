---
name: real-time-3d
description: Build and optimise real-time 3D for Uncivilized's native C++ / Direct3D 11 renderer - meshes, materials and relief, lighting, sky, fog, water, level of detail without pops, world streaming, and the cost in frame time, memory and video memory. Use before adding or changing anything that is drawn or streamed, before spending memory or processor time, and when something pops, flickers, shimmers or re-renders visibly.
---

# Real-time 3D

Read `docs/architecture.md` first ("Everything is solid", "Surfaces have depth", "What it costs the machine"). This skill is the working method on top of it.
What a thing should look like comes from `design-with-realism`; what light does comes from `game-physics`. This skill is about drawing it every frame, steadily and cheaply.

## Rules that are not negotiable here
- **Solid geometry at every distance** (rule A7). No cards, billboards, impostors or alpha cut-outs. Far things are simpler *solids*.
- **The view is the player's.** Nothing in the renderer may move, shake or zoom it. The field of view is fixed at the monkey's own.
- **Nothing drawn may change the game.** The simulation must give the same states drawn or undrawn (`lab: drawing, looking and listening change nothing in the game`).
- **Every buffer and texture on the card is tagged** with `holds(...)` in `gfx.cpp`, and its main-memory copy is freed once the card has it.
- **The budget only goes down** (`tools/verify/budget.json`; `npm run budget`). Only the owner can raise a ceiling.

## Steady pictures: no pops
A pop is a part of the picture that changes in one frame for no reason the player caused. The eye is built to catch exactly that, in the corner of the view, and
it breaks the world more than any missing detail. Measure with `npm run alive -- <seat> --moves "<moves>"` (see `play-like-a-human`); fix the cause, not the number.

Causes, with the cure for each:
- **A switch between two versions of a thing.** Make the two agree where they meet (the far solid is the near one with detail removed, same silhouette, same
  colour under the same light), switch where the difference is under a pixel, and move vertices from one to the other over distance (geomorph) instead of swapping.
  Projected error in pixels = world error × view height in pixels ÷ (2 × distance × tan(half the vertical field of view)).
  Agreement comes first, and for anything with holes in it (a crown, a bush, grass) it means **the same share of what is behind shows through**: keep the
  covered area by making the fewer pieces larger, never by filling the middle with a solid. A solid middle turned every distant crown here into a dark ball,
  and no sliding could hide it. Check agreement with two stills from one place, `draw 3` against the ordinary picture, before measuring any motion.
  How it is built here: "Detail that does not pop" in `docs/architecture.md`.
- **A switch that flaps.** Use two distances (in at one, out further away), and never a timer.
- **Work that arrives late.** Build ahead of the player along the way they are moving, at the edge of what can be seen, not at the edge of what is loaded. Then show
  new things only beyond the distance where they are small, or behind something.
- **Work that arrives in bursts.** A rebuild every N frames or every N metres is a pop every N frames or metres. Update a little every frame, the most visible first.
- **Snapping.** Anything tied to the camera (shadow maps, grass rings, detail grids) must move in whole steps of its own cell so its samples stay put on the world,
  and fade at its edge.
- **Resolution or quality that steps.** Change it slowly and only when something else hides it; never in still view.
- **Order that depends on timing.** What is shown must be a function of where the camera is, not of which worker finished first.

Shimmer and crawl are the same fault in small: detail finer than a pixel. Give textures mip chains, fade relief and fine normal detail with distance, and thicken
or drop geometry thinner than a pixel rather than letting it flicker.

## Light that reads as real
- Work in linear light with real ratios: the sun is tens of thousands of times brighter than a shaded forest floor. Tone-map once, at the end. (High copies the
  web version's fog-after-tone-mapping on purpose: see AGENTS.md, Traps.)
- A surface gives back no more light than it gets. Use one physically based material model everywhere; gloss comes from roughness, and every material reflects more at glancing angles.
- **Shadows are lit by the sky.** Under leaves they are lit by light that came through leaves. Flat grey ambient is the fastest way to look fake.
- **Thin things transmit.** Leaves, grass, ears and fins lit from behind glow in their own colour.
- **Wet is darker and glossier**; dust and dry are paler and matt.
- **Contact darkens.** Where things meet and in creases, less of the sky is visible. Without it, objects float.
- **Air has colour and depth.** Distance fades contrast toward the colour of the sky in that direction, more in humid air, and shafts show where sun crosses shade.
- **Glare belongs to the eye** (`game-physics`, "Light"): bloom and veiling come from physical brightness, sized by how the eye scatters, not from a threshold picked to look pretty.
- Ray and path tracing give the reference answer and are how a new lighting model should be judged offline. In the frame, Direct3D 11 has no ray-tracing
  hardware path: use screen-space and precomputed methods, and say what each one misses (off-screen reflections, light from behind the camera).

## What it costs
Measure before and after, with the game's own counters, on the same tour: `probe cost` (processor milliseconds a frame: simulation, world, drawing),
`probe held` (exact video memory by purpose), `probe resources` (memory, heap, processor seconds), `probe gfx` (triangles, draws, the five heaviest meshes), `npm run budget`.
Open the game with `draw: true` when the thing measured is drawing; tests otherwise run undrawn.

**Video memory**
- Share, do not copy. One mesh drawn many times with a per-instance transform and a few bytes of variation beats a baked copy per place.
- Pack vertices: positions as 16-bit offsets inside the object's box, normals in two components, colours in bytes, 16-bit indices. Count bytes per vertex.
- Compress textures (BC7 colour, BC5 normals, BC4 single channel), always with mips. Size them for the pixels they cover on screen, not for the source.
- Size render targets to their job: half or quarter size for blurs, fog and reflections; the narrowest format that holds the range.
- Load by need and unload by budget, least recently seen first. A cache with no ceiling is a leak.

**Processor**
- No allocation in the frame. Pools, arenas and reused buffers; reserve once. A frame that allocates will stutter.
- Lay data out for the loop that reads it: arrays of plain structs or separate arrays per field, in the order they are walked. Chase no pointers in hot loops.
- Cull before you do anything: by distance, by the view, by what hides behind what. The cheapest thing is the thing not updated and not drawn.
- Spread work over frames (a fixed slice each frame, nearest first) and over cores (independent jobs with no shared writes; results taken in a fixed order so the
  game stays repeatable).
- Update far and slow things less often than near and fast ones, and never all on the same frame.
- Draw calls cost: sort by state, batch by material, instance repeats.

**The map**
- Store the rule, not the result. The world comes from a seed: keep the seed and what the player changed, and rebuild the rest on demand.
- One source for each fact. Height is one function; nothing else stores height.
- Detail by distance in the data as well as in the picture: far land needs a few numbers a hectare.
- What is kept in memory is a cache of what is near, with a ceiling in bytes.

## Reference material from GitHub
`vendor/` beside this file holds technique notes adapted from open-source skill collections (each file names its source and licence and what was removed). They
are written for three.js and GLSL: read them for the method and port it to C++ and HLSL. Where one of them conflicts with a rule on this page, this page wins.
See `vendor/README.md` for which file answers which question.

## Before you say it is done
- Looked at on Ultra near and far and in motion; `alive` run on the mainland along a path that crosses new ground; pops and off-share reported as measured.
- Cost before and after, from the game's counters, in the report. The budget still passes, and was tightened if you saved anything.
- What the method cannot show is written beside the code.
