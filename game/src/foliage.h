// Solid plant geometry. Nothing that grows on the island is a flat picture: every leaf and blade has thickness.
#pragma once
#include "gfx.h"

// detail 0 is for close up, 1 for far away
Geo leafCluster(int detail);    // about one unit across, for the edge of a canopy
enum class LeafKind { Broad, Glossy, Feathery, Lobed, Needle };   // same order as Lf in forest.h
Geo leafPuff(LeafKind k, int detail);   // a ball of leaves on twigs, radius 1; detail 0 near to 3 far
Geo litterPatch(int detail, int kind);   // loose dead leaves and twigs on a square metre of forest floor; detail 1 keeps only the larger leaves
Geo farSpray();                 // the same ball from very far off: a few broad sprays round nothing
Geo twigBall(int detail);       // the bare twigs of the same ball in winter
Geo flowerPlant();              // one unit tall: a stem with leaves and one open flower; the petals take the instance colour
Geo herbPlant(int kind);        // the medicinal plants, each with its own look, about 0.5 m tall
Geo reedClump(); Geo vineWrap(); Geo stickShape();
constexpr int GRASSES = 6;        // growth forms of grass and sedge: turf, bunch grass, forest-floor grass, wiry tussock, sedge tussock, cane
Geo grassPlant(int kind, int detail);   // one plant of a growth form, in metres, rooted at y = 0; detail 1 and 2 are its first blades, drawn wider
Geo fernFrond();                // one unit tall, rooted at y = 0
Geo palmFrond();                // 3 m long along +y, drooping toward -z
Geo bananaLeaf();               // 2.2 m long along +y, drooping toward -z
Geo featherWing(double chord, double span);   // a thin lens lying in the xz plane, centred
Geo slab(double w, double h, double depth, int ws, int hs);   // a plate with real edges, subdivided so that it can ripple

// A lens-shaped solid from `base` along `dir`. `side` gives its width direction; the tip droops by `droop` against `dir` x `side`.
void addLeaf(Geo& g, const V& base, const V& dir, const V& side, double len, double width, double thick, double droop, const Color& c, int rings);
