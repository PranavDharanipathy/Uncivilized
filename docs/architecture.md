# Architecture

## Shape
```
launcher/ (C#, WPF) --starts--> game/ (C++20) <--stdin/stdout-- tools/ (TypeScript)
```
The launcher and the game share only files in `%LOCALAPPDATA%\Uncivilized` (`settings.cfg`, `progress.cfg`) and command-line options.

| Layer | Files | Job | Must not |
| --- | --- | --- | --- |
| Core | `core` | Maths, seeded generator, noise, settings, saves, event log | know about the game |
| World | `world`, `land`, `climate`, `heat`, `water`, `forest`, `growth` | The seeded island; the mainland, its rivers and caves; biomes, seasons, weather, wind and heat; waves and streams; trees and how they bend | draw, or know about the player |
| Simulation | `player`, `vital`, `items`, `insects`, `waves`, `splash`, `creatures`, `beasts`, `game` | Physics, wounds and illness, food, animals, rules, missions | call Direct3D |
| Presentation | `scene`, `sky`, `wild`, `foliage`, `relief`, `iso`, `body`, `beastbody`, `marks`, `gfx`, `geo`, `ui`, `audio`, shaders | Show and sound the state | change the rules |
| Shell | `input`, `main` | Window, loop, devices, automation channel | hold game rules |

`tools/verify/architecture.json` lists what each file may include and which files may use Direct3D, XInput and WASAPI. `npm run check` enforces it.

## Rules for new code
1. **Find the layer first.** A new file needs an entry in `architecture.json`; if none fits, the design needs a rethink, not an exception.
2. **One source of truth.** A constant lives in one place. Physical ones are also in `physics/ledger.json`.
3. **Fixed step.** Physics runs at 240 Hz inside `step()`. Anything that affects movement belongs there, never in per-frame code.
4. **Deterministic.** Same seed and same keys give the same game. The judge depends on this.
5. **Readable.** At most 180 characters a line. Older files exceed this and have a budget that may only go down. When you work in one, split what you touch and
   lower its number.
6. **Pass strings by value** across anything that can change screen or state.
7. **No speculative layers.** Add an abstraction when a second user exists.

## Everything is solid
The owner's core building principle: **every object in the world is a closed 3D shape**, seen from any side, with real thickness and real shadows.
- Leaves, grass, ferns, fronds, feathers and fins come from `foliage.h` (`addLeaf`, `slab`, `leafCluster`, `grassPlant`...). Extend those for new plants.
- No alpha testing, no cards, no billboards. The renderer no longer has a way to do it.
- Keep it fast with a simpler *solid* shape in the distance (`farGeo`, `lodDist`), never with a flat one.
- A real surface (water, the face of a plate) may use `gPlane` or `gCircle` with a `surface:` comment saying why. Rule A7 checks this.

**Slopes on the card come from positions measured from the eye** (`slopeAt` in `shaders.hlsl`), never from world positions: 5 km out a 32-bit float is good to half a millimetre, and
the slope of that error is specks on every near leaf. Deliberate picture faults for the sabotage stage travel in `counts.z`.

## Two worlds in one
The island (`world.cpp`, 720 m square) is made once from `R()` and still matches the web version exactly. Everything else is the **mainland** (`land.cpp`, 8 km square):
a pure function of position with its own noise, switched on by `wideWorld` only after the island is complete. Nothing on the mainland may call `R()`.
- **Height:** ask `H(x, z)`. It answers for both. Tiles of 96 m are made on demand and are safe to ask for from any thread.
- **Inside caves** the ground is not `H`. Use `floorAt(p)`, `airSD(p, n)` and `waterAt(p)`.
- **Trees** near the player are real segments with elasticity (`forest.cpp`). Further off, whole chunks become single meshes (`wild.cpp`).
- **Which chunks exist** depends only on where the player has been, so replays match. Background threads only ever make pictures.

