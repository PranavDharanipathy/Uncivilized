// The grown examples of every tree species, and which of them stand where.
#include "forest.h"
#include "land.h"

const Species SPECIES[] = {
  {"kapok", Lf::Broad, 0.1, 0x5a9a3c, 0x8f9a3a}, {"jungle tree", Lf::Broad, 0.0, 0x4f9238, 0x4f9238},
  {"banyan", Lf::Glossy, 0.0, 0x468436, 0x468436}, {"teak", Lf::Glossy, 0.95, 0x6fa542, 0xb08a3a},
  {"acacia", Lf::Feathery, 0.35, 0x8aa24c, 0xa79a52}, {"cloud-forest tree", Lf::Broad, 0.0, 0x54894a, 0x54894a},
  {"maple", Lf::Lobed, 1.0, 0x62a040, 0xc8501e}, {"spruce", Lf::Needle, 0.0, 0x44754c, 0x44754c}};

struct Grower {
  Proto& tree; Dice d;
  int seg(const V& a, const V& b, double r, K k, int parent, int prev = -1) { tree.segs.push_back({a, b, r, k, parent, prev}); return (int)tree.segs.size() - 1; }
  V along(int s, double t) { return tree.segs[s].a.clone().lerp(tree.segs[s].b, t); }
  void puff(int s, double t, double r, double up = 0.25) { V p = along(s, t); p.y += r * up; tree.puffs.push_back({p, r, s, t}); }

