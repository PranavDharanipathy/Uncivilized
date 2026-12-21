#include "world.h"
#include "climate.h"
#include "land.h"

double POND_Y; River RIVER; std::vector<float> HG;
// ================================================================= height field
static double Hold(double x, double z) { return sin(x * 0.045) * 1.5 + cos(z * 0.05) * 1.3 + sin((x + z) * 0.11) * 0.45 + sin(x * 0.21 - z * 0.17) * 0.2; }
static double groveH(double x, double z) { double dx = x - POND.x, dz = z - POND.z, d = sqrt(dx * dx + dz * dz), u = std::min(1.0, d / POND.r);
  return 8 + Hold(x, z) - 3.3 * pow(1 - u * u, 1.5); }
double rectDist(double x, double z, const Rect& r) { double dx = std::max({r.x0 - x, 0.0, x - r.x1}), dz = std::max({r.z0 - z, 0.0, z - r.z1}); return sqrt(dx * dx + dz * dz); }
double landMask(double x, double z) {
  double dx = x - IC.x, dz = z - IC.z, r = sqrt(dx * dx + dz * dz), a = atan2(dz, dx), coast = 255 + fbm(cos(a) * 2.2 + 5, sin(a) * 2.2 + 5, 3) * 48;
  return smooth(coast + 28, coast - 40, r);
}
static double Hnatural(double x, double z) {
  double land = landMask(x, z), h = 7 + fbm(x * 0.0065, z * 0.0065, 4) * 9 + fbm(x * 0.025 + 3, z * 0.025, 3) * 2.2;
  double mm = smooth(-90, -200, z) * smooth(330, 180, hypot(x - IC.x, z - IC.z));
  if (mm > 0) {   // terraced mountains: flat ledges with steep rock faces between them
    double mt = ridged(x * 0.011, z * 0.011, 4) * 64 + fbm(x * 0.004, z * 0.004, 3) * 14 + 6, st = 6.5, t = mt / st, f = t - floor(t), rocky = smooth(0.1, 0.45,
        fbm(x * 0.02 + 9, z * 0.02, 2) + 0.15);
    double terr = (floor(t) + smooth(0.62, 0.8, f)) * st; mt = lerp(mt, terr, rocky * 0.9); h += mm * mt;
  }
  double ne = smooth(0.2, 0.8, cos(atan2(z - IC.z, x - IC.x) + 0.9));   // sea cliffs along the north-east
  return lerp(-16, h, land) + ne * smooth(0.15, 0.6, land) * (1 - smooth(0.6, 0.95, land)) * 14;
}
bool riverQuery(double x, double z, RiverHit& best) {
  auto& N = RIVER.nodes; bool any = false;
  for (int k = 0; k < (int)N.size() - 1; k++) {
    double ax = N[k].first, az = N[k].second, ex = N[k + 1].first - ax, ez = N[k + 1].second - az, L2 = ex * ex + ez * ez, t = clamp(((x - ax) * ex + (z - az) * ez) / L2, 0, 1);
    double px = ax + ex * t, pz = az + ez * t, d = hypot(x - px, z - pz); if (d > RIVER.w[k] + 14) continue;
    if (!any || d < best.d) { double L = sqrt(L2); any = true;
      best = {d, lerp(RIVER.y[k], RIVER.y[k + 1], t), lerp(RIVER.w[k], RIVER.w[k + 1], t), ex / L, ez / L, (RIVER.y[k] - RIVER.y[k + 1]) / L, k, t}; }
  }
  return any;
}
void buildTerrainGrid() {
  POND_Y = 8 + Hold(POND.x, POND.z) - 0.95;
  RIVER.nodes = {{-28, -162}, {-46, -120}, {-60, -78}, {-70, -35}, {-82, 8}, {-92, 40}, {-104, 90}, {-124, 134}, {-146, 178}, {-170, 226}, {-190, 262}};
  RIVER.w = {3.6, 4, 4.4, 4.8, 5.2, 5.5, 5, 5.6, 6.2, 7, 8}; RIVER.y.clear();
  const int n = GRID.n; HG.assign(n * n, 0);
  for (int j = 0; j < n; j++) for (int i = 0; i < n; i++) {
    double x = GRID.x0 + i * GRID.cell, z = GRID.z0 + j * GRID.cell, h = Hnatural(x, z), gd = rectDist(x, z, GROVE);
    if (gd < 30) h = lerp(groveH(x, z), h, smooth(0, 30, gd));
    HG[j * n + i] = (float)h;
  }
  // river surface follows the valley floor downstream and never rises
  auto& N = RIVER.nodes; auto& Y = RIVER.y;
  auto rnd05 = [](double v) { return (int)floor(v + 0.5); };
  auto samp = [&](double x, double z) { int i = rnd05((x - GRID.x0) / GRID.cell), j = rnd05((z - GRID.z0) / GRID.cell);
    return (double)HG[(int)clamp(j, 0, n - 1) * n + (int)clamp(i, 0, n - 1)]; };
  double prev = 1e9; int cnt = (int)N.size();
  for (int k = 0; k < cnt; k++) {
    double lo = 1e9, x = N[k].first, z = N[k].second;
    if (k > 0) { double px = N[k - 1].first, pz = N[k - 1].second; for (double s = 0; s <= 1; s += 0.05) { double sx = lerp(px, x, s), sz = lerp(pz, z, s);
      for (int o = -6; o <= 6; o += 3) lo = std::min(lo, samp(sx + o, sz)); } } else lo = samp(x, z);
    double y = std::min(prev - 0.2, lo - 0.8); if (k == 5) y = LAKE.y + 0.25; if (k == 6) y = std::min(y, LAKE.y - 0.1); if (k >= cnt - 2) y = std::min(y, -0.2);
      Y.push_back(y); prev = y;
  }
  for (int k = 6; k < cnt; k++) Y[k] = std::min(Y[k], Y[k - 1] - 0.15);
  for (int j = 0; j < n; j++) for (int i = 0; i < n; i++) {
    double x = GRID.x0 + i * GRID.cell, z = GRID.z0 + j * GRID.cell, h = HG[j * n + i], ld = hypot(x - LAKE.x, z - LAKE.z);
    if (ld < LAKE.r) h = std::min(h, LAKE.y - 7 * pow(1 - sq(ld / LAKE.r), 0.6) - 0.3); else if (ld < LAKE.r + 22) h = std::min(h, lerp(LAKE.y + 0.3, h, smooth(LAKE.r,
        LAKE.r + 22, ld)));
    RiverHit q; if (riverQuery(x, z, q)) { double w = q.w; if (q.d < w) h = std::min(h,
        q.y - RIVER.depth * (1 - sq(q.d / w)) - 0.15); else if (q.d < w + 12) h = std::min(h, lerp(q.y + 0.35, h, smooth(w, w + 12, q.d))); }
    HG[j * n + i] = (float)h;
  }
}
double H(double x, double z) {
  double fx = (x - GRID.x0) / GRID.cell, fz = (z - GRID.z0) / GRID.cell; const int n = GRID.n; double i = floor(fx), j = floor(fz);
  if (!(i >= 0 && j >= 0 && i < n - 1 && j < n - 1)) return wideWorld ? landH(x, z) : -16;
  double u = fx - i, w = fz - j; int o = (int)j * n + (int)i;
  const double h = (HG[o] * (1 - u) + HG[o + 1] * u) * (1 - w) + (HG[o + n] * (1 - u) + HG[o + n + 1] * u) * w;
  return wideWorld && h < 1.8 ? std::max(h, barHeight(x, z)) : h;   // only the sea bed changes, where the sandbar crosses it
}
static bool onIsland(double x, double z) { return x > GRID.x0 && x < GRID.x0 + GRID.size && z > GRID.z0 && z < GRID.z0 + GRID.size; }
double floorAt(const V& p) {
  const double h = H(p.x, p.z); if (!wideWorld || p.y > h - 0.2) return h;
  const Cave* c = caveNear(p); if (!c) return h; double y = p.y; if (caveSD(*c, p) > 0.4) return h;
  for (int k = 0; k < 24; k++) { const double d = -caveSD(*c, {p.x, y, p.z}); if (d < 0.015) break; y -= std::max(0.02, d * 0.8); } return y;
}
// Air is everything above the ground or inside a cave. Distance to the nearest solid, positive in air; n points away from it.
double airSD(const V& p, V& n, bool* rock) {
  const double gy = H(p.x, p.z); Hn(p.x, p.z, n); double sd = (p.y - gy) * n.y; if (rock) *rock = false; if (!wideWorld || sd > 4) return sd;
  const Cave* c = caveNear(p, 2); if (!c) return sd; const double d = -caveSD(*c, p); if (d <= sd) return sd;
  const double e = 0.12; V g{caveSD(*c, {p.x + e, p.y, p.z}) + d, caveSD(*c, {p.x, p.y + e, p.z}) + d, caveSD(*c, {p.x, p.y, p.z + e}) + d}; const double l = g.length();
    if (l < 1e-9) return sd;
  n = g.multiplyScalar(-1 / l); if (rock) *rock = true; return d;
}
V& Hn(double x, double z, V& out) { const double e = 0.6; return out.set(H(x - e, z) - H(x + e, z), 2 * e, H(x, z - e) - H(x, z + e)).normalize(); }
K matAt(double x, double z) {
  double h = H(x, z); V n; Hn(x, z, n); Water w = waterInfo(x, z);
  if (wideWorld && !onIsland(x, z)) {
    if (n.y < 0.7) return K::Rock; if (w.y > -1e8 && h < w.y + 0.5) return w.kind == K::Ocean ? K::Sand : K::Mud; const Clime c = climeAt(x, z, h);
    return snowCover(c) > 0.45 ? K::Snow : h < 2.4 ? K::Sand : K::Grass;
  }
  if (n.y < 0.72 || h > 48) return K::Rock; if (w.y > -1e8 && h < w.y + 0.6) return w.kind == K::Ocean ? K::Sand : K::Mud;
    if (h < 2.6 && landMask(x, z) < 0.7) return K::Sand; return K::Grass;
}
double seaState = 1;
static double oceanWave(double x, double z, double t) {
  return seaState * (0.16 * sin(x * 0.09 + t * 1.1) + 0.11 * sin(z * 0.13 - t * 0.9 + 1.3) + 0.06 * sin((x + z) * 0.31 + t * 1.9)); }
