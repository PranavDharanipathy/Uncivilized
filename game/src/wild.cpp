#include "wild.h"
#include <atomic>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <set>
#include <thread>
#include "foliage.h"
#include "game.h"
#include "iso.h"
#include "land.h"
#include "water.h"

Geo *puffGeo[(int)Lf::N][4], *barkGeo, *barkNear, *rockGeo;
// Beyond this many metres (on Ultra; less below it, by the same scale the renderer uses) a chunk is shown as whole trees.
static const double DETAIL = 58;
static Geo *reedGeo, *twigGeo, *twigFar, *fernGeo, *flowerGeo, *rockFar, *herbGeo[5], *fruitGeo[4]; static const V Yax{0, 1, 0};
static Geo *litterGeo[2], *litterFar[2];
static Mat *litterM, *swardM; static Geo* swardGeo[GRASSES][3];
static Mat *twigM, *groundM, *barkM, *puffM, *puffFarM, *treeM, *grassM, *fernM, *flowerM, *rockM, *seaM, *riverM, *lakeM, *poolM, *herbM, *fruitM[4], *fallM, *artM[3], *gemM[4];
static Node* wildRoot; static bool farNews = true;   // something arrived or changed that the distant forest must show

Mat* leafyMat(double rough, int wind, Leafy kind) { Mat* m = mat({1, 1, 1}, rough); m->vcol = true; m->wind = wind; m->leafy = kind;
  if (kind == Leafy::Leaf) m->carve(Relief::Leaf, 1, 0.004); return m; }

// ================================================================= background work: shapes are made on other threads and handed over when done
static std::deque<std::function<void()>> jobs; static std::mutex jobMx, doneMx; static std::condition_variable jobCv; static std::vector<std::function<void()>> done;
  static std::vector<std::thread> crew;
static std::atomic<int> busy{0}; static std::atomic<bool> stopping{false};
static void work() {
  for (;;) { std::function<void()> f; { std::unique_lock<std::mutex> l(jobMx); jobCv.wait(l, [] { return stopping || !jobs.empty(); }); if (stopping) return;
    f = std::move(jobs.front()); jobs.pop_front(); } f(); busy--; }
}
static void later(std::function<void()> f, bool urgent = false) { busy++; { std::lock_guard<std::mutex> l(jobMx); if (urgent) jobs.push_front(std::move(f));
  else jobs.push_back(std::move(f)); } jobCv.notify_one(); }
static void handOver(std::function<void()> f) { std::lock_guard<std::mutex> l(doneMx); done.push_back(std::move(f)); }
static void takeDelivery() { std::vector<std::function<void()>> d; { std::lock_guard<std::mutex> l(doneMx); d.swap(done); } for (auto& f : d) f(); }
void stopWild() { stopping = true; jobCv.notify_all(); for (auto& t : crew) t.join(); crew.clear(); }

// ================================================================= the ground
static bool onIsle(double x, double z) { return x >= GRID.x0 && x <= GRID.x0 + GRID.size && z >= GRID.z0 && z <= GRID.z0 + GRID.size; }
static double surf(double x, double z, int level) { return level <= 1 || onIsle(x, z) ? H(x, z) : landRaw(x, z); }
static Color groundColour(double x, double z, double h, const Clime& c, double wet) {
  static const Color BASE[BIOS] = {{0.085, 0.125, 0.03}, {0.12, 0.13, 0.038}, {0.19, 0.145, 0.058}, {0.065, 0.10, 0.032}, {0.10, 0.13, 0.035}, {0.095, 0.10, 0.045}, {0.14, 0.13,
    0.085}};
  Color o(0, 0, 0); for (int b = 0; b < BIOS; b++) { o.r += BASE[b].r * c.w[b]; o.g += BASE[b].g * c.w[b]; o.b += BASE[b].b * c.w[b]; }
  const double green = rainSeason(c), dry = (c.w[(int)Bio::Savanna] + c.w[(int)Bio::Monsoon] * 0.7) * (1 - smooth(0.15, 0.6, green));
    o.lerp(Color(0.205, 0.155, 0.066), dry * 0.75); o.lerp(Color(0.085, 0.15, 0.03), c.w[(int)Bio::Savanna] * smooth(0.25, 0.7, green) * 0.8);
  /* under trees the ground is their fallen leaves (most of what falls is leaves: research note C60); the brown itself is chosen by eye */
  if (!onIsle(x, z)) { const double shade = treeCover(x, z, c) * (1 - 0.5 * c.w[(int)Bio::Savanna]), damp = fbm(x * 0.11 + 40, z * 0.11, 3), moss = fbm(x * 0.23, z * 0.23 + 70,
    2) * c.wet;
    Color leaf(0.118, 0.082, 0.044); leaf.lerp(Color(0.05, 0.04, 0.026), smooth(-0.15, 0.4, damp)); leaf.lerp(Color(0.055, 0.082, 0.026), 0.8 * smooth(0.12, 0.45, moss));
    /* where water lingers the leaves rot to black mould; where a little light falls, moss and seedlings green them */ o.lerp(leaf, 0.85 * shade); }
  o.scale(0.86 + 0.34 * (fbm(x * 0.02, z * 0.02, 3) * 0.5 + 0.5)); if (h < 3.2) o.lerp(Color(0.42, 0.345, 0.225), smooth(3.2, 1.7, h) * (1 - wet));
    if (wet > 0) o.lerp(Color(0.10, 0.075, 0.048), wet * 0.85); if (h < 0) o.lerp(Color(0.30, 0.27, 0.19), smooth(0, -4, h)); return o;
}
static bool mouthCut(const V& p) { const Cave* c = caveNear(p, 2); return c && caveSD(*c, p) < 0.7; }   // the hillside opens here; the cave's own mesh takes over
constexpr int QN = 64;
static Geo* groundMesh(double ox, double oz, double size, int level, double& lowest) {
  const double s = size / QN; auto* g = new Geo; std::vector<float> h((QN + 3) * (QN + 3)); lowest = 1e9; auto at = [&](int i, int j) -> float& {
    return h[(size_t)(j + 1) * (QN + 3) + i + 1]; };
  for (int j = -1; j <= QN + 1; j++) for (int i = -1; i <= QN + 1; i++) { at(i, j) = (float)surf(ox + i * s, oz + j * s, level); lowest = std::min(lowest, (double)at(i, j)); }
  g->v.reserve((QN + 1) * (QN + 1) + 8 * QN);
  for (int j = 0; j <= QN; j++) for (int i = 0; i <= QN; i++) {
    const double x = ox + i * s, z = oz + j * s, y = at(i, j); const V n = V{(double)at(i - 1, j) - at(i + 1, j), 2 * s, (double)at(i, j - 1) - at(i, j + 1)}.normalize();
      const Clime c = climeAt(x, z, y); double wet = 0, wy = -1e4;
    if (level <= 2) { const Water w = waterInfo(x, z); if (w.y > -1e8 && w.y > y - 1.5) wy = w.y; if (w.y > -1e8 && w.kind != K::Ocean) wet = smooth(w.y + 0.5, w.y, y); else {
      ReachHit q; if (wy < -1e3 && streamQuery(x, z, q, 2 + 1.5 * s)) wy = q.y;   /* or a triangle half in the stream knows no water */
      if (streamQuery(x, z, q, 4)) wet = smooth(4, 0, q.d - q.w) * 0.8; } }
    if (wy < -1e3 && FAULT != Fault::DarkSeam) wy = y - 6;   /* no water near: a level far below, not a number so low that the card cannot blend it with a neighbour's */
    const Color col = groundColour(x, z, y, c, wet); Vtx& v = g->v[g->vert(x - ox, y, z - oz, n.x, n.y, n.z, grassiness(x, z, y, n.y), wy)]; v.c[0] = (float)col.r;
      v.c[1] = (float)col.g;
      v.c[2] = (float)col.b; v.ex[0] = (float)c.mean; v.ex[1] = (float)c.swing; v.ex[2] = (float)(wet * 0.8);
        const double roof = onIsle(x, z) ? 0 : treeCover(x, z, c); v.ex[3] = (float)(0.4 * (1 - c.wet) * (1 - roof) - 0.6 * roof);   /* below zero: under a closed canopy */
  }
  for (int j = 0; j < QN; j++) for (int i = 0; i < QN; i++) {
    if (level == 0 && !CAVES.empty()) { const double x = ox + (i + 0.5) * s, z = oz + (j + 0.5) * s; if (mouthCut({x, surf(x, z, 0), z})) continue; }
    const uint32_t a = j * (QN + 1) + i, b = a + 1, d = a + QN + 1, e = d + 1; g->tri(a, d, b); g->tri(b, d, e);
  }
  // a skirt hides the cracks where neighbours of different detail meet
  auto skirt = [&](int i0, int j0, int di, int dj, bool flip) { uint32_t prev = 0; for (int k = 0; k <= QN; k++) { const uint32_t t = (j0 + dj * k) * (QN + 1) + i0 + di * k;
    Vtx v = g->v[t]; v.p[1] -= (float)(s * 1.5 + 0.2); g->v.push_back(v); const uint32_t b = (uint32_t)g->v.size() - 1; if (k) {
    const uint32_t t0 = (j0 + dj * (k - 1)) * (QN + 1) + i0 + di * (k - 1); if (flip) { g->tri(t0, prev, t); g->tri(t, prev, b); } else { g->tri(t0, t, prev); g->tri(t, b, prev);
    } } prev = b; } };
  skirt(0, 0, 1, 0, false); skirt(0, QN, 1, 0, true); skirt(0, 0, 0, 1, true); skirt(QN, 0, 0, 1, false); return g;
}
static Geo* seaMesh(double ox, double oz, double size, int level) {
  const int n = 32; const double s = size / n; auto* g = new Geo(gPlane(size, size, n, n).rotX(-PI / 2));   // surface: the sea
  g->each([&](Vtx& v) { v.p[0] += (float)(size / 2); v.p[2] += (float)(size / 2); v.p[1] = 0; v.ex[0] = (float)-surf(ox + v.p[0], oz + v.p[2], level); if (level <= 2) {
    const Water w = waterInfo(ox + v.p[0], oz + v.p[2]); if (w.kind != K::Ocean && w.kind != K::None) v.ex[0] = -1; }   /* not under a lake or river */ }); (void)s; return g;
}
struct Quad {
  // state: 0 nothing, 1 asked for, 2 ready
  double x, z, size; int level; Quad* kids[4]{}; bool split = false; Node *ground = nullptr, *sea = nullptr; int state = 0; double lo = 0; int seen = 0;
  double away(const V& c) const { return hypot(std::max({x - c.x, 0.0, c.x - x - size}), std::max({z - c.z, 0.0, c.z - z - size})); }
};
static std::vector<Quad*> roots; static int frameNo = 0;
static void freeNode(Node*& n) { if (!n) return; wildRoot->remove(n); delete n->geo; delete n; n = nullptr; }
static void ask(Quad* q) {
  if (q->state) return; q->state = 1; later([q] {
    double lo; Geo* g = groundMesh(q->x, q->z, q->size, q->level, lo); Geo* w = lo < 0.9 ? seaMesh(q->x, q->z, q->size, q->level) : nullptr;
    handOver([=] { q->lo = lo; auto add = [&](Geo* m, Mat* t) { m->upload(); /* now, not when the player first turns that way */
        Node* n = new Node(m, t, false, true); n->pos = {q->x, 0, q->z}; n->visible = false; wildRoot->add(n); return n; };
      q->ground = add(g, groundM); if (w) { q->sea = add(w, seaM); q->sea->order = 2; } q->state = 2; });
  }, q->level <= 1);
}
static void show(Quad* q, bool on) { if (q->ground) q->ground->visible = on; if (q->sea) q->sea->visible = on; }
static void hideAll(Quad* q) { show(q, false); for (Quad* k : q->kids) if (k) hideAll(k); }
static bool drawQuad(Quad* q, const V& c) {   // true if this square is covered, by itself or by its children
  q->seen = frameNo; ask(q); const double d = q->away(c);
  if (q->level > 0 && d < q->size * (qualityIndex() == 0 ? 0.9 : 1.5) * (q->split ? 1.2 : 1)) {   // once split it stays split a little longer: no flicker at the border
    bool all = true; const double h = q->size / 2; for (int k = 0; k < 4; k++) { if (!q->kids[k]) q->kids[k] = new Quad{q->x + (k & 1) * h, q->z + (k >> 1) * h, h, q->level - 1};
      Quad* s = q->kids[k]; s->seen = frameNo; ask(s); if (s->state < 2) all = false; }
    if (all) { q->split = true; show(q, false); for (Quad* k : q->kids) drawQuad(k, c); return true; }
  }
  q->split = false;
  for (Quad* k : q->kids) if (k) hideAll(k); show(q, true); return q->state == 2;
}
static void prune(Quad* q) { for (Quad*& k : q->kids) if (k) { prune(k); bool leaf = true; for (Quad* s : k->kids) if (s) leaf = false;
  if (leaf && k->state == 2 && frameNo - k->seen > 900) { freeNode(k->ground); freeNode(k->sea); delete k; k = nullptr; } } }

