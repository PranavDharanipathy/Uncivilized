// Birds: how each kind is built. creatures.cpp says how they live. Sizes are in metres and come from research/r-animals (measured birds) unless a comment says otherwise.
// A bird faces +x. x = 0 is the shoulder joint. It is modelled with its wings spread flat, its tail closed and its legs standing; every part also carries where it is
// in the other position (wings closed, tail spread, legs and neck in flight), and birdPose() in shaders.hlsl swings it from one to the other about true joints.
#include "game.h"
#include "foliage.h"
#include "iso.h"
#include "shapes.h"
#include <functional>

using std::vector;
static constexpr double DEG = PI / 180;

// ---------------------------------------------------------------- shapes
Geo sweep(const vector<Ring>& path, int around) {
  Geo g; const int n = (int)path.size(); V S{0, 0, 1}, T, U;
  for (int i = 0; i < n; i++) {
    T.subVectors(path[std::min(n - 1, i + 1)].c, path[std::max(0, i - 1)].c).normalize(); S.addScaledVector(T, -S.dot(T));
      if (S.lengthSq() < 1e-6) S = V{1, 0, 0}.addScaledVector(T, -T.x);
    S.normalize(); U.crossVectors(S, T);
    for (int j = 0; j < around; j++) { const double a = TAU * j / around, w = path[i].w * cos(a), h = path[i].h * sin(a); const V& c = path[i].c;
      g.vert(c.x + S.x * w + U.x * h, c.y + S.y * w + U.y * h, c.z + S.z * w + U.z * h);
      if (i) { const uint32_t A = (i - 1) * around + j, B = (i - 1) * around + (j + 1) % around; g.tri(A, A + around, B); g.tri(B, A + around, B + around); } }
  }
  for (int e = 0; e < 2; e++) { const V& c = path[e ? n - 1 : 0].c; const uint32_t m = g.vert(c.x, c.y, c.z), o = e ? (n - 1) * around : 0;
    for (int j = 0; j < around; j++) { const uint32_t A = o + j, B = o + (j + 1) % around; if (e) g.tri(A, m, B); else g.tri(A, B, m); } }
  return g.normals();
}
Geo blobMesh(const vector<Ball>& balls, double cell, double blend, const Coat& coat, const std::function<double(const V&)>& cut) {
  V lo{1e9, 1e9, 1e9}, hi{-1e9, -1e9, -1e9}; for (auto& q : balls) for (int e = 0; e < 2; e++) { const V& p = e ? q.b : q.a; const double r = (e ? q.rb : q.ra) + blend + cell * 2;
    lo = {std::min(lo.x, p.x - r), std::min(lo.y, p.y - r), std::min(lo.z, p.z - r)}; hi = {std::max(hi.x, p.x + r), std::max(hi.y, p.y + r), std::max(hi.z, p.z + r)}; }
  auto shape = [&](const V& p) {
    double s = 0, best = 1e9; for (auto& q : balls) { const V ab = q.b.clone().sub(q.a); V ap = p.clone().sub(q.a);
      const double t = clamp(ap.dot(ab) / std::max(1e-12, ab.lengthSq()), 0, 1);
      const double d = ap.addScaledVector(ab, -t).length() - lerp(q.ra, q.rb, t); best = std::min(best, d); s += exp(-clamp(d / blend, -40, 40)); }
    return s > 0 ? -blend * log(s) : best; };
  Geo g = isoMesh(lo, hi, cell, [&](const V& p) { const double d = shape(p); return cut ? std::max(d, cut(p)) : d; });
  g.each([&](Vtx& v) { const V p{v.p[0], v.p[1], v.p[2]}; const double e = cell * 0.7, d = shape(p); V n{shape({p.x + e, p.y, p.z}) - d, shape({p.x, p.y + e, p.z}) - d,
    shape({p.x, p.y, p.z + e}) - d}; n.normalize();   /* as if uncut: two halves that meet are lit as one */
    if (n.lengthSq() > 0.5) { v.n[0] = (float)n.x; v.n[1] = (float)n.y; v.n[2] = (float)n.z; } const Color c = coat({v.p[0], v.p[1], v.p[2]}, {v.n[0], v.n[1], v.n[2]});
      v.c[0] = (float)c.r; v.c[1] = (float)c.g; v.c[2] = (float)c.b; }); return g;
}
struct Put { V at; double turn = 0; };   // where a feather is rooted, and which way it points: degrees from straight back, turning outwards
using Paint = std::function<Color(double t, double side, bool up)>;   // along the feather, across it (-1 = the leading edge), seen from above or below

// ---------------------------------------------------------------- one feather: a thin closed blade with a ridge (the shaft), an outer vane narrower than the inner one
// shut: how wide it is when the wing is closed, as a part of its spread width. The far shape has few feathers, too wide to stack on a closed wing as they are.
struct Blade { double len, wide, lead = 0.35, tip = 0.35, notch = 0, camber = 0.03, thick = 0; int rings = 5; double shut = 1; };
static void feather(Geo& g, const Blade& b, const Put& a, const Put& z, int part, double jy, double jz, int s, const Paint& paint) {
  static const double T7[] = {0, 0.2, 0.5, 0.76, 0.91, 0.98, 1}, T5[] = {0, 0.3, 0.72, 0.94, 1}, T4[] = {0, 0.5, 0.86, 1}, T3[] = {0, 0.6, 1};
  const double* T = b.rings >= 7 ? T7 : b.rings >= 5 ? T5 : b.rings == 4 ? T4 : T3; const int n = b.rings >= 7 ? 7 : std::clamp(b.rings, 3, 5);
    const double th = b.thick > 0 ? b.thick : b.wide * 0.035;
  const double own = 0.88 + 0.24 * hash2((int)((a.at.x + a.at.z * 0.37) * 1e5), (int)(b.len * 1e5 + a.turn * 13));
  Geo f; const double pa = (180 - a.turn) * DEG, pz = (180 - z.turn) * DEG, ca = cos(pa), sa = sin(pa), cz = cos(pz), sz = sin(pz), turn = (a.turn - z.turn) * DEG;
  for (int i = 0; i < n; i++) {
    const double t = T[i], ts = 1 - b.tip, end = t > ts ? sqrt(std::max(0.0, 1 - pow((t - ts) / b.tip, 2))) : 1;
      double w = b.wide * (0.35 + 0.65 * smooth(0, 0.22, t)) * std::max(end, n == 3 ? 0.3 : 0.16);
    const double nk = b.notch * smooth(0.42, 0.6, t), out = w * b.lead * (1 - nk * 0.55), in = w * (1 - b.lead) * (1 - nk * 0.62), h = -b.camber * b.len * t * t,
      k = th * (1 - 0.75 * t);
    const double q[6][2] = {{-out, h - k * 0.4}, {0, h + k}, {in, h - k * 0.6}, {in, h - k * 0.9}, {0, h - k * 0.7}, {-out, h - k * 0.7}};
    for (int j = 0; j < 6; j++) { const double u = b.len * t, o = q[j][0], y = q[j][1]; f.vert(a.at.x + u * ca - o * sa, a.at.y + y, s * (a.at.z + u * sa + o * ca));
      Vtx& v = f.v.back();
      const double o1 = o * b.shut; v.ex[0] = (float)(z.at.x + u * cz - o1 * sz); v.ex[1] = (float)(z.at.y + y); v.ex[2] = (float)(s * (z.at.z + u * sz + o1 * cz));
        v.ex[3] = (float)(s * turn);
      v.uv[0] = (float)(part * 10 + jy); v.uv[1] = (float)(part == 1 ? s * jz : jz); Color c = paint(t, j == 0 || j == 5 ? -1 : j == 1 || j == 4 ? 0 : 1, j < 3);
        c.scale(own * (j == 1 || j == 4 ? 1.08 : 0.80));
      v.c[0] = (float)c.r; v.c[1] = (float)c.g; v.c[2] = (float)c.b; }
    if (i) for (int j = 0; j < 6; j++) { if (j == 2 || j == 5) continue;   /* the two edges are too thin to need faces of their own */
      const uint32_t A = (i - 1) * 6 + j, B = A + 1, C2 = A + 6, D = B + 6; if (s > 0) { f.tri(A, B, C2); f.tri(B, D, C2); } else { f.tri(A, C2, B); f.tri(B, C2, D); } } }
  g.append(f.normals());
}

