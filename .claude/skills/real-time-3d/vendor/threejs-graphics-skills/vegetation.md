> Source: https://github.com/scottstts/Threejs-Awesome-Graphics-Agent-Skills — `skills/threejs-procedural-vegetation/SKILL.md` — licence MIT, copyright as in `LICENCE.txt` beside this file.
> Adapted for Uncivilized on 2026-12-21. The code here is three.js / GLSL shown as a description of a technique: port it to C++ and HLSL (Direct3D 11). Nothing here runs in this repository.
> Removed in adapting: the YAML front matter; a paragraph telling the agent to study and copy the source's examples and not skip them; seven "Read ..." instructions pointing at reference and example files that were not vendored; five mentions of leaf cards or sprites (rule A7).

# Procedural Vegetation

Represent a plant as a growth hierarchy plus rendering adaptations. Do not model it as randomly scattered cylinders.

[Removed: a paragraph instructing the agent to study, reference or copy the source repository's examples and assets and not to skip them. Those examples were not vendored and were not vetted.]

## Build sequence

1. Define a per-level species table: length, radius, taper, child count, emergence range, angle, twist, gnarliness, sections, radial segments.
2. Grow branches iteratively from a queue so recursion depth and budgets remain inspectable.
3. Emit each branch as oriented rings with an intentional UV seam.
4. Update section orientation from:
   - inherited direction;
   - stochastic curvature;
   - tropism or external force;
   - optional attraction constraints.
5. Spawn children with stratified longitudinal slots and independently permuted angular slots.
6. Generate leaves only after branch topology is stable.
7. [Removed: flat cards / cut-outs are forbidden in Uncivilized (rule A7). Use solid geometry at every distance; reduce triangle count, not dimensionality.]
8. Choose wind scope explicitly. Leaf-root deformation, branch hierarchy deformation, and whole-tree sway are separate systems.

[Removed: instruction to read `references/structured-ash-growth-system.md` — not vendored, not vetted, do not fetch. The source describes it as holding the ash tree's "preset, continuation, child-placement, leaf, material, wind, and composition contracts".]

Read [references/botanical-archetypes-lod-and-wind.md](references/botanical-archetypes-lod-and-wind.md) for the universal species archetype table (broadleaf, flowering, conifer, pine, cypress, palm, shrub, topiary, grass, crops), pipe-model rooting and build-time solid clearance against buildings, banned stand-ins, area-conserving structural LOD, and physical wind/shadow rules.

[Note: that file is vendored beside this one as `vegetation--botanical-archetypes.md`.]

[Removed: instruction to read `examples/structured-ash-growth/tree-system.js` and `examples/structured-ash-growth/ash-preset.js` — not vendored, not vetted, do not fetch. The source describes them as "a contract-accurate implementation and its diagnostic attributes".]

[Removed: instruction to read `examples/stylized-meadow-grass/grass-system.js` — not vendored, not vetted, do not fetch. The source describes it as covering: "authored blade-cluster geometry with a procedural fallback, image-driven path masking, per-instance origin/facing attributes, circular-arc rooted wind, gust fronts, tip flutter, color clumps, macro variation, translucency, and rim diagnostics".]

[Removed: instruction to read `examples/gpu-computed-grass/gpu-grass-system.js` — not vendored, not vetted, do not fetch. The source describes it as covering: "MRT blade-parameter generation, deterministic terrain-conforming placement, Voronoi clumps, Bezier blade folding, wind-facing yaw, distance LOD/culling, normal/color fading, translucency, and field diagnostics".]

[Removed: instruction to read `references/gpu-culled-flower-field.md` — not vendored, not vetted, do not fetch. The source describes it as holding "the exact virtual-address, ecology, hierarchical-compaction, indirect-draw, distance-tier, atlas, wind, contact, resource, and diagnostic contracts".]

[Removed: instruction to read `examples/gpu-culled-flower-field/gpu-culled-flower-field.js` and `examples/gpu-culled-flower-field/source/gpu-culled-flower-field.ts` (raw WebGPU) — not vendored, not vetted, do not fetch. The source describes them as covering: "zero-record integer candidate reconstruction, 32 by 32 tile culling, three visible-ID streams, indirect near/middle/far draws, curved textured petals, identity-preserving horizon heads, and rooted moving-contact response".]

[Removed: instruction to read `examples/procedural-surface-ivy/ivy-effect.js` and `examples/procedural-surface-ivy/source/ivy.ts` — not vendored, not vetted, do not fetch. The source describes them as covering: "seeded spline-following stems, repeated mesh reprojection, tangent-plane creep and droop, parallel-transport tube rings, growth reveal, instanced leaves and umbels, and rigid petiole-hinge wind".]

## Visual failure conditions

- branches form visible helices;
- dense grass ignores terrain height or clump-level variation;
- every child emerges at the same relative height;
- bark texture scale changes with branch radius;
- [Removed: flat cards / cut-outs are forbidden in Uncivilized (rule A7). Use solid geometry at every distance; reduce triangle count, not dimensionality.]
- leaf wind moves [Removed: flat cards / cut-outs are forbidden in Uncivilized (rule A7). Use solid geometry at every distance; reduce triangle count, not dimensionality.] roots instead of remaining anchored;
- branch wind is claimed to match a reference whose branches are static;
- different seeds change species identity rather than controlled variation;
- geometry cost grows without a per-level budget;
- surface-following stems are offset from the host or flip normals across seams;
- ivy branches ignore the tangent plane while attached;
- leaf wind rotates around the [Removed: flat cards / cut-outs are forbidden in Uncivilized (rule A7). Use solid geometry at every distance; reduce triangle count, not dimensionality.] center instead of the petiole.
- a million-flower field allocates CPU transforms or per-candidate records;
- [Removed: flat cards / cut-outs are forbidden in Uncivilized (rule A7). Use solid geometry at every distance; reduce triangle count, not dimensionality.]
- compaction and direct rendering reconstruct different roots or acceptance;
- flower heads stay world-up after their stems bend.

## Routing boundary

Use `$threejs-procedural-geometry` for generic branch-ring emission and scene-wide `auditGroupClearance` (`['plant', 'solid']`) checks. Use `$threejs-terrain-and-landscapes` for multi-kilometre forest/horizon terrain layers. This skill owns species tables, botanical archetypes, vine and branch topology, surface-following growth, rooting, area-conserving LOD, foliage, grass fields, and physical wind.