- **The island's trees are planted twice.** `world.cpp` still makes the web version's skeleton, call for call, and `npm run parity` compares that. `plantIsland` then puts a grown tree of a
  fitting species where each old one stood. So parity proves the ground, the rocks and where things stand, not the shape of the island's trees; the course trees keep their holds.
- **A height tile** holds its lowest height as a float and the rest as 16-bit steps above it (within 1 mm). The island's grass is kept as compact records (`Blade`) and turned into
  instances for the cells near the eye. A tile that nobody has asked for in 600 frames is given back (`landRest`, only while no background job runs) and worked out again when needed: about 40 are kept in one place.

## Surfaces have depth
The owner asked for texture that is three-dimensional, as in life, on everything. `relief.cpp` works out a height map for each material from how it is built: bark plates, hairs,
coir, leaf veins. The shader (`carve`) follows the line of sight down into it, so that ridges hide what is behind them, and looks from there toward the sun, so that they cast shadows.
Trunks are also cut into their outline. Give every new material `->carve(Relief::..., tiles per metre, depth in metres)`; never paint light and shade into a picture.

## Wood is grown, not glued
A limb is one curved surface, not a row of cylinders, and it grows out of what carries it. Each length of wood is one instance of a cylinder that the vertex shader
bends (`limbPos` in `shaders.hlsl`); `limbInst` in `wild.cpp` writes it, and `limbThick` there is the same sum for trees that are baked whole. **Change the two together.**
- The instance carries both ends, the heading at each end (shared with its neighbours, so a limb is one curve), the radius at each end, the bark kind, and a code in `c[3]`:
  `0` or more follows the length before it; between `-500` and `0` it starts a branch and `-code` is the radius of its host, round which a collar swells; `-1000` is a
  trunk foot, which flares into lobes; below `-1500` it is one rail of a plank buttress, and `-2000 - code` is how far the wall reaches above and below the rail.
- `Seg::grown` holds that code for the island and for near trees; `ProtoSeg::plank` marks the rails when a tree is designed (`growth.cpp`).
- **Known gap:** a plank buttress is drawn as one solid wall but touched as its rails, which are capsules up to about 0.45 m apart near the trunk.
- The ground knows what grows over it. `treeCover(x, z, clime)` in `growth.cpp` is the chance that a plot holds a tree, from the same numbers that plant them. The
  ground colour, the leaf litter and `grassiness` all ask it, so litter lies under the trees and grass keeps to the clearings without a second map.
- Shapes, proportions and which parts are measured and which are tuned by eye: `research/2026-12-21-real-trees-lianas-banks.md`.

- **Where two lengths meet inside a trunk** each has a hidden end disc. Its rim must follow the same furrows as the wall (`limbPos`), or it stands out as a dark ring.
- **Plank roots can be climbed**, and lead on to the trunk (`Seg::host`, `trunkBeside` in `player.cpp`).

## Lakes and their margins
Lakes are found by flooding the hollows of the coarse land (a 16 m grid, `findLakes` in `land.cpp`), but the ground the player walks on also carries finer hills that
grid does not hold. A lake cut level into that ground stood behind risers a metre high. So the water makes its own margin, in the lake block of `landRaw`:
- `lakeNear(x, z, m)` gives the nearest lake and a smooth share `m` of it (1 inside its nodes, 0 about 32 m beyond them). `LAKE_EDGE` (`land.h`) is the share at
  which a place counts as lake. The water sheet (`wild.cpp`) is clipped just outside that rim, so **water cannot lie beyond a lake's reach; only land can come inward.**
- The shore is where the coarse land, with a low relief added to it, stands at the water's level, held inside the lake's reach. How far a place lies inside the shore
  is its depth there over the bed's slope (the distance to a contour, to first order). Do not add a wander to that distance: it squeezes the margin where it runs with the bed.