// ---------------------------------------------------------------- the wing
struct Wing {
  double y0, z0;                        // the shoulder
  double arm, fwd, elz, elx;            // spread: how far out and forward the wrist is; how far out and back the elbow is
  double hand, handOut;                 // the hand, and how far it points outwards (degrees from straight back)
  int nP, nS, nT; double lenS, lenT, lenP0, lenP, lenPn, peak;    // feathers; lengths of the secondaries, the tertials, and the first, the longest and the last primary
  // which way the primaries point; closed: where the wrist is, how the forearm lies, how the tips rise
  double out0, out1, wideP, wideS, tip, notch, foldX, foldZ, foldArm, foldTilt;
  Paint primary, secondary, tertial; std::function<Color(double row, double s, double t, bool up)> covert; double covertLen = 0.42;
};
// How wide the bird is at each place along its body, so that a closed wing can lie on the flank as it curves instead of standing off it like a board.
struct Flank { double x0, step; vector<double> r, y; Flank(const vector<Ball>& body, double big, const V& tail, double narrow);
  double out(double x, double h) const { const double f = clamp((x - x0) / step, 0, (double)r.size() - 1.001); const int i = (int)f;
    const double k = f - i, R = lerp(r[i], r[i + 1], k), u = clamp((h - lerp(y[i], y[i + 1], k)) / R, -0.6, 0.97);
    return R * sqrt(1 - u * u); }
  double top(double x) const { const int i = (int)clamp((x - x0) / step, 0, (double)r.size() - 1); return y[i] + r[i]; } };
Flank::Flank(const vector<Ball>& body, double big, const V& tail, double narrow) : x0(tail.x - big * 3), step(big / 6) {
  const int n = 60; r.assign(n, 0); y.assign(n, tail.y); for (int i = 0; i < n; i++) { const double x = x0 + i * step;
    for (auto& b : body) for (int k = 0; k <= 12; k++) { const V c = b.a.clone().lerp(b.b, k / 12.0); const double q = lerp(b.ra, b.rb, k / 12.0);
    const double h = q * q - (x - c.x) * (x - c.x); if (h > 0 && sqrt(h) > r[i]) { r[i] = sqrt(h); y[i] = c.y; } } r[i] = std::max(r[i], narrow); }
  const vector<double> raw = r; for (int pass = 0; pass < 10; pass++) { const vector<double> a = r, b = y;
    for (int i = 1; i + 1 < n; i++) { r[i] = (a[i - 1] + 2 * a[i] + a[i + 1]) / 4; y[i] = (b[i - 1] + 2 * b[i] + b[i + 1]) / 4;
      if (pass == 6) r[i] = std::max(r[i], raw[i] * 1.02); } }   // evening it out must not sink the wing into the widest part of the body
}
static void addWing(Geo& to, const Wing& w, const Flank& side, bool fine) {
  Geo g;
  const V S{0, 0, 0}, E{-w.elx, 0, w.elz}, W{w.fwd, 0, w.arm}, F{W.x - w.hand * cos(w.handOut * DEG), 0, W.z + w.hand * sin(w.handOut * DEG)}; const double fore = E.distanceTo(W);
  const V W1{w.foldX, 0, w.foldZ}, E1{W1.x - fore * cos(w.foldArm * DEG), 0, W1.z - fore * sin(w.foldArm * DEG)}, F1{W1.x - w.hand, 0, W1.z - w.hand * sin(w.foldTilt * DEG)};
  const double lay = w.wideS * 0.028; auto mix = [](const V& a, const V& b, double t) { return a.clone().lerp(b, t); };
  auto wrap = [&](V p, double y) { p.y = y; return p; };
  auto lift = [&](V p, double y) { p.y += y + w.y0; p.z += w.z0; return p; };
  auto put = [&](const V& a, double ta, const V& z, double tz, double y, double y1, const Blade& b, const Paint& c, int s) {
    feather(g, b, {lift(a, y), ta}, {lift(wrap(z, y1), 0), tz}, 1, w.y0, w.z0, s, c); };
  const int nP = fine ? w.nP : std::max(4, w.nP / 2), nS = fine ? w.nS : 4, nT = fine ? w.nT : 1, rp = fine ? 7 : 3, rs = fine ? 5 : 3;
    const double fat = fine ? 1 : 1.0 * w.nP / nP, fatS = fine ? 1 : 1.0 * w.nS / nS;
  for (int s : {1, -1}) {
    for (int i = 0; i < nP; i++) { const double f = (i + 0.5) / nP, len = f < w.peak ? lerp(w.lenP0, w.lenP, smooth(0, 1, f / w.peak)) : lerp(w.lenP, w.lenPn,
      pow((f - w.peak) / (1 - w.peak), 1.4));
      const double out = lerp(w.out0, w.out1, pow(f, 0.85)), n = i * w.nP / (double)nP;
        Blade b{len, w.wideP * fat * lerp(1.15, 0.8, f), lerp(0.36, 0.2, f), w.tip, f > 0.35 ? w.notch : 0, 0.035, 0, rp, 1 / fat};
      put(mix(W, F, f), out, mix(W1, F1, f), -lerp(w.foldTilt * 0.7, w.foldTilt, f), -lay * n, -lay * (w.nS * 0.5 + n * 0.6), b, w.primary, s); }
    for (int i = 0; i < nS; i++) { const double f = (i + 0.5) / nS;
      Blade b{w.lenS * lerp(1.04, 0.97, f) + (w.elx + w.fwd) * 0.6 * pow(f, 1.5), w.wideS * fatS, 0.38, 0.22, 0, 0.05, 0, rs, fine ? 1 : 1.2 / fatS};
      put(mix(E, W, f), lerp(-1, w.out0 * 0.8, f * f), mix(E1, W1, f), -lerp(1, w.foldTilt * 0.6, f), lay * (w.nS - i * fatS), lay * (w.nS - i * fatS) * 0.8, b, w.secondary, s); }
    for (int i = 0; i < nT; i++) { const double f = (i + 0.5) / nT; Blade b{w.lenT * lerp(0.8, 1.05, f), w.wideS * (fine ? 1.35 : 3.2), 0.45, 0.35, 0, 0.05, 0, rs, fine ? 1 : 0.5};
      put(mix(S, E, f), lerp(-6, -2, f), mix(V{w.foldX * 0.2, 0, 0}, E1, 0.25 + 0.6 * f), lerp(-4, 0, f), lay * (w.nS + 4 - i), lay * (w.nS * 0.8 + 2 - i), b, w.tertial, s); }
    // coverts: rows of short feathers from the flight feathers' roots to the leading edge, above and below. r = 0 at the roots, 1 at the edge
    const int rows = fine ? 5 : 2; for (int side = 0; side < 2; side++) for (int k = 0; k < (side ? (fine ? 3 : 1) : rows); k++) {
      const int m = fine ? (k == 0 ? w.nS + w.nT + 2 : w.nS + 2) : 3; const double r = fine ? (side ? k * 0.36 : k * 0.23) : k * 0.5, up = side ? -1 : 1;
      for (int i = 0; i < m; i++) { const double f = (i + 0.5) / m, L = w.lenS * (k == 0 ? w.covertLen : w.covertLen * (fine ? lerp(0.72, 0.4, r) : 1.1));
        auto at = [&](const V& s0, const V& e, const V& wr) { const double q = f * 1.12 - 0.12;
          V root = q < 0 ? mix(s0, e, 0.6) : mix(mix(s0, e, 0.6), e, std::min(1.0, q * 4)); if (q > 0.25) root = mix(e, wr, (q - 0.25) / 0.75);
          return mix(root, mix(s0, wr, std::max(0.0, q)), r); };
        const double span = w.arm / m; Blade b{L, span * (fine ? 1.55 : 1.8), 0.45, 0.5, 0, side ? -0.02 : 0.1, 0, fine ? 4 : 3, fine ? 1 : 4.0 / w.nS};
          const double y = up * lay * (w.nS * 0.6 + 3 + k * 5);
        put(at(S, E, W), lerp(-3, w.out0 * 0.6, f * f), at({w.foldX * 0.35, 0, 0}, E1, W1), lerp(-2, -w.foldTilt * 0.4, f), y + (side ? 0 : lay * (m - i)) + up * lay * 2,
          (side ? -lay * (w.nS * 1.1 + 5) : lay * (w.nS * 0.9 + 3 + k * 1.6 + (m - i) * 0.3)), b,
          [&](double t, double, bool u) { return w.covert(side ? -1 : k / (double)rows, f, t, u); }, s); }
      if (k < (fine ? 3 - side : 1)) { const int h = fine ? w.nP - k : 3; for (int i = 0; i < h; i++) { const double f = (i + 0.5) / h;
        const double len = lerp(w.lenP0, w.lenP, f) * lerp(0.36, 0.24, f) * (fine ? 1 - k * 0.22 : 1);   /* over the hand */
        const V o{w.hand * 0.1 * k, 0, 0}; Blade b{len, w.hand / h * (fine ? 2.1 : 2.4) + w.wideP * 0.25, 0.42, 0.5, 0, side ? -0.02 : 0.06, 0, fine ? 4 : 3,
          fine ? 1 : 4.0 / w.nP};
          const double y = up * lay * (w.nS * 0.35 + 3 + k * 4);
        put(mix(W, F, f).add(o), lerp(w.out0, w.out1, pow(f, 0.85)), mix(W1, F1, f).add({0, 0, w.hand * 0.05 * k}), -w.foldTilt, y - lay * i,
          (side ? -lay * (w.nS * 1.1 + 5) : lay * (w.nS * 0.3 + k * 3)) - lay * i * 0.5, b,
          [&](double t, double, bool u) { return w.covert(side ? -1 : k / (double)rows, 1 + f, t, u); }, s); } }
    }
    // the front edge: the skin and muscle of the arm and the hand, thick at the front and hidden under the coverts behind
    auto limb = [&](const V& a, const V& b, const V& a1, const V& b1, double ra, double rb, double st) { const double len = a.distanceTo(b);
      Geo q = sweep({{{-ra * 0.8, 0, 0}, ra * 0.3, ra * 0.25}, {{0, 0, 0}, ra, ra * 0.8}, {{len * 0.5, 0, 0}, (ra + rb) / 2, (ra + rb) * 0.4},
        {{len, 0, 0}, rb, rb * 0.8}, {{len + rb * 0.8, 0, 0}, rb * 0.3, rb * 0.25}}, fine ? 8 : 4); const double A = atan2(b.z - a.z, b.x - a.x), B = atan2(b1.z - a1.z,
          b1.x - a1.x), ca = cos(A), sa = sin(A), cb = cos(B), sb = sin(B); double turn = B - A;
      while (turn > PI) turn -= TAU; while (turn < -PI) turn += TAU; const V o = lift(a, 0), o1 = lift(wrap(a1, -lay * 2), 0);
        const double shut = std::min(1.0, a1.distanceTo(b1) / len);
      q.each([&](Vtx& v) { const double x = v.p[0], y = v.p[1], z = v.p[2], nx = v.n[0], nz = v.n[2]; v.p[0] = (float)(o.x + x * ca - z * sa); v.p[1] = (float)(o.y + y);
        v.p[2] = (float)(s * (o.z + x * sa + z * ca));
        v.ex[0] = (float)(o1.x + x * shut * cb - z * sb); v.ex[1] = (float)(o1.y + y); v.ex[2] = (float)(s * (o1.z + x * shut * sb + z * cb)); v.ex[3] = (float)(s * turn);
          v.n[0] = (float)(nx * ca - nz * sa);
        v.n[2] = (float)(s * (nx * sa + nz * ca)); v.uv[0] = (float)(10 + w.y0); v.uv[1] = (float)(s * w.z0); const bool above = y > -ra * 0.15;
          const Color c = w.covert(above ? 0.9 : -1, st + clamp(x / len, 0.0, 1.0), 0.5, above); v.c[0] = (float)c.r; v.c[1] = (float)c.g; v.c[2] = (float)c.b; });
      if (s < 0) for (size_t i = 0; i + 2 < q.i.size(); i += 3) std::swap(q.i[i + 1], q.i[i + 2]); g.append(q); };
    const double r = w.lenS * 0.075; limb({0, 0, -w.z0 * 0.3}, W, E1, W1, r * 1.3, r, 0); limb(W, F, W1, F1, r, r * 0.45, 1);
  }
  const double ca = cos(WING_SHUT), sa = sin(WING_SHUT);
    g.each([&](Vtx& v) { const double z = std::max(v.ex[2] * (v.uv[1] < 0 ? -1.0 : 1.0) - w.z0, (std::min(side.top(v.ex[0]), side.top(-w.elx)) * 0.88 - w.y0) / sa),
    y0 = v.ex[1] - w.y0; double y = y0;
    for (int i = 0; i < 4; i++) y = y0 + (w.z0 + z * ca - side.out(v.ex[0], w.y0 + y * ca + z * sa) - lay * 3 - w.z0 * 0.05) / sa;
    v.ex[1] = (float)(w.y0 + y); });
  to.append(g);
}