Water& waterInfo(double x, double z, Water& o) {
  o.y = -1e9; o.kind = K::None; o.cur.set(0, 0, 0); o.fresh = true;
  if (wideWorld && !onIsland(x, z)) {
    ReachHit s; if (streamQuery(x, z, s, 0.6)) { o.y = s.y; o.kind = K::River; o.slope = s.slope;
      const double sp = clamp(0.7 + s.slope * 28, 0.4, 4.5) * (1 - 0.65 * sq(s.d / s.w)); o.cur.set(s.dx * sp, 0, s.dz * sp); return o; }
    if (const int l = lakeAt(x, z); l >= 0) { o.y = LAKES[l].y; o.kind = K::Lake; o.cur.set(WX.windX * 0.02, 0, WX.windZ * 0.02); return o; }   // a lake drifts with the wind
  } else {
  RiverHit q; if (riverQuery(x, z, q) && q.d < q.w + 0.6) { o.y = q.y; o.kind = K::River; double sp = clamp(0.7 + q.slope * 28, 0.5, 4.5) * (1 - 0.65 * sq(q.d / q.w));
    o.cur.set(q.dx * sp, 0, q.dz * sp); o.slope = q.slope; return o; }
  double ld = hypot(x - LAKE.x, z - LAKE.z); if (ld < LAKE.r + 3) { o.y = LAKE.y; o.kind = K::Lake; double l = ld > 1e-6 ? ld : 1;
    o.cur.set(-(z - LAKE.z) / l * 0.12, 0, (x - LAKE.x) / l * 0.12); return o; }
  double pd = hypot(x - POND.x, z - POND.z); if (pd < POND.r + 0.6) { o.y = POND_Y; o.kind = K::Pond; return o; } }
  if (H(x, z) < 1.2) { double t = gameTime; o.y = oceanWave(x, z, t); o.kind = K::Ocean; o.fresh = false;
    o.cur.set((0.16 * 0.09 * 1.1 * cos(x * 0.09 + t * 1.1) * 6 + 0.05) * seaState, 0, 0.11 * 0.13 * 0.9 * cos(z * 0.13 - t * 0.9 + 1.3) * 6 * seaState); }
  return o;
}

