#include "land.h"
#include <atomic>
#include <mutex>
#include <queue>
#include "world.h"

bool wideWorld = false; V landfall, barFrom;
std::vector<std::vector<Reach>> STREAMS; std::vector<LakeBody> LAKES; std::vector<Cave> CAVES;

// ================================================================= a generator of its own

// ================================================================= the coarse map: shape of the land at 16 m, and where water runs on it
constexpr double CC = 16; constexpr int CN = (int)(LAND.size / CC) + 1;   // 505 x 505
static std::vector<float> coarse, filled, flow; static std::vector<int16_t> lakeId;
static double cx(int i) { return LAND.x0 + i * CC; } static double cz(int j) { return LAND.z0 + j * CC; }
double inlandKm(double x, double z) { return ((IC.x - x) * 0.72 + (IC.z - z) * 0.69) / 1000; }

static double shape(double x, double z) {
  const double s = inlandKm(x, z) * 1000, wob = fbm(x * 0.0016 + 3, z * 0.0016 - 8, 4) * 260;
  const double edge = std::min({x - LAND.x0, LAND.x0 + LAND.size - x, z - LAND.z0, LAND.z0 + LAND.size - z}) + fbm(x * 0.002 + 50, z * 0.002, 3) * 180;
  const double land = smooth(-70, 190, s - 640 - wob) * smooth(120, 520, edge);
  const double wx = x + fbm(x * 0.0007, z * 0.0007, 3) * 700, wz = z + fbm(x * 0.0007 + 40, z * 0.0007, 3) * 700;
  const double hills = 16 + fbm(wx * 0.0018, wz * 0.0018, 4) * 26 + smooth(600, 6000, s) * 40;
  const double range = smooth(-0.12, 0.42, fbm(x * 0.00042 + 11, z * 0.00042 - 4, 3) + smooth(2600, 6200, s) * 0.36 - 0.12);   // where the mountains stand
  const double peaks = pow(ridged(wx * 0.0011 + 5, wz * 0.0011, 5), 1.35) * 520;
  return lerp(-24, std::max(3.5, hills) + range * peaks, land);
}
// Fill hollows from the sea upward, so that every place drains. What had to be filled is a lake; the order gives the direction water runs.
static void drain(std::vector<int>& down, std::vector<int>& order) {
  using QE = std::pair<float, int>; std::priority_queue<QE, std::vector<QE>, std::greater<QE>> q; const int n = CN * CN;
  filled.assign(n, 1e9f); down.assign(n, -1); order.clear(); order.reserve(n);
  for (int k = 0; k < n; k++) { const int i = k % CN, j = k / CN; if (coarse[k] < 0 || i == 0 || j == 0 || i == CN - 1 || j == CN - 1) { filled[k] = coarse[k];
    q.push({coarse[k], k}); } }
  while (!q.empty()) {
    auto [h, k] = q.top(); q.pop(); if (h > filled[k]) continue; order.push_back(k); const int i = k % CN, j = k / CN;
    for (int dj = -1; dj <= 1; dj++) for (int di = -1; di <= 1; di++) {
      const int a = i + di, b = j + dj, m = b * CN + a; if ((!di && !dj) || a < 0 || b < 0 || a >= CN || b >= CN || filled[m] < 1e8f) continue;
      filled[m] = std::max(coarse[m], h + 0.004f); down[m] = k; q.push({filled[m], m});
    }
  }
}
static void gather(const std::vector<int>& down, const std::vector<int>& order) {
  flow.assign(CN * CN, 1); for (size_t k = order.size(); k--;) if (down[order[k]] >= 0) flow[down[order[k]]] += flow[order[k]];
}
static float sampleGrid(const std::vector<float>& g, double x, double z) {   // a smooth surface through the coarse map (cubic B-spline)
  const double fx = clamp((x - LAND.x0) / CC, 1, CN - 3), fz = clamp((z - LAND.z0) / CC, 1, CN - 3); const int i = (int)fx, j = (int)fz;
  auto w = [](double t, double* o) { const double u = 1 - t; o[0] = u * u * u / 6; o[1] = (3 * t * t * t - 6 * t * t + 4) / 6; o[2] = (3 * u * u * u - 6 * u * u + 4) / 6;
    o[3] = t * t * t / 6; };
  double a[4], b[4], s = 0; w(fx - i, a); w(fz - j, b);
  for (int q = 0; q < 4; q++) for (int p = 0; p < 4; p++) s += b[q] * a[p] * g[(j + q - 1) * CN + i + p - 1];
  return (float)s;
}

