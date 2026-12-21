// The bodies of the larger animals: smooth shapes grown round a skeleton, coats drawn into the surface, and gaits worked out from where the feet must be.
#include "beasts.h"
#include "foliage.h"
#include "iso.h"

struct Ball { V a, b; double ra, rb; };   // a tapering rounded limb; many of them melt together into one body
static double flesh(const std::vector<Ball>& l, const V& p, double k) {
  double s = 0, best = 1e9; for (auto& q : l) { const V ab = q.b.clone().sub(q.a); V ap = p.clone().sub(q.a);
    const double t = clamp(ap.dot(ab) / std::max(1e-9, ab.lengthSq()), 0, 1), d = ap.addScaledVector(ab, -t).length() - lerp(q.ra, q.rb, t); best = std::min(best, d);
    s += exp(-clamp(d / k, -40, 40)); }
  return s > 0 ? -k * log(s) : best;
}
using Coat = std::function<Color(const V&, const V&)>;   // colour by place and by which way the skin faces
static Geo* shapeOf(const std::vector<Ball>& l, double cell, double blend, const Coat& coat) {
  V lo{1e9, 1e9, 1e9}, hi{-1e9, -1e9, -1e9}; for (auto& q : l) for (int e = 0; e < 2; e++) { const V& p = e ? q.b : q.a; const double r = (e ? q.rb : q.ra) + blend + cell * 2;
    lo = {std::min(lo.x, p.x - r), std::min(lo.y, p.y - r), std::min(lo.z, p.z - r)}; hi = {std::max(hi.x, p.x + r), std::max(hi.y, p.y + r), std::max(hi.z, p.z + r)}; }
  auto* g = new Geo(isoMesh(lo, hi, cell, [&](const V& p) { return flesh(l, p, blend); }));
  g->each([&](Vtx& v) { const Color c = coat({v.p[0], v.p[1], v.p[2]}, {v.n[0], v.n[1], v.n[2]}); v.c[0] = (float)c.r; v.c[1] = (float)c.g; v.c[2] = (float)c.b; }); return g;
}
// Spots: cells scattered over the skin. Near the edge of each is the dark ring of a rosette, broken in places, with a warmer middle.
static double cellDist(double u, double v, double& id) { double best = 9; const int i = (int)floor(u), j = (int)floor(v); for (int a = -1; a <= 1; a++) for (int b = -1; b <= 1;
  b++) { const double x = i + a + 0.2 + 0.6 * hash2(i + a, j + b), y = j + b + 0.2 + 0.6 * hash2(i + a + 57, j + b - 31), d = hypot(u - x, v - y); if (d < best) { best = d;
  id = hash2(i + a - 9, j + b + 77); } } return best; }
static Color furred(Color c, const V& p) { c.scale(0.9 + 0.2 * (0.5 + 0.5 * vnoise(p.x * 60 + p.y * 45, p.z * 60 - p.y * 30))); return c; }
static Coat catCoat(Color base, Color belly, Color mark, double cell, double ring0, double ring1, double strength) {
  return [=](const V& p, const V& n) { Color c = base; c.lerp(belly, smooth(0.1, -0.75, n.y)); double id = 0;
    const double v = fabs(n.y) > 0.8 ? p.z : p.y, d = cellDist(p.x / cell, (v + p.z * 0.35) / (cell * 0.85), id), ang = fmod(id * 37 + p.x * 40 + p.y * 33, 6.28);
    const double ring = smooth(ring0 - 0.07, ring0, d) * smooth(ring1 + 0.07, ring1, d) * (sin(ang * 2) > -0.75 ? 1 : 0.2), core = smooth(ring0, ring0 - 0.1, d);
      Color warm = base; warm.scale(0.72); c.lerp(warm, core * 0.6 * strength); c.lerp(mark, ring * strength); return furred(c, p); };
}
static Coat plain(Color back, Color belly) { return [=](const V& p, const V& n) { Color c = back; c.lerp(belly, smooth(0.15, -0.7, n.y)); return furred(c, p); }; }