Water& waterAt(const V& p, Water& o) {
  if (wideWorld && p.y < H(p.x, p.z) - 0.2) if (const Cave* c = caveNear(p)) { o = Water{}; if (c->waterY > -1e8 && caveSD(*c, {p.x, std::min(p.y, c->waterY), p.z}) < 0.6) {
    o.y = c->waterY; o.kind = K::Pond; } return o; }
  return waterInfo(p.x, p.z, o);
}

// ================================================================= climbable segments
std::vector<Seg*> segs, VINES; std::vector<Blob> blobs; Training TR; Tree BIG; Canopy CR; VineCourse VS; Skills JS;
std::vector<PalmTree*> PALMS; std::vector<BananaPlant*> BPLANTS; std::vector<Boulder> BOULDERS;
static Seg* mkSeg(const V& a, const V& b, double r, K kind) {
  V ab = b.clone().sub(a); double len = ab.length(); Seg* s = new Seg{};
  s->id = (int)segs.size(); s->a = a; s->b = b; s->r = r; s->cr = r * 0.86; s->kind = kind; s->ab = ab; s->len = len; s->len2 = len * len;
    s->c = a.clone().add(b).multiplyScalar(0.5); s->rad = len / 2 + r;
  s->vert = fabs(ab.y / len) > 0.72; s->hard = kind != K::Vine && kind != K::Stem; segs.push_back(s); return s;
}
V Tree::at(double y) const { return y < h * 0.5 ? base.clone().lerp(mid, y / (h * 0.5)) : mid.clone().lerp(top, (y - h * 0.5) / (h * 0.5)); }
static Tree trunk(double x, double z, double h, double r, double lx = 0, double lz = 0) {
  Tree T; T.h = h; T.r = r; T.base = {x, H(x, z) - 0.35, z}; T.mid = T.base.clone().add({lx * h * 0.5, h * 0.5, lz * h * 0.5});
    T.top = T.mid.clone().add({lx * h * 0.55, h * 0.5, lz * h * 0.55});
  T.s1 = mkSeg(T.base, T.mid, r, K::Trunk); T.s2 = mkSeg(T.mid, T.top, r * 0.72, K::Trunk); T.s1->next = T.s2; T.s2->prev = T.s1; return T;
}
static Seg* branch(const V& p, double az, double len, double slope, double r) { V d = V{cos(az), slope, sin(az)}.normalize();
  return mkSeg(p, p.clone().addScaledVector(d, len), r, K::Branch); }
static Seg* vine(const V& top, double len) { V bot = top; bot.y -= len; return mkSeg(bot, top, 0.05, K::Vine); }
static void blob(const V& p, double r) { blobs.push_back({p, r}); }
static void crown(const Tree& T, int n, double spread) { for (int k = 0; k < n; k++) { V o; o.x = (R() - 0.5) * spread; o.y = R() * 1.6 - 0.2; o.z = (R() - 0.5) * spread;
  V p = T.top.clone().add(o); blob(p, 1.7 + R() * 1.4); } }
