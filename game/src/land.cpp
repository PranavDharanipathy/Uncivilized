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
static std::vector<float> coarse, filled, flow; static std::vector<int> lakeId;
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
}
int lakeAt(double x, double z) {
  const int i = (int)floor((x - LAND.x0) / CC), j = (int)floor((z - LAND.z0) / CC); if (i < 0 || j < 0 || i >= CN - 1 || j >= CN - 1 || lakeId.empty()) return -1;
  for (int k : {j * CN + i, j * CN + i + 1, (j + 1) * CN + i, (j + 1) * CN + i + 1}) if (lakeId[k] >= 0) return lakeId[k];
  return -1;
}

// ================================================================= the fine surface
double barHeight(double x, double z) {
  const double ex = landfall.x - barFrom.x, ez = landfall.z - barFrom.z, L2 = ex * ex + ez * ez; if (L2 < 1 || FAULT == Fault::NoBar) return -99;
  const double t = clamp(((x - barFrom.x) * ex + (z - barFrom.z) * ez) / L2, 0, 1), bend = sin(t * PI) * 34, L = sqrt(L2);
  const double px = barFrom.x + ex * t - ez / L * bend, pz = barFrom.z + ez * t + ex / L * bend, d = hypot(x - px, z - pz), w = 9 + vnoise(t * 9, 4) * 4;
  return lerp(1.35 + vnoise(x * 0.05, z * 0.05) * 0.4, -16, smooth(w, w + 40, d));
}
double landRaw(double x, double z) {
  double h = sampleGrid(coarse, x, z);
  if (h > -6) {
    const double steep = smooth(40, 170, h), dry = smooth(1, 9, h); h += dry * (fbm(x * 0.011 + 7, z * 0.011, 4) * (4 + 15 * steep) + fbm(x * 0.07, z * 0.07 + 9,
      2) * (0.5 + steep));
    const double rocky = steep * smooth(0.05, 0.4, fbm(x * 0.006 + 9, z * 0.006, 2) + 0.12);   // bands of cliff and ledge in the mountains
    if (rocky > 0) { const double st = 9, t = h / st, f = t - floor(t); h = lerp(h, (floor(t) + smooth(0.45, 0.85, f)) * st, rocky * 0.6); }
  }
  if (const int l = lakeAt(x, z); l >= 0) {   // the bed is hollowed, and the rim is never lower than the water
    const double y = LAKES[l].y, deep = sampleGrid(filled, x, z) - sampleGrid(coarse, x, z); h = deep > 0.9 ? std::min(h, y - 0.4 - (deep - 0.9) * 0.9) : std::max(h,
      y + 0.35 + (0.9 - deep) * 0.5);
  }
  ReachHit q; if (streamQuery(x, z, q, 30)) {
    const double bank = q.y + 0.4 + 0.3 * smooth(0, 6, q.d - q.w); if (q.d < q.w) { const double k = q.d / q.w; h = std::min(h, q.y - (0.5 + 0.22 * q.w) * (1 - k * k) - 0.12); }
      else if (lakeAt(x, z) < 0) h = lerp(bank, h, smooth(0, 30, q.d - q.w));
  }
  const Rect isle{GRID.x0, GRID.x0 + GRID.size, GRID.z0, GRID.z0 + GRID.size}; h = lerp(-16, h, smooth(0, 70, rectDist(x, z, isle)));
  return std::max(h, barHeight(x, z));
}
static std::atomic<float*> tiles[TILES * TILES]; static std::mutex tileMx[32];
static const float* tileOf(int ti, int tj) {
  auto& slot = tiles[tj * TILES + ti]; if (const float* t = slot.load(std::memory_order_acquire)) return t;
  std::lock_guard<std::mutex> l(tileMx[(ti * 7 + tj) & 31]); if (const float* t = slot.load()) return t;
  auto* t = new float[(TILE_N + 1) * (TILE_N + 1)]; const double ox = LAND.x0 + ti * TILE, oz = LAND.z0 + tj * TILE;
  for (int j = 0; j <= TILE_N; j++) for (int i = 0; i <= TILE_N; i++) t[j * (TILE_N + 1) + i] = (float)landRaw(ox + i * CELL, oz + j * CELL);
  slot.store(t, std::memory_order_release); return t;
}
double landH(double x, double z) {
  const double fx = (x - LAND.x0) / CELL, fz = (z - LAND.z0) / CELL; if (!(fx >= 0 && fz >= 0 && fx < TILE_N * TILES && fz < TILE_N * TILES)) return -24;
  const int i = (int)fx, j = (int)fz; const float* t = tileOf(i / TILE_N, j / TILE_N); const double u = fx - i, w = fz - j;
    const int o = (j % TILE_N) * (TILE_N + 1) + i % TILE_N, n = TILE_N + 1;
  return (t[o] * (1 - u) + t[o + 1] * u) * (1 - w) + (t[o + n] * (1 - u) + t[o + n + 1] * u) * w;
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
  // one near the way in
  Dice dice{20261219}; for (int t = 0; t < 4000 && CAVES.empty(); t++) { const double a = dice() * TAU, d = 60 + dice() * (240 + t * 0.35);
    digCave(landfall.x + cos(a) * d, landfall.z + sin(a) * d, dice, 0.2); }
  for (int t = 0; t < 2600 && CAVES.size() < 80; t++) digCave(dice.in(LAND.x0 + 300, LAND.x0 + LAND.size - 300), dice.in(LAND.z0 + 300, LAND.z0 + LAND.size - 300), dice);
}
