> Source: https://github.com/scottstts/Threejs-Awesome-Graphics-Agent-Skills — `skills/threejs-water-optics/SKILL.md` — licence MIT, copyright as in `LICENCE.txt` beside this file.
> Adapted for Uncivilized on 2026-12-21. The code here is three.js / GLSL shown as a description of a technique: port it to C++ and HLSL (Direct3D 11). Nothing here runs in this repository.
> Removed in adapting: the YAML front matter; a paragraph telling the agent to study and copy the source's examples and not skip them; six "Read ..." instructions pointing at reference and example files that were not vendored.

# Water Optics

Treat water as geometry motion, surface orientation, and a participating optical layer. A blue transparent material is not a water system.

[Removed: a paragraph instructing the agent to study, reference or copy the source repository's examples and assets and not to skip them. Those examples were not vendored and were not vetted.]

For large seas with spectral cascades, coastal breakers or camera-medium
crossings, use `$threejs-spectral-ocean`. This skill also owns the air-side
`photoreal-water` shallow-water compositor.

## Analytic surface build order

1. Define wave bands and evaluate displacement.
2. Derive the normal analytically from the same waves.
3. Choose displaced geometry or explicitly normal-only water.
4. Establish scene-color ownership for heuristic refraction.
5. Declare whether absorption uses true depth or a fallback path-length estimate.
6. Blend analytic reflection/refraction through side-aware Fresnel.
7. Derive foam and glints from the shared wave response.
8. Filter unresolved normal bands from derivatives.

[Removed: instruction to read `references/water-surface-system.md` — not vendored, not vetted, do not fetch. The source describes it as covering: "the authored displacement/normal contract, optical hierarchy, side-aware refraction, absorption fallback, and diagnostic channels".]

[Removed: instruction to read `examples/interactive-pool-volume/water-volume-system.js` — not vendored, not vetted, do not fetch. The source describes it as covering: "bounded RGBA height/velocity/normal simulation, local drops, moving-sphere displacement suitable for draggable objects, differential-area caustics, and in-shader pool/water/sphere ray tracing against the pool bounds and sphere".]

[Removed: instruction to read `examples/photoreal-water/photoreal-water.js` and `references/photoreal-water.md` — not vendored, not vetted, do not fetch. The source describes the first as covering "gravity-capillary FFT waves, touch ripples, RGB caustics, refracted pebble-bed radiance and aperture diffraction glare" and the second as "its pass, coordinate, filtering, integration and diagnostic contracts".]

[Removed: instruction to read `examples/luminescent-water/luminescent-water.js` and `references/luminescent-water.md` — not vendored, not vetted, do not fetch. The source describes the first as covering "staggered shallow-water flow, advected luminous excitation and foam, RGB caustics, wet terrain receivers and coupled river optics" and the second as "its grid, texture, pass ordering, integration, camera-clearance and diagnostic contracts".]

## Failure conditions

- normal texture motion does not agree with displaced crests;
- heuristic refraction can sample foreground objects but the limitation is undisclosed;
- fallback path length is presented as reconstructed scene thickness;
- bounded pool caustics are a decorative projection detached from simulated
  height normals;
- micro-waves alias into sparkling noise;
- foam is a scrolling texture unrelated to the shared crest metric;
- Fresnel is replaced by constant opacity;
- reflection, refraction, and transparency are all added without energy control;
- screen-space refraction smears into vertical border stripes because it lacks a `15–20%` guard band and pixel-position fallback;
- bed caustics appear inside shadows or use an unshadowed scrolling texture instead of surface-curvature / refracted-ray density;
- glowing/luminous water fails to illuminate surrounding rocks and walls (`$threejs-lighting-and-gi`).

## Routing boundary

Use `$threejs-procedural-materials` and `luminescent-jellyfish` for submerged
animal tissue and appendage optics; `luminescent-water` here owns river flow.

Use `$threejs-spectral-ocean` for large spectral cascades, Jacobian breaking,
persistent ocean foam and camera-medium crossings. The `photoreal-water`
example uses an FFT patch for shallow-water optics viewed from air; it does
not implement underwater viewing. The analytic screen-refraction recipe also
assumes an air-side camera above a bounded volume. Use
`$threejs-precipitation-surfaces` for rain-driven puddle wetness, ripple masks,
and weather-coupled splashes on ground surfaces. This skill owns authored
analytic waves, bounded heightfield simulation, ray-traced pool-volume optics,
and bounded-water optics.
