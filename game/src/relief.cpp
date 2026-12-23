// The small-scale shape of every material: height maps worked out from how the stuff is built. The shader carves them into the surface.
#include <thread>
#include "gfx.h"

constexpr int N = 512; using Field = std::vector<float>;
static double cell(int x, int y, int s) { return hash2(x * 131 + s * 977, y * 173 - s * 311); }
static int wrap(int a, int n) { return ((a % n) + n) % n; }
static double noise(double u, double v, int nu, int nv, int seed) {   // value noise that repeats after one tile
  const double x = u * nu, y = v * nv; const int i = (int)floor(x), j = (int)floor(y); double f = x - i, g = y - j; f = f * f * (3 - 2 * f); g = g * g * (3 - 2 * g);
  auto at = [&](int a, int b) { return cell(wrap(a, nu), wrap(b, nv), seed); }; return lerp(lerp(at(i, j), at(i + 1, j), f), lerp(at(i, j + 1), at(i + 1, j + 1), f), g);
}
static double rough(double u, double v, int nu, int nv, int seed, int octaves) {
  double s = 0, a = 0.5, n = 0; for (int k = 0; k < octaves; k++) { s += a * noise(u, v, nu << k, nv << k, seed + k); n += a; a *= 0.5; } return s / n;
}
struct Near { double f1, f2, id, dy; };   // dy: how far below its point, in cells
static Near nearest(double u, double v, int nu, int nv, int seed) {   // distance to the nearest two of a scatter of points
  const double x = u * nu, y = v * nv; const int i = (int)floor(x), j = (int)floor(y); Near r{9, 9, 0, 0};
  for (int a = -1; a <= 1; a++) for (int b = -1; b <= 1; b++) {
    const int p = wrap(i + a, nu), q = wrap(j + b, nv); const double d = hypot(i + a + cell(p, q, seed) - x, j + b + cell(p, q, seed + 1) - y);
    if (d < r.f1) { r.f2 = r.f1; r.f1 = d; r.id = cell(p, q, seed + 2); r.dy = j + b + cell(p, q, seed + 1) - y; } else r.f2 = std::min(r.f2, d);
  }
  return r;
}
static Field each(const std::function<double(double, double)>& f) { Field h(N * N); for (int y = 0; y < N; y++) for (int x = 0; x < N;
  x++) h[y * N + x] = (float)f((x + 0.5) / N, (y + 0.5) / N); return h; }

