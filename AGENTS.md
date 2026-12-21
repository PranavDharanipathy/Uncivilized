# AGENTS.md

Uncivilized is a first-person monkey physics game for Windows: a native C++ / Direct3D 11 game, a C# launcher, and TypeScript tools.
It began as a web game, whose source is kept in `reference/web` as the reference for the port.

## The owner's standing rules
- **No Python, ever.** Use C++, C#, TypeScript, shell, or Rust where it is clearly needed. This includes one-off commands.
- **No browser or webview** in the game or launcher.
- **The game is evolving past the web version** (decided by the owner). The web version is where it came from, not a limit: differ from it when that makes the game better,
  and never look or play worse than it did. The island itself still matches exactly, and parity checks that; the mainland around it is new.
- Easy to play, controller-friendly, and as physically real as possible.
- **Everything in the world is solid 3D geometry**: leaves, grass, fronds, feathers, petals. No flat cards, no shapes cut out of a picture. Rule A7 enforces it.
- **Everything is connected and gives way**: leaves hang from twigs that grow from branches, vines wind round what they hang from, and leaves, twigs, grass and sticks are pushed aside by a body.
- **Surfaces have real relief, like in life**, not a smooth skin or a painted picture. See "Surfaces have depth" in `docs/architecture.md`.
- **Plus Jakarta Sans** is the interface font (with Baloo 2 for headings), not Inter.
- **Interface design uses the HorizonX skill** (`.claude/skills/horizonx`, server in `.mcp.json`) for every screen where you pick, configure or set things: menus, settings, briefs, HUD, launcher. See "HorizonX" in `docs/app-design.md`.
- **Windows and controls behave like any good Windows application**: resizable, maximise, sliders that slide, switches that switch, scrolling that glides. See `docs/app-design.md`.
- **Only the player moves the view**, except while hanging, and while falling after letting go upside down, when it belongs to the body. Nothing rights a body in mid-air.
- **The field of view is the monkey's own** (114° across), never a setting, and it does not zoom with speed.
- **Light on the machine**: the game, and the work on it, use as little processor time, memory and video memory as they can. The game has a budget that only goes down
  (`npm run budget`); see "What it costs the machine" in `docs/architecture.md`.
- **Do not cheat on tests.** This has gone wrong before; see `docs/history.md`.

## Commands
Windows, Node 24 or later, Visual Studio 2022 Build Tools (C++).

| Command | What it does |
| --- | --- |
| `powershell -ExecutionPolicy Bypass -File build.ps1` | Build into `dist/` (`-GameOnly` skips the launcher) |
| `uncivilized` (or `monkey`) | Start the game from any terminal, rebuilding first if the sources are newer. `install-command.ps1` sets it up once; `build.ps1` keeps it pointing here. The window test checks both names. Never rename `uncivilized.cmd`, `monkey.cmd` or `start.ps1` without updating `install-command.ps1` |
| `npm run check` | Source checks, a few seconds. Says nothing about whether the game works |
| `npm run verify` | The full pipeline, several minutes. The only basis for saying "verified" |
| `npm run play` / `lab` / `parity` / `judge` | One stage at a time, while developing |
| `npm run ledger` / `research` / `analyze` | Physics constants, research notes, project metrics |
| `npm run budget` | What the game costs in processor time, memory and video memory, beside its ceilings. `-- --tighten` lowers ceilings it is now well under |

## Definition of done
1. `npm run verify` ends in `VERIFIED` on the final code. If you changed anything afterwards, run it again.
2. A new behaviour has a player test and an evidence rule. A fixed bug has a test that fails without the fix.
3. Visual changes: look at a picture of the result (`shot` in `tools/driver.ts`). Passing tests say nothing about looks.
4. Docs that describe the changed behaviour are updated.

Commit or push only when the owner asks.

## Honest reporting
- Say how each thing was checked: **played** (confirmed by the judge), **lab** (used lab powers), **looked at**, or **not checked**.
- Never call lab work playing. Never describe a tuned or unsourced number as realistic.
- Name what was not tested. Nobody has yet confirmed a real controller, how the sound sounds, or other PCs and graphics cards.
- If an earlier claim turns out to be wrong, say so plainly before anything else.

## Which guide to read
| Before you... | Read |
| --- | --- |
| add or move code | `docs/architecture.md` |
| add or change anything physical | `docs/physics.md` |
| write a test, or touch `tools/verify` | `docs/verification.md` |
| answer a question that needs facts, data or a decision | `docs/research.md` |
| change controls, swinging, jumping or camera | `docs/behaviour.md` |
| touch a window, menu, launcher, slider, switch or scrolling | `docs/app-design.md`, then the `horizonx` skill |
| wonder why something is the way it is | `docs/history.md` |

## Traps
- The island comes from one seeded generator, `R()`. Adding, removing or reordering a call changes the whole world and breaks parity. C++ does not fix the order of
  function arguments, so never call `R()` twice in one argument list: store each result first. Use `rnd()` for anything that is not world generation.
- The mainland must never call `R()`. It uses `Dice`, seeded from the position, and exists only once `wideWorld` is true.
- Windows headers own short names such as `DATE` and `CAL`. Use a longer one.
- Anything the simulation reads must be repeatable, or replays stop matching: no wall-clock time, no unordered iteration.
- `menuItems` is cleared on every screen change. Pass its strings by value.
- `IN` is a Windows macro; the input state is called `INP`.
- The web version mixes fog after tone mapping. High copies that on purpose. Do not "fix" it there.
- A fix is not a fix until the old bug comes back when you undo it. Put the old behaviour back and see; guessing the cause has been wrong here before.
- The owner may be using this PC. Never move the real pointer or type real keys. `launcher/test.ps1` checks windows without either.
- Player tests run on Low graphics at 800x500. They do not exercise Ultra.
- Very long shell commands are refused on Windows. Write files with the file tools.
- **Working lightly.** One full pipeline run at a time (it now refuses a second, and refuses to start while the game is open). Run a single stage while developing
  (`npm run lab`, `play`, a test-name pattern) and the full pipeline once at the end. Do not poll a running job. Stop every game or launcher you started, and check none is left.
- A new buffer or texture on the card gets a `holds(...)` tag in `gfx.cpp`, so the tally stays complete. Free the copy in main memory once the card has it.