// ---------------------------------------------------------------- body, head, tail, legs
struct Tail { V at; int n = 12; double len, wide, step, tip = 0.4, spread = 14, closed = 1.5, fork = 0; std::function<Color(double t, double outer, bool up)> paint; };
static void addTail(Geo& g, const Tail& T, bool fine) {   // step: how much shorter the outermost feather is (graduated); fork: how much shorter the middle one is
  const int n = fine ? T.n : std::max(4, T.n / 2);
    for (int i = 0; i < n; i++) { const double k = n > 1 ? 2.0 * i / (n - 1) - 1 : 0, o = fabs(k), len = T.len * (1 - T.step * pow(o, 1.1) - T.fork * (1 - o)),
    w = T.wide * (fine ? 1 : 1.7);
    const int s = k < 0 ? -1 : 1; Put a{T.at.clone().add({0, -o * T.wide * 0.09, o * T.wide * 0.35}), o * T.closed}, z{T.at.clone().add({0, -o * T.wide * 0.09,
      o * T.wide * 0.8}), o * T.spread};
    feather(g, {len, w, 0.42, T.tip, 0, 0.03, 0, fine ? 7 : 3}, a, z, 4, T.at.y, T.at.x, s, [&](double t, double, bool up) { return T.paint(t, o, up); }); }
}
static void part(Geo& g, int p, double y, double k, const std::function<V(const V&)>& other = nullptr, double turn = 0) {   // which joint this shape hangs from, and where it goes
  g.each([&](Vtx& v) { v.uv[0] = (float)(p * 10 + y); v.uv[1] = (float)k; const V q = other ? other({v.p[0], v.p[1], v.p[2]}) : V{v.p[0], v.p[1], v.p[2]}; v.ex[0] = (float)q.x;
    v.ex[1] = (float)q.y; v.ex[2] = (float)q.z;
    v.ex[3] = (float)turn; }); }
static double weigh(double x, double w) { return x + 10 * round(clamp(w, 0, 1) * 100); }
struct Leg { V hip; double thighR, shin, shinTilt, tarsus, tarsusTilt, r; double toe, claw, flex = 0; int back = 1; Color skin, talon, down; double tuck, tuckX, tuckY, pitch;
  bool web = false; };