// u runs round the trunk, v along it
static Field furrowedBark() {   // fissured: long ridges that split apart and join again, with flat weathered tops and deep dark fissures
  return each([](double u, double v) {
    const double w = u + 0.06 * (rough(u, v, 3, 2, 11, 3) - 0.5), s = rough(w, v, 7, 2, 13, 3), ridge = 1 - fabs(s * 2 - 1);
      const double flat = smooth(0.45, 0.85, ridge), cross = smooth(0.6, 0.9, noise(w, v, 9, 30, 17));
    return 0.62 * flat * (0.85 + 0.15 * rough(w, v, 40, 8, 19, 3)) + 0.22 * pow(ridge, 3) - 0.18 * cross * flat + 0.08 * rough(u, v, 60, 60, 23, 2); });
}
// thin, tight bark: the trunk widened under it, so what marks it runs along the trunk - fine streaks and hair cracks - with a few short raised dashes across it, the
// pores it breathes through. Nothing in it runs round the trunk in bands: that read as rings turned on a lathe.
static Field smoothBark() {
  return each([](double u, double v) {
    const double x = u * 16, y = v * 44; const int i = (int)floor(x), j = (int)floor(y); double dash = 0;
    for (int a = -1; a <= 1; a++) for (int b = -1; b <= 1; b++) { const int p = wrap(i + a, 16), q = wrap(j + b, 44); if (cell(p, q, 29) > 0.22) continue;
      const double cx = i + a + cell(p, q, 30), cy = j + b + cell(p, q, 31);
      dash = std::max(dash, exp(-sq((x - cx) / 0.2) - sq((y - cy) / 0.09))); }
    // hair cracks: short, thin and along the trunk. (A level line of noise closes on itself, and drew diamond-shaped slits.)
    const double w = u + 0.03 * (rough(u, v, 3, 2, 35, 3) - 0.5), X = w * 24, Y = v * 5; const int ci = (int)floor(X), cj = (int)floor(Y); double crack = 0;
    for (int a = -1; a <= 1; a++) for (int b = -1; b <= 1; b++) { const int p = wrap(ci + a, 24), q = wrap(cj + b, 5); if (cell(p, q, 37) > 0.3) continue;
      crack = std::max(crack, exp(-sq((X - (ci + a + cell(p, q, 38))) / 0.09) - sq((Y - (cj + b + cell(p, q, 39))) / 0.3))); }
    return 0.6 + 0.12 * rough(u, v, 6, 3, 31, 4) + 0.1 * rough(w, v, 44, 4, 33, 3) + 0.05 * dash - 0.22 * crack; });
}
// scaly bark: thin plates, longer than they are wide, that overlap like worn shingles. Each lies at its own height, is torn at the edges and lifts at its lower end, and
// where one has dropped a younger, smoother layer shows. What parts two plates is a step and only here and there a crack: an even dark line round each reads as cobbles.
static Field flakyBark() {
  return each([](double u, double v) {
    const double w = u + 0.05 * (rough(u, v, 5, 4, 36, 4) - 0.5) + 0.012 * (rough(u, v, 40, 30, 41, 2) - 0.5), z = v + 0.09 * (rough(u, v, 6, 5, 40, 4) - 0.5)
      + 0.014 * (rough(u, v, 40, 40, 42, 2) - 0.5);
    const Near s = nearest(w, z, 11, 5, 37), t = nearest(w, z, 23, 11, 43); const double gone = smooth(0.70, 0.74, s.id), gap = smooth(0.0, 0.05, s.f2 - s.f1);
    const double plate = 0.34 + 0.30 * s.id + 0.20 * clamp(s.dy, -0.6, 0.8), flake = 0.10 * t.id + 0.07 * clamp(t.dy, -0.6, 0.8);
    const double under = 0.20 + 0.05 * rough(w, z, 18, 5, 44, 3), split = (1 - gap) * smooth(0.4, 0.62, noise(u, v, 9, 6, 45));
    return lerp(0.44, lerp(plate + flake, under + 0.4 * flake, gone), smooth(0.0, 0.07, s.f2 - s.f1) * lerp(0.7, 1, smooth(0.0, 0.1,
      t.f2 - t.f1))) - 0.22 * split + 0.07 * (rough(w, v, 60, 14, 39, 3) - 0.5); });
}
static Field thatch() {   // old grass under new: blades lying every way, roots and dead stems
  Field h = each([](double u, double v) { return 0.2 * rough(u, v, 16, 16, 221, 3); }); Dice d(15);
  for (int k = 0; k < 2200; k++) { const double x0 = d() * N, y0 = d() * N, a = d() * TAU, L = d.in(30, 110), w = d.in(1.2, 2.6), top = 0.3 + 0.7 * k / 2200.0, bend = d.in(-0.6,
    0.6);
    double x = x0, y = y0; for (double t = 0; t < 1; t += 0.9 / L) { const double an = a + bend * t; x += cos(an) * 0.9; y += sin(an) * 0.9; for (int q = -2; q <= 2; q++) {
      const double p = q / w; if (fabs(p) >= 1) continue; float& o = h[wrap((int)y + (int)(q * cos(an)), N) * N + wrap((int)x - (int)(q * sin(an)), N)];
      o = std::max(o, (float)(top * sqrt(1 - p * p))); } } }
  return h;
}
static Field pebbles() {   // rounded stones of every size, sitting in silt
  Field h = each([](double u, double v) { return 0.12 * rough(u, v, 24, 24, 231, 3); }); int seed = 233;
  for (int n : {5, 11, 23}) { const Field l = each([&](double u, double v) { const Near c = nearest(u, v, n, n, seed); const double r = 0.36 + 0.2 * c.id;
    return c.f1 < r ? (0.35 + 0.6 * c.id) * sqrt(1 - sq(c.f1 / r)) + 0.05 * rough(u, v, 90, 90, seed + 1, 2) : 0.0; }); for (int i = 0; i < N * N;
    i++) h[i] = std::max(h[i], l[i] * (seed == 233 ? 1.f : 0.8f)); seed += 5; }
  return h;
}
static Field ringedBark() {   // a palm: the scars of fallen leaves, one above the other, over vertical fibres
  return each([](double u, double v) { const double r = fmod(v * 9 + 0.18 * noise(u, v, 5, 9, 5) + 0.1 * sin(u * TAU), 1);
    return 0.35 + 0.4 * smooth(0, 0.14, r) * (1 - 0.6 * r) + 0.2 * rough(u, v, 60, 5, 7, 3); });
}
static Field stone() {   // broken faces at different heights, sharp ridges where they meet, a few cracks that start and stop, and grain
  return each([](double u, double v) {
    const double w = u + 0.10 * (rough(u, v, 3, 3, 61, 4) - 0.5), z = v + 0.10 * (rough(u, v, 3, 3, 71, 4) - 0.5), a = rough(w, z, 4, 5, 91, 6), b = rough(w, z, 7, 6, 95, 5);
      const double ridge = 1 - fabs(a * 2 - 1) * 1.6, step = floor(b * 6) / 6, f = b * 6 - floor(b * 6);
    const Near c = nearest(w, z, 3, 3, 51); const double crack = (1 - smooth(0.0, 0.035, c.f2 - c.f1)) * smooth(0.45, 0.6, noise(u, v, 5, 5, 57));
    return 0.42 * ridge + 0.34 * (step + smooth(0.75, 1, f) / 6) + 0.16 * rough(u, v, 28, 28, 93, 4) + 0.07 * rough(u, v, 120, 120, 97, 1) - 0.3 * crack; });
}
static Field soil() {   // crumbs of every size, piled on each other
  return each([](double u, double v) { double h = 0; int k = 0; for (int n : {9, 21, 46}) { const Near c = nearest(u, v, n, n, 100 + k * 7);
    h = std::max(h, (0.75 - 0.17 * k) * sqrt(std::max(0.0, 1 - c.f1 * c.f1 * 2.4)) * (0.45 + 0.55 * c.id)); k++; } return h * 0.8 + 0.2 * rough(u, v, 32, 32, 131, 3); });
}
static Field litter() {   // fallen leaves and bits of stalk lying over one another
  Field h = each([](double u, double v) { return 0.15 * rough(u, v, 20, 20, 141, 4); }); Dice d(77);
  for (int k = 0; k < 520; k++) {
    const bool twig = k % 6 == 0; const double cx = d() * N, cy = d() * N, a = d() * TAU, L = twig ? d.in(22, 60) : d.in(15, 30), W = twig ? 1.7 : L * d.in(0.28, 0.42),
      base = 0.2 + 0.6 * k / 520.0, curl = d.in(-0.08, 0.14), c = cos(a), s = sin(a); const int R = (int)L + 2;
    for (int y = -R; y <= R; y++) for (int x = -R; x <= R; x++) {
      const double p = (x * c + y * s) / L, q = (y * c - x * s) / W, w = 1 - p * p; if (w <= 0 || fabs(q) > w) continue;
        float& o = h[wrap((int)cy + y, N) * N + wrap((int)cx + x, N)];
      const double rib = twig ? 0.1 * sqrt(std::max(0.0, 1 - q * q)) : 0.05 * exp(-q * q * 90) + 0.025 * fabs(sin((p * 5 + fabs(q) * 1.6) * PI)) + curl * q * q;
        o = std::max(o, (float)(base + rib));
    }
  }
  return h;
}
static Field sand() { return each([](double u, double v) { const double w = v + 0.035 * noise(u, v, 4, 4, 151) + 0.015 * noise(u, v, 9, 9, 152), r = fmod(w * 12, 1);
  return 0.55 * (r < 0.7 ? r / 0.7 : (1 - r) / 0.3) * (0.5 + 0.5 * noise(u, v, 5, 5, 153)) + 0.16 * rough(u, v, 128, 128, 154, 2) + 0.15 * noise(u, v, 6, 6, 155); }); }
