// Textures, world meshes, props, water, particles, and the sun / sky / exposure model.
#include "game.h"
#include "foliage.h"
#include "water.h"
#include "wild.h"
Tex *texBark, *texPalm, *texDetail, *texRock, *texSpot, *texScale;
static PointSet starSet;
static D2D1_POINT_2F pt(double x, double y) { return {(float)x, (float)y}; }

// ================================================================= procedural textures (the order of R() calls fixes the world seed)
void paintTextures() {
  starSet.kind = PointKind::Stars; pointSets.push_back(&starSet);
  for (int i = 0; i < 1800; i++) { double u = R() * 2 - 1, a = R() * TAU, r = sqrt(1 - u * u), s1 = R(), s2 = R();
    starSet.d.push_back({{(float)(cos(a) * r * 1100), (float)(fabs(u) * 1100), (float)(sin(a) * r * 1100)}, (float)(0.5 + s1 * s2 * 3), {1, 1, 1, 1}}); }
  texBark = makeTex(128, 256, [](Canvas& g) {
    const int w = 128, h = 256; g.fill(0, 0, w, h, hex(0x6e4b33));
    for (int i = 0; i < 90; i++) { double x = R() * w, lw = 1 + R() * 4; bool dk = R() < 0.6; Ink c = dk ? rgba(40, 24, 14, 0.25 + R() * 0.4) : rgba(160, 120, 85,
      0.12 + R() * 0.2); std::vector<D2D1_POINT_2F> p{pt(x, 0)}; for (int y = 0; y <= h; y += 16) { x += (R() - 0.5) * 5; p.push_back(pt(x, y)); } g.stroke(p, lw, c); }
    for (int i = 0; i < 6; i++) { double x = R() * w, y = R() * h, a = 3 + R() * 4, b = 6 + R() * 8; g.ellipse(x, y, a, b, rgba(35, 20, 12, 0.5)); }
    for (int i = 0; i < 40; i++) { Ink c = rgba(90, 120, 60, R() * 0.25); double x = R() * w, y = R() * h, a = 2 + R() * 8, b = 2 + R() * 10; g.fill(x, y, a, b, c); } });
  texPalm = makeTex(64, 128, [](Canvas& g) { const int w = 64, h = 128; g.fill(0, 0, w, h, hex(0x8a7458)); for (int y = 0; y < h; y += 9) {
    Ink c = rgba(60, 45, 30, 0.5 + R() * 0.3); g.fill(0, y, w, 2 + R() * 2, c); g.fill(0, y + 3, w, 1, rgba(180, 160, 130, 0.25)); } });
  texDetail = makeTex(256, 256, [](Canvas& g) {
    const int w = 256, h = 256; g.fill(0, 0, w, h, hex(0x808080));
    for (int i = 0; i < 6000; i++) { double x = R() * w, y = R() * h; int v = (int)(90 + R() * 90); Ink c = rgba(v, v, v, 0.35 + R() * 0.5);
      double lw = 1 + R() * 1.4, x2 = x + (R() - 0.5) * 4, y2 = y - 2 - R() * 5; g.stroke({pt(x, y), pt(x2, y2)}, lw, c); }
    for (int i = 0; i < 300; i++) { int v = (int)(60 + R() * 120); double x = R() * w, y = R() * h, r = 1 + R() * 3; g.ellipse(x, y, r, r, rgba(v, v, v, 0.35)); } });
  texRock = makeTex(128, 128, [](Canvas& g) {
    const int w = 128, h = 128; g.fill(0, 0, w, h, hex(0x8c8a82));
    for (int i = 0; i < 900; i++) { int v = (int)(100 + R() * 90); Ink c = rgba(v, v - 4, v - 10, 0.2 + R() * 0.4);
      double x = R() * w, y = R() * h, a = 1 + R() * 6, b = 1 + R() * 3; g.fill(x, y, a, b, c); }
    for (int i = 0; i < 20; i++) { double x = R() * w, y = R() * h; std::vector<D2D1_POINT_2F> p{pt(x, y)}; for (int k = 0; k < 5; k++) { x += (R() - 0.5) * 30;
      y += (R() - 0.5) * 30; p.push_back(pt(x, y)); } g.stroke(p, 1, rgba(50, 48, 44, 0.5)); }
    for (int i = 0; i < 60; i++) { Ink c = rgba(90, 120, 60, R() * 0.3); double x = R() * w, y = R() * h, r = 2 + R() * 5; g.ellipse(x, y, r, r, c); } });
  // Leaves and grass used to be pictures drawn here. They are solid now (foliage.cpp), but the draws they took from the generator must still happen,
  // because everything on the island that comes after depends on them.
  for (int i = 0; i < 26 * 7 + 22 * 8 + 50 * 9 + 48 * 2 + 7 * 3; i++) R();
  texSpot = makeTex(128, 128, [](Canvas& g) {
    const int w = 128, h = 128; g.fill(0, 0, w, h, hex(0xc48a3a));
    for (int i = 0; i < 34; i++) { double x = R() * w, y = R() * h, r = 4 + R() * 5; std::vector<D2D1_POINT_2F> p; for (int k = 0; k < 5; k++) {
      double a = k / 5.0 * TAU + R() * 0.5; p.push_back(pt(x + cos(a) * r + 1.6, y + sin(a) * r)); g.ellipse(x + cos(a) * r, y + sin(a) * r, 2.6, 2.6, hex(0x2a1a0c)); }
      g.stroke(p, 2.5, hex(0x2a1a0c)); g.ellipse(x, y, r * 0.6, r * 0.6, rgba(120, 70, 20, 0.5)); } });
  texScale = makeTex(128, 128, [](Canvas& g) { g.fill(0, 0, 128, 128, hex(0x4a5232)); for (int y = 0; y < 128; y += 8) for (int x = (y / 8 % 2) * 5; x < 128; x += 10) {
    int r = (int)(30 + R() * 30), gg = (int)(38 + R() * 30); g.fill(x, y, 8, 6, rgba(r, gg, 20, 0.9)); } });
}

