# AGENTS.md

This file says what the game is about, who does what, the rules that always hold, and where to read the rest. Detail lives in `docs/`; keep it there, not here.

## What the game is about
Uncivilized is a first-person game about being a monkey: moving through a wild world on four limbs that you control yourself.

**The core principle: extremely controllable monkey movement that is hyper-realistic to real life, and not only in how it looks.** The body, the forces and the world
behave as they really do. Moving well takes time and effort to learn. Skill is earned, and once the player has it the game is far more fun: that reward is the point of
the game. So:
- Never trade control or realism for convenience. Do not automate what the player should be doing, and do not fake what physics should be doing.
- Depth before ease. The controls must be clear and responsive, but mastering them is meant to take practice. Do not flatten the skill curve to make the first minute easier.
- A feature earns its place by giving a skilled player more to do with the body, or by making the world they move through more real.

What the game currently contains is not listed here. See `README.md` and `docs/behaviour.md`.

## Who does what
**The human (the owner): product design.** The owner decides what the game is, what it should feel like and what matters next, and judges the result by playing it.
The owner's word settles any design question, and only the owner can loosen a check, a rule or a budget.

**The agent: product design, and everything it takes to make the design real.**
- **Product design:** propose, question and refine the design with the owner; say so when a request works against the core principle.
- **Building:** write the game, the launcher and the tools, and keep them working.
- **Research:** find out how real monkeys, bodies, forests, water and light behave, with sources (`docs/research.md`).
- **Ideas:** bring ideas the owner did not ask for, when they serve the core principle.
- **Efficacy:** what is built must do what it claims. Prove it (`docs/verification.md`) and report honestly.
- **Efficiency:** the game stays light on the processor, memory and video memory (`docs/architecture.md`, "What it costs the machine").
- **Speed:** short loops. Run the smallest check that answers the question; run the full pipeline once, at the end.
- **Agentics:** decide how the work is split across agents, tools and stages, and improve the tools and checks themselves when they hold the work back.
- **Agentic efficiency:** spend no more of the machine, the clock or the owner's attention than the job needs. One pipeline at a time, no polling, nothing left running.

## The owner's standing rules
- **No Python, ever.** Use C++, C#, TypeScript, shell, or Rust where it is clearly needed. This includes one-off commands.
- **No browser or webview** in the game or launcher.
- **The game is evolving past the web version.** Differ from it when that makes the game better, and never look or play worse than it did. The island itself still
  matches it exactly, and parity checks that; the mainland around it is new.
- **Controller-friendly and as physically real as possible.** Clear to pick up, hard to master: see the core principle.
- **Everything in the world is solid 3D geometry**: no flat cards, no shapes cut out of a picture. Rule A7 enforces it. See "Everything is solid" in `docs/architecture.md`.
- **Everything is connected and gives way**: leaves hang from twigs that grow from branches, vines wind round what they hang from, and a body pushes leaves, twigs, grass and sticks aside.
- **Surfaces have real relief, like in life.** See "Surfaces have depth" in `docs/architecture.md`.
- **Plus Jakarta Sans** is the interface font (with Baloo 2 for headings), not Inter.
- **Interface design uses the HorizonX skill** for every screen where you pick, configure or set things. See "HorizonX" in `docs/app-design.md`.
- **Windows and controls behave like any good Windows application.** See `docs/app-design.md`.
- **Only the player moves the view**, except while hanging, and while falling after letting go upside down, when it belongs to the body. Nothing rights a body in mid-air.
- **The field of view is the monkey's own** (114° across), never a setting, and it does not zoom with speed.
- **Light on the machine**: the game, and the work on it. The game has a budget that only goes down.
- **Do not cheat on tests.** This has gone wrong before; see `docs/history.md`.
- **Commit or push only when the owner asks.**
- **Never put a personal email address in this repository**: not as the author or committer of a commit, and not in any file. The repository is public. Use the owner's
  GitHub no-reply address (the author of the first commit) for both, and look at `git log --all --format="%ae %ce"` before every push.

## Commands
Windows, Node 24 or later, Visual Studio 2022 Build Tools (C++). The full list, with options, is in `docs/commands.md`.