// The leg stands with the hip at `hip`: a feathered shin, the bare tarsus, then the toes. Tilts are degrees from straight down, forwards positive. In flight it turns by
// `tuck` degrees about the hip and shifts, to trail behind (heron) or fold away into the belly feathers (songbird).
static V addLeg(Geo& soft, Geo& hard, const Leg& L, bool fine) {
  V foot; for (int s : {1, -1}) {
    const V hip{L.hip.x, L.hip.y, s * L.hip.z}, knee = hip.clone().add({sin(L.shinTilt * DEG) * L.shin, -cos(L.shinTilt * DEG) * L.shin, 0}),
      sole = knee.clone().add({sin(L.tarsusTilt * DEG) * L.tarsus, -cos(L.tarsusTilt * DEG) * L.tarsus, 0});
    const double cp = cos(L.pitch * DEG), sp = sin(L.pitch * DEG); auto lean = [=](const V& p) { const double x = p.x - hip.x, y = p.y - hip.y;
      return V{hip.x + x * cp + y * sp, hip.y - x * sp + y * cp, p.z}; };
    foot = lean(sole.clone().add({0, -L.r * 1.2, 0})); foot.z = 0; const double a = (L.tuck + L.pitch) * DEG;
      auto away = [=](const V& p) { const double x = p.x - hip.x, y = p.y - hip.y;
      return V{hip.x + L.tuckX + x * cos(a) - y * sin(a), hip.y + L.tuckY + x * sin(a) + y * cos(a), p.z * 0.8}; }; const V so = lean(sole), sa = away(so);
      const double b = a - 88 * DEG; auto trail = [=](const V& p) { const double x = p.x - so.x, y = p.y - so.y;
      return V{sa.x + x * cos(b) - y * sin(b), sa.y + x * sin(b) + y * cos(b), p.z * 0.8}; };
    const int n = fine ? 8 : 4; auto put = [&](Geo& to, Geo q, const Color& c, bool toes = false) { q.tint(c);
      q.each([&](Vtx& v) { const V p = lean({v.p[0], v.p[1], v.p[2]}), m = lean({hip.x + v.n[0], hip.y + v.n[1], 0}); v.p[0] = (float)p.x; v.p[1] = (float)p.y;
      v.n[0] = (float)(m.x - hip.x); v.n[1] = (float)(m.y - hip.y); });
      if (toes) part(q, 2, hip.y, hip.x, trail, b); else part(q, 2, hip.y, hip.x, away, a); to.append(q); };
    put(soft, sweep({{hip, L.thighR, L.thighR}, {hip.clone().lerp(knee, 0.5), L.thighR * 0.8, L.thighR * 0.85}, {hip.clone().lerp(knee, 0.92), L.r * 1.9, L.r * 1.9}, {knee,
      L.r * 1.1, L.r * 1.1}}, n), L.down);
    put(hard, sweep({{knee.clone().lerp(hip, 0.12), L.r, L.r}, {knee, L.r * 1.35, L.r * 1.35}, {knee.clone().lerp(sole, 0.12), L.r, L.r}, {knee.clone().lerp(sole, 0.88),
      L.r * 0.92, L.r}, {sole, L.r * 1.3, L.r * 1.3}}, n), L.skin);
    const int front = L.back == 2 ? 2 : 3; for (int k = 0; k < front + L.back; k++) { const bool rear = k >= front;
      const double fan = rear ? (L.back == 2 ? 180 + (k == front ? 22 : -22) : 180) : front == 2 ? (k ? -16 : 16) : (k - 1) * 34.0;
      const double len = L.toe * (rear ? (L.back == 2 ? 0.85 : 0.72) : front == 3 && k == 1 ? 1 : 0.8), ca = cos(fan * DEG), sa = sin(fan * DEG), g0 = L.flex;
        vector<Ring> toe, nail; const int m = fine ? 5 : 3; V p = sole;
      for (int i = 0; i < m; i++) { const double t = i / (double)(m - 1), dip = g0 * t;
        p = sole.clone().add({ca * len * t * cos(dip * 0.5), -L.r * 0.35 - len * (g0 > 0 ? sin(dip * 0.5) * t : 0), sa * len * t});
        const double r = L.r * lerp(0.95, 0.55, t) * (i % 2 ? 1.12 : 0.95); toe.push_back({p, r, r}); }
      put(hard, sweep(toe, fine ? 6 : 4), L.skin, true); if (!fine) continue; const double cl = L.claw;
        for (int i = 0; i < 4; i++) { const double t = i / 3.0, d = g0 * 0.5 + t * 1.3;
        nail.push_back({p.clone().add({ca * cl * sin(t * 1.1) / 0.9, -cl * (d > 0 ? t * t * 0.7 : 0), sa * cl * sin(t * 1.1) / 0.9}), L.r * 0.5 * (1.02 - t),
        L.r * 0.55 * (1.02 - t)}); }
      put(hard, sweep(nail, 5), L.talon, true); }
    if (L.web) put(hard, sweep({{sole, L.r, L.r * 0.4}, {sole.clone().add({L.toe * 0.35, -L.r * 0.5, 0}), L.toe * 0.24, L.r * 0.25}, {sole.clone().add({L.toe * 0.72,
      -L.r * 0.5, 0}), L.toe * 0.40, L.r * 0.15},
      {sole.clone().add({L.toe * 0.88, -L.r * 0.5, 0}), L.toe * 0.2, L.r * 0.1}}, 8), L.skin, true); }
  return foot;
}
// cut: the plane between the body's mesh and the finer one of the head
struct Skin { vector<Ball> body; double cell, headCell, blend; V cut, cutN; V neck; double bend; std::function<Color(const V&, const V&)> coat; };
static void addSkin(Geo& g, const Skin& k, bool fine) {
  const V n = k.cutN.clone().normalize(); auto side = [&](const V& p) { return p.clone().sub(k.cut).dot(n); };
  Geo b = blobMesh(k.body, k.cell * (fine ? 1.5 : 3.6), k.blend, k.coat, [&](const V& p) { return side(p) - k.cell * 1.5; }), h = blobMesh(k.body,
    k.headCell * (fine ? 1.35 : 3.6), k.blend, k.coat, [&](const V& p) { return -side(p); });
  auto turnWith = [&](Geo& q) { q.each([&](Vtx& v) { const double w = smooth(-k.bend * 1.9, k.bend * 1.25, side({v.p[0], v.p[1], v.p[2]})); v.uv[0] = (float)(30 + k.neck.y);
    v.uv[1] = (float)weigh(k.neck.x, w); for (int i = 0; i < 3; i++) v.ex[i] = v.p[i]; v.ex[3] = 0; }); };
  turnWith(b); turnWith(h); g.append(b); g.append(h);
}
static void headPart(Geo& to, Geo q, const Skin& k) { part(q, 3, k.neck.y, weigh(k.neck.x, 1)); to.append(q); }
// look: degrees the eye faces forwards
static void eyes(Geo& hard, const Skin& k, const V& at, double r, double look, const Color& iris, const Color& rim, bool fine, double pupil = 0.5) {
  for (int s : {1, -1}) { Geo e = gSphere(r, fine ? 14 : 6, fine ? 12 : 5).rotX(PI / 2);
    e.each([&](Vtx& v) { const double a = acos(clamp(v.p[1] * 0 + v.p[2] / r, -1, 1)); Color c = a < pupil ? Color(0.004, 0.004, 0.005) : a < 1.05 ? iris : rim;
    v.c[0] = (float)c.r; v.c[1] = (float)c.g; v.c[2] = (float)c.b; });
    e.rotY(look * DEG); if (s < 0) { e.each([](Vtx& v) { v.p[2] = -v.p[2]; v.n[2] = -v.n[2]; });
      for (size_t i = 0; i + 2 < e.i.size(); i += 3) std::swap(e.i[i + 1], e.i[i + 2]); } e.translate(at.x, at.y, s * at.z); headPart(hard, e, k); }
}

// ================================================================= the kinds
static Color vary(Color c, const V& p, double much, double fine) { return c.scale(1 - much + 2 * much * (0.5 + 0.5 * vnoise(p.x * fine + p.y * fine * 0.7,
  p.z * fine - p.y * fine * 0.6))); }
static Color mixed(Color a, const Color& b, double t) { return a.lerp(b, clamp(t, 0, 1)); }
struct Parts { Skin skin; Wing wing; Tail tail; Leg leg; std::function<void(Geo& soft, Geo& hard, bool fine)> extra; };
static BirdModel assemble(const Parts& P, bool fine) {
  BirdModel m; addSkin(m.soft, P.skin, fine); addWing(m.soft, P.wing, Flank(P.skin.body, P.leg.hip.z * 2.4, P.tail.at, P.tail.wide * 0.7), fine); addTail(m.soft, P.tail, fine);
  m.foot = addLeg(m.soft, m.hard, P.leg, fine); P.extra(m.soft, m.hard, fine); return m;
}
static std::function<Color(double, double, bool)> plainTail(const Color& c, const Color& under) { return [=](double, double, bool up) { return up ? c : under; }; }
static Color painted(Geo& g, const std::function<Color(const V&)>& f) { g.each([&](Vtx& v) { const Color c = f({v.p[0], v.p[1], v.p[2]}); v.c[0] = (float)c.r;
  v.c[1] = (float)c.g; v.c[2] = (float)c.b; }); return {}; }

// European robin (Erithacus rubecula): 14 cm, half span 11.2 cm, a round body on thin legs, orange face and breast edged with blue-grey
static Parts robin() {
  Parts P; const Color back = C(0x6b5a41), orange = C(0xd9682a), grey = C(0x7d7d72), belly = C(0xe9e2d2), flank = C(0xb99c72);
  P.skin = {{{{-0.030, 0.0005, 0}, {0.004, -0.004, 0}, 0.0125, 0.0205}, {{0.004, -0.007, 0}, {0.018, -0.0040, 0}, 0.0195, 0.0178}, {{-0.040, 0.003, 0}, {-0.03, 0.001, 0}, 0.006,
    0.011}, {{0.018, 0.001, 0}, {0.0275, 0.0120, 0}, 0.0172, 0.0136},
    {{0.027, 0.0165, 0}, {0.0315, 0.0165, 0}, 0.0125, 0.0112}}, 0.0019, 0.0009, 0.0035, {0.018, 0.005, 0}, {1, 0.7, 0}, {0.016, 0.006, 0}, 0.008,
    [=](const V& p, const V& n) { const double z = fabs(p.z); Color c = mixed(back, flank, smooth(0.1, -0.35, n.y));
      c = mixed(c, belly, smooth(-0.25, -0.65, n.y) * smooth(0.016, 0.004, z + (p.x > -0.02 ? 0 : 0.002)));
      const double face = 0.0215 - p.y + (p.x - 0.0285) * 1.15, breast = p.x + 0.004 - z * 0.25, low = 0.0165 - p.y + (p.x - 0.016) * 0.9;
        const double o = std::min(p.x > 0.022 ? face : low, breast) + 0.0012 * vnoise(p.x * 900, p.y * 900 + p.z * 500);
      c = mixed(c, grey, smooth(-0.0055, -0.0015, o)); c = mixed(c, orange, smooth(-0.0008, 0.0012, o)); return vary(c, p, 0.10, 420); }};
  Wing& w = P.wing; w.y0 = 0.007; w.z0 = 0.0125; w.arm = 0.031; w.fwd = 0.010; w.elz = 0.015; w.elx = 0.009; w.hand = 0.015; w.handOut = 62; w.nP = 10; w.nS = 6; w.nT = 3;
    w.lenS = 0.041; w.lenT = 0.034; w.lenP0 = 0.043; w.lenP = 0.057;
  w.lenPn = 0.036; w.peak = 0.66; w.out0 = 14; w.out1 = 76; w.wideP = 0.0105; w.wideS = 0.0115; w.tip = 0.4; w.notch = 0.25; w.foldX = 0.010; w.foldZ = 0.017; w.foldArm = 20;
    w.foldTilt = 14;
  const Color fl = C(0x6e5c44), edge = C(0x957d58), un = C(0x9c958a);
    w.primary = w.secondary = w.tertial = [=](double t, double side, bool up) { return up ? mixed(fl, edge, side < -0.5 ? 0.8 : side < 0.5 ? 0.25 : 0) : mixed(un, belly,
    0.15 * (1 - t)); };
  w.covert = [=](double row, double s, double t, bool) { if (row < 0) return mixed(C(0xc9b596), belly, 0.3); Color c = mixed(fl, back, 0.5 + 0.5 * row);
    return row < 0.1 && s < 1 ? mixed(c, C(0xa88a58), 0.6 * smooth(0.9, 1, t)) : mixed(c, edge, 0.35 * t); };
  P.tail = {{-0.030, 0.004, 0}, 12, 0.058, 0.0092, 0.03, 0.25, 15, 1.2, 0.03, [=](double, double, bool up) { return up ? mixed(fl, edge, 0.25) : un; }};
  P.leg = {{-0.002, -0.014, 0.008}, 0.0062, 0.017, -30, 0.0255, 14, 0.00075, 0.0165, 0.005, 1.0, 1, C(0x5a3f2c), C(0x33261c), C(0xc7b591), -84, 0.014, 0.007, 32};
  const Skin k = P.skin; P.extra = [=](Geo&, Geo& hard, bool fine) { const int n = fine ? 8 : 5; const Color dark = C(0x2c241d);
    headPart(hard, sweep({{{0.0385, 0.0162, 0}, 0.0024, 0.0019}, {{0.0435, 0.0160, 0}, 0.0016, 0.0014}, {{0.0485, 0.0152, 0}, 0.0009, 0.0009}, {{0.0525, 0.0140, 0}, 0.0003,
      0.0004}}, n).tint(dark), k);
    headPart(hard, sweep({{{0.0380, 0.0147, 0}, 0.0021, 0.0012}, {{0.0440, 0.0146, 0}, 0.0013, 0.0009}, {{0.0512, 0.0138, 0}, 0.0004, 0.0004}}, n).tint(mixed(dark, C(0x6b5540),
      0.4)), k);
    eyes(hard, k, {0.0345, 0.0185, 0.0097}, 0.0033, 14, C(0x1d120a), C(0x57402a), fine, 0.9); };
  return P;
}