// ---- rivers
static std::unordered_map<int, std::vector<std::pair<int, int>>> reachHash; constexpr double RH = 64;
static int cellKey(double x, double z, double s) { return (int)floor(x / s) * 8192 + (int)floor(z / s); }
static void traceRivers(const std::vector<int>& down, const std::vector<int>& order) {
  const float start = 420; std::vector<char> seen(CN * CN, 0), fed(CN * CN, 0);
  for (int k : order) if (flow[k] >= start && down[k] >= 0) fed[down[k]] = 1;
  for (size_t o = order.size(); o--;) {   // sources first: the highest places with enough water and nothing above them
    int k = order[o]; if (flow[k] < start || fed[k] || coarse[k] < 2) continue;
    struct Pt { double x, z, y, w; }; std::vector<Pt> pts; std::vector<std::vector<Pt>> runs; Dice wob{(uint32_t)k * 2654435761u | 1};
    auto flush = [&] { if (pts.size() > 2) runs.push_back(pts); pts.clear(); };
    for (int guard = 0; k >= 0 && guard < 4000; guard++) {
      const int i = k % CN, j = k / CN; const bool lake = lakeId[k] >= 0;
      pts.push_back({cx(i) + (lake ? 0 : wob.in(-5, 5)), cz(j) + (lake ? 0 : wob.in(-5, 5)), lake ? LAKES[lakeId[k]].y : filled[k] - 1.0, 1.5 + 0.05 * sqrt(flow[k])});
      if (lake) { flush(); while (k >= 0 && lakeId[k] >= 0) k = down[k]; if (k < 0 || seen[k]) break; continue; }
      if (coarse[k] < -1 || seen[k]) break; seen[k] = 1; k = down[k];
    }
    flush();
    for (auto& r : runs) {
      for (int pass = 0; pass < 3; pass++) for (size_t a = 1; a + 1 < r.size(); a++) { r[a].x = (r[a - 1].x + 2 * r[a].x + r[a + 1].x) / 4;
        r[a].z = (r[a - 1].z + 2 * r[a].z + r[a + 1].z) / 4; }
      std::vector<Reach> s; double y = r[0].y;
      for (size_t a = 0; a + 1 < r.size(); a++) { const double ny = std::max(-0.4, std::min(y - 0.02, r[a + 1].y));
        s.push_back({r[a].x, r[a].z, r[a + 1].x, r[a + 1].z, y, ny, r[a].w, r[a + 1].w}); y = ny; }
      STREAMS.push_back(s);
    }
  }
  for (int a = 0; a < (int)STREAMS.size(); a++) for (int b = 0; b < (int)STREAMS[a].size(); b++) {
    const Reach& r = STREAMS[a][b]; const double m = std::max(r.aw, r.bw) + 34;
    for (int i = (int)floor((std::min(r.ax, r.bx) - m) / RH); i <= (int)floor((std::max(r.ax, r.bx) + m) / RH); i++)
      for (int j = (int)floor((std::min(r.az, r.bz) - m) / RH); j <= (int)floor((std::max(r.az, r.bz) + m) / RH); j++) reachHash[i * 8192 + j].push_back({a, b});
  }
}
bool streamQuery(double x, double z, ReachHit& best, double margin) {
  auto it = reachHash.find(cellKey(x, z, RH)); if (it == reachHash.end()) return false; bool any = false; double score = 1e9;
  for (auto [a, b] : it->second) {
    const Reach& r = STREAMS[a][b]; const double ex = r.bx - r.ax, ez = r.bz - r.az, L2 = ex * ex + ez * ez, t = clamp(((x - r.ax) * ex + (z - r.az) * ez) / L2, 0, 1);
    const double d = hypot(x - r.ax - ex * t, z - r.az - ez * t), w = lerp(r.aw, r.bw, t); if (d > w + margin || d - w >= score) continue;
    const double L = sqrt(L2); score = d - w; any = true; best = {d, lerp(r.ay, r.by, t), w, ex / L, ez / L, (r.ay - r.by) / L};
  }
  return any;
}
// ---- lakes
static void findLakes(std::vector<int>& down) {
  lakeId.assign(CN * CN, -1); std::vector<int> st, cells;
  for (int k0 = 0; k0 < CN * CN; k0++) {
    if (lakeId[k0] != -1 || filled[k0] - coarse[k0] < 1.4f || coarse[k0] < 2) continue;
    cells.clear(); st = {k0}; lakeId[k0] = -2; float y = 1e9f;
    while (!st.empty()) { const int k = st.back(); st.pop_back(); cells.push_back(k); y = std::min(y, filled[k]);
      for (int d : {-1, 1, -CN, CN}) { const int m = k + d; if (m >= 0 && m < CN * CN && lakeId[m] == -1 && filled[m] - coarse[m] > 0.3f) { lakeId[m] = -2; st.push_back(m); } } }
    if (cells.size() < 24) { for (int k : cells) lakeId[k] = -3; continue; }   // too small to hold: the ground is simply level there
    LakeBody L{y - 0.35, 1e9, -1e9, 1e9, -1e9, (double)cells.size() * CC * CC};
    for (int k : cells) { lakeId[k] = (int)LAKES.size(); const double x = cx(k % CN), z = cz(k / CN); L.x0 = std::min(L.x0, x - CC); L.x1 = std::max(L.x1, x + CC);
      L.z0 = std::min(L.z0, z - CC); L.z1 = std::max(L.z1, z + CC); }
    LAKES.push_back(L);
  }
  for (int k = 0; k < CN * CN; k++) if (lakeId[k] < -1) { if (lakeId[k] == -3) coarse[k] = filled[k]; lakeId[k] = -1; }
  for (int k = 0; k < CN * CN; k++) if (lakeId[k] >= 0) for (int b = -2; b <= 2; b++) for (int a = -2; a <= 2; a++) {   // -2 - l: within two cells of lake l
    const int i = k % CN + a, j = k / CN + b; if (i >= 0 && j >= 0 && i < CN && j < CN && lakeId[j * CN + i] == -1) lakeId[j * CN + i] = -2 - lakeId[k]; }
}
// The lake whose water or shore this is, and how far inside it the place lies: 1 well inside, 0 beyond its edge. It is the same smooth surface as the ground's own
// (a cubic B-spline through the cells), so a shore is a curve. Asking cell by cell made every lake a set of 16 m squares, with a step along each side.
// Where two lakes lie close, each one's share is what it holds over the other's, so the answer falls to nothing on the ridge between them and never jumps
// from one lake's level to the other's.
int lakeNear(double x, double z, double& m) {
  m = 0; if (lakeId.empty()) return -1; const double fx = (x - LAND.x0) / CC, fz = (z - LAND.z0) / CC; const int i = (int)floor(fx), j = (int)floor(fz);
  if (i < 1 || j < 1 || i >= CN - 2 || j >= CN - 2 || lakeId[j * CN + i] == -1) return -1;   /* unmarked: no lake within two cells */
  auto w = [](double t, double* o) { const double u = 1 - t; o[0] = u * u * u / 6; o[1] = (3 * t * t * t - 6 * t * t + 4) / 6; o[2] = (3 * u * u * u - 6 * u * u + 4) / 6;
    o[3] = t * t * t / 6; };
  double a[4], b[4], share[16], all = 0; int ids[16], n = 0, best = -1; w(fx - i, a); w(fz - j, b);
  for (int q = 0; q < 4; q++) for (int p = 0; p < 4; p++) { const int id = lakeId[(j + q - 1) * CN + i + p - 1]; if (id < 0) continue;
    int k = 0; while (k < n && ids[k] != id) k++; if (k == n) { ids[n] = id; share[n++] = 0; } share[k] += b[q] * a[p]; all += b[q] * a[p]; }
  for (int k = 0; k < n; k++) if (share[k] > m) { m = share[k]; best = ids[k]; }
  m = std::max(0.0, 2 * m - all); return best;
}
int lakeAt(double x, double z) { double m; const int l = lakeNear(x, z, m); return m >= LAKE_EDGE ? l : -1; }