static void decoBranches(const Tree& T, double fromY, int n) {
  double az = R() * TAU;
  for (int i = 0; i < n; i++) { az += 2.3 + R() * 0.7; double y = fromY + (T.h - fromY - 1) * ((double)i / n) + R();
    double len = 2.2 + R() * 2.6, sl = 0.15 + R() * 0.35, r = 0.1 + R() * 0.05; Seg* s = branch(T.at(y), az, len, sl, r); blob(s->b.clone().add({0, 0.6, 0}), 1.2 + R() * 1); }
}
static Tree jungleTree(double x, double z, double h, double r) {
  double lx = (R() - 0.5) * 0.12, lz = (R() - 0.5) * 0.12; Tree T = trunk(x, z, h, r, lx, lz); int nb = 5 + (int)(R() * 4); double az = R() * TAU;
  for (int i = 0; i < nb; i++) {
    double y = 3 + (h - 4.5) * ((double)i / nb) + R() * 0.8; az += 2.4 + (R() - 0.5) * 0.6; double len = (3.2 + R() * 3.4) * (1 - 0.35 * i / nb);
    double sl = 0.05 + R() * 0.4, br = 0.1 + R() * 0.07; Seg* s = branch(T.at(y), az, len, sl, br);
    if (R() < 0.6) { double sd = R() < 0.5 ? -1 : 1, a2 = az + sd * (0.4 + R() * 0.5), l2 = 1.4 + R() * 2, s2l = 0.25 + R() * 0.3, r2 = 0.07 + R() * 0.03;
      Seg* s2 = branch(s->b, a2, l2, s2l, r2); blob(s2->b.clone().add({0, 0.7, 0}), 1.1 + R() * 0.9); }
    blob(s->b.clone().add({0, 0.8, 0}), 1.2 + R() * 1.1);
    if (R() < 0.22) { V p = s->a.clone().lerp(s->b, 0.55 + R() * 0.35); double l2 = std::min(3 + R() * 5, p.y - H(p.x, p.z) - 1.3); if (l2 > 1.5) vine(p, l2); }
  }
  crown(T, 3, 2.6); return T;
}
static PalmTree* palm(double x, double z, double h, double lean, double az) {
  V base{x, H(x, z) - 0.3, z}, dir{cos(az), 0, sin(az)}; std::vector<V> pts{base}; const int n = 6;
  for (int i = 1; i <= n; i++) { double t = (double)i / n; pts.push_back(base.clone().addScaledVector(dir, lean * h * t * t).add({0, h * t, 0})); }
  auto* P = new PalmTree{}; P->h = h; P->az = az; P->x = x; P->z = z;
  for (int i = 0; i < n; i++) { Seg* s = mkSeg(pts[i], pts[i + 1], 0.2 - 0.06 * i / n, K::Palm); s->vert = true; if (!P->chain.empty()) { P->chain.back()->next = s;
    s->prev = P->chain.back(); } P->chain.push_back(s); }
  P->top = pts[n]; int k = 3 + (int)(R() * 4); for (int i = 0; i < k; i++) { double a = (double)i / k * TAU + R() * 0.6;
    P->slots.push_back(P->top.clone().add({cos(a) * 0.24, -0.28 - R() * 0.18, sin(a) * 0.24})); }
  PALMS.push_back(P); return P;
}
static BananaPlant* bananaPlant(double x, double z, double h) {
  auto* B = new BananaPlant{}; B->x = x; B->z = z; B->base = {x, H(x, z) - 0.05, z}; B->top = B->base.clone().add({0, h, 0});
    B->stem = mkSeg(B->base, B->top, 0.13, K::Stem); B->az = R() * TAU; B->dir = {cos(B->az), 0, sin(B->az)};
  B->bunchTop = B->top.clone().addScaledVector(B->dir, 0.45).add({0, -0.25, 0}); B->hands = 5 + (int)(R() * 3); double bLen = 0.16 * B->hands + 0.2;
    B->bunchBot = B->bunchTop.clone().add({0, -bLen, 0}); B->ripe = 0.35 + R() * 0.65;
  for (int hd = 0; hd < B->hands; hd++) {
    double y = B->bunchTop.y - 0.12 - hd * 0.16; int n = 11 + (int)(R() * 4); double arc = 1.5 + R() * 0.6, a0 = R() * TAU;
    for (int f = 0; f < n; f++) { double a = a0 + ((double)f / (n - 1) - 0.5) * arc + hd * 2.1;
      B->fingers.push_back({{B->bunchTop.x + cos(a) * 0.11, y, B->bunchTop.z + sin(a) * 0.11}, a, false, clamp(B->ripe + (R() - 0.5) * 0.15 - hd * 0.04, 0, 1)}); }
  }
  for (int i = 0; i < 8; i++) { Leaf L; L.a = i / 8.0 * TAU + R() * 0.5; L.tilt = 0.35 + R() * 0.5 + (i % 2) * 0.2; L.len = 1.6 + R() * 0.9; B->leaves.push_back(L); }
  BPLANTS.push_back(B); return B;
}
static void boulder(double x, double z, double r, double sink = 0.42) { Boulder b; b.c = {x, H(x, z) + r * sink, z}; b.r = r; b.cr = r * 0.93; BOULDERS.push_back(b); }

