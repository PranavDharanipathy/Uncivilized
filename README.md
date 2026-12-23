# Uncivilized

A first-person monkey physics game for Windows: four independent limbs, an island, and a sandbar that leads to 8 km of mainland, from rainforest to snow. Climb, swing, leap, swim, crack coconuts and survive the night.
It is a native app (C++ and Direct3D 11) with its own launcher (C#). No browser, webview or runtime to install.

### Play
Run `powershell -ExecutionPolicy Bypass -File install-command.ps1` once; after that, type `uncivilized` in any terminal; it rebuilds first when the sources are newer than the program, so it always runs the current code. Or run `dist\Uncivilized.exe`. It opens in a normal window; F11 switches to fullscreen. Keep the `dist` folder together; it can be copied anywhere. Saves and settings live in `%LOCALAPPDATA%\Uncivilized`.

### Build
Needs Visual Studio 2022 Build Tools with the C++ workload. The tests also need Node.js 24 or later.

    powershell -ExecutionPolicy Bypass -File build.ps1           # shaders, game, launcher -> dist\
    powershell -ExecutionPolicy Bypass -File build.ps1 -Assets   # also redraw the icon and unpack the fonts

### Layout
| Path | What it is |
| --- | --- |
| `game/src` | The game (C++20). Which file does what is in `docs/architecture.md` |
| `game/shaders` | HLSL |
| `launcher` | The launcher window (C#, WPF) |
| `tools` | Tests, judge and analytics (TypeScript) |
| `physics`, `research`, `docs` | Physics ledger, research notes, guides |
| `reference/web` | The original web version, kept as the reference the port is checked against |

### Graphics settings
All plants are solid 3D geometry at every setting.
- **Photographic**: everything Ultra draws, lit by a model of the real sky, with an eye that adapts to the light. Made for a strong graphics card; chosen by the player, never the default.
- **Ultra**: the fullest forests and meadows, shadows out to 130 m, ambient occlusion, light shafts and bloom.
- **High**: fewer distant trees and shorter shadows, the older fog mixing, no ambient occlusion.
- **Low**: no shadows, flat clouds, less foliage.

### Checks
    npm run check    # source checks, a few seconds
    npm run verify   # everything: build, parity, physics lab, bots, judge, sabotage, self-test

How this works, and what it cannot catch, is in `docs/verification.md`. Contributors and agents start at `AGENTS.md`.

### Third-party
Sky and lighting maths adapted from three.js r128 (MIT, see `reference/web/vendor/THREE_LICENSE.txt`). Fonts: Baloo 2, Plus Jakarta Sans and JetBrains Mono (SIL Open Font License, see `assets/fonts-src`).