  // a trunk of several lengths that wanders a little
  std::vector<int> trunk(double h, double r, int n, double wander) {
    std::vector<int> t; V p{0, -0.4, 0}; const double lx = d.in(-wander, wander), lz = d.in(-wander, wander), step = (h + 0.4) / n; V dir{lx, 1, lz};
    for (int i = 0; i < n; i++) {
      dir.x = clamp(dir.x * 0.7 + d.in(-wander, wander), -0.35, 0.35); dir.z = clamp(dir.z * 0.7 + d.in(-wander, wander), -0.35, 0.35);
      const V q = p.clone().addScaledVector(dir.clone().normalize(), step); const int last = i ? t.back() : -1;
      t.push_back(seg(p, q, r * pow(0.72, i), K::Trunk, last, last)); p = q;
    }
    return t;
  }
  int on(const std::vector<int>& t, double y, double& f) { const double k = clamp(y, 0, 0.999) * (double)t.size(); f = k - floor(k); return t[(int)k]; }
  // a limb in two lengths that turns up toward the light, with side shoots
  std::array<int, 2> limb(int parent, const V& p, double az, double slope, double len, double r, double lift, int shoots, double leaf) {
    V a = V{cos(az), slope, sin(az)}.normalize(); const V m = p.clone().addScaledVector(a, len * 0.52); az += d.in(-0.35, 0.35);
    const V b = V{cos(az), slope + lift, sin(az)}.normalize();
    const int s1 = seg(p, m, r, K::Branch, parent), s2 = seg(m, m.clone().addScaledVector(b, len * 0.48), r * 0.72, K::Branch, s1, s1);
    for (int i = 0; i < shoots; i++) {
      const int host = i % 3 == 0 ? s1 : s2; const double t = d.in(0.35, 0.95), l = len * d.in(0.28, 0.46), a2 = az + (i % 2 ? 1 : -1) * d.in(0.55, 1.15);
      const double up = slope + lift + d.in(-0.05, 0.3), thick = std::max(0.035, r * d.in(0.38, 0.5)); const V q = along(host, t), e = V{cos(a2), up, sin(a2)}.normalize();
      const int s = seg(q, q.clone().addScaledVector(e, l), thick, K::Branch, host); puff(s, 0.95, leaf * d.in(0.8, 1.1)); if (l > 2.4) puff(s, 0.5, leaf * 0.7);
    }
    puff(s2, 1, leaf * d.in(0.95, 1.2)); puff(s2, 0.45, leaf * 0.75); return {s1, s2};
  }
  void buttress(double r, int n, double out, double up) {
    const double a0 = d() * TAU;
    for (int i = 0; i < n; i++) { const double a = a0 + i * TAU / n + d.in(-0.25, 0.25); seg({cos(a) * out, -0.35, sin(a) * out}, {cos(a) * r * 0.5, up, sin(a) * r * 0.5},
      r * 0.34, K::Trunk, -2); }
  }
  // limbs spiralling up a trunk by the golden angle, from height lo to hi
  struct Whorl { int n; double lo, hi, slope0, slope1, len0, len1, shrink, r, thin, lift; int shoots; double leaf; };
  void spiral(const std::vector<int>& t, const Whorl& w) {
    double az = d() * TAU, f;
    for (int i = 0; i < w.n; i++) {
      const double k = (double)i / w.n; az += 2.4 + d.in(-0.3, 0.3); const int s = on(t, lerp(w.lo, w.hi, k), f);
      const double slope = d.in(w.slope0, w.slope1), len = d.in(w.len0, w.len1) * (1.1 - w.shrink * k);
        limb(s, along(s, f), az, slope, len, w.r - w.thin * k, w.lift, w.shoots, w.leaf);
    }
  }
  void kapok() {   // buttressed, with a wide umbrella above everything else
    tree.h = d.in(30, 38); auto t = trunk(tree.h * 0.9, 1.2, 4, 0.04); buttress(1.2, 9, 2.5, 4.4);
    spiral(t, {9, 0.6, 0.99, 0.3, 0.4, 6.5, 9.5, 0.35, 0.27, 0.1, 0.1, 4, 2.6}); puff(t.back(), 1, 3);
  }
  void jungle() {
    tree.h = d.in(15, 23); const double r = d.in(0.34, 0.5); auto t = trunk(tree.h * 0.94, r, 3, 0.09); if (d() < 0.6) buttress(r, 6, r * 2, r * 3.4);
    spiral(t, {8, 0.26, 0.96, 0.1, 0.5, 3.2, 5.4, 0.4, 0.15, 0.05, 0.22, 2, 1.75}); puff(t.back(), 1, 2.2); puff(t.back(), 0.8, 1.9);
    for (int k = 0; k < 3; k++) { const int s = (int)(d() * tree.segs.size()); const double t2 = d.in(0.5, 0.9), drop = d(); const V p = along(s, t2);
      if (tree.segs[s].kind == K::Branch && p.y > 7) seg({p.x, p.y - lerp(4, p.y - 2, drop), p.z}, p, 0.045, K::Vine, s); }
  }
  void banyan() {   // one tree that becomes a grove: far-reaching limbs let down roots that thicken into trunks
    tree.h = d.in(14, 18); auto t = trunk(tree.h * 0.62, 1.15, 2, 0.06); double f;
    for (int i = 0; i < 9; i++) { const double a = i / 9.0 * TAU + d.in(-0.2, 0.2), o = d.in(1.1, 1.7), top = d.in(4, 7.5), r = d.in(0.16, 0.34);
      seg({cos(a) * o, -0.4, sin(a) * o}, {cos(a + 0.2) * 0.75, top, sin(a + 0.2) * 0.75}, r, K::Trunk, -2); }
    for (int i = 0; i < 8; i++) {
      const double a = i / 8.0 * TAU + d.in(-0.2, 0.2), y = d.in(0.5, 0.94), L = d.in(9, 14.5); const int s = on(t, y, f);
        auto l = limb(s, along(s, f), a, 0.16, L, 0.34, 0.02, 5, 2.3);
      for (int k = 0; k < 3; k++) {
        const int host = l[k ? 1 : 0]; const double tt = k ? d.in(0.2, 0.95) : d.in(0.75, 0.95), dx = d.in(-0.3, 0.3), dz = d.in(-0.3, 0.3), r = d.in(0.1, 0.26), drop = d();
          const V p = along(host, tt);
        if (d() < 0.72) seg({p.x + dx, -0.5, p.z + dz}, p, r, K::Trunk, -2); else seg({p.x, p.y - lerp(2, p.y - 1.6, drop), p.z}, p, 0.04, K::Vine, host);
      }
    }
    spiral(t, {5, 0.96, 0.99, 0.85, 1.05, 5, 7.5, 0.1, 0.22, 0, 0.1, 3, 2.3}); puff(t.back(), 1, 3);
  }
  void teak() { tree.h = d.in(17, 24); auto t = trunk(tree.h * 0.94, 0.36, 3, 0.04); spiral(t, {8, 0.45, 0.97, 0.45, 0.65, 3, 4.4, 0.4, 0.13, 0.04, 0.25, 2, 1.6});
    puff(t.back(), 1, 1.8); }
  void acacia() {   // a flat table of leaves
    tree.h = d.in(7, 10); auto t = trunk(tree.h * 0.45, 0.26, 2, 0.16);
    for (int i = 0; i < 5; i++) { const double a = i / 5.0 * TAU + d.in(-0.3, 0.3), L = d.in(4.4, 6.2);
      limb(t.back(), along(t.back(), 0.75 + 0.05 * i), a, 0.85, L, 0.15, -0.62, 4, 1.45); }
  }
  void gnarled() { tree.h = d.in(8, 13); auto t = trunk(tree.h * 0.85, 0.36, 4, 0.34); spiral(t, {8, 0.22, 0.96, 0, 0.6, 2.6, 4.6, 0.3, 0.14, 0.03, 0.15, 3, 1.35});
    puff(t.back(), 1, 1.6); }
  void maple() { tree.h = d.in(14, 20); auto t = trunk(tree.h * 0.88, 0.44, 3, 0.07); spiral(t, {10, 0.24, 0.96, 0.4, 0.6, 3.6, 5.6, 0.6, 0.17, 0.07, 0.3, 3, 1.75});
    puff(t.back(), 1, 1.9); }
  void spruce() {   // whorls of drooping boughs, shorter toward the tip
    tree.h = d.in(17, 27); auto t = trunk(tree.h, 0.02 * tree.h, 4, 0.012); const int rows = (int)(tree.h / 1.75); double az = d() * TAU, f;
    for (int i = 0; i < rows; i++) {
      const double y = 0.1 + 0.88 * i / rows, L = (1 - y) * tree.h * 0.2 + 0.5; const int s = on(t, y, f), m = 3 + i % 2;
      for (int k = 0; k < m; k++) {
        az += TAU / m + d.in(-0.2, 0.2); const V p = along(s, f), e = V{cos(az), -0.16 - 0.14 * (1 - y), sin(az)}.normalize();
        const int b = seg(p, p.clone().addScaledVector(e, L), std::max(0.035, 0.016 * L + 0.02), K::Branch, s); puff(b, 0.62, std::max(0.6, L * 0.56), -0.15);
      }
      az += 0.6;
    }
    puff(t.back(), 0.97, 0.6);
  }
  void grow() {
    switch (tree.sp) {
      case Sp::Kapok: kapok(); break; case Sp::Jungle: jungle(); break; case Sp::Banyan: banyan(); break; case Sp::Teak: teak(); break;
      case Sp::Acacia: acacia(); break; case Sp::Gnarled: gnarled(); break; case Sp::Maple: maple(); break; default: spruce();
    }
    for (auto& q : tree.puffs) tree.spread = std::max(tree.spread, hypot(q.p.x, q.p.z) + q.r);
  }
};
const Proto& protoOf(Sp s, int v) {
  static const std::vector<Proto> all = [] {
    std::vector<Proto> o;
    for (int k = 0; k < (int)Sp::N; k++) for (int i = 0; i < VARIANTS; i++) { Proto p; p.sp = (Sp)k; p.variant = i; Grower{p, Dice((uint32_t)(k * 97 + i * 13 + 5))}.grow();
      o.push_back(std::move(p)); }
    return o; }();
  return all[(int)s * VARIANTS + v];
}