static void straighten(Seg* s);
static std::unordered_map<int, std::vector<Seg*>> SG; constexpr double GS = 8; static int stamp = 1;
static void hashSeg(Seg* s) {   // hash the whole space it can move through: a vine swings, a branch bends
  double e = s->kind == K::Vine ? s->len : s->kind == K::Branch ? std::min(0.8, s->len * 0.25) : 0;
    int x0 = (int)floor((std::min(s->a.x, s->b.x) - s->r - e) / GS), x1 = (int)floor((std::max(s->a.x,
      s->b.x) + s->r + e) / GS), z0 = (int)floor((std::min(s->a.z, s->b.z) - s->r - e) / GS), z1 = (int)floor((std::max(s->a.z, s->b.z) + s->r + e) / GS);
  for (int i = x0; i <= x1; i++) for (int j = z0; j <= z1; j++) SG[i * 4096 + j].push_back(s);
}
void buildWorld() {
  // ---- Training grove ----
  TR.T1 = trunk(0, -6, 13, 0.45); TR.B1 = branch(TR.T1.at(5), 0, 4.3, 0, 0.15); TR.B1->name = "B1"; decoBranches(TR.T1, 7.5, 4); crown(TR.T1, 4, 3);
    blob(TR.B1->b.clone().add({0.3, 0.9, 0}), 1.0);
  TR.T2 = trunk(9.6, -6, 14, 0.45); TR.B2 = branch(TR.T2.at(9.2), PI, 3.7, 0, 0.16);
  { V p = TR.B2->a.clone().lerp(TR.B2->b, (9.6 - 6.6) / 3.7); TR.V1 = vine(p, p.y - (H(6.6, -6) + 1.6)); TR.V1->name = "V1"; }
  decoBranches(TR.T2, 10.5, 3); crown(TR.T2, 4, 3);
  // ---- Big Tree ----
  BIG = trunk(-15, -14, 22, 1.0); decoBranches(BIG, 9, 7); crown(BIG, 6, 5);
  { Seg* s = branch(BIG.at(12), 0.8, 4, 0.05, 0.18); vine(s->a.clone().lerp(s->b, 0.8), 7); }
  // ---- Canopy course ----
  { double YB = H(18, -6) + 6.2, ZB = -6 + 0.95; CR.z = ZB; int i = 0;
    for (double x : {18.0, 23.4, 29.3, 35.9, 45.1, 52.5}) {
      Tree T = trunk(x, -6, 12.5, 0.42); CR.trees.push_back(T); V p = T.atAbs(YB + 0.35); Seg* bar = mkSeg({x - 2.2, YB, ZB}, {x + 2.2, YB, ZB}, 0.15, K::Branch);
        bar->name = "C" + std::to_string(i++); CR.bars.push_back(bar);
      mkSeg(p, {x, YB + 0.12, ZB}, 0.13, K::Branch); decoBranches(T, YB - H(x, -6) + 2.5, 3); crown(T, 3, 3);
    }
    Seg* beam = mkSeg(CR.trees[3].atAbs(YB + 4.2), CR.trees[4].atAbs(YB + 4.2), 0.17, K::Branch); V vt = beam->a.clone().lerp(beam->b, (40.5 - 35.9) / (45.1 - 35.9));
      vt.z = ZB; CR.vine = vine(vt, 6.4); CR.vine->name = "CV";
    i = 0; for (double x : {21.7, 27.35, 33.6, 40.5, 49.9}) { CR.rings.push_back({x, i == 3 ? YB - 0.4 : YB - 0.9, ZB}); i++; } CR.finish = CR.bars[5]; }
  // ---- Vine Swing over the pond ----
  { double ZP = 12, top = POND_Y + 11.5; int i = 0;
    for (double x : {-25.0, -22.2, -19.2, -16.0, -12.6, -9.0, -5.2}) { Tree T = trunk(x + 0.6, ZP + 3.2, 15, 0.36);
      Seg* b = mkSeg(T.atAbs(top + 0.3), {x, top, ZP}, 0.12, K::Branch); blob(b->b.clone().add({0, 1.1, 0}), 1.3); crown(T, 2, 2.6); Seg* v = vine({x, top, ZP}, 6.2);
      v->name = "S" + std::to_string(i++); VS.vines.push_back(v); }
    VS.finish = VS.vines.back(); }
  // ---- Jungle Skills yard ----
  { JS.barY = H(-19, -2.8) + 1.95; for (double z : {-4.2, -1.4}) { Tree p = trunk(-19, z, 2.4, 0.09); p.s1->kind = p.s2->kind = K::Post; }
    JS.bar = mkSeg({-19, JS.barY, -4.2}, {-19, JS.barY, -1.4}, 0.05, K::Branch); JS.bar->name = "BAR"; JS.rock = {-24, H(-24, 5) + 0.45, 5};
      JS.spawn = {-22, H(-22, -1) + 0.5, -1}; }
  // ---- palms ----
  palm(-31, 4, 9.5, 0.12, 0.4);
  { int tries = 0, placed = 0; while (placed < 70 && tries < 6000) { tries++;
    double a = R() * TAU, rr = 170 + R() * 120, x = IC.x + cos(a) * rr, z = IC.z + sin(a) * rr, h = H(x, z);
      if (h < 0.9 || h > 4.2 || landMask(x, z) > 0.85) continue; V n; if (Hn(x, z, n).y < 0.9) continue; if (waterInfo(x, z).kind == K::River) continue;
      double out = atan2(z - IC.z, x - IC.x), ph = 8 + R() * 6, ln = 0.18 + R() * 0.22, pa = out + (R() - 0.5) * 0.8; palm(x, z, ph, ln, pa); placed++; }
    for (int i = 0; i < 12; i++) { double a = i / 12.0 * TAU + R() * 0.3, x = LAKE.x + cos(a) * (LAKE.r + 4 + R() * 5), z = LAKE.z + sin(a) * (LAKE.r + 4 + R() * 5);
      if (H(x, z) < LAKE.y + 0.4) continue; double ph = 7 + R() * 5, ln = 0.2 + R() * 0.15; palm(x, z, ph, ln, a); } }
  // ---- banana plants ----
  bananaPlant(-27, -2, 2.35);
  { int tries = 0, placed = 0; while (placed < 55 && tries < 8000) { tries++; double x = IC.x + (R() - 0.5) * 420, z = IC.z + (R() - 0.5) * 380, h = H(x, z);
      if (h < 3 || h > 30 || inGrove(x, z, 3)) continue; V n; if (Hn(x, z, n).y < 0.9) continue; Water w = waterInfo(x, z); if (w.y > h - 0.2) continue;
      RiverHit q; bool near_ = riverQuery(x, z, q); double ld = hypot(x - LAKE.x, z - LAKE.z); if (!((near_ && q.d < 30) || ld < LAKE.r + 35 || R() < 0.35)) continue;
        bananaPlant(x, z, 2.4 + R() * 0.8); placed++; } }
  // ---- boulders ----
  boulder(JS.rock.x, JS.rock.z, 1.1, 0.4);
  { int n = 0, t = 0; while (n < 190 && t < 9000) { t++; double x = IC.x + (R() - 0.5) * 560, z = IC.z + (R() - 0.5) * 560, h = H(x, z); if (h < -1 || inGrove(x, z, 6)) continue;
      RiverHit q; bool rq = riverQuery(x, z, q); bool mtn = z < -90, bank = rq && q.d < q.w + 8 && q.d > q.w - 1, beach = h < 3 && h > -0.5, lake = fabs(hypot(x - LAKE.x,
          z - LAKE.z) - LAKE.r - 2) < 5;
      if (!((mtn && R() < 0.7) || bank || (beach && R() < 0.25) || lake || R() < 0.05)) continue;
      double r = (bank || lake ? 0.7 : 0.9); double a = R(), b = R(); r += a * b * (mtn ? 3.8 : 2.2); boulder(x, z, r); n++; } }
  // ---- jungle ----
  { const int cap = 320; int count = 0; const double SP = 8.2;
    for (int gx = -10; gx <= 10; gx++) for (int gz = -9; gz <= 7; gz++) { double x = gx * SP + 10 + (R() - 0.5) * 4, z = gz * SP - 6 + (R() - 0.5) * 4;
      if ((x > -28.5 && x < 62.5 && z > -26.5 && z < 8.5) || (x > -33 && x < 1 && z > 5 && z < 22) || (x > -36 && x < -14 && z > -9 && z < 9) || hypot(x - POND.x,
          z - POND.z) < POND.r + 2 || R() < 0.1) continue;
      if (H(x, z) < 2.5) continue; double h = 11 + R() * 10, r = 0.32 + R() * 0.3; jungleTree(x, z, h, r); count++; }
    int tries = 0; while (count < cap && tries < 20000) { tries++; double x = IC.x + (R() - 0.5) * 500, z = IC.z + (R() - 0.5) * 480, h = H(x, z);
      if (h < 3.2 || h > 46 || inGrove(x, z, 12)) continue; if (fbm(x * 0.012 + 70, z * 0.012, 3) < -0.12) continue; V nn; if (Hn(x, z, nn).y < 0.86) continue;
      Water w = waterInfo(x, z); if (w.y > h - 0.5) continue; RiverHit q; if (riverQuery(x, z, q) && q.d < q.w + 3) continue;
        if (hypot(x - LAKE.x, z - LAKE.z) < LAKE.r + 5) continue;
      bool ok = true; for (auto& b : BOULDERS) if (fabs(b.c.x - x) < b.r + 1 && fabs(b.c.z - z) < b.r + 1) { ok = false; break; } if (!ok) continue;
      double th = 10 + R() * 12, r = 0.3 + R() * 0.32; jungleTree(x, z, th, r); count++; } }
  for (Seg* s : segs) { hashSeg(s); if (s->kind == K::Vine) { s->vi = (int)VINES.size(); s->top = s->b; s->dir = {0, -1, 0}; VINES.push_back(s); straighten(s); } }
}

