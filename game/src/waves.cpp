// Water near the player as a real fluid: the shallow-water equations (how high it stands and which way it runs) on a small grid that travels with the player. Bodies,
// strokes, splashes and raindrops push it; it runs round rocks and trunks, up the bank and back down, and pushes back on whatever floats in it.
#include "beasts.h"
#include "water.h"

constexpr int RN = 128, NN = RN * RN; constexpr double RC = 0.125, CALM = 0.35;   // grid, cell (m), damping (1/s)
// A ripple in deep water does not feel the bottom: it runs at about 1 m/s whatever the depth. The equations below make every wave run at sqrt(g x depth), so the layer that
// carries the waves is never thicker than FEEL, for which that is 1 m/s. Where the water is really thinner than this, the equations hold as they stand.
constexpr double FEEL = 0.102;
// high: surface above its level at rest; u, v: speed on the west and north side of each cell beyond what the current does there; deep: depth at rest, less than 0 on land
static float high[NN], u[NN], v[NN], deep[NN], flowX[NN], flowZ[NN], foam[NN], tmp[NN], was[NN], sent[NN * 2]; static uint8_t solid[NN];
static int ox = 1 << 30, oz = 0, wetCells = 0, rocks = 0; static bool asleep = true, shown = false; static double restless = 0;

static bool inside(double x, double z, int& i, int& j, double& a, double& b) { const double fx = x / RC - ox - 0.5, fz = z / RC - oz - 0.5; i = (int)floor(fx); j = (int)floor(fz);
  a = fx - i; b = fz - j; return ox != 1 << 30 && i >= 0 && j >= 0 && i < RN - 1 && j < RN - 1; }
static double mixed(const float* f, int i, int j, double a, double b) { const int k = j * RN + i; return (f[k] * (1 - a) + f[k + 1] * a) * (1 - b) + (f[k + RN] * (1 - a) +
  f[k + RN + 1] * a) * b; }
double rippleAt(double x, double z) { int i, j; double a, b; return !asleep && inside(x, z, i, j, a, b) ? mixed(high, i, j, a, b) : 0; }
bool flowAt(double x, double z, V& out) {   // how the water here moves beyond its steady current; false outside the grid
  int i, j; double a, b; out.set(0, 0, 0); if (asleep || !inside(x, z, i, j, a, b)) return false; out.set(mixed(u, i, j, a, b), 0, mixed(v, i, j, a, b)); return true; }
double foamAt(double x, double z) { int i, j; double a, b; return !asleep && inside(x, z, i, j, a, b) ? mixed(foam, i, j, a, b) : 0; }
double waterStanding() { double s = 0; for (int k = 0; k < NN; k++) if (!solid[k]) s += deep[k] > 0 ? high[k] : std::max(0.f, deep[k] + high[k]); return s * RC * RC; }

void stir(const V& p, double metres, double radius) {   // raise (or with a negative amount, press down) the water here; what is pressed out stands round it in a ring
  if (FAULT == Fault::NoRipple) return; const double fx = p.x / RC - ox - 0.5, fz = p.z / RC - oz - 0.5; const int r = (int)ceil(radius * 2.6 / RC);
  if (ox == 1 << 30 || fx < -r || fz < -r || fx > RN + r || fz > RN + r) return; double sum = 0, ring = 0;
  auto each = [&](auto&& f) { for (int j = std::max(1, (int)fz - r); j <= std::min(RN - 2, (int)fz + r); j++) for (int i = std::max(1, (int)fx - r);
    i <= std::min(RN - 2, (int)fx + r); i++)
    if (const int k = j * RN + i; deep[k] > 0.02f && !solid[k]) f(k, (sq(i - fx) + sq(j - fz)) * RC * RC / (radius * radius)); };
  each([&](int, double q) { sum += exp(-q); ring += q * exp(-q); }); if (ring < 1e-9) return; const double back = sum / ring;
  each([&](int k, double q) { high[k] += (float)(metres * exp(-q) * (1 - q * back)); }); asleep = false; restless = 1;
}
static void surfaceOf(int i, int j) {   // depth and current of a cell that has just come into the grid
  const double x = (ox + i + 0.5) * RC, z = (oz + j + 0.5) * RC, g = H(x, z); const Water w = waterInfo(x, z); const int k = j * RN + i;
    const double level = w.kind == K::Ocean ? 0 : w.y;
  high[k] = u[k] = v[k] = foam[k] = 0; flowX[k] = flowZ[k] = 0; if (level < -1e8) { deep[k] = -9; return; }
  deep[k] = (float)clamp(level - g, -9, 9); if (w.kind == K::River && deep[k] > 0) { flowX[k] = (float)w.cur.x; flowZ[k] = (float)w.cur.z; }
  if (deep[k] <= 0) high[k] = -deep[k];
}
static void shift(float* f, int dx, int dz) { memcpy(tmp, f, sizeof tmp); for (int j = 0; j < RN; j++) { const int sj = j + dz; if (sj < 0 || sj >= RN) continue;
  const int a = std::max(0, -dx), b = std::min(RN, RN - dx); if (b > a) memcpy(f + j * RN + a, tmp + sj * RN + a + dx, (b - a) * sizeof(float)); } }