// ================================================================= terrain & water
static Node* instNode(Geo* g, Mat* m, InstSet* s, bool cast, double rad, bool recv = true) { Node* n = scene.add(new Node(g, m, cast, recv)); n->inst = s;
  if (!s->dynamic) s->buildCells(rad, rad > 1 ? 14 : 24); return n; }
static Mat* waterMat(double kAbs, V tint, bool ocean = false) { Mat* m = new Mat; m->type = Shade::Water; m->transparent = true; m->dbl = true;
  m->kAbs = kAbs; m->tint = tint; m->ocean = ocean; return m; }
static void waterNode(Geo g, Mat* m) { scene.add(new Node(own(g), m))->order = 2; }
static void waterGrid(double cx, double cz, double size, double res, double y, Mat* m, double maxR) {
  int n = (int)ceil(size / res); Geo g = gPlane(size, size, n, n).rotX(-PI / 2); /* surface: water */ bool oc = m->ocean;
  g.each([&](Vtx& q) { double x = q.p[0] + cx, z = q.p[2] + cz, d = y - H(x, z); q.p[0] = (float)x; q.p[1] = (float)y; q.p[2] = (float)z;
    if (maxR > 0 && hypot(x - cx, z - cz) > maxR) d = -1; q.ex[0] = (float)d; if (!oc) { Water w = waterInfo(x, z); q.ex[1] = (float)w.cur.x; q.ex[2] = (float)w.cur.z;
    q.ex[3] = (float)w.cur.length(); } });
  waterNode(g, m);
}
static void buildWater() {

  waterGrid(LAKE.x, LAKE.z, (LAKE.r + 26) * 2, 1.5, LAKE.y, waterMat(0.75, {0.03, 0.12, 0.10}), LAKE.r + 3);
  waterGrid(POND.x, POND.z, (POND.r + 2) * 2, 0.6, POND_Y, waterMat(0.9, {0.03, 0.11, 0.09}), POND.r + 0.6);
  auto& N = RIVER.nodes; Geo g; int row = 0; const int KK = 7;   // river ribbon: the flow attribute drives ripples and rapids foam
  for (int k = 0; k < (int)N.size() - 1; k++) {
    double ax = N[k].first, az = N[k].second, bx = N[k + 1].first, bz = N[k + 1].second, L = hypot(bx - ax, bz - az), dx = (bx - ax) / L, dz = (bz - az) / L;
      int steps = (int)ceil(L / 2);
    for (int s = 0; s < steps; s++) {
      double t = (double)s / steps, x = ax + (bx - ax) * t, z = az + (bz - az) * t, y = lerp(RIVER.y[k], RIVER.y[k + 1], t), w = lerp(RIVER.w[k], RIVER.w[k + 1], t) + 1.2,
        sl = (RIVER.y[k] - RIVER.y[k + 1]) / L, sp = riverSpeed(RIVER.depth + 0.15, w - 1.2, sl);
      for (int c = 0; c < KK; c++) { double o = ((double)c / (KK - 1) - 0.5) * 2 * w, px = x - dz * o, pz = z + dx * o, f = sp * (1 - 0.65 * sq(o / w));
        uint32_t i = g.vert(px, y, pz); float* e = g.v[i].ex; e[0] = (float)(y - H(px, pz)); e[1] = (float)(dx * f); e[2] = (float)(dz * f); e[3] = (float)f; }
      if (row > 0) for (int c = 0; c < KK - 1; c++) { uint32_t a = (row - 1) * KK + c, b = a + 1, d = row * KK + c, e = d + 1; g.tri(a, b, d); g.tri(b, e, d); } row++;
    }
  }
  waterNode(g, waterMat(1.3, {0.05, 0.11, 0.08}));
}