// Scarlet macaw (Ara macao): 87 cm with its tail, span about 1.05 m; the tail is half of it
static Parts macaw() {
  Parts P; const Color red = C(0xc8180e), blue = C(0x1c3fa0), sky = C(0x4a94d2), gold = C(0xf0b41c), white = C(0xe8ddd2), under = C(0x8c1c10), olive = C(0xa8741c),
    green = C(0x3f8a3a);
  P.skin = {{{{-0.10, 0.002, 0}, {0.03, -0.012, 0}, 0.036, 0.056}, {{0.03, -0.012, 0}, {0.05, -0.006, 0}, 0.055, 0.048}, {{-0.155, 0.008, 0}, {-0.10, 0.002, 0}, 0.02, 0.034},
    {{0.06, 0.012, 0}, {0.11, 0.042, 0}, 0.042, 0.037},
    {{0.115, 0.052, 0}, {0.140, 0.050, 0}, 0.037, 0.031}}, 0.0055, 0.0026, 0.012, {0.075, 0.018, 0}, {1, 0.5, 0}, {0.07, 0.015, 0}, 0.028,
    [=](const V& p, const V& n) { Color c = red; c = mixed(c, sky, smooth(-0.085, -0.125, p.x) * smooth(-0.5, 0.1, n.y));
      const double dx = (p.x - 0.140) / 0.030, dy = (p.y - 0.040) / 0.027, d = hypot(dx + dy * 0.35, dy);
      if (fabs(p.z) > 0.012) { const double line = 0.5 + 0.5 * sin(p.y * 1500 - p.x * 500);
        c = mixed(c, mixed(white, red, p.y < 0.043 && line > 0.86 ? 0.55 : 0), smooth(1.06, 0.94, d)); } return vary(c, p, 0.10, 110); }};
  Wing& w = P.wing; w.y0 = 0.030; w.z0 = 0.036; w.arm = 0.165; w.fwd = 0.045; w.elz = 0.075; w.elx = 0.045; w.hand = 0.085; w.handOut = 60; w.nP = 10; w.nS = 10; w.nT = 3;
    w.lenS = 0.165; w.lenT = 0.13; w.lenP0 = 0.19; w.lenP = 0.30;
  w.lenPn = 0.22; w.peak = 0.75; w.out0 = 12; w.out1 = 74; w.wideP = 0.040; w.wideS = 0.038; w.tip = 0.45; w.notch = 0.45; w.foldX = 0.050; w.foldZ = 0.062; w.foldArm = 22;
    w.foldTilt = 9;
  w.primary = w.secondary = [=](double t, double side, bool up) { return up ? mixed(blue, C(0x122a6e), side > 0.5 ? 0.6 : 0.1) : mixed(under, C(0xc07a22), 0.35 + 0.35 * t); };
  w.tertial = [=](double t, double, bool up) { return up ? mixed(blue, green, 0.35 * (1 - t)) : under; };
  w.covert = [=](double row, double s, double t, bool) { if (row < 0) return mixed(red, C(0xe06a1a), 0.3);
    if (s > 1) return row < 0.2 ? blue : row < 0.5 ? mixed(blue, green, 0.4) : red;
    if (row < 0.25) return mixed(gold, green, smooth(0.86, 1, t) * 0.7); if (row < 0.45) return mixed(gold, green, smooth(0.80, 1, t) * 0.8);
      return row < 0.65 ? mixed(gold, red, 0.55) : red; };
  P.tail = {{-0.145, 0.008, 0}, 12, 0.47, 0.034, 0.68, 0.7, 9, 0.5, 0, [=](double t, double o, bool up) { if (!up) return mixed(C(0xa8301a), olive, 0.25);
    return mixed(o > 0.6 ? blue : red, blue, smooth(0.86, 0.99, t) * 0.9); }};
  P.leg = {{-0.045, -0.034, 0.022}, 0.021, 0.045, -18, 0.028, 26, 0.0048, 0.046, 0.013, 1.3, 2, C(0x37322f), C(0x15120f), red, -84, 0.0, 0.012, 54};
  const Skin k = P.skin; P.extra = [=](Geo& soft, Geo& hard, bool fine) { const int n = fine ? 14 : 6; (void)soft;
    Geo up = sweep({{{0.146, 0.052, 0}, 0.0165, 0.0225}, {{0.162, 0.055, 0}, 0.0150, 0.0225}, {{0.180, 0.050, 0}, 0.0125, 0.0205}, {{0.193, 0.037, 0}, 0.0098, 0.0165},
      {{0.199, 0.020, 0}, 0.0068, 0.0110}, {{0.198, 0.004, 0}, 0.0040, 0.0060}, {{0.193, -0.007, 0}, 0.0012, 0.0016}}, n);
    painted(up, [=](const V& p) { return mixed(C(0xe9dcc0), C(0x17130f), std::max(smooth(0.026, 0.010, p.y) * smooth(0.165, 0.180, p.x), smooth(0.157, 0.150,
      p.x) * smooth(0.040, 0.030, p.y))); }); headPart(hard, up, k);
    headPart(hard, sweep({{{0.138, 0.018, 0}, 0.0145, 0.0125}, {{0.156, 0.013, 0}, 0.0130, 0.0125}, {{0.172, 0.014, 0}, 0.0095, 0.0085}, {{0.182, 0.020, 0}, 0.0060, 0.0030}},
      n).tint(C(0x14110f)), k);
    eyes(hard, k, {0.139, 0.0555, 0.0318}, 0.0070, 10, C(0xd9b638), C(0x3a322c), fine, 0.60); };
  return P;
}