- The profile is an envelope, not a blend: inward the bed is dug to a shelf, a drop and a level bed whose depth grows with the lake's area, and a bed that is deeper
  already is filled no higher than a curve; outward low ground is held up as a low bank and high ground is cut back to a curve. The block fills and cuts.
- A stream's pull on the ground beside it fades out across a lake's margin (by `m`), so the two shapes meet without a switch. The stream's channel is still cut through.
- `PS_Ground` zones a fresh-water bank by height above the water (`above`): silt below, patchy washed gravel at the waterline, soaked mud, and the wrack line.
  Reeds are placed by water depth in `grow` (`wild.cpp`). `probe clime x z` reports the ground height and the kind of water there.
- **Every depth, slope and width here is chosen by eye.** No source gave them as numbers; the research note says which facts are sourced (zones, wrack height).
- **Known gaps:** a small pond's outline is mostly the lake's reach, a rounded shape; where a stream leaves a lake on a hillside its channel falls away steeply and its
  cut sides stand over a metre high beside the margin; the first node of an outflow can dig a pit in the bed under the lake's water.

## The forest floor
Leaf litter is two things, as it is in a forest: an old layer of fragments pressed into the soil, and whole leaves lying loose on top (research note of
2026-12-21, section 8).
- **The pressed layer** is the ground's own surface: relief layer 4 (`relief.cpp`, `litter()`), drawn fine and dark where the canopy is closed (`PS_Ground`).
- **The loose layer** is solid geometry: `litterPatch` (`foliage.cpp`) makes two patches of 64 dead leaves and a few twigs, each leaf curled, lifted and
  coloured by its age; `strew` (`wild.cpp`) lays up to 2400 patches in a mainland chunk, each tilted to its own ground, turned, stretched and tinted, kept in
  proportion to the tree cover there (so none in the open), fewer under needles and under snow, none on a slope steep enough to shed them, in a stream's
  channel or on a lake's mud band. `strew` has its own `Dice`, seeded from the chunk, so `probe litter x r z` can lay the same patches again and count them.
- **Drawn** as two instance sets per chunk on High and Ultra only, the full patch to 9 m and its 24 largest leaves to 26 m (the far shape is the first 24
  leaves of the near one, so nothing moves at the change), casting no shadow. The sets are `lean`: main memory lets go once the card has them. Measured on
  Ultra at one forest seat: about 1.5 MB on the card, frame time within the run-to-run noise (single runs).
- **Wind mode 8** in the shader is a dead leaf on the ground: no branch carries it, wind does not move it, no light comes through it, and it darkens when wet.
- **Every size, count and colour here is chosen by eye**; the sources give litterfall, layers and decay times, not leaf counts.
- **Known gaps:** the loose leaves do not give way to the body or gather in hollows and against trunks; needle litter, fruit husks, bark and fallen branches
  are not modelled; there are two patch shapes, so repeats can be found; Low has the pressed layer only.

## Grasses
Grass is six growth forms, each standing for real species (research note of 2026-12-21 on grass, soil and rain, C1 to C35; the comment above `tuftAt` in
`wild.cpp` names them): turf, bunch grass, broad-leaved forest grass, wiry tussock, sedge on a pedestal, and cane.
- **Form** (`grassPlant(kind, detail)`, `foliage.cpp`): every blade, stem and flowering stalk is solid and carries where it is rooted and a number of its own,
  so the shader turns, lengthens, leans, cures or leaves out each one differently on every plant. The far shapes are the first blades of the near one.
- **Which grass grows where** (`tuftAt`, `wild.cpp`): shares follow the country (`Clime::w`), the light (tree cover), water nearby and two slow noises, so
  stands of one kind grade into the next. `sward` plants up to 10,000 per mainland chunk from its own `Dice`; `probe grass x r z` runs it again and counts.
- **The island** keeps every plant where the web version's scatter put it (`scene.cpp` still makes the same `R()` calls in the same order and hands each
  spot to `isleGrass`); `growIsleGrass` then chooses the kind as on the mainland, with the light taken from the island's real crowns (`canopyAbove`).
