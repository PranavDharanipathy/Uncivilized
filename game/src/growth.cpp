// The grown examples of every tree species, and which of them stand where.
#include "forest.h"
#include "land.h"
#include <algorithm>

const Species SPECIES[] = {
  // A leaf sends back about 13 percent of green light (9 to 19 measured) and less of red and blue (research: real-trees C40 to C43): these greens sit in that range
  {"kapok", Lf::Broad, 0.1, 0x4a7436, 0x8f9a3a}, {"jungle tree", Lf::Broad, 0.0, 0x416c33, 0x416c33},
  {"banyan", Lf::Glossy, 0.0, 0x38602e, 0x38602e}, {"teak", Lf::Glossy, 0.95, 0x56763a, 0xb08a3a},
  {"acacia", Lf::Feathery, 0.35, 0x6b7644, 0xa79a52}, {"cloud-forest tree", Lf::Broad, 0.0, 0x43683c, 0x43683c},
  {"maple", Lf::Lobed, 1.0, 0x4c7638, 0xc8501e}, {"spruce", Lf::Needle, 0.0, 0x36543a, 0x36543a}, {"cecropia", Lf::Lobed, 0.0, 0x587840, 0x587840},
  {"dipterocarp", Lf::Glossy, 0.0, 0x4d7034, 0x4d7034}, {"understorey tree", Lf::Broad, 0.0, 0x35602f, 0x35602f}, {"oak", Lf::Lobed, 0.9, 0x486a34, 0x9a6a2c},
  {"birch", Lf::Broad, 1.0, 0x63803c, 0xd2ae34}, {"pine", Lf::Needle, 0.0, 0x47663f, 0x47663f}, {"silk-cotton tree", Lf::Broad, 0.9, 0x587a38, 0xa8983c}};

// How old each grown example is, as a share of its full height. A forest is mostly thin young stems with a few big ones among them: the number of stems of a
// girth falls about as the square of the girth (research: tree-forms), and SHARE is how often a tree of each age is met where many grow together.
static const double AGE[VARIANTS] = {1.0, 0.9, 0.74, 0.5, 0.34, 0.17}, SHARE[VARIANTS] = {0.06, 0.08, 0.16, 0.20, 0.24, 0.26};

struct Arm { double len, r, el, lift, wander, leaf; int shoots, forks; };   // el: how steeply it leaves, from the level; lift: how much it turns up (or sags) on the way
static V heading(double az, double el) { return {cos(az) * cos(el), sin(el), sin(az) * cos(el)}; }
static Arm mix(const Arm& a, const Arm& b, double k) {
  return {lerp(a.len, b.len, k), lerp(a.r, b.r, k), lerp(a.el, b.el, k), lerp(a.lift, b.lift, k), lerp(a.wander, b.wander, k), lerp(a.leaf, b.leaf, k),
    k < 0.5 ? a.shoots : b.shoots,
    k < 0.5 ? a.forks : b.forks};
}

// Wood here is never one straight piece. Everything that grows is a run of short lengths, each carrying on from the end of the last, turning a little, thinning as
// it goes; a run divides into runs whose wood together is as thick as it was (Leonardo's rule: the squares of the radii add up).
struct Grower {
  Proto& tree; Dice d; double age = 1;
  int seg(const V& a, const V& b, double r, K k, int parent, int prev = -1) { tree.segs.push_back({a, b, r, k, parent, prev}); return (int)tree.segs.size() - 1; }
  V along(int s, double t) { return tree.segs[s].a.clone().lerp(tree.segs[s].b, t); }
  V way(int s) { return tree.segs[s].b.clone().sub(tree.segs[s].a).normalize(); }
  // The leaves carry on where the wood ends: twigs grow on along the limb and turn up to the light. Conifers and umbrella crowns hold them in flat sprays.
  void puff(int s, double t, double r) {
    const Sp k = tree.sp; const bool needle = k == Sp::Spruce; const double up = needle ? 0.04 : k == Sp::Acacia ? 0.3 : k == Sp::Pine ? 0.8 : k == Sp::Dipterocarp ? 0.75 : 0.55;
    const double flat = needle ? 0.34 : k == Sp::Acacia ? 0.42 : k == Sp::Pine ? 0.7 : 0.8, x = d.in(-0.3, 0.3), y = d.in(-0.15, 0.2), z = d.in(-0.3, 0.3);
    V axis = tree.segs[s].b.clone().sub(tree.segs[s].a).normalize(); axis.multiplyScalar(0.8).add({x, y + up, z}).normalize(); const V p = along(s, t);
    tree.puffs.push_back({p.clone().addScaledVector(axis, r * 0.5), r, s, t, axis, flat});
  }

  std::vector<int> run(int parent, V p, V dir, double len, double r0, double r1, double lift, double wander, int prev = -1, K kind = K::Branch) {
    const int n = (int)clamp(ceil(len / clamp(r0 * 13, 0.7, 2.4)), 1, 7); std::vector<int> c;
    for (int i = 0; i < n; i++) {
      const double step = len / n * d.in(0.85, 1.15), wx = d.in(-wander, wander), wy = d.in(-wander, wander), wz = d.in(-wander, wander);
        const V q = p.clone().addScaledVector(dir, step);
      c.push_back(seg(p, q, lerp(r0, r1, (double)i / n), kind, i ? c.back() : parent, i ? c.back() : prev)); p = q; dir.add({wx, wy * 0.6 + lift / n, wz}).normalize();
    }
    return c;
  }
  // The trunk: it wanders and comes back to the upright, and thins from r to r1. curve > 1 keeps it thick for most of its height, as a tree that sheds its lower limbs is
  std::vector<int> bole(double h, double r, double r1, double wander, double curve) {
    std::vector<int> t; V p{0, -0.4, 0}, dir{d.in(-wander, wander), 1, d.in(-wander, wander)}; const int n = (int)clamp(ceil(h / clamp(r * 11, 0.9, 4.2)), 2, 9);
    for (int i = 0; i < n; i++) {
      const V q = p.clone().addScaledVector(dir.clone().normalize(), (h + 0.4) / n); const int last = i ? t.back() : -1;
      t.push_back(seg(p, q, lerp(r, r1, pow((double)i / n, curve)), K::Trunk, last, last)); p = q;
      dir.x = clamp(dir.x * 0.45 - p.x * 0.05 + d.in(-wander, wander), -0.5, 0.5); dir.z = clamp(dir.z * 0.45 - p.z * 0.05 + d.in(-wander, wander), -0.5, 0.5);
    }
    return t;
  }
  int on(const std::vector<int>& t, double y, double& f) { const double k = clamp(y, 0, 0.999) * (double)t.size(); f = k - floor(k); return t[(int)k]; }
  void leafy(const std::vector<int>& c, double l, double r) { puff(c.back(), 0.92, r); if (l > r * 2.3) puff(c[c.size() / 2], c.size() > 1 ? 0.25 : 0.45, r * 0.78); }