// Toco toucan (Ramphastos toco): a black bird of 58 cm, a third of it bill; short round wings that can hardly hold it up
static Parts toucan() {
  Parts P; const Color black = C(0x121212), white = C(0xeeeadf), orange = C(0xf08a16), red = C(0xc02418), skin = C(0xf07818), blue = C(0x2450b8);
  P.skin = {{{{-0.080, 0.000, 0}, {0.020, -0.008, 0}, 0.031, 0.047}, {{0.020, -0.008, 0}, {0.045, 0.000, 0}, 0.046, 0.041}, {{-0.115, 0.006, 0}, {-0.08, 0, 0}, 0.017, 0.030},
    {{0.050, 0.015, 0}, {0.085, 0.040, 0}, 0.037, 0.033},
    {{0.090, 0.047, 0}, {0.112, 0.047, 0}, 0.0325, 0.0290}}, 0.0050, 0.0022, 0.010, {0.060, 0.012, 0}, {1, 0.5, 0}, {0.055, 0.012, 0}, 0.024, [=](const V& p, const V& n) {
      Color c = black;
      const double bib = std::max(fabs(p.z) * 0.9 + (p.y - 0.034) * 1.15, 0.040 - p.x - (p.y < 0 ? 0 : p.y) * 0.2); c = mixed(c, white, smooth(0.0025, -0.0025, bib));
        if (p.x < -0.075) c = mixed(c, n.y > 0 ? white : red, smooth(-0.078, -0.088, p.x) * smooth(0.25, 0.6, fabs(n.y)));
      const double d = hypot(p.x - 0.116, (p.y - 0.056) * 0.95) + 0.001 * vnoise(p.x * 700, p.y * 700); if (fabs(p.z) > 0.012) { c = mixed(c, skin, smooth(0.0165, 0.0150, d));
        c = mixed(c, blue, smooth(0.0088, 0.0078, d)); } return vary(c, p, 0.08, 120); }};
  Wing& w = P.wing; w.y0 = 0.026; w.z0 = 0.032; w.arm = 0.10; w.fwd = 0.028; w.elz = 0.05; w.elx = 0.032; w.hand = 0.062; w.handOut = 58; w.nP = 10; w.nS = 10; w.nT = 3;
    w.lenS = 0.125; w.lenT = 0.10; w.lenP0 = 0.135; w.lenP = 0.165;
  w.lenPn = 0.105; w.peak = 0.55; w.out0 = 12; w.out1 = 74; w.wideP = 0.034; w.wideS = 0.032; w.tip = 0.5; w.notch = 0.3; w.foldX = 0.040; w.foldZ = 0.050; w.foldArm = 22;
    w.foldTilt = 14;
  w.primary = w.secondary = w.tertial = [=](double, double side, bool up) { return up ? mixed(black, C(0x2a2622), side > 0.5 ? 0.5 : 0) : C(0x1f1d1b); };
    w.covert = [=](double, double, double t, bool) { return mixed(black, C(0x24211f), t * 0.5); };
  P.tail = {{-0.110, 0.010, 0}, 10, 0.155, 0.030, 0.12, 0.45, 13, 1.0, 0, plainTail(black, C(0x1c1a19))};
  P.leg = {{-0.020, -0.030, 0.018}, 0.018, 0.045, -22, 0.052, 16, 0.0040, 0.036, 0.011, 1.2, 2, C(0x51647c), C(0x1c1c1e), black, -86, 0.01, 0.014, 40};
  const Skin k = P.skin; P.extra = [=](Geo&, Geo& hard, bool fine) { const int n = fine ? 16 : 6;
    auto bill = [=](const V& p) { const double base = p.x - 0.141 - (p.y - 0.045) * 0.10, dx = (p.x - 0.292) / 0.042, dy = (p.y - 0.034 + (p.x - 0.292) * 0.62) / 0.021;
      Color c = mixed(orange, C(0xf7b52a), smooth(0.075, 0.045, p.y) * 0.7);
        c = mixed(c, C(0xe0561a), smooth(0.060, 0.078, p.y) * 0.7 + smooth(0.026, 0.016, p.y) * smooth(0.22, 0.17, p.x) * 0.5);
      c = mixed(c, C(0x16100c), smooth(0.0045, 0.0030, base)); return mixed(c, C(0x14100d), smooth(1.10, 0.92, hypot(dx, dy)) * (p.x > 0.20 ? 1 : 0)); };
    Geo up = sweep({{{0.128, 0.055, 0}, 0.0165, 0.0225}, {{0.1445, 0.0565, 0}, 0.0172, 0.0235}, {{0.1465, 0.0567, 0}, 0.0172, 0.0236}, {{0.170, 0.0590, 0}, 0.0165, 0.0230},
      {{0.200, 0.0590, 0}, 0.0155, 0.0215}, {{0.230, 0.0555, 0}, 0.0140, 0.0195}, {{0.255, 0.0500, 0}, 0.0125, 0.0175},
      {{0.280, 0.0410, 0}, 0.0105, 0.0150}, {{0.302, 0.0270, 0}, 0.0078, 0.0115}, {{0.315, 0.0110, 0}, 0.0048, 0.0070}, {{0.319, -0.0020, 0}, 0.0016, 0.0020}}, n); painted(up,
        bill); headPart(hard, up, k);
    Geo low = sweep({{{0.126, 0.028, 0}, 0.0155, 0.0110}, {{0.1445, 0.0285, 0}, 0.0160, 0.0115}, {{0.1465, 0.0286, 0}, 0.0160, 0.0115}, {{0.180, 0.0310, 0}, 0.0145, 0.0105},
      {{0.220, 0.0310, 0}, 0.0125, 0.0092}, {{0.260, 0.0255, 0}, 0.0100, 0.0075}, {{0.290, 0.0150, 0}, 0.0066, 0.0050},
      {{0.305, 0.0050, 0}, 0.0025, 0.0020}}, n); painted(low, bill); headPart(hard, low, k); eyes(hard, k, {0.1165, 0.0560, 0.0262}, 0.0062, 8, C(0x2a1a0e), C(0x1d3f8c), fine,
        0.7); };
  return P;
}

// Turkey vulture (Cathartes aura): 70 cm, span 1.75 m, brown-black above, silver flight feathers below, a small bare red head
static Parts vulture() {
  Parts P; const Color dark = C(0x2c211b), edge = C(0x5a4636), silver = C(0xc6c0b8), red = C(0x9c3a32), ivory = C(0xe6dcc6);
  P.skin = {{{{-0.13, 0.002, 0}, {0.03, -0.012, 0}, 0.050, 0.074}, {{0.03, -0.012, 0}, {0.075, 0.000, 0}, 0.072, 0.056}, {{-0.20, 0.010, 0}, {-0.13, 0.002, 0}, 0.026, 0.047},
    {{0.085, 0.012, 0}, {0.120, 0.026, 0}, 0.050, 0.030},
    {{0.125, 0.030, 0}, {0.155, 0.038, 0}, 0.0195, 0.0170}, {{0.165, 0.042, 0}, {0.187, 0.041, 0}, 0.0195, 0.0160}}, 0.0075, 0.0026, 0.007, {0.105, 0.018, 0}, {1, 0.4, 0},
      {0.110, 0.022, 0}, 0.030, [=](const V& p, const V&) {
      const double ring = p.x + p.y * 0.35 - 0.137 + 0.004 * vnoise(p.y * 260, p.z * 260);
        Color c = mixed(vary(dark, p, 0.22, 60), edge, 0.25 * smooth(0.2, 0.9, vnoise(p.x * 45, p.z * 60 + p.y * 40)));
      const double fold = 0.5 + 0.5 * sin(p.x * 900 + 3 * vnoise(p.y * 300, p.z * 300));
        return mixed(c, mixed(red, C(0x6e211d), 0.45 * fold * smooth(0.19, 0.15, p.x)), smooth(-0.002, 0.003, ring)); }};
  Wing& w = P.wing; w.y0 = 0.036; w.z0 = 0.050; w.arm = 0.345; w.fwd = 0.075; w.elz = 0.16; w.elx = 0.09; w.hand = 0.145; w.handOut = 66; w.nP = 10; w.nS = 15; w.nT = 4;
    w.lenS = 0.23; w.lenT = 0.19; w.lenP0 = 0.30; w.lenP = 0.385;
  w.lenPn = 0.27; w.peak = 0.70; w.out0 = 10; w.out1 = 82; w.wideP = 0.066; w.wideS = 0.050; w.tip = 0.35; w.notch = 0.85; w.foldX = 0.062; w.foldZ = 0.085; w.foldArm = 20;
    w.foldTilt = 14;
  w.primary = w.secondary = [=](double t, double side, bool up) { return up ? mixed(dark, edge, side < -0.5 ? 0.35 : 0.05) : mixed(silver, C(0x5f5853), smooth(0.75, 1,
    t) * 0.6); }; w.tertial = [=](double, double, bool up) { return up ? mixed(dark, edge, 0.3) : dark; };
  w.covert = [=](double row, double, double t, bool) { return row < 0 ? C(0x1d1613) : mixed(dark, edge, smooth(0.6, 1, t) * 0.7); }; w.covertLen = 0.40;
  P.tail = {{-0.195, 0.012, 0}, 12, 0.275, 0.050, 0.16, 0.4, 13, 1.3, 0, plainTail(dark, C(0x7d7670))};
  P.leg = {{-0.045, -0.045, 0.030}, 0.027, 0.085, -20, 0.066, 18, 0.0062, 0.058, 0.013, 0.7, 1, C(0xb98a80), C(0x1f1a18), dark, -88, 0.0, 0.018, 37};
  const Skin k = P.skin; P.extra = [=](Geo&, Geo& hard, bool fine) { const int n = fine ? 12 : 6;
    Geo up = sweep({{{0.188, 0.043, 0}, 0.0125, 0.0120}, {{0.200, 0.044, 0}, 0.0108, 0.0105}, {{0.212, 0.0445, 0}, 0.0090, 0.0095}, {{0.222, 0.042, 0}, 0.0078, 0.0090},
    {{0.231, 0.036, 0}, 0.0060, 0.0075},
      {{0.235, 0.027, 0}, 0.0036, 0.0045}, {{0.234, 0.020, 0}, 0.0010, 0.0012}}, n); painted(up, [=](const V& p) { return mixed(red, ivory, smooth(0.205, 0.214, p.x));
        }); headPart(hard, up, k);
    Geo low = sweep({{{0.186, 0.031, 0}, 0.0095, 0.0055}, {{0.205, 0.0315, 0}, 0.0075, 0.0042}, {{0.222, 0.0310, 0}, 0.0055, 0.0030}, {{0.229, 0.0300, 0}, 0.0020, 0.0012}}, n);
      painted(low, [=](const V& p) { return mixed(red, ivory, smooth(0.202, 0.212, p.x)); }); headPart(hard, low, k);
    eyes(hard, k, {0.1815, 0.0475, 0.0158}, 0.0052, 12, C(0x4a4540), C(0x6e211d), fine, 0.6); };
  return P;
}