- **Drawn** per kind as one instance set per chunk with three levels of detail; instance `aux` = how full, how far in flower, how cured, snow.
- **Tall grass has a cause** (`hollowAt`, `land.cpp`; `meadow`, `growth.cpp`): long shallow hollows gather water, trees keep off their beds, and the tall kinds fill them; around them
  and under trees it thins out. `probe hollow x r z` finds one. How deep hollows are is tuned; that they are wetter is not.
- **Cost:** grass is sorted into 8 m cells, with full detail to 5 m (7 m for some kinds). That took 23 million triangles off Low in the savanna.
- **Shares, sizes and the cured part are chosen by eye** within what the note gives. Wiry blades are drawn about three times real width; canes are lower
  than elephant grass or reed really grow. Moss and lichen ground cover (cloud forest, taiga) is not modelled.

## Soil and rain on the ground
- **Soil** (`soilOf`, `climate.cpp`): each country has a bare dry surface colour and a lean towards clay or sand. `PS_Ground` and `groundKind`
  (`growth.cpp`) sort every spot into four kinds by the same rule: rock and clay pans, loam, sand, forest floor.
- **The water balance** (`updateClimate`, `climate.cpp`): rain reaching each kind soaks in as fast as that soil allows (steady intake 3, 15, 120 and 337 mm/h,
  from sources; faster on dry soil, slowing as it wets); what is left fills the hollows (`Weather::pond`, to 6 mm) and then runs off (`Weather::flow`).
  It is one account per kind for the whole sky, not per place: water does not gather downhill.
- **Drawn** in `PS_Ground`: wet soil darkens in spots that join; puddles fill the hollows of level ground from the bottom, by kind; runoff shows as thin
  wandering glints down the slope. Raindrops that land near the eye throw up beads (`SPRAYS`, `sky.cpp`), and rings spread where they land on water.
- **Tuned, not measured:** the heaviest rain (60 mm/h), the hollows' 6 mm, the fourfold start of intake, an hour of soaking passing in 50 s, and every
  shape, size and count of puddle, rill and splash. Splashes are far fewer than real drops.
- **Not done:** mud that is slippery or cracks as it dries; water collecting downhill into channels; a light rain that lasts.

## The water sheet
- **The processor owns the waves.** `water.cpp` decides length, height, way and phase of every wave and hands them to the card (`waterCard`, constant buffer `Sea`). What is felt
  and what is drawn are the same waves. `standing()` exists in `water.cpp` and in `shaders.hlsl`: change the two together.
- **Three sizes.** Swell (8 waves) is summed in the shader. Chop (32) and fine ripples (72) are drawn each frame into two small repeating textures of height, slope and spread
  (`PS_Chop`, `PS_Fine`; 256 on High and Ultra, 128 on Low). With distance the slopes that no longer fit in a pixel become roughness, so far water glitters and does not crawl.
- **The sheet is cut finer near the eye** by the card (`HS_Water`, `DS_Water`), so a wave has a real outline.
- **What it mirrors:** a small picture of the sky (`PS_Dome`) and, where it is on screen, what stands behind the water. Trees that are off the screen are not mirrored.
- **Lee:** banks and forest keep the wind off. A coarse map of shelter (`lullMap`, a few places a frame) smooths the water behind them.

## What it costs the machine
The owner asked (2026-12-21) that the game and the work on it stay light on the processor, memory and video memory. Three things keep it so:
- **It can see itself.** Every buffer and texture on the card is tagged by purpose when it is made (`holds` in `gfx.cpp`) and untagged when Direct3D destroys it, so
  `probe held` is an exact tally: meshes, instances, targets, shadows, textures. `probe resources` adds memory and processor seconds.
- **It has a budget** that only goes down: see "The budget" in `docs/verification.md`.
- **Habits.** On the card a vertex is 48 bytes (normal as signed bytes, colour as half floats) and indices are 16 bits wherever they fit; main-memory copies are freed once
  the card has them (meshes, relief layers, instance sets marked `lean`); in the background the game is paused and draws a few frames a second.

