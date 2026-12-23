// The surface of lakes and the sea as a sum of real waves, and the speed of rivers.
#pragma once
#include "world.h"

// Waves in two sets. SWELL are long and drawn one by one, so that they can slow, shorten and turn as the bed rises under them. CHOP fit a square of CHOP_M metres exactly, so
// the card can sum them once into a picture and lay it side by side; the body feels the same waves, summed here. FINE are too small to move a body and exist only in the picture.
constexpr int SWELL = 8, CHOP = 32, FINE = 72; constexpr double CHOP_M = 48, FINE_M = 4.2, BREAK_H = 0.78;   // BREAK_H: a wave breaks when it is this share of the depth
// wave numbers, rad/s, amplitude in m, which way along k it runs, its phase
struct SeaWave { double kx = 0, kz = 0, k = 0, w = 0, a = 0, want = 0, way = 1; double at = 0; int m = 0, n = 0; };
struct Waters {
  // height: significant wave height by the wind and the fetch
  SeaWave swell[SWELL], chop[CHOP], fine[FINE]; double height = 0, period = 0, fetch = 200, wind = 0, sea = 1, still = 0;
  // variance of the slopes; live: the world is made, and may move; jumped: other water, or a new game
  double varChop = 0, varFine = 0, swellH = 0; bool salt = true, live = false, jumped = false;
};
extern Waters WATERS;
void updateWater(double dt, const V& at);
constexpr int LULL = 40; constexpr double LULL_M = 240; bool lullMap(const V& at, float* out);   // works on a few cells of the map of sheltered water
int waterCard(const float*& data);   // the waves and the gusts as the card wants them: how many floats
double waveOmega(double k, double depth, double tC = 20);   // rad/s: gravity and surface tension, over a bed
double windSea(double U, double fetch, double* period = nullptr);   // significant height (m) and period (s) of the waves a wind raises over so much water
struct WaveAt { double y = 0, sx = 0, sz = 0, vx = 0, vy = 0, vz = 0; };   // height, slopes, and how the water itself moves there
double waveShare(K kind);                                   // how much of the waves near the player this water carries
void wavesAt(K kind, double x, double z, double depth, double below, WaveAt& o, bool small_);   // below: how deep under the surface; small_: the short waves too
// Manning: a stream runs as fast as its bed's roughness lets it, for its depth and fall. d: from the middle, w: half width. Fastest in the middle.
double riverSpeed(double depth, double w, double slope, double d = 0);
// Waves that stand still over the bed of a fast stream: the ones that run upstream exactly as fast as the water runs down, 2 pi u u / g long.
void standing(double x, double z, double u, double v, double depth, WaveAt& o);