// ================================================================= what grows where
bool plantable(double x, double z, double& h, double steepest) {
  if (x > GRID.x0 - 4 && x < GRID.x0 + GRID.size + 4 && z > GRID.z0 - 4 && z < GRID.z0 + GRID.size + 4) return false;   // the island is already planted
  h = landH(x, z); if (h < 2.2) return false; const double e = 1.2, sx = (landH(x + e, z) - landH(x - e, z)) / (2 * e), sz = (landH(x, z + e) - landH(x, z - e)) / (2 * e);
  if (hypot(sx, sz) > steepest) return false; ReachHit q; if (streamQuery(x, z, q, 2.5)) return false;
  if (const int l = lakeAt(x, z); l >= 0 && h < LAKES[l].y + 0.3) return false;
  for (auto& c : CAVES) if (fabs(c.mouth.x - x) < 9 && fabs(c.mouth.z - z) < 9) return false;   // keep cave mouths clear
  return true;
}
std::vector<TreeAt> plantTrees(int cx, int cz) {
  static const double MIX[BIOS][(int)Sp::N] = {   // chance that a 6 x 6 m plot holds each species
    //kapok jungle banyan teak  acacia gnarled maple spruce
    {0.05, 0.62, 0.02,  0,    0,     0,    0,    0},      // rainforest
    {0,    0.10, 0.055, 0.42, 0.03,  0,    0,    0},      // monsoon forest
    {0,    0,    0.004, 0,    0.085, 0,    0,    0},      // savanna
    {0,    0.06, 0,     0,    0,     0.68, 0,    0.04},   // cloud forest
    {0,    0,    0,     0,    0,     0.02, 0.46, 0.08},   // temperate forest
    {0,    0,    0,     0,    0,     0,    0.03, 0.60},   // taiga
    {0,    0,    0,     0,    0,     0,    0,    0.05}};  // alpine
  std::vector<TreeAt> out; Dice d((uint32_t)cx * 73856093u ^ (uint32_t)cz * 19349663u ^ 83492791u); const int n = 8; const double s = CHUNK / n;
  for (int j = 0; j < n; j++) for (int i = 0; i < n; i++) {
    const double x = cx * CHUNK + (i + d.in(0.15, 0.85)) * s, z = cz * CHUNK + (j + d.in(0.15, 0.85)) * s, pick = d(), yaw = d() * TAU, size = d(), tint = d(), var = d(); double h;
    // clearings and thickets
    if (!plantable(x, z, h, 0.75)) continue; const Clime c = climeAt(x, z, h); const double patch = clamp(0.95 + 1.1 * fbm(x * 0.014 + 70, z * 0.014, 3), 0.1, 1.35);
    double acc = 0; int sp = -1; for (int k = 0; k < (int)Sp::N && sp < 0; k++) { for (int b = 0; b < BIOS; b++) acc += c.w[b] * MIX[b][k] * patch; if (pick < acc) sp = k; }
    if (sp < 0) continue; bool clash = false; auto giant = [](Sp q) { return q == Sp::Banyan || q == Sp::Kapok; };
    for (auto& t : out) { const double o = hypot(t.p.x - x, t.p.z - z), room = giant((Sp)sp) || giant(t.sp) ? (giant(t.sp) ? protoOf(t.sp, 0) : protoOf((Sp)sp,
      0)).spread * 0.45 : s * 0.6; if (o < room) clash = true; }
    if (clash) continue; const double stunt = clamp(1 - 0.55 * c.w[(int)Bio::Alpine] - 0.25 * c.w[(int)Bio::Savanna] * ((Sp)sp != Sp::Acacia), 0.35, 1);
    out.push_back({(Sp)sp, (int)(var * VARIANTS), {x, h, z}, yaw, lerp(0.78, 1.14, size) * stunt, (float)tint});
  }
  return out;
}