// ================================================================= mission props
std::vector<Gold> GOLD; std::vector<Node*> ringNodes; Node *flagNode, *finishFlag, *beacon, *beaconRing, *ghostNode;
static Mat* glow(uint32_t c, double op, bool additive) { Mat* m = mat(C(c)); m->type = Shade::Basic; m->transparent = op < 1; m->additive = additive; m->opacity = op;
  m->depthWrite = op >= 1; return m; }
static Node* makeFlag(const V& p, double s) {
  static Geo *pole = own(gCylinder(0.04, 0.04, 2.4, 8)), *cloth = own(slab(1.2, 0.75, 0.018, 24, 4).translate(0.6, 0, 0)); static Mat* pm = mat(C(0xdddddd));
    static Mat* cm = nullptr; if (!cm) { cm = mat(C(0xff5a3c), 0.8); cm->anim = 3; }
  Node* g = scene.add(new Node); g->add(new Node(pole, pm, true))->at(0, 1.2, 0); g->add(new Node(cloth, cm, true))->at(0, 2, 0); g->pos = p; g->scale.setScalar(s); return g;
}
static void buildProps() {
  Geo gold; for (int k = 0; k < 3; k++) gold.append(gTorus(0.15, 0.042, 7, 14, PI * 0.7).rotZ(-0.2 + k * 0.2).rotY((k - 1) * 0.45).translate(0, -0.05, 0));
  Geo *gg = own(gold), *bg = own(gCylinder(0.12, 0.3, 1, 10, 1, true).translate(0, 0.5, 0)); Mat *gm = mat(C(0xffd23a), 0.3), *bm = glow(0xffe08a, 0.16, true);
    gm->emissive = C(0x6a4a00); gm->metal = 0.6;
  auto gy = [](double x, double z, double o) { return V{x, H(x, z) + o, z}; }; auto on = [](Seg* s, double t, V o) { return s->a.clone().lerp(s->b, t).add(o); };
    const V dn{0, -0.55, 0};
  for (const V& p : {gy(3, 1, 0.6), gy(-4, -1, 0.6), gy(6.5, 3.5, 0.6), gy(-9, 2, 0.6), on(TR.B1, 0.55, dn), TR.B1->b.clone().add(dn), TR.T1.at(9).add({0, 0, 0.85}), on(TR.B2,
    0.4, dn), on(TR.V1, 0.45, {0.4, 0, 0}), BIG.at(6).add({0, 0, 1.45}), on(CR.bars[0], 0.8, dn), on(CR.bars[1], 0.25, dn)}) {
    Node* g = scene.add(new Node); g->pos = p; g->visible = false; Node* m = g->add(new Node(gg, gm, true)); g->add(new Node(bg, bm))->scale.set(1, 6, 1);
      GOLD.push_back({p, g, m, false});
  }
  Geo* rg = own(gTorus(1.25, 0.07, 10, 40)); for (auto& p : CR.rings) { Mat* m = mat(C(0xffc83d), 0.4); m->emissive = C(0x8a5a00); m->metal = 0.3;
    Node* n = scene.add(new Node(rg, m)); n->pos = p; n->visible = false; ringNodes.push_back(n); }
  flagNode = makeFlag(BIG.top.clone().add({0, -0.2, 0}), 1); finishFlag = makeFlag(CR.finish->b.clone().add({0, 0.1, 0}), 0.6); finishFlag->visible = false;
  beacon = scene.add(new Node); beacon->visible = false; Mat* m1 = glow(0xffd25a, 0.22, true); m1->dbl = true;
    beacon->add(new Node(own(gCylinder(0.35, 0.35, 1, 16, 1, true).translate(0, 0.5, 0)), m1))->scale.y = 30;
    beaconRing = beacon->add(new Node(own(gTorus(0.55, 0.04, 8, 32)), glow(0xffd25a, 1, false))); beaconRing->rot(PI / 2, 0, 0);
  ghostNode = scene.add(new Node); ghostNode->visible = false; Mat* gh = glow(0x86d8ff, 0.38, false); gh->tone = false;
    ghostNode->add(new Node(own(gSphere(0.22, 16, 10)), gh))->scale.set(1, 1.35, 1); ghostNode->add(new Node(own(gSphere(0.15, 14, 10)), gh))->at(0, 0.4, 0);
    Geo* ag = own(gCylinder(0.05, 0.05, 0.7, 8)); for (int sd : {-1, 1}) ghostNode->add(new Node(ag, gh))->at(sd * 0.26, 0.35, 0)->rot(0, 0, sd * 0.35);
}
void ringColor(int i, uint32_t c) { ringNodes[i]->mat->emissive = C(c); }

