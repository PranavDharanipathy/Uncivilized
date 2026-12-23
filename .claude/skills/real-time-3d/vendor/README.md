# Vendored technique notes

Reference reading, copied from two open-source skill collections on 2026-12-21 and trimmed for this repository. They describe techniques in three.js and GLSL;
Uncivilized is C++ and HLSL on Direct3D 11, so they are read for the method and ported by hand. Nothing here runs, and nothing here outranks `AGENTS.md`, the
guides in `docs/` or the skill beside this folder: where a note allows something the owner's rules forbid (flat cards, a browser, Python), the rule wins.

Each file starts with its source, its licence and what was removed. Both collections are MIT-licensed; the licence texts are in each folder's `LICENCE.txt`.

| Question | Read |
| --- | --- |
| Is the picture stable when the eye moves? What makes shimmer, pops, stepped updates? | `threejs-graphics-skills/temporal-stability.md` |
| How do I prove a picture is right, not just pleasant? | `threejs-graphics-skills/visual-validation.md`, then `visual-validation--graphics-validation-protocol.md` |
| How do I measure the gap between a picture and a reference, and say which layer owns it? | `threejs-graphics-skills/visual-validation--measured-comparison.md` |
| How do I read a photograph before modelling from it? Which misreadings recur? | `threejs-graphics-skills/reference-reading.md`, `reference-reading--decoding-and-misreadings.md` |
| How is a plant built as a growth hierarchy? Branching, crowns, rooting | `threejs-graphics-skills/vegetation.md` |
| Species archetypes, detail levels that keep leaf area, wind anchored at the root | `threejs-graphics-skills/vegetation--botanical-archetypes.md` |
| Ground, rock and far landforms that hold up at one metre and at the horizon | `threejs-graphics-skills/terrain-and-landscapes.md` |
| Sun, sky fill, bounce and reflections as one light transport | `threejs-graphics-skills/lighting-and-gi.md` |
| Sun-to-sky ratios, why a render looks flat or overcast | `threejs-graphics-skills/lighting-and-gi--sun-sky-and-hdri.md` |
| Sky and haze as one scattering model | `threejs-graphics-skills/atmosphere-aerial-perspective.md`, `minimax-shader-dev/atmospheric-scattering.md` |
| Water as moving geometry plus an optical layer: reflection, refraction, absorption | `threejs-graphics-skills/water-optics.md`, `minimax-shader-dev/water-ocean.md` |
| Shading models: diffuse, specular, Fresnel, energy conservation | `minimax-shader-dev/lighting-model.md` |

## What is not here, and why

- Anything that needs a browser, Python or an alpha cut-out was removed or marked in the file that had it.
- A constant in these notes is somebody's tuned number until a source in `research/sources.json` says otherwise. Do not carry one into `physics/ledger.json` on
  the strength of these files.
- Sound: the `shortwavlabs/agent-skills` collection (https://github.com/shortwavlabs/agent-skills) has DSP skills that looked useful, but it carries no licence,
  so nothing was copied. Whether to ask its author is the owner's call.