// ================================================================= fresh water
static void buildRivers() {
  for (auto& s : STREAMS) for (size_t at = 0; at < s.size(); at += 24) {
    auto* g = new Geo; int row = 0; const int KK = 9; const size_t end = std::min(s.size(), at + 24); V lo{1e9, 1e9, 1e9}, hi{-1e9, -1e9, -1e9};
    for (size_t k = at; k < end; k++) {
      const Reach& r = s[k]; const double L = hypot(r.bx - r.ax, r.bz - r.az), slope = (r.ay - r.by) / L, sp = riverSpeed(0.62 + 0.11 * (r.aw + r.bw), (r.aw + r.bw) / 2, slope);
        const int steps = std::max(1, (int)ceil(L / 5)), last = k + 1 == end ? steps : steps - 1;
      auto dirAt = [&](size_t q) { const Reach& e = s[std::min(q, s.size() - 1)]; return V{e.bx - e.ax, 0, e.bz - e.az}.normalize(); };
        V d0 = dirAt(k), d1 = dirAt(k + 1), dp = dirAt(k ? k - 1 : 0); d1.add(d0).normalize(); dp.add(d0).normalize();
      for (int i = 0; i <= last; i++) {
        const double t = (double)i / steps, x = lerp(r.ax, r.bx, t), z = lerp(r.az, r.bz, t), y = lerp(r.ay, r.by, t), w = lerp(r.aw, r.bw, t) + 1.6;
          const V d = dp.clone().lerp(d1, t).normalize();
        // The sheet reaches under the banks and its rim dips into them, so that the ground itself draws the waterline.
        for (int c = 0; c < KK; c++) { const int side = c - 4, e = abs(side);
          const double in = w - 1.6, o = (side < 0 ? -1 : 1) * (e == 4 ? in + 2.8 : e == 3 ? in + 0.8 : in * e / 3),
          q = fabs(o) / in, f = std::max(0.03, sp * (1 - 0.65 * q * q)), px = x - d.z * o, pz = z + d.x * o, deep = y - landOnce(px, pz);
          Vtx& v = g->v[g->vert(px, e == 4 ? y - 0.7 : y, pz)]; v.ex[0] = (float)deep; v.ex[1] = (float)(d.x * f); v.ex[2] = (float)(d.z * f); v.ex[3] = (float)f;
            lo = {std::min(lo.x, px), std::min(lo.y, y), std::min(lo.z, pz)}; hi = {std::max(hi.x, px), std::max(hi.y, y), std::max(hi.z, pz)}; }
        if (row++) for (int c = 0; c < KK - 1; c++) { const uint32_t a = (row - 2) * KK + c, b = a + 1, e = (row - 1) * KK + c, h = e + 1; g->tri(a, b, e); g->tri(b, h, e); }
      }
    }
    g->v.shrink_to_fit(); g->i.shrink_to_fit();   // most rivers are never seen, and wait in main memory all the while
    const V c = lo.clone().add(hi).multiplyScalar(0.5); for (auto& v : g->v) { v.p[0] -= (float)c.x; v.p[1] -= (float)c.y; v.p[2] -= (float)c.z; } Node* n = new Node(g, riverM);
      n->pos = c; n->reach = c.distanceTo(hi) + 2; n->order = 2; wildRoot->add(n);
  }
  for (auto& L : LAKES) later([&L] {
    const double w = L.x1 - L.x0 + 32, d = L.z1 - L.z0 + 32, res = std::max(4.0, std::max(w, d) / 160), cx = (L.x0 + L.x1) / 2, cz = (L.z0 + L.z1) / 2;
    // surface: a lake
    auto* g = new Geo(gPlane(w, d, (int)ceil(w / res), (int)ceil(d / res)).rotX(-PI / 2));
    // The sheet is cut off along the rim, where the ground hides it, and never by its own coarse idea of the depth: the ground itself draws the waterline.
    g->each([&](Vtx& v) { double in; if (lakeNear(v.p[0] + cx, v.p[2] + cz, in) != (int)(&L - &LAKES[0])) in = 0;
      v.ex[0] = (float)std::min(3.0, (in - 0.75 * LAKE_EDGE) * 20); v.ex[1] = v.ex[2] = v.ex[3] = 0; });
    const double y = L.y; handOver([=] { Node* n = new Node(g, lakeM); n->pos = {cx, y, cz}; n->reach = hypot(w, d) / 2 + 2; n->order = 2; wildRoot->add(n); });
  });
}

// ================================================================= caves
struct CaveView { Node* g = nullptr; int state = 0; }; static std::vector<CaveView> caveViews;
static Geo* caveMesh(const Cave& c) {
  auto solid = [&](const V& p) { const double sd = -caveSD(c, p); return std::max(sd, (p.y - H(p.x, p.z)) * 0.8); }; auto* g = new Geo(isoMesh(c.lo, c.hi, 0.42, solid));
    std::vector<uint32_t> keep;
  for (size_t k = 0; k + 2 < g->i.size(); k += 3) {   // drop the hillside itself, except round the mouth where the ground mesh was cut away
    V m; for (int e = 0; e < 3; e++) { auto& v = g->v[g->i[k + e]]; m.add({v.p[0], v.p[1], v.p[2]}); } m.multiplyScalar(1 / 3.0); const double h = H(m.x, m.z);
      const bool hill = fabs(m.y - h) < 0.12 && caveSD(c, m) < -0.15;
    if (hill && !mouthCut({m.x, h, m.z})) continue; for (int e = 0; e < 3; e++) keep.push_back(g->i[k + e]);
  }
  g->i = keep; g->each([&](Vtx& v) { const V p{v.p[0], v.p[1], v.p[2]}; const bool out = fabs(p.y - H(p.x, p.z)) < 0.15;
    const double n = fbm(p.x * 0.3 + p.y, p.z * 0.3, 3), damp = c.waterY > -1e8 ? smooth(1.2, 0, p.y - c.waterY) : 0; Color col(0.21 + n * 0.06, 0.18 + n * 0.05, 0.145 + n * 0.04);
    if (v.n[1] > 0.7 && !out) col.lerp(Color(0.13, 0.10, 0.07), 0.6); const Clime k = climeAt(p.x, p.z); if (out) col = groundColour(p.x, p.z, p.y, k, 0); v.c[0] = (float)col.r;
      v.c[1] = (float)col.g; v.c[2] = (float)col.b; v.ex[0] = out ? (float)k.mean : 40; v.ex[1] = out ? (float)k.swing : 0; v.ex[2] = (float)(0.25 + damp * 0.6); v.ex[3] = 0.1f;
      });
  return g;
}
static Geo* paintOn(const Geo& wall, const CaveSite& s) {   // pigment rubbed onto the rock: the wall's own triangles, a few millimetres proud, with the painting laid over them
  auto* g = new Geo; V u; u.crossVectors({0, 1, 0}, s.n).normalize(); V w; w.crossVectors(s.n, u); std::unordered_map<uint32_t, uint32_t> at;
  for (size_t k = 0; k + 2 < wall.i.size(); k += 3) { bool in = true; for (int e = 0; e < 3; e++) { auto& v = wall.v[wall.i[k + e]];
    V d{v.p[0] - s.p.x, v.p[1] - s.p.y, v.p[2] - s.p.z}; if (d.length() > s.size * 1.7 || v.n[0] * s.n.x + v.n[1] * s.n.y + v.n[2] * s.n.z < 0.25) in = false; } if (!in) continue;
    for (int e = 0; e < 3; e++) { const uint32_t i = wall.i[k + e]; if (!at.count(i)) { Vtx v = wall.v[i]; const V d{v.p[0] - s.p.x, v.p[1] - s.p.y, v.p[2] - s.p.z};
      v.uv[0] = (float)(0.5 + d.dot(u) / (2 * s.size)); v.uv[1] = (float)(0.5 - d.dot(w) / (2 * s.size)); for (int a = 0; a < 3; a++) v.p[a] += v.n[a] * 0.012f;
      v.c[0] = v.c[1] = v.c[2] = 1; v.ex[3] = 0; at[i] = (uint32_t)g->v.size(); g->v.push_back(v); } g->i.push_back(at[i]); } }
  return g;
}
static void showCave(int id) {
  const Cave& c = CAVES[id]; caveViews[id].state = 1; later([&c, id] {
    Geo* g = caveMesh(c); std::vector<std::pair<Geo*, int>> art; for (auto& s : c.art) art.push_back({paintOn(*g, s), s.kind}); Geo* pool = nullptr;
    if (c.waterY > -1e8) { const double w = c.hi.x - c.lo.x, d = c.hi.z - c.lo.z, cx = (c.lo.x + c.hi.x) / 2, cz = (c.lo.z + c.hi.z) / 2;
      // surface: a pool in the cave
      pool = new Geo(gPlane(w, d, (int)ceil(w / 0.5), (int)ceil(d / 0.5)).rotX(-PI / 2));
      pool->each([&](Vtx& v) { v.p[0] += (float)cx; v.p[2] += (float)cz; v.p[1] = (float)c.waterY; const V p{v.p[0], c.waterY, v.p[2]};
        v.ex[0] = (float)(H(p.x, p.z) > c.waterY ? -caveSD(c, p) + 0.25 : -1); v.ex[1] = v.ex[2] = v.ex[3] = 0; }); }
    handOver([=, &c] { Node* n = caveViews[id].g = wildRoot->add(new Node); n->add(new Node(g, groundM, true, true)); for (auto& [a, k] : art) {
      Node* q = n->add(new Node(a, artM[k], false, true)); q->order = 1; } if (pool) n->add(new Node(pool, poolM))->order = 2;
      static Geo* shard = own(gCylinder(0.02, 0.07, 0.4, 6).translate(0, 0.16, 0)); for (auto& s : c.gems) for (int k = 0; k < 9; k++) {
        const double a = k * 2.4, t = k ? 0.35 + 0.1 * (k % 4) : 0; V d = s.n.clone().add(V{cos(a) * t, sin(a * 1.7) * t, sin(a) * t}).normalize();
        Node* q = n->add(new Node(shard, gemM[(id + s.kind) % 4], true)); q->pos = s.p.clone().addScaledVector(s.n, -0.05).add(V{cos(a), 0,
        sin(a)}.multiplyScalar(0.05 * k * 0.4)); q->q.setFromUnitVectors(Yax, d); const double sc = k ? 0.4 + 0.11 * (k % 5) : 1.2; q->scale.set(sc, sc, sc); }
      caveViews[id].state = 2; });
  }, true);
}