| To... | Run |
| --- | --- |
| build | `powershell -ExecutionPolicy Bypass -File build.ps1` |
| play | `uncivilized` |
| check the sources (seconds) | `npm run check` |
| verify everything (about 25 minutes; the only basis for saying "verified") | `npm run verify` |
| look at the game and play it by turns, as a person does | `npm run human` |
| watch for life, machine-like motion and pops; listen | `npm run alive`, `npm run hear` |

## Definition of done
1. `npm run verify` ends in `VERIFIED` on the final code. If you changed anything afterwards, run it again.
2. A new behaviour has a player test and an evidence rule. A fixed bug has a test that fails without the fix.
3. Visual changes: look at a picture of the result. Passing tests say nothing about looks.
4. Docs that describe the changed behaviour are updated.

## Honest reporting
- Say how each thing was checked: **played** (confirmed by the judge), **lab** (used lab powers), **looked at**, or **not checked**.
- Never call lab work playing. Never describe a tuned or unsourced number as realistic.
- Name what was not tested. Nobody has yet confirmed a real controller, how the sound sounds, or other PCs and graphics cards.
- If an earlier claim turns out to be wrong, say so plainly before anything else.

## Which guide to read
| Before you... | Read |
| --- | --- |
| run, build, test or measure anything | `docs/commands.md` |
| add or move code, or spend memory or processor time | `docs/architecture.md` |
| add or change anything physical | `docs/physics.md` |
| write a test, touch `tools/verify`, or change a budget | `docs/verification.md` |
| answer a question that needs facts, data or a decision | `docs/research.md`, and the notes in `research/` |
| change controls, swinging, jumping or camera | `docs/behaviour.md` |
| touch a window, menu, launcher, slider, switch or scrolling | `docs/app-design.md`, then the `horizonx` skill |
| wonder why something is the way it is, or what went wrong before | `docs/history.md` |
| want to know what the game contains today | `README.md` |

## Which skill to use
Skills are working methods, in `.claude/skills/`. Load the one that fits before you start; they say how, the guides above say what is so.

| Before you... | Use the skill |
| --- | --- |
| judge how anything looks, moves, feels or sounds, or write "looked at" or "played" | `play-like-a-human` |
| add or change anything in the world: a plant, the ground, water, an animal, the body, weather | `design-with-realism` |
| model or test anything physical, or choose a constant | `game-physics` |
| draw, light or stream anything, or spend frame time, memory or video memory | `real-time-3d` |
| add or change a sound | `sound-design` |
| design a screen where you pick, configure or set things | `horizonx` |

## Traps
- The island comes from one seeded generator, `R()`. Adding, removing or reordering a call changes the whole world and breaks parity. C++ does not fix the order of
  function arguments, so never call `R()` twice in one argument list: store each result first. Use `rnd()` for anything that is not world generation.
- The mainland must never call `R()`. It uses `Dice`, seeded from the position, and exists only once `wideWorld` is true.
- Windows headers own short names such as `DATE`, `CAL` and `small`. Use a longer one.
- Anything the simulation reads must be repeatable, or replays stop matching: no wall-clock time, no unordered iteration.
- `menuItems` is cleared on every screen change. Pass its strings by value.
- `IN` is a Windows macro; the input state is called `INP`.
- The web version mixes fog after tone mapping. High copies that on purpose. Do not "fix" it there.
- A `//` comment added in the middle of a packed line swallows the code after it. Use `/* */` there. This has happened six times.
- A fix is not a fix until the old bug comes back when you undo it. Put the old behaviour back and see; guessing the cause has been wrong here before.
- The owner may be using this PC. Never move the real pointer or type real keys, and never close a game or launcher you did not start: check who started it first.
- The build cannot replace a program that is running. If the owner has the game open, wait or ask; the pipeline refuses to start.
- Player tests run on Low graphics at 800x500, and without drawing. They do not exercise Ultra. A tool that measures drawing must open the game with `draw: true`.
- A wrong look passes every test. Look at the picture (`npm run human`), on Ultra, before saying anything about looks.
- Very long shell commands are refused on Windows. Write files with the file tools.
- One full pipeline run at a time (it refuses a second). Do not poll a running job. Stop every game or launcher you started, and check none is left.
- A new buffer or texture on the card gets a `holds(...)` tag in `gfx.cpp`, so the tally stays complete. Free the copy in main memory once the card has it.
- Never rename `uncivilized.cmd` or `start.ps1` without updating `install-command.ps1` and the window test.