// ================================================================= spatial queries
std::vector<Seg*>& query(const V& p, double r) {
  static std::vector<Seg*> bufs[8]; static int bi = 0; auto& q = bufs[bi = (bi + 1) & 7]; q.clear(); stamp++;   // rotating buffers: nested queries stay valid
  int x0 = (int)floor((p.x - r) / GS), x1 = (int)floor((p.x + r) / GS), z0 = (int)floor((p.z - r) / GS), z1 = (int)floor((p.z + r) / GS);
  for (int i = x0; i <= x1; i++) for (int j = z0; j <= z1; j++) { auto it = SG.find(i * 4096 + j); if (it == SG.end()) continue;
    for (Seg* s : it->second) if (s->st != stamp && !s->gone) { s->st = stamp; q.push_back(s); } }
  return q;
}
static std::unordered_map<int, std::vector<int>> RG; static size_t rocksFiled = 0;
static void fileRocks() {
  for (; rocksFiled < BOULDERS.size(); rocksFiled++) { const Boulder& b = BOULDERS[rocksFiled]; const double m = b.r * 1.14 + 0.6;
    for (int i = (int)floor((b.c.x - m) / GS); i <= (int)floor((b.c.x + m) / GS); i++) for (int j = (int)floor((b.c.z - m) / GS); j <= (int)floor((b.c.z + m) / GS); j++)
      RG[i * 4096 + j].push_back((int)rocksFiled); }
}
void boulderNear(const V& p, double r, std::vector<Boulder*>& out) {
  out.clear(); fileRocks(); static std::vector<int> ids; ids.clear(); const double far_ = std::max(0.0, r - 0.6);   // each rock is filed 0.6 m beyond its own size
  for (int i = (int)floor((p.x - far_) / GS); i <= (int)floor((p.x + far_) / GS); i++) for (int j = (int)floor((p.z - far_) / GS); j <= (int)floor((p.z + far_) / GS); j++) {
    auto it = RG.find(i * 4096 + j); if (it != RG.end()) ids.insert(ids.end(), it->second.begin(), it->second.end()); }
  std::sort(ids.begin(), ids.end()); ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
  for (int k : ids) { Boulder& b = BOULDERS[k]; double dx = b.c.x - p.x, dz = b.c.z - p.z, m = b.r * 1.14 + r; if (dx * dx + dz * dz < m * m) out.push_back(&b); }
}
// the rendered rock is a noise-displaced sphere; collision uses the same function the mesh is built from
double boulderRad(const Boulder& b, const V& dir) { if (!b.oriented) return b.r; V u = dir; u.applyQuaternion(b.qi);
  return b.r * (1 + fbm(u.x * 1.6 + 3, u.y * 1.6 + u.z * 1.3, 3) * 0.13) * 0.994; }