static Field snow() {   // soft drifts, a crust, and loose crystals on top
  return each([](double u, double v) { const Near c = nearest(u, v, 70, 70, 161); return 0.62 * rough(u, v, 4, 3, 162, 3) + 0.14 * rough(u, v, 22, 14, 163,
    3) + 0.2 * std::max(0.0, 0.55 - c.f1) * c.id * 1.6; });
}
static Field leaf() {   // u across, v from stalk to tip: a midrib, side veins curving forward, and the blade swelling between them
  return each([](double u, double v) {
    const double x = fabs(u - 0.5) * 2, vein = fabs(fmod((v - x * 0.22) * 11 + 10, 1) - 0.5) * 2, side = exp(-sq(1 - vein) * 60) * (1 - x * 0.6), mid = exp(-x * x * 420),
      fine = nearest(u, v, 46, 60, 171).f2 - nearest(u, v, 46, 60, 171).f1;
    return 0.35 + 0.26 * sqrt(std::max(0.0, 1 - sq(1 - vein) * 0 - sq(vein * 0.9))) - 0.22 * side - 0.3 * mid + 0.07 * smooth(0, 0.25, fine); });
}
static Field fur() {   // thousands of hairs lying one way, gathered into tufts
  Field h(N * N, 0.1f); Dice d(91);
  for (int k = 0; k < 15000; k++) {
    const double x0 = d() * N, y0 = d() * N, tuft = noise(x0 / N, y0 / N, 14, 10, 181), lean = (noise(x0 / N, y0 / N, 10, 8, 182) - 0.5) * 1.1 + d.in(-0.12, 0.12), L = d.in(20,
      46), top = 0.35 + 0.4 * tuft + d.in(0, 0.22), bend = d.in(-0.4, 0.4);
    for (double t = 0; t < 1; t += 0.7 / L) { const double a = lean + bend * t, x = x0 + sin(a) * L * t, y = y0 + cos(a) * L * t, z = top * (0.45 + 0.9 * t - 0.55 * t * t),
      w = 1.25 * (1 - t) + 0.35; for (int q = -1; q <= 1; q++) { float& o = h[wrap((int)y, N) * N + wrap((int)floor(x + q), N)];
      o = std::max(o, (float)(z * (1 - 0.45 * fabs(q) / w))); } }
  }
  return h;
}
static Field husk() {   // coir: coarse fibres, mostly lengthwise, matted together
  Field h(N * N, 0.15f); Dice d(57);
  for (int k = 0; k < 2600; k++) {
    const double x0 = d() * N, y0 = d() * N, a0 = d.in(-0.28, 0.28) + (k % 11 == 0 ? d.in(-0.9, 0.9) : 0), L = d.in(60, 200), w = d.in(1.2, 3), top = d.in(0.35, 0.95),
      bend = d.in(-0.5, 0.5);
    double x = x0, y = y0; for (double t = 0; t < 1; t += 0.8 / L) { const double a = a0 + bend * t; x += sin(a) * 0.8; y += cos(a) * 0.8; const int r = (int)ceil(w);
      for (int q = -r; q <= r; q++) { const double p = q / w; if (fabs(p) >= 1) continue; float& o = h[wrap((int)y, N) * N + wrap((int)floor(x) + q, N)];
      o = std::max(o, (float)(top * sqrt(1 - p * p) * (0.8 + 0.2 * sin(t * PI)))); } }
  }
  return h;
}
static Field scales() { return each([](double u, double v) { const Near c = nearest(u, v, 11, 15, 201);
  return smooth(0.0, 0.16, c.f2 - c.f1) * (0.5 + 0.35 * (1 - c.f1) + 0.15 * c.id) + 0.1 * rough(u, v, 40, 40, 203, 2); }); }
