#include "foliage.h"

// The shapes come from their own generator, so that the seeded island is not disturbed.
struct Rng { uint32_t s; double operator()() { s = s * 1664525u + 1013904223u; return (s >> 8) / 16777216.0; } double in(double a, double b) { return a + (b - a) * (*this)(); } };

static uint32_t put(Geo& g, const V& p, const Color& c) {
  const uint32_t k = g.vert(p.x, p.y, p.z);
  g.v[k].c[0] = (float)c.r; g.v[k].c[1] = (float)c.g; g.v[k].c[2] = (float)c.b;
  return k;
}
// turn a closed shape (the triangles from index `from` on) so that its faces point outwards
static void outward(Geo& g, size_t from) {
  auto P = [&](uint32_t k) { return V{g.v[k].p[0], g.v[k].p[1], g.v[k].p[2]}; }; V c; double vol = 0; for (size_t i = from; i < g.i.size(); i++) c.add(P(g.i[i]));
    c.divideScalar((double)(g.i.size() - from));
  for (size_t i = from; i + 2 < g.i.size(); i += 3) { V x; x.crossVectors(P(g.i[i]).sub(c), P(g.i[i + 1]).sub(c)); vol += x.dot(P(g.i[i + 2]).sub(c)); }
  if (vol < 0) for (size_t i = from; i + 2 < g.i.size(); i += 3) std::swap(g.i[i + 1], g.i[i + 2]);
}
// rings of m points joined into a tube; a ring of one point is a tip
static void skin(Geo& g, const std::vector<std::vector<uint32_t>>& rings) {
  const size_t from = g.i.size();
  for (size_t i = 0; i + 1 < rings.size(); i++) {
    const auto &a = rings[i], &b = rings[i + 1]; const size_t m = std::max(a.size(), b.size());
    for (size_t j = 0; j < m; j++) {
      const size_t n = (j + 1) % m;
      if (b.size() > 1) g.tri(a[a.size() > 1 ? j : 0], b[n], b[j]);
      if (a.size() > 1) g.tri(a[j], a[n], b[b.size() > 1 ? n : 0]);
    }
  }
  outward(g, from);
}
static void addTube(Geo& g, const std::vector<V>& path, double r0, double r1, const Color& c, int sides) {
  std::vector<std::vector<uint32_t>> rings;
  for (size_t i = 0; i < path.size(); i++) {
    V t = path[std::min(i + 1, path.size() - 1)].clone().sub(path[i ? i - 1 : 0]).normalize(), x, y;
    x.crossVectors(t, fabs(t.x) < 0.9 ? V{1, 0, 0} : V{0, 0, 1}).normalize(); y.crossVectors(t, x);
    const double r = lerp(r0, r1, (double)i / (path.size() - 1)); std::vector<uint32_t> ring;
    for (int j = 0; j < sides; j++) { const double a = (double)j / sides * TAU;
      ring.push_back(put(g, path[i].clone().addScaledVector(x, cos(a) * r).addScaledVector(y, sin(a) * r), c)); }
    rings.push_back(ring);
  }
  skin(g, rings);
}
void addLeaf(Geo& g, const V& base, const V& dir, const V& side, double len, double width, double thick, double droop, const Color& c, int nr) {
  V n; n.crossVectors(dir, side).normalize(); Color rib = c, edge = c; rib.scale(0.72); edge.scale(1.12);
  auto at = [&](double t) { return base.clone().addScaledVector(dir, len * t).addScaledVector(n, -droop * t * t); };
  std::vector<std::vector<uint32_t>> rings{{put(g, base, rib)}};
  for (int i = 1; i <= nr; i++) {
    const double t = nr == 1 ? 0.42 : 0.28 + 0.4 * (i - 1) / (nr - 1), w = width / 2 * (nr == 1 ? 1 : sin(PI * pow(t, 0.8))); const V p = at(t);
    rings.push_back({put(g, p.clone().addScaledVector(side, w), edge), put(g, p.clone().addScaledVector(n, thick / 2), rib), put(g, p.clone().addScaledVector(side, -w),
        edge), put(g, p.clone().addScaledVector(n, -thick), rib)});
  }
  rings.push_back({put(g, at(1), edge)});
  for (size_t i = 0; i < rings.size(); i++) for (size_t j = 0; j < rings[i].size(); j++) {   // where each corner lies on the leaf: across, and from stalk to tip
    Vtx& q = g.v[rings[i][j]]; const double t = i == 0 ? 0 : i + 1 == rings.size() ? 1 : nr == 1 ? 0.42 : 0.28 + 0.4 * ((double)i - 1) / (nr - 1);
    q.uv[0] = rings[i].size() == 1 ? 0.5f : j == 0 ? 1.f : j == 2 ? 0.f : 0.5f; q.uv[1] = (float)t; }
  skin(g, rings);
}
static Color green(Rng& r, double h0, double h1, double s0, double s1, double l0, double l1) {
  Color c; const double h = r.in(h0, h1), s = r.in(s0, s1), l = r.in(l0, l1); return c.setHSL(h / 360, s / 100, l / 100).toLinear();
}
static V anyDir(Rng& r) { const double z = r.in(-1, 1), a = r.in(0, TAU), q = sqrt(1 - z * z); return {cos(a) * q, sin(a) * q, z}; }