// ================================================================= the forest near by: every branch and every mass of leaves, able to move
struct Wood { LimbPart l; int slot; int kind; };
struct Copy { int cx, cz; std::vector<Wood> wood; std::vector<Puff> puffs; std::vector<int> slots; std::vector<Bush> bushes; std::vector<Boulder> rocks; std::vector<V> homes;
  Clime clime; double snow;
  uint32_t hue; };
struct ChunkView { Node* g = nullptr; int state = 0, seen = 0; InstSet* forage[(int)Fo::N]{}; Chunk* c = nullptr; }; static std::unordered_map<int, ChunkView> views;
  static int vkey(int x, int z) { return x * 8192 + z; }
Color barkColour(int kind, double v) {   // chosen by eye against photographs: no measured figure for the colour of bark was found (research: real-trees, gaps)
  const Color c = kind == 0 ? Color(0.075, 0.057, 0.042) : kind == 1 ? Color(0.092, 0.081, 0.066) : kind == 2 ? Color(0.105, 0.068, 0.05) : kind == 3 ? Color(0.16, 0.15,
    0.128) : Color(0.42, 0.40, 0.36);
  return Color(c.r * v, c.g * v, c.b * v); }
static void mount(Inst& o, const V& p, const Q& q, const V& s, const Color& c);
// ---- Wood is grown, not glued. A limb is made of straight lengths, because the body touches straight lengths; it is drawn as one curve through them. Each length is
// sent to the card as: its middle, the length itself, and the way the limb heads at each end (the mean of the two lengths that meet there) times its thickness there.
// code says how it is rooted: 0 or more, it follows another length and this is how far along the limb it starts; -r, it grows out of a limb r thick, and a collar swells
// round it; -1000, it stands in the ground and its foot spreads; -2000 - h, a rail of a plank root whose wall reaches h above and below it at the trunk. girth is
// the thickness the bark was laid out for, the same all the way up a limb, so that the bark runs unbroken across the joints.
LimbPart limbOf(const Seg* s, const std::function<void(const Seg*, V&, V&)>& rest) {
  LimbPart w; rest(s, w.a, w.b); const V d = w.b.clone().sub(w.a).normalize(); V pa, pb; w.t0 = w.t1 = d; w.r0 = s->r; w.r1 = s->r * (s->kind == K::Branch ? 0.35 : 0.72);
    w.code = s->grown; w.girth = s->r;
  if (s->prev && s->prev->kind != K::Vine) { rest(s->prev, pa, pb); w.t0 = pb.sub(pa).normalize().add(d).normalize(); double run = 0; const Seg* f = s;
    while (f->prev) { f = f->prev; run += f->len; } w.girth = f->r; w.code = run; }
  if (s->next && s->next->kind != K::Vine) { rest(s->next, pa, pb); w.t1 = pb.sub(pa).normalize().add(d).normalize(); w.r1 = s->next->r; }
  if (s->grown < -1500) w.r1 = w.r0; return w;
}
void limbInst(Inst& o, const LimbPart& w) {
  const V ax = w.b.clone().sub(w.a); const double col[3][4] = {{w.t0.x * w.r0, ax.x, w.t1.x * w.r1, (w.a.x + w.b.x) / 2}, {w.t0.y * w.r0, ax.y, w.t1.y * w.r1, (w.a.y + w.b.y) / 2},
    {w.t0.z * w.r0, ax.z, w.t1.z * w.r1, (w.a.z + w.b.z) / 2}};
  for (int i = 0; i < 12; i++) o.m[i] = (float)col[i / 4][i % 4]; o.c[3] = (float)w.code; o.aux[1] = (float)w.girth;
}
double limbThick(const LimbPart& w, double t) { return limbWidth(t, w.b.distanceTo(w.a), w.r0, w.r1, w.code, 0.75); }
void twigTo(std::vector<Inst>& out, const V& from, const V& to, double r, int slot, double t, int kind, double snow) {
  V ax = to.clone().sub(from); const double L = ax.length(); if (L < 0.02) return; Q q; Inst o;
    mount(o, from.clone().add(to).multiplyScalar(0.5), q.setFromUnitVectors(Yax, ax.divideScalar(L)), {r, L + r, r}, barkColour(kind, 1));
  o.aux[0] = (float)slot; o.aux[1] = (float)t; o.aux[2] = (float)kind; o.aux[3] = (float)snow; out.push_back(o);
}
Mat* linkMat() { static Mat* m = nullptr; if (!m) { m = mat({1, 1, 1}, 0.92); m->leafy = Leafy::Bark; m->wind = 7; m->carve(Relief::Bark, 0.85, 0.02, true); } return m; }
double grassiness(double x, double z, double h, double slope) {
  const double patch = fbm(x * 0.09 + 11, z * 0.09, 2), steep = smooth(0.82, 0.7, slope);
  if (onIsle(x, z)) return smooth(-0.12, 0.23, patch) * smooth(2.4, 3.2, h) * (1 - steep);
  const Clime c = climeAt(x, z, h); const double* w = c.w; const double thick = clamp(w[0] * 0.55 + w[1] * 0.8 + w[2] * 1.0 + w[3] * 0.6 + w[4] * 0.9 + w[5] * 0.35 + w[6] * 0.5,
    0, 1);
  if (FAULT == Fault::EvenGrass) return thick * (1 - 0.8 * treeCover(x, z, c)) * (1 - 0.85 * snowCover(c)) * smooth(-0.25, 0.15, patch) * smooth(2.3, 3, h) * (1 - steep);
  // Light and water set how thick it stands: closed under open sky, thin under trees, thickest on the floor of a hollow. The small patches only roughen that.
  const double open = 1 - 0.85 * treeCover(x, z, c), rich = 0.62 + 0.38 * smooth(-0.35, 0.1, patch), wet = hollowAt(x, z);
  return clamp(thick * open * rich + 0.45 * wet * open * (w[0] + w[1] + w[2] + w[3] + w[4] + 0.6 * w[5]), 0, 1) * (1 - 0.85 * snowCover(c)) * smooth(2.3, 3, h) * (1 - steep);
}
static void mount(Inst& o, const V& p, const Q& q, const V& s, const Color& c) { InstSet t(1); t.set(0, p, q, s); t.color(0, c); o = t.d[0]; }
static InstSet* setOf(std::vector<Inst> v, double rad, double cell = 24) { if (v.empty()) return nullptr; auto* s = new InstSet; s->d = std::move(v); s->buildCells(rad, cell);
  return s; }