static Field rind() {   // the skin of fruit, and of people's and monkeys' palms: fine pores and creases, a few bruises
  return each([](double u, double v) { const Near p = nearest(u, v, 60, 60, 211), c = nearest(u + 0.02 * noise(u, v, 8, 8, 5), v, 18, 26, 213);
    return 0.5 + 0.22 * (rough(u, v, 14, 4, 215, 4) - 0.5) - 0.28 * exp(-p.f1 * p.f1 * 22) * p.id - 0.16 * (1 - smooth(0, 0.07, c.f2 - c.f1)); });
}
static Field plumage() {   // feathers overlapping like tiles, each with its shaft and barbs
  Field h(N * N, 0); const int nx = 12, ny = 16; for (int row = ny; row >= -2; row--) for (int col = 0; col < nx; col++) {
    const double cx = (col + (row & 1) * 0.5 + 0.5) * N / nx, cy = (row + 0.5) * N / ny, W = N / nx * 0.62, L = N / ny * 1.5; for (int y = 0; y < (int)(L * 1.2);
      y++) for (int x = -(int)W; x <= (int)W; x++) { const double p = y / (L * 1.2), q = x / W, edge = q * q + pow(std::max(0.0, p * 1.5 - 0.5), 2); if (edge > 1) continue;
      const double z = 0.2 + 0.6 * p + 0.1 * exp(-q * q * 120) + 0.04 * sin((p * 26 + fabs(q) * 9) * PI) - 0.12 * q * q;
      float& o = h[wrap((int)cy + y, N) * N + wrap((int)cx + x, N)]; o = std::max(o, (float)z); } }
  return h;
}
// The heights of the four kinds of bark, kept small (128 a side, the level the outline of a trunk is drawn from), so that an animal can stand on the bark that is seen.
static std::vector<uint8_t> BARK[4];
double barkHeight(int kind, double u, double v) {   // 0 at the bottom of the deepest furrow, 1 on the highest ridge; u and v in tiles
  const auto& B = BARK[kind]; if (B.empty()) return 1; constexpr int S = 128; u = (u - floor(u)) * S - 0.5; v = (v - floor(v)) * S - 0.5;
    const int x = (int)floor(u), y = (int)floor(v);
  auto at = [&](int i, int j) { return B[wrap(j, S) * S + wrap(i, S)] / 255.0; }; const double a = u - x, b = v - y;
  return (at(x, y) * (1 - a) + at(x + 1, y) * a) * (1 - b) + (at(x, y + 1) * (1 - a) + at(x + 1, y + 1) * a) * b;
}
void buildReliefs() {
  Field (*const MAKE[])() = {furrowedBark, ringedBark, stone, soil, litter, sand, snow, leaf, fur, husk, scales, rind, plumage, smoothBark, flakyBark, thatch, pebbles};
    constexpr int K_ = (int)std::size(MAKE);
    static std::vector<std::vector<uint8_t>> out(K_); std::vector<std::thread> crew;
  for (int k = 0; k < K_; k++) crew.emplace_back([k, &MAKE] {
    // b: the neighbourhood's average height; what lies below it is a hollow
    Field h = MAKE[k](); float lo = 1e9f, hi = -1e9f; for (float v : h) { lo = std::min(lo, v); hi = std::max(hi, v); } for (float& v : h) v = (v - lo) / std::max(1e-6f, hi - lo);
      Field b = h, t(N * N);
    for (int pass = 0; pass < 3; pass++) for (int dir = 0; dir < 2; dir++) { for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) { float s = 0; for (int q = -5; q <= 5;
      q++) s += dir ? b[wrap(y + q, N) * N + x] : b[y * N + wrap(x + q, N)]; t[y * N + x] = s / 11; } b.swap(t); }
    auto& px = out[k]; px.resize(N * N * 4); auto at = [&](int x, int y) { return (double)h[wrap(y, N) * N + wrap(x, N)]; }; auto pack = [](double v) {
      return (uint8_t)clamp(v * 255 + 0.5, 0, 255); };
    for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) { uint8_t* p = &px[((size_t)y * N + x) * 4];
      const double du = (at(x + 1, y) - at(x - 1, y)) * N / 2, dv = (at(x, y + 1) - at(x, y - 1)) * N / 2; p[0] = pack(du / 48 * 0.5 + 0.5); p[1] = pack(dv / 48 * 0.5 + 0.5);
      p[2] = pack(at(x, y)); p[3] = pack(0.72 + (at(x, y) - b[y * N + x]) * 2.2); }
  });
  for (auto& t : crew) t.join();
  const int KINDS[4] = {0, 13, 14, 1}; for (int k = 0; k < 4; k++) { constexpr int S = 128, Q = N / S; const auto& from = out[KINDS[k]]; BARK[k].resize(S * S);
    /* barkLayer in shaders.hlsl */
    for (int y = 0; y < S; y++) for (int x = 0; x < S; x++) { int sum = 0;
      for (int j = 0; j < Q; j++) for (int i = 0; i < Q; i++) sum += from[((size_t)(y * Q + j) * N + x * Q + i) * 4 + 2];
      BARK[k][y * S + x] = (uint8_t)(sum / (Q * Q)); } }
  gfxReliefs(out, N); for (auto& o : out) std::vector<uint8_t>().swap(o);   // the card has them now
}