static void stones() {   // rocks and trunks that stand in this water: nothing flows through them
  memset(solid, 0, sizeof solid); rocks = 0; if (!wetCells) return; const V c{(ox + RN / 2) * RC, P.x.y, (oz + RN / 2) * RC}; double level = P.x.y;
    const Water mid = waterInfo(c.x, c.z);
  if (mid.y > -1e8) level = mid.kind == K::Ocean ? 0 : mid.y;
  auto disc = [&](double x, double z, double r) { const int n = (int)ceil(r / RC); const double fx = x / RC - ox - 0.5, fz = z / RC - oz - 0.5;
    for (int j = std::max(0, (int)fz - n); j <= std::min(RN - 1, (int)fz + n + 1); j++) for (int i = std::max(0, (int)fx - n); i <= std::min(RN - 1, (int)fx + n + 1); i++)
      if (sq(i - fx) + sq(j - fz) < sq(r / RC)) { const int k = j * RN + i; if (deep[k] > 0) rocks++; solid[k] = 1; high[k] = 0; } };
  static std::vector<Boulder*> bl; boulderNear({c.x, level, c.z}, 9, bl); for (Boulder* b : bl) if (const double up = level - b->c.y;
    fabs(up) < b->r) disc(b->c.x, b->c.z, sqrt(sq(b->r) - up * up));
  V q; for (Seg* s : query({c.x, level, c.z}, 8)) if (s->vert && s->kind != K::Vine && s->r > 0.06) { segPt(s, segT({c.x, level, c.z}, s), q);
    if (fabs(q.y - level) < 1.5) disc(q.x, q.z, s->r); }
}
static void follow(const V& c) {   // keep the patch centred, moving what is already there with it
  const int nx = (int)floor(c.x / RC) - RN / 2, nz = (int)floor(c.z / RC) - RN / 2; if (WATERS.jumped) ox = 1 << 30;   /* other water, or a new game: it starts still */
  if (ox != 1 << 30 && abs(nx - ox) < 4 && abs(nz - oz) < 4) return;   // in steps of half a metre: looking up the ground costs more than the fluid does
  const bool fresh = ox == 1 << 30 || abs(nx - ox) >= RN || abs(nz - oz) >= RN; const int dx = fresh ? RN : nx - ox, dz = fresh ? RN : nz - oz; ox = nx; oz = nz;
  if (!fresh) for (float* f : {high, u, v, deep, flowX, flowZ, foam}) shift(f, dx, dz);
  for (int j = 0; j < RN; j++) for (int i = 0; i < RN; i++) { const int si = i + dx, sj = j + dz; if (si < 0 || sj < 0 || si >= RN || sj >= RN) surfaceOf(i, j); }
  wetCells = 0; for (int k = 0; k < NN; k++) wetCells += deep[k] > 0; stones(); if (rocks) { asleep = false; restless = 1; } shown = false;
}
// The slope between two cells. Taken from those two alone, waves only a few cells long run late and trail behind the ring as a train that real water does not have; the
// cells on either side correct it (to fourth order), where there is open water on both.
static inline float slopeOf(int k, int step) {
  const int a = k - step, far_ = k - 2 * step, next = k + step; const float d = high[k] - high[a];
  return deep[far_] > 0.02f && deep[a] > 0.02f && deep[k] > 0.02f && deep[next] > 0.02f && !(solid[far_] | solid[next]) ?
    d * (14 / 12.f) - (high[next] - high[k] + high[a] - high[far_]) / 12 : d;
}
static void run(double dt) {   // one small step: the slope of the surface speeds the water up, and the water it carries raises or lowers the surface
  const float g = (float)(G * dt / RC), slow = (float)exp(-CALM * dt), per = (float)(dt / RC), feel = (float)FEEL;
  for (int j = 1; j < RN; j++) { const int r = j * RN; for (int i = 1; i < RN; i++) {
    const int k = r + i, w = k - 1, n = k - RN; const float here = high[k], tk = deep[k] + here;
    { const float tw = deep[w] + high[w], thin = std::max(tk, tw); float q = (u[k] - g * (i > 1 && i < RN - 1 ? slopeOf(k, 1) : here - high[w])) * slow;
      const float grip = thin < 0.08f ? 1 + 0.02f / std::max(thin, 0.004f) * fabsf(q) * 0.05f : 1;
      q = std::clamp(q / grip, -3.f, 3.f); if ((q > 0 ? tw : tk) <= 0.001f || solid[k] || solid[w]) q = -0.5f * (flowX[k] + flowX[w]) * (float)(solid[k] || solid[w]); u[k] = q; }
    { const float tn = deep[n] + high[n], thin = std::max(tk, tn); float q = (v[k] - g * (j > 1 && j < RN - 1 ? slopeOf(k, RN) : here - high[n])) * slow;
      const float grip = thin < 0.08f ? 1 + 0.02f / std::max(thin, 0.004f) * fabsf(q) * 0.05f : 1;
      q = std::clamp(q / grip, -3.f, 3.f); if ((q > 0 ? tn : tk) <= 0.001f || solid[k] || solid[n]) q = -0.5f * (flowZ[k] + flowZ[n]) * (float)(solid[k] || solid[n]); v[k] = q; }
  } }
  memcpy(was, high, sizeof was); const float* const old = was; auto had = [&](float q, int from, int to) { const int k = q > 0 ? from : to;
    return q * std::clamp(deep[k] + old[k], 0.f, feel); };
  for (int j = 1; j < RN - 1; j++) { const int r = j * RN; for (int i = 1; i < RN - 1; i++) { const int k = r + i; if (solid[k]) continue;
    float in = had(u[k], k - 1, k) - had(u[k + 1], k, k + 1) + had(v[k], k - RN, k) - had(v[k + RN], k, k + RN);
    if (in > 0 && FAULT == Fault::LeakyWater) in *= 0.9f; high[k] = old[k] + in * per; } }
}
static void carry(double dt) {   // the current takes the ripples, the eddies and the foam along with it
  const float s = (float)(dt / RC); auto from = [&](const float* f, float x, float z) { x = std::clamp(x, 0.f, RN - 1.01f); z = std::clamp(z, 0.f, RN - 1.01f);
    const int i = (int)x, j = (int)z, k = j * RN + i;
    const float a = x - i, b = z - j; return (f[k] * (1 - a) + f[k + 1] * a) * (1 - b) + (f[k + RN] * (1 - a) + f[k + RN + 1] * a) * b; };
  auto move = [&](float* f, bool all, bool wetOnly) { memcpy(tmp, f, sizeof tmp); for (int j = 1; j < RN - 1; j++) for (int i = 1; i < RN - 1; i++) { const int k = j * RN + i;
    if (solid[k] || deep[k] <= 0 || (wetOnly && (deep[k - 1] <= 0 || deep[k + 1] <= 0 || deep[k - RN] <= 0 || deep[k + RN] <= 0))) continue;
      const float fx = flowX[k] + (all ? u[k] : 0), fz = flowZ[k] + (all ? v[k] : 0);
    if (fabsf(fx) + fabsf(fz) > 0.02f) f[k] = from(tmp, i - fx * s, j - fz * s); } };
  move(high, false, true); move(u, true, false); move(v, true, false); move(foam, true, false);
}
static void settleFoam(double dt) {   // foam is born where water piles into water, and its bubbles burst within seconds; the edge of the grid swallows what leaves it
  const float fade = (float)exp(-dt / 2.2); double most = 0; for (int j = 1; j < RN - 1; j++) for (int i = 1; i < RN - 1; i++) { const int k = j * RN + i;
    if (solid[k] || deep[k] + high[k] <= 0.002f) { foam[k] *= fade; continue; }
    const float pile = -(u[k + 1] - u[k] + v[k + RN] - v[k]) / (float)RC, tilt = fabsf(high[k + 1] - high[k - 1]) + fabsf(high[k + RN] - high[k - RN]);
    foam[k] = std::min(1.f, foam[k] * fade + (float)dt * (std::max(0.f, pile - 3.5f) * 0.8f + std::max(0.f, tilt - 0.09f) * 14));
      high[k] = std::clamp(high[k], -0.35f, std::max(0.35f, 0.2f - deep[k]));
    most = std::max(most, (double)std::max(deep[k] > 0 ? fabsf(high[k]) * 10 : deep[k] + high[k], std::max(fabsf(u[k]), foam[k]))); }
  for (int j = 0; j < RN; j++) for (int i = 0; i < RN; i++) { const int e = std::min(std::min(i, j), std::min(RN - 1 - i, RN - 1 - j)); if (e >= 10) { i = std::max(i, RN - 11);
    continue; }
    const int k = j * RN + i; const float keep = 1 - 0.12f * (1 - e / 10.f); if (deep[k] > 0) high[k] *= keep; u[k] *= keep; v[k] *= keep; }
  restless = most; if (most < 0.004 && !rocks) { asleep = true; memset(u, 0, sizeof u); memset(v, 0, sizeof v); memset(foam, 0, sizeof foam); for (int k = 0; k < NN;
    k++) high[k] = deep[k] > 0 ? 0 : -deep[k]; shown = false; }
}
// What a body does to the water: as it goes in, the water it displaces stands up round it; as it comes out or moves on, the hole it leaves fills. And it drags water along.
static void displace(const V& c, double r, const V& vel, double level, double dt, double& kept) {
  if (r <= 0) return; const double under = clamp((level - (c.y - r)) / (2 * r), 0, 1), vol = 4.0 / 3 * PI * r * r * r * under * under * (3 - 2 * under), change = vol - kept;
    kept = vol; if (under <= 0 && !change) return;
  const double fx = c.x / RC - ox - 0.5, fz = c.z / RC - oz - 0.5, R = r * 1.5, top = exp(-std::max(0.0, level - c.y - r) * 4); const int n = (int)ceil(R * 1.6 / RC);
    if (fx < n + 2 || fz < n + 2 || fx > RN - n - 3 || fz > RN - n - 3) return;
  double sum = 0; for (int j = (int)fz - n; j <= (int)fz + n + 1; j++) for (int i = (int)fx - n; i <= (int)fx + n + 1; i++) { const int k = j * RN + i;
    if (deep[k] > 0.02f && !solid[k]) sum += exp(-(sq(i - fx) + sq(j - fz)) * RC * RC / (R * R)); }
  if (sum < 0.5) return; const double lift = change / (sum * RC * RC) * 0.8, hs = hypot(vel.x, vel.z), push = std::min(1.0, dt * 5) * under * top;
  if (hs < 0.05 && fabs(lift) < 1e-5) return; asleep = false; for (int j = (int)fz - n; j <= (int)fz + n + 1; j++) for (int i = (int)fx - n; i <= (int)fx + n + 1;
    i++) { const int k = j * RN + i; if (deep[k] <= 0.02f || solid[k]) continue;
    const double dx = (i - fx) * RC, dz = (j - fz) * RC, g = exp(-(dx * dx + dz * dz) / (R * R));
      high[k] += (float)(lift * g - (vel.x * dx + vel.z * dz) * -2 * g * dt * under * top * 0.5);
    u[k] += (float)((vel.x - flowX[k] - u[k]) * g * push); v[k] += (float)((vel.z - flowZ[k] - v[k]) * g * push);
      if (hs > 1.2) foam[k] = std::min(1.f, foam[k] + (float)((hs - 1.2) * g * dt * 1.5 * under * top)); }
}
static void bodies(double dt) {
  static double kept[3], paw[4]; static double beat = 0; V cw; for (int k = 0; k < 3; k++) { auto& c = COLL[k]; toWorld(c.o, cw);
    displace(cw, c.sub > 0.001 ? c.r : 1e-6, P.v, c.wy, dt, kept[k]); }
  // the hands and feet reach out from the body and paddle or wade
  const double pace = hypot(P.v.x, P.v.z); beat += dt * (2 + pace * 3); if (P.inWater || COLL[2].sub > 0.02) for (int i = 0; i < 4; i++) { limbRoot(i, cw);
    const double a = beat + (i == 0 || i == 3 ? 0 : PI), way = P.facing;
    const V reach{-sin(way) * sin(a) * 0.2, i < 2 ? -0.12 : -0.2, -cos(way) * sin(a) * 0.2}, speed{P.v.x - sin(way) * cos(a) * 0.25 * pace, 0,
      P.v.z - cos(way) * cos(a) * 0.25 * pace};
    displace(cw.clone().add(reach), 0.05, speed, COLL[i < 2 ? 1 : 2].wy, dt, paw[i]); }
  for (auto& b : PRED) if (b.alive() && (b.swimming || b.K_().way == BeastKind::Lurker) && b.p.distanceTo(P.x) < 8) { const double s = hypot(b.v.x, b.v.z);
    if (s > 0.2) stir(b.p.clone().add({b.v.x / s * 0.5, 0, b.v.z / s * 0.5}), s * dt * 0.12, 0.4); }
  if (WX.rain > 0.03 && wetCells) for (int k = 0, n = (int)(WX.rain * 900 * dt + rnd()); k < n; k++) { const double x = (rnd() - 0.5) * RN * RC;
    const double z = (rnd() - 0.5) * RN * RC;
    const double d = -0.004 - rnd() * 0.004; stir(P.x.clone().add({x, 0, z}), d, 0.09); }
}
void updateWaves(double dt, const V& centre) {
  updateWater(dt, centre); follow(centre); if (wetCells) { bodies(dt); if (!asleep && FAULT != Fault::NoRipple) { const double all = std::min(dt, 0.05);
    const int n = std::max(1, (int)ceil(all / 0.0085));
    for (int k = 0; k < n; k++) run(all / n); carry(all); settleFoam(all); } }
  FP.ripX = ox * RC + RC / 2; FP.ripZ = oz * RC + RC / 2; FP.ripSize = RN * RC; FP.waterN = waterCard(FP.water);
  static float lull[LULL * LULL]; static V was{1e9, 0, 0}; static int since = 0; static bool fresh = false; const bool far_ = hypot(was.x - centre.x, was.z - centre.z) > 60;
  for (int k = 0; k < (far_ ? LULL * LULL / 12 + 1 : 1); k++) if (lullMap(centre, lull)) fresh = true;
  was = centre; if (far_ || (++since >= 30 && fresh)) { gfxLull(lull, LULL); since = 0; fresh = false; }
  if (asleep && shown) return; shown = asleep;
  for (int k = 0; k < NN; k++) { sent[k * 2] = asleep ? 0 : deep[k] > 0 || deep[k] + high[k] > 0.004f ? high[k] : std::min(0.f, deep[k]); sent[k * 2 + 1] = asleep ? 0 : foam[k];
    } gfxRipples(sent, RN);
}