// Loose dead leaves and twigs (research note, C61 to C63): they lie where the canopy sheds them and thin out toward the clearings, each patch laid to the slope
// of its own ground; more under trees that drop their leaves at once and keep them for years, few under needles; none on the soaked margin of water,
// which is mud, and none on a slope steep enough to shed them.
static void strew(int cx, int cz, const Clime& clime, double snow, std::vector<Inst>* litter, std::vector<V>* where = nullptr) {
  Dice d((uint32_t)cx * 73856093u ^ (uint32_t)cz * 19349663u ^ 11u); const double* w = clime.w;
  const int fallen = (int)(2400 * (1 - snow) * (1 - 0.85 * w[5]) * (0.8 + 0.5 * w[4]));
  for (int i = 0; i < fallen; i++) { const double x = (cx + d()) * CHUNK, z = (cz + d()) * CHUNK, yaw = d() * TAU, s = d.in(0.8, 1.3), keep = d(), which = d();
    const double v = d.in(0.72, 1.15), warm = d.in(0.86, 1.04), flat = d.in(0.7, 1.15), skew = d.in(0.85, 1.15); double lh;
    if (keep > treeCover(x, z, clime) * 1.3 - 0.2 || !plantable(x, z, lh, 0.5)) continue;
    double in; if (const int l = lakeNear(x, z, in); l >= 0 && lh < LAKES[l].y + 0.16) continue;   /* the mud band round a lake */
    if (where) { where->push_back({x, lh, z}); continue; }
    const V up = V{landH(x - 0.4, z) - landH(x + 0.4, z), 0.8, landH(x, z - 0.4) - landH(x, z + 0.4)}.normalize(); Q turn, lie; turn.setXYZ(0, yaw, 0);
    lie.setFromUnitVectors(Yax, up).multiply(turn); Inst o; mount(o, {x, lh, z}, lie, {s, s * flat, s * skew}, Color(v, v * warm, v * warm * 0.92));
    o.aux[3] = (float)snow; litter[which < 0.5].push_back(o); }
}
int looseLitter(double x, double z, double r, int& onMud) {   // how many patches of it lie within r of here, and how many of those within a hand's height of a lake's level
  int n = 0; onMud = 0; const int x0 = (int)floor((x - r) / CHUNK), x1 = (int)floor((x + r) / CHUNK), z0 = (int)floor((z - r) / CHUNK), z1 = (int)floor((z + r) / CHUNK);
  for (int i = x0; i <= x1; i++) for (int j = z0; j <= z1; j++) { Chunk* c = chunkAt(i, j); if (!c) return -1; std::vector<V> at; strew(i, j, c->clime, snowCover(c->clime),
    nullptr, &at); for (auto& p : at) if (hypot(p.x - x, p.z - z) < r) { n++; double in; const int l = lakeNear(p.x, p.z, in); onMud += l >= 0 && p.y < LAKES[l].y + 0.16; } }
  return n;
}
// Which grass grows where (research note of 2026-12-21 on grass, soil and rain). A plant's growth form follows the country, the light and the water: bunch grasses
// in open, seasonally dry country; turf where it is mild or grazed short; broad-leaved grasses in the shade of forest; wiry tussocks where it is cold or high;
// sedges on wet ground and in the shade of temperate woods; canes on banks and in clearings of the wet tropics. Each kind stands in patches of its own, so a
// meadow is a mosaic, and a plant is larger where the sward is thick, where the ground is damp and in the rains. In the dry season the bunch grasses cure to straw
// from the old blades inwards. Shares, sizes and the part cured are chosen by eye within what the note gives.
// The forms stand for: turf, a short sod-forming sward (no one species; the note has none for it); bunch, red grass and thatching grass (Themeda triandra,
// Hyparrhenia rufa: C1 to C7); forest, basket grass and the broad-leaved Pharus and Leptaspis (C12 to C15), sparse because the floor gets 2 percent of the light
// (C11); wiry, mat-grass and wavy hair-grass (Nardus stricta, Deschampsia flexuosa: C27, C29) and the paramo tussocks (C18); sedge, tussock sedge and great
// wood-rush (Carex stricta, Luzula sylvatica: C19, C34); cane, elephant grass and reed (C8, C31), drawn lower than either grows. Wiry blades are drawn about three
// times as wide as the 1 mm the note gives, or they would be thinner than a dot of the screen. Moss and lichen, which cover the floor of cloud forest and taiga
// (C16, C22 to C24), are not plants here.
struct Tuft { int kind; double scale, full, flower, cured; };
static Tuft tuftAt(double x, double z, double h, double size, Dice& d, double roof = -1) {   /* roof: the cover overhead where it is known, as on the island */
  const Clime c = climeAt(x, z, h); const double* w = c.w;
    const double cover = roof < 0 ? treeCover(x, z, c) : roof, open = 1 - smooth(0.25, 0.7, cover), shade = 1 - open, lush = rainSeason(c);
  double moist = 0; { const Water wa = waterInfo(x, z); ReachHit q; if (wa.y > -1e8 && wa.kind != K::Ocean) moist = smooth(wa.y + 0.9, wa.y + 0.1, h);
    else if (streamQuery(x, z, q, 4)) moist = smooth(4, 0, q.d - q.w) * 0.8; }
  const double dip = roof < 0 && FAULT != Fault::EvenGrass ? hollowAt(x, z) : 0; moist = std::max(moist, 0.9 * dip);
  /* Tall grass has its reasons: water kept near the surface, and the sun. The savanna's own is tall wherever it was not burnt or grazed short this year. */
  const double graze = smooth(0.02, 0.22, fbm(x * 0.0125 - 31, z * 0.0125 + 8, 2)), tall = roof < 0 && FAULT != Fault::EvenGrass ? clamp(std::max(moist * (1 - 0.6 * w[6]),
    (w[2] * 0.9 + w[1] * 0.45 + w[4] * 0.4) * (1 - graze)) * open, 0, 1) : 0;
  const double p1 = fbm(x * 0.07 + 31, z * 0.07, 2), p2 = fbm(x * 0.045 + 77, z * 0.045 + 5, 2), tropic = w[0] + w[1] + w[2], dryness = (w[2] + 0.7 * w[1]) * (1 - smooth(0.2, 0.6,
    lush));
  double p[GRASSES] = {
    open * (w[2] * 0.35 + w[4] + w[6] * 0.5 + w[0] * 0.5 + w[1] * 0.2 + w[3] * 0.3 + w[5] * 0.15) * std::max(0.4 * smooth(0.5, 0.9, w[4]), 1 + 3 * p1),
    open * (w[2] + w[1] * 0.8 + w[4] * 0.12 + w[0] * 0.2) * std::max(0.0, 1 - 3 * p1 + 2 * tall * (1 - w[4])),   /* where it is mild, tall grass is turf left to grow */
    shade * (w[0] + w[1] * 0.7 + w[3] * 0.8 + w[4] * 0.15) + open * w[0] * 0.15,
    w[6] + w[5] * 0.7 + open * (w[3] * 0.6 + w[4] * 0.12),
    moist * 2.5 + w[5] * 0.7 * smooth(0.05, 0.25, p2) + shade * w[4] * 0.5 + w[6] * 0.2,
    open * (w[1] * 0.5 + w[0] * 0.5 + w[2] * 0.15) * std::max(0.0, p2 * 4) + moist * tropic * 1.6 * open};
  double sum = 0; for (double v : p) sum += v; for (double& v : p) if (v < sum * 0.06) v = 0; sum = 0; for (double v : p) sum += v;
  double pick = d() * sum; int kind = 0; for (int k = 0; k < GRASSES; k++) { if (pick < p[k]) { kind = k; break; } pick -= p[k]; kind = k;
    } while (kind > 0 && p[kind] <= 0) kind--;
  const double by[GRASSES] = {1 - 0.4 * w[6], 0.55 + 0.5 * (w[2] + w[1]), 1, 1 - 0.3 * w[6] + 0.5 * w[3], 1 - 0.55 * w[6], 0.7 + 0.3 * (w[0] + w[1])},
    flowers[GRASSES] = {0.25, 0.6, 0.15, 0.4, 0.5, 0.5}, dead[GRASSES] = {0.1 + 0.5 * dryness, 0.15 + 0.75 * dryness, 0.05, 0.3 + 0.3 * w[6], 0.15, 0.2 + 0.4 * dryness};
  Tuft t; t.kind = kind; t.scale = by[kind] * (1 + (kind == 1 ? 0.75 : kind == 0 ? 0.3 + 0.6 * w[4] : kind == 5 ? 0.55 : kind == 4 ? 0.6 : 0.3) * tall) * lerp(0.6, 1.25,
    size) * (0.85 + 0.35 * moist) * (0.88 + 0.12 * lush);
  t.full = clamp((kind == 0 ? 0.8 : 0.6) + 0.4 * d() - 0.2 * shade * (kind != 2), 0.4, 1); t.flower = d() < flowers[kind] ? d.in(0.4, 1) : 0;
    t.cured = clamp(dead[kind] + d.in(-0.15, 0.15), 0, 0.95); return t;
}
static_assert(GRASS_FORMS == GRASSES, "wild.h and foliage.h disagree"); static const double tuftRad[GRASSES] = {0.8, 1.7, 0.8, 0.6, 1.1, 2.7};
// the plants of one piece of country, each kind apart; or, for a test, how many of each kind stand within r of a spot
static void sward(int cx, int cz, const Clime& clime, double snow, std::vector<Inst>* grass, const V* spot = nullptr, double r = 0, int* tally = nullptr) {
  Dice d((uint32_t)cx * 73856093u ^ (uint32_t)cz * 19349663u ^ 23u); const double* w = clime.w; Q q; double h;
  const double thick = (w[0] * 0.8 + w[1] * 1.0 + w[2] * 1.5 + w[3] * 0.8 + w[4] * 1.1 + w[5] * 0.4 + w[6] * 0.55) * (1 - 0.85 * snow); const int N = (int)(19000 * std::min(1.0,
    thick * 1.4)); const double lush = rainSeason(clime);
  Color tint(1, 1, 1); tint.lerp(Color(2.5, 1.55, 0.95), 0.35 * (w[2] + w[1] * 0.6) * (1 - smooth(0.2, 0.6, lush))).lerp(Color(1.5, 1.15, 0.9), w[6] * 0.6 + w[5] * 0.3);
  for (int i = 0; i < N; i++) { const double x = (cx + d()) * CHUNK, z = (cz + d()) * CHUNK, size = d(), yaw = d() * TAU, v = d.in(0.75, 1.2);
    if (!plantable(x, z, h, 0.85) || size > grassiness(x, z, h, 1) * 1.2) continue; const Tuft t = tuftAt(x, z, h, size, d);
    if (tally) { if (hypot(x - spot->x, z - spot->z) < r) tally[t.kind]++, tally[GRASSES] += (int)(t.scale * 100); continue; } Inst o; const double s = t.scale;
    mount(o, {x, h - 0.01, z}, q.setXYZ(0, yaw, 0), {s, s, s}, Color(tint.r * v, tint.g * v, tint.b * v)); o.aux[0] = (float)t.full; o.aux[1] = (float)t.flower;
      o.aux[2] = (float)t.cured; o.aux[3] = (float)snow; grass[t.kind].push_back(o); }
}
// The island's grasses. Where each plant stands is the island's own scatter (scene.cpp), which is the web version's; what stands there is chosen as on the
// mainland, by the light under the island's real crowns and the water nearby. So the island keeps its plants' places and gains their kinds.
// The plants are kept small, and written out in full for the card only while the island is near enough to be seen.
struct IsleSpot { float x, h, z, size, yaw, tone; bool dense; }; struct Blade { float x, h, z, k, yaw; uint8_t tone, full, flower, cured; };
struct IsleSward { std::vector<Blade> at; Node* n = nullptr; }; static std::vector<IsleSpot> isleSpots; static IsleSward isleSward[2][GRASSES];
void isleGrass(double x, double h, double z, double size, double yaw, double tone, bool dense) {
  isleSpots.push_back({(float)x, (float)h, (float)z, (float)size, (float)yaw, (float)tone, dense}); }
