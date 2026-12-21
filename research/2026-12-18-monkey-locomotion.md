# How realistic are the monkey's mass, jump, swing and coconuts?

## Question
Do the game's main movement and food constants match published measurements?

## What it decides
Which entries in `physics/ledger.json` may be called "measured" and which must be called "tuned" or "unsourced".

## Method
Four web searches (brachiation, macaque body parameters, coconut properties, primate take-off speed), then six pages opened and read. Anything seen only in a
search summary is graded C. A measured macaque take-off speed or a published coconut drop height would have changed the labels below.

## Claims
| ID | Claim | Sources | Confidence |
| --- | --- | --- | --- |
| C1 | Adult rhesus macaques average 7.7 kg (male) and 5.3 kg (female), so a 7 kg monkey is realistic | rhesus-wiki | medium |
| C2 | The highest measured take-off speed found was 3.66 m/s, in a tree shrew; the game uses 4.7 to 5.2 m/s | linnean-jump | medium |
| C3 | Brachiation research compares animals with the ideal pendulum T = 2 pi sqrt(L/g), so that is a fair yardstick for the swing | young-2023 | high |
| C4 | Real brachiators recover only part of their swing energy (humans about 30%, gibbons 40 to 80% as cited) | young-2023 | high |
| C5 | Dehusked coconuts are about as dense as water (998 kg/m3); whole nuts are lighter because of the husk | coconut-isae | low |

## Disagreements
Humans swing with a much shorter period (1.23 s) than an ideal pendulum of their length (2.21 s). The game's free swing follows the ideal pendulum to within
0.4%, so it is cleaner than real animals, which bend their limbs and steer.

## Gaps
No macaque take-off speed, walking speed, galloping speed or whole-body inertia was found. No drop height or impact speed for breaking a husked coconut was
found. The Journal of Natural Fibers coconut paper was not opened. Only part of the brachiation paper was read in full.

## Conclusion
Body mass is realistic. The free swing is a correct pendulum, though tidier than a living animal. Jumps are deliberately stronger than anything measured here, and
coconut breaking speeds are game design, not science. None of the latter should be described as realistic.

## What changed
`physics/ledger.json` labels the jump, leap and coconut thresholds "tuned" with reasons, and lists seven constants as "unsourced".