// ================================================================= what each animal is built from
struct Rig {
  Geo *torso = nullptr, *head = nullptr, *jaw = nullptr, *thigh[2]{}, *shin[2]{}, *foot[2]{}, *tail[6]{}, *inner = nullptr, *outer = nullptr, *eye = nullptr; int tails = 0;
    double tailLen = 0.1, hipY = 0.6, hipX[2]{0.35, -0.35}, hipZ = 0.12, up[2]{0.3, 0.3}, low[2]{0.3, 0.3}; V headAt, tailAt, eyeAt, wingAt, jawAt; double wingIn = 0.4;
    bool quad = false; Color glow{0.9, 0.75, 0.2}; double rough = 0.75;
};
static Rig RIGS[(int)10];
// h: shoulder height, len: shoulder to hip
static void quadruped(Rig& r, double h, double len, double chest, double hip, double neck, double neckUp, double legR, double tail, double tailR, const Coat& coat, double cell) {
  r.quad = true; const double x0 = len / 2, x1 = -len / 2, y = h - chest * 0.95; r.hipY = y; r.hipX[0] = x0 * 0.92; r.hipX[1] = x1 * 0.95; r.hipZ = chest * 0.52; for (int k = 0;
    k < 2; k++) { r.up[k] = y * 0.52; r.low[k] = y * 0.5; }
  std::vector<Ball> t{{{x0 * 0.9, y + 0.02, 0}, {0, y - 0.015, 0}, chest, chest * 0.92}, {{0, y - 0.01, 0}, {x1 * 0.9, y + 0.03, 0}, chest * 0.9, hip}, {{x0, y + chest * 0.45, 0},
    {x1 * 0.9, y + hip * 0.5, 0}, chest * 0.45, hip * 0.45}, {{x0 * 1.0, y + chest * 0.2, 0}, {x0 + neck, y + neckUp, 0}, chest * 0.72, chest * 0.52}};
  for (int s : {-1, 1}) { t.push_back({{x0 * 0.92, y + 0.04, s * chest * 0.55}, {x0 * 0.85, y - chest * 0.75, s * chest * 0.55}, chest * 0.5, legR * 1.35});
    t.push_back({{x1 * 0.9, y + 0.03, s * hip * 0.55}, {x1 * 0.8, y - hip * 0.9, s * hip * 0.6}, hip * 0.62, legR * 1.4}); }
  r.torso = shapeOf(t, cell, 0.035, coat); r.headAt = {x0 + neck, y + neckUp, 0}; r.tailAt = {x1 - hip * 0.75, y + hip * 0.45, 0};
  for (int k = 0; k < 2; k++) { const double a = r.up[k], b = r.low[k], bulk = k ? 1.5 : 1.2; r.thigh[k] = shapeOf({{{0, 0.02, 0}, {0, -a, 0}, legR * bulk, legR * 0.92}},
    cell * 0.8, 0.01, coat); r.shin[k] = shapeOf({{{0, 0, 0}, {0, -b * 0.9, 0}, legR * 0.95, legR * 0.62}}, cell * 0.8, 0.01, coat); }
  if (tail > 0) { r.tails = 6; r.tailLen = tail / 6; for (int k = 0; k < 6; k++) r.tail[k] = shapeOf({{{0, 0, 0}, {-r.tailLen, 0, 0}, lerp(tailR, tailR * 0.75, k / 6.0),
    lerp(tailR, tailR * 0.75, (k + 1) / 6.0)}}, cell * 0.7, 0.006, coat); }
}
static Geo* paw(double r, const Coat& coat) { std::vector<Ball> l{{{0, 0.005, 0}, {r * 0.9, 0, 0}, r * 0.85, r * 0.8}}; for (int k = 0; k < 4; k++) {
  const double z = (k - 1.5) * r * 0.52; l.push_back({{r * 0.9, -r * 0.1, z}, {r * 1.55, -r * 0.25, z * 1.1}, r * 0.36, r * 0.3}); } return shapeOf(l, r * 0.2, r * 0.12, coat); }