static void growIsleGrass() {
  auto byte = [](double v) { return (uint8_t)clamp(v * 255 + 0.5, 0, 255); }; std::unordered_map<int, std::vector<std::array<float, 4>>> leaves;
      /* the island's crowns, by squares of 8 m */
  auto cell = [](double x, double z) { return (int)floor(x / 8) * 4096 + (int)floor(z / 8); };
  for (const TreeAt& t : isleTrees()) for (auto& f : protoOf(t.sp, t.variant).puffs) { const V p = standAt(t, f.p);
    leaves[cell(p.x, p.z)].push_back({(float)p.x, (float)p.y, (float)p.z, (float)(f.r * t.scale)}); }
  auto shadeAt = [&](const IsleSpot& s) { Overhead o; for (int i = -8; i <= 8; i += 8) for (int j = -8; j <= 8; j += 8) if (auto it = leaves.find(cell(s.x + i, s.z + j));
    it != leaves.end()) for (auto& f : it->second) if (f[1] > s.h + 0.2) o.add(f[0] - s.x, f[2] - s.z, f[3]); return o.cover(); };
  for (const IsleSpot& s : isleSpots) { Dice d((uint32_t)(int)floor(s.x * 16) * 73856093u ^ (uint32_t)(int)floor(s.z * 16) * 19349663u ^ 41u);
    const Tuft t = tuftAt(s.x, s.z, s.h, s.size, d, shadeAt(s));
    isleSward[s.dense][t.kind].at.push_back({s.x, s.h - 0.01f, s.z, (float)t.scale, s.yaw, byte(s.tone / 2), byte(t.full), byte(t.flower), byte(t.cured)}); }
  for (int dense = 0; dense < 2; dense++) for (int g = 0; g < GRASSES; g++) { IsleSward& s = isleSward[dense][g]; if (s.at.empty()) continue; s.at.shrink_to_fit();
    Node* n = s.n = scene.add(new Node(swardGeo[g][0], swardM, false, true)); n->visible = false; n->farGeo = swardGeo[g][1]; n->vastGeo = swardGeo[g][2];
      n->lodDist = g ? 9 : 6; n->vastDist = g ? 24 : 16; n->farDist = g ? 85 : 60; n->minQuality = dense ? 2 : 0; }
  isleSpots.clear(); isleSpots.shrink_to_fit();
}
static void tendIsleGrass(const V& cam) {
  const double off = std::max({GRID.x0 - cam.x, cam.x - GRID.x0 - GRID.size, GRID.z0 - cam.z, cam.z - GRID.z0 - GRID.size}); Q q;
  for (int dense = 0; dense < 2; dense++) for (int g = 0; g < GRASSES; g++) { IsleSward& s = isleSward[dense][g]; Node* n = s.n; if (!n) continue;
    const bool want = off < (n->inst ? 160 : 100) && gfxLevel() >= n->minQuality; if (want == (n->inst != nullptr)) continue;
    if (!want) { delete n->inst; n->inst = nullptr; n->visible = false; continue; }
    std::vector<Inst> all; all.reserve(s.at.size()); for (const Blade& b : s.at) { Inst o; const double t = b.tone / 127.5;
      mount(o, {b.x, b.h, b.z}, q.setXYZ(0, b.yaw, 0), {b.k, b.k, b.k}, Color(t, t, t * (dense ? 0.92 : 1)));
      o.aux[0] = b.full / 255.f; o.aux[1] = b.flower / 255.f; o.aux[2] = b.cured / 255.f; o.aux[3] = 0; all.push_back(o); }
    n->inst = setOf(std::move(all), tuftRad[g]); n->inst->lean = true; n->visible = true; }
}
bool grassNear(double x, double z, double r, int* tally) {
  for (int k = 0; k <= GRASSES; k++) tally[k] = 0;
  if (onIsle(x, z)) { for (int g = 0; g < GRASSES; g++) for (const Blade& s : isleSward[0][g].at) if (hypot(s.x - x, s.z - z) < r) tally[g]++; return true;
    }   /* the plants every setting draws */
  const int x0 = (int)floor((x - r) / CHUNK), x1 = (int)floor((x + r) / CHUNK), z0 = (int)floor((z - r) / CHUNK),
    z1 = (int)floor((z + r) / CHUNK); const V spot{x, 0, z};
  for (int i = x0; i <= x1; i++) for (int j = z0; j <= z1; j++) { Chunk* c = chunkAt(i, j); if (!c) return false;
    sward(i, j, c->clime, snowCover(c->clime), nullptr, &spot, r, tally); }
  return true;
}
static void grow(const Copy& c, std::vector<Inst>* grass, std::vector<Inst>& fern, std::vector<Inst>& flower, std::vector<Inst>& reeds,
    std::vector<Inst>* litter) {   // what covers the ground
  Dice d((uint32_t)c.cx * 73856093u ^ (uint32_t)c.cz * 19349663u ^ 5u); const double* w = c.clime.w; Q q;
  sward(c.cx, c.cz, c.clime, c.snow, grass);
  // Reeds: they stand in the shallows and on the soaked edge, never on dry ground, and in stands that leave other stretches of shore bare (research note, C64, C65)
  for (int i = 0; i < 320; i++) { const double x = (c.cx + d()) * CHUNK, z = (c.cz + d()) * CHUNK, s = d.in(1.1, 1.9), yaw = d() * TAU; const Water w = waterInfo(x, z);
    if (w.kind == K::None || w.kind == K::Ocean || fbm(x * 0.06 + 9, z * 0.06, 2) < -0.05) continue;
    const double gh = landRaw(x, z);
    if (w.y - gh > 0.55 || w.y - gh < -0.07) continue; Inst o;
      mount(o, {x, gh - 0.05, z}, q.setXYZ(0, yaw, 0), {s, s * d.in(0.9, 1.3), s}, {1, 1, 1}); reeds.push_back(o); }
  const double lush = rainSeason(c.clime); double h;
  for (int i = 0, n = (int)(200 * (w[0] + w[3] * 1.3 + w[1] * 0.4 + w[4] * 0.6 + w[5] * 0.4) * (1 - c.snow)); i < n; i++) {
    const double x = (c.cx + d()) * CHUNK, z = (c.cz + d()) * CHUNK, s = d.in(0.5, 1.15), yaw = d() * TAU;
      if (!plantable(x, z, h, 0.8) || d() > 0.15 + treeCover(x, z, c.clime)) continue; for (int k = 0; k < 6; k++) {
    const double tone = (0.78 + 0.4 * (yaw * 7.3 - floor(yaw * 7.3))) * (1 - 0.06 * k);
    Inst o; mount(o, {x, h - 0.04, z}, q.setYXZ(-0.5 - 0.07 * (k % 3), yaw + k * 1.05, 0), {s, s * (0.85 + 0.05 * k), s},
      Color(0.62 * tone, 0.62 * tone, 0.5 * tone)); fern.push_back(o); } }   /* shade plants are a deep, dull green, each its own; older fronds duller */
  static const uint32_t HUE[] = {0xff6b9a, 0xffd23f, 0xf4f4ff, 0xb48cff, 0xff8a3d, 0x6a8cff}; const double bloom = smooth(0.2, 0.34, YEAR.year()) * smooth(0.74, 0.6, YEAR.year());
    const int patches = (int)(7 * (w[4] * bloom + w[6] * bloom * 1.6 + w[2] * lush + 0.35 * (w[0] + w[3])) * (1 - c.snow) + d());
  for (int i = 0; i < patches; i++) { const double px = (c.cx + d()) * CHUNK, pz = (c.cz + d()) * CHUNK; const Color col = C(HUE[(int)(d() * 6)]);
    for (int k = 0, n = 10 + (int)(d() * 16); k < n; k++) { const double a = d() * TAU, r = 2.4 * sqrt(d()), s = d.in(0.16, 0.34), yaw = d() * TAU;
    if (!plantable(px + cos(a) * r, pz + sin(a) * r, h, 0.8)) continue; Inst o; mount(o, {px + cos(a) * r, h, pz + sin(a) * r}, q.setXYZ(0, yaw, 0), {s, s, s}, col);
    flower.push_back(o); } }
  strew(c.cx, c.cz, c.clime, c.snow, litter);
}
static void viewChunk(ChunkView& v, Chunk* c) {
  v.state = 1; v.c = c; auto* k = new Copy; k->cx = c->cx; k->cz = c->cz; k->clime = c->clime; k->snow = snowCover(c->clime); k->bushes = c->bushes;
    for (int r : c->rocks) k->rocks.push_back(BOULDERS[r]);
  // read the resting shape now: the physics may move the branches while the picture is being made
  const auto rest = restOf;
  for (size_t i = 0; i < c->bark.size(); i++) { Seg* s = c->bark[i]; k->wood.push_back({limbOf(s, rest), std::max(0, s->slot), i < c->barkKind.size() ? c->barkKind[i] : 1}); }
  for (auto& p : c->puffs) { k->puffs.push_back(p); k->slots.push_back(std::max(0, p.on->slot)); V a, b; rest(p.on, a, b); k->homes.push_back(a.lerp(b, p.t)); }
    const int id = vkey(c->cx, c->cz), serial = c->serial;
  later([k, id, serial] {
    std::vector<Inst> bark, puff[(int)Lf::N], shrub[(int)Lf::N], rock, grass[GRASSES], fern, flower, twigs, links, reeds, litter[2]; Q q; Dice d((uint32_t)serial);
    for (auto& w : k->wood) { Inst o{}; const Color bc = barkColour(w.kind, 1);   /* one bark to a tree, not a shade to each length of it */
      limbInst(o, w.l); o.c[0] = bc.r; o.c[1] = bc.g; o.c[2] = bc.b; o.aux[0] = (float)w.slot; o.aux[2] = (float)w.kind; o.aux[3] = (float)k->snow; bark.push_back(o); }
    for (size_t i = 0; i < k->puffs.size(); i++) { auto& p = k->puffs[i]; if (p.bare > 0.45) { Inst o; const PuffPose po = puffPose(p.axis, p.flat, p.spin, p.r);
      mount(o, k->homes[i].clone().sub(po.root), po.q, po.s, {1, 1, 1}); d();
      o.aux[0] = (float)k->slots[i]; o.aux[1] = (float)p.t; o.aux[3] = (float)k->snow; twigs.push_back(o); }
      const double keep = 1 - p.bare; if (keep < 0.08) continue; const double s = p.r * (0.55 + 0.45 * keep); Inst o;
      const PuffPose po = puffPose(p.axis, p.flat, p.spin, s); mount(o, k->homes[i].clone().sub(po.root), po.q, po.s, p.tint); o.aux[0] = (float)k->slots[i]; o.aux[1] = (float)p.t;
        o.aux[3] = (float)k->snow;
      puff[(int)p.leaf].push_back(o); }
    for (auto& b : k->bushes) { const Lf l = b.kind == 1 ? Lf::Glossy : b.kind == 0 ? Lf::Broad : Lf::Needle; const double v = d.in(0.8, 1.2), yaw = d() * TAU;
      Color c = b.kind == 2 ? C(0x5a4a3c) : b.kind == 3 ? C(0x33493a) : b.kind == 1 ? C(0x3f5f2c) : C(0x55692f).lerp(C(0x6f6a33), d() * 0.5); c.scale(v); Inst o;
      mount(o, {b.p.x, b.p.y + b.h * 0.42, b.p.z}, q.setXYZ(0, yaw, 0), {b.r * 1.15, b.h * 0.62, b.r * 1.15}, c); o.aux[3] = (float)k->snow; shrub[(int)l].push_back(o);
        const V r1 = V{b.p.x, b.p.y + b.h * 0.42, b.p.z}.add(V{0, -0.55 * b.h * 0.62, 0}.applyQuaternion(q));
      // stems from the ground
      for (int s = 0; s < 3; s++) { const double an = yaw + s * 2.1; twigTo(links, {b.p.x + cos(an) * b.r * 0.12, b.p.y - 0.05, b.p.z + sin(an) * b.r * 0.12}, r1, 0.022, 0, 0, 1,
        k->snow); }
      const double a2 = yaw + 1.9, off = b.r * 0.3; c.scale(0.85); mount(o, {b.p.x + cos(a2) * off, b.p.y + b.h * 0.3, b.p.z + sin(a2) * off}, q.setXYZ(0, a2, 0), {b.r * 0.95,
      b.h * 0.42, b.r * 0.95}, c); o.aux[3] = (float)k->snow; shrub[(int)l].push_back(o); twigTo(links, b.p, V{b.p.x + cos(a2) * off, b.p.y + b.h * 0.3,
        b.p.z + sin(a2) * off}.add(V{0, -0.55 * b.h * 0.42, 0}.applyQuaternion(q)), 0.02, 0, 0, 1, k->snow); }
    for (auto& b : k->rocks) { const double v = d.in(0.75, 1.15); Inst o; mount(o, b.c, b.q, {b.r, b.r, b.r}, Color(0.27 * v, 0.255 * v, 0.23 * v)); o.aux[3] = (float)k->snow;
      rock.push_back(o); }
    grow(*k, grass, fern, flower, reeds, litter); struct Part { InstSet* s; Geo *g, *f, *vast; Mat* m; double lod, lod2, far_; bool cast; int minQ; double morph; };
      auto parts = std::make_shared<std::vector<Part>>();
    parts->push_back({setOf(std::move(bark), 1.4, 10), barkNear, barkGeo, nullptr, barkM, 8, 1e9, 1e9, true, 0}); for (int l = 0; l < (int)Lf::N; l++) {
      parts->push_back({setOf(std::move(puff[l]), 1.2, 12), puffGeo[l][0], puffGeo[l][1], puffGeo[l][2], puffM, 9, 28, 1e9, true, 0, DETAIL});
      parts->push_back({setOf(std::move(shrub[l]), 1.2, 12), puffGeo[l][0], puffGeo[l][1], puffGeo[l][2], puffFarM, 10, 24, 1e9, true, 0, 1e9}); }
    parts->push_back({setOf(std::move(links), 1.4, 12), barkNear, barkGeo, nullptr, linkMat(), 6, 1e9, 1e9, true, 0});
      parts->push_back({setOf(std::move(reeds), 1.2), reedGeo, nullptr, nullptr, grassM, 0, 1e9, 90, false, 0});
    parts->push_back({setOf(std::move(twigs), 1.2, 12), twigGeo, twigFar, nullptr, twigM, 14, 1e9, 1e9, true, 0});
    parts->push_back({setOf(std::move(rock), 1.2), rockGeo, rockFar, nullptr, rockM, 40, 1e9, 1e9, true, 0});
    for (int g = 0; g < GRASSES; g++) { InstSet* s = setOf(std::move(grass[g]), tuftRad[g], 8); if (s) s->lean = true;
      parts->push_back({s, swardGeo[g][0], swardGeo[g][1], swardGeo[g][2], swardM, g ? 7.0 : 5.0,
      g ? 24.0 : 16.0, g ? 85.0 : 60.0, false, 0}); }   /* turf is short: its blades are drawn nearer in than the tall grasses */
      parts->push_back({setOf(std::move(fern), 1.2), fernGeo, nullptr, nullptr, fernM, 0, 1e9, 1e9, true, 0});
    for (int v = 0; v < 2; v++) { InstSet* s = setOf(std::move(litter[v]), 0.9, 12); if (s) s->lean = true;   /* nothing reads the patches again once the card has them */
      parts->push_back({s, litterGeo[v], litterFar[v], nullptr, litterM, 9, 1e9, 26, false, 1}); }
      parts->push_back({setOf(std::move(flower), 1), flowerGeo, nullptr, nullptr, flowerM, 0, 1e9, 1e9, false, 0});
    const V mid{(k->cx + 0.5) * CHUNK, 0, (k->cz + 0.5) * CHUNK}; delete k;
    handOver([=] { auto& v = views[id]; Node* g = v.g = wildRoot->add(new Node); for (auto& p : *parts) { if (!p.s) continue; Node* n = g->add(new Node(p.g, p.m, p.cast, true));
      n->inst = p.s; n->farGeo = p.f; n->vastGeo = p.vast; n->lodDist = p.lod; n->vastDist = p.lod2; n->farDist = p.far_; n->minQuality = p.minQ; n->morph = p.morph > 0;
        n->morphEnd = p.morph; }
      for (int f = 0; f < (int)Fo::N; f++) { int n = 0; for (auto& q : v.c->forage) n += (int)q.kind == f; if (!n) continue; auto* s = v.forage[f] = new InstSet(n);
        s->dynamic = true; const bool herb = f >= (int)Fo::Bitterleaf; Node* q = g->add(new Node(herb ? herbGeo[f - (int)Fo::Bitterleaf] : fruitGeo[f], herb ? herbM : fruitM[f],
        true, true)); q->inst = s; } v.state = 2; (void)mid; });
  });
}
static void showForage(ChunkView& v) {   // picked fruit is gone until it has grown back
  int at[(int)Fo::N]{}; Q q; for (auto& f : v.c->forage) { InstSet* s = v.forage[(int)f.kind]; if (!s) continue; const int i = at[(int)f.kind]++; if (f.gone > 0) { s->zero(i);
    s->dirty = true; continue; } s->set(i, f.p, q.setXYZ(0, f.p.x * 7, 0), {1, 1, 1}); s->dirty = true; }
}
static void dropView(ChunkView& v) { if (!v.g) return; for (Node* n : v.g->kids) { delete n->inst; delete n; } wildRoot->remove(v.g); delete v.g; v = ChunkView{}; }

