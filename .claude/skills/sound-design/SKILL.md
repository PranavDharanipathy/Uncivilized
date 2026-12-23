---
name: sound-design
description: Design, synthesise and check sound for Uncivilized - footsteps, impacts, wind, leaves, water, rain, birds, insects, animals, the body, ambience and space - from how each sound is physically made, and measure the result with the repository's listening tool. Use before adding or changing any sound or the mixer, and whenever sound is called fake, looping, flat, synthetic or "AI slop".
---

# Sound design

Every sound in the game is made by the game (`game/src/audio.cpp`, 48 kHz); there are no recordings. That is a strength: a made sound can answer to the exact
speed, weight, material and distance of what caused it, and never be the same twice. It is also the risk: a made sound built from the *idea* of a sound
(a beep for a bird, hiss for wind) is heard as a machine in under a second.

**Rule: synthesise the cause, not the sound.** Ask what is physically vibrating, what set it off, and what lies between it and the ear. Model those three, and the
sound follows, with its variation for free.

## An agent cannot hear
`npm run hear` measures sound and draws it. It finds what makes sound mechanical. It cannot say that something sounds good, and neither can you.
Report sound as **measured** and **looked at** (the spectrogram), never as heard, and ask the owner to listen. Nobody has yet confirmed how this game sounds.

| To... | Run |
| --- | --- |
| measure a `.wav` | `npm run hear -- <file.wav>` |
| measure one effect on its own | `npm run hear -- --effect "<name> [strength] [material]"` |
| measure a place | `npm run hear -- --scene "<lab commands; ...>" --seconds 8 --name <n>` |
| hear what a player hears while playing | every `npm run human` turn writes the turn's sound and its notes |

Open the spectrogram picture it writes. Time runs left to right, pitch bottom to top.

## The tells, as the tool reports them
| Note from `hear` | What it means | What real sound does |
| --- | --- | --- |
| repeats itself every N s | a loop | never comes round again |
| both ears hear the same thing | no space | two ears apart never get the same wave |
| N% is one bare tone at a time | a beep | has overtones, noise, and a pitch that moves |
| the high end throbs at exactly N Hz | one tremolo | a crowd of callers, each at its own rate, drifting |
| events come evenly spaced | a metronome | steps, drips and calls are irregular in time and in strength |
| the level moves only N dB | a drone | swells and fades with the wind and with distance |

The warning levels were chosen here, not measured from nature. Passing them means "not obviously a machine", not "real". Compare with a recording's
figures when a source gives them.

First measurements of this game (2026-12-21): ambience repeats every 2 s and is the same in both ears with almost nothing above the low mids; footsteps
are evenly spaced; birds are bare tones; the insect layer throbs at one rate. Those are the first things to fix.

## How sounds are made
Figures are reminders of what to look up. **Take values from a source into the research note before they go in the game.**

**Things that are struck** (footfalls, a hand on bark, a branch breaking, fruit landing)
- A struck object rings at its own set of frequencies, each dying at its own rate: that set is what tells wood from stone from hollow from solid. Wood dies
  fast, with few clear tones; stone is brighter and shorter still; a hollow trunk has low tones that last.
- The blow shapes it: a harder or faster hit is shorter and so brighter as well as louder. Loudness alone is a volume knob; brightness with force is a hit.
- Where it is hit changes which tones sound. Vary the place a little every time.
- A step is several events: heel, then ball, with weight; and what the ground does: litter crackles (many tiny breaks, more with weight), mud sucks, water
  slaps and drips, bark scrapes. The limb that lands and how hard come from the simulation. Use them.

**Things that rub and scrape** (climbing, sliding, dragging): stick and slip, a rough train of tiny impacts whose rate follows speed and whose strength follows pressure.

**Air**
- Wind itself is nearly silent. What is heard is what it meets: leaves (a great many tiny impacts, brighter for small dry leaves, duller for big wet ones),
  branches and edges (a soft tone whose pitch rises with wind speed and falls with thickness), the ear itself.
- It comes in gusts that swell over seconds, and a gust reaches the far trees later than the near ones. Drive it from the same wind that moves the trees.

**Water**
- The sound of water is mostly bubbles. Each rings at a pitch set by its size (a millimetre across is a few kilohertz; bigger is lower) and dies in milliseconds.
  A stream is a crowd of them, of many sizes, at a rate set by how broken the flow is. Filtered noise is why game water sounds like static.
- A splash is the slap of entry, then the cavity closing (a low thump with a big bubble), then drops falling back.
- Rain is single drops on particular things: a tick on a leaf, a plop with a bubble on water, a thud on soil. Heavier rain is more drops and bigger ones, and
  under a canopy it is big slow drips that carry on after the rain stops.
- Under water the world is muffled, close and loud in the low end.

**Animals**
- A call is made by a body. It has a source that buzzes or whistles and a throat that shapes it, so it has overtones, a pitch that glides, a start and an end.
- Birds sing phrases built from a few syllables, with gaps, answers and silence; each species has its own pitch range, rhythm and time of day. Find the real
  species for the place and build its song from a description or a published spectrogram.
- Insects make pulse trains by rubbing or clicking; rate follows temperature; a chorus is hundreds of them, each at its own rate, drifting in and out of step,
  swelling at dusk.
- Big animals are mostly heard as movement: breath, weight on litter, a branch giving.

**Space**
- Level falls by half for each doubling of distance, and high pitches fall faster than low over distance and through leaves, so far sounds are dull as well as quiet.
- A forest scatters sound: a short, dense, bright tail with no clear echo. Open ground has almost none. A cave rings.
- Direction comes from the difference between the ears in time and in level. The ears are a monkey's: closer together than a person's. Source the head width.
- A sound behind a trunk is duller, not just quieter.
- Ambience is many sources in particular places, near and far, not a bed. If it must be a bed, the two ears get different, unrelated signals.

## Never the same twice
- No loops. Long sounds are made continuously from events drawn at random, or from several layers whose lengths share no common multiple.
- Every event varies in strength, pitch, brightness, place and timing, by an amount that fits its cause.
- Randomness for sound comes from the audio's own dice, so listening never changes the game (`lab: drawing, looking and listening change nothing in the game`).

## Mixing
- Keep real ratios where the ear can take them: a footstep is far quieter than a branch breaking. Then compress gently at the end, once.
- Leave headroom; `hear` reports clipping. Loud is not good.
- Silence is part of it. A forest has quiet minutes, and after an alarm call it goes quiet.

## Cost
- The audio thread does not allocate, lock or wait. Voices come from a fixed pool; when it is full the quietest gives way.
- Far and masked sounds are dropped or merged before they are synthesised, not after.

## Before you say it is done
- `hear` run on the effect alone and in a place; the notes and the spectrogram looked at; what changed in the figures written in the report.
- A test for anything the simulation drives (a harder landing is louder *and* brighter; rain rate changes drop rate).
- Stated plainly: measured, not heard. The owner listens.

## Outside reading
No sound skill from GitHub is vendored here. The one collection that looked useful, `shortwavlabs/agent-skills` (https://github.com/shortwavlabs/agent-skills,
DSP skills), carries no licence, so nothing was copied from it. Read it there if it helps; whether to ask its author for a licence is the owner's call.
