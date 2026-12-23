// Shapes for small animals: tubes swept along a path, bodies grown from blended balls, and the finished models of the birds.
#pragma once
#include "gfx.h"
#include <functional>
#include <future>
struct Ring { V c; double w, h; };                 // one ring of a tube: its centre, half its width (across) and half its height
Geo sweep(const std::vector<Ring>& path, int around);
struct Ball { V a, b; double ra, rb; };            // a rounded stick, thicker at one end; many of them melt together into a body
using Coat = std::function<Color(const V& p, const V& n)>;
Geo blobMesh(const std::vector<Ball>& balls, double cell, double blend, const Coat& coat, const std::function<double(const V&)>& cut = nullptr);

constexpr double WING_SHUT = -1.31;                 // how far down a closed wing is turned about the shoulder to lie on the flank (radians)
enum BirdKind { Macaw, Toucan, Egret, Gull, Vulture, Robin, Hummingbird, BIRD_KINDS };
// soft = everything feathered, hard = bill, eyes and legs. foot: where the soles are while it stands. Not fine = the same outline from far fewer pieces.
struct BirdModel { Geo soft, hard; V foot; };
BirdModel birdModel(BirdKind k, bool fine);

// All the shapes of twenty kinds of animal would fill 15 MB of the card, and only a few kinds are ever about at a time. So a kind's shape is made when it is first needed, on
// another thread, and let go again when it has not been needed for a while. Until a close-up shape is made the plain one is drawn. The game itself never depends on either.
struct CloseUp {
  enum How { Never, Behind, AtOnce }; static How how; static double reach;
  // how: a driven game makes them at once, so that its pictures are always the same; one that is not drawn needs none
  std::vector<Geo*> to; std::function<std::vector<Geo>()> make; bool made = false;   // to: the shapes that are drawn, empty until then
  // reach: how far off the close shape is used, as a part of the full distance. Low graphics has fewer dots to show it with, and less room on the card
  void want();                                             // one of them is near
  void tend();                                             // once a frame
private: std::future<std::vector<Geo>> job; int idle = 0; void take(std::vector<Geo> all);
};