  // A limb: a run with shoots to its left and right by turns, the inner third bare where it is shaded. At its end it may fork: the two arms stand about 67 degrees
  // apart, the thicker one, 0.77 of the limb, leaving its line less than the thinner (research: tree-forms).
  void limb(int parent, const V& p, const V& dir, double len, double r, const Arm& a, int forks, int prev = -1) {
    const auto c = run(parent, p, dir, len, r, r * (forks ? 0.7 : 0.3), a.lift, a.wander, prev); const int n = (int)c.size(), m = forks == a.forks ? a.shoots : (a.shoots + 1) / 2;
    double side = d() < 0.5 ? 1 : -1;
    for (int i = 0; i < m; i++) {
      const double k = (i + d.in(0.15, 0.85)) / m, u = lerp(0.32, 0.95, k) * n, ang = side * d.in(0.6, 1.15), up = d.in(-0.12, 0.3), l = std::max(0.5,
        len * (0.56 - 0.26 * k) * d.in(0.7,
        1.2)), big = d.in(0.8, 1.1);
      const int s = c[std::min(n - 1, (int)u)]; const V h = way(s), q = along(s, u - floor(u)); side = -side;
      const V e = V{h.x * cos(ang) - h.z * sin(ang), h.y * 0.6 + up, h.x * sin(ang) + h.z * cos(ang)}.normalize();
      const double rs = std::min(tree.segs[s].r * 0.62, std::max(0.014, l * 0.021)); leafy(run(s, q, e, l, rs, rs * 0.35, a.lift * 0.8, a.wander * 1.2), l, a.leaf * big);
    }
    if (!forks) { leafy(c, len * 0.6, a.leaf * d.in(0.9, 1.15)); return; }
    const V h = way(c.back()), end = tree.segs[c.back()].b; const double tilt = d.in(-0.6, 0.6), open = d.in(0.96, 1.38), l1 = d.in(0.5, 0.75), l2 = d.in(0.4, 0.62);
    V n1 = V{-h.z, 0, h.x}.normalize().multiplyScalar(side * cos(tilt)); n1.y += sin(tilt);
    auto turned = [&](double by) { return h.clone().multiplyScalar(cos(by)).addScaledVector(n1, sin(by)).normalize(); };
    limb(c.back(), end, turned(open * 0.36), len * l1, r * 0.7, a, forks - 1, c.back()); limb(c.back(), end, turned(-open * 0.64), len * l2, r * 0.5, a, forks - 1);
  }
  // limbs round a trunk from height lo to hi, each a golden-angle turn from the last but never exactly: low ones as `low`, high ones as `high`
  void crown(const std::vector<int>& t, int n, double lo, double hi, const Arm& low, const Arm& high) {
    double az = d() * TAU, f;
    for (int i = 0; i < n; i++) {
      const double k = (i + d.in(0.1, 0.9)) / n, big = d.in(0.72, 1.18), el = d.in(-0.14, 0.14); az += 2.4 + d.in(-0.45, 0.45); const int s = on(t, lerp(lo, hi, k), f);
        Arm a = mix(low, high, k);
      a.len *= big; a.r = std::min(a.r * sqrt(big), tree.segs[s].r * 0.72); a.el += el; if (big < 0.85) a.forks = 0;
        limb(s, along(s, f), heading(az, a.el), a.len, a.r, a, a.forks);
    }
  }
  // the top of a trunk that divides: n arms, the first carrying the trunk's own line on
  void divide(const std::vector<int>& t, int n, Arm a) {
    const int s = t.back(); const V top = tree.segs[s].b, h = way(s); const double az = d() * TAU;
    for (int i = 0; i < n; i++) { const double turn = az + i * TAU / n + d.in(-0.35, 0.35), el = a.el + d.in(-0.12, 0.12), big = d.in(0.85, 1.15); V e = heading(turn, el);
      if (!i) e.lerp(h, 0.45).normalize(); limb(s, top, e, a.len * big, std::min(a.r * big, tree.segs[s].r * 0.8), a, a.forks, i ? -1 : s); }
  }
  // Plank roots: thin walls of wood between a root and the trunk, which big tropical trees grow on shallow soil, larger on one side of the tree than the other
  // (research: real-trees C16, C17). A wall is touched as rails laid one above the other, too close for a body to get between, and drawn as the one wall they make.
  void buttress(double r, int n, double out, double up) {
    const double a0 = d() * TAU, lean = d() * TAU, thick = clamp(0.11 * r, 0.07, 0.14);
    for (int i = 0; i < n; i++) {
      const double a = a0 + i * TAU / n + d.in(-0.3, 0.3), big = 1 + 0.45 * cos(a - lean), o = out * big * d.in(0.75, 1.2), u = up * big * d.in(0.7, 1.15);
      const int rails = std::max(1, (int)ceil(u / (2 * thick + 0.45))); const double bend = d.in(-0.35, 0.35);
      for (int k = 0; k < rails; k++) { const double ok = o * (1 - 0.5 * pow((double)k / rails, 1.6));   /* the wall's top edge sweeps down and out, steep at the trunk */
        const V in{cos(a) * r * 0.45, u * (k + 0.5) / rails, sin(a) * r * 0.45};
        const int s = seg({in.x + cos(a + bend) * ok, -0.35, in.z + sin(a + bend) * ok}, in, thick * (k % 2 ? 0.94 : 1), K::Trunk, -2); tree.segs[s].plank = 0.6 * u / rails; }
    }
  }
  // limbs that died in the shade and broke off leave stubs on the bare column
  void stubs(const std::vector<int>& t, double lo, double hi, int n) {
    for (int i = 0; i < n; i++) { double f; const int s = on(t, d.in(lo, hi), f); const double az = d() * TAU, up = d.in(-0.2, 0.6), len = d.in(0.25, 0.9), r = tree.segs[s].r;
      run(s, along(s, f), heading(az, up), len, std::max(0.018, r * 0.15), std::max(0.012, r * 0.08), 0, 0.25); }
  }
  void lianas(int n, double least) {   // climbers that went up with the tree and hang from its limbs
    const size_t all = tree.segs.size();
    for (int k = 0; k < n; k++) { const int s = (int)(d() * all); const double t = d.in(0.4, 0.9), drop = d(), r = lerp(0.016, 0.085, pow(d(), 2.2)); const V p = along(s, t);
      if (tree.segs[s].kind == K::Branch && tree.segs[s].r > 0.045 && p.y > least) seg({p.x, p.y - lerp(4, p.y - 1.6, drop), p.z}, p, r, K::Vine, s); }
  }
  // A young tree in the shade: a thin whippy leader and a few slight arms, whatever it will become
  void sapling(double h, double leaf, double el) {
    tree.h = h; const double r = 0.0085 * h + 0.004; const auto t = bole(h * 0.94, r, r * 0.25, 0.1, 1); const Arm a{h * 0.26, r * 0.5, el, 0.1, 0.16, leaf, 0, 0};
    crown(t, 5, 0.35, 0.93, a, mix(a, {h * 0.13, r * 0.35, el + 0.2, 0.1, 0.12, leaf * 0.8, 0, 0}, 0.99)); puff(t.back(), 1, leaf * 0.9);
  }

