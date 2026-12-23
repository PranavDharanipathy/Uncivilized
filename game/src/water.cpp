#include "water.h"
#include "climate.h"
#include "heat.h"
#include "land.h"
Waters WATERS;

double waveOmega(double k, double depth, double tC) { const double kh = k * depth;
  return sqrt((9.81 * k + waterTension(tC) / waterDensity(tC) * k * k * k) * (kh > 20 ? 1 : tanh(kh))); }
double windSea(double U, double fetch, double* period) {   // Sverdrup, Munk and Bretschneider
  U = std::max(U, 0.3); const double x = 9.81 * fetch / (U * U); if (period) *period = 7.54 * U / 9.81 * tanh(0.077 * pow(x, 0.25));
    return U * U / 9.81 * 0.283 * tanh(0.0125 * pow(x, 0.42)); }
static double jonswap(double w, double U, double fetch) {   // m2 s: how the height is shared out among the wavelengths while the wind still raises them
  const double x = 9.81 * fetch / (U * U), top = TAU * 3.5 * 9.81 / U * pow(x, -0.33), al = 0.076 * pow(x, -0.22), s = w <= top ? 0.07 : 0.09;
  return al * sq(9.81) / pow(w, 5) * exp(-1.25 * pow(top / w, 4)) * pow(3.3, exp(-sq(w - top) / (2 * sq(s * top)))); }