// ================================================================= the fine surface
double barHeight(double x, double z) {
  const double ex = landfall.x - barFrom.x, ez = landfall.z - barFrom.z, L2 = ex * ex + ez * ez; if (L2 < 1 || FAULT == Fault::NoBar) return -99;
  const double t = clamp(((x - barFrom.x) * ex + (z - barFrom.z) * ez) / L2, 0, 1), bend = sin(t * PI) * 34, L = sqrt(L2);
  const double px = barFrom.x + ex * t - ez / L * bend, pz = barFrom.z + ez * t + ex / L * bend, d = hypot(x - px, z - pz), w = 9 + vnoise(t * 9, 4) * 4;
  return lerp(1.35 + vnoise(x * 0.05, z * 0.05) * 0.4, -16, smooth(w, w + 40, d));
}
// Where the hollows lie (research note 2026-12-21-grass-soil-rain, and the note on tree forms and soil): in nearly level land, 0.6 to 2.4 m deep, with a flat floor
// and gentle sides, the long ones running down the slope. One place in a 300 m square may hold a long one and one in a 90 m square a small one.
static bool dipIn(int i, int j, bool lng, Dip& o) {
  const double cell = lng ? 300 : 90; Dice d((uint32_t)i * 73856093u ^ (uint32_t)j * 19349663u ^ (lng ? 977u : 1311u)); if (d() > (lng ? 0.62 : 0.4)) return false;
  o.x = (i + d.in(0.25, 0.75)) * cell; o.z = (j + d.in(0.25, 0.75)) * cell; const double big = d(), thin = d(), head = d() * TAU, deep = d();
  o.a = lng ? 42 + 88 * big * big : 9 + 15 * big; o.b = o.a * (lng ? 0.34 + 0.24 * thin : 0.65 + 0.3 * thin); o.c = cos(head); o.s = sin(head);
  o.deep = lng ? 0.9 + 1.5 * deep : 0.45 + 0.8 * deep; return true;
}
static double dipShare(double x, double z, bool lng, double& deep) {
  const double cell = lng ? 300 : 90; const int ci = (int)floor(x / cell), cj = (int)floor(z / cell); double best = 0; Dip o;
  for (int j = cj - 1; j <= cj + 1; j++) for (int i = ci - 1; i <= ci + 1; i++) { if (!dipIn(i, j, lng, o)) continue; double dx = x - o.x, dz = z - o.z;
    if (dx * dx + dz * dz > o.a * o.a * 1.9) continue; const double gx = sampleGrid(coarse, o.x + 24, o.z) - sampleGrid(coarse, o.x - 24, o.z), gz = sampleGrid(coarse, o.x,
      o.z + 24) - sampleGrid(coarse, o.x, o.z - 24), g = hypot(gx, gz), ground = sampleGrid(coarse, o.x, o.z);
    const double level = smooth(0.11, 0.05, g / 48) * smooth(4, 7, ground) * smooth(170, 110, ground); if (level < 0.05) continue;
    double inside; if (lakeNear(o.x, o.z, inside) >= 0) continue; if (g > 0.4) { o.c = gx / g; o.s = gz / g; }
    const double u = (dx * o.c + dz * o.s) / o.a, v = (-dx * o.s + dz * o.c) / o.b, r = sqrt(u * u + v * v) + 0.3 * fbm(x * 0.03 + 5, z * 0.03 + 19, 2);
    const double k = smooth(1, 0.55, r) * level; if (k > best) { best = k; deep = o.deep; } }
  return best;
}
double hollowAt(double x, double z, double* deep) {
  if (coarse.empty()) return 0; double d0 = 0, d1 = 0; const double a = dipShare(x, z, true, d0), b = dipShare(x, z, false, d1);
  if (deep) *deep = a > b ? d0 : d1; return std::max(a, b);
}
bool dipNear(double x, double z, double within, Dip& out) {
  const int n = (int)ceil(within / 300), ci = (int)floor(x / 300), cj = (int)floor(z / 300); double best = within; bool any = false; Dip o; const double q = 0;
  for (int j = cj - n; j <= cj + n; j++) for (int i = ci - n; i <= ci + n; i++) if (dipIn(i, j, true, o)) { const double far_ = hypot(o.x - x, o.z - z);
    if (far_ < best && hollowAt(o.x, o.z) > 0.9 + q) { best = far_; out = o; any = true; } }
  return any;
}
double landRaw(double x, double z) {
  double h = sampleGrid(coarse, x, z), m, deep = 0; const double base = h, dip = h > 4 ? hollowAt(x, z, &deep) : 0; const int lake = lakeNear(x, z, m);
  if (h > -6) {
    // A lake's basin is its own sediment, nearly level: the hills and cliffs of the open land fade out toward it. The lakes were found on the coarse land,
    // which knows nothing of those hills, so without this a hill would stand where the water is meant to lie.
    const double steep = smooth(40, 170, h), dry = smooth(1, 9, h), calm = std::max(smooth(0, LAKE_EDGE, m), 0.8 * dip), hills = 4 + 15 * steep;
    h += dry * (fbm(x * 0.011 + 7, z * 0.011, 4) * lerp(hills, std::min(hills, 1.0), calm) + fbm(x * 0.07, z * 0.07 + 9, 2) * lerp(0.5 + steep, 0.5, calm));
    const double rocky = (1 - calm) * steep * smooth(0.05, 0.4, fbm(x * 0.006 + 9, z * 0.006, 2) + 0.12);   // bands of cliff and ledge in the mountains
    if (rocky > 0) { /* beds of rock lie tilted and are not all as thick or as hard as each other, so no ledge runs level round a mountain */
      const double st = 13, w = h + x * 0.05 - z * 0.035 + fbm(x * 0.013 + 3, z * 0.013 + 5, 3) * 16, t = w / st, f = t - floor(t), hard = smooth(-0.15, 0.3, fbm(x * 0.02,
        z * 0.02 + 11, 2));
      h += (floor(t) + smooth(0.35, 0.9, f) - t) * st * rocky * 0.6 * hard; }
  }
  h -= deep * dip * (1 - smooth(0, LAKE_EDGE, m));
  ReachHit q; const bool brook = streamQuery(x, z, q, 30);
  if (const int l = lake; l >= 0 && m > 0) {   // still water lies level in the land, and the water makes its own margin: a terrace through the waterline
    // The coarse land gives the shore, since the lakes were found on it, but it is smooth over sixteen metres, and real ground is not: so a low relief is
    // laid on it, a hand or two high and tens of metres across, and the shore runs where that ground stands at the water's level. In flat land a hand of height
    // moves the shore by metres, into bays and points; on a hillside it hardly moves it at all. How far a place lies inside the shore is its depth there
    // over the bed's slope (the distance to a contour, to first order).
    const double y = LAKES[l].y; auto under = [&](double ax, double az) { return y - sampleGrid(coarse, ax, az) + 0.7 * fbm(ax * 0.025 + 31, az * 0.025 + 57, 3); };
    const double gx = (under(x + 4, z) - under(x - 4, z)) / 8, gz = (under(x, z + 4) - under(x, z - 4)) / 8, dw = under(x, z) / std::max(0.01, hypot(gx, gz));
    const double d = std::min(dw, (m - 0.15) * 25), deepest = std::min(6.0, 0.022 * sqrt(LAKES[l].area));   /* 1.9 m deep for a pond 85 m across */
    // The water makes a terrace through its own level, and the land's shape is kept wherever it fits inside that terrace. Inward the bed is dug to shelve
    // through shallows about four metres wide, drop, and level off at the lake's depth, deeper for a larger lake (the coarse hollow alone is only a film
    // deep); a bed that is deeper already is filled no higher than a curve that steepens away from the shore. Outward low ground is held up as a low bank,
    // and high ground is cut back to a curve that steepens the same way, so a hillside reaches the water over a foot of gentle ground, not as a wall.
    // Every depth and slope here is chosen by eye: no source gave them as numbers.
    if (d > 0) { const double bed = y - deepest * (1 - exp(-(0.1 * d + 0.35 * std::max(0.0, d - 4)) / deepest)) + 0.6 * (h - base) * smooth(1.5, 7, d);
      h = std::min(std::max(h, y - 0.1 * d - 0.02 * d * d), bed); }
    else { double to = std::max(h, y + std::min(0.4, -0.06 * d)); if (dw < 0) to = std::min(to, y - 0.06 * dw + 0.02 * dw * dw);
      h = lerp(h, to, smooth(0, 1, cbrt(m / (LAKE_EDGE / 2)))); }
  }
  if (brook) {
    const double bank = q.y + 0.4 + 0.3 * smooth(0, 6, q.d - q.w); if (q.d < q.w) { const double k = q.d / q.w; h = std::min(h, q.y - (0.5 + 0.22 * q.w) * (1 - k * k) - 0.12); }
      else h = lerp(h, lerp(bank, h, smooth(0, 30, q.d - q.w)), 1 - smooth(0, LAKE_EDGE, m));   /* a lake's margin is its own: the pull fades out, with no step */
  }
  const Rect isle{GRID.x0, GRID.x0 + GRID.size, GRID.z0, GRID.z0 + GRID.size}; h = lerp(-16, h, smooth(0, 70, rectDist(x, z, isle)));
  return std::max(h, barHeight(x, z));
}
// A tile keeps its heights in steps of 1/512 m from its own lowest point, which is itself on a whole step: neighbouring tiles agree on the edge they share.
// Building one new stretch of country asks for hundreds of tiles once. Kept for good, they grew by some 8 MB with every place visited, up to 57 MB; so a tile
// that nobody has asked for in a while is given back, and worked out again, the same to the last bit, if somebody does.
struct Tile { std::atomic<int> asked{0}; float lo; uint16_t h[(TILE_N + 1) * (TILE_N + 1)]; double at(int o) const { return lo + h[o] * (1.0 / 512); } };
static std::atomic<Tile*> tiles[TILES * TILES]; static std::mutex tileMx[32]; static std::atomic<int> landNow{0}, tilesKept{0};
static Tile* tileOf(int ti, int tj) {
  auto& slot = tiles[tj * TILES + ti]; if (Tile* t = slot.load(std::memory_order_acquire)) return t;
  std::lock_guard<std::mutex> l(tileMx[(ti * 7 + tj) & 31]); if (Tile* t = slot.load()) return t;
  static thread_local std::vector<float> raw; raw.resize((TILE_N + 1) * (TILE_N + 1)); float lo = 1e9f; const double ox = LAND.x0 + ti * TILE, oz = LAND.z0 + tj * TILE;
  for (int j = 0; j <= TILE_N; j++) for (int i = 0; i <= TILE_N; i++) {
    const float h = (float)landRaw(ox + i * CELL, oz + j * CELL); raw[j * (TILE_N + 1) + i] = h; lo = std::min(lo, h); }
  auto* t = new Tile; t->lo = floor(lo); for (size_t k = 0; k < raw.size(); k++) t->h[k] = (uint16_t)std::min(65535.0, floor((raw[k] - t->lo) * 512.0 + 0.5));
  slot.store(t, std::memory_order_release); tilesKept++; return t;
}
int landTiles() { return tilesKept; }
void landRest() {   // a sixty-fourth of the land each frame; a tile goes after 600 frames without a question
  static int part = 0; const int now = ++landNow; if (FAULT == Fault::KeepLand) return; part = (part + 1) & 63;
  for (int k = part; k < TILES * TILES; k += 64) if (Tile* t = tiles[k].load(std::memory_order_relaxed); t && now - t->asked.load(std::memory_order_relaxed) > 600) {
    tiles[k] = nullptr; delete t; tilesKept--; }
}
double landOnce(double x, double z) { return landRaw(x, z); }
double landH(double x, double z) {
  const double fx = (x - LAND.x0) / CELL, fz = (z - LAND.z0) / CELL; if (!(fx >= 0 && fz >= 0 && fx < TILE_N * TILES && fz < TILE_N * TILES)) return -24;
  const int i = (int)fx, j = (int)fz; Tile& t = *tileOf(i / TILE_N, j / TILE_N);
    if (const int now = landNow.load(std::memory_order_relaxed); t.asked.load(std::memory_order_relaxed) != now) t.asked.store(now, std::memory_order_relaxed);
    const double u = fx - i, w = fz - j;
    const int o = (j % TILE_N) * (TILE_N + 1) + i % TILE_N, n = TILE_N + 1;
  return (t.at(o) * (1 - u) + t.at(o + 1) * u) * (1 - w) + (t.at(o + n) * (1 - u) + t.at(o + n + 1) * u) * w;
}

