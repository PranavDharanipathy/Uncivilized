// Bodies that can be hurt: which part, how, and what that takes away. Shared by the monkey and every other animal.
#pragma once
#include "core.h"

enum class Part { Head, Torso, ForeL, ForeR, HindL, HindR, N };   // a bird's wings are its forelimbs; same order as LIMBS from ForeL on
enum class Hurt { Bite, Claw, Peck, Fall, Crush };                // deep and dirty; long and open; small; broken bones; bruises
const char* partName(Part p); const char* hurtName(Hurt h);
struct Wound { Part part; Hurt kind; double size, bleed, age = 0, dirt = 0; bool septic = false; };   // bleed: ml per second now

// Illness, each 0 (none) to 1 (as bad as it gets)
struct Illness { double infection = 0, parasites = 0, malaria = 0, chill = 0; double worst() const { return std::max({infection, parasites, malaria, chill}); } };

struct Vitals {
  // blood: fraction left; use: how well each part still works
  double mass = 7, blood = 1, use[(int)Part::N]{1, 1, 1, 1, 1, 1}; bool lost[(int)Part::N]{}; std::vector<Wound> wounds; Illness ill; double clotting = 0;
  double volume() const { return mass * 54; }                      // ml
  double legs(bool biped) const;                                   // fraction of running speed left
  double bleeding() const { double b = 0; for (auto& w : wounds) b += w.bleed; return b; }
};
double giveWound(Vitals& v, Part p, Hurt kind, double force);      // force 0..1; returns health to take off (0..100 scale)
double updateVitals(Vitals& v, double dt, double nourished);       // healing, clotting, infection; returns blood lost in ml
double fallHarm(double speed, double mass);                        // force of a landing for giveWound: heavier animals are hurt by slower falls