  // Ceiba pentandra: a straight column on plank roots. Its limbs come in level tiers, which it drops from below as it grows, so an old one is a bare grey pillar with
  // a few huge limbs spread wide above everything else (research: real-trees C17, C19; tree-forms)
  void kapok() {
    if (age < 0.3) return sapling(38 * age, 0.6, 0.15); tree.h = d.in(34, 42) * age; const double r = 1.2 * pow(age, 1.3), lo = age > 0.7 ? 0.66 : 0.4;
    const auto t = bole(tree.h * 0.9, r, r * 0.3, 0.05, 1.5); if (age > 0.45) buttress(r, 5 + (int)(d() * 3), r * 3.4, r * 3.7);
    if (age > 0.7) { crown(t, 7, lo, 0.95, {11.5 * age, r * 0.36, 0.16, 0.22, 0.12, 2.5, 3, 1}, {7 * age, r * 0.24, 0.55, 0.2, 0.12, 2.3, 2, 0});
      divide(t, 3, {5 * age, r * 0.24, 0.8, 0.1, 0.12, 2.3, 2, 0}); }
    else { double f, az = d() * TAU; const int rows = age > 0.4 ? 5 : 3; for (int i = 0; i < rows; i++) { const int s = on(t, lerp(lo, 0.97, (double)i / rows), f); az += 0.7;
      for (int k = 0; k < 3; k++) { az += TAU / 3 + d.in(-0.25, 0.25); const double L = tree.h * lerp(0.26, 0.12, (double)i / rows) * d.in(0.8, 1.15);
        const Arm a{L, r * 0.24, 0.08, 0.15, 0.1, L * 0.34, 1, 0};
        limb(s, along(s, f), heading(az, a.el), L, a.r, a, 0); } } puff(t.back(), 1, 1.3); }
    stubs(t, 0.3, lo - 0.04, 3); lianas(4, 8);
  }
  // A canopy tree: a bare column that shed its shaded lower limbs, its crown at the top where the light is. One example keeps a single leader, the next divides.
  void jungle() {
    if (age < 0.3) return sapling(25 * age, 0.55, 0.35); tree.h = d.in(21, 28) * age;
      const double r = 0.45 * pow(age, 1.45), lo = lerp(0.4, 0.56, age), L = lerp(1.6, 5.2, (age - 0.3) / 0.7);
    const bool forked = tree.variant % 2 == 1; const auto t = bole(tree.h * (forked ? 0.6 : 0.88), r, r * (forked ? 0.72 : 0.22), 0.13, 1.4);
      const double leaf = lerp(0.9, 1.75, age);
    if (age > 0.85) buttress(r, 5, r * 3.4, r * 3.4);
    if (forked) { divide(t, age > 0.6 ? 4 : 3, {L * 0.95, r * 0.5, 0.95, 0.15, 0.17, leaf, 2, 1});
      crown(t, age > 0.6 ? 4 : 2, 0.7, 0.96, {L * 0.8, r * 0.28, 0.25, 0.35, 0.17, leaf, 2, 0},
      {L * 0.8, r * 0.28, 0.4, 0.3, 0.17, leaf, 2, 0}); }
    else { crown(t, age > 0.6 ? 9 : 6, lo, 0.97, {L, r * 0.36, 0.2, 0.4, 0.17, leaf, 2, age > 0.6 ? 1 : 0}, {L * 0.55, r * 0.22, 0.85, 0.1, 0.15, leaf * 0.9, 1, 0});
      puff(t.back(), 1, leaf); }
    stubs(t, 0.2, (forked ? 0.65 : lo) - 0.04, age > 0.6 ? 4 : 2); lianas(age > 0.6 ? 5 : 1, 6);
  }
  // A dipterocarp, the giant of Asian rainforest: a clean bole for two thirds of its height, then a crown of many domes, like a cauliflower (research: tree-forms)
  void dipterocarp() {
    if (age < 0.3) return sapling(36 * age, 0.6, 0.3); tree.h = d.in(34, 44) * age; const double r = 0.72 * pow(age, 1.4), grown = age > 0.7;
    const auto t = bole(tree.h * (grown ? 0.76 : 0.92), r, r * (grown ? 0.66 : 0.2), 0.045, 1.6); if (age > 0.8) buttress(r, 6, r * 2.4, r * 2.6);
    if (grown) { divide(t, 4, {6.4 * age, r * 0.46, 0.85, 0.1, 0.15, 2.1, 2, 1});
      crown(t, 4, 0.8, 0.98, {6.5 * age, r * 0.3, 0.3, 0.5, 0.15, 2, 2, 1}, {6 * age, r * 0.3, 0.5, 0.4, 0.15, 2, 2, 1}); }
    else { crown(t, 7, 0.52, 0.96, {tree.h * 0.17, r * 0.32, 0.5, 0.2, 0.12, 1.15, 1, 0}, {tree.h * 0.09, r * 0.2, 0.9, 0.1, 0.12, 0.95, 1, 0}); puff(t.back(), 1, 1.1); }
    stubs(t, 0.3, grown ? 0.75 : 0.5, 3); lianas(grown ? 4 : 1, 8);
  }
  // A small tree that lives its whole life in the shade: low, slight and wide, its long arms bowed down to hold every leaf flat to what light there is
  void understorey() {
    tree.h = d.in(6.5, 9.5) * lerp(0.4, 1, age); const double r = 0.012 * tree.h * lerp(0.8, 1.2, age), L = tree.h * d.in(0.3, 0.42);
      const auto t = bole(tree.h * 0.85, r, r * 0.3, 0.2, 1);
    const int n = age > 0.4 ? 8 : 5; crown(t, n, 0.28, 0.97, {L, r * 0.42, 0.45, -0.5, 0.2, L * 0.36, age > 0.4 ? 2 : 1, 0}, {L * 0.7, r * 0.34, 0.75, -0.6, 0.2, L * 0.32, 1, 0});
      puff(t.back(), 1, L * 0.34);
  }
  // Ficus benghalensis: one tree that becomes a grove. Its trunk is not a column but many roots that came down round the first one and grew together. Its limbs go
  // out level and far, further than wood could reach unheld, and let down roots every two metres or so: hanging threads in clusters, thin pale cords, and those that
  // reached the ground, drew tight and thickened into trunks of every size (research: tree-forms, banyan)
  void prop(int host, double t, double r) {   // a root that reached the ground: a taut, crooked pillar of a few roots grown together, broad where it meets the soil
    const V top = along(host, t); r = std::min(r, tree.segs[host].r * 0.85); const double ox = d.in(-0.5, 0.5), oz = d.in(-0.5, 0.5);
      const int strands = r > 0.1 ? 3 : r > 0.06 ? 2 : 1;
    for (int k = 0; k < strands; k++) { const double a = k * 2.2 + ox * 6, off = k ? r * 1.15 : 0, q = k ? r * d.in(0.35, 0.6) : r, turn = d.in(-1.2, 1.2), w = 0.07 + 0.5 * r;
      const double m1 = d.in(0.2, 0.34), m2 = d.in(0.58, 0.8), x1 = d.in(-w, w), z1 = d.in(-w, w), x2 = d.in(-w, w), z2 = d.in(-w, w);
      const V foot{top.x + ox + cos(a) * off * 2.1, -0.5, top.z + oz + sin(a) * off * 2.1},
        p1{lerp(foot.x, top.x, m1) + (k ? 0 : x1) + cos(a + turn * 0.5) * off * 0.4, top.y * m1, lerp(foot.z, top.z, m1) + (k ? 0 : z1) + sin(a + turn * 0.5) * off * 0.4},
        p2{lerp(foot.x, top.x, m2) + (k ? 0 : x2) + cos(a + turn) * off, top.y * m2, lerp(foot.z, top.z, m2) + (k ? 0 : z2) + sin(a + turn) * off},
        up{top.x + cos(a + turn) * off * 0.3, top.y - (k ? r * 0.4 : 0), top.z + sin(a + turn) * off * 0.3};
      int s = seg(foot, p1, q * 1.18, K::Trunk, -2); s = seg(p1, p2, q, K::Trunk, -3, s); seg(p2, up, q * 0.86, K::Trunk, -3, s); }
    tree.segs[host].held = true;
  }
  void hanging(int host, double t, int n) {   // a cluster of roots still in the air: no two of a length, thinning to pale tips
    for (int i = 0; i < n; i++) { V p = along(host, clamp(t + d.in(-0.18, 0.18), 0, 1));
      const double r = d.in(0.007, 0.024), len = std::min(p.y - 0.7, d.in(0.5, 1) * d.in(0.6, 4.6)), sx = d.in(-0.09,
      0.09), sz = d.in(-0.09, 0.09); if (len < 0.4) continue; const V dir = V{sx, -1, sz}.normalize(); run(host, p, dir, len, r, r * 0.4, -0.2, 0.24); }
  }
  void banyan() {
    if (age < 0.3) return sapling(16 * age, 0.6, 0.4); tree.h = d.in(15, 19) * lerp(0.5, 1, age); const double r = 0.95 * pow(age, 1.2);
      const auto t = bole(tree.h * 0.5, r, r * 0.7, 0.1, 1.2); double f;
    const int cords = age > 0.6 ? 13 : 7;
    for (int i = 0; i < cords; i++) {   // the roots that clasp the first trunk, most fused into it, some standing off with a gap to look through
      const double a = i * TAU / cords + d.in(-0.22, 0.22), o = r * d.in(0.95, 1.75), top = tree.h * d.in(0.2, 0.5), q = r * d.in(0.13, 0.36), w = d.in(-0.3, 0.3),
        in = r * d.in(0.55, 0.85), my = d.in(0.3, 0.55);
      const V foot{cos(a) * o, -0.5, sin(a) * o}, mid{cos(a + w * 0.6) * lerp(o, in, 0.6), top * my, sin(a + w * 0.6) * lerp(o, in, 0.6)}, up{cos(a + w) * in * 0.7, top,
        sin(a + w) * in * 0.7};
      const V in2{up.x * 0.35, std::min(tree.h * 0.5, top + r * 1.6), up.z * 0.35};   /* and the end of each is lost inside the trunk */
      int s = seg(foot, mid, q * 1.15, K::Trunk, -2); s = seg(mid, up, q, K::Trunk, -3, s); seg(up, in2, q * 0.6, K::Trunk, -3, s);
    }
    const int arms = age > 0.6 ? 8 : 5; double az = d() * TAU; const Arm a{lerp(4, 13.5, age), r * 0.38, 0.32, -0.3, 0.13, 1.9, 4, age > 0.6 ? 1 : 0};
    for (int i = 0; i < arms; i++) {
      az += TAU / arms + d.in(-0.3, 0.3); const double big = d.in(0.75, 1.15); const int s = on(t, d.in(0.55, 0.99), f), first = (int)tree.segs.size();
      limb(s, along(s, f), heading(az, a.el + d.in(-0.1, 0.16)), a.len * 0.68 * big, a.r * sqrt(big), a, a.forks); const int last = (int)tree.segs.size(); double since = 0;
      for (int k = first; k < last; k++) {   // roots grow from the thick lengths, far enough out that the last prop does not already carry them
        const ProtoSeg q = tree.segs[k]; if (q.kind != K::Branch || q.r < 0.075) continue; const double reach = hypot(q.b.x, q.b.z); since += q.a.distanceTo(q.b);
          if (reach < r * 2.4) continue;
        const double pick = d(), at = d.in(0.2, 0.9), thick = d(); if (since > 2.1 && pick < 0.75) { prop(k, at, lerp(0.045, 0.24, thick * thick) * lerp(0.7, 1, age)); since = 0; }
        else hanging(k, at, 2 + (int)(pick * 5)); if (d() < 0.35) hanging(k, d(), 3);
      }
    }
    divide(t, 4, {5.6 * lerp(0.6, 1, age), r * 0.34, 0.95, -0.1, 0.17, 1.9, 2, 1}); lianas(age > 0.6 ? 12 : 4, 4);
  }
  void teak() {   // a straight grey-brown stem, limbs at a steep angle, big leaves
    if (age < 0.3) return sapling(23 * age, 0.55, 0.7); tree.h = d.in(18, 25) * age; const double r = 0.36 * pow(age, 1.35), L = lerp(1.7, 4.3, age);
      const auto t = bole(tree.h * 0.93, r, r * 0.2, 0.09, 1.1);
    crown(t, age > 0.6 ? 10 : 7, 0.42, 0.97, {L, r * 0.4, 0.5, 0.35, 0.16, 1.4, 2, 0}, {L * 0.5, r * 0.24, 0.9, 0.1, 0.14, 1.15, 1, 0}); puff(t.back(), 1, 1.3);
      stubs(t, 0.16, 0.4, 4);
  }
  // Bombax ceiba: grey, often spined, its level limbs in tiers with bare stem between, leafless in the dry months (research: tree-forms)
  void silkCotton() {
    if (age < 0.3) return sapling(28 * age, 0.5, 0.12); tree.h = d.in(23, 31) * age; const double r = 0.55 * pow(age, 1.35);
      const auto t = bole(tree.h * 0.95, r, r * 0.18, 0.06, 1.1); double f, az = d() * TAU;
    if (age > 0.8) buttress(r, 5, r * 2.2, r * 1.9); const int rows = age > 0.6 ? 5 : 4;
    for (int i = 0; i < rows; i++) { const double y = lerp(0.36, 0.96, (i + d.in(0, 0.5)) / rows); const int s = on(t, y, f), m = 3 + (int)(d() * 2.6); az += 0.5;
      for (int k = 0; k < m; k++) { az += TAU / m + d.in(-0.22, 0.22); const double L = tree.h * lerp(0.24, 0.1, (y - 0.36) / 0.6) * d.in(0.8, 1.15);
        const Arm a{L, r * 0.26 * (1.2 - y * 0.6), 0.1, 0.3, 0.12, L * 0.3, 2, 0};
        limb(s, along(s, f), heading(az, a.el + d.in(-0.08, 0.12)), L, a.r, a, 0); } }
    puff(t.back(), 1, 1.1);
  }
  // An umbrella thorn: several stems from one foot, or one that divides low, and a flat table of leaves where they all stop at one height
  void acacia() {
    tree.h = d.in(6.5, 10) * lerp(0.45, 1, age); const double r = 0.028 * tree.h * lerp(0.7, 1.1, age); const auto t = bole(tree.h * d.in(0.2, 0.42), r, r * 0.85, 0.24, 1);
      const int n = age > 0.4 ? 5 : 3;
    const double L = tree.h * 0.62; const Arm a{L, r * 0.58, 0.98, -0.75, 0.17, tree.h * 0.125, 2, 1}; divide(t, n, a);
    if (age > 0.6) crown(t, 2, 0.6, 0.95, {L * 1.05, r * 0.45, 0.8, -0.5, 0.18, tree.h * 0.125, 2, 1}, {L * 1.05, r * 0.45, 0.8, -0.5, 0.18, tree.h * 0.125, 2, 1});
      stubs(t, 0.4, 0.95, 2);
  }
  void gnarled() {   // a cloud-forest tree: short, crooked, forked low and often, never straight for a metre
    if (age < 0.25) return sapling(12 * age + 0.6, 0.45, 0.5); tree.h = d.in(9, 14) * age; const double r = 0.38 * pow(age, 1.3), L = tree.h * 0.33;
      const auto t = bole(tree.h * d.in(0.42, 0.62), r, r * 0.7, 0.42, 1);
    divide(t, age > 0.6 ? 3 : 2, {L * 1.05, r * 0.52, 0.8, 0.1, 0.34, 1.1, 2, 1});
      crown(t, age > 0.6 ? 5 : 3, 0.3, 0.95, {L, r * 0.36, 0.25, 0.3, 0.34, 1.1, 2, 1}, {L * 0.9, r * 0.34, 0.5, 0.2, 0.34, 1.05, 2, 0});
    stubs(t, 0.15, 0.5, 2); lianas(age > 0.6 ? 2 : 0, 3.5);
  }
  void maple() {   // an oval crown on limbs that rise steeply, dense and deep
    if (age < 0.3) return sapling(20 * age, 0.55, 0.7); tree.h = d.in(16, 22) * age; const double r = 0.4 * pow(age, 1.35), L = tree.h * 0.27;
      const auto t = bole(tree.h * 0.86, r, r * 0.2, 0.09, 1);
    crown(t, age > 0.6 ? 11 : 7, 0.26, 0.97, {L, r * 0.4, 0.6, 0.35, 0.14, 1.5, 2, age > 0.6 ? 1 : 0}, {L * 0.5, r * 0.24, 1.0, 0.1, 0.13, 1.25, 1, 0}); puff(t.back(), 1, 1.3);
      stubs(t, 0.1, 0.25, 1);
  }
  void oak() {   // a short thick bole that breaks into a few heavy, crooked limbs, wider than it is tall when it has room
    if (age < 0.3) return sapling(16 * age, 0.5, 0.5); tree.h = d.in(14, 20) * age; const double r = 0.52 * pow(age, 1.3), L = tree.h * 0.36;
      const auto t = bole(tree.h * d.in(0.3, 0.45), r, r * 0.82, 0.12, 1);
    divide(t, age > 0.6 ? 4 : 3, {L * 0.95, r * 0.5, 0.85, 0.05, 0.27, 1.45, 3, 1});
      crown(t, age > 0.6 ? 4 : 3, 0.55, 0.97, {L, r * 0.42, 0.18, 0.3, 0.28, 1.4, 3, 1}, {L, r * 0.42, 0.35, 0.25, 0.28, 1.4, 3, 1});
    stubs(t, 0.3, 0.6, 2);
  }
  void birch() {   // slight and pale, one leader, steep thin arms whose ends hang straight down
    if (age < 0.3) return sapling(18 * age, 0.45, 0.8); tree.h = d.in(15, 21) * age; const double r = 0.17 * pow(age, 1.1), L = tree.h * 0.2;
      const auto t = bole(tree.h * 0.95, r, r * 0.16, 0.08, 0.9);
    crown(t, age > 0.6 ? 14 : 9, 0.3, 0.98, {L, r * 0.36, 0.85, -1.5, 0.1, 0.9, 2, 0}, {L * 0.5, r * 0.26, 1.05, -1.1, 0.1, 0.75, 1, 0}); puff(t.back(), 1, 0.7);
      stubs(t, 0.12, 0.3, 2);
  }
  void pine() {   // Scots pine: a cone when young; old, a long bare stem with a flat, broken top on a few crooked limbs
    if (age < 0.3) return sapling(21 * age, 0.4, 0.3); tree.h = d.in(18, 26) * age;
      const double r = 0.32 * pow(age, 1.2), old = smooth(0.5, 0.9, age), L = tree.h * lerp(0.17, 0.2, old);
    const auto t = bole(tree.h * 0.93, r, r * 0.3, lerp(0.06, 0.12, old), 1.2); crown(t, 9, lerp(0.3, 0.62, old), 0.98, {L, r * 0.36, 0.05, 0.3, lerp(0.12, 0.3, old), 0.95, 3, 0},
      {L * lerp(0.4, 0.8, old), r * 0.3, lerp(0.7, 0.35, old), 0.2, lerp(0.12, 0.3, old), 0.9, 2, 0}); puff(t.back(), 1, 0.9); stubs(t, 0.2, lerp(0.3, 0.6, old), 7);
  }
  void spruce() {   // whorls of boughs that sag and turn up again at the end, shorter toward the tip; the angle from the stem closes from 74 degrees to 64 (research: tree-forms)
    tree.h = d.in(20, 30) * age; const double r = 0.0155 * tree.h; const auto t = bole(tree.h, r, 0.03, 0.025, 1);
      const int rows = (int)clamp(tree.h / lerp(0.75, 1.7, age), 3, 16); double az = d() * TAU, f;
    for (int i = 0; i < rows; i++) {
      const double y = lerp(age > 0.6 ? 0.13 : 0.05, 0.975, (i + d.in(-0.2, 0.2)) / rows), L = (pow(1 - y, 0.85) * tree.h * lerp(0.26, 0.19, age) + 0.25) * d.in(0.85, 1.12);
        const int s = on(t, y, f), m = 3 + (int)(d() * 2.2);
      for (int k = 0; k < m; k++) {
        az += TAU / m + d.in(-0.28, 0.28); const double l = L * d.in(0.72, 1.12), el = d.in(-0.12, 0.12) + lerp(-0.12, 0.42, y);
          const auto c = run(s, along(s, f), heading(az, el), l, 0.011 * l + 0.012, 0.01, 0.35,
          0.07); for (size_t j = 0; j < c.size(); j++) if (l > 1.2 || j + 1 == c.size())
            puff(c[j], c.size() == 1 ? 0.3 : 0.45, std::max(0.35, l * (j + 1 == c.size() ? 0.42 : 0.36)));
      }
      az += 0.6;
    }
    puff(t.back(), 0.97, 0.45);
  }
  // Cecropia: a pioneer of gaps and edges. A thin pale pole on stilt roots, a few arms that leave wide and turn up like a candelabrum, and big round leaves only at
  // their ends (research: real-trees C26). Its leaf is drawn with the lobed leaf the maple uses, which is smaller than the real one.
  void cecropia() {
    tree.h = d.in(9, 15) * lerp(0.35, 1, age); const double r = 0.0095 * tree.h, a0 = d() * TAU; const auto t = bole(tree.h * 0.9, r, r * 0.55, 0.08, 1);
    if (age > 0.4) for (int i = 0; i < 5; i++) { const double a = a0 + i * TAU / 5 + d.in(-0.3, 0.3), o = d.in(0.3, 0.6), top = d.in(0.4, 0.95);
      const V foot{cos(a) * o, -0.35, sin(a) * o}, mid{cos(a) * o * 0.62, top * 0.62, sin(a) * o * 0.62}; const int s = seg(foot, mid, r * 0.36, K::Trunk, -2);
        seg(mid, {cos(a) * r * 0.4, top, sin(a) * r * 0.4}, r * 0.4,
        K::Trunk, -3, s); }
    const int arms = age > 0.4 ? 3 + (int)(d() * 4) : 0; if (arms) { const Arm a{tree.h * 0.24, r * 0.6, 0.15, 1.5, 0.09, 1.15, 0, 0}; crown(t, arms, 0.55, 0.95, a, a);
      } puff(t.back(), 1, 1.25);
  }
  void grow() {
    age = AGE[tree.variant];
    switch (tree.sp) {
      case Sp::Kapok: kapok(); break; case Sp::Jungle: jungle(); break; case Sp::Banyan: banyan(); break; case Sp::Teak: teak(); break; case Sp::Acacia: acacia(); break;
      case Sp::Gnarled: gnarled(); break; case Sp::Maple: maple(); break; case Sp::Cecropia: cecropia(); break; case Sp::Dipterocarp: dipterocarp(); break;
        case Sp::Birch: birch(); break;
      case Sp::Understorey: understorey(); break; case Sp::Oak: oak(); break; case Sp::Pine: pine(); break; case Sp::SilkCotton: silkCotton(); break; default: spruce();
    }
    for (auto& q : tree.puffs) { tree.spread = std::max(tree.spread, hypot(q.p.x, q.p.z) + q.r); tree.h = std::max(tree.h, q.p.y); }
    for (auto& s : tree.segs) if (s.parent == -1) { tree.girth = s.r; break; }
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
static const double MIX[BIOS][(int)Sp::N] = {   // the share of the ground, in plots of 6 x 6 m, that each species takes
    //kapok jungle banyan teak acacia gnarled maple spruce cecropia dipter. under. oak  birch pine  silk-cotton
    {0.03,  0.42, 0.015, 0,    0,     0,    0,    0,    0.06, 0.30, 1.05,  0,    0,    0,    0},      // rainforest
    {0,     0.10, 0.04,  0.28, 0.03,  0,    0,    0,    0,    0,    0.30,  0,    0,    0,    0.10},   // monsoon forest
    {0,     0,    0.002, 0,    0.077, 0,    0,    0,    0,    0,    0,     0,    0,    0,    0.01},   // savanna
    {0,     0.05, 0,     0,    0,     0.60, 0,    0.03, 0,    0,    0.50,  0,    0,    0.03, 0},      // cloud forest
    {0,     0,    0,     0,    0,     0,    0.28, 0.05, 0,    0,    0.12,  0.28, 0.10, 0.05, 0},      // temperate forest
    {0,     0,    0,     0,    0,     0,    0,    0.36, 0,    0,    0,     0,    0.12, 0.15, 0},      // taiga
    {0,     0,    0,     0,    0,     0,    0,    0.03, 0,    0,    0,     0,    0,    0.02, 0}};     // alpine
// Where a great tree fell in the wet forest and let the light in: an opening of its crown's size, here and there, most of them grown half shut again.
static double fallen(double x, double z) {
  const double C = 74; const int i = (int)floor(x / C), j = (int)floor(z / C); double best = 1;
  for (int a = i - 1; a <= i + 1; a++) for (int b = j - 1; b <= j + 1; b++) { Dice d(seedAt(a, b, 733)); if (d() > 0.42) continue;
    const double u = d(), v = d(), r = d.in(7, 15), l = d.in(1.2, 1.9), t = d.in(0, PI), old = d();
    const double dx = x - (a + u) * C, dz = z - (b + v) * C, p = (dx * cos(t) + dz * sin(t)) / l, q = dz * cos(t) - dx * sin(t);
      best = std::min(best, std::max(old * 0.45, smooth(r * 0.75, r * 1.2, hypot(p, q)))); }
  return best; }
static double thicket(double x, double z, const Clime& c) {   // clearings and thickets; where it is wet and warm all year the only openings are where a great tree fell
  const double gap = c.w[0] + c.w[3] > 0.2 ? lerp(1, fallen(x, z), c.w[0] + c.w[3]) : 1; return gap *
    clamp(0.95 + 1.1 * fbm(x * 0.014 + 70, z * 0.014, 3), 0.1 + 0.65 * c.w[0], 1.35); }
// Open land has a cause. A hollow stands in water in the rains and drowns the seedlings, so the trees stop at its edge; in grass country the last fires, and the
// herds that follow them, keep wide stretches open for a hundred metres and more. Wet forest closes over all but the wettest floor.
double meadow(double x, double z, const Clime& c) {
  static const double WET[BIOS] = {0.62, 0.9, 1, 0.55, 0.92, 0.95, 1}, BURN[BIOS] = {0, 0.55, 0.9, 0, 0.75, 0.3, 0.6}; double wet = 0, burn = 0;
  for (int b = 0; b < BIOS; b++) { wet += c.w[b] * WET[b]; burn += c.w[b] * BURN[b]; }
  if (FAULT == Fault::EvenGrass) return 0; const double k = smooth(0.12, 0.45, hollowAt(x, z)) * wet;
  return std::max(k, burn > 0.05 ? burn * smooth(0.06, 0.2, fbm(x * 0.0045 + 15, z * 0.0045 - 7, 2)) : 0);
}
// How closed the canopy is here, 0 in a clearing to 1 under a thicket. It is the chance that a plot holds a tree, so the ground knows what grows over it.
double treeCover(double x, double z, const Clime& c) {
  static const std::array<double, BIOS> full = [] { std::array<double, BIOS> a{}; for (int b = 0; b < BIOS; b++) for (double k : MIX[b]) a[b] += k; return a; }();
  double p = 0; for (int b = 0; b < BIOS; b++) p += c.w[b] * full[b]; return smooth(0.22, 0.6, p * thicket(x, z, c) * (1 - meadow(x, z, c))); }
// The ground shader's own noise, here too, so that the game and the picture agree on where the clay pans and the bare rock are.
static double shHash(double x, double z) { const uint32_t qx = (uint32_t)(int32_t)floor(x * 8 + 0.5) * 1597334673u, qz = (uint32_t)(int32_t)floor(z * 8 + 0.5) * 3812015801u;
  uint32_t n = (qx ^ qz) * 1597334673u; n = (n ^ n >> 15) * 2246822519u; return (double)(n ^ n >> 13) / 4294967295.0; }
static double shNoise(double x, double z) { const double ix = floor(x), iz = floor(z); double fx = x - ix, fz = z - iz; fx = fx * fx * (3 - 2 * fx); fz = fz * fz * (3 - 2 * fz);
  return lerp(lerp(shHash(ix, iz), shHash(ix + 1, iz), fx), lerp(shHash(ix, iz + 1), shHash(ix + 1, iz + 1), fx), fz); }
static double shFbm(double x, double z) { double s = 0, a = 0.5; for (int i = 0; i < 5; i++) { s += a * shNoise(x, z); x = x * 2.03 + 1.7; z = z * 2.03 + 9.2; a *= 0.5; }
  return s; }
// How rain sorts the ground here, as PS_Ground does: bare rock and the savanna's clay pans shed it, sand and the litter under a closed canopy drink it, loam between.
void groundKind(double x, double z, double* w) {
  const double h = H(x, z), e = 0.75; const V n = V{H(x - e, z) - H(x + e, z), 2 * e, H(x, z - e) - H(x, z + e)}.normalize(); const Clime c = climeAt(x, z, h);
  const bool isle = x >= GRID.x0 && x <= GRID.x0 + GRID.size && z >= GRID.z0 && z <= GRID.z0 + GRID.size; const double roof = isle ? 0 : treeCover(x, z, c);
  const Soil s = soilOf(c); const double shade = clamp((0.6 * roof - 0.4 * (1 - c.wet) * (1 - roof)) / 0.6, 0, 1), lean = s.clay - s.sand, n1 = shFbm(x * 0.23, z * 0.23);
  const double rock = smooth(0.80, 0.69, n.y + (n1 - 0.5) * 0.16), bare = (1 - rock) * (1 - shade);
  const double pan = clamp(lean * 1.5, 0, 1) * smooth(0.97, 0.995, n.y + (n1 - 0.5) * 0.02) * smooth(0.46, 0.6, shNoise(x * 0.011 + 61, z * 0.011 + 61));
  w[0] = rock + bare * pan; w[2] = bare * (1 - pan) * clamp(-lean * 1.5, 0, 1); w[3] = (1 - rock) * shade; w[1] = 1 - w[0] - w[2] - w[3];
}
// Trees do not stand in rows, nor evenly, nor at random. Seedlings come up anywhere their kind has parents near, more of them than can live; then the ones that got
// ahead take the light, and nothing close beside a bigger tree survives. So: strew more young trees than there is room for, each kind thick in some places and
// absent in others, and let every tree fall that stands too near a bigger one, in this chunk or the next. The outcome is clumped by kind and spaced by size.
struct Seedling { TreeAt t; double girth, spread, h, order, crowd = 1; };   // crowd: how much of the usual room it needs; under a wet sky crowns stand in layers and interlock
static std::vector<Seedling> strewn(int cx, int cz) {
  std::vector<Seedling> out; Dice d((uint32_t)cx * 73856093u ^ (uint32_t)cz * 19349663u ^ 83492791u); constexpr int TRIES = 150;
  for (int i = 0; i < TRIES; i++) {
    const double x = (cx + d()) * CHUNK, z = (cz + d()) * CHUNK, pick = d() * 110 / 64, yaw = d() * TAU, size = d(), tint = d(), old = d(), order = d(), tilt = d() + d(),
      to = d() * TAU, broad = d(); double h;
    if (!plantable(x, z, h, 0.75)) continue; const Clime c = climeAt(x, z, h); const double patch = thicket(x, z, c) * (1 - meadow(x, z, c));
    double acc = 0; int sp = -1;
    for (int k = 0; k < (int)Sp::N && sp < 0; k++) { double w = 0; for (int b = 0; b < BIOS; b++) w += c.w[b] * MIX[b][k]; if (w <= 0) continue;
      acc += w * patch * clamp(3 * vnoise(x * 0.021 + k * 37.7, z * 0.021 - k * 11.3) - 0.5, 0.12, 2); if (pick < acc) sp = k; }
    // in open country fire and hunger take the young, and those that live are grown
    if (sp < 0) continue; const double open = clamp(c.w[(int)Bio::Savanna] + c.w[(int)Bio::Alpine] * 0.5, 0, 1);
    int v = 0; double sum = 0; const double past = old * (1 - 0.55 * open); for (; v < VARIANTS - 1; v++) { sum += SHARE[v]; if (past < sum) break; }
    const double stunt = clamp(1 - 0.55 * c.w[(int)Bio::Alpine] - 0.2 * open * ((Sp)sp != Sp::Acacia), 0.35, 1), lean = tan((0.6 + 3.4 * tilt) * D2R);
    TreeAt t{(Sp)sp, v, {x, h, z}, yaw, lerp(0.82, 1.2, size) * stunt, (float)tint}; t.wide = lerp(0.84, 1.18, broad); t.lx = lean * cos(to); t.lz = lean * sin(to);
    const Proto& p = protoOf(t.sp, v); out.push_back({t, p.girth * t.scale, p.spread * t.scale * t.wide, p.h * t.scale, order,
      1 - 0.38 * c.w[0] - 0.2 * c.w[3] - 0.12 * (c.w[1] + c.w[4] + c.w[5])});
  }
  return out;
}
static std::unordered_map<int, std::vector<TreeAt>> isle; static std::vector<TreeAt> isleList;   // the island's own trees
static int isleKey(int cx, int cz) { return cx * 4096 + cz; }
const std::vector<TreeAt>& isleTrees() { return isleList; }
static double roomFor(const Seedling& big, const Seedling& s) {   // how far from a bigger tree a smaller one can live
  return std::max(big.t.sp == Sp::Banyan ? 0.6 * big.spread : 0, 0.6 + 2.4 * big.girth + s.crowd * ((0.2 + 0.28 * std::min(1.0, s.h / big.h)) * s.spread
    + 0.25 * big.spread * std::min(1.0, s.h / big.h))); }
static Seedling measured(const TreeAt& t) { const Proto& p = protoOf(t.sp, t.variant); return {t, p.girth * t.scale, p.spread * t.scale * t.wide, p.h * t.scale, 0}; }
static void loosen(TreeAt& t, Dice& d, double most) { const double lean = tan((0.6 + most * (d() + d())) * D2R), to = d() * TAU; t.yaw = d() * TAU; t.tint = (float)d();
  t.lx = lean * cos(to); t.lz = lean * sin(to); t.wide = d.in(0.84, 1.18); }
// A tree for a course: one whose trunk is clean to above the limb the course needs, stood so that its trunk passes where that limb leaves it.
static TreeAt courseTree(const OldTree& o, Dice& d, const TreeAt* before) {
  const int m = o.mission; const double lo = m == 0 ? 0.3 : m == 2 ? 0.6 : 0.2, hi = m == 2 ? 1.1 : m == 0 ? 0.5 : 0.55, tall = m == 2 ? 20 : o.bar + 3, most = m == 2 ? 27 : 26;
  TreeAt best{Sp::Jungle, 1, o.foot, 0, 1, 0}; double least = 1e9;
  for (Sp sp : {Sp::Kapok, Sp::Dipterocarp, Sp::Jungle, Sp::SilkCotton}) { if ((sp == Sp::Kapok) != (m == 2)) continue;
    for (int v = 0; v < VARIANTS; v++) for (double k = 0.7; k < 1.26; k += 0.06) {
      const Proto& p = protoOf(sp, v); double low = 1e9, top = 0; for (auto& s : p.segs) { if (s.kind == K::Trunk && !s.plank) top = std::max(top, s.b.y);
        if (s.kind == K::Branch && hypot(s.b.x, s.b.z) > p.girth + 1.3) low = std::min({low, s.a.y, s.b.y}); }
      low *= k; top *= k; const double r = p.girth * k;
      double bad = 3 * std::max(0.0, o.clear - low) + 4 * std::max(0.0, tall - top) + 40 * std::max({0.0, lo - r, r - hi}) + std::max(0.0, top - most) + d() * 2.5;
      if (m < 2) for (auto& s : p.segs) if (s.plank) { bad += 50; break; }   /* the first tree anyone climbs is one you can walk right up to */
      if (before && before->sp == sp && (before->variant == v || d() < 0.5)) bad += 2; if (bad < least) { least = bad; best.sp = sp; best.variant = v; best.scale = k; } } }
  best.bare = true; loosen(best, d, m == 0 ? 0.6 : 1.5); return best;
}
void plantIsland() {
  static const double SHARES[(int)Sp::N] = {0.03, 0.40, 0.02, 0, 0, 0, 0, 0, 0.09, 0.26, 0.20, 0, 0, 0, 0}; auto old = takeTrees(); std::vector<Seedling> up;
    isleList.reserve(2000);
  const double ZB = CR.z, ZP = VS.vines[0]->b.z; const TreeAt* before = nullptr;
  for (const auto& o : old) { if (o.mission < 0) continue; const int m = o.mission; Dice d(seedAt((int)(o.foot.x * 10), (int)(o.foot.z * 10), 11));
    TreeAt t = courseTree(o, d, before); const Proto& p = protoOf(t.sp, t.variant); const double r = p.girth * t.scale; V want = o.foot;
    if (m == 1) want.add({d.in(0, 0.5), 0, -d.in(0, 1.2)});
    // along the canopy course they stand now on one side of the way and now on the other, each its own distance off, as trees that were there before the way was
    if (m >= 3 && m < 9) { static const int SIDE[6] = {-1, -1, 1, -1, 1, -1}; want.x += d.in(-0.9, 0.9); want.z = ZB + SIDE[m - 3] * (r + 0.55 + d.in(0, 1.7)); }
    if (m >= 9) { want.x += d.in(-1, 1); want.z = ZP + 3.2 + d.in(-0.7, 2.6); }
    auto line = [&] { std::vector<V> l; for (auto& s : p.segs) if (s.kind == K::Trunk && !s.plank && s.parent > -2) { if (l.empty()) l.push_back(standAt(t, s.a));
      l.push_back(standAt(t, s.b)); } return l; };
    t.p = {want.x, H(want.x, want.z), want.z}; const double bar = o.foot.y + o.bar;
    for (int pass = 0; pass < (m ? 3 : 0); pass++) { const auto l = line(); for (size_t i = 1; i < l.size(); i++) if (bar <= l[i].y || i + 1 == l.size()) {
      const V q = l[i - 1].clone().lerp(l[i], clamp((bar - l[i - 1].y) / (l[i].y - l[i - 1].y), 0, 1)); t.p.x += want.x - q.x; t.p.z += want.z - q.z; break; }
      t.p.y = H(t.p.x, t.p.z); }
    reseat(m, line(), r); up.push_back(measured(t)); isleList.push_back(t); before = &isleList.back(); }
  auto stand = [&](double x, double z, Dice& d, int youngest, bool low) {
    double pick = d(), sum = 0; int sp = (int)Sp::Understorey; if (!low) for (int k = 0; k < (int)Sp::N; k++) { sum += SHARES[k]; if (pick < sum) { sp = k; break; } }
    int v = 0; sum = 0; for (const double old_ = d(); v < VARIANTS - 1; v++) { sum += SHARE[v]; if (old_ < sum) break; } v = std::max(v, youngest);
    TreeAt t{(Sp)sp, v, {x, H(x, z), z}, 0, d.in(0.82, 1.2), 0}; loosen(t, d, 3.4);
    for (; t.variant < VARIANTS; t.variant++) { const Seedling s = measured(t); bool fits = true;
      for (auto& o : up) { const bool less = o.girth < s.girth; const double room = less ? roomFor(s, o) : roomFor(o, s);
        if (hypot(o.t.p.x - x, o.t.p.z - z) < room) { fits = false;
        break; } }
      if (fits) { up.push_back(s); isleList.push_back(t); return; } }
  };
  for (const auto& o : old) if (o.mission < 0) { Dice d(seedAt((int)(o.foot.x * 10), (int)(o.foot.z * 10), 7)); stand(o.foot.x, o.foot.z, d, 0, false); }
  // and under them the young ones, which come up near a parent wherever there is ground and light enough
  for (const auto& o : old) if (o.mission < 0) { Dice d(seedAt((int)(o.foot.x * 10), (int)(o.foot.z * 10), 9)); for (int k = 0; k < 3; k++) {
    const double a = d() * TAU, far_ = d.in(2.5, 9), x = o.foot.x + cos(a) * far_, z = o.foot.z + sin(a) * far_, h = H(x, z); V n; RiverHit q;
    if (h < 3.2 || inGrove(x, z, 1) || Hn(x, z, n).y < 0.86 || waterInfo(x, z).y > h - 0.5 || (riverQuery(x, z, q) && q.d < q.w + 2)) continue;
    stand(x, z, d, 3, d() < 0.45); } }
  for (auto& t : isleList) isle[isleKey((int)floor(t.p.x / CHUNK), (int)floor(t.p.z / CHUNK))].push_back(t); fileIsle();
}
std::vector<TreeAt> plantTrees(int cx, int cz) {
  static thread_local std::unordered_map<int, std::vector<Seedling>> seen; if (seen.size() > 300) seen.clear();
  auto at = [&](int x, int z) -> const std::vector<Seedling>& { auto it = seen.find(x * 4096 + z);
    return it != seen.end() ? it->second : seen.emplace(x * 4096 + z, strewn(x, z)).first->second; };
  for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) at(cx + i, cz + j);
  std::vector<TreeAt> out; for (const Seedling& s : at(cx, cz)) {
    bool shaded = false;
    for (int j = -1; j <= 1 && !shaded; j++) for (int i = -1; i <= 1 && !shaded; i++) for (const Seedling& o : at(cx + i, cz + j)) {
      if (&o == &s || o.girth < s.girth || (o.girth == s.girth && o.order <= s.order)) continue; const double dx = o.t.p.x - s.t.p.x, dz = o.t.p.z - s.t.p.z;
      const double room = roomFor(o, s); if (dx * dx + dz * dz < room * room) { shaded = true; break; }
    }
    if (!shaded) out.push_back(s.t);
  }
  if (auto it = isle.find(isleKey(cx, cz)); it != isle.end()) out.insert(out.end(), it->second.begin(), it->second.end());
  return out;
}