Measured on the owner's PC in the rainforest, before and after the first pass: video memory 263 to 198 MB on Low and 512 to 427 MB on Ultra; committed memory 620 to 464 MB
and 913 to 805 MB. Meshes are still the largest share of the card (134 to 168 MB): trees are baked per chunk instead of sharing one shape, and that is the next thing to cut.

## The photographic level
A level above Ultra ("Photo" in the settings and the launcher). It draws the same world as Ultra and lights it differently: light keeps its physical proportions from the
sun to the screen, and one exposure and one film curve come at the very end. The code is `game/src/photo.inl` (part of `gfx.cpp`) and `game/shaders/photo.hlsl`. The
surfaces, plants and water come from `shaders.hlsl`, compiled a second time with `PHOTO` defined; the shaders of the other levels compile to the same bytes as without it.
If the card cannot make what the level needs, the game draws Ultra instead.

What happens in a frame, with the card's own time at 1920x1080 in the rainforest at noon (RTX 5070 Laptop; `probe passes` lists it):
| Pass | What it does | ms |
| --- | --- | --- |
| sky tables | How the air colours the sun and scatters its light (Hillaire 2020), and the sky boiled down to what lights the land | 0.20 |
| choose | The card decides which plants, stones and limbs are in view and in which shape, and writes its own draw calls | 0.12 |
| shadows | Three maps of 2048. The nearest is drawn every frame, the others every 3rd and 12th | 1.8 |
| solid | Surfaces are written down (colour, normal, roughness, motion), not lit, at two thirds of the width and height | 8.5 |
| corners | How much of the sky each spot sees, and one bounce of light from its neighbours (visibility bitmask) | 0.26 |
| haze | Light and shade in the air, in 128 x 72 x 64 cells | 0.07 |
| light | Every pixel is lit once: sun with a shadow that softens with distance, sky, light through leaves, wet coat | 0.23 |
| sky, clear things | Sky and clouds; then water, stars, spray and rain | 0.37 |
| steady | Many frames gathered into one steady picture at full size, following what moves | 0.23 |
| eye, film | Exposure that adapts, the glow of a lens, the film curve | 0.27 |

**What it takes from GPUI.** GPUI is the interface system of the Zed editor. It is written in Rust and is not used here; no code comes from it. What was taken is the
idea: keep everything on the card, draw things of one kind together, and send again only what changed. Here all standing plants, stones and limbs lie in one buffer, the
card picks from it, and one indirect call draws each kind. The interface itself is drawn as before.

**What was chosen by eye**, not measured or looked up: how far corners darken (2.2 m) and how much light canopies let through, the strength of the bounce, the least red
in a leaf, the thickness of the haze, the glow, the exposure and its speed, the film curve, and moonlight (far brighter than real, to stand in for an eye used to the
dark). The larger ones are in the physics ledger as `tuned`. The scattering of clean air and ozone and the size of the sun are not chosen: they come from sources.

**What it does not do:** plants hidden behind other plants are still drawn (only those out of view are left out); clouds are the painted ones of the other levels; water
mirrors only what is in the picture, and the sky elsewhere; leaves near the eye leave short streaks when the body moves sideways.

## Drawn only when someone is looking
The simulation never depends on drawing, so the game can run without it: `--undrawn` (what the test driver passes) skips every frame's drawing unless a picture is
asked for. `draw 1` turns it on; `draw 2` also waits each frame for the background world-builders, and `draw 3` shows everything in full detail as well: those two
exist so that `npm run alive` can compare what a player gets with what they should get. The sound can likewise be rendered without a sound card (`hear start`,
`hear <file>`), from its own dice. `lab: drawing, looking and listening change nothing in the game` holds all of this to its promise.