// ================================================================= the forest far away: whole trees as single shapes
static Geo *farTree[(int)Sp::N * VARIANTS][3], *bareTree[(int)Sp::N * VARIANTS]; static InstSet *farSet[(int)Sp::N * VARIANTS][3], *bareSet[(int)Sp::N * VARIANTS];
static Geo bakeTree(const Proto& p, int lod, bool bare) {
  Geo g; Q q; const Color wc = barkColour(barkOf(p.sp), 1); auto keep = [](Vtx& v) { v.ex[3] = 2; }; const Geo tube = gCylinder(0.72, 1, 1, lod == 0 ? 6 : 4, 1, true),
    tubeFoot = gCylinder(0.72, 1, 1, lod == 0 ? 8 : 5, 3, true);
  for (auto& s : p.segs) { if (s.kind == K::Vine || (!bare && lod > 0 && s.kind == K::Branch) || (s.kind == K::Branch && s.r < (bare ? 0.03 : 0.09)) || (lod == 2
    && ((s.parent <= -2 && s.r < 0.12) || s.plank))) continue; V d = s.b.clone().sub(s.a); const double L0 = d.length();
      const bool foot = (s.parent == -1 || s.parent == -2) && s.prev < 0 && !s.plank; Geo t = foot ? tubeFoot : tube;
    /* as thick as it will be drawn limb by limb (limbThick), with the same spreading foot and the same thin plank roots */
    const double deep = foot ? 0.8 : 0; const V from = s.a.clone().addScaledVector(d, -deep / L0); d = s.b.clone().sub(from); const double L = L0 + deep;
        /* the foot runs on into the soil */
    LimbPart w{from, s.b, d, d, s.r, s.r * (s.plank ? 1 : s.kind == K::Branch ? 0.35 : 0.72), s.plank ? -2000.0 : foot ? -1000.0 - deep * 100 : 0.0, s.r};
    const double low = limbFoot(w.code, s.r, L);
      for (auto& o : p.segs) if (o.prev == (int)(&s - p.segs.data())) w.r1 = o.r;
    d.divideScalar(L); V up = V{0, 1, 0}.addScaledVector(d, -d.y); up.normalize();
    t.each([&](Vtx& v) { const double tt = v.p[1] + 0.5, at = !foot ? tt : tt < 1 / 3.0 ? tt * 3 * low : lerp(low, 1.0,
      (tt - 1 / 3.0) * 1.5), r = limbThick(w, at) / lerp(1.0, 0.72, tt); v.p[0] = (float)(v.p[0] * r); v.p[2] = (float)(v.p[2] * r); v.p[1] = (float)((at - 0.5) * L); });
    const V c = from.clone().add(s.b).multiplyScalar(0.5); q.setFromUnitVectors(Yax, d);
    t.each([&](Vtx& v) { V a{v.p[0], v.p[1], v.p[2]}, n{v.n[0], v.n[1], v.n[2]}; a.applyQuaternion(q);
      if (s.plank) { V along = d.clone().multiplyScalar(a.dot(d)); V o = a.clone().sub(along); const V u = up.clone().multiplyScalar(o.dot(up));
        V sd = o.sub(u); const double a1 = sd.length();
          a = along.add(u.clone().multiplyScalar(lerp(1.0, s.plank / s.r, a.dot(d) / L + 0.5))).add(sd.multiplyScalar(std::min(2.5, s.r / std::max(a1, 1e-9)))); } a.add(c);
            n.applyQuaternion(q); v.p[0] = (float)a.x; v.p[1] = (float)a.y;
      v.p[2] = (float)a.z; v.n[0] = (float)n.x; v.n[1] = (float)n.y; v.n[2] = (float)n.z;
        const double dk = foot || s.plank ? 1 - 0.4 * (s.plank ? 0.55 : exp(-std::max(a.y, 0.0) / 0.9)) : 1;   /* the damp foot, as the shader darkens it */
      v.c[0] = (float)(wc.r * dk); v.c[1] = (float)(wc.g * dk); v.c[2] = (float)(wc.b * dk); }); t.each(keep);
        g.append(t); }
  if (bare) { const Geo tw = twigBall(1); size_t nb = 0; for (auto& f : p.puffs) { Geo b = tw; b.each(keep);
    const PuffPose po = puffPose(f.axis, f.flat, puffLook(p.sp, p.variant, nb++).yaw, f.r);
      const V at = f.p.clone().addScaledVector(f.axis, -0.5 * f.r).sub(po.root);
        b.scale(po.s.x, po.s.y, po.s.z).each([&](Vtx& v) { V a{v.p[0], v.p[1], v.p[2]}, n{v.n[0], v.n[1], v.n[2]};
        a.applyQuaternion(po.q).add(at); n.applyQuaternion(po.q); v.p[0] = (float)a.x; v.p[1] = (float)a.y; v.p[2] = (float)a.z; v.n[0] = (float)n.x; v.n[1] = (float)n.y;
        v.n[2] = (float)n.z; }); g.append(b); } return g;
    } const Lf leaf = SPECIES[(int)p.sp].leaf; static const Geo spray = farSpray(); size_t k = 0, nth = 0;
  V heart; double mass = 0, low = 1e9, top = -1e9; for (auto& f : p.puffs) { heart.addScaledVector(f.p, f.r); mass += f.r; low = std::min(low, f.p.y); top = std::max(top, f.p.y); }
  if (mass > 0) heart.divideScalar(mass); heart.y = lerp(low, heart.y, 0.6);
  for (auto& f : p.puffs) { const double r = f.r; const PuffLook look = puffLook(p.sp, p.variant, nth++); if (lod == 2 && (k++ % 3 || r < 0.5)) continue; Geo b;
    b = lod == 0 ? *puffGeo[(int)leaf][3] : spray; if (lod == 1) k++;
    const double deep = 0.72 + 0.28 * clamp((f.p.y - low) / std::max(1.0, top - low), 0, 1);   /* the lower and inner leaves stand in the shade of the rest */
    /* sized, then turned and shaded exactly as viewChunk turns and shades the same mass leaf by leaf; the way each corner slides (ex) turns with it */
    const PuffPose po = puffPose(f.axis, f.flat, look.yaw, r * (lod == 2 ? 1.7 : 1)); const Q ql = po.q; const double sx = po.s.x, sy = po.s.y, sz = po.s.z;
    const V at = f.p.clone().addScaledVector(f.axis, -0.5 * r).sub(po.root);
    b.scale(sx, sy, sz).each([&](Vtx& v) { V a{v.p[0], v.p[1], v.p[2]}, n{v.n[0], v.n[1], v.n[2]}, e{v.ex[0] * sx, v.ex[1] * sy, v.ex[2] * sz}; a.applyQuaternion(ql);
      n.applyQuaternion(ql); e.applyQuaternion(ql); v.p[0] = (float)a.x; v.p[1] = (float)a.y; v.p[2] = (float)a.z; v.n[0] = (float)n.x; v.n[1] = (float)n.y;
      v.n[2] = (float)n.z; v.ex[0] = (float)e.x; v.ex[1] = (float)e.y; v.ex[2] = (float)e.z; for (float& c : v.c) c = (float)(c * look.shade * (lod ? deep : 1));
      if (lod) { V o = a.clone().add(at).sub(heart); if (o.lengthSq() > 0.01) { o.normalize(); n.multiplyScalar(0.45).addScaledVector(o, 0.7).normalize();
        v.n[0] = (float)n.x; v.n[1] = (float)n.y; v.n[2] = (float)n.z; } } });
    b.translate(at.x, at.y, at.z); g.append(b); }
  return g;
}
struct FarChunk { int cx = 0, cz = 0, state = 0, seen = 0; V mid; double reach = 0, fall = 0; std::vector<std::pair<int, Inst>> trees; };
  static std::unordered_map<int, FarChunk> farChunks;