double boulderSD(const Boulder& b, const V& p, V& outN) {
  V t = p; t.sub(b.c); double d = t.length(); if (!d) d = 1e-6; t.divideScalar(d); double R0 = boulderRad(b, t); V q1{0, 1, 0}; if (fabs(t.y) > 0.9) q1.set(1, 0, 0);
    q1.addScaledVector(t, -q1.dot(t)).normalize(); V q2; q2.crossVectors(t, q1);
  const double eps = 0.03; V q3 = t; double R1 = boulderRad(b, q3.addScaledVector(q1, eps).normalize()); q3 = t; double R2 = boulderRad(b, q3.addScaledVector(q2, eps).normalize());
  outN.copy(t).addScaledVector(q1, -(R1 - R0) / (eps * R0)).addScaledVector(q2, -(R2 - R0) / (eps * R0)).normalize(); return (d - R0) * outN.dot(t);
}
double boulderTop(const Boulder& b, double x, double z) {
  double dx = x - b.c.x, dz = z - b.c.z, dh2 = dx * dx + dz * dz, Rr = b.r;
  for (int k = 0; k < 4; k++) { if (dh2 >= Rr * Rr) return -1e9; Rr = boulderRad(b, V{dx, sqrt(Rr * Rr - dh2), dz}.normalize()); }
  return dh2 >= Rr * Rr ? -1e9 : b.c.y + sqrt(Rr * Rr - dh2);
}
double segT(const V& p, const Seg* s) { return clamp(((p.x - s->a.x) * s->ab.x + (p.y - s->a.y) * s->ab.y + (p.z - s->a.z) * s->ab.z) / s->len2, 0, 1); }
V& segPt(const Seg* s, double t, V& o) { return o.copy(s->ab).multiplyScalar(t).add(s->a); }

// ================================================================= vines: ropes hanging from their top
void setVineDir(Seg* s, const V& d0) { V dir = d0; s->dir = dir; s->a.copy(s->top).addScaledVector(dir, s->len); s->ab.subVectors(s->b, s->a);
  s->c.copy(s->a).add(s->b).multiplyScalar(0.5); s->moved = true; }
// A vine in use is a chain of links: pinned at the top and at your hands, hanging loose below them, and whipping back when you let go.
static void straighten(Seg* s) { s->rope.resize(ROPE_N + 1); for (int i = 0; i <= ROPE_N; i++) s->rope[i] = s->top.clone().addScaledVector(s->dir, s->len * i / ROPE_N);
  s->ropeWas = s->rope; s->moved = true; }