// Kelp gull (Larus dominicanus): white, slate-black wings with a white hind edge, long narrow pointed wings
static Parts gull() {
  Parts P; const Color white = C(0xf0f0ec), slate = C(0x34363a), black = C(0x161617), yellow = C(0xe8b62a);
  P.skin = {{{{-0.13, 0.000, 0}, {0.02, -0.004, 0}, 0.034, 0.054}, {{0.02, -0.004, 0}, {0.055, 0.004, 0}, 0.053, 0.045}, {{-0.20, 0.008, 0}, {-0.13, 0, 0}, 0.016, 0.033},
    {{0.06, 0.015, 0}, {0.095, 0.036, 0}, 0.038, 0.030}, {{0.100, 0.042, 0}, {0.128, 0.041, 0}, 0.0300, 0.0235}},
    0.0065, 0.0040, 0.011, {0.065, 0.014, 0}, {1, 0.5, 0}, {0.065, 0.015, 0}, 0.026, [=](const V& p, const V& n) {
      return vary(mixed(white, slate, smooth(0.35, 0.60, n.y) * smooth(0.046, 0.034, p.x + 0.010 * vnoise(p.z * 160, 3)) * smooth(-0.190, -0.170, p.x)), p, 0.04, 80); }};
  Wing& w = P.wing; w.y0 = 0.028; w.z0 = 0.036; w.arm = 0.27; w.fwd = 0.085; w.elz = 0.12; w.elx = 0.065; w.hand = 0.12; w.handOut = 64; w.nP = 10; w.nS = 13; w.nT = 3;
    w.lenS = 0.135; w.lenT = 0.12; w.lenP0 = 0.15; w.lenP = 0.29;
  w.lenPn = 0.28; w.peak = 0.92; w.out0 = 10; w.out1 = 74; w.wideP = 0.036; w.wideS = 0.036; w.tip = 0.45; w.notch = 0.1; w.foldX = 0.038; w.foldZ = 0.056; w.foldArm = 18;
    w.foldTilt = 8;
  w.secondary = w.tertial = [=](double t, double, bool up) { return mixed(up ? slate : C(0xb9bbbd), white, smooth(0.80, 0.86, t)); };
    w.covert = [=](double row, double, double, bool) { return row < 0 ? white : slate; };
  w.primary = [=](double t, double, bool up) { return mixed(mixed(up ? slate : C(0xa9abad), black, smooth(0.35, 0.6, t)), white, smooth(0.955, 0.985, t)); };
  P.tail = {{-0.190, 0.010, 0}, 12, 0.150, 0.036, 0.04, 0.3, 12, 1.0, 0, plainTail(white, white)};
  P.leg = {{-0.030, -0.030, 0.022}, 0.018, 0.055, -16, 0.062, 8, 0.0042, 0.052, 0.006, 0.0, 1, C(0xb9b06a), black, white, -92, -0.01, 0.012, 6, true};
  const Skin k = P.skin; P.extra = [=](Geo&, Geo& hard, bool fine) { const int n = fine ? 10 : 5;
    headPart(hard, sweep({{{0.143, 0.043, 0}, 0.0085, 0.0082}, {{0.165, 0.042, 0}, 0.0065, 0.0072}, {{0.185, 0.041, 0}, 0.0052, 0.0068}, {{0.197, 0.037, 0}, 0.0036, 0.0055},
    {{0.203, 0.030, 0}, 0.0010, 0.0014}}, n).tint(yellow), k);
    Geo low = sweep({{{0.142, 0.032, 0}, 0.0072, 0.0045}, {{0.168, 0.031, 0}, 0.0055, 0.0042}, {{0.184, 0.0305, 0}, 0.0045, 0.0050}, {{0.198, 0.031, 0}, 0.0012, 0.0012}}, n);
      painted(low, [=](const V& p) { return mixed(yellow, C(0xc8281a), smooth(0.0085, 0.0060, hypot(p.x - 0.184, (p.y - 0.028) * 0.9))); });
    headPart(hard, low, k); eyes(hard, k, {0.1265, 0.0480, 0.0242}, 0.0054, 14, C(0xd9cf90), C(0xc2402a), fine, 0.72); };
  return P;
}

// Ruby-throated hummingbird (Archilochus colubris): 8.5 cm with its bill; the wing is nearly all hand
static Parts hummingbird() {
  Parts P; const Color green = C(0x2c5233), gold = C(0x66702f), pale = C(0xd8d6cc), ruby = C(0xb80f28), dark = C(0x2b2a2c);
  P.skin = {{{{-0.0180, 0.0002, 0}, {0.0030, -0.0010, 0}, 0.0056, 0.0084}, {{0.0030, -0.0010, 0}, {0.0080, 0.0008, 0}, 0.0083, 0.0076}, {{-0.0250, 0.0012, 0}, {-0.0180, 0.0002,
    0}, 0.0028, 0.0054}, {{0.0100, 0.0038, 0}, {0.0145, 0.0070, 0}, 0.0068, 0.0061},
    {{0.0160, 0.0086, 0}, {0.0192, 0.0084, 0}, 0.0063, 0.0052}}, 0.0010, 0.00045, 0.0018, {0.0095, 0.0025, 0}, {1, 0.6, 0}, {0.010, 0.004, 0}, 0.0042, [=](const V& p, const V& n) {
      const double scale = pow(vnoise(p.x * 1500, p.y * 1500 + p.z * 1100), 2); Color c = mixed(green, gold, scale * 0.8); c = mixed(c, pale, smooth(-0.10, -0.40, n.y));
        c = mixed(c, mixed(green, pale, 0.5), smooth(-0.05, -0.3, n.y) * smooth(-0.55, -0.35, n.y) * 0.6);
      const double throat = std::max((p.y - 0.0062) - (p.x - 0.019) * 0.25, 0.0098 - p.x + fabs(p.z) * 0.25);
        return mixed(c, mixed(ruby, C(0x3c0510), scale), smooth(0.0004, -0.0004, throat)); }};
  Wing& w = P.wing; w.y0 = 0.0035; w.z0 = 0.0060; w.arm = 0.0085; w.fwd = 0.0020; w.elz = 0.0045; w.elx = 0.0035; w.hand = 0.0090; w.handOut = 72; w.nP = 10; w.nS = 6;
    w.nT = 1; w.lenS = 0.0105; w.lenT = 0.008; w.lenP0 = 0.0110; w.lenP = 0.0345;
  w.lenPn = 0.0335; w.peak = 0.95; w.out0 = 10; w.out1 = 78; w.wideP = 0.0064; w.wideS = 0.0054; w.tip = 0.4; w.notch = 0; w.foldX = 0.0060; w.foldZ = 0.0065; w.foldArm = 25;
    w.foldTilt = 3;
  w.primary = w.secondary = w.tertial = [=](double, double side, bool) { return mixed(dark, C(0x55504f), side > 0.5 ? 0.5 : 0.1); };
    w.covert = [=](double row, double s, double, bool) { return row < 0 ? mixed(green, pale, 0.4) : s > 1 ? dark : green; };
  P.tail = {{-0.0235, 0.0014, 0}, 10, 0.0270, 0.0062, 0.05, 0.3, 14, 1.5, 0.28, [=](double, double o, bool up) { return up && o < 0.3 ? green : C(0x1a191c); }};
  P.leg = {{-0.0040, -0.0065, 0.0028}, 0.0018, 0.0040, -20, 0.0045, 15, 0.00035, 0.0050, 0.0018, 0.9, 1, C(0x1e1a19), C(0x141212), pale, -80, 0.004, 0.0030, 43};
  const Skin k = P.skin; P.extra = [=](Geo&, Geo& hard, bool fine) { const int n = fine ? 8 : 4;
    headPart(hard, sweep({{{0.0225, 0.0080, 0}, 0.0014, 0.0012}, {{0.0265, 0.0079, 0}, 0.0008, 0.0008}, {{0.0350, 0.0077, 0}, 0.0006, 0.0006}, {{0.0410, 0.0074, 0}, 0.0002,
    0.0002}}, n).tint(C(0x141213)), k);
    eyes(hard, k, {0.0190, 0.0097, 0.0051}, 0.0014, 12, C(0x100c0a), C(0x2b2622), fine, 0.95); };
  return P;
}

