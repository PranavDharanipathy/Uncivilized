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

Geo *grassGeo, *grassFar, *puffGeo[(int)Lf::N][4], *barkGeo, *barkNear, *rockGeo;
static Geo *reedGeo, *grassVast, *twigGeo, *twigFar, *fernGeo, *flowerGeo, *rockFar, *herbGeo[5], *fruitGeo[4]; static const V Yax{0, 1, 0};
static Mat *twigM, *groundM, *barkM, *puffM, *puffFarM, *treeM, *grassM, *fernM, *flowerM, *rockM, *seaM, *riverM, *lakeM, *poolM, *herbM, *fruitM[4], *fallM, *artM[3], *gemM[4];
static Node* wildRoot; static bool farNews = true;   // something arrived or changed that the distant forest must show

Mat* leafyMat(double rough, int wind, Leafy kind) { Mat* m = mat({1, 1, 1}, rough); m->vcol = true; m->wind = wind; m->leafy = kind;
  if (kind == Leafy::Leaf) m->carve(Relief::Leaf, 1, 0.006); return m; }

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
    if (level <= 2) { const Water w = waterInfo(x, z); if (w.y > -1e8 && w.y > y - 1.5) wy = w.y; if (w.y > -1e8 && w.kind != K::Ocean) wet = smooth(w.y + 1.1, w.y, y); else {
      ReachHit q;
      if (streamQuery(x, z, q, 4)) wet = smooth(4, 0, q.d - q.w) * 0.8; } }
    const Color col = groundColour(x, z, y, c, wet); Vtx& v = g->v[g->vert(x - ox, y, z - oz, n.x, n.y, n.z, grassiness(x, z, y, n.y), wy)]; v.c[0] = (float)col.r;
      v.c[1] = (float)col.g;
      v.c[2] = (float)col.b; v.ex[0] = (float)c.mean; v.ex[1] = (float)c.swing; v.ex[2] = (float)(wet * 0.8); v.ex[3] = (float)(0.4 * (1 - c.wet));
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
    handOver([=] { q->lo = lo; auto add = [&](Geo* m, Mat* t) { Node* n = new Node(m, t, false, true); n->pos = {q->x, 0, q->z}; n->visible = false; wildRoot->add(n); return n; };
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
    auto* g = new Geo; int row = 0; const int KK = 7; const size_t end = std::min(s.size(), at + 24); V lo{1e9, 1e9, 1e9}, hi{-1e9, -1e9, -1e9};
    for (size_t k = at; k < end; k++) {
      const Reach& r = s[k]; const double L = hypot(r.bx - r.ax, r.bz - r.az), slope = (r.ay - r.by) / L, sp = clamp(0.7 + slope * 28, 0.4, 4.5);
        const int steps = std::max(1, (int)ceil(L / 4)), last = k + 1 == end ? steps : steps - 1;
      auto dirAt = [&](size_t q) { const Reach& e = s[std::min(q, s.size() - 1)]; return V{e.bx - e.ax, 0, e.bz - e.az}.normalize(); };
        V d0 = dirAt(k), d1 = dirAt(k + 1), dp = dirAt(k ? k - 1 : 0); d1.add(d0).normalize(); dp.add(d0).normalize();
      for (int i = 0; i <= last; i++) {
        const double t = (double)i / steps, x = lerp(r.ax, r.bx, t), z = lerp(r.az, r.bz, t), y = lerp(r.ay, r.by, t), w = lerp(r.aw, r.bw, t) + 1.6;
          const V d = dp.clone().lerp(d1, t).normalize();
        for (int c = 0; c < KK; c++) { const double o = (c / (KK - 1.0) - 0.5) * 2 * w, in = w - 1.6, q = fabs(o) / in,
          deep = q < 1 ? (0.5 + 0.22 * in) * (1 - q * q) + 0.12 : -0.1 - (q - 1) * 0.3, f = sp * std::max(0.0, 1 - 0.65 * q * q), px = x - d.z * o, pz = z + d.x * o;
          Vtx& v = g->v[g->vert(px, y, pz)]; v.ex[0] = (float)deep; v.ex[1] = (float)(d.x * f); v.ex[2] = (float)(d.z * f); v.ex[3] = (float)f;
            lo = {std::min(lo.x, px), std::min(lo.y, y), std::min(lo.z, pz)}; hi = {std::max(hi.x, px), std::max(hi.y, y), std::max(hi.z, pz)}; }
        if (row++) for (int c = 0; c < KK - 1; c++) { const uint32_t a = (row - 2) * KK + c, b = a + 1, e = (row - 1) * KK + c, h = e + 1; g->tri(a, b, e); g->tri(b, h, e); }
      }
    }
    const V c = lo.clone().add(hi).multiplyScalar(0.5); for (auto& v : g->v) { v.p[0] -= (float)c.x; v.p[1] -= (float)c.y; v.p[2] -= (float)c.z; } Node* n = new Node(g, riverM);
      n->pos = c; n->reach = c.distanceTo(hi) + 2; n->order = 2; wildRoot->add(n);
  }
  for (auto& L : LAKES) later([&L] {
    const double w = L.x1 - L.x0 + 32, d = L.z1 - L.z0 + 32, res = std::max(4.0, std::max(w, d) / 160), cx = (L.x0 + L.x1) / 2, cz = (L.z0 + L.z1) / 2;
    // surface: a lake
    auto* g = new Geo(gPlane(w, d, (int)ceil(w / res), (int)ceil(d / res)).rotX(-PI / 2));
    g->each([&](Vtx& v) { const double x = v.p[0] + cx, z = v.p[2] + cz; v.ex[0] = (float)(lakeAt(x, z) >= 0 ? L.y - landRaw(x, z) : -1); v.ex[1] = v.ex[2] = v.ex[3] = 0; });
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
struct Wood { V a, b; double r; int slot; bool bark; int kind; };
struct Copy { int cx, cz; std::vector<Wood> wood; std::vector<Puff> puffs; std::vector<int> slots; std::vector<Bush> bushes; std::vector<Boulder> rocks; std::vector<V> homes;
  Clime clime; double snow;
  uint32_t hue; };
struct ChunkView { Node* g = nullptr; int state = 0, seen = 0; InstSet* forage[(int)Fo::N]{}; Chunk* c = nullptr; }; static std::unordered_map<int, ChunkView> views;
  static int vkey(int x, int z) { return x * 8192 + z; }
Color barkColour(int kind, double v) { const Color c = kind == 0 ? Color(0.16, 0.13, 0.105) : kind == 1 ? Color(0.19, 0.18, 0.16) : Color(0.24, 0.165, 0.125);
  return Color(c.r * v, c.g * v, c.b * v); }
static void mount(Inst& o, const V& p, const Q& q, const V& s, const Color& c);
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
  return thick * (1 - 0.85 * snowCover(c)) * smooth(-0.25, 0.15, patch) * smooth(2.3, 3, h) * (1 - steep);
}
static void mount(Inst& o, const V& p, const Q& q, const V& s, const Color& c) { InstSet t(1); t.set(0, p, q, s); t.color(0, c); o = t.d[0]; }
static InstSet* setOf(std::vector<Inst> v, double rad, double cell = 24) { if (v.empty()) return nullptr; auto* s = new InstSet; s->d = std::move(v); s->buildCells(rad, cell);
  return s; }
static void grow(const Copy& c, std::vector<Inst>& grass, std::vector<Inst>& fern, std::vector<Inst>& flower, std::vector<Inst>& reeds) {   // what covers the ground
  Dice d((uint32_t)c.cx * 73856093u ^ (uint32_t)c.cz * 19349663u ^ 5u); const double* w = c.clime.w; Q q;
  const double thick = (w[0] * 0.8 + w[1] * 1.0 + w[2] * 1.5 + w[3] * 0.8 + w[4] * 1.1 + w[5] * 0.4 + w[6] * 0.55) * (1 - 0.85 * c.snow),
    tall = w[0] * 0.3 + w[1] * 0.42 + w[2] * 0.72 + w[3] * 0.28 + w[4] * 0.36 + w[5] * 0.24 + w[6] * 0.16; const int N = (int)(10000 * std::min(1.0, thick * 1.4));
  // reeds where land meets fresh water
  for (int i = 0; i < 160; i++) { const double x = (c.cx + d()) * CHUNK, z = (c.cz + d()) * CHUNK, s = d.in(1.1, 1.9), yaw = d() * TAU; const Water w = waterInfo(x, z);
    const double gh = landRaw(x, z);
    if (w.kind == K::None || w.kind == K::Ocean || w.y - gh > 0.3 || w.y - gh < -0.35) continue; Inst o;
      mount(o, {x, gh - 0.05, z}, q.setXYZ(0, yaw, 0), {s, s * d.in(0.9, 1.3), s}, {1, 1, 1}); reeds.push_back(o); }
  const double lush = rainSeason(c.clime); Color tint(1, 1, 1); tint.lerp(Color(2.5, 1.55, 0.95), (w[2] + w[1] * 0.6) * (1 - smooth(0.2, 0.6, lush))).lerp(Color(1.5, 1.15, 0.9),
    w[6] * 0.6 + w[5] * 0.3); double h;
  for (int i = 0; i < N; i++) { const double x = (c.cx + d()) * CHUNK, z = (c.cz + d()) * CHUNK, size = d(), yaw = d() * TAU, v = d.in(0.75, 1.2);
    if (!plantable(x, z, h, 0.85) || size > grassiness(x, z, h, 1) * 1.2) continue; const double s = tall * lerp(0.55, 1.25, size); Inst o;
    mount(o, {x, h - 0.03, z}, q.setXYZ(0, yaw, 0), {s * 1.35, s, s * 1.35}, Color(tint.r * v, tint.g * v, tint.b * v)); o.aux[3] = (float)c.snow; grass.push_back(o); }
  for (int i = 0, n = (int)(110 * (w[0] + w[3] * 1.3 + w[4] * 0.6 + w[5] * 0.4) * (1 - c.snow)); i < n; i++) {
    const double x = (c.cx + d()) * CHUNK, z = (c.cz + d()) * CHUNK, s = d.in(0.5, 1.15), yaw = d() * TAU; if (!plantable(x, z, h, 0.8)) continue; for (int k = 0; k < 6; k++) {
    Inst o; mount(o, {x, h - 0.04, z}, q.setYXZ(-0.5 - 0.07 * (k % 3), yaw + k * 1.05, 0), {s, s * (0.85 + 0.05 * k), s}, {1, 1, 1}); fern.push_back(o); } }
  static const uint32_t HUE[] = {0xff6b9a, 0xffd23f, 0xf4f4ff, 0xb48cff, 0xff8a3d, 0x6a8cff}; const double bloom = smooth(0.2, 0.34, YEAR.year()) * smooth(0.74, 0.6, YEAR.year());
    const int patches = (int)(7 * (w[4] * bloom + w[6] * bloom * 1.6 + w[2] * lush + 0.35 * (w[0] + w[3])) * (1 - c.snow) + d());
  for (int i = 0; i < patches; i++) { const double px = (c.cx + d()) * CHUNK, pz = (c.cz + d()) * CHUNK; const Color col = C(HUE[(int)(d() * 6)]);
    for (int k = 0, n = 10 + (int)(d() * 16); k < n; k++) { const double a = d() * TAU, r = 2.4 * sqrt(d()), s = d.in(0.16, 0.34), yaw = d() * TAU;
    if (!plantable(px + cos(a) * r, pz + sin(a) * r, h, 0.8)) continue; Inst o; mount(o, {px + cos(a) * r, h, pz + sin(a) * r}, q.setXYZ(0, yaw, 0), {s, s, s}, col);
    flower.push_back(o); } }
}
static void viewChunk(ChunkView& v, Chunk* c) {
  v.state = 1; v.c = c; auto* k = new Copy; k->cx = c->cx; k->cz = c->cz; k->clime = c->clime; k->snow = snowCover(c->clime); k->bushes = c->bushes;
    for (int r : c->rocks) k->rocks.push_back(BOULDERS[r]);
  // read the resting shape now: the physics may move the branches while the picture is being made
  auto rest = [](Seg* s, V& a, V& b) { a = s->a; b = s->b; const Timber* T = s->timber >= 0 ? TIMBERS[s->timber] : nullptr; if (T && s->bough >= 0) { a = T->boughs[s->bough].a0;
    b = T->boughs[s->bough].b0; }
    else if (T) for (size_t i = 0; i < T->trunk.size(); i++) if (T->trunk[i] == s) { a = T->rest[2 * i]; b = T->rest[2 * i + 1]; } };
  for (size_t i = 0; i < c->bark.size(); i++) { Seg* s = c->bark[i]; Wood w{s->a, s->b, s->r, std::max(0, s->slot), true, i < c->barkKind.size() ? c->barkKind[i] : 1};
    rest(s, w.a, w.b); k->wood.push_back(w); }
  for (auto& p : c->puffs) { k->puffs.push_back(p); k->slots.push_back(std::max(0, p.on->slot)); V a, b; rest(p.on, a, b); k->homes.push_back(a.lerp(b, p.t)); }
    const int id = vkey(c->cx, c->cz), serial = c->serial;
  later([k, id, serial] {
    std::vector<Inst> bark, puff[(int)Lf::N], shrub[(int)Lf::N], rock, grass, fern, flower, twigs, links, reeds; Q q; Dice d((uint32_t)serial);
    for (auto& w : k->wood) { V ax = w.b.clone().sub(w.a); const double L = ax.length(), v = d.in(0.8, 1.15); Inst o;
      mount(o, w.a.clone().add(w.b).multiplyScalar(0.5), q.setFromUnitVectors(Yax, ax.divideScalar(L)), {w.r, L * 1.02, w.r}, barkColour(w.kind, v));
      o.aux[0] = (float)w.slot; o.aux[2] = (float)w.kind; o.aux[3] = (float)k->snow; bark.push_back(o); }
    for (size_t i = 0; i < k->puffs.size(); i++) { auto& p = k->puffs[i]; if (p.bare > 0.45) { Inst o; mount(o, p.p, q.setXYZ(0, d() * TAU, 0), {p.r, p.r * 0.9, p.r}, {1, 1, 1});
      o.aux[0] = (float)k->slots[i]; o.aux[1] = (float)p.t; o.aux[3] = (float)k->snow; twigs.push_back(o);
      twigTo(links, k->homes[i], p.p.clone().add({0, -0.3 * p.r, 0}), std::clamp(p.r * 0.04, 0.02, 0.07), k->slots[i], p.t, p.bark, k->snow); }
      const double keep = 1 - p.bare, a = d() * TAU, b = d.in(-0.3, 0.3), e = d.in(-0.3, 0.3); if (keep < 0.08) continue; const double s = p.r * (0.55 + 0.45 * keep); Inst o;
      mount(o, p.p, q.setXYZ(b, a, e), {s * 1.08, s * 0.84, s * 1.08}, p.tint); if (p.bare <= 0.45) twigTo(links, k->homes[i], p.p.clone().add(V{0, -0.55 * s * 0.84,
        0}.applyQuaternion(q)), std::clamp(p.r * 0.04, 0.02, 0.07), k->slots[i], p.t, p.bark, k->snow); o.aux[0] = (float)k->slots[i]; o.aux[1] = (float)p.t;
        o.aux[3] = (float)k->snow;
      puff[(int)p.leaf].push_back(o); }
    for (auto& b : k->bushes) { const Lf l = b.kind == 1 ? Lf::Glossy : b.kind == 0 ? Lf::Broad : Lf::Needle; const double v = d.in(0.8, 1.2), yaw = d() * TAU;
      Color c = b.kind == 2 ? C(0x5a4a3c) : b.kind == 3 ? C(0x2b5238) : b.kind == 1 ? C(0x3d7a2a) : C(0x477a30); c.scale(v); Inst o;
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
    grow(*k, grass, fern, flower, reeds); struct Part { InstSet* s; Geo *g, *f, *vast; Mat* m; double lod, lod2, far_; bool cast; int minQ; };
      auto parts = std::make_shared<std::vector<Part>>();
    parts->push_back({setOf(std::move(bark), 1.4, 10), barkNear, barkGeo, nullptr, barkM, 8, 1e9, 1e9, true, 0}); for (int l = 0; l < (int)Lf::N; l++) {
      parts->push_back({setOf(std::move(puff[l]), 1.2, 12), puffGeo[l][0], puffGeo[l][1], puffGeo[l][2], puffM, 9, 46, 1e9, true, 0});
      parts->push_back({setOf(std::move(shrub[l]), 1.2, 12), puffGeo[l][0], puffGeo[l][1], puffGeo[l][2], puffFarM, 10, 34, 1e9, true, 0}); }
    parts->push_back({setOf(std::move(links), 1.4, 12), barkNear, barkGeo, nullptr, linkMat(), 6, 1e9, 1e9, true, 0});
      parts->push_back({setOf(std::move(reeds), 1.2), reedGeo, nullptr, nullptr, grassM, 0, 1e9, 90, false, 0});
    parts->push_back({setOf(std::move(twigs), 1.2, 12), twigGeo, twigFar, nullptr, twigM, 14, 1e9, 1e9, true, 0});
    parts->push_back({setOf(std::move(rock), 1.2), rockGeo, rockFar, nullptr, rockM, 40, 1e9, 1e9, true, 0});
      parts->push_back({setOf(std::move(grass), 1.2), grassGeo, grassFar, grassVast, grassM, 9, 24, 85, false, 0});
      parts->push_back({setOf(std::move(fern), 1.2), fernGeo, nullptr, nullptr, fernM, 0, 1e9, 1e9, true, 0});
      parts->push_back({setOf(std::move(flower), 1), flowerGeo, nullptr, nullptr, flowerM, 0, 1e9, 1e9, false, 0});
    const V mid{(k->cx + 0.5) * CHUNK, 0, (k->cz + 0.5) * CHUNK}; delete k;
    handOver([=] { auto& v = views[id]; Node* g = v.g = wildRoot->add(new Node); for (auto& p : *parts) { if (!p.s) continue; Node* n = g->add(new Node(p.g, p.m, p.cast, true));
      n->inst = p.s; n->farGeo = p.f; n->vastGeo = p.vast; n->lodDist = p.lod; n->vastDist = p.lod2; n->farDist = p.far_; n->minQuality = p.minQ; }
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
  Geo g; Q q; auto keep = [](Vtx& v) { v.ex[3] = 2; }; const Geo tube = gCylinder(0.72, 1, 1, lod == 0 ? 6 : 4, 1, true);
  for (auto& s : p.segs) { if (s.kind == K::Vine || (!bare && lod > 0 && s.kind == K::Branch) || (s.kind == K::Branch && s.r < (bare ? 0.03 : 0.09)) || (lod == 2
    && s.parent == -2)) continue; V d = s.b.clone().sub(s.a); const double L = d.length(); Geo t = tube; t.scale(s.r, L, s.r);
    const V c = s.a.clone().add(s.b).multiplyScalar(0.5); q.setFromUnitVectors(Yax, d.divideScalar(L));
    t.each([&](Vtx& v) { V a{v.p[0], v.p[1], v.p[2]}, n{v.n[0], v.n[1], v.n[2]}; a.applyQuaternion(q).add(c); n.applyQuaternion(q); v.p[0] = (float)a.x; v.p[1] = (float)a.y;
      v.p[2] = (float)a.z; v.n[0] = (float)n.x; v.n[1] = (float)n.y; v.n[2] = (float)n.z; v.c[0] = 0.17f; v.c[1] = 0.135f; v.c[2] = 0.10f; }); t.each(keep); g.append(t); }
  if (bare) { const Geo tw = twigBall(1); for (auto& f : p.puffs) { Geo b = tw; b.each(keep); b.scale(f.r, f.r * 0.9, f.r).translate(f.p.x, f.p.y, f.p.z); g.append(b); } return g;
    } Dice d((uint32_t)p.variant + 11); const Lf leaf = SPECIES[(int)p.sp].leaf; const Geo ico0 = gIco(0); size_t k = 0;
  for (auto& f : p.puffs) { const double r = f.r; if (lod == 2 && (k++ % 3 || r < 0.5)) continue; const double yaw = d() * TAU; Geo b;
    if (lod == 0) { b = *puffGeo[(int)leaf][3]; } else { b = ico0; b.each([&](Vtx& v) { const double s = 1 + 0.28 * vnoise(v.p[0] * 2.3 + k * 1.7, v.p[2] * 2.3 + v.p[1] * 1.9);
      const float a = (float)(0.46 + 0.30 * v.p[1]); for (float& e : v.p) e = (float)(e * s * 0.92); v.n[0] = v.p[0]; v.n[1] = v.p[1] + 0.2f; v.n[2] = v.p[2];
      v.c[0] = v.c[1] = v.c[2] = a; for (float& e : v.ex) e = 0; }); k++; }
    const double s = r * (lod == 2 ? 1.7 : 1); b.rotY(yaw).scale(s * 1.08, s * (lod == 2 ? 0.8 : 0.84), s * 1.08).translate(f.p.x, f.p.y, f.p.z); g.append(b); }
  return g;
}
struct FarChunk { int cx = 0, cz = 0, state = 0, seen = 0; V mid; double reach = 0, fall = 0; std::vector<std::pair<int, Inst>> trees; };
  static std::unordered_map<int, FarChunk> farChunks;
static void askFar(FarChunk& f) {
  f.state = 1; const int cx = f.cx, cz = f.cz; later([cx, cz] {
    auto list = plantTrees(cx, cz); const Clime c = climeAt((cx + 0.5) * CHUNK, (cz + 0.5) * CHUNK); const double snow = snowCover(c), fall = leafFall(c), turn = leafTurn(c);
      std::vector<std::pair<int, Inst>> out; V lo{1e9, 1e9, 1e9}, hi{-1e9, -1e9, -1e9}; Q q;
    for (auto& t : list) { const Species& s = SPECIES[(int)t.sp]; Color g = C(s.green); g.lerp(C(s.autumn), s.shed > 0.3 ? clamp(turn * (0.6 + 0.8 * t.tint), 0,
      1) : 0).scale(0.82 + 0.36 * t.tint); Inst o; mount(o, t.p, q.setXYZ(0, t.yaw, 0), {t.scale, t.scale, t.scale}, g); o.aux[3] = (float)snow;
      out.push_back({((int)t.sp * VARIANTS + t.variant) * (s.shed * fall > 0.7 ? -1 : 1) - (s.shed * fall > 0.7 ? 1 : 0), o});
      lo = {std::min(lo.x, t.p.x - 9), std::min(lo.y, t.p.y), std::min(lo.z, t.p.z - 9)}; hi = {std::max(hi.x, t.p.x + 9), std::max(hi.y, t.p.y + 36), std::max(hi.z, t.p.z + 9)}; }
    handOver([=, out = std::move(out)] { farNews = true; auto& f = farChunks[vkey(cx, cz)]; f.trees = out; f.mid = lo.clone().add(hi).multiplyScalar(0.5);
      f.reach = out.empty() ? 0 : f.mid.distanceTo(hi); f.state = 2; });
  });
}
static void drawFar(const V& cam) {
  { static V at{1e9, 0, 0}, look; static int age = 0; const V f = V{0, 0, -1}.applyQuaternion(camQ);   // the list only needs making again when the view has really changed
    if (!farNews && at.distanceTo(cam) < 4 && f.dot(look) > 0.96 && ++age < 60) return; farNews = false; at = cam; look = f; age = 0; }
  const int q = qualityIndex(), R_ = (int)((q == 2 ? 900 : q == 1 ? 600 : 260) / CHUNK), x = (int)floor(cam.x / CHUNK), z = (int)floor(cam.z / CHUNK);
    for (auto& a : farSet) for (InstSet* s : a) s->d.clear(); for (InstSet* s : bareSet) s->d.clear();
  V fwd = V{0, 0, -1}.applyQuaternion(camQ); static int ring = 0; int asked = 0;
  for (int i = -R_; i <= R_; i++) for (int j = -R_; j <= R_; j++) {
    if (i * i + j * j > R_ * R_) continue; auto& f = farChunks[vkey(x + i, z + j)]; if (!f.state) { f.cx = x + i; f.cz = z + j; const double d = hypot(i, j);
      if (d <= ring * 0.5 + 2 && asked < 24) { askFar(f); asked++; } continue; } if (f.state < 2 || f.trees.empty()) continue;
    if (auto it = views.find(vkey(x + i, z + j)); it != views.end() && it->second.state == 2 && it->second.g->visible) continue;
    const V to = f.mid.clone().sub(cam); const double d = to.length(); if (to.dot(fwd) < -f.reach - 60) continue; const double near_ = d - f.reach;
      const int lod = near_ < (q == 2 ? 95 : 55) ? 0 : near_ < (q == 2 ? 330 : 200) ? 1 : 2;
    for (auto& [k, o] : f.trees) (k < 0 ? bareSet[-k - 1] : farSet[k][lod])->d.push_back(o);
  }
  if (!asked && busy < 6) ring = std::min(ring + 1, R_ * 2 + 2); if (asked) ring = std::max(0, ring); for (auto& a : farSet) for (InstSet* s : a) s->dirty = true;
    for (InstSet* s : bareSet) s->dirty = true;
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
  for (int k = 0; k < 3; k++) { weather(t[k], k * 31 + 5); Mat* m = artM[k] = mat({1, 1, 1}, 0.95); m->map = t[k]; m->transparent = true; m->depthWrite = false; }
}

// ================================================================= set up, and every frame
static Mat* water(double kAbs, V tint, bool ocean) { Mat* m = new Mat; m->type = Shade::Water; m->transparent = true; m->depthWrite = false; m->dbl = true; m->kAbs = kAbs;
  m->tint = tint; m->ocean = ocean; return m; }
void buildLeafShapes() {
  for (int l = 0; l < (int)Lf::N; l++) for (int k = 0; k < 4; k++) puffGeo[l][k] = own(leafPuff((LeafKind)l, k));
  barkGeo = own(gCylinder(0.72, 1, 1, 12, 3)); barkNear = own(gCylinder(0.72, 1, 1, 56, 34)); fernGeo = own(fernFrond()); flowerGeo = own(flowerPlant()); for (int k = 0; k < 5;
    k++) herbGeo[k] = own(herbPlant(k));
    auto stone = [](int detail) { Geo g = gIco(detail); g.each([](Vtx& v) { const double k = 1 + fbm(v.p[0] * 1.6 + 3, v.p[1] * 1.6 + v.p[2] * 1.3, 3) * 0.13;
    for (float& c : v.p) c = (float)(c * k); v.n[0] = v.p[0]; v.n[1] = v.p[1]; v.n[2] = v.p[2]; }); return g; }; rockGeo = own(stone(4)); rockFar = own(stone(1));
  auto fruit = [](double r, double tall) { Geo g = gSphere(r, 12, 9).scale(1, tall, 1); g.append(gCylinder(r * 0.1, r * 0.1, r * 0.8, 5).translate(0, r * tall * 1.2, 0));
    return g; }; fruitGeo[0] = own(fruit(0.035, 1)); fruitGeo[1] = own(fruit(0.055, 1.35)); fruitGeo[2] = own(fruit(0.018, 1)); { Geo cone; for (int i = 0; i < 46; i++) {
    const double a = i * 2.4, t = i / 46.0, r = 0.034 * sin(PI * (0.12 + 0.8 * t)); addLeaf(cone, {cos(a) * r * 0.5, t * 0.1, sin(a) * r * 0.5}, V{cos(a), 0.75,
    sin(a)}.normalize(), {-sin(a), 0, cos(a)}, 0.03, 0.024, 0.005, 0.004, {1, 1, 1}, 1); } fruitGeo[3] = own(cone.normals()); }
}
void buildWild() {
  wildRoot = scene.add(new Node); grassGeo = own(grassTuft(0)); grassFar = own(grassTuft(1)); grassVast = own(grassTuft(2)); reedGeo = own(reedClump());
  twigGeo = own(twigBall(0)); twigFar = own(twigBall(1)); twigM = leafyMat(0.9, 4, Leafy::Bark); groundM = mat({1, 1, 1}, 0.95); groundM->type = Shade::Ground;
    groundM->vcol = true; barkM = mat({1, 1, 1}, 0.92); barkM->leafy = Leafy::Bark; barkM->carve(Relief::Bark, 0.85, 0.045); barkM->wind = 5; puffM = leafyMat(0.7, 4, Leafy::Leaf);
    puffFarM = leafyMat(0.7, 2, Leafy::Leaf); treeM = leafyMat(0.8, 6, Leafy::Leaf);
  grassM = leafyMat(0.8, 1, Leafy::Leaf); fernM = leafyMat(0.8, 1, Leafy::Leaf); flowerM = leafyMat(0.7, 1, Leafy::Leaf); herbM = leafyMat(0.6, 1, Leafy::Leaf);
    rockM = mat({1, 1, 1}, 0.9); rockM->leafy = Leafy::Rock; rockM->carve(Relief::Stone, 0.55, 0.08); fallM = mat({0.2, 0.155, 0.115}, 0.92); fallM->leafy = Leafy::Bark;
      fallM->carve(Relief::Bark, 0.85, 0.04, true);
    const uint32_t FC[] = {0x6a2a4a, 0xe0932e, 0x7a1630, 0x6b4a2a}; for (int k = 0; k < 4; k++) fruitM[k] = mat(C(FC[k]), 0.45)->carve(Relief::Rind, 11, 0.004);
  seaM = water(0.32, {0.02, 0.13, 0.16}, true); riverM = water(1.1, {0.045, 0.11, 0.085}, false); lakeM = water(0.6, {0.03, 0.12, 0.11}, false);
    poolM = water(0.5, {0.02, 0.10, 0.12}, false); const uint32_t GC[] = {0x9a5cff, 0x2fe08a, 0x4ab8ff, 0xffb03a}; for (int k = 0; k < 4; k++) { gemM[k] = mat(C(GC[k]), 0.12);
    gemM[k]->emissive = C(GC[k]); gemM[k]->emissive.scale(0.8); }
  for (int s = 0; s < (int)Sp::N; s++) for (int v = 0; v < VARIANTS; v++) { const int k = s * VARIANTS + v; const Proto& p = protoOf((Sp)s, v);
    auto node = [&](Geo* g, InstSet*& set, bool cast) { set = new InstSet; set->dynamic = true; Node* n = wildRoot->add(new Node(g, treeM, cast, true)); n->inst = set; };
    for (int l = 0; l < 3; l++) node(farTree[k][l] = own(bakeTree(p, l, false)), farSet[k][l], l == 0); node(bareTree[k] = own(bakeTree(p, 1, true)), bareSet[k], false); }
  for (int j = 0; j < 6; j++) for (int i = 0; i < 6; i++) roots.push_back(new Quad{LAND.x0 + i * TILE * 16, LAND.z0 + j * TILE * 16, TILE * 16, 4});
    caveViews.resize(CAVES.size()); buildPaintings(); const int n = std::max(2, (int)std::thread::hardware_concurrency() / 2); for (int k = 0; k < n; k++) crew.emplace_back(work);
    buildRivers();
}
static std::vector<std::pair<int, int>> flexChanged;
static void sendFlex() { for (Timber* T : TIMBERS) { if (!T->awake && !T->dirty) continue; T->dirty = T->awake; int lo = 1 << 30, hi = 0; for (Seg* s : T->trunk) {
  lo = std::min(lo, s->slot); hi = std::max(hi, s->slot); } for (auto& b : T->boughs) { lo = std::min(lo, b.s->slot); hi = std::max(hi, b.s->slot); }
  if (hi >= lo) flexChanged.push_back({lo, hi - lo + 1}); } gfxFlex(FLEX, flexChanged); }
static void lightCaves(const V& cam) {
  FP.lamps.clear(); FP.hollows.clear(); const Cave* c = caveNear(cam, 30); if (!c) return; for (auto& n : c->nodes) if (FP.hollows.size() < 32) FP.hollows.push_back({n.p, n.depth,
    n.r, n.from});
  for (auto& s : c->gems) { Color k = gemM[(c->id + s.kind) % 4]->color; k.scale(6 + 0.5 * sin(gameTime * 0.7 + s.p.x));
    FP.lamps.push_back({s.p.clone().addScaledVector(s.n, 0.35), k, 16}); }
}
static void step_(const V& cam) {
  frameNo++; takeDelivery(); for (Quad* r : roots) drawQuad(r, cam); if (frameNo % 240 == 0) for (Quad* r : roots) prune(r);
  for (size_t k = 0; k < CAVES.size(); k++) { const double d = CAVES[k].mouth.distanceTo(cam); if (!caveViews[k].state && d < 260) showCave((int)k);
    if (caveViews[k].g) caveViews[k].g->visible = d < 240; }
  for (Chunk* c : NEARBY) { auto& v = views[vkey(c->cx, c->cz)]; v.seen = frameNo; if (!v.state) viewChunk(v, c); }
  const double detail = qualityIndex() == 2 ? 58 : qualityIndex() == 1 ? 44 : 30;   // beyond this a chunk is shown as whole trees
  for (auto& [id, v] : views) if (v.g) { const double x = (v.c->cx + 0.5) * CHUNK - cam.x, z = (v.c->cz + 0.5) * CHUNK - cam.z, d = hypot(std::max(0.0, fabs(x) - CHUNK / 2),
    std::max(0.0, fabs(z) - CHUNK / 2)); const auto f = farChunks.find(id); const bool was = v.g->visible;
      v.g->visible = d < (v.g->visible ? detail + 14 : detail) || f == farChunks.end() || f->second.state < 2; if (was != v.g->visible) farNews = true; }
  for (auto it = views.begin(); it != views.end();) if (it->second.state == 2 && frameNo - it->second.seen > 240) { farNews = true; dropView(it->second); it = views.erase(it); }
    else ++it;
}
void updateWild(double dt, const V& cam) {
  (void)dt; step_(cam); drawFar(cam); showFallen(); sendFlex(); lightCaves(cam); static int tick = 0;
    if (tick++ % 15 == 0) for (auto& [k, v] : views) if (v.state == 2) showForage(v);
}
void settleWild(const V& cam) { for (int k = 0; k < 400; k++) { step_(cam); drawFar(cam); if (busy == 0 && k > 6) { std::lock_guard<std::mutex> l(doneMx); if (done.empty()) break;
  } std::this_thread::sleep_for(std::chrono::milliseconds(5)); } }