// ================================================================= caves
static std::unordered_map<int, std::vector<int>> caveHash; constexpr double CH = 48;
static double rawSD(const Cave& c, const V& p, double* depth) {   // distance to the smooth union of the chambers
  double best = 1e9, dep = 0, sum = 0; const double k = 0.9;
  for (auto& n : c.nodes) {
    if (n.from < 0) continue; const CaveNode& a = c.nodes[n.from]; V ab = n.p.clone().sub(a.p), ap = p.clone().sub(a.p); const double t = clamp(ap.dot(ab) / ab.lengthSq(), 0, 1);
    ap.addScaledVector(ab, -t); const double r = lerp(a.r, n.r, t), floorY = -r * 0.5; double d = ap.length() - r; d = std::max(d, floorY - ap.y);   // a level floor to walk on
    if (d < best) { best = d; dep = lerp(a.depth, n.depth, t); } sum += exp(-std::min(40.0, d / k));
  }
  if (depth) *depth = dep; return sum > 0 ? std::min(best, -k * log(sum)) : best;
}
double caveSD(const Cave& c, const V& p) {
  const double d = rawSD(c, p, nullptr); if (d > 3) return d;
  return d + vnoise(p.x * 0.55 + p.y * 0.43, p.z * 0.55 - p.y * 0.37) * 0.32 + vnoise(p.x * 1.7 - p.y * 1.3, p.z * 1.7 + p.y * 1.1) * 0.1;
}
double caveDepth(const Cave& c, const V& p) { double d; rawSD(c, p, &d); return d; }
const Cave* caveNear(const V& p, double m) {
  auto it = caveHash.find(cellKey(p.x, p.z, CH)); if (it == caveHash.end()) return nullptr;
  for (int k : it->second) { auto& c = CAVES[k]; if (p.x > c.lo.x - m && p.x < c.hi.x + m && p.y > c.lo.y - m && p.y < c.hi.y + m && p.z > c.lo.z - m
    && p.z < c.hi.z + m) return &c; }
  return nullptr;
}
double caveShade(const V& p) {
  const Cave* c = caveNear(p); if (!c || p.y > landH(p.x, p.z) - 0.1) return 0; double d; const double s = rawSD(*c, p, &d);
  return s > 1.5 ? 0 : 1 - exp(-std::max(0.0, d - 2) / 6.5);   // daylight fades with every metre from the mouth
}
static bool digCave(double x, double z, Dice& dice, double gentlest = 0.42) {
  const double h = landRaw(x, z), e = 4; if (h < 7) return false; V g{landRaw(x + e, z) - landRaw(x - e, z), 0, landRaw(x, z + e) - landRaw(x, z - e)};
    const double slope = g.length() / (2 * e);
  if (slope < gentlest || slope > 1.8) return false; ReachHit q; if (streamQuery(x, z, q, 16) || lakeAt(x, z) >= 0) return false;
  for (auto& c : CAVES) if (hypot(c.mouth.x - x, c.mouth.z - z) < 170) return false;
  Cave c; c.id = (int)CAVES.size(); c.mouth = {x, h, z}; c.in = g.normalize(); const double r0 = dice.in(1.9, 2.6);
  c.nodes.push_back({c.mouth.clone().addScaledVector(c.in, -2.5).add({0, r0 * 0.4, 0}), r0, 0, -1}); const int want = 7 + (int)(dice() * 9);
  auto grow = [&](int from, V dir, int count) {
    int at = from; for (int k = 0; k < count; k++) {
      const CaveNode a = c.nodes[at]; dir.applyAxisAngle({0, 1, 0}, dice.in(-0.6, 0.6)); const double len = dice.in(5, 9), drop = k < 2 ? 0.15 : dice.in(0, 2.2),
        r = k > 1 && dice() < 0.3 ? dice.in(3.4, 5.2) : dice.in(1.7, 2.9);
      V p = a.p.clone().addScaledVector(dir, len); p.y -= drop; const double roof = landRaw(p.x, p.z);
      if (k > 0 && p.y + r + 2.5 > roof) { p.y = roof - r - 2.5; if (a.p.y - p.y > 4.5) return; }
        if (p.y - r < 1.6 || (streamQuery(p.x, p.z, q, r + 3) && q.y > p.y - r - 1)) return;
      c.nodes.push_back({p, r, a.depth + len, at}); at = (int)c.nodes.size() - 1;
    } };
  grow(0, c.in, want); if ((int)c.nodes.size() < 6) return false; const int main_ = (int)c.nodes.size();
  if (dice() < 0.7) grow(2 + (int)(dice() * (main_ - 3)), c.in.clone().applyAxisAngle({0, 1, 0}, dice() < 0.5 ? 1.3 : -1.3), 3 + (int)(dice() * 4));
  c.lo = {1e9, 1e9, 1e9}; c.hi = {-1e9, -1e9, -1e9}; const CaveNode* low = &c.nodes[0];
  for (auto& n : c.nodes) { c.lo = {std::min(c.lo.x, n.p.x - n.r - 1), std::min(c.lo.y, n.p.y - n.r - 1), std::min(c.lo.z, n.p.z - n.r - 1)};
    c.hi = {std::max(c.hi.x, n.p.x + n.r + 1), std::max(c.hi.y, n.p.y + n.r + 1), std::max(c.hi.z, n.p.z + n.r + 1)};
    if (n.depth > 14 && n.p.y - n.r * 0.5 < low->p.y - low->r * 0.5) low = &n; }
  if (dice() < 0.55 && low->depth > 14) c.waterY = low->p.y - low->r * 0.5 + dice.in(0.7, 1.5);
  auto wall = [&](int k, double up) { const CaveNode& n = c.nodes[k]; const double a = dice() * TAU; V d{cos(a), up, sin(a)}, p = n.p; d.normalize(); for (int s = 0; s < 40;
    s++) { const double sd = caveSD(c, p); if (sd > -0.02) break; p.addScaledVector(d, std::max(0.03, -sd * 0.7)); }
    return CaveSite{p, d.negate(), dice.in(0.8, 1.3), (int)(dice() * 3)}; };
  if (dice() < 0.12 || CAVES.size() == 3) for (int k = 0, m = 2 + (int)(dice() * 3); k < m; k++) c.gems.push_back(wall(main_ - 1 - (int)(dice() * (main_ / 2)), dice.in(-0.5,
    0.6)));
  if (dice() < 0.35 || CAVES.empty()) for (int k = 0, m = 2 + (int)(dice() * 3); k < m; k++) c.art.push_back(wall(1 + (int)(dice() * 2), 0.12));
  for (int i = (int)floor((c.lo.x - 2) / CH); i <= (int)floor((c.hi.x + 2) / CH); i++) for (int j = (int)floor((c.lo.z - 2) / CH); j <= (int)floor((c.hi.z + 2) / CH);
    j++) caveHash[i * 8192 + j].push_back(c.id);
  CAVES.push_back(c); return true;
}