## Detail that does not pop
A thing far away is drawn with fewer triangles than the same thing close by. If the two shapes change places in one frame, the player sees the world redraw
itself as they move. Three rules prevent it. Where they are not yet followed is listed at the end.

1. **Coarser shapes agree with the finest.** A stand-in must cover about as much of what is behind it, in about the same colour, as the thing it stands for:
   then it hardly matters when one takes the other's place. A leaf mass (`leafPuff` in `foliage.cpp`) has four levels, each with fewer leaves that are
   larger by as much, so a crown far off is as open to the sky as the same crown close by. (Until 2026-12-21 the coarser levels had a solid ball in the
   middle: a distant crown was a dark pompom, and no way of changing places could hide that.)
2. **Shapes slide, they do not swap.** Every corner of a level carries the way to where it belongs in the next coarser level (`ex.xyz` of the vertex). The
   card moves it along that way over a band of distance before the change (`lod` in the material constants: a window in which the instance is drawn at
   all, and the band in which it slides), so that at the distance of the change the two shapes are the same shape. The distance is taken per instance on
   the card, so one instance is drawn by exactly one level. A node asks for this with `morph`; `gfxMorph` (the drive command `morph 0`) turns it off,
   which is how a tool shows what it is worth.
3. **One tree, one look, however it is drawn.** Close by a mainland tree is limbs and leaf masses of its own (`viewChunk` in `wild.cpp`); beyond about
   58 m (Ultra) it is one baked mesh (`bakeTree`). Both ask `puffLook` (`forest.cpp`) how each leaf mass is turned and shaded, and `treeTint` for the
   tree's colour, and the baked wood is shaded as bark of the tree's own kind, so the change of one for the other moves nothing and recolours nothing.

Shadows are cast by the same shapes whatever is asked of the picture (`gfxFinest` does not reach the shadow passes), so the comparison `npm run alive`
makes between what the player got and the ideal is about the shapes alone. The grid of each shadow map hangs from the place the map was last centred
(`shadowMatrix`, `hook`), not from the middle of the world: kilometres out, the smallest turn of the sun would otherwise shift every edge by several cells a frame.

Measured on 2026-12-21 (lab, Ultra, the eye carried 150 m through the mainland forest in 20 s, `reports/alive/glide4.json` and `glide4off.json`): with
sliding 71 sudden changes were counted, without it 106; either way about 50 of the 1200 frames had one, and some of those counted are only a near trunk
passing in front of leaves. So the sliding helps a little, and what made the larger difference to the eye was rule 1. The picture with sliding is a little
further from the ideal one (0.069 of it differs, against 0.030) because each instance now takes the level its own distance calls for, where before a whole
12 m cell took the finer one: fewer triangles, slightly coarser leaves.

Not yet done:
- Thin branches, vines, the links between limbs, and the undergrowth of a chunk (grass, ferns, flowers, rocks, shrubs) still vanish in one frame when the
  chunk changes to its baked trees.
- Baked trees change among their own three levels per chunk, at once.
- A tree that is shedding has smaller leaf masses close by than its baked stand-in.
- The farthest chunks arrive ring by ring.

## Known debt
- Many older lines pack several statements. The budget in `architecture.json` measures it.
- `player.cpp` includes `game.h` for the weather and rumble, which points upward. Passing those in would fix it.
- `ui.cpp` and `game.cpp` are the next candidates for splitting (one file per screen; tutorials apart from missions).
- The launcher shows a changed setting even when writing `settings.cfg` failed (`Set` in `Launcher.cs` swallows the error). It should say so and show the truth:
  see "Answering at once" in `docs/app-design.md`.
- On the mainland some things still appear and change in view while moving: the list is at the end of "Detail that does not pop" above
  (`npm run alive -- <seat> --glide ...` measures it). See the `real-time-3d` skill, "Steady pictures".

## Changing the design
For anything that crosses layers, write down the problem, two options, the choice and what would reverse it, as a research note (`docs/research.md`).
