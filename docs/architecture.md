# Architecture

## Shape
```
launcher/ (C#, WPF) --starts--> game/ (C++20) <--stdin/stdout-- tools/ (TypeScript)
```
The launcher and the game share only files in `%LOCALAPPDATA%\MonkeySimulator` (`settings.cfg`, `progress.cfg`) and command-line options.

| Layer | Files | Job | Must not |
| --- | --- | --- | --- |
| Core | `core` | Maths, seeded generator, noise, settings, saves, event log | know about the game |
| World | `world`, `land`, `climate`, `forest`, `growth` | The seeded island; the mainland, its rivers and caves; biomes, seasons, weather and wind; trees and how they bend | draw, or know about the player |
| Simulation | `player`, `vital`, `items`, `insects`, `waves`, `creatures`, `beasts`, `game` | Physics, wounds and illness, food, animals, rules, missions | call Direct3D |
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
- Leaves, grass, ferns, fronds, feathers and fins come from `foliage.h` (`addLeaf`, `slab`, `leafCluster`, `grassTuft`...). Extend those for new plants.
- No alpha testing, no cards, no billboards. The renderer no longer has a way to do it.
- Keep it fast with a simpler *solid* shape in the distance (`farGeo`, `lodDist`), never with a flat one.
- A real surface (water, the face of a plate) may use `gPlane` or `gCircle` with a `surface:` comment saying why. Rule A7 checks this.

## Two worlds in one
The island (`world.cpp`, 720 m square) is made once from `R()` and still matches the web version exactly. Everything else is the **mainland** (`land.cpp`, 8 km square):
a pure function of position with its own noise, switched on by `wideWorld` only after the island is complete. Nothing on the mainland may call `R()`.
- **Height:** ask `H(x, z)`. It answers for both. Tiles of 96 m are made on demand and are safe to ask for from any thread.
- **Inside caves** the ground is not `H`. Use `floorAt(p)`, `airSD(p, n)` and `waterAt(p)`.
- **Trees** near the player are real segments with elasticity (`forest.cpp`). Further off, whole chunks become single meshes (`wild.cpp`).
- **Which chunks exist** depends only on where the player has been, so replays match. Background threads only ever make pictures.

## Surfaces have depth
The owner asked for texture that is three-dimensional, as in life, on everything. `relief.cpp` works out a height map for each material from how it is built: bark plates, hairs,
coir, leaf veins. The shader (`carve`) follows the line of sight down into it, so that ridges hide what is behind them, and looks from there toward the sun, so that they cast shadows.
Trunks are also cut into their outline. Give every new material `->carve(Relief::..., tiles per metre, depth in metres)`; never paint light and shade into a picture.

## Known debt
- Many older lines pack several statements. The budget in `architecture.json` measures it.
- `player.cpp` includes `game.h` for the weather and rumble, which points upward. Passing those in would fix it.
- `ui.cpp` and `game.cpp` are the next candidates for splitting (one file per screen; tutorials apart from missions).

## Changing the design
For anything that crosses layers, write down the problem, two options, the choice and what would reverse it, as a research note (`docs/research.md`).