static void lay() {   // choose the waves once: sizes spread evenly, directions all round the compass, each pair of whole numbers used once so that the square closes on itself
  for (int i = 0; i < SWELL; i++) { SeaWave& q = WATERS.swell[i]; q.k = TAU / (62 * pow(14.0 / 62, i / (SWELL - 1.0))); const double a = i * 2.39996 + 0.4; q.kx = q.k * cos(a);
    q.kz = q.k * sin(a); }
  auto fit = [](SeaWave* set, int count, double tile, double longest, double shortest) { for (int i = 0; i < count; i++) {
    const double r = tile / (longest * pow(shortest / longest, i / (count - 1.0))), a = i * 2.39996 + 1; int m = (int)lround(r * cos(a)), n = (int)lround(r * sin(a));
    for (int j = 0; j < i; j++) if ((set[j].m == m && set[j].n == n) || (set[j].m == -m && set[j].n == -n) || (!m && !n)) { m++; j = -1; }
    SeaWave& q = set[i]; q.m = m; q.n = n; q.kx = TAU * m / tile; q.kz = TAU * n / tile; q.k = hypot(q.kx, q.kz); } };
  fit(WATERS.chop, CHOP, CHOP_M, 11, 0.9); fit(WATERS.fine, FINE, FINE_M, 0.85, 0.05);
  for (int i = 0; i < SWELL + CHOP + FINE; i++) { SeaWave& q = i < SWELL ? WATERS.swell[i] : i < SWELL + CHOP ? WATERS.chop[i - SWELL] : WATERS.fine[i - SWELL - CHOP];
    q.w = waveOmega(q.k, 1e3); }
}
static void aim(double U, double wx, double wz) {   // the height each wave should have in this wind
  Waters& W = WATERS; W.height = windSea(FAULT == Fault::StaleWaves ? 4 : U, W.fetch, &W.period); const double u = std::max(U, 0.8), blow = smooth(0.8, 2.5, U);
  double all = 0; for (int i = 0; i < 90; i++) { const double w = 0.8 * pow(48 / 0.8, i / 89.0); all += jonswap(w, u, W.fetch) * w * log(60.0) / 89; }
  const double scale = sq(W.height) / 16 / std::max(all, 1e-12);
  auto share = [&](SeaWave* set, int n, double longest, double shortest, double much, double floor_) {   // this set carries the part of the energy that belongs to its sizes
    double raw = 0, have = 0; const double w0 = sqrt(9.81 * TAU / longest), w1 = sqrt(9.81 * TAU / shortest);
    for (int i = 0; i < 24; i++) { const double w = w0 * pow(w1 / w0, (i + 0.5) / 24); have += jonswap(w, u, W.fetch) * w * log(w1 / w0) / 24; }
    for (int i = 0; i < n; i++) { SeaWave& q = set[i]; const double c = (q.kx * wx + q.kz * wz) / q.k; if (fabs(c) > 0.02) q.way = c > 0 ? 1 : -1;
      const double w = sqrt(9.81 * q.k); q.want = jonswap(w, u, W.fetch) * w * (0.06 + c * c); raw += q.want; }
    if (floor_ > 0 && raw > 1e-15) { double s2 = 0; for (int i = 0; i < n; i++) s2 += set[i].want / raw * have * scale * much * sq(set[i].k);
      if (s2 < floor_) much *= floor_ / std::max(s2, 1e-12); }
    for (int i = 0; i < n; i++) set[i].want = raw > 1e-15 ? sqrt(2 * set[i].want / raw * have * scale * much) : 0; };
  // tuned: the tail of the spectrum is a little too steep for the glitter that is seen
  share(W.chop, CHOP, 13, 0.85, 1, 0); share(W.fine, FINE, 0.85, 0.05, 0.25 * blow, sq(0.012));
  // the long waves come from storms far out at sea, whatever the wind is here: half a metre high, from the open side (tuned)
  double raw = 0; for (SeaWave& q : W.swell) { const double c = (q.kx * -0.55 + q.kz * -0.83) / q.k; q.way = c > 0 ? 1 : -1;
    q.want = (0.03 + sq(c)) * exp(-sq(log(q.k * 38 / TAU)) / 0.3); raw += q.want; }
  W.swellH = W.salt ? 0.42 + 0.25 * W.height : 0; for (SeaWave& q : W.swell) q.want = sqrt(2 * q.want / raw * sq(W.swellH) / 16);
}
void updateWater(double dt, const V& at) {
  static bool laid = false; Waters& W = WATERS; if (!laid) { lay(); laid = true; } static double look = 0; static int which = -2; bool jump = !W.live; W.live = true;
  static double clock = 0; if (gameTime < clock) { jump = true; look = 0; } clock = gameTime;   // a new game, or a replay from the start
  if ((look -= dt) <= 0) {   // which water is near: the sea (-1), a lake of the mainland, or one of the island's small ones (SMALL)
    constexpr int SMALL = 1000; look = 0.5; int best = -2;
    for (double d : {0.0, 12.0, 30.0, 70.0, 140.0}) { for (int k = 0; k < (d > 0 ? 8 : 1) && best < -1;
      k++) { const double a = k * TAU / 8 + d, x = at.x + cos(a) * d, z = at.z + sin(a) * d;
      const Water w = waterInfo(x, z); if (w.y < -1e8 || w.kind == K::River || w.y < H(x, z)) continue; const int l = lakeAt(x, z);
      best = w.kind == K::Ocean ? -1 : l >= 0 && fabs(LAKES[l].y - w.y) < 0.01 ? l : SMALL; } if (best > -2) break; }
    if (best > -2 && best != which) { which = best; jump = true; W.salt = best < 0; W.fetch = best < 0 ? 8000 : best == SMALL ? 40 : sqrt(std::max(100.0, LAKES[best].area)) * 1.3;
      }
  }
  const double wx = WX.windX, wz = WX.windZ, U = hypot(wx, wz) * windScale, l = std::max(1e-6, hypot(wx, wz)); W.wind = U; static double due = 0;
  if ((due -= dt) <= 0 || jump) { due = 0.25; aim(U, wx / l, wz / l); }
  const double ease = jump ? 1 : std::min(1.0, dt / 12); W.varChop = W.varFine = 0;   // tuned: hours of growing sea pass in seconds
  auto go = [&](SeaWave* set, int n, double& var) { for (int i = 0; i < n; i++) { SeaWave& q = set[i]; q.a += (q.want - q.a) * ease; var += sq(q.a * q.k) / 2; } };
  double none = 0; W.jumped = jump; go(W.swell, SWELL, none); go(W.chop, CHOP, W.varChop); go(W.fine, FINE, W.varFine);
}
static void phases() {   // where in its swing each wave is now; worked out afresh whenever the clock has moved
  Waters& W = WATERS; static double clock = -1; if (clock == gameTime) return; clock = gameTime; const double t = clock * (FAULT == Fault::FastWaves ? 1.5 : 1);
  for (SeaWave& q : W.swell) q.at = fmod(q.way * q.w * t, TAU); for (SeaWave& q : W.chop) q.at = fmod(q.way * q.w * t, TAU);
    for (SeaWave& q : W.fine) q.at = fmod(q.way * q.w * t, TAU);
}
// Banks and forest keep the wind off the water behind them, so there it lies smooth and mirrors the trees while the open lake is ruffled. A few places are worked out each
// frame. The square repeats, so each cell stands for the nearest place that falls on it.
bool lullMap(const V& at, float* out) {
  static int next = 0; constexpr double M = LULL_M / LULL; bool any = false;
  for (int k = 0; k < 12; k++) { const int i = next % LULL, j = next / LULL; next = (next + 1) % (LULL * LULL); const double x = (i + 0.5) * M, z = (j + 0.5) * M;
    const double wx = x + LULL_M * floor((at.x - x) / LULL_M + 0.5), wz = z + LULL_M * floor((at.z - z) / LULL_M + 0.5); const Water w = waterInfo(wx, wz);
    float& cell = out[j * LULL + i]; if (w.y > -1e8 && w.y > H(wx, wz) - 1) { cell = (float)std::min(1.0, shelterAt({wx, w.y + 2, wz}) / 0.8); any = true; } else cell = 0.3f; }
  return any;
}
int waterCard(const float*& data) {
  static float f[(4 + 8 + 8 + 8 + CHOP + FINE) * 4]; float* p = f; const Waters& W = WATERS; auto put = [&](double a, double b, double c, double d) { *p++ = (float)a;
    *p++ = (float)b; *p++ = (float)c;
    *p++ = (float)d; }; phases(); const double l = std::max(1e-6, hypot(WX.windX, WX.windZ));
  put(hypot(W.height, W.swellH), W.height, waveShare(K::Lake), W.salt ? 1 : 0); put(W.varChop, W.varFine, W.wind, 0); put(WX.windX / l, WX.windZ / l, 0, 0); put(0, 0, 0, 0);
  for (auto& q : W.swell) put(q.kx, q.kz, q.a, q.at); for (auto& q : W.swell) put(q.k, q.w, q.way, 0); gustWaves(p); p += 32;
  for (auto& q : W.chop) put(q.m, q.n, q.a, q.at); for (auto& q : W.fine) put(q.m, q.n, q.a, q.at); data = f; return (int)(p - f);
}
double waveShare(K kind) { return kind == K::Ocean ? 1 : kind == K::Lake || kind == K::Pond ? WATERS.salt ? 0.12 : 1 : 0; }
void wavesAt(K kind, double x, double z, double depth, double below, WaveAt& o, bool small_) {
  o = WaveAt{}; const Waters& W = WATERS; const double share = waveShare(kind); if (!W.live || share <= 0 || depth <= 0) return; below = std::max(0.0, below);
  // no wave stands higher than its share of the depth
  const double hs = hypot(W.height, W.swellH) * share, lim = share / sqrt(1 + sq(hs / (BREAK_H * depth)));
  phases(); if (small_) for (const SeaWave& q : W.chop) { const double a = q.a * lim, ph = q.kx * x + q.kz * z - q.at, c = cos(ph), s = sin(ph), e = a * q.w * exp(-q.k * below);
    o.y += a * c; o.sx -= a * q.kx * s;
    o.sz -= a * q.kz * s; o.vx += e * c * q.kx / q.k * q.way; o.vz += e * c * q.kz / q.k * q.way; o.vy += e * s * q.way; }
  if (kind != K::Ocean) return; double sum = 1e-9; for (const SeaWave& q : W.swell) sum += q.a;
  for (const SeaWave& q : W.swell) {   // over a rising bed the wave keeps its period, so it slows, its crests close up and swing round to face the shore, and it steepens
    const double kd = q.k * depth, turn = kd < 1 ? sq(1 - sqrt(kd)) * 8 : 0, up = std::min(1.5, pow(tanh(kd), -0.25)), a = q.a * lim * up,
      ph = q.kx * x + q.kz * z - q.at + q.way * turn, c = cos(ph),
      s = sin(ph), peak = 0.5 * a * q.k / std::max(0.35, tanh(kd)), e = a * q.w * exp(-q.k * below) / std::max(0.35, tanh(kd));
    o.y += a * (c + peak * cos(2 * ph)); o.sx -= a * q.kx * (s + 2 * peak * sin(2 * ph)); o.sz -= a * q.kz * (s + 2 * peak * sin(2 * ph));
    o.vx += e * c * q.kx / q.k * q.way; o.vz += e * c * q.kz / q.k * q.way; o.vy += a * q.w * exp(-q.k * below) * s * q.way;
    // where it breaks, the crest itself falls forward at the speed of the wave: that is what knocks a body over
    if (const double broken = smooth(0.6, 1, hs / (BREAK_H * depth));
      broken > 0 && c > 0) { const double hit = broken * 0.6 * sqrt(9.81 * depth) * pow(c, 6) * q.a / sum * exp(-2 * below); o.vx += hit * q.kx / q.k * q.way;
      o.vz += hit * q.kz / q.k * q.way; } }
}

