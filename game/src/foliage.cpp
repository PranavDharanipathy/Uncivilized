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
  // Which leaf this is and how long, packed above 4096 in the first coordinate, so the card can bend each on its own stalk (worldPos in shaders.hlsl)
  const float code = 4096.f + 2.f * (float)((int)fabs(dir.x * 517.3 + base.y * 911.7 + base.x * 613.1) % 64 + 64 * (int)clamp(floor(len * 200 + 0.5), 1, 400));
  for (size_t i = 0; i < rings.size(); i++) for (size_t j = 0; j < rings[i].size(); j++) {   // where each corner lies on the leaf: across, and from stalk to tip
    Vtx& q = g.v[rings[i][j]]; const double t = i == 0 ? 0 : i + 1 == rings.size() ? 1 : nr == 1 ? 0.42 : 0.28 + 0.4 * ((double)i - 1) / (nr - 1);
    q.uv[0] = code + (rings[i].size() == 1 ? 0.5f : j == 0 ? 1.f : j == 2 ? 0.f : 0.5f); q.uv[1] = (float)t; }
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
// A ball of leaves, at four levels of detail that are one design seen with less and less in it: the same twigs, and the same leaves in the same places, fewer and
// larger. Leaves sit in the outer shell of the ball, turned outward and a little down, darker toward the middle where less light gets in. Their normals lean toward
// the ball's own, so that the whole mass is lit as one soft body instead of as glitter.
// Every corner carries in ex.xyz the way to where it lies in the next coarser level: a leaf that stays grows into its larger self, a leaf or twig that goes shrinks
// into what it grew from, and the solid middle swells from nothing. The card slides each level along that way with distance, so one level becomes the next and
// nothing is ever swapped (see "Detail that does not pop" in docs/architecture.md).
Geo leafPuff(LeafKind k, int detail) {
  static const struct { int n[4]; double len[4], width, flat; } FORM[] = {{{460, 84, 40, 18}, {0.165, 0.4, 0.5, 0.7}, 0.46, 0}, {{340, 72, 38, 17}, {0.2, 0.44, 0.54, 0.72},
    0.54, 0}, {{420, 84, 40, 18}, {0.12, 0.37, 0.48, 0.66}, 0.34, 0.5}, {{190, 78, 38, 18}, {0.15, 0.42, 0.5, 0.7}, 0.6, 0}, {{560, 94, 32, 16}, {0.15, 0.38, 0.6, 0.75}, 0.24,
    0.72}};
  const auto& F = FORM[(int)k]; Geo g; Rng r{4711u + (uint32_t)k * 31}; const V down{0, -1, 0}, root{0, -0.55, 0}; const Color wood(0.22, 0.16, 0.11);
  const bool needle = k == LeafKind::Needle; const int n0 = F.n[0], n1 = F.n[1];
  auto shade = [](const V& at) { const double sh = smooth(0.15, 0.9, at.length()), d = (0.34 + 0.66 * sh) * (0.8 + 0.2 * at.y); return d; };

  // ---- the design, the same at every level. Twigs grow from the point where the branch arrives and fork out through the ball; every leaf hangs from one of them.
  struct Twig { V a, m, e; double r0; bool stays; }; struct Spot { V p, d; bool stays; }; std::vector<Twig> twigs; std::vector<Spot> spots;
  auto twig = [&](const V& from, const V& dir, double len, double r0, int depth, bool stays, auto&& self) -> void {
    const V bend = dir.clone().addScaledVector(anyDir(r), 0.35).addScaledVector({0, 1, 0}, 0.15).normalize(), mid = from.clone().addScaledVector(dir, len * 0.5),
      end = mid.clone().addScaledVector(bend, len * 0.5);
    twigs.push_back({from, mid, end, r0, stays && depth > 0});   // the second level keeps five of the seven main twigs and their first forks
    for (int s = 0; s < 6; s++) { const double u = r.in(0.3, 1); const V p = u < 0.5 ? from.clone().lerp(mid, u * 2) : mid.clone().lerp(end, u * 2 - 1);
      spots.push_back({p, u < 0.5 ? dir : bend, stays && depth > 0}); }
    if (depth > 0) for (int f = 0; f < 2; f++) { const double u = r.in(0.35, 0.75); const V p = mid.clone().lerp(end, u - 0.25);
      const V d = bend.clone().addScaledVector(anyDir(r), 0.9).normalize(); const double l2 = len * r.in(0.42, 0.6); self(p, d, l2, r0 * 0.6, depth - 1, stays, self); }
  };
  for (int m = 0; m < 7; m++) { V d = anyDir(r); d.y = fabs(d.y) * 0.8 + 0.25; d.normalize(); const double l = r.in(0.75, 1.05); twig(root, d, l, needle ? 0.03 : 0.022, 2,
    m < 5, twig); }
  // The leaves, in the order in which they are kept: each level has the first so many. The ones the second level keeps hang from twigs it keeps, and the others are
  // shared out so that no twig is left bare or crowded.
  struct Leaf { V p, stalk, dir, side; double len; Color c; }; std::vector<Leaf> leaves; std::vector<int> stay, go;
  for (size_t i = 0; i < spots.size(); i++) (spots[i].stays ? stay : go).push_back((int)i);
  const double share = clamp((n0 * (double)stay.size() / (double)spots.size() - n1) / (n0 - n1), 0, 1);
  for (int i = 0; i < n0; i++) {
    const std::vector<int>& from = i < n1 || r() < share ? stay : go; const Spot& s = spots[(size_t)from[(size_t)(r() * (double)from.size())]];
    Leaf L; L.p = s.p; V out = s.p.clone().sub(root).addScaledVector(s.d, 0.6); if (out.lengthSq() < 1e-6) out = s.d; out.normalize(); L.len = r.in(0.72, 1.2);
    L.stalk = out.clone().addScaledVector(anyDir(r), 0.5).normalize();
    L.dir = out.clone().multiplyScalar(0.7).addScaledVector(down, r.in(0.05, 0.55)).addScaledVector(anyDir(r), 0.55); L.dir.y *= 1 - F.flat; L.dir.normalize();
    L.side.crossVectors(L.dir, V{0, 1, 0}.addScaledVector(anyDir(r), 0.45)).normalize();
    const double dk = shade(s.p), c0 = r.in(0.84, 1.14), c1 = r.in(0.9, 1.1), c2 = r.in(0.7, 1.05); L.c = Color(dk * c0, dk * c1, dk * c2); leaves.push_back(L);
  }
  // Among the leaves the second level keeps, each next one is the one farthest from all those before it, so that any first few of them are spread over the whole ball.
  { std::vector<double> gap((size_t)n1, 1e9); int at = 0; double best = -1;
    for (int i = 0; i < n1; i++) { const double d = leaves[(size_t)i].p.lengthSq(); if (d > best) { best = d; at = i; } }
    for (int i = 0; i + 1 < n1; i++) { std::swap(leaves[(size_t)i], leaves[(size_t)at]); std::swap(gap[(size_t)i], gap[(size_t)at]); best = -1; at = i + 1;
      for (int j = i + 1; j < n1; j++) { gap[(size_t)j] = std::min(gap[(size_t)j], leaves[(size_t)j].p.distanceTo(leaves[(size_t)i].p));
        if (gap[(size_t)j] > best) { best = gap[(size_t)j]; at = j; } } } }
  auto shape = [&](Geo& o, const Leaf& L, int lv, const V& at) {   // one leaf as a level draws it: the finest gives a lobed or feathery leaf its leaflets
    const double len = F.len[lv] * L.len, w = len * F.width;
    if (k == LeafKind::Lobed && lv == 0) for (int j = -2; j <= 2; j++) { const double an = j * 0.62, l = len * (1 - 0.14 * abs(j));
      const V d = L.dir.clone().multiplyScalar(cos(an)).addScaledVector(L.side, sin(an)), s = L.side.clone().multiplyScalar(cos(an)).addScaledVector(L.dir, -sin(an));
      addLeaf(o, at, d, s, l, l * 0.42, l * 0.04, l * 0.1, L.c, 1); }
    else if (k == LeafKind::Feathery && lv == 0) for (int j = -1; j <= 1; j++) { const V d = L.dir.clone().addScaledVector(L.side, j * 0.7).normalize(); V s;
      s.crossVectors(d, {0, 1, 0}).normalize(); addLeaf(o, at, d, s, len, w * 0.7, len * 0.05, len * 0.08, L.c, 1); }
    else addLeaf(o, at, L.dir, L.side, len, w, len * 0.045, len * (needle ? 0.05 : 0.2), L.c, lv || needle ? 1 : 2);
  };

  // ---- this level of it. For each corner: the way to the next level, the point its soft normal is taken from, and how soft it is.
  std::vector<V> slide, anchor; std::vector<float> soft; const int n = F.n[detail], next = detail < 3 ? F.n[detail + 1] : 0;
  auto note = [&](const V& an, double so) { slide.resize(g.v.size()); anchor.resize(g.v.size(), an); soft.resize(g.v.size(), (float)so); };
  auto P = [](const Geo& o, size_t q) { return V{o.v[q].p[0], o.v[q].p[1], o.v[q].p[2]}; };
  auto to = [&](size_t q, const V& t) { slide[q] = t.clone().sub(P(g, q)); };
  if (detail < 2) for (auto& t : twigs) { if (detail == 1 && !t.stays) continue; const size_t from = g.v.size(); addTube(g, {t.a, t.m, t.e}, t.r0, t.r0 * 0.45, wood, 3);
    note({}, 0);   /* a twig the next level lacks thins away along its own line */
    if (detail == 1 || !t.stays) for (size_t q = from; q < g.v.size(); q++) to(q, (q - from) / 3 == 0 ? t.a : (q - from) / 3 == 1 ? t.m : t.e); }
  // A level covers about as much of the sky behind it as the finest does: it has fewer leaves, each larger by as much. So a mass far off is as open as the same
  // mass close by, and not a ball. Only where the few large leaves of the last level leave the heart empty does a small solid middle close it: in the level before
  // it is still a point, on its way to being there.
  if (detail >= 2) {
    Geo core = gIco(0); core.each([](Vtx& v) { const float kk = 0.27f + 0.1f * (float)hash2((int)(v.p[0] * 50), (int)(v.p[2] * 50 + v.p[1] * 90)), s = 0.36f + 0.2f * v.p[1];
      for (float& c : v.p) c *= kk; v.c[0] = v.c[1] = v.c[2] = s; });
    const size_t from = g.v.size(); g.append(core); note({}, 1);
    for (size_t q = from; q < g.v.size(); q++) { anchor[q] = P(g, q); if (detail == 2) { slide[q] = P(g, q); g.v[q].p[0] = g.v[q].p[1] = g.v[q].p[2] = 0; } }
  }
  for (int i = 0; i < n; i++) {
    const Leaf& L = leaves[(size_t)i]; V at = L.p; const size_t first = g.v.size();
    if (detail == 0) { at = L.p.clone().addScaledVector(L.stalk, F.len[0] * L.len * 0.22); addTube(g, {L.p, at}, 0.0035, 0.0025, Color(0.16, 0.2, 0.06), 3); note(L.p, 0); }
    const size_t from = g.v.size(), was = from - first; shape(g, L, detail, at); note(L.p, i < F.n[3] ? 0.8 : i < F.n[2] ? 0.75 : i < n1 ? 0.7 : 0.5); (void)was;
    if (detail == 3) continue;
    for (size_t q = first; q < g.v.size(); q++) to(q, L.p);   // unless it stays, the leaf and its stalk shrink into the point on the twig they grew from
    if (i >= next) continue;
    Geo T; shape(T, L, detail + 1, L.p); const size_t got = g.v.size() - from;   // its larger self in the next level: a stalk end, four corners across, and a tip
    if (got == 10) { to(from, P(T, 0)); to(from + 9, P(T, 5));   /* two rows of corners come to lie on the outline of one */
      for (size_t j = 0; j < 4; j++) { to(from + 1 + j, P(T, 0).lerp(P(T, 1 + j), 0.28 / 0.42)); to(from + 5 + j, P(T, 1 + j).lerp(P(T, 5), (0.68 - 0.42) / (1 - 0.42))); } }
    else { const size_t mid = from + (got - 6) / 2; for (size_t j = 0; j < 6; j++) to(mid + j, P(T, j)); }   // of several leaflets the middle one becomes the leaf
  }
  g.normals();
  for (size_t q = 0; q < g.v.size(); q++) { Vtx& v = g.v[q]; const double w = soft[q]; V m{v.n[0], v.n[1], v.n[2]}, o = anchor[q].clone().add({0, 0.15, 0});
    if (w > 0 && o.lengthSq() > 1e-6) { o.normalize(); if (w >= 1 || m.lengthSq() < 0.5) m = o; else m.multiplyScalar(1 - w).addScaledVector(o, w);
      if (m.lengthSq() > 1e-6) { m.normalize(); v.n[0] = (float)m.x; v.n[1] = (float)m.y; v.n[2] = (float)m.z; } }
    v.ex[0] = (float)slide[q].x; v.ex[1] = (float)slide[q].y; v.ex[2] = (float)slide[q].z; v.ex[3] = 0; }
  return g;
}
Geo farSpray() {   // nine sprays of leaves that leave the root of the ball and end at its edge: solid, ragged against the sky, and open between
  Geo g; Rng r{2287}; const V root{0, -0.45, 0};
  for (int i = 0; i < 9; i++) {
    const double y = 1 - 1.5 * (i + 0.5) / 9, a = i * 2.39996 + r.in(-0.4, 0.4), q = sqrt(std::max(0.0, 1 - y * y)); const V dir = V{cos(a) * q, y, sin(a) * q}; V side;
    side.crossVectors(dir, {0.13, 1, 0.21}).normalize(); V up; up.crossVectors(side, dir).normalize(); const V tip = dir.clone().multiplyScalar(r.in(0.82, 1.08)),
      mid = root.clone().lerp(tip, 0.55); const double w = r.in(0.34, 0.46), t = 0.13;
    const V c[5] = {root.clone().lerp(tip, 0.12), mid.clone().addScaledVector(side, w), mid.clone().addScaledVector(up, t), mid.clone().addScaledVector(side, -w), tip};
    const size_t from = g.v.size(); for (int j = 0; j < 5; j++) { const double sh = (j == 0 ? 0.3 : j == 4 ? 0.82 : 0.6) * (0.86 + 0.2 * c[j].y); put(g, c[j], Color(sh, sh, sh)); }
    const uint32_t b = (uint32_t)from; const size_t fi = g.i.size();
      for (uint32_t t3 : {0u, 1u, 2u, 0u, 2u, 3u, 0u, 3u, 1u, 4u, 2u, 1u, 4u, 3u, 2u, 4u, 1u, 3u}) g.i.push_back(b + t3); outward(g, fi);
    for (size_t k = from; k < g.v.size(); k++) { V n{g.v[k].p[0], g.v[k].p[1] + 0.25, g.v[k].p[2]}; n.normalize(); g.v[k].n[0] = (float)n.x; g.v[k].n[1] = (float)n.y;
      g.v[k].n[2] = (float)n.z; for (float& e : g.v[k].ex) e = 0; }
  }
  return g;
}
Geo twigBall(int detail) {   // the twigs of a leaf mass, seen when its leaves are down: from the limb they fork again and again, each bending toward the light
  Geo g; Rng r{815}; const Color old(0.16, 0.125, 0.1), young(0.21, 0.14, 0.1); const V root{0, -0.55, 0};
  auto shoot = [&](auto&& self, const V& a, const V& dir, double len, double r0, int left) -> void {
    V bent = dir.clone().addScaledVector(anyDir(r), 0.32).add({0, 0.18, 0}).normalize();
      const V m = a.clone().addScaledVector(dir, len * 0.5), e = m.clone().addScaledVector(bent, len * 0.5);
    addTube(g, detail ? std::vector<V>{a, e} : std::vector<V>{a, m, e}, r0, r0 * (left ? 0.62 : 0.3), left ? old : young, 3); if (!left) return;
    const int kids = detail ? 2 : left > 1 ? 3 : 2 + (r() < 0.5); for (int k = 0; k < kids; k++) { const double at = k ? r.in(0.35, 0.95) : 1, u = at < 0.5 ? at * 2 : at * 2 - 1;
      const V from = at < 0.5 ? a.clone().lerp(m, u) : m.clone().lerp(e, u); V d = bent.clone().addScaledVector(anyDir(r), k ? 0.85 : 0.3).normalize();
      self(self, from, d, len * r.in(0.5, 0.8), r0 * (k ? 0.5 : 0.62), left - 1); } };
  const int mains = detail ? 4 : 6; for (int i = 0; i < mains; i++) { const double a = i * 2.4 + r.in(-0.4, 0.4), out = r.in(0.35, 1.25);
    shoot(shoot, root, V{cos(a) * out, 1, sin(a) * out}.normalize(), r.in(0.5, 0.72), detail ? 0.026 : 0.016, detail ? 1 : 3); }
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
// ---- Grasses and sedges by growth form (research note of 2026-12-21 on grass, soil and rain). One shape per form, in metres; which form grows where is
// tuftAt() in wild.cpp. Every blade, stem and flowering stalk carries where it is rooted, a number of its own and whether it flowers (Vtx::ex), and the card
// turns, lengthens, leans, cures or leaves out each one differently on every plant (shader, geometry mode 4): so no two plants are the same plant.
// The far shapes are the first blades of the near one, drawn wider, so a plant keeps its own blades as it comes closer.
static void mark(Geo& g, size_t from, const V& root, double id, double flowers) { for (size_t k = from; k < g.v.size(); k++) { float* e = g.v[k].ex; e[0] = (float)root.x;
  e[1] = (float)root.z; e[2] = (float)id; e[3] = (float)flowers; } }
static void blade(Geo& g, const V& root, const V& out, double h, double lean, double w, double twist, const Color& c, const Color& tip, int rings) {
  Color base = c; base.scale(0.5); std::vector<std::vector<uint32_t>> k;
  for (int j = 0; j <= rings; j++) {   // three-sided, folded along its back; it arches over and twists a little
    const double t = (double)j / (rings + 1), half = w * (1 - 0.55 * t), tw = twist * t; const V across = V{-out.z, 0, out.x}.multiplyScalar(cos(tw)).add({0, sin(tw) * 0.3, 0});
    const V p = root.clone().addScaledVector(out, lean * t * t).add({0, h * (t - 0.15 * lean / h * t * t), 0}); Color q = base; q.lerp(t > 0.7 ? tip : c, std::min(1.0, t * 1.6));
    k.push_back({put(g, p.clone().addScaledVector(across, half), q), put(g, p.clone().addScaledVector(out, half * 0.5), q), put(g, p.clone().addScaledVector(across, -half), q)});
  }
  k.push_back({put(g, root.clone().addScaledVector(out, lean * 1.05).add({0, h - 0.15 * lean, 0}), tip)}); skin(g, k);
}
Geo grassPlant(int kind, int detail) {
  // blades; their height; how far they lean, as a part of their height; half-width; how wide the crown is; the part that is dead; hue, saturation, lightness;
  // flowering stalks and their height
  static const struct Form { int n; double h0, h1, l0, l1, w0, w1, crown, dead, hue0, hue1, s0, s1, v0, v1; int culms; double c0, c1; } F[GRASSES] = {
    {300, 0.04, 0.17, 0.3, 0.95, 0.0022, 0.004, 0.45, 0.14, 80, 108, 40, 60, 19, 31, 2, 0.2, 0.38},       /* a sod of short turf: shoots three leaves each, spread by runners */
    {70, 0.3, 0.95, 0.06, 0.7, 0.0022, 0.0048, 0.06, 0.3, 68, 96, 34, 56, 19, 31, 3, 0.9, 1.5},          /* a tall bunch grass of open, seasonally dry country */
    {7, 0.14, 0.42, 0.5, 1.1, 0.0016, 0.0016, 0.12, 0.1, 96, 128, 38, 60, 14, 24, 1, 0.2, 0.34},         /* a broad-leaved grass of the forest floor */
    {60, 0.07, 0.3, 0.05, 0.65, 0.0013, 0.0024, 0.045, 0.4, 84, 132, 16, 34, 23, 35, 2, 0.24, 0.44},     /* a tight tussock of wiry leaves, of cold and high ground */
    {34, 0.28, 0.7, 0.2, 0.9, 0.004, 0.0075, 0.06, 0.24, 64, 86, 44, 64, 22, 33, 3, 0.5, 0.9},           /* a sedge tussock on its pedestal, of wet ground */
    {6, 1.2, 2.4, 0.04, 0.2, 0.0055, 0.0055, 0.16, 0.15, 70, 92, 36, 54, 24, 36, 4, 0, 0}};              /* a cane grass of banks and clearings */
  const Form& f = F[kind]; Geo g; Rng r{4217u + 977u * (uint32_t)kind}; const bool stems = kind == 2 || kind == 5;
  const int show = detail == 2 ? std::max(std::min(f.n, 4), f.n / (kind ? 10 : 25)) : detail ? std::max(std::min(f.n, 4), kind ? f.n * 3 / 8 : f.n / 5) : f.n,
    rings = detail == 2 ? 0 : detail ? 1 : kind == 0 ? 2 : kind == 3 ? 3 : 5; const double fat = detail == 2 ? (kind ? 3.4 : 6.5) : detail ? (kind ? 1.9 : 3) : 1;
      const Color straw(0.33, 0.26, 0.115);
  // New shoots come up in the middle of a tussock and push the old leaves outwards, where they arch over, die and bleach; so the outer leaves of a tussock are
  // its dead ones, and a curing plant goes to straw from the outside in. (A solid mound under the crown was tried and read as a flowerpot; the leaf bases do it.)
  V sod;


  for (int i = 0; i < f.n; i++) {
    const double a = r.in(0, TAU), u = r(), h = r.in(f.h0, f.h1), lean = lerp(f.l0, f.l1, u * u) * h, w = r.in(f.w0, f.w1) * fat, dry = r(), twist = r.in(-0.6, 0.6),
      id = (i + 0.5) / f.n, rx = r.in(-1, 1), rz = r.in(-1, 1); if (i % 3 == 0) sod = V{rx * f.crown, -0.02, rz * f.crown};   /* a shoot of turf carries three leaves */
    const V root = kind == 0 ? sod : V{rx * f.crown, -0.03, rz * f.crown}, out = V{cos(a) + (kind ? rx : 0), 0, sin(a) + (kind ? rz : 0)}.normalize();
    Color c = green(r, f.hue0, f.hue1, f.s0, f.s1, f.v0, f.v1), tip = c; const bool gone = stems ? dry < f.dead : u + 0.2 * (dry - 0.5) > 1 - f.dead;
    if (gone) { c.lerp(straw, 0.85); tip = c; } else tip.lerp(Color(0.36, 0.32, 0.13), dry < 0.3 ? 0.55 : 0.1);
    const size_t from = g.v.size(); const bool on = i < show;
    if (!stems) { if (on) { blade(g, root, out, h, lean, w, twist, c, tip, rings); mark(g, from, root, id, 0.2 * u); } continue; }
    // a stem that carries its leaves in two ranks, left and right by turns: lying over and short on the forest floor, upright and tall in a cane
    const V top = root.clone().addScaledVector(out, lean).add({0, h * (kind == 2 ? 0.55 : 1), 0}), mid = root.clone().lerp(top, 0.5).add({0, kind == 2 ? h * 0.12 : 0, 0});
    auto along = [&](double t) { return t < 0.5 ? root.clone().lerp(mid, t * 2) : mid.clone().lerp(top, t * 2 - 1); }; const V sideways{-out.z, 0, out.x};
    if (on) addTube(g, {root, mid, top}, w, w * 0.6, kind == 5 ? c : Color(c.r * 0.7, c.g * 0.75, c.b * 0.6), 3);
    const int leaves = kind == 2 ? 5 : 7, shown = detail == 2 ? (kind == 2 ? 2 : 0) : detail ? 3 : leaves;
    for (int l = 0; l < leaves; l++) { const double t = lerp(kind == 2 ? 0.3 : 0.28, 1, (l + r.in(0, 0.6)) / leaves), len = kind == 2 ? r.in(0.06, 0.12) : r.in(0.34, 0.6),
        up = kind == 2 ? r.in(0.05, 0.4) : r.in(0.35, 0.9), turn = r.in(-0.4, 0.4), tone = r.in(0.85, 1.15); Color lc = c; lc.scale(tone);
      if (!on || l >= shown) continue; const double sgn = l & 1 ? 1 : -1;
      const V dir = sideways.clone().multiplyScalar(sgn).addScaledVector(out, 0.35 + turn).add({0, up, 0}).normalize(), flat = V{}.crossVectors(dir, {0, 1, 0}).normalize();
      addLeaf(g, along(t), dir, flat, len * (detail ? 1.25 : 1), len * (kind == 2 ? 0.3 : 0.05) * fat, 0.0012, len * (kind == 2 ? 0.25 : 0.5), lc, detail ? 1 : kind == 5 ? 4 : 2);
        }
    if (on) mark(g, from, root, id, 0.2 * dry);
    if (kind == 5 && on && detail < 2) { const size_t pf = g.v.size();   // the plume at the head of a cane: it is there only on a plant in flower
      Rng o{(uint32_t)i * 7919u + 13u}; for (int k = 0; k < (detail ? 5 : 14); k++) { const double pa = o.in(0, TAU), pl = o.in(0.16, 0.3);
        const V dir = V{cos(pa) * 0.45, 1, sin(pa) * 0.45}.normalize();
        addLeaf(g, top, dir, V{}.crossVectors(dir, {0, 1, 0}).normalize(), pl, 0.009 * fat, 0.0015, pl * 0.6, Color(0.25, 0.2, 0.14), 1); }
      mark(g, pf, root, id, 0.5); }
  }
  // flowering stalks: a thin stem that stands above the leaves and carries the seed head. They are drawn only on the plants that are in flower.
  for (int i = 0; i < f.culms && kind != 5;
    i++) { const double a = r.in(0, TAU), h = r.in(f.c0, f.c1), lean = r.in(0.03, 0.16) * h, rr = r.in(0, f.crown * 0.6), id = r.in(0.05, 0.95);
    const V root{cos(a) * rr, -0.03, sin(a) * rr}, out{cos(a), 0, sin(a)}, top = root.clone().addScaledVector(out, lean).add({0, h, 0});
    const Color stalk(0.3, 0.27, 0.12), head = kind == 1 ? Color(0.3, 0.15, 0.07) : kind == 4 ? Color(0.13, 0.09, 0.05) : Color(0.24, 0.19, 0.1); const size_t from = g.v.size();
    if (detail == 2 && i) continue;
    addTube(g, {root, root.clone().lerp(top, 0.5).addScaledVector(out, lean * 0.2), top}, 0.0016 * fat, 0.001 * fat, stalk, 3);
    for (int k = 0; k < (detail ? 2 : kind == 0 ? 5 : 4); k++) {   // spikelets: hanging clusters on a bunch grass, an open spray on turf, stiff dark spikes on a sedge
      const double pa = r.in(0, TAU), up = kind == 1 ? r.in(-0.7, 0.2) : kind == 4 ? r.in(0.6, 1) : r.in(0.2, 0.9), len = kind == 1 ? 0.05 : kind == 4 ? 0.035 : 0.028,
        back = r.in(0, kind == 4 ? 0.12 : 0.3); const V dir = V{cos(pa), up, sin(pa)}.normalize(), from2 = top.clone().lerp(root, back * 0.5);
      addLeaf(g, from2, dir, V{}.crossVectors(dir, {0.3, 1, 0.2}).normalize(), len, (kind == 4 ? 0.009 : 0.011) * fat, kind == 4 ? 0.006 : 0.002, kind == 1 ? 0.02 : 0, head, 1); }
    mark(g, from, root, id, 0.5); }
  g.normals(); g.each([](Vtx& v) { V m{v.n[0], v.n[1] + 0.8f, v.n[2]}; m.normalize(); v.n[0] = (float)m.x; v.n[1] = (float)m.y; v.n[2] = (float)m.z; });   // lit as a soft whole
  return g;
}
// The top of the leaf litter (research note, C61, C63): separate dead leaves, each lying at its own angle and curled as it dried, a few large and many small,
// at every stage from freshly fallen and pale to red-brown to nearly black and rotted, with a few fallen twigs among them. The pressed, older litter under them
// is the ground's own surface. Sizes and colours are chosen by eye; a leaf is drawn three millimetres thick because everything here is solid.
// The larger leaves come first, and the far shape is exactly those, so nothing moves when the near shape takes over.
Geo litterPatch(int detail, int kind) {
  Geo g; Rng r{kind ? 40487u : 9173u}; const int big = 24, n = detail ? big : 64;
  for (int i = 0; i < n; i++) {
    const double a = r.in(0, TAU), d = 0.62 * sqrt(r()), yaw = r.in(0, TAU), size = r(), tilt = r.in(-0.08, 0.2), roll = r.in(-0.3, 0.3), age = r(), tone = r.in(0.78, 1.18);
    const double len = i < big ? 0.09 + 0.15 * size * size : 0.05 + 0.07 * size, wide = r.in(0.36, 0.6), curl = r.in(-0.08, 0.3) * len, lift = r.in(0.003, 0.02);
    Color c = age < 0.22 ? Color(0.24, 0.18, 0.085) : age < 0.6 ? Color(0.16, 0.112, 0.055) : age < 0.86 ? Color(0.105, 0.07, 0.038) : Color(0.06, 0.044, 0.03); c.scale(tone);
    const V dir{cos(yaw) * cos(tilt), sin(tilt), sin(yaw) * cos(tilt)}, side = V{-sin(yaw), roll, cos(yaw)}.normalize();
    addLeaf(g, {cos(a) * d, lift, sin(a) * d}, dir, side, len, len * wide, 0.002, curl, c, detail ? 2 : 3);
  }
  for (int i = 0; i < (detail ? 1 : 3); i++) { const double a = r.in(0, TAU), d = 0.5 * sqrt(r()), yaw = r.in(0, TAU), len = r.in(0.12, 0.34), bend = r.in(-0.03, 0.03);
    const V p{cos(a) * d, 0.006, sin(a) * d}, u{cos(yaw), 0, sin(yaw)}, q = p.clone().addScaledVector(u, len); const double grey = r.in(0.8, 1.2);
    addTube(g, {p, p.clone().lerp(q, 0.5).add({-u.z * bend, 0.004, u.x * bend}), q}, 0.004, 0.0018, Color(0.15 * grey, 0.115 * grey, 0.08 * grey), 4); }
  return g.normals();
}
Geo reedClump() {   // the rushes and reeds that grow where land meets fresh water
  Geo g; Rng r{2468};
  for (int i = 0; i < 16; i++) {
    const double a = r.in(0, TAU), d = r.in(0, 0.22), h = r.in(0.75, 1.0), lean = r.in(-0.08, 0.08);
      const V b{cos(a) * d, -0.05, sin(a) * d}, top = b.clone().add({lean + cos(a) * 0.06, h, sin(a) * 0.06});
    Color c = green(r, 75, 95, 30, 50, 20, 34); if (r() < 0.3) c.lerp(Color(0.34, 0.27, 0.13), 0.6);
      addTube(g, {b, b.clone().lerp(top, 0.5).add({0, 0, 0}), top}, 0.007, 0.0025, c, 3);
    if (i % 4 == 0) { const V hd = b.clone().lerp(top, 0.82); addTube(g, {hd, b.clone().lerp(top, 0.94)}, 0.009, 0.008, Color(0.2, 0.115, 0.055), 6); }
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
    for (int i = 0; i <= 6; i++) stem.push_back(at(i / 6.0)); addTube(g, stem, 0.014, 0.004, green(r, 62, 78, 30, 40, 20, 25), 3);
  for (int i = 1; i <= 11; i++) { const double t = i / 11.5, len = 0.34 * sin(PI * (0.12 + 0.85 * t)); for (int s : {-1, 1}) {
    const V d = V{(double)s, 0.45, -0.1}.normalize(); V w; w.crossVectors(d, {0, 0.2, 1}).normalize();
    addLeaf(g, at(t), d, w, len, len * 0.3, 0.012, len * 0.18, green(r, 76, 98, 34, 48, 20, 31), 1); } }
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