// ================================================================= putting it together
static void joinIsland() {   // the gentlest beach facing the mainland, and the nearest shore across from it
  double best = 1e9; for (double a = 150; a < 250; a += 2) {
    const double c = cos(a * D2R), s = sin(a * D2R); double r = 340; while (r > 150 && H(IC.x + c * r, IC.z + s * r) < 0.9) r -= 1.5;
    const double rise = H(IC.x + c * (r - 25), IC.z + s * (r - 25)); double m = 380; while (m < 2400 && sampleGrid(coarse, IC.x + c * m, IC.z + s * m) < 3) m += 8;
    const double cost = fabs(rise - 3) * 60 + m; if (cost < best) { best = cost; barFrom = {IC.x + c * (r - 4), 0, IC.z + s * (r - 4)};
      landfall = {IC.x + c * (m + 12), 0, IC.z + s * (m + 12)}; }
  }
}
void buildLand() {
  coarse.resize(CN * CN); std::vector<int> down, order; for (int j = 0; j < CN; j++) for (int i = 0; i < CN; i++) coarse[j * CN + i] = (float)shape(cx(i), cz(j));
  for (int pass = 0; pass < 4; pass++) {   // running water cuts valleys, and their sides slump into them
    drain(down, order); gather(down, order); std::vector<float> was = coarse;
    for (int j = 1; j < CN - 1; j++) for (int i = 1; i < CN - 1; i++) { const int k = j * CN + i; if (was[k] < 1) continue;
      const double cut = std::min(9.0, 1.5 * log(1 + flow[k] / 30)) * smooth(2, 40, was[k]);
      coarse[k] = std::max(1.5f, (float)(was[k] - cut)); }
    was = coarse; for (int j = 1; j < CN - 1; j++) for (int i = 1; i < CN - 1; i++) { const int k = j * CN + i; if (was[k] < 1) continue;
      const float avg = (was[k - 1] + was[k + 1] + was[k - CN] + was[k + CN]) / 4; coarse[k] = (float)lerp(was[k], avg, 0.35); }
  }
  drain(down, order); findLakes(down); gather(down, order); joinIsland(); traceRivers(down, order); landfall.y = landRaw(landfall.x, landfall.z);
  std::vector<float>().swap(filled); std::vector<float>().swap(flow);   // only the tracing needed them
  // one near the way in
  Dice dice{20261219}; for (int t = 0; t < 4000 && CAVES.empty(); t++) { const double a = dice() * TAU, d = 60 + dice() * (240 + t * 0.35);
    digCave(landfall.x + cos(a) * d, landfall.z + sin(a) * d, dice, 0.2); }
  for (int t = 0; t < 2600 && CAVES.size() < 80; t++) digCave(dice.in(LAND.x0 + 300, LAND.x0 + LAND.size - 300), dice.in(LAND.z0 + 300, LAND.z0 + LAND.size - 300), dice);
}
