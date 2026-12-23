# Checks, cheat detection, and checking the checks

## The idea
A test's own "pass" is only a claim. Five things stand behind it.

| Layer | Question | Where |
| --- | --- | --- |
| Player mode | Can the test cheat at all? | The game refuses everything except keys, mouse and time (`--player`) |
| Judge | Did it really happen? | `judge.ts` replays the recorded keys into a fresh game and looks for itself |
| Sabotage | Would the test notice a broken game? | `sabotage.ts` breaks the game on purpose; tests must fail |
| Self-test | Would the checker notice a cheat? | `selftest.ts` plants one of every kind; each rule must fire, and honest runs must stay clean |
| Approval lock | Did someone loosen the checks? | `lock.ts` fingerprints the tests, rules, ledger and reference |

Alongside these: the real launcher and game windows driven through UI Automation (`launcher/test.ps1`), parity with the original JavaScript, lab experiments against real formulas, a build stamp tying the executable to the sources, and the architecture,
ledger and research checks.

## The budget
Two lab experiments ("... stays inside its memory, video-memory and processor budget", Low at 800x500 and Ultra at 1600x900) take the same tour into the rainforest and ask the
game what it holds: video memory by purpose (`probe held`), memory and processor seconds (`probe resources`), and the processor time of its own code per tick (`probe cost`).
Each figure must stay under its ceiling in `tools/verify/budget.json`. `npm run budget` shows them side by side; `-- --tighten` lowers the ceilings the game is now well
under. A ceiling never goes up without the owner: that is loosening. Three faults (`waste_memory`, `waste_card`, `waste_time`) prove each gate fails when it should.
A third experiment does the same for the photographic level at 1600x900 (`Photo` in the budget file); it has ceilings of its own.
The ceilings were measured on one PC and one graphics card; the tally of what the game itself asked for is exact, the rest depends on the driver.

## Kinds of evidence
- **Player test** (`play.test.ts`): proves a person could do it.
- **Lab experiment** (`lab.test.ts`, names start with `lab: `): proves a mechanism. Teleports and clock changes are allowed, so it never proves playability.
- **Parity**: proves the island matches the web version exactly. Five of the seven physics runs now differ on purpose (view, vines, climbing); `CHANGED` in `tools/parity.ts`
  says why. They are printed but can no longer fail, so the lab and player tests carry that weight.

- **Looked at, played by turns, measured** (`npm run human`, `alive`, `hear`): what an agent can find out about looks, motion and sound. Not part of the
  pipeline: nothing here can pass or fail, and the warning levels are chosen, not measured from nature. It is evidence only in the sense that a picture was opened
  and described honestly. See the `play-like-a-human` skill.

Tests play **without drawing**, which is most of why they are fast. That is honest only while drawing cannot change the game, so the lab stage proves it on every
run: `lab: drawing, looking and listening change nothing in the game`. If that test fails, fix the game; do not turn drawing back on.

## Adding a player test
1. Add `await play('<id>', ...)` to `play.test.ts`, using the helpers in `bots.ts`. Check the result of every `until`.
2. Add a rule to `evidence.ts`: the events the game must log, and the shortest plausible time **worked out from distance and speed**, not from the run you just saw.
3. Add a fault that breaks the behaviour to `sabotage.ts`, and see the test fail.
4. Run `npm run verify`, then ask for approval.

## Changing the checks
The files that decide pass or fail are locked. After changing one, verification fails at `approvals` until:

`npm run approve -- "<what changed, why, and who agreed>"`

- **Adding or tightening** a check: an agent may approve it and must mention it in its report.
- **Loosening** (a wider limit, less evidence, a removed test or fault, a higher budget): only after the owner has agreed to that specific change. Say "loosened" in the reason.
- Never approve to make a red run green. First find out whether the game, the test or the rule is wrong.
- Every approval is logged in `docs/APPROVALS.md`.

## When something fails
Reproduce it, then decide which is wrong: the game, the test or the rule. Fix that one. Do not retry until it passes; the game is deterministic, so a test that passes
sometimes has a real cause. Do not delete, skip, or widen a limit to get through.

## What this cannot do
- An agent with write access can edit the lock too. The lock makes that visible in `docs/APPROVALS.md` and the diff; it does not make it impossible. The owner reading that
  log is the last line of defence.
- The judge knows only what the game reports. Sabotage and the independent movement check narrow that gap but do not close it.
- The text audit of test code can be evaded by someone determined. Player mode and replay are the real protection.
- Nothing here checks looks, sound, feel, real controllers or other hardware.
- `bananas` collects only the ground-level bananas. `soak` proves stability, not fun.