static void askFar(FarChunk& f) {
  f.state = 1; const int cx = f.cx, cz = f.cz; later([cx, cz] {
    auto list = plantTrees(cx, cz); const Clime c = climeAt((cx + 0.5) * CHUNK, (cz + 0.5) * CHUNK); const double snow = snowCover(c), fall = leafFall(c), turn = leafTurn(c);
      std::vector<std::pair<int, Inst>> out; V lo{1e9, 1e9, 1e9}, hi{-1e9, -1e9, -1e9}; Q q;
    for (auto& t : list) { const Species& s = SPECIES[(int)t.sp]; const Color g = treeTint(s, t.tint, turn); Inst o;
      mount(o, t.p, q.setXYZ(0, t.yaw, 0), {t.scale, t.scale, t.scale}, g); o.aux[3] = (float)snow;
      { const double cy = cos(t.yaw), sy = sin(t.yaw), k = t.scale * t.wide, m[12] = {cy * k, t.lx * t.scale, sy * k, t.p.x, 0, t.scale, 0, t.p.y, -sy * k, t.lz * t.scale, cy * k,
        t.p.z};
        for (int i = 0; i < 12; i++) o.m[i] = (float)m[i]; }   /* standAt in forest.h, as a matrix */
      const Proto& pr = protoOf(t.sp, t.variant); const double wd = pr.spread * t.scale * t.wide + 2 + hypot(t.lx, t.lz) * pr.h * t.scale, tall = pr.h * t.scale + 3;
      out.push_back({((int)t.sp * VARIANTS + t.variant) * (s.shed * fall > 0.7 ? -1 : 1) - (s.shed * fall > 0.7 ? 1 : 0), o});
      lo = {std::min(lo.x, t.p.x - wd), std::min(lo.y, t.p.y), std::min(lo.z, t.p.z - wd)};
        hi = {std::max(hi.x, t.p.x + wd), std::max(hi.y, t.p.y + tall), std::max(hi.z, t.p.z + wd)}; }
    handOver([=, out = std::move(out)] { farNews = true; auto& f = farChunks[vkey(cx, cz)]; f.trees = out; f.mid = lo.clone().add(hi).multiplyScalar(0.5);
      f.reach = out.empty() ? 0 : f.mid.distanceTo(hi); f.state = 2; });
  });
}
// The shape of a kind of tree far away is made the first time one is wanted, on another thread. Until it is ready the nearest shape there is stands in for it.
static uint8_t farMade[(int)Sp::N * VARIANTS][4];
static InstSet* farShape(int k, int l) {   // l: 0..2 near to far, 3 without leaves
  auto at = [&](int i) { return i == 3 ? bareSet[k] : farSet[k][i]; };
  if (!farMade[k][l]) { farMade[k][l] = 1; later([k, l] { auto g = std::make_shared<Geo>(bakeTree(protoOf((Sp)(k / VARIANTS), k % VARIANTS), l == 3 ? 1 : l, l == 3));
    handOver([k, l, g] { Geo* o = own(std::move(*g)); (l == 3 ? bareTree[k] : farTree[k][l]) = o; InstSet* set = new InstSet; set->dynamic = true;
      Node* n = wildRoot->add(new Node(o, treeM, l == 0, true)); n->inst = set; (l == 3 ? bareSet[k] : farSet[k][l]) = set; farNews = true; }); }, true); }
  if (at(l) || l == 3) return at(l); for (int d = 1; d < 3; d++) { if (l - d >= 0 && at(l - d)) return at(l - d); if (l + d < 3 && at(l + d)) return at(l + d); } return nullptr;
}
static void drawFar(const V& cam) {
  { static V at{1e9, 0, 0}, look; static int age = 0; const V f = V{0, 0, -1}.applyQuaternion(camQ);   // the list only needs making again when the view has really changed
    if (!farNews && at.distanceTo(cam) < 4 && f.dot(look) > 0.96 && ++age < 60) return; farNews = false; at = cam; look = f; age = 0; }
  const int q = qualityIndex(), R_ = (int)((q >= 2 ? 900 : q == 1 ? 600 : 260) / CHUNK), x = (int)floor(cam.x / CHUNK), z = (int)floor(cam.z / CHUNK);
    for (auto& a : farSet) for (InstSet* s : a) if (s) s->d.clear(); for (InstSet* s : bareSet) if (s) s->d.clear();
  V fwd = V{0, 0, -1}.applyQuaternion(camQ); static int ring = 0; int asked = 0;
  for (int i = -R_; i <= R_; i++) for (int j = -R_; j <= R_; j++) {
    if (i * i + j * j > R_ * R_) continue; auto& f = farChunks[vkey(x + i, z + j)]; if (!f.state) { f.cx = x + i; f.cz = z + j; const double d = hypot(i, j);
      if (d <= ring * 0.5 + 2 && asked < 24) { askFar(f); asked++; } continue; } if (f.state < 2 || f.trees.empty()) continue;
    if (auto it = views.find(vkey(x + i, z + j)); it != views.end() && it->second.state == 2 && it->second.g->visible) continue;
    const V to = f.mid.clone().sub(cam); const double d = to.length(); if (to.dot(fwd) < -f.reach - 60) continue; const double near_ = d - f.reach;
      const int lod = near_ < (q >= 2 ? 95 : 55) ? 0 : near_ < (q >= 2 ? 330 : 200) ? 1 : 2;
    for (auto& [k, o] : f.trees) if (InstSet* s = k < 0 ? farShape(-k - 1, 3) : farShape(k, lod)) s->d.push_back(o);
  }
  if (const int full = R_ * 2 + 2; ring < full) { if (!asked && busy < 6) ring++; if (FAULT != Fault::BareStart) farNews = true; }   /* look again next frame, not in a second */
  for (auto& a : farSet) for (InstSet* s : a) if (s) s->dirty = true;
    for (InstSet* s : bareSet) if (s) s->dirty = true;
  if (farChunks.size() > 9000) for (auto it = farChunks.begin(); it != farChunks.end();) if (it->second.state == 2 && std::max(abs(it->second.cx - x),
    abs(it->second.cz - z)) > R_ * 2) it = farChunks.erase(it); else ++it;
}

// ================================================================= limbs that have come down
static std::vector<Node*> fallNodes;
static void showFallen() {
  while (fallNodes.size() < FALLEN.size()) { Node* n = wildRoot->add(new Node); n->add(new Node(barkGeo, fallM, true, true)); for (int k = 0; k < 8; k++) {
    Mat* m = leafyMat(0.7, 0, Leafy::Leaf); m->color = C(0x35702a); n->add(new Node(puffGeo[0][0], m, true, true)); } fallNodes.push_back(n); }
  for (size_t i = 0; i < fallNodes.size(); i++) { Node* n = fallNodes[i]; n->visible = i < FALLEN.size(); if (!n->visible) continue; auto& f = FALLEN[i]; n->pos = f.x; n->q = f.q;
    n->kids[0]->scale.set(f.r, f.len, f.r); for (size_t k = 0; k < 8; k++) { Node* p = n->kids[k + 1]; p->visible = k < f.puffs.size(); if (p->visible) { p->pos = f.puffs[k].p;
    const double r = f.puffs[k].r; p->scale.set(r, r * 0.84, r); } } }
}

// ================================================================= paintings, as people made them: blown and rubbed red and brown earth, charcoal, and blood
static void beast(Canvas& g, double x, double y, double s, Ink c, int kind) {
  auto P_ = [&](double a, double b) { return D2D1_POINT_2F{(float)(x + a * s), (float)(y + b * s)}; }; g.ellipse(x, y, s * 0.52, s * 0.25, c);
    g.ellipse(x - s * 0.3, y - s * 0.09, s * 0.25, s * 0.23, c); g.ellipse(x - s * 0.72, y - s * 0.13, s * 0.18, s * 0.1, c, 0.35);
    g.stroke({P_(-0.35, -0.1), P_(-0.66, -0.16)}, s * 0.2, c);
  for (double l : {-0.38, -0.24, 0.26, 0.4}) g.stroke({P_(l, 0.12), P_(l + (l < 0 ? -0.05 : 0.04), 0.36), P_(l + (l < 0 ? -0.02 : 0.1), 0.58)}, s * 0.065, c);
    g.stroke({P_(0.5, -0.08), P_(0.64, 0.14)}, s * 0.035, c);
  if (kind == 0) for (int k : {0, 1}) g.stroke({P_(-0.68 + k * 0.08, -0.2), P_(-0.62 + k * 0.1, -0.46), P_(-0.46 + k * 0.12, -0.62)}, s * 0.03, c);
    else if (kind == 1) g.stroke({P_(-0.7, -0.2), P_(-0.84, -0.36), P_(-0.76, -0.46)}, s * 0.045, c); else g.stroke({P_(0.5, -0.08), P_(0.8, -0.2), P_(0.95, -0.05)}, s * 0.05, c);
}
static void hand(Canvas& g, double x, double y, double s, double a, Ink c) { g.xform(x, y, a); g.ellipse(0, 0, s * 0.3, s * 0.34, c); for (int k = 0; k < 4; k++) {
  const double f = -0.32 + k * 0.21, l = k == 1 || k == 2 ? 0.78 : 0.66; g.stroke({{(float)(f * s * 0.7), (float)(-0.2 * s)}, {(float)(f * s * 1.15), (float)(-l * s)}}, s * 0.145,
  c); } g.stroke({{(float)(0.2 * s), (float)(0.05 * s)}, {(float)(0.56 * s), (float)(-0.24 * s)}}, s * 0.15, c); g.resetXform(); }
static void man(Canvas& g, double x, double y, double s, Ink c) { auto P_ = [&](double a, double b) { return D2D1_POINT_2F{(float)(x + a * s), (float)(y + b * s)}; };
  g.ellipse(x, y - s * 0.5, s * 0.1, s * 0.11, c); g.stroke({P_(0, -0.4), P_(0.02, 0.02)}, s * 0.09, c); g.stroke({P_(0.02, 0), P_(-0.2, 0.5)}, s * 0.06, c);
  g.stroke({P_(0.02, 0), P_(0.24, 0.46)}, s * 0.06, c); g.stroke({P_(0, -0.3), P_(-0.3, -0.36)}, s * 0.045, c); g.stroke({P_(0, -0.3), P_(0.24, -0.12)}, s * 0.045, c);
  g.stroke({P_(-0.62, -0.5), P_(0.28, -0.16)}, s * 0.022, c); }
// flaked away over thousands of years
static void weather(Tex* t, uint32_t seed) { for (int y = 0; y < t->h; y++) for (int x = 0; x < t->w; x++) { uint8_t& a = t->px[((size_t)y * t->w + x) * 4 + 3];
  const double n = fbm(x * 0.045 + seed, y * 0.045, 4), f = fbm(x * 0.4 + seed, y * 0.4, 2), edge = smooth(1, 0.8, hypot(x * 2.0 / t->w - 1, y * 2.0 / t->h - 1));
  a = (uint8_t)(a * clamp(0.78 + n * 0.9 + f * 0.35, 0, 1) * edge); } }