// standing() in shaders.hlsl is this same sum: change the two together. The lengths nearest the one that can stand here share it, four ways each.
void standing(double x, double z, double u, double v, double depth, WaveAt& o) {
  const double U = hypot(u, v), d = std::max(depth, 0.1), up = smooth(0.35, 0.9, U / sqrt(9.81 * d)); if (up <= 0 || depth <= 0.05) return;
  // a: tuned, below breaking
  const double L = clamp(TAU * U * U / 9.81, 0.8, 17.1), at = log(L / 0.8) / 0.43825, a = std::min(0.03 * L, 0.15 * d) * up; const double n0 = floor(at);
  for (int j = -1; j < 3; j++) { const double n = n0 + j, w = 0.53 * exp(-0.9 * sq(n - at)), k = TAU / (0.8 * exp(0.43825 * n)); for (int m = 0; m < 4; m++) {
    const double an = n * 1.1 + m * 0.785398, qx = cos(an), qz = sin(an), c = sq((qx * u + qz * v) / U), b = a * w * c * c, ph = (qx * x + qz * z) * k + n * 2.3 + m * 1.9;
    o.y += b * cos(ph); o.sx -= b * k * qx * sin(ph); o.sz -= b * k * qz * sin(ph); } }
}
double riverSpeed(double depth, double w, double slope, double d) {
  const double wide = 2 * w, mean = depth * 0.67, R = wide * mean / (wide + 2 * mean), side = 1 - 0.65 * sq(clamp(d / w, 0, 1.2));
  if (FAULT == Fault::FlatRivers) return clamp(0.7 + slope * 28, 0.4, 4.5) * std::max(0.05, side);
  constexpr double ROUGH = 0.045, STONY = 0.07;   // Manning's n of a natural stream with some stones and weeds, and of a steep one that tumbles between cobbles and boulders
  const double n = lerp(ROUGH, STONY, smooth(0.01, 0.08, slope)), V = pow(R, 2.0 / 3) * sqrt(std::max(slope, 0.0001)) / n;
  // A steep stream spends its fall in steps and jumps, so it hardly outruns its own waves, sqrt(g depth) (tuned). 1.25: the middle runs faster than the mean.
  return clamp(V, 0.12, 0.9 * sqrt(9.81 * mean)) * 1.25 * std::max(0.05, side);
}