static void simulateRope(Seg* s, double h) {
  auto &x = s->rope, &was = s->ropeWas; const double link = s->len / ROPE_N; const int pin = s->held ? (int)clamp(floor((1 - s->gripT) * ROPE_N + 0.5), 1, ROPE_N) : 0;
  const double keep = exp(-0.5 * h); for (int i = 1; i <= ROPE_N; i++) { V v = x[i].clone().sub(was[i]).multiplyScalar(keep); was[i] = x[i]; x[i].add(v); x[i].y -= 9.81 * h * h; }
  const double upper = pin ? std::max(link, s->gripP.distanceTo(s->top) / pin) : link; V d;
  for (int k = 0; k < 16; k++) {
    x[0] = s->top; if (pin) x[pin] = s->gripP;
    for (int i = 0; i < ROPE_N; i++) { d.subVectors(x[i + 1], x[i]); double L = std::max(d.length(), 1e-6), c = (L - (i < pin ? upper : link)) / L;
      const bool a = i == 0 || i == pin, b = pin && i + 1 == pin; if (a && b) continue; x[i].addScaledVector(d, a ? 0 : b ? c : c / 2);
      x[i + 1].addScaledVector(d, b ? 0 : a ? -c : -c / 2); }
    for (int i = 1; i < ROPE_N; i++) { V m = x[i - 1].clone().add(x[i + 1]).multiplyScalar(0.5).sub(x[i]); if (i != pin) x[i].addScaledVector(m, 0.06);
      }   // woody: resists sharp bends
  }
  x[0] = s->top; if (pin) x[pin] = s->gripP;
}
void updateVines(double dt) {
  const V down{0, -1, 0}; const int n = std::max(1, (int)ceil(dt * 240 - 1e-6));
  for (Seg* s : VINES) {
    if (s->host && s->host->slot >= 0) {   // the branch it hangs from has moved
      V t; segPt(s->host, s->hostT, t); const double off = t.distanceTo(s->top);
      if (off > 1e-4) { t.sub(s->top); s->top.add(t); s->b = s->top; if (!s->held && !s->awake) { for (auto& q : s->rope) q.add(t); for (auto& q : s->ropeWas) q.add(t);
        setVineDir(s, s->dir); } }
    }
    if (!s->held && !s->awake) continue;
    if (!s->awake) { s->awake = true; straighten(s); } for (int i = 0; i < n; i++) simulateRope(s, dt / n); s->moved = true;
    if (!s->held) {
      V d = s->rope[ROPE_N].clone().sub(s->top); if (d.length() > 0.1) setVineDir(s, d.normalize());
      double fastest = 0; for (int i = 1; i <= ROPE_N; i++) fastest = std::max(fastest, s->rope[i].distanceTo(s->ropeWas[i]) * n / dt);
        if (fastest < 0.03 && s->dir.dot(down) > 0.99995) { s->awake = false; setVineDir(s, down); straighten(s); }
    }
    s->held = false;
  }
}
// ================================================================= canopy cover
static std::unordered_map<int, std::vector<Blob>> BG;
static void fileBlob(const Blob& b) { BG[(int)floor(b.p.x / 8) * 4096 + (int)floor(b.p.z / 8)].push_back(b); }
void buildCanopyHash() { for (auto& b : blobs) fileBlob(b); }
Seg* addSeg(const V& a, const V& b, double r, K kind) {
  Seg* s = mkSeg(a, b, r, kind); hashSeg(s); if (kind == K::Vine) { s->vi = (int)VINES.size(); s->top = s->b; s->dir = {0, -1, 0}; VINES.push_back(s); straighten(s); } return s;
}
void addBlob(const Blob& b) { fileBlob(b); }
void addBoulder(const Boulder& b) { BOULDERS.push_back(b); }
void blobsNear(const V& p, double r, std::vector<Blob*>& out) {
  out.clear(); for (int i = (int)floor((p.x - r - 3) / 8); i <= (int)floor((p.x + r + 3) / 8); i++) for (int j = (int)floor((p.z - r - 3) / 8); j <= (int)floor((p.z + r + 3) / 8);
    j++) {
    auto it = BG.find(i * 4096 + j); if (it == BG.end()) continue; for (auto& b : it->second) if ((!b.on || !b.on->gone) && b.p.distanceTo(p) < b.r + r) out.push_back(&b); }
}
static V sag(const Blob& b) { V o; if (!b.on || b.on->slot < 0) return o; segPt(b.on, b.t, o); return o.sub(b.home); }   // how far its branch has moved from rest
double leafTop(const V& p, Blob** on) {
  static std::vector<Blob*> near_; blobsNear(p, 0.6, near_); double best = -1e9;
  for (Blob* b : near_) { if (b->r < 1.15) continue; const V c = b->p.clone().add(sag(*b)); const double d = hypot(p.x - c.x, p.z - c.z) / (b->r * 0.92); if (d >= 1) continue;
    const double y = c.y + b->r * 0.5 * sqrt(1 - d * d); if (y > best && y < p.y + 0.12) { best = y; if (on) *on = b; } }
  return best;
}
double canopyAbove(const V& p, double maxUp) {
  double cover = 0; int i0 = (int)floor(p.x / 8), j0 = (int)floor(p.z / 8);
  for (int i = i0 - 1; i <= i0 + 1; i++) for (int j = j0 - 1; j <= j0 + 1; j++) { auto it = BG.find(i * 4096 + j); if (it == BG.end()) continue;
    for (auto& b : it->second) { if (b.on && b.on->gone) continue; double dy = b.p.y - p.y; if (dy < 0.2 || dy > maxUp) continue; double dx = b.p.x - p.x, dz = b.p.z - p.z;
    if (dx * dx + dz * dz < b.r * b.r * 1.3) cover += 0.45; } }
  return std::min(1.0, cover);
}
