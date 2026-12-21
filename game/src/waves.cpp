// Ripples on water near the player: the wave equation on a small grid that travels with the camera. Bodies, strokes,
// splashes and raindrops push the surface; it pushes back on whatever floats in it.
#include "beasts.h"

constexpr int RN = 128; constexpr double RC = 0.125, SPEED = 1.0, CALM = 0.35;   // grid, cell (m), wave speed (m/s), damping (1/s)
static std::vector<float> h(RN * RN, 0), was(RN * RN, 0), wet(RN * RN, 0); static int ox = 1 << 30, oz = 0; static std::vector<float> sent;
static float waterOf(int i, int j) { const double x = (ox + i + 0.5) * RC, z = (oz + j + 0.5) * RC; const Water w = waterInfo(x, z);
  return w.y > -1e8 && w.y > H(x, z) + 0.03 ? 1.f : 0.f; }
double rippleAt(double x, double z) {
  const double fx = x / RC - ox - 0.5, fz = z / RC - oz - 0.5; const int i = (int)floor(fx), j = (int)floor(fz); if (i < 0 || j < 0 || i >= RN - 1 || j >= RN - 1) return 0;
  const double u = fx - i, v = fz - j; auto at = [&](int a, int b) { return (double)h[b * RN + a]; };
  return (at(i, j) * (1 - u) + at(i + 1, j) * u) * (1 - v) + (at(i, j + 1) * (1 - u) + at(i + 1, j + 1) * u) * v;
}
void stir(const V& p, double metres, double radius) {   // raise (or with a negative amount, press down) the water here
  if (FAULT == Fault::NoRipple) return;
  const double fx = p.x / RC - ox - 0.5, fz = p.z / RC - oz - 0.5; const int r = (int)ceil(radius * 2.2 / RC);
  for (int j = (int)fz - r; j <= (int)fz + r; j++) for (int i = (int)fx - r; i <= (int)fx + r; i++) {
    if (i < 1 || j < 1 || i >= RN - 1 || j >= RN - 1 || !wet[j * RN + i]) continue; const double d2 = (sq(i - fx) + sq(j - fz)) * RC * RC;
      h[j * RN + i] += (float)(metres * exp(-d2 / (radius * radius)));
  }
}
static void follow(const V& c) {   // keep the patch centred, moving what is already there with it
  const int nx = (int)floor(c.x / RC) - RN / 2, nz = (int)floor(c.z / RC) - RN / 2; if (nx == ox && nz == oz) return; const int dx = nx - ox, dz = nz - oz;
    std::vector<float> a(RN * RN), b(RN * RN), m(RN * RN);
  const int px = ox, pz = oz; ox = nx; oz = nz;
  for (int j = 0; j < RN; j++) for (int i = 0; i < RN; i++) {
    const int si = i + dx, sj = j + dz, k = j * RN + i; if (abs(dx) < RN && abs(dz) < RN && si >= 0 && sj >= 0 && si < RN && sj < RN && px != 1 << 30) { a[k] = h[sj * RN + si];
      b[k] = was[sj * RN + si]; m[k] = wet[sj * RN + si]; }
    else { a[k] = b[k] = 0; m[k] = waterOf(i, j); }
  }
  h.swap(a); was.swap(b); wet.swap(m);
}
static void stepWaves(double dt) {
  const double c2 = sq(SPEED * dt / RC), keep = exp(-CALM * dt); std::vector<float> n(RN * RN, 0);
  for (int j = 1; j < RN - 1; j++) for (int i = 1; i < RN - 1; i++) {
    // a dry neighbour is a wall: the wave comes back off the bank
    const int k = j * RN + i; if (!wet[k]) continue; const double lap = h[k - 1] + h[k + 1] + h[k - RN] + h[k + RN] - 4.0 * h[k];
    n[k] = (float)((2 * h[k] - was[k] + c2 * lap) * keep); n[k] = (float)clamp(n[k], -0.25, 0.25);
  }
  was.swap(h); h.swap(n);
}
static void bodies(double dt) {   // whatever moves through the surface shoves water out of its way
  static V last = P.x; const V v = P.x.clone().sub(last).divideScalar(std::max(dt, 1e-4)); last = P.x; V cw;
  for (auto& c : COLL) { if (c.sub <= 0.02 || c.sub >= 0.98) continue; toWorld(c.o, cw); const double hs = hypot(v.x, v.z);
    stir(cw, -v.y * dt * 0.55 * c.r * 6, c.r * 1.2); if (hs > 0.2) { stir(cw.clone().add({v.x / hs * c.r, 0, v.z / hs * c.r}), hs * dt * 0.10, c.r);
      stir(cw.clone().add({-v.x / hs * c.r * 1.5, 0, -v.z / hs * c.r * 1.5}), -hs * dt * 0.08, c.r); } }
  for (auto& b : PRED) if (b.alive() && (b.swimming || b.K_().way == BeastKind::Lurker) && b.p.distanceTo(P.x) < 9) { const double s = hypot(b.v.x, b.v.z);
    if (s > 0.2) stir(b.p.clone().add({b.v.x / s * 0.5, 0, b.v.z / s * 0.5}), s * dt * 0.12, 0.4); }
  if (WX.rain > 0.03) for (int k = 0, n = (int)(WX.rain * 900 * dt + rnd()); k < n; k++) stir(P.x.clone().add({(rnd() - 0.5) * RN * RC, 0, (rnd() - 0.5) * RN * RC}),
    -0.004 - rnd() * 0.004, 0.06);
}
void updateWaves(double dt, const V& centre) {
  follow(centre); bodies(dt); const int n = std::max(1, (int)ceil(dt / 0.009)); for (int k = 0; k < n; k++) stepWaves(dt / n);
  FP.ripX = ox * RC + RC / 2; FP.ripZ = oz * RC + RC / 2; FP.ripSize = RN * RC; gfxRipples(h, RN);
}