Geo leafCluster(int detail) {
  Geo g; Rng r{4711}; const int n = detail ? 15 : 26; const double grow = detail ? 1.3 : 1;
  for (int i = 0; i < n; i++) {
    const V c{r.in(-0.4, 0.4), r.in(-0.4, 0.4), r.in(-0.2, 0.2)}; V d = anyDir(r), s; s.crossVectors(d, anyDir(r)).normalize();
    const double len = r.in(0.16, 0.37) * grow; addLeaf(g, c.clone().addScaledVector(d, -len / 2), d, s, len, len * 0.42, len * 0.07, len * 0.12, green(r, 95, 125, 45,
        65, 24, 42), detail ? 1 : 3);
  }
  return g.normals();
}
// Leaves sit in the outer shell of the ball, turned outward and a little down, darker toward the middle where less light gets in.
// Their normals lean toward the ball's own, so that the whole mass is lit as one soft body instead of as glitter.
Geo leafPuff(LeafKind k, int detail) {
  static const struct { int n[4]; double len[4], width, flat; } FORM[] = {{{460, 130, 30, 13}, {0.165, 0.32, 0.5, 0.7}, 0.46, 0}, {{340, 110, 27, 12}, {0.2, 0.36, 0.52, 0.72},
    0.54, 0}, {{420, 130, 30, 13}, {0.12, 0.3, 0.48, 0.66}, 0.34, 0.5}, {{190, 120, 28, 13}, {0.15, 0.34, 0.5, 0.7}, 0.6, 0}, {{560, 150, 28, 11}, {0.15, 0.3, 0.6, 0.75}, 0.24,
    0.72}};
  const auto& F = FORM[(int)k]; Geo g; Rng r{4711u + (uint32_t)k * 31}; const int n = F.n[detail]; const V down{0, -1, 0}, root{0, -0.55, 0}; const Color wood(0.22, 0.16, 0.11);
  auto shade = [](const V& at) { const double sh = smooth(0.15, 0.9, at.length()), d = (0.34 + 0.66 * sh) * (0.8 + 0.2 * at.y); return d; };
  auto leafAt = [&](const V& at, const V& out_, double len) {   // one leaf on its stalk, turned outward and a little down, darker toward the middle where less light gets in
    V dir = out_.clone().multiplyScalar(0.7).addScaledVector(down, r.in(0.05, 0.55)).addScaledVector(anyDir(r), 0.55), side; dir.y *= 1 - F.flat; dir.normalize();
    side.crossVectors(dir, V{0, 1, 0}.addScaledVector(anyDir(r), 0.45)).normalize(); const double w = len * F.width, dk = shade(at);
      Color c(dk * r.in(0.84, 1.14), dk * r.in(0.9, 1.1), dk * r.in(0.7, 1.05));
    const size_t from = g.v.size();
    if (k == LeafKind::Lobed && detail == 0) for (int j = -2; j <= 2; j++) { const double an = j * 0.62, l = len * (1 - 0.14 * abs(j));
      const V d = dir.clone().multiplyScalar(cos(an)).addScaledVector(side, sin(an)),
        s = side.clone().multiplyScalar(cos(an)).addScaledVector(dir, -sin(an)); addLeaf(g, at, d, s, l, l * 0.42, l * 0.04, l * 0.1, c, 1); }
    else if (k == LeafKind::Feathery && detail == 0) for (int j = -1; j <= 1; j++) { const V d = dir.clone().addScaledVector(side, j * 0.7).normalize(); V s;
      s.crossVectors(d, {0, 1, 0}).normalize();
        addLeaf(g, at, d, s, len, w * 0.7, len * 0.05, len * 0.08, c, 1); }
    else addLeaf(g, at, dir, side, len, w, len * 0.045, len * (k == LeafKind::Needle ? 0.05 : 0.2), c, detail ? 1 : k == LeafKind::Needle ? 1 : 2);
    for (size_t q = from; q < g.v.size(); q++) g.v[q].ex[0] = (float)(detail ? 0.75 : 0.5);
  };
  if (detail >= 2) {   // far off: a soft solid core with a few leaves breaking its outline
    Geo core = gIco(0); core.each([](Vtx& v) { const float kk = 0.5f + 0.16f * (float)hash2((int)(v.p[0] * 50), (int)(v.p[2] * 50 + v.p[1] * 90)), s = 0.36f + 0.2f * v.p[1];
      v.ex[0] = 1;
      for (float& c : v.p) c *= kk; v.c[0] = v.c[1] = v.c[2] = s; }); g.append(core);
    for (int i = 0; i < n; i++) { V at = anyDir(r); at.multiplyScalar(0.88 * pow(r.in(0.3, 1), 0.42)); leafAt(at, at.clone().normalize(), F.len[detail] * r.in(0.72, 1.2)); }
  } else {
    // Twigs grow from the point where the branch arrives and fork out through the ball. Every leaf hangs from one of them on its own short stalk.
    struct Spot { V p, d; }; std::vector<Spot> spots; const int mains = detail ? 5 : 7; const double tw = k == LeafKind::Needle ? 0.03 : 0.022;
    auto twig = [&](const V& from, const V& dir, double len, double r0, int depth, auto&& self) -> void {
      const V bend = dir.clone().addScaledVector(anyDir(r), 0.35).addScaledVector({0, 1, 0}, 0.15).normalize(), mid = from.clone().addScaledVector(dir, len * 0.5),
        end = mid.clone().addScaledVector(bend, len * 0.5);
      addTube(g, {from, mid, end}, r0, r0 * 0.45, wood, 3); for (int s = 0; s < (detail ? 3 : 6); s++) { const double u = r.in(0.3, 1);
        const V p = u < 0.5 ? from.clone().lerp(mid, u * 2) : mid.clone().lerp(end, u * 2 - 1); spots.push_back({p, (u < 0.5 ? dir : bend)}); }
      if (depth > 0) for (int f = 0; f < 2; f++) { const double u = r.in(0.35, 0.75); const V p = from.clone().lerp(mid, 1).lerp(end, u - 0.25);
        const V d = bend.clone().addScaledVector(anyDir(r), 0.9).normalize(); self(p, d, len * r.in(0.42, 0.6), r0 * 0.6, depth - 1, self); }
    };
    for (int m = 0; m < mains; m++) { V d = anyDir(r); d.y = fabs(d.y) * 0.8 + 0.25; d.normalize(); twig(root, d, r.in(0.75, 1.05), tw, detail ? 1 : 2, twig); }
    for (int i = 0; i < n; i++) {
      const Spot& s = spots[(size_t)(r() * spots.size())]; V out = s.p.clone().sub(root).addScaledVector(s.d, 0.6); if (out.lengthSq() < 1e-6) out = s.d; out.normalize();
        const double len = F.len[detail] * r.in(0.72, 1.2);
      V at = s.p; if (detail == 0) { const V stalk = s.p.clone().addScaledVector(out.clone().addScaledVector(anyDir(r), 0.5).normalize(), len * 0.22);
        addTube(g, {s.p, stalk}, 0.0035, 0.0025, Color(0.16, 0.2, 0.06), 3); at = stalk; }
      leafAt(at, out, len);
    }
  }
  g.normals(); g.each([](Vtx& v) { V m{v.n[0], v.n[1], v.n[2]}, o{v.p[0], v.p[1] + 0.15, v.p[2]}; if (o.lengthSq() < 1e-6 || v.ex[0] == 0) return;
    m.multiplyScalar(1 - v.ex[0]).addScaledVector(o.normalize(), v.ex[0]); if (m.lengthSq() < 1e-6) return; m.normalize();
    v.n[0] = (float)m.x; v.n[1] = (float)m.y; v.n[2] = (float)m.z; v.ex[0] = 0; });
  return g;
}
Geo twigBall(int detail) {   // what is left of a ball of leaves in winter
  Geo g; Rng r{815}; const Color c(0.2, 0.155, 0.12);
  if (detail) { for (int i = 0; i < 11; i++) { V d = anyDir(r); d.y = d.y * 0.6 + 0.35; addTube(g, {{0, -0.25, 0}, d.normalize()}, 0.035, 0.012, c, 3); } return g.normals(); }
  for (int i = 0; i < 34; i++) {
    V d = anyDir(r); d.y = d.y * 0.6 + 0.35; d.normalize(); const V m = d.clone().multiplyScalar(0.5), e = d.clone().multiplyScalar(r.in(0.8, 1.05)).addScaledVector(anyDir(r),
      0.15); addTube(g, {d.clone().multiplyScalar(0.12).add({0, r.in(-0.3, 0.2), 0}), m, e}, 0.015, 0.004, c, 3);
    for (int k = 0; k < 2; k++) { const V a = m.clone().lerp(e, r.in(0.1, 0.7)), b = a.clone().addScaledVector(d, 0.2).addScaledVector(anyDir(r), 0.22);
      addTube(g, {a, b}, 0.008, 0.003, c, 3); }
  }
  return g.normals();
}
static void stalk(Geo& g, double h, double r, const Color& c, double lean = 0.06) { addTube(g, {{0, -0.03, 0}, {lean * 0.4, h * 0.5, 0}, {lean, h, 0}}, r, r * 0.6, c, 4); }
static void petals(Geo& g, const V& at, int n, double len, double width, double open, const Color& c) {   // a ring of petals round `at`, opened by `open` radians from upright
  for (int i = 0; i < n; i++) { const double a = i * TAU / n; const V d{cos(a) * sin(open), cos(open), sin(a) * sin(open)}, s{-sin(a), 0, cos(a)};
    addLeaf(g, at, d, s, len, width, len * 0.06, len * 0.15, c, 2); }
}
Geo flowerPlant() {
  Geo g; const Color stem(0.10, 0.22, 0.05); stalk(g, 0.9, 0.018, stem, 0.05); for (int i = 0; i < 4; i++) { const double a = i * 2.4, y = 0.08 + 0.14 * i;
    addLeaf(g, {0.02, y, 0}, V{cos(a), 0.7, sin(a)}.normalize(), {-sin(a), 0, cos(a)}, 0.3, 0.09, 0.012, 0.08, stem, 2); }
  // ex[3] = 2: keeps its own colour
  g.normals(); Geo f; auto own_ = [](Vtx& v) { v.ex[3] = 2; }; g.each(own_); petals(f, {0.05, 0.9, 0}, 6, 0.17, 0.095, 1.15, {1, 1, 1});
    Geo eye = gSphere(0.035, 8, 6).translate(0.05, 0.91, 0); eye.tint(Color(0.75, 0.5, 0.06)); eye.each(own_); f.append(eye); f.normals(); g.append(f); return g;
}
Geo herbPlant(int kind) {
  Geo g; Rng r{77u + (uint32_t)kind * 13}; const Color leaf[] = {{0.10, 0.26, 0.05}, {0.20, 0.36, 0.22}, {0.09, 0.22, 0.06}, {0.16, 0.28, 0.11}, {0.14, 0.34, 0.06}};
    const Color c = leaf[kind];
  // bitterleaf: a shrub of long toothed leaves
  if (kind == 0) for (int s = 0; s < 5; s++) { const double a = s * 1.26, lx = cos(a) * 0.16, lz = sin(a) * 0.16;
    addTube(g, {{0, -0.03, 0}, {lx, 0.3, lz}, {lx * 1.5, 0.62, lz * 1.5}}, 0.012, 0.006, {0.2, 0.17, 0.08}, 4);
    for (int i = 0; i < 7; i++) { const double t = 0.3 + 0.1 * i, b = i * 2.4 + s; addLeaf(g, {lx * 1.5 * t, 0.62 * t, lz * 1.5 * t}, V{cos(b), 0.35, sin(b)}.normalize(),
      {-sin(b), 0, cos(b)}, 0.19, 0.065, 0.006, 0.05, c, 2); } }
  // aloe: a rosette of thick fleshy blades
  else if (kind == 1) for (int i = 0; i < 16; i++) { const double b = i * 2.4, up = 0.45 + i * 0.07;
    addLeaf(g, {cos(b) * 0.03, 0, sin(b) * 0.03}, V{cos(b), up, sin(b)}.normalize(), {-sin(b), 0, cos(b)}, r.in(0.3, 0.42), 0.075, 0.05, -0.07, c, 4); }
  // cinchona: red bark, broad leaves, pink flowers
  else if (kind == 2) { stalk(g, 0.75, 0.022, {0.34, 0.16, 0.09}); for (int i = 0; i < 12; i++) { const double b = i * 2.4, y = 0.2 + 0.048 * i;
    addLeaf(g, {0.04, y, 0}, V{cos(b), 0.2, sin(b)}.normalize(), {-sin(b), 0, cos(b)}, 0.26, 0.13, 0.007, 0.07, c, 3); }
    for (int i = 0; i < 9; i++) { const double b = i * 2.4; petals(g, {0.06 + cos(b) * 0.05, 0.78 + 0.02 * (i % 3), sin(b) * 0.05}, 5, 0.028, 0.014, 1.0, {0.75, 0.28, 0.36}); } }
  // yarrow: feathery leaves under flat white heads
  else if (kind == 3) { for (int s = 0; s < 4; s++) { const double a = s * 1.6, lx = cos(a) * 0.1, lz = sin(a) * 0.1;
    addTube(g, {{0, -0.03, 0}, {lx * 0.6, 0.25, lz * 0.6}, {lx, 0.48, lz}}, 0.007, 0.005, c, 3);
      for (int i = 0; i < 14; i++) { const double b = i * 2.4, q = 0.018 * sqrt(i + 0.5); petals(g, {lx + cos(b) * q, 0.49, lz + sin(b) * q}, 5, 0.013, 0.011, 1.3, {0.82, 0.8,
        0.72}); } for (int i = 0; i < 9; i++) { const double b = i * 2.4; addLeaf(g, {lx * 0.5, 0.05 + 0.03 * i, lz * 0.5}, V{cos(b), 0.6, sin(b)}.normalize(), {-sin(b), 0,
        cos(b)}, 0.12, 0.018, 0.004, 0.03, c, 1); } } }
  // turmeric: tall paddles round a pink-white cone of bracts
  else { for (int i = 0; i < 7; i++) { const double b = i * 0.9; addLeaf(g, {0, 0, 0}, V{cos(b) * 0.45, 1, sin(b) * 0.45}.normalize(), {-sin(b), 0, cos(b)}, r.in(0.45, 0.62),
    0.15, 0.008, 0.16, c, 4); }
    for (int i = 0; i < 14; i++) { const double b = i * 2.4; addLeaf(g, {0, 0.14 + 0.014 * i, 0}, V{cos(b), 1.1, sin(b)}.normalize(), {-sin(b), 0, cos(b)}, 0.065, 0.05, 0.005,
      0.01, i > 8 ? Color(0.8, 0.5, 0.58) : Color(0.55, 0.62, 0.35), 2); } }
  return g.normals();
}
Geo grassTuft(int detail) {
  Geo g; Rng r{90210}; const int n = detail == 2 ? 4 : detail ? 8 : 22, rings = detail == 2 ? 0 : detail ? 1 : 4;
  for (int i = 0; i < n; i++) {
    const double a = r.in(0, TAU), h = r.in(0.45, 1.05), lean = r.in(0.08, 0.5), w = r.in(0.016, 0.03) * (detail == 2 ? 3.4 : detail ? 1.9 : 1), dry = r(), twist = r.in(-0.6, 0.6);
    const V root{r.in(-0.16, 0.16), -0.04, r.in(-0.16, 0.16)}, out = V{cos(a), 0, sin(a)}.add({root.x, 0, root.z}).normalize();
      Color c = green(r, 75, 105, 35, 60, 16, 30), tip = c;
    // some blades are dead, many have dry tips
    if (dry < 0.18) { c.lerp(Color(0.32, 0.25, 0.11), 0.85); tip = c; } else tip.lerp(Color(0.36, 0.32, 0.13), dry < 0.45 ? 0.55 : 0.1);
    Color base = c; base.scale(0.32);
    std::vector<std::vector<uint32_t>> k;
    for (int j = 0; j <= rings; j++) {   // a three-sided blade, folded along its back, that arches over and twists a little
      const double t2 = (double)j / (rings + 1), half = w * (1 - 0.55 * t2), tw = twist * t2; const V across = V{-out.z, 0, out.x}.applyAxisAngle(out,
        0).multiplyScalar(cos(tw)).add({0, sin(tw) * 0.3, 0});
      const V p = root.clone().addScaledVector(out, lean * t2 * t2).add({0, h * (t2 - 0.15 * lean * t2 * t2), 0}); Color q = base;
        q.lerp(t2 > 0.7 ? tip : c, std::min(1.0, t2 * 1.6));
      k.push_back({put(g, p.clone().addScaledVector(across, half), q), put(g, p.clone().addScaledVector(out, half * 0.5), q), put(g, p.clone().addScaledVector(across, -half), q)});
    }
    k.push_back({put(g, root.clone().addScaledVector(out, lean * 1.05).add({0, h * (1 - 0.15 * lean), 0}), tip)}); skin(g, k);
  }
  // a tuft is lit as a soft whole
  g.normals(); g.each([](Vtx& v) { V m{v.n[0], v.n[1] + 0.8f, v.n[2]}; m.normalize(); v.n[0] = (float)m.x; v.n[1] = (float)m.y; v.n[2] = (float)m.z; });
  return g;
}
Geo reedClump() {   // the rushes and reeds that grow where land meets fresh water
  Geo g; Rng r{2468};
  for (int i = 0; i < 16; i++) {
    const double a = r.in(0, TAU), d = r.in(0, 0.22), h = r.in(0.75, 1.0), lean = r.in(-0.08, 0.08);
      const V b{cos(a) * d, -0.05, sin(a) * d}, top = b.clone().add({lean + cos(a) * 0.06, h, sin(a) * 0.06});
    Color c = green(r, 75, 95, 30, 50, 20, 34); if (r() < 0.3) c.lerp(Color(0.34, 0.27, 0.13), 0.6);
      addTube(g, {b, b.clone().lerp(top, 0.5).add({0, 0, 0}), top}, 0.007, 0.0025, c, 3);
    if (i % 4 == 0) { const V hd = b.clone().lerp(top, 0.82); addTube(g, {hd, b.clone().lerp(top, 0.94)}, 0.016, 0.014, Color(0.24, 0.14, 0.07), 6); }
  }
  for (int i = 0; i < 9; i++) { const double a = r.in(0, TAU); const V b{cos(a) * 0.1, 0, sin(a) * 0.1}, d = V{cos(a) * 0.35, 1, sin(a) * 0.35}.normalize();
    addLeaf(g, b, d, {-sin(a), 0, cos(a)}, r.in(0.55, 0.85), 0.03, 0.005, 0.25, green(r, 80, 100, 35, 55, 22, 36), 3); }
  return g.normals();
}
Geo vineWrap() {   // a liana wound round the branch it hangs from, ending underneath where the rope drops away; unit radius, branch along y
  Geo g; std::vector<V> path; const int N = 72; for (int i = 0; i <= N; i++) { const double s = (double)i / N, an = PI + (1 - s) * 3.5 * TAU, y = (1 - s) * 2.2;
    path.push_back({cos(an) * 0.9, y, sin(an) * 0.9}); }
  addTube(g, path, 0.12, 0.2, Color(1, 1, 1), 6); return g.normals();
}
Geo stickShape() {   // a dead stick with a fork and a broken end, lying along x
  Geo g; Rng r{1357}; const Color c(0.24, 0.18, 0.12); addTube(g, {{-0.5, 0, 0}, {-0.1, 0.01, 0.02}, {0.25, 0, -0.01}, {0.5, 0.005, 0.01}}, 0.026, 0.015, c, 5);
  addTube(g, {{0.05, 0.005, 0.0}, {0.2, 0.01, 0.09}, {0.3, 0.012, 0.15}}, 0.012, 0.006, c, 4); return g.normals();
}
Geo fernFrond() {
  Geo g; Rng r{1999}; std::vector<V> stem; auto at = [](double t) { return V{0, t * (1 - 0.25 * t), -0.45 * t * t}; };
    for (int i = 0; i <= 6; i++) stem.push_back(at(i / 6.0)); addTube(g, stem, 0.014, 0.004, green(r, 85, 95, 40, 50, 22, 26), 3);
  for (int i = 1; i <= 11; i++) { const double t = i / 11.5, len = 0.34 * sin(PI * (0.12 + 0.85 * t)); for (int s : {-1, 1}) {
    const V d = V{(double)s, 0.45, -0.1}.normalize(); V w; w.crossVectors(d, {0, 0.2, 1}).normalize();
    addLeaf(g, at(t), d, w, len, len * 0.3, 0.012, len * 0.18, green(r, 95, 120, 45, 62, 24, 36), 1); } }
  return g.normals();
}
Geo palmFrond() {
  Geo g; Rng r{777}; auto at = [](double y) { return V{0, y, -0.09 * y * y}; }; std::vector<V> rib; for (int i = 0; i <= 10; i++) rib.push_back(at(i * 0.3));
    addTube(g, rib, 0.028, 0.006, Color(0x5b6b2c).toLinear(), 5);
  for (int i = 1; i < 30; i++) {
    const double y = i * 0.1, len = 0.52 * sin(PI * (0.15 + 0.8 * y / 3)) * r.in(0.88, 1.05);
    for (int s : {-1, 1}) { const V d = V{(double)s, 0.55, -0.35}.normalize(); V w; w.crossVectors(d, {0, 0.1, 1}).normalize();
      addLeaf(g, at(y), d, w, len, 0.052, 0.012, len * 0.3, green(r, 78, 94, 42, 56, 26, 38), 1); }
  }
  return g.normals();
}
Geo bananaLeaf() {
  Geo g; Rng r{31337}; auto at = [](double x, double y) { return V{x, y, -0.16 * y * y + x * x * 0.6}; }; std::vector<V> rib;
    for (int i = 0; i <= 10; i++) rib.push_back(at(0, i * 0.22)); addTube(g, rib, 0.024, 0.006, Color(0xb9c97a).toLinear(), 5);
  const Color c = Color(0x3f7a2a).toLinear(); auto half = [](double y) { return 0.29 * pow(std::max(0.0, sin(PI * clamp(y / 2.2, 0, 1))), 0.55); };
  for (int s : {-1, 1}) for (int i = 0; i < 16; i++) {   // the blade is torn into strips by the wind, as on a real plant
    const double y0 = 0.06 + i * 0.133, gap = r() < 0.3 ? 0.022 : 0.001, y1 = std::min(2.18, y0 + 0.133 - gap), lift = r.in(-0.012, 0.012), th = 0.006;
      if (y1 <= y0) continue; const size_t from = g.i.size(); Color q = c; q.scale(r.in(0.82, 1.15));
    uint32_t v[2][2][2]; for (int e = 0; e < 2; e++) for (int x = 0; x < 2; x++) for (int f = 0; f < 2; f++) { const double y = e ? y1 : y0;
      V p = at(x ? s * std::max(0.02, half(y)) : 0, y + (x ? 0.05 : 0)); p.z += (f ? th : -th) + x * lift; v[e][x][f] = put(g, p, q); }
    auto quad = [&](uint32_t a, uint32_t b, uint32_t d, uint32_t e) { if (s > 0) { g.tri(a, b, d); g.tri(a, d, e); } else { g.tri(a, d, b); g.tri(a, e, d); } };
    quad(v[0][0][1], v[0][1][1], v[1][1][1], v[1][0][1]); quad(v[0][0][0], v[1][0][0], v[1][1][0], v[0][1][0]); quad(v[0][1][0], v[1][1][0], v[1][1][1], v[0][1][1]);
      quad(v[0][0][0], v[0][1][0], v[0][1][1], v[0][0][1]); quad(v[1][0][0], v[1][0][1], v[1][1][1], v[1][1][0]); outward(g, from);
  }
  return g.normals();
}
Geo featherWing(double chord, double span) { return gSphere(1, 12, 8).scale(chord / 2, std::min(chord, span) * 0.07, span / 2); }
Geo slab(double w, double h, double depth, int ws, int hs) {
  Geo g = gPlane(w, h, ws, hs).translate(0, 0, depth / 2); g.append(gPlane(w, h, ws, hs).rotY(PI).translate(0, 0, -depth / 2));   // surface: the two faces of a closed plate
  g.append(gPlane(w, depth, ws, 1).rotX(-PI / 2).translate(0, h / 2, 0)).append(gPlane(w, depth, ws, 1).rotX(PI / 2).translate(0, -h / 2, 0));   // surface: its edges
  return g.append(gPlane(depth, h, 1, hs).rotY(PI / 2).translate(w / 2, 0, 0)).append(gPlane(depth, h, 1, hs).rotY(-PI / 2).translate(-w / 2, 0, 0));   // surface: its ends
}