static void cat(Rig& r, double h, double len, double bulk, double tail, double tailR, double headR, const Coat& coat, Color glow, double muzzle) {
  quadruped(r, h, len, bulk, bulk * 0.92, len * 0.3, bulk * 0.72, bulk * 0.29, tail, tailR, coat, 0.0145); r.glow = glow; const double R = headR;
    auto nose = [=](const V& p, const V& n) { if (p.x > R * 1.32 && p.y > -R * 0.18 && p.y < R * 0.16 && fabs(p.z) < R * 0.2) return Color(0.12, 0.05, 0.045); return coat(p, n); };
  r.head = shapeOf({{{0, 0, 0}, {R * 0.35, R * 0.05, 0}, R, R * 0.86}, {{R * 0.5, -R * 0.12, 0}, {R * (0.75 + muzzle), -R * 0.16, 0}, R * 0.62, R * 0.42}, {{R * 0.2, -R * 0.2,
    R * 0.45}, {R * 0.5, -R * 0.2, R * 0.35}, R * 0.42, R * 0.35}, {{R * 0.2, -R * 0.2, -R * 0.45}, {R * 0.5, -R * 0.2, -R * 0.35}, R * 0.42, R * 0.35}, {{-R * 0.15, R * 0.78,
    R * 0.55}, {-R * 0.18, R * 1.12, R * 0.66}, R * 0.26, R * 0.1}, {{-R * 0.15, R * 0.78, -R * 0.55}, {-R * 0.18, R * 1.12, -R * 0.66}, R * 0.26, R * 0.1}}, 0.0085, 0.018, nose);
  r.jaw = shapeOf({{{0, 0, 0}, {R * (0.62 + muzzle), -R * 0.02, 0}, R * 0.36, R * 0.22}}, 0.0085, 0.01, coat); for (int s : {-1, 1}) {
    Geo f = gCone(R * 0.07, R * 0.34, 6).translate(R * (0.6 + muzzle), R * 0.22, s * R * 0.16); f.tint(Color(0.8, 0.76, 0.62)); r.jaw->append(f); }
  r.jawAt = {R * 0.3, -R * 0.46, 0}; r.eye = own(gSphere(R * 0.15, 10, 8)); r.eyeAt = {R * 1.08, R * 0.34, R * 0.46}; for (int k = 0; k < 2;
    k++) r.foot[k] = paw(bulk * 0.27, coat);
}
static void grazer(Rig& r, double h, double len, double bulk, double neck, double neckUp, double legR, double headR, double muzzle, bool horns, const Coat& coat) {
  quadruped(r, h, len, bulk, bulk * 0.95, neck, neckUp, legR, horns ? 0.16 : 0, 0.03, coat, 0.017); const double R = headR; r.glow = Color(0.02, 0.015, 0.01);
  std::vector<Ball> l{{{0, 0, 0}, {R * 0.8, -R * 0.1, 0}, R, R * 0.8}, {{R * 0.7, -R * 0.15, 0}, {R * muzzle, -R * 0.5, 0}, R * 0.72, R * (horns ? 0.42 : 0.62)}};
    for (int s : {-1, 1}) l.push_back({{-R * 0.1, R * 0.6, s * R * 0.7}, {-R * 0.3, R * (horns ? 1.1 : 0.95), s * R * (horns ? 1.75 : 0.95)}, R * 0.28, R * 0.12});
    r.head = shapeOf(l, 0.011, 0.02, coat);
  if (horns) { Geo g; const Color bone(0.34, 0.25, 0.15); auto tine = [&](V a, V b, double r0) {
    Geo q = gCylinder(r0 * 0.55, r0, a.distanceTo(b), 7).translate(0, a.distanceTo(b) / 2, 0); Q t; t.setFromUnitVectors({0, 1, 0}, b.clone().sub(a).normalize());
    q.each([&](Vtx& v) { V p{v.p[0], v.p[1], v.p[2]}, n{v.n[0], v.n[1], v.n[2]}; p.applyQuaternion(t).add(a); n.applyQuaternion(t); v.p[0] = (float)p.x; v.p[1] = (float)p.y;
    v.p[2] = (float)p.z; v.n[0] = (float)n.x; v.n[1] = (float)n.y; v.n[2] = (float)n.z; }); q.tint(bone); g.append(q); };
    for (int s : {-1, 1}) { const V a{0, R * 0.8, s * R * 0.4}, b{-0.08, R + 0.2, s * 0.16}, c{0.0, R + 0.42, s * 0.24}; tine(a, b, 0.014); tine(b, c, 0.011);
      tine(b, {0.12, R + 0.3, s * 0.19}, 0.009); tine(c.clone().lerp(b, 0.4), {-0.13, R + 0.45, s * 0.27}, 0.008); tine(a, {0.12, R + 0.1, s * 0.09}, 0.009); } r.head->append(g); }
  r.eye = own(gSphere(R * 0.15, 8, 6)); r.eyeAt = {R * 0.75, R * 0.22, R * 0.72}; const Coat hoof = plain(Color(0.05, 0.04, 0.035), Color(0.05, 0.04, 0.035)); for (int k = 0;
    k < 2; k++) r.foot[k] = shapeOf({{{0, 0.02, 0}, {legR * 0.7, -0.01, 0}, legR * 0.7, legR * 0.6}}, 0.008, 0.006, hoof);
}
// wings are made of separate solid feathers, each overlapping the next
static Geo* wingPart(bool outer, double span, double chord, Color top, Color edge) {
  Geo g; const int n = outer ? 9 : 8; for (int k = 0; k < n; k++) { const double t = (k + 0.5) / n; Color c = top; c.lerp(edge, outer ? 0.35 + 0.5 * t : 0.2);
    c.scale(0.85 + 0.3 * hash2(k, outer)); const double a = outer ? lerp(0.15, 1.25, t * t) : 0.06; const V d = V{-cos(a), 0, sin(a)}.normalize(), s{d.z, 0, -d.x};
    addLeaf(g, {chord * 0.15, 0, outer ? span * 0.55 * t : span * t}, d, s, chord * (outer ? 1.35 + 0.3 * t : 1.15), chord * 0.3, 0.012, 0.02, c, 3); }
  for (int k = 0; k < 10; k++) { Color c = top; c.scale(0.9 + 0.25 * hash2(k, 9)); addLeaf(g, {chord * 0.28, 0.012, span * (outer ? 0.6 : 1) * (k + 0.3) / 10}, {-1, 0,
    outer ? 0.25 : 0.05}, {0.05, 0, 1}, chord * 0.62, chord * 0.22, 0.014, 0.02, c, 2); }
  Geo bone = gCylinder(chord * 0.06, chord * 0.09, span * (outer ? 0.6 : 1), 7).rotX(PI / 2).translate(chord * 0.2, 0, span * (outer ? 0.3 : 0.5)); bone.tint(top); g.append(bone);
    return own(g.normals());
}
static void bird(Rig& r, double L, double span, double chord, Color back, Color belly, Color headC, Color beak, bool bald, bool crest) {
  auto coat = [=](const V& p, const V& n) { Color c = back; c.lerp(belly, smooth(0.2, -0.4, n.y) * (bald ? 0.15 : 1));
    if (!bald && p.x > L * 0.12 && p.x < L * 0.26 && n.y < 0.4) c.lerp(Color(0.08, 0.08, 0.09), 0.8); return furred(c, p); };
  r.torso = shapeOf({{{L * 0.2, 0, 0}, {-L * 0.15, 0, 0}, L * 0.15, L * 0.13}, {{-L * 0.15, 0, 0}, {-L * 0.38, 0.01, 0}, L * 0.12, L * 0.05}, {{L * 0.2, 0.01, 0}, {L * 0.34,
    bald ? 0.02 : 0.05, 0}, L * 0.1, L * (bald ? 0.05 : 0.08)}}, 0.0125, 0.02, coat); Geo t; for (int k = 0; k < 7; k++) { const double a = (k - 3) * 0.13; Color c = back;
    c.scale(k % 2 ? 0.8 : 1.05); addLeaf(t, {-L * 0.3, 0, (k - 3) * 0.012}, {-cos(a), 0, sin(a)}, {sin(a), 0, cos(a)}, L * 0.46, L * 0.085, 0.01, 0.01, c, 3); }
    r.torso->append(t.normals());
  const double R = L * (bald ? 0.07 : 0.095); r.headAt = {L * 0.38, bald ? 0.03 : 0.07, 0}; r.head = shapeOf({{{0, 0, 0}, {R * 0.5, 0, 0}, R, R * 0.85}}, 0.007, 0.01, plain(headC,
    headC)); Geo b = gCone(R * 0.42, R * 1.1, 8).rotZ(-PI / 2).translate(R * 1.6, -R * 0.1, 0); b.tint(beak);
    Geo hook = gCone(R * 0.25, R * 0.6, 7).rotZ(PI).translate(R * 1.95, -R * 0.35, 0); hook.tint(beak); r.head->append(b).append(hook);
  if (crest) { Geo c; for (int s : {-1, 1}) for (int k = 0; k < 3; k++) addLeaf(c, {-R * 0.3, R * 0.6, s * R * 0.4}, V{-0.7 - 0.1 * k, 0.9, s * 0.45}.normalize(), {0, 0.2, 1},
    R * (1.5 - 0.25 * k), R * 0.4, 0.006, 0.01, Color(0.07, 0.07, 0.08), 2); r.head->append(c.normals()); }
  r.eye = own(gSphere(R * 0.2, 8, 6)); r.eyeAt = {R * 0.75, R * 0.25, R * 0.72}; r.glow = bald ? Color(0.1, 0.06, 0.03) : Color(0.85, 0.6, 0.1);
    r.wingAt = {L * 0.08, L * 0.07, L * 0.1}; r.wingIn = span * 0.24; r.inner = wingPart(false, r.wingIn, chord, back, belly);
    r.outer = wingPart(true, span * 0.3, chord, back, Color(0.06, 0.055, 0.05)); r.hipY = L * 0.32; r.rough = 0.85;
  const Coat leg = plain(Color(0.45, 0.36, 0.12), Color(0.45, 0.36, 0.12)); std::vector<Ball> claw{{{0, 0, 0}, {0, -L * 0.2, 0}, L * 0.028, L * 0.018}}; for (int k = 0; k < 4;
    k++) { const double a = k < 3 ? (k - 1) * 0.6 : PI; claw.push_back({{0, -L * 0.2, 0}, {cos(a) * L * 0.1, -L * 0.225, sin(a) * L * 0.1}, L * 0.016, L * 0.007}); }
    r.foot[0] = shapeOf(claw, 0.006, 0.006, leg);
}
static void swimmer(Rig& r, bool isShark) {
  const Color back = isShark ? Color(0.16, 0.19, 0.21) : Color(0.11, 0.12, 0.06), belly = isShark ? Color(0.62, 0.63, 0.6) : Color(0.36, 0.34, 0.2);
    r.rough = isShark ? 0.35 : 0.55;
  Coat coat = [=](const V& p, const V& n) { Color c = back; c.lerp(belly, smooth(isShark ? 0.0 : -0.2, -0.45, n.y)); if (!isShark) {
    const double s = sin(p.x * 38) * sin(p.z * 44 + p.y * 30); c.scale(0.72 + 0.45 * smooth(-0.2, 0.5, s)); } return furred(c, p); };
  if (isShark) { r.torso = shapeOf({{{1.35, -0.02, 0}, {0.8, 0, 0}, 0.09, 0.24}, {{0.8, 0, 0}, {-0.1, 0, 0}, 0.25, 0.29}, {{-0.1, 0, 0}, {-0.85, 0.01, 0}, 0.28, 0.15}}, 0.026,
    0.05, coat); Geo f; auto fin = [&](V a, V d, V s, double l, double w) { addLeaf(f, a, d.normalize(), s.normalize(), l, w, 0.05, 0.02, back, 4); };
    fin({0.15, 0.22, 0}, {-0.55, 1, 0}, {1, 0.4, 0}, 0.52, 0.5); for (int s : {-1, 1}) fin({0.45, -0.1, s * 0.2}, {-0.6, -0.25, s * 1.0}, {1, 0, s * 0.5}, 0.62, 0.36);
    r.torso->append(f.normals()); r.eyeAt = {1.08, 0.06, 0.15}; r.headAt = {0, 0, 0}; r.glow = Color(0.01, 0.01, 0.012); r.tailAt = {-0.8, 0.01, 0}; r.tails = 3; r.tailLen = 0.3;
    for (int k = 0; k < 3; k++) r.tail[k] = shapeOf({{{0, 0, 0}, {-0.3, 0, 0}, 0.15 - k * 0.04, 0.11 - k * 0.035}}, 0.018, 0.01, coat); Geo t;
      addLeaf(t, {-0.2, 0.0, 0}, V{-0.65, 1, 0}.normalize(), {1, 0.65, 0}, 0.62, 0.26, 0.035, 0, back, 4);
      addLeaf(t, {-0.2, 0.0, 0}, V{-0.6, -0.8, 0}.normalize(), {0.8, -0.6, 0}, 0.36, 0.2, 0.03, 0, back, 4); r.tail[2]->append(t.normals());
      r.jaw = shapeOf({{{0, 0, 0}, {0.34, 0.02, 0}, 0.13, 0.05}}, 0.018, 0.01, plain(belly, belly)); r.jawAt = {0.82, -0.15, 0}; }
  else { std::vector<Ball> b{{{0.75, 0, 0}, {-0.1, 0, 0}, 0.2, 0.31}, {{-0.1, 0, 0}, {-0.9, 0, 0}, 0.31, 0.2}, {{0.75, 0.02, 0}, {1.15, 0.03, 0}, 0.19, 0.17}, {{1.15, 0.03, 0},
    {1.75, 0.0, 0}, 0.14, 0.075}}; for (int s : {-1, 1}) { b.push_back({{1.08, 0.15, s * 0.09}, {1.13, 0.17, s * 0.09}, 0.055, 0.05});
    b.push_back({{0.55, -0.05, s * 0.22}, {0.7, -0.2, s * 0.42}, 0.08, 0.05}); b.push_back({{-0.65, -0.05, s * 0.2}, {-0.8, -0.2, s * 0.42}, 0.09, 0.055}); } for (int k = 0;
    k < 9; k++) for (int s : {-1, 1}) b.push_back({{0.6 - k * 0.17, 0.2 + 0.06 * sin(k * 0.4), s * 0.07}, {0.57 - k * 0.17, 0.26 + 0.06 * sin(k * 0.4), s * 0.07}, 0.035, 0.015});
    r.torso = shapeOf(b, 0.024, 0.026, coat);
    r.jaw = shapeOf({{{0, 0, 0}, {0.62, 0.01, 0}, 0.1, 0.05}}, 0.018, 0.01, coat); Geo teeth; for (int k = 0; k < 10;
      k++) for (int s : {-1, 1}) teeth.append(gCone(0.012, 0.05, 5).translate(0.12 + k * 0.05, 0.08, s * (0.075 - k * 0.003))); teeth.tint(Color(0.75, 0.72, 0.6));
      r.jaw->append(teeth); r.jawAt = {1.12, -0.1, 0}; r.eyeAt = {1.15, 0.19, 0.1}; r.glow = Color(0.75, 0.65, 0.15); r.tailAt = {-0.85, 0, 0}; r.tails = 6; r.tailLen = 0.3;
      for (int k = 0; k < 6; k++) { std::vector<Ball> q{{{0, 0, 0}, {-0.3, 0, 0}, 0.19 - k * 0.028, 0.165 - k * 0.028}, {{-0.1, 0.12 - k * 0.012, 0}, {-0.2, 0.21 - k * 0.02, 0},
      0.04, 0.015}}; r.tail[k] = shapeOf(q, 0.02, 0.02, coat); } }
  r.eye = own(gSphere(isShark ? 0.025 : 0.028, 8, 6));
}
void buildBeastBodies() {
  const Color ink(0.018, 0.013, 0.01);
  cat(RIGS[(int)Beast::Jaguar], 0.72, 0.82, 0.235, 0.62, 0.04, 0.135, catCoat(Color(0.40, 0.205, 0.05), Color(0.6, 0.5, 0.36), ink, 0.115, 0.28, 0.46, 1), Color(0.8, 0.62, 0.12),
    0.28);
  cat(RIGS[(int)Beast::Panther], 0.66, 0.8, 0.2, 0.8, 0.036, 0.12, catCoat(Color(0.026, 0.022, 0.022), Color(0.03, 0.026, 0.025), Color(0.008, 0.007, 0.007), 0.1, 0.28, 0.46,
    0.8), Color(0.75, 0.8, 0.2), 0.26);
  cat(RIGS[(int)Beast::Leopard], 0.46, 0.62, 0.145, 0.8, 0.042, 0.095, catCoat(Color(0.36, 0.30, 0.21), Color(0.66, 0.63, 0.56), Color(0.05, 0.045, 0.04), 0.17, 0.36, 0.5, 0.9),
    Color(0.75, 0.68, 0.35), 0.34);
  grazer(RIGS[(int)Beast::Deer], 0.95, 0.82, 0.21, 0.3, 0.42, 0.042, 0.095, 2.3, true, plain(Color(0.30, 0.15, 0.06), Color(0.58, 0.48, 0.36)));
    grazer(RIGS[(int)Beast::Capybara], 0.55, 0.62, 0.23, 0.22, 0.13, 0.05, 0.115, 1.9, false, plain(Color(0.21, 0.12, 0.055), Color(0.27, 0.18, 0.09)));
  bird(RIGS[(int)Beast::Eagle], 1.0, 2.0, 0.42, Color(0.055, 0.058, 0.066), Color(0.68, 0.67, 0.64), Color(0.36, 0.37, 0.39), Color(0.05, 0.05, 0.055), false, true);
    bird(RIGS[(int)Beast::Hawk], 0.56, 1.25, 0.27, Color(0.17, 0.095, 0.045), Color(0.52, 0.42, 0.29), Color(0.2, 0.12, 0.06), Color(0.1, 0.09, 0.07), false, false);
    bird(RIGS[(int)Beast::Vulture], 0.95, 2.5, 0.5, Color(0.05, 0.04, 0.034), Color(0.10, 0.085, 0.07), Color(0.50, 0.16, 0.13), Color(0.68, 0.62, 0.5), true, false);
  swimmer(RIGS[(int)Beast::Croc], false); swimmer(RIGS[(int)Beast::Shark], true);
}