// Great egret (Ardea alba): 92 cm, span 1.5 m, all white; the neck is as long as the body, stands in an S and folds back on the shoulders to fly
static Parts egret() {
  Parts P; const Color white = C(0xf2f1ea), yellow = C(0xe9a81c), black = C(0x191817);
  P.skin = {{{{-0.17, 0.002, 0}, {0.01, -0.004, 0}, 0.040, 0.060}, {{0.01, -0.004, 0}, {0.070, 0.022, 0}, 0.058, 0.036}, {{0.070, 0.020, 0}, {0.112, 0.012, 0}, 0.030, 0.026},
    {{-0.25, 0.012, 0}, {-0.17, 0.002, 0}, 0.018, 0.038}}, 0.0085, 0.0060, 0.012, {9, 0, 0}, {1, 0, 0}, {0.03, 0, 0}, 0.01, [=](const V& p, const V&) {
    return vary(white, p, 0.03, 50); }};
  Wing& w = P.wing; w.y0 = 0.026; w.z0 = 0.042; w.arm = 0.33; w.fwd = 0.085; w.elz = 0.15; w.elx = 0.085; w.hand = 0.125; w.handOut = 60; w.nP = 10; w.nS = 15; w.nT = 4;
    w.lenS = 0.18; w.lenT = 0.17; w.lenP0 = 0.20; w.lenP = 0.29;
  w.lenPn = 0.22; w.peak = 0.70; w.out0 = 10; w.out1 = 72; w.wideP = 0.050; w.wideS = 0.044; w.tip = 0.45; w.notch = 0.35; w.foldX = 0.022; w.foldZ = 0.070; w.foldArm = 18;
    w.foldTilt = 12;
  w.primary = w.secondary = w.tertial = [=](double t, double side, bool up) { return mixed(up ? white : C(0xe2e1dc), C(0xcfcdc6), (side == 0 ? 0.35 : 0) + 0.15 * t); };
    w.covert = [=](double, double, double t, bool) { return mixed(white, C(0xdcdad2), 0.35 * (1 - t)); };
  P.tail = {{-0.240, 0.014, 0}, 12, 0.145, 0.034, 0.08, 0.4, 11, 1.0, 0, plainTail(white, C(0xe6e5df))};
  P.leg = {{-0.060, -0.030, 0.024}, 0.022, 0.175, -8, 0.160, 7, 0.0056, 0.082, 0.014, 0.1, 1, black, C(0x0e0d0c), white, -90, -0.02, 0.016, 26};
  // a place given forwards and up in the world, for a body that stands pitched up
  P.extra = [=](Geo& soft, Geo& hard, bool fine) { const double up = 0.45, cu = cos(up), su = sin(up);
    auto w2b = [=](double f, double u) { return V{0.070 + f * cu + u * su, 0.022 - f * su + u * cu, 0}; };
    const V stand[] = {{0.062, 0.006, 0}, w2b(0.040, 0.012), w2b(0.075, 0.050), w2b(0.083, 0.105), w2b(0.058, 0.165), w2b(0.032, 0.225), w2b(0.026, 0.285), w2b(0.040, 0.340),
      w2b(0.068, 0.368)};
    const V fly[] = {{0.062, 0.006, 0}, {0.108, 0.002, 0}, {0.150, -0.012, 0}, {0.186, 0.006, 0}, {0.178, 0.048, 0}, {0.140, 0.064, 0}, {0.118, 0.082, 0}, {0.130, 0.106, 0},
      {0.160, 0.112, 0}}; const double rr[] = {0.022, 0.027, 0.0225, 0.0185, 0.0160, 0.0145, 0.0135, 0.0132, 0.0138};
    const int n = fine ? 33 : 9, a = fine ? 12 : 6; auto curve = [](const V* c, double t) { const double f = clamp(t * 8, 0, 7.9999); const int i = (int)f;
      const double u = f - i; V o; const V &p0 = c[std::max(0, i - 1)], &p1 = c[i], &p2 = c[i + 1], &p3 = c[std::min(8, i + 2)];
      for (int k = 0; k < 3; k++) { const double A = (&p0.x)[k], B = (&p1.x)[k], D = (&p2.x)[k], E = (&p3.x)[k];
        (&o.x)[k] = 0.5 * (2 * B + (D - A) * u + (2 * A - 5 * B + 4 * D - E) * u * u + (3 * B - A - 3 * D + E) * u * u * u); } return o; };
    vector<Ring> s, f; for (int i = 0; i < n; i++) { const double t = i / (n - 1.0), q = t * 8; const int j = std::min(7, (int)q);
      const double r = lerp(rr[j], rr[j + 1], q - j); s.push_back({curve(stand, t), r * 0.92, r}); f.push_back({curve(fly, t), r * 0.92, r}); }
    Geo A = sweep(s, a), B = sweep(f, a); const V top = s.back().c, topF = f.back().c; double last = 0;
      for (size_t i = 0; i < A.v.size(); i++) { const int ring = (int)i == n * a ? 0 : std::min(n - 1, (int)i / a);
      /* the middle of the first end cap comes after all the rings, but belongs to the shoulders */
      auto dir = [&](const vector<Ring>& r) { const V d = r[std::min(n - 1, ring + 1)].c.clone().sub(r[std::max(0, ring - 1)].c); return atan2(d.y, d.x); };
      double turn = dir(f) - dir(s); while (turn - last > PI) turn -= TAU; while (turn - last < -PI) turn += TAU; last = turn; Vtx& v = A.v[i];
        for (int k = 0; k < 3; k++) { v.ex[k] = B.v[i].p[k]; } v.ex[3] = (float)turn; v.uv[0] = (float)(30 + top.y);
        v.uv[1] = (float)weigh(top.x, smooth(0.93, 1, ring / (n - 1.0)) * 0.6);
      v.c[0] = (float)white.r; v.c[1] = (float)white.g; v.c[2] = (float)white.b; } soft.append(A);
    auto head = [&](Geo& to, Geo q) { q.translate(top.x, top.y, 0);
      part(q, 3, top.y, weigh(top.x, 1), [=](const V& p) { return V{p.x - top.x + topF.x, p.y - top.y + topF.y, p.z}; }, 0); to.append(q); }; const int m = fine ? 10 : 5;
    head(soft, blobMesh({{{-0.004, 0.000, 0}, {0.030, 0.004, 0}, 0.0140, 0.0165}, {{0.030, 0.004, 0}, {0.052, 0.002, 0}, 0.0160, 0.0095}}, fine ? 0.0028 : 0.009, 0.004,
      [=](const V& p, const V&) { return mixed(white, C(0xc9c25a), smooth(0.043, 0.048, p.x) * smooth(0.010, 0.006, p.y)); }));
    head(hard, sweep({{{0.052, 0.0055, 0}, 0.0072, 0.0062}, {{0.080, 0.0045, 0}, 0.0056, 0.0050}, {{0.120, 0.0025, 0}, 0.0036, 0.0034}, {{0.155, 0.0005, 0}, 0.0016, 0.0017},
      {{0.169, -0.0005, 0}, 0.0003, 0.0004}}, m).tint(yellow));
    head(hard, sweep({{{0.050, -0.0035, 0}, 0.0066, 0.0042}, {{0.085, -0.0030, 0}, 0.0048, 0.0036}, {{0.130, -0.0022, 0}, 0.0026, 0.0022}, {{0.165, -0.0015, 0}, 0.0003,
      0.0003}}, m).tint(mixed(yellow, C(0xd9c040), 0.4)));
    for (int e : {1, -1}) { Geo q = gSphere(0.0046, fine ? 12 : 5, fine ? 10 : 4).rotX(PI / 2);
      painted(q, [=](const V& p) { const double c = fabs(p.z) / 0.0046; return c > 0.86 ? Color(0.004, 0.004, 0.005) : c > 0.5 ? C(0xf0d860) : C(0xc9c25a); });
      head(hard, q.translate(0.038, 0.0070, e * 0.0118)); } };
  return P;
}
CloseUp::How CloseUp::how = CloseUp::Behind; double CloseUp::reach = 1;
void CloseUp::take(std::vector<Geo> all) {
  for (size_t i = 0; i < to.size() && i < all.size(); i++) { *to[i] = std::move(all[i]); if (!to[i]->i.empty()) to[i]->upload(); } made = true; }
void CloseUp::want() { idle = 0; if (made || how == Never || job.valid()) return; if (how == AtOnce) take(make()); else job = std::async(std::launch::async, make); }
void CloseUp::tend() {
  if (job.valid() && job.wait_for(std::chrono::seconds(0)) == std::future_status::ready) take(job.get());
  if (made && ++idle > 150) { for (Geo* g : to) *g = Geo{}; made = false; }      // about two seconds: making it again takes a fiftieth of one
}
BirdModel birdModel(BirdKind k, bool fine) {
  switch (k) { case Macaw: return assemble(macaw(), fine); case Toucan: return assemble(toucan(), fine); case Egret: return assemble(egret(), fine);
    case Gull: return assemble(gull(), fine); case Vulture: return assemble(vulture(), fine); case Hummingbird: return assemble(hummingbird(), fine);
    default: return assemble(robin(), fine); }
}