// ================================================================= trees, plants, rocks, ground cover
static InstSet *vineSet, *wrapSet; static const V Yax{0, 1, 0};
static void setSeg(InstSet* S_, int i, const Seg* s) { S_->d[i].aux[0] = (float)std::max(0, s->slot); V d = s->ab; d.divideScalar(s->len); Q q; q.setFromUnitVectors(Yax, d);
  S_->set(i, s->c(), q, {s->r, s->len, s->r}); }
// A liana is wood that grew round things: it winds like a slack spring, tighter in some stretches than others, thins toward its free end, and swells and pinches where it
// once held on. The winding is drawn only and stays within a hand's width of the rope the body holds. Each has its own hand, pitch, tone and thickness from where it hangs.
constexpr int PIECES = 3, DRAWN = ROPE_N * PIECES;   // lengths drawn to a link
static void setVine(int at, const Seg* s) {
  const double h = hash2((int)floor(s->line->top.x * 9), (int)floor(s->line->top.z * 9)), h2 = hash2((int)floor(s->line->top.z * 13) + 7, (int)floor(s->line->top.x * 13)),
    amp = std::min(0.07,
    1.8 * s->r), pitch = 0.5 + 1.1 * h, hand = h2 < 0.35 ? -1 : 1;
  auto point = [&](int k) { const int i = std::min(k / PIECES, ROPE_N - 1); const double f = (double)k / PIECES - i, t = (double)k / DRAWN, y = t * s->len;
    const V &p0 = s->line->rope[std::max(0, i - 1)],
      &p1 = s->line->rope[i], &p2 = s->line->rope[i + 1], &p3 = s->line->rope[std::min(ROPE_N, i + 2)];
    auto cr = [&](double a, double b, double c, double d) { return b + 0.5 * f * (c - a + f * (2 * a - 5 * b + 4 * c - d + f * (3 * (b - c) + d - a))); };
    const double coil = smooth(0.3, 0.75, 0.5 + 0.5 * sin(y * 0.9 * (0.6 + h2) + h * 40)), turn = hand * TAU * y / pitch + 1.6 * sin(y * 1.3 + h2 * 20) + h * 40,
      wide = amp * std::min(1.0, k / 4.0) * (0.35 + 0.65 * coil * (0.6 + 0.4 * sin(y * 2.7 + h * 9)));
    return V{cr(p0.x, p1.x, p2.x, p3.x) + wide * cos(turn), cr(p0.y, p1.y, p2.y, p3.y), cr(p0.z, p1.z, p2.z, p3.z) + wide * sin(turn)}; };
  V a = point(0);
  for (int i = 0; i < DRAWN; i++) {
    const V b = point(i + 1); V d = b.clone().sub(a); const double L = std::max(d.length(), 1e-4), t = (i + 0.5) / DRAWN; Q q;
    const double bit = hash2(i * 31 + (int)(h * 977), (int)(h2 * 613)), r = s->r * (0.8 + 0.5 * h) * (1.1 - 0.45 * t) * (0.9 + 0.2 * bit) * (1 - 0.6 * smooth(0.9, 1, t)),
      tone = (0.7 + 0.55 * h2) * (0.88 + 0.24 * bit), green = smooth(0.62, 0.9, bit) * 0.5;   /* a film of algae on some lengths */
    vineSet->set(at * DRAWN + i, a.clone().add(b).multiplyScalar(0.5), q.setFromUnitVectors(Yax, d.divideScalar(L)), {r, L * 1.06, r});
    vineSet->color(at * DRAWN + i, Color(tone * (1 - 0.25 * green), tone * (1 + 0.12 * green), tone * (0.92 - 0.3 * green))); a = b;
  }
}
void syncVineMesh(const V& cam) {   // only the vines near enough to see
  static std::vector<Seg*> was, now; now.clear(); for (Seg* s : VINES) if (!s->gone && hypot(s->line->top.x - cam.x, s->line->top.z - cam.z) < 130) now.push_back(s);
  const bool all = now != was; if (all) { vineSet->d.assign(std::max<size_t>(1, now.size()) * DRAWN, Inst{}); for (auto& i : vineSet->d) i.c[0] = i.c[1] = i.c[2] = 1; was = now; }
  if (all) { wrapSet->d.assign(std::max<size_t>(1, now.size()), Inst{}); for (auto& i : wrapSet->d) i.c[0] = i.c[1] = i.c[2] = 1; }
  for (size_t k = 0; k < now.size(); k++) if (all || now[k]->line->moved) {
    Seg* s = now[k]; setVine((int)k, s); s->line->moved = false; vineSet->dirty = wrapSet->dirty = true; if (!s->host || s->host->gone) { wrapSet->zero((int)k); continue; }
    // wound round the branch, leaving it underneath
    V y = s->host->ab.clone().normalize(), dn = V{0, -1, 0}.addScaledVector(y, y.y); if (dn.lengthSq() < 1e-4) dn = s->line->dir; dn.normalize(); const V x = dn.clone().negate();
      V z;
      z.crossVectors(x, y);
    Q q; q.setBasis(x, y, z); const double R = s->host->r * 0.95; wrapSet->set((int)k, s->line->top, q, {R, R, R});
  }
}
void setStars(float v) { starSet.visible = v > 0.002f; for (auto& s : starSet.d) s.c[3] = v; }
static Mat* texMat(Tex* t, double rough, double ru = 1, double rv = 1) { Mat* m = mat({1, 1, 1}, rough); m->map = t; m->ru = ru; m->rv = rv; return m; }
static Mat* leafMat(double rough, int wind) { return leafyMat(rough, wind, Leafy::Leaf); }
static void lod(Node* n, Geo far_, double dist, double farDist = 1e9) { n->farGeo = own(std::move(far_)); n->lodDist = dist; n->farDist = farDist; }

