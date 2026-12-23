# Is there a replacement for the JavaScript and TypeScript in this project that would make development and testing faster and lighter on the processor?

## Question
Is there a replacement for the JavaScript and TypeScript in this project that would make development and testing faster and lighter on the processor?

## What it decides
Whether to move the tools to another language or runtime, and what to do about the original web game's JavaScript. There are two bodies of it:
- **The tools:** 22 TypeScript files (121 KB) in `tools/`: the driver that talks to the game, the player tests, the lab experiments and the verification pipeline. Node 24 runs
  them directly; there is no build step and no installed package.
- **The reference:** the original web game in `reference/web` (252 KB of JavaScript, plus three.js). Nothing ships from it. `tools/reference.ts` runs it once per pipeline
  to produce the island that the native game must match exactly.

## Method
Measured first, because the answer depends on where the time goes, not on which language is fastest in general. `npm run toolcost` (`tools/toolcost.ts`) starts the game,
drives 600 steps in one request and 600 steps one request at a time, and reads the processor time of both sides: Node's from `process.cpuUsage`, the game's from its own
`probe resources`. It also reads the stage times of the last full pipeline run from `reports/verify.json`. One run, on the owner's PC, **while the owner was playing the
game on the same machine**, so the absolute times are high and noisy; the shares are what the conclusion rests on. Then the official documentation of Node, Bun and Deno
was read for what a move would involve. Bun and Deno were not installed or timed: installing software on the owner's PC was not asked for.

What would have changed the answer: Node taking more than about a fifth of a test's time or processor. Then a faster runtime, or a test harness inside the game, would pay.

## Claims
| ID | Claim | Sources | Confidence |
| --- | --- | --- | --- |
| C1 | When a test asks for many steps at once, Node uses no measurable processor time. When it asks step by step, as the player bots do, Node uses 0.29 ms a step against the game's 3.65 ms: 7% of the total | own-toolcost | high |
| C2 | The last full pipeline took 1676 s. The five checks that are only TypeScript took 0.4 s of it (0.02%). Everything else is building the game or running it | own-toolcost | high |
| C3 | Starting Node takes about 0.1 s. Starting the game takes 2.8 to 3.9 s, and one pipeline starts it roughly a hundred times (20 player tests, 20 replays, 27 experiments, 30 sabotage runs): about a sixth of the run | own-toolcost | medium |
| C4 | Every step a test takes is drawn in full, whether or not anyone looks: by the game's own timers, drawing is about two thirds (68%) of the work of a step | own-toolcost | medium |
| C5 | Node runs TypeScript files directly by removing the types; this is stable since Node 24.12, needs no build step, and does no type checking | node-typescript-docs | high |
| C6 | Bun implements `node:test` and `node:child_process` only partly, and tells users to use its own `bun:test` instead, so the tests and the pipeline would have to be ported, not just run | bun-node-compat | high |
| C7 | Bun runs on Windows 10 version 1809 or later | bun-install-docs | high |
| C8 | Deno says most Node code runs unchanged and nearly every built-in module is implemented; the part of the page that was read does not name `node:test` | deno-node-compat | medium |
| C9 | The original JavaScript is run only by the parity stage, which takes 12 to 16 s of a pipeline run | own-toolcost | high |

## Disagreements
None between the sources. Bun and Deno both present themselves as faster to start than Node; that is plausible and was not tested here, and it does not matter to the
conclusion, because starting Node is already about a thirtieth of starting the game (C3).

## Gaps
- Bun, Deno, C#, Rust and a test harness built into the game were not prototyped or timed. The case against them is the size of what they could save (C1, C2), not a measurement of them.
- C4 comes from the game's own timers, whose absolute values are known to read low; only the ratio is used. It should be confirmed by building a no-drawing mode and timing it.
- One PC, one run, under load. The step times halved between two runs an hour apart (4.8 and 2.6 ms); Node's share stayed at 7%.
- Development speed was judged by reasoning, not measured: today an edit to a tool runs at once, with no compile.

## Conclusion
**There is no replacement worth making, with high confidence.** The JavaScript and TypeScript are not where the time or the processor goes: at worst Node is 7% of the
processor use of a test and the pure-TypeScript checks are 0.02% of a pipeline run. A faster runtime could save seconds out of 28 minutes, and a compiled language (C#, Rust,
C++) would make the tools slower to change, since today they run with no build step. Any move would also mean porting and re-approving every locked check.

The same measurements show what would make testing faster and lighter, and it is the way the tests use the game, not the language they are written in. In order of gain
(medium confidence in the sizes, until each is built and timed):
1. **Do not draw steps that nobody looks at.** Draw only when a test takes a picture, measures drawing, or shows the window. About two thirds of a step's work (C4).
2. **Start the game less often, or faster.** About a sixth of a run is the game starting a hundred times (C3): reuse one game for several experiments, or cache the generated world.
3. **Keep the reference island as a stored result**, re-made only when `reference/web` changes (it is locked, so that is rare). Saves most of the parity stage (C9). The
   JavaScript itself stays: it is the record the island is measured against.
4. **Run test files side by side** when the owner is not using the PC. This shortens the wait but uses more of the processor at once, so it must be a choice, not the default.

## What changed
`tools/toolcost.ts` and `npm run toolcost` were added so the measurement can be repeated. Nothing else yet: the four changes are proposals for the owner.
