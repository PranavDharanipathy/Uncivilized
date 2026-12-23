---
name: play-like-a-human
description: Look at Uncivilized and play it the way a person does - by turns, on sampled frames, with a keyboard and mouse only - and watch its motion and listen to its sound. Use before judging any change to how the game looks, moves, feels or sounds, before writing "looked at" or "played" in a report, and whenever the owner says something looks, moves or sounds fake.
---

# Play like a human

Tests prove that a mechanism works. They say nothing about whether the game looks real, feels good or sounds right. This skill is how an agent finds that out
without the owner having to. It uses three tools that are part of the repository. None of them touches the real keyboard or pointer, and none changes the game
(`lab: drawing, looking and listening change nothing in the game` proves that on every pipeline run).

| To... | Run | You get |
| --- | --- | --- |
| sit down at the game | `npm run human -- new <seat> [--quality photo\|ultra\|high\|low] [--size 1600x900] [--seed n]` | a seat, at the title screen |
| play a turn | `npm run human -- <seat> "<moves>"` | a strip of time-stamped frames, the last frame full size, the sound as a `.wav` with its picture and notes |
| look without acting | `npm run human -- <seat> --look [x,y,w,h]` | the view now, or a part of it enlarged |
| take turns back | `npm run human -- <seat> --undo [n]` | the seat as it was |
| watch for life and pops | `npm run alive -- <seat> [--seconds 4] [--moves "<moves>"]` | how much moves, whether it moves like a machine, what popped, pictures |
| find detail being swapped in view (lab) | `npm run alive -- <lab seat> --glide "x0 z0 x1 z1 seconds [height]"` | the eye alone carried along a line; pops and the share of the view that is not what it should be |
| listen | `npm run hear -- <file.wav>` or `--effect "<name>"` or `--scene "<lab commands>"` | loudness, spectrum, repeats, stereo, event timing, a spectrogram |

Everything lands in `reports/human/<seat>/`, `reports/alive/` and `reports/hear/`. **Open the pictures with the Read tool. A run you did not look at tells you nothing.**

## Moves
Steps are separated by `,` and happen one after another. Parts joined by `+` happen together.

`W 1.5` hold W for 1.5 s · `W down` / `W up` · `tap Space` · `turn 40 -10 0.6` turn 40° right and 10° down over 0.6 s (a hand's smooth motion) · `wait 1` ·
`click 125 539` · `point 400 300` · `wheel 400 300 -2`

Example: `"W 2.5 + turn 50 0 1.5, tap Space, wait 0.6"`. Pointer positions are in the units of the picture you were shown.

## How to play, not drive
1. **Take turns of one to three seconds.** Look at the last frame, decide what a person would do next, do it, look again. Long scripted turns are a bot.
2. **Decide from the picture only.** The tool never prints the game's state. If you cannot tell where you are from the picture, neither can the player: that is a finding.
3. **Hands are slow.** No turn of the view takes less than 0.2 s, roughly a person's reaction time: a faster one is stretched. Do not chain taps faster than fingers can.
4. **Read the interface as a stranger would.** Find the button by reading the screen, then click it. Do not use a position you know from the code.
5. **Play on Ultra at 1600x900** when judging looks. Player tests run on Low at 800x500 and do not show what the owner sees.
6. **Fail like a person.** Fall, miss the branch, get lost. What happens then is part of the game and has to look and feel right too.

## What to look for
Ask of every frame: *if this were a photograph, what would give it away?* Then of every strip: *what moved that should not, and what did not move that should?*
The lists in the `design-with-realism` skill ("The tells") name the usual answers. Write down the three worst before you change anything.

`alive` measures the part of this that a still frame cannot show:
- **movingShare**: how much of the view is alive when you stand still. A forest is never still.
- **toneShare, rateSpread, unisonFar**: whether what moves keeps one beat, at one rate, all together. Real wind is gusts that travel; a sine wave is a machine.
- **pops**: a part of the picture that changed in one frame and stayed changed. Standing still, anything is a pop. Moving, the tool plays your moves twice (once as
  the player sees it, once with nothing left to load and everything in full detail) and reports where the two differ.

## A lab seat is not playing
`npm run human -- new <seat> --lab "start free; teleport -800 -999 -420 250"` puts the seat somewhere by lab powers, to look at a place that takes minutes to walk to.
Every line it prints says `LAB seat`. Report what you saw there as **lab** or **looked at**, never as **played**.

## Saying what you did
- "played by turns": you took the turns above in a seat that is not a lab seat. It is still not the owner playing: frames are sampled, and nobody felt the controls.
- "looked at": you opened the picture and say what is in it, including what is wrong.
- "measured": `alive` and `hear` numbers. Their warning levels were chosen here, not measured from nature. They find machines, not beauty.
- An agent cannot hear. `hear` measures and draws sound. Only the owner can say how it sounds.