// ================================================================= one animal on the stage
struct BeastBody { Node *root, *lean, *head = nullptr, *jaw = nullptr, *thigh[4]{}, *shin[4]{}, *foot[4]{}, *tail[6]{}, *inner[2]{}, *outer[2]{}; Mat* skin; const Rig* r; };
BeastBody* newBody(Beast k) {
  const Rig& r = RIGS[(int)k]; auto* b = new BeastBody{}; b->r = &r; b->root = scene.add(new Node); b->lean = b->root->add(new Node); Mat* m = b->skin = mat({1, 1, 1}, r.rough);
    m->vcol = true;
  const auto way = KINDS[(int)k].way;   // fur, feathers, scales or skin
  if (way == BeastKind::Lurker) m->carve(Relief::Scales, 1.7, 0.022); else if (way == BeastKind::Shark) m->carve(Relief::Rind, 3, 0.002);
  else if (r.inner) m->carve(Relief::Plumage, 2, 0.008); else m->carve(Relief::Fur, k == Beast::Capybara ? 2 : 3.2, k == Beast::Deer ? 0.008 : 0.014);
  auto put = [&](Node* on, Geo* g) { return on->add(new Node(g, m, true, true)); };
  put(b->lean, r.torso); Node* h = b->head = b->lean->add(new Node); h->pos = r.headAt; if (r.head) put(h, r.head); Mat* e = mat(r.glow, 0.15);
    for (int s : {-1, 1}) h->add(new Node(r.eye, e))->at(r.eyeAt.x, r.eyeAt.y, r.eyeAt.z * s); if (r.jaw) { b->jaw = put(h, r.jaw); b->jaw->pos = r.jawAt; }
  if (r.quad) for (int i = 0; i < 4; i++) { const int k2 = i / 2, s = i % 2 ? 1 : -1; b->thigh[i] = put(b->lean, r.thigh[k2]); b->thigh[i]->at(r.hipX[k2], r.hipY, s * r.hipZ);
    b->shin[i] = put(b->thigh[i], r.shin[k2]); b->shin[i]->at(0, -r.up[k2], 0); b->foot[i] = put(b->shin[i], r.foot[k2]); b->foot[i]->at(0, -r.low[k2] * 0.95, 0); }
  Node* on = b->lean; V at = r.tailAt; for (int i = 0; i < r.tails; i++) { b->tail[i] = put(on, r.tail[i]); b->tail[i]->pos = at; on = b->tail[i]; at = {-r.tailLen, 0, 0}; }
  if (r.inner) for (int i = 0; i < 2; i++) { const int s = i ? 1 : -1; b->inner[i] = b->lean->add(new Node); b->inner[i]->at(r.wingAt.x, r.wingAt.y, r.wingAt.z * s);
    Node* w = put(b->inner[i], r.inner); w->scale.z = s; b->outer[i] = b->inner[i]->add(new Node); b->outer[i]->at(0, 0, r.wingIn * s); put(b->outer[i], r.outer)->scale.z = s;
    b->foot[i] = put(b->lean, r.foot[0]); b->foot[i]->at(-r.wingAt.x, -r.wingAt.y * 1.1, r.wingAt.z * 0.6 * s); m->dbl = true; }
  return b;
}
static void wipe(Node* n) { for (Node* k : n->kids) wipe(k); delete n; }
void freeBody(BeastBody* b) { if (!b) return; scene.remove(b->root); wipe(b->root); delete b; }
static void stepLegs(Creature& c, BeastBody& b) {   // put each foot where the gait wants it, then bend hip and knee to reach it
  const Rig& r = *b.r; const double sp = c.on ? 1 : hypot(c.v.x, c.v.z), run = smooth(3, 8, sp), amp = std::min(1.0, sp * 0.55) * (0.15 + 0.17 * run) * (r.hipY / 0.5);
    static const double WALK[4] = {0, PI, PI * 1.5, PI * 0.5}, RUN[4] = {0, 0.7, PI * 0.95, PI * 1.15};
  for (int i = 0; i < 4; i++) {
    const int k = i / 2, part = 2 + i; b.thigh[i]->visible = !c.vit.lost[part]; const double ph = c.ph + lerp(WALK[i], RUN[i], run), limp = 0.35 + 0.65 * c.vit.use[part],
      crouch = c.state == Mood::Stalk || c.state == Mood::Watch ? 0.16 : 0, full = r.up[k] + r.low[k];
    double x = cos(ph) * amp * limp, y = -r.hipY * (1 - crouch) + r.low[k] * 0.09 + std::max(0.0, -sin(ph)) * amp * 0.75 + (1 - limp) * 0.08; if (c.airborne) {
      x = k ? -0.25 * full : 0.3 * full; y = -0.75 * full; } if (c.state == Mood::Rest || !c.alive()) { x = k ? 0.25 * full : 0.3 * full; y = -0.35 * full; }
    const double d = clamp(hypot(x, y), 0.2 * full, full * 0.985), a = atan2(x, -y), A = r.up[k], B = r.low[k], in = acos(clamp((A * A + d * d - B * B) / (2 * A * d), -1, 1)),
      knee = PI - acos(clamp((A * A + B * B - d * d) / (2 * A * B), -1, 1)), s = k ? 1 : -1;
    b.thigh[i]->rot(0, 0, a + s * in); b.shin[i]->rot(0, 0, -s * knee); b.foot[i]->rot(0, 0, -(a + s * in) + s * knee);
  }
}
void poseBeast(Creature& c, double dt) {
  BeastBody& b = *c.body; const Rig& r = *b.r; const bool down = c.state == Mood::Rest || !c.alive(), low = c.state == Mood::Stalk || c.state == Mood::Watch;
    const double t = gameTime + c.id * 3.1; (void)dt; b.root->pos = c.p; Q yaw, q; yaw.setFromAxisAngle({0, 1, 0}, c.yaw);
    b.root->q = yaw.multiply(q.setFromAxisAngle({0, 0, 1}, c.pitch)).multiply(q.setFromAxisAngle({1, 0, 0}, r.inner ? c.bank : c.alive() ? 0 : 1.35 * smooth(0, 0.6, c.dead)));
  // its winter coat is nearly the colour of the snow
  if (c.kind == Beast::Leopard) { const double w = snowCover(climeAt(c.p.x, c.p.z)); b.skin->color = Color(lerp(1, 1.75, w), lerp(1, 1.95, w), lerp(1, 2.5, w)); }
  const double sp = c.v.length(), bob = r.quad && !c.on ? sin(c.ph * 2) * 0.012 * std::min(3.0, sp) : 0;
    b.lean->pos.y = r.quad ? (down ? -r.hipY * 0.55 : low ? -r.hipY * 0.16 : 0) + bob : 0; if (r.quad && !c.on) b.lean->rot(0, 0, sin(c.ph + 0.5) * 0.035 * smooth(4, 9, sp));
    if (r.quad) stepLegs(c, b);
  V to = P.x.clone().sub(c.p); to.applyQuaternion(Q(b.root->q).invert()); const bool watch = c.alive() && c.aware > 0.4 && r.quad;
    const double ly = watch ? clamp(atan2(-to.z, std::max(0.1, to.x)), -0.9, 0.9) : sin(t * 0.4) * 0.25 * (r.quad ? 1 : 0.3), lz = watch ? clamp(atan2(to.y - r.headAt.y,
    hypot(to.x, to.z)), -0.5, 0.7) : c.K_().way == BeastKind::Grazer && c.state == Mood::Roam && sp < 0.2 ? -0.95 : low ? -0.12 : 0; static std::unordered_map<int, V> look;
    V& l = look[c.id]; l.lerp({0, ly, lz}, std::min(1.0, dt * 5)); if (r.head) b.head->q.setXYZ(0, l.y, l.z);
  if (b.jaw) { const bool bite = c.state == Mood::Lunge || (c.state == Mood::Charge && c.p.distanceTo(P.x) < 3.5);
    b.jaw->rot(0, 0, bite ? -0.55 - 0.1 * sin(t * 9) : -0.04 - 0.03 * sin(t * 2.2)); }
  for (int i = 0; i < r.tails; i++) { const double wag = r.quad ? sin(t * (low ? 3.2 : 1.6) - i * 0.6) * (low ? 0.12 : 0.22)
    : sin(c.ph - i * 0.75) * (0.10 + 0.05 * i) * (0.6 + std::min(1.2, sp * 0.3)); b.tail[i]->rot(0, wag, r.quad ? (i == 0 ? 0.85 : i < 4 ? -0.05 : -0.28) : 0); }
    if (!r.quad && !r.inner) b.lean->rot(0, sin(c.ph + 0.8) * 0.06, 0);
  if (r.inner) { const bool ground = c.state == Mood::Peck || !c.alive(), dive = c.state == Mood::Dive, flap = !ground && !dive && (c.v.y > 0.8 || sin(t * 0.7) > 0.55);
    const double f = ground ? -0.9 : dive ? 0.5 : flap ? sin(t * (c.kind == Beast::Hawk ? 12 : 7)) * 0.55 + 0.1 : 0.14 + 0.03 * sin(t * 2),
    f2 = ground ? 2.4 : dive ? 0.5 : flap ? -cos(t * (c.kind == Beast::Hawk ? 12 : 7)) * 0.35 : -0.08;
    for (int i = 0; i < 2; i++) { const int s = i ? 1 : -1; b.inner[i]->rot(-s * f, dive || ground ? s * 0.5 : 0, 0); b.outer[i]->rot(-s * f2, dive ? s * 0.8 : 0, 0);
      b.foot[i]->rot(0, 0, ground ? 0 : dive ? 1.2 : -1.3); } if (ground) { b.lean->pos.y = r.hipY;
      b.lean->rot(0, 0, 0.35 + (c.state == Mood::Peck ? -0.75 * smooth(0.1, 0, fabs(c.t - 0.15)) : 0)); } else { b.lean->pos.y = 0; b.lean->rot(0, 0, 0); } }
}
