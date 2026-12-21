# Research and analysis

One method for any question: a general topic, this project, or deep research.

## Pick the size
| Size | When | Output |
| --- | --- | --- |
| Lookup | One fact, cheap to be wrong about | Answer with its source |
| Analysis | The answer is in data we have | Answer with the numbers and how they were made |
| Deep research | Several sources, or a decision that is costly to undo | A note in `research/` |

## Method
1. **Write the question and what it decides.** If no decision depends on it, stop.
2. **Say what would change your mind** before looking.
3. **Search wide, then read.** Use different wordings. A search summary only tells you where to look. Open the source.
4. **Look for the opposite.** Search for evidence against the likely answer.
5. **Separate** what a source says, what you infer, and what you assume.
6. **Conclude** with a confidence and what would raise it. "Not found" is a valid result; never fill a gap from memory.

## Grades and confidence
| Grade | Source |
| --- | --- |
| A | Primary: a paper, standard, official documentation or our own measurement, opened and read |
| B | A good secondary source, opened and read |
| C | Seen only in a search summary, or of unknown quality |

`high` needs one A or two independent Bs. `medium` needs a B. Anything else is `low`. `npm run research` enforces this, along with complete sections and known sources.
The tool checks form, not truth: whether a source really says so still needs a reader.

## Analysing data
- State the question, where the data came from, and how much there is.
- Check it first: missing values, duplicates, units, impossible numbers.
- Show a baseline and a spread, not a lone average. Say whether a difference is larger than the noise.
- Correlation is not cause. Name the other explanations.
- Keep the steps in a script so that someone else gets the same answer.

## Analysing this project
`npm run analyze` reports code size, dense lines, dependencies, physics sourcing, test count and stage times. `-- --bench` adds the frame rate, `-- --save` appends to
`analytics/history.jsonl`. Compare like with like: frame rates only on the same PC, as a median
with its range, because a laptop GPU can differ by more than double between runs of the same build. A metric is a question to look into, not a target.

## Files
`npm run research -- new <slug> "<question>"` creates a note from `research/TEMPLATE.md`. Sources are shared in `research/sources.json`.
Never put private information about the owner in a search or a note.