using Rng = std::function<double()>;
static int scatter(int n, const Rng& rng, const std::function<bool(int, double, double, double)>& fn) {   // dense near the grove, sparser across the island
  int i = 0, t = 0; V nn;
  while (i < n && t < n * 8) { t++; bool nearG = rng() < 0.55; double a = rng() * TAU, d = nearG ? sqrt(rng()) * 90 : sqrt(rng()) * 260,
    x = (nearG ? 10 : IC.x) + cos(a) * d * 1.2, z = (nearG ? -6 : IC.z) + sin(a) * d, h = H(x, z); if (h < 1.2 || h > 50) continue; Water w = waterInfo(x, z);
    if (w.y > h - 0.15 || Hn(x, z, nn).y < 0.8) continue; if (fn(i, x, z, h)) i++; }
  return i;
}
void buildSceneMeshes() {
  Color col; Q q; auto hslc = [&](double a, double b, double c) { return col.setHSL(a, b, c).toLinear(); };
  std::vector<Seg*> bark, vines, palms, stems; for (Seg* s : segs) (s->kind == K::Vine ? vines : s->kind == K::Palm ? palms : s->kind == K::Stem ? stems : bark).push_back(s);
  auto segSet = [&](std::vector<Seg*>& L, const std::function<Color()>& c) { auto* S_ = new InstSet((int)L.size()); for (int i = 0; i < (int)L.size(); i++) { setSeg(S_, i, L[i]);
    if (c) S_->color(i, c()); } return S_; };
  Mat* barkM = mat({1, 1, 1}, 0.95); barkM->carve(Relief::Bark, 0.85, 0.045); barkM->leafy = Leafy::Bark; barkM->wind = 5; barkM->color = {0.33, 0.30, 0.27};
  InstSet* barkS = segSet(bark, [&] { double a = 0.07 + R() * 0.03, b = 0.25 + R() * 0.15, c = 0.5 + R() * 0.25; return hslc(a, b * 0.4, c * 1.25); });
  for (int i = 0; i < 3 * goneBark; i++) R();   /* what the posts that stood for trees drew: everything after them on the island depends on it */
  // The island's wood was made as separate straight lengths and stays so: the body touches exactly those, and the island is fixed. How each is rooted is worked out
  // here, for drawing only: a trunk stands in the ground, and a branch grows out of the length whose middle line its foot lies on.
  for (int i = 0; i < (int)bark.size(); i++) { Seg* s = bark[i]; if (s->prev) continue; if (s->kind == K::Trunk) { s->grown = -1000; continue; }
    for (int j = i - 1; j >= 0 && j >= i - 200; j--) { const Seg* p = bark[j]; const double t = segT(s->a, p);
      if (p->a.clone().lerp(p->b, t).distanceTo(s->a) > 0.02 + 0.25 * p->r) continue; if (t < 0.96) s->grown = -p->r * (1 - 0.28 * t); break; } }
  for (int i = 0; i < (int)bark.size(); i++) limbInst(barkS->d[i], limbOf(bark[i], [](const Seg* s, V& a, V& b) { a = s->a; b = s->b; }));
  Node* barkN = instNode(barkNear, barkM, barkS, true, 1.5); barkN->farGeo = barkGeo; barkN->lodDist = 8;
  vineSet = new InstSet((int)vines.size() * DRAWN); vineSet->dynamic = true; for (int k = 0; k < (int)vines.size(); k++) setVine(k, vines[k]);
    Mat* vm = mat(C(0x6a5a46), 0.92)->carve(Relief::Husk, 2.4, 0.010, true);
        /* woody; setVine gives each length its tone */ instNode(own(gCylinder(1, 1, 1, 6)), vm, vineSet, true, 1.5);
    wrapSet = new InstSet(1); wrapSet->dynamic = true; instNode(own(vineWrap()), vm, wrapSet, true, 3);
  instNode(own(gCylinder(0.85, 1, 1, 10)), mat({0.30, 0.235, 0.165}, 0.95)->carve(Relief::PalmBark, 0.75, 0.022, true), segSet(palms, {}), true, 1.5);
  instNode(own(gCylinder(0.7, 1, 1, 9)), mat(C(0x6f8a3a), 0.8)->carve(Relief::Husk, 1.5, 0.012, true), segSet(stems, [&] { double a = 0.2 + R() * 0.05, c = 0.45 + R() * 0.1;
    return hslc(a, 0.4, c); }), true, 1.5);
  // Each mass of leaves is one ball of real leaves. It used to be a green lump with loose leaf shapes round it; the draws those took from the generator
  // still happen, because everything on the island that comes after depends on them.
  std::vector<Inst> links; { const int NB = (int)blobs.size(); auto* S_ = new InstSet(NB);
    for (int i = 0; i < NB; i++) {
      const double x = R() * 3, y = R() * 3, z = R() * 3, a = 0.25 + R() * 0.07, b = 0.45 + R() * 0.2, c = 0.27 + R() * 0.1; const Blob& q_ = blobs[i];
      S_->set(i, q_.p, q.setXYZ((x - 1.5) * 0.25, y * 2, (z - 1.5) * 0.25), {q_.r * 1.12, q_.r * 0.86, q_.r * 1.12}); S_->color(i, hslc(a, b, c));
      // the twigs that carry it
      if (q_.on) { S_->d[i].aux[0] = (float)q_.on->slot; S_->d[i].aux[1] = (float)q_.t; twigTo(links, q_.home, q_.p.clone().add(V{0, -0.55 * q_.r * 0.86, 0}.applyQuaternion(q)),
        std::clamp(q_.r * 0.035, 0.02, 0.06), q_.on->slot, q_.t, 1, 0); }
    }
    for (int i = 0; i < 6 * goneBlobs + (NB + goneBlobs) * 5 * 8; i++) R();
    Node* n = instNode(puffGeo[0][0], leafMat(0.7, 4), S_, true, 1.2); n->farGeo = puffGeo[0][1]; n->lodDist = 9; n->vastGeo = puffGeo[0][2]; n->vastDist = 80; n->morph = true; }
  // palm fronds
  { struct F { V t; double a, tilt, s; }; std::vector<F> f;
    for (auto* p : PALMS) { int n = 11 + (int)(R() * 4); for (int i = 0; i < n; i++) { F x; x.t = p->top; x.a = (double)i / n * TAU + R() * 0.4; x.tilt = 0.75 + R() * 0.7;
      x.s = 0.8 + R() * 0.35; f.push_back(x); } }
    auto* S_ = new InstSet((int)f.size()); for (int i = 0; i < (int)f.size(); i++) S_->set(i, f[i].t, q.setYXZ(f[i].tilt, f[i].a, 0), {f[i].s, f[i].s, f[i].s});
      instNode(own(palmFrond()), leafMat(0.8, 3), S_, true, 3.2); }
  // banana leaves, bunch stalks and hearts
  { const int NP = (int)BPLANTS.size(); auto *L_ = new InstSet(NP * 8), *A = new InstSet(NP * 2), *H_ = new InstSet(NP); int i = 0;
    for (auto* B : BPLANTS) for (auto& L : B->leaves) { L_->set(i, B->top, q.setYXZ(L.tilt, L.a, 0), {1, L.len / 2.2, 1}); double a = 0.25 + R() * 0.04, c = 0.42 + R() * 0.12;
      L_->color(i++, hslc(a, 0.45, c)); } instNode(own(bananaLeaf()), leafMat(0.7, 3), L_, true, 2.6);
    for (int k = 0; k < NP; k++) { auto* B = BPLANTS[k]; V s[3] = {B->top, B->bunchTop, B->bunchBot}; for (int e = 0; e < 2; e++) { V d; d.subVectors(s[e + 1], s[e]);
      double L = d.length(); A->set(k * 2 + e, s[e].clone().add(s[e + 1]).multiplyScalar(0.5), q.setFromUnitVectors(Yax, d.normalize()), {1, L, 1}); }
      H_->set(k, B->bunchBot.clone().add({0, -0.12, 0}), Q(), {1, 1, 1}); }
    instNode(own(gCylinder(0.025, 0.03, 1, 6)), mat(C(0x6b7a35), 0.8), A, true, 0.6, false); instNode(own(gSphere(0.09, 10, 8).scale(1, 1.8, 1)), mat(C(0x6a2440),
      0.6)->carve(Relief::Rind, 4, 0.006), H_, true,
      0.2, false); }
  // boulders
  { auto* S_ = new InstSet((int)BOULDERS.size());
    for (int i = 0; i < (int)BOULDERS.size(); i++) { auto& b = BOULDERS[i]; double x = R() * 3, y = R() * 3, z = R() * 3; b.q.setXYZ(x, y, z); b.qi = b.q; b.qi.invert();
      b.oriented = true; S_->set(i, b.c, b.q, {b.r, b.r, b.r}); double s = 0.06 + R() * 0.06, l = 0.62 + R() * 0.2; S_->color(i, hslc(0.08, s, l * 0.60)); }
      Mat* m = mat({1, 1, 1}, 0.92); m->leafy = Leafy::Rock; m->carve(Relief::Stone, 0.55, 0.08); instNode(rockGeo, m, S_, true, 1.2); }
  // grass, ferns, bushes, flowers
  const Rng rw = [] { return R(); };   /* where the island's grass stands is the seeded scatter; what kind of grass each plant is, wild.cpp decides */
  scatter(6000, rw, [&](int, double x, double z, double h) { const double s = R(), yaw = R() * TAU; isleGrass(x, h, z, s, yaw, 1, false); return true; });
  { auto* S_ = new InstSet(2700); int fi = 0; scatter(900, rw, [&](int, double x, double z, double h) { double s = 0.5 + R() * 0.6; for (int k = 0; k < 3;
    k++) S_->set(fi++, {x, h - 0.05, z}, q.setXYZ(0, R() * TAU, 0), {s, s, s}); return true; }); S_->count = fi; instNode(own(fernFrond()), leafMat(0.9, 1), S_, true, 1.2); }
  { auto* S_ = new InstSet(1400); S_->count = 2 * scatter(700, rw, [&](int i, double x, double z, double h) {
      if (hypot(x - POND.x, z - POND.z) < POND.r + 1) return false; const double s = 0.4 + R() * 0.9, a = R(), b = R() * 6, c = R(), hue = 0.23 + R() * 0.07,
        sat = 0.42 + R() * 0.2, li = 0.2 + R() * 0.1;
      S_->set(i * 2, {x, h + s * 0.5, z}, q.setXYZ((a - 0.5) * 0.3, b, (c - 0.5) * 0.3), {s * 1.25, s * 0.78, s * 1.25}); S_->color(i * 2, hslc(hue, sat, li));
      for (int k = 0; k < 3; k++) { Q q1; q1.setXYZ((a - 0.5) * 0.3, b, (c - 0.5) * 0.3); const double an = b + k * 2.1;
        twigTo(links, {x + cos(an) * s * 0.1, h - 0.05, z + sin(an) * s * 0.1}, V{x, h + s * 0.5, z}.add(V{0, -0.55 * s * 0.78, 0}.applyQuaternion(q1)), 0.02, 0, 0, 1, 0); }
      S_->set(i * 2 + 1, {x + cos(b) * s * 0.35, h + s * 0.36, z + sin(b) * s * 0.35}, q.setXYZ(0, b + 1.9, 0), {s, s * 0.55, s});
        twigTo(links, {x, h, z}, {x + cos(b) * s * 0.35, h + s * 0.36 - 0.55 * s * 0.55, z + sin(b) * s * 0.35}, 0.018, 0, 0, 1, 0);
        S_->color(i * 2 + 1, hslc(hue, sat, li * 0.85));
        addBush({{x, h, z}, s * 1.15, s * 1.3, 0}); return true; });
    Node* n = instNode(puffGeo[0][0], leafMat(0.7, 2), S_, true, 1.2); n->farGeo = puffGeo[0][1]; n->lodDist = 12; n->vastGeo = puffGeo[0][2]; n->vastDist = 50; n->morph = true; }
  { static const uint32_t fc[] = {0xff6b9a, 0xffd23f, 0xffffff, 0xb48cff, 0xff8a3d}; auto* S_ = new InstSet(700);
    S_->count = scatter(700, rw, [&](int i, double x, double z, double h) { const double s = 0.16 + R() * 0.14, turn = R() * TAU;
    S_->set(i, {x, h, z}, q.setXYZ(0, turn, 0), {s, s, s}); S_->color(i, C(fc[(int)(R() * 5)])); return true; });
    instNode(own(flowerPlant()), leafMat(0.7, 1), S_, false, 1, true); }
  for (int i = 0; i < 260 * 3; i++) R();   // dust motes used to float here
  // Ultra: a much denser meadow, scattered with its own generator so the seeded world above is untouched
  { uint32_t sd = 90210; const Rng rr = [&sd] { sd = sd * 1664525u + 1013904223u; return (sd >> 8) / 16777216.0; }; const int N = 160000;
    scatter(N, rr, [&](int, double x, double z, double h) { if (fbm(x * 0.09 + 11, z * 0.09, 2) < -0.12 + rr() * 0.35) return false; const double s = rr(), yaw = rr() * TAU,
      v = 0.78 + rr() * 0.4; isleGrass(x, h, z, s, yaw, v, true); return true; }); }
  { auto* S_ = new InstSet; S_->d = std::move(links); S_->count = (int)S_->d.size(); Node* n = instNode(barkNear, linkMat(), S_, true, 1.4); n->farGeo = barkGeo; n->lodDist = 6; }
  // rushes where the land meets fresh water
  { Dice d(4242); std::vector<Inst> reeds; Q qr; auto edge = [&](double x, double z) { const Water w = waterInfo(x, z); const double gh = H(x, z);
      if (w.kind == K::None || w.kind == K::Ocean || w.y - gh > 0.3 || w.y - gh < -0.35) return; const double s = d.in(1.0, 1.8); InstSet t(1);
        t.set(0, {x, gh - 0.05, z}, qr.setXYZ(0, d() * TAU, 0), {s, s * d.in(0.9, 1.3), s}); reeds.push_back(t.d[0]); };
    for (int i = 0; i < 900; i++) { const double a = d() * TAU, r = LAKE.r + d.in(-3, 4); edge(LAKE.x + cos(a) * r, LAKE.z + sin(a) * r); }
    for (int i = 0; i < 160; i++) { const double a = d() * TAU, r = POND.r + d.in(-1.2, 1.5); edge(POND.x + cos(a) * r, POND.z + sin(a) * r); }
    for (size_t k = 0; k + 1 < RIVER.nodes.size(); k++) for (int i = 0; i < 90; i++) { const double t = d(), x = lerp(RIVER.nodes[k].first, RIVER.nodes[k + 1].first, t),
      z = lerp(RIVER.nodes[k].second, RIVER.nodes[k + 1].second, t);
      const double dx = RIVER.nodes[k + 1].first - RIVER.nodes[k].first, dz = RIVER.nodes[k + 1].second - RIVER.nodes[k].second, L = hypot(dx, dz),
        side = (d() < 0.5 ? -1 : 1) * (RIVER.w[k] + d.in(-1.5, 2)); edge(x - dz / L * side, z + dx / L * side); }
    auto* S_ = new InstSet; S_->d = std::move(reeds); S_->count = (int)S_->d.size(); Mat* m = leafyMat(0.8, 1, Leafy::Leaf); m->relief = Relief::None;
      Node* n = instNode(own(reedClump()), m, S_, false, 1.2); n->farDist = 90; }
  buildProps(); buildWater();
}