static void buildPaintings() {
  const Ink ochre = hex(0x8e3b1c, 0.9), brown = hex(0x5a3018, 0.9), coal = hex(0x1d1612, 0.85), blood = hex(0x6a1410, 0.9); Dice d(99); Tex* t[3];
  t[0] = makeTex(512, 512, [&](Canvas& g) { for (int k = 0; k < 9; k++) { const double x = d.in(110, 400), y = d.in(130, 400), a = d.in(-0.6, 0.6), s = d.in(62, 84);
    const Ink c = k % 4 == 3 ? blood : k % 3 == 1 ? brown : ochre; hand(g, x, y, s, a, c); } for (int k = 0; k < 40; k++) { const double x = d.in(90, 420), y = d.in(90, 420);
    g.ellipse(x, y, 5, 5, ochre); } });
  t[1] = makeTex(512, 512, [&](Canvas& g) { beast(g, 210, 170, 120, ochre, 0); beast(g, 350, 290, 130, brown, 1); beast(g, 170, 350, 92, coal, 0);
    beast(g, 330, 130, 66, blood, 0); for (int k = 0; k < 7; k++) g.stroke({{(float)(120 + k * 12), 430.f}, {(float)(124 + k * 12), 455.f}}, 5, ochre); });
  t[2] = makeTex(512, 512, [&](Canvas& g) { beast(g, 220, 230, 150, brown, 2); for (int k = 0; k < 5; k++) { const double x = 350 + (k % 2) * 46, y = 150 + k * 58;
    man(g, x, y, 66, k % 2 ? blood : ochre); } std::vector<D2D1_POINT_2F> sp; for (int k = 0; k < 60; k++) { const double a = k * 0.3, r = 4 + k * 0.75;
    sp.push_back({(float)(160 + cos(a) * r), (float)(390 + sin(a) * r)}); } g.stroke(sp, 6, blood); for (int k = 0; k < 16; k++) {
    const double x = d.in(100, 330), y = d.in(95, 130); g.ellipse(x, y, 6, 5, ochre); } });
  for (int k = 0; k < 3; k++) { weather(t[k], k * 31 + 5); Mat* m = artM[k] = mat({1, 1, 1}, 0.95); m->map = t[k]; m->transparent = true; m->depthWrite = false; gfxKeep(t[k]); }
}

// ================================================================= set up, and every frame
static Mat* water(double kAbs, V tint, bool ocean) { Mat* m = new Mat; m->type = Shade::Water; m->transparent = true; m->dbl = true; m->kAbs = kAbs;
  m->tint = tint; m->ocean = ocean; return m; }
void buildLeafShapes() {
  for (int l = 0; l < (int)Lf::N; l++) for (int k = 0; k < 4; k++) puffGeo[l][k] = own(leafPuff((LeafKind)l, k));
  barkGeo = own(gCylinder(0.72, 1, 1, 12, 3)); barkNear = own(gCylinder(0.72, 1, 1, 56, 34)); fernGeo = own(fernFrond()); flowerGeo = own(flowerPlant()); for (int k = 0; k < 5;
    k++) herbGeo[k] = own(herbPlant(k));
    auto stone = [](int detail) { Geo g = gIco(detail); g.each([](Vtx& v) { const double k = stoneForm(V{v.p[0], v.p[1], v.p[2]}.normalize());
    for (float& c : v.p) c = (float)(c * k); v.n[0] = v.n[1] = v.n[2] = 0; }); g.normals(); return g; }; rockGeo = own(stone(4)); rockFar = own(stone(1));
  auto fruit = [](double r, double tall) { Geo g = gSphere(r, 12, 9).scale(1, tall, 1); g.append(gCylinder(r * 0.1, r * 0.1, r * 0.8, 5).translate(0, r * tall * 1.2, 0));
    return g; }; fruitGeo[0] = own(fruit(0.035, 1)); fruitGeo[1] = own(fruit(0.055, 1.35)); fruitGeo[2] = own(fruit(0.018, 1)); { Geo cone; for (int i = 0; i < 46; i++) {
    const double a = i * 2.4, t = i / 46.0, r = 0.034 * sin(PI * (0.12 + 0.8 * t)); addLeaf(cone, {cos(a) * r * 0.5, t * 0.1, sin(a) * r * 0.5}, V{cos(a), 0.75,
    sin(a)}.normalize(), {-sin(a), 0, cos(a)}, 0.03, 0.024, 0.005, 0.004, {1, 1, 1}, 1); } fruitGeo[3] = own(cone.normals()); }
}
void buildWild() {
  wildRoot = scene.add(new Node); reedGeo = own(reedClump());
  for (int v = 0; v < 2; v++) { litterGeo[v] = own(litterPatch(0, v)); litterFar[v] = own(litterPatch(1, v)); } litterM = leafyMat(0.92, 8, Leafy::Leaf);
  twigGeo = own(twigBall(0)); twigFar = own(twigBall(1)); twigM = leafyMat(0.9, 4, Leafy::Bark); groundM = mat({1, 1, 1}, 0.95); groundM->type = Shade::Ground;
    groundM->vcol = true; barkM = mat({1, 1, 1}, 0.92); barkM->leafy = Leafy::Bark; barkM->carve(Relief::Bark, 0.85, 0.045); barkM->wind = 5; puffM = leafyMat(0.7, 4, Leafy::Leaf);
    puffFarM = leafyMat(0.7, 2, Leafy::Leaf); treeM = leafyMat(0.8, 6, Leafy::Leaf);
  swardM = leafyMat(0.8, 1, Leafy::Leaf); swardM->anim = 4; for (int g = 0; g < GRASSES; g++) for (int l = 0; l < 3; l++) swardGeo[g][l] = own(grassPlant(g, l)); growIsleGrass();
  grassM = leafyMat(0.8, 1, Leafy::Leaf); fernM = leafyMat(0.8, 1, Leafy::Leaf); flowerM = leafyMat(0.7, 1, Leafy::Leaf); herbM = leafyMat(0.6, 1, Leafy::Leaf);
    rockM = mat({1, 1, 1}, 0.9); rockM->leafy = Leafy::Rock; rockM->carve(Relief::Stone, 0.55, 0.08); fallM = mat({0.2, 0.155, 0.115}, 0.92); fallM->leafy = Leafy::Bark;
      fallM->carve(Relief::Bark, 0.85, 0.04, true);
    const uint32_t FC[] = {0x6a2a4a, 0xe0932e, 0x7a1630, 0x6b4a2a}; for (int k = 0; k < 4; k++) fruitM[k] = mat(C(FC[k]), 0.45)->carve(Relief::Rind, 11, 0.004);
  seaM = water(0.32, {0.02, 0.13, 0.16}, true); riverM = water(0.9, {0.095, 0.075, 0.034}, false); lakeM = water(0.6, {0.05, 0.10, 0.058}, false);
    poolM = water(0.5, {0.02, 0.10, 0.12}, false); poolM->fishLen = 2;   /* still: no wind down there */ const uint32_t GC[] = {0x9a5cff, 0x2fe08a, 0x4ab8ff, 0xffb03a};
      for (int k = 0; k < 4; k++) { gemM[k] = mat(C(GC[k]), 0.12);
    gemM[k]->emissive = C(GC[k]); gemM[k]->emissive.scale(0.8); }
  for (int j = 0; j < 6; j++) for (int i = 0; i < 6; i++) roots.push_back(new Quad{LAND.x0 + i * TILE * 16, LAND.z0 + j * TILE * 16, TILE * 16, 4});
    caveViews.resize(CAVES.size()); buildPaintings(); const int n = std::max(2, (int)std::thread::hardware_concurrency() / 2); for (int k = 0; k < n; k++) crew.emplace_back(work);
    buildRivers();
  { const int n = 128; std::vector<uint8_t> px((size_t)n * n * 4); auto b8 = [](double v) { return (uint8_t)(clamp(v, 0, 1) * 255 + 0.5); };   /* about 63 m a texel */
    for (int j = 0; j < n; j++) for (int i = 0; i < n; i++) { const double x = LAND.x0 + (i + 0.5) / n * LAND.size, z = LAND.z0 + (j + 0.5) / n * LAND.size;
      const Soil s = soilOf(climeAt(x, z, onIsle(x, z) ? H(x, z) : landRaw(x, z))); uint8_t* o = &px[((size_t)j * n + i) * 4]; o[0] = b8(sqrt(s.c.r)); o[1] = b8(sqrt(s.c.g));
      o[2] = b8(sqrt(s.c.b)); o[3] = b8(0.5 + 0.5 * s.clay - 0.5 * s.sand); }
    gfxSoilMap(px, n, LAND.x0, LAND.z0, LAND.size); }
}
static std::vector<std::pair<int, int>> flexChanged;
static void sendFlex() {
  for (Timber* T : TIMBERS) { if (!T->awake && !T->dirty) continue; T->dirty = T->awake; if (T->slot1 >= T->slot0) flexChanged.push_back({T->slot0, T->slot1 - T->slot0 + 1}); }
  gfxFlex(FLEX, flexChanged); }
static void lightCaves(const V& cam) {
  FP.lamps.clear(); FP.hollows.clear(); const Cave* c = caveNear(cam, 30); if (!c) return; for (auto& n : c->nodes) if (FP.hollows.size() < 32) FP.hollows.push_back({n.p, n.depth,
    n.r, n.from});
  for (auto& s : c->gems) { Color k = gemM[(c->id + s.kind) % 4]->color; k.scale(6 + 0.5 * sin(gameTime * 0.7 + s.p.x));
    FP.lamps.push_back({s.p.clone().addScaledVector(s.n, 0.35), k, 16}); }
}
static bool allDetail = false; void wildAllDetail(bool on) { if (allDetail != on) farNews = true; allDetail = on; }
static void step_(const V& cam) {
  frameNo++; takeDelivery(); if (!busy) landRest();   /* no job is running, so nothing else can be reading a tile */
    for (Quad* r : roots) drawQuad(r, cam); if (frameNo % 240 == 0) for (Quad* r : roots) prune(r);
  for (size_t k = 0; k < CAVES.size(); k++) { const double d = CAVES[k].mouth.distanceTo(cam); if (!caveViews[k].state && d < 260) showCave((int)k);
    if (caveViews[k].g) caveViews[k].g->visible = d < 240; }
  for (Chunk* c : NEARBY) { auto& v = views[vkey(c->cx, c->cz)]; v.seen = frameNo; if (!v.state) viewChunk(v, c); }
  const double detail = allDetail ? 1e9 : DETAIL * (qualityIndex() >= 2 ? 1 : qualityIndex() == 1 ? 0.76 : 0.52);   // beyond this a chunk is shown as whole trees
  for (auto& [id, v] : views) if (v.g) { const double x = (v.c->cx + 0.5) * CHUNK - cam.x, z = (v.c->cz + 0.5) * CHUNK - cam.z, d = hypot(std::max(0.0, fabs(x) - CHUNK / 2),
    std::max(0.0, fabs(z) - CHUNK / 2)); const auto f = farChunks.find(id); const bool was = v.g->visible;
      v.g->visible = d < (v.g->visible ? detail + 14 : detail) || f == farChunks.end() || f->second.state < 2; if (was != v.g->visible) farNews = true; }
  for (auto it = views.begin(); it != views.end();) if (it->second.state == 2 && frameNo - it->second.seen > 240) { farNews = true; dropView(it->second); it = views.erase(it); }
    else ++it;
}
void updateWild(double dt, const V& cam) {
  (void)dt; step_(cam); drawFar(cam); tendIsleGrass(cam); showFallen(); sendFlex(); lightCaves(cam); static int tick = 0;
    if (tick++ % 15 == 0) for (auto& [k, v] : views) if (v.state == 2) showForage(v);
}
void settleWild(const V& cam) {   // until nothing is being made, nothing waits to be handed over and the far forest has asked for everything it needs
  for (int k = 0, idle = 0; k < 4000 && idle < 7; k++) { step_(cam); drawFar(cam); bool more = busy != 0 || (farNews && FAULT != Fault::BareStart);
    { std::lock_guard<std::mutex> l(doneMx); more = more || !done.empty(); } idle = more ? 0 : idle + 1; if (busy) std::this_thread::sleep_for(std::chrono::milliseconds(2)); } }
