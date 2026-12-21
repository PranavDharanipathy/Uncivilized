#include "iso.h"

Geo isoMesh(const V& lo, const V& hi, double cell, const std::function<double(const V&)>& f) {
  constexpr int B = 8; const int nx = (int)ceil((hi.x - lo.x) / cell), ny = (int)ceil((hi.y - lo.y) / cell), nz = (int)ceil((hi.z - lo.z) / cell); Geo g;
    std::unordered_map<int64_t, uint32_t> made;
  auto key = [&](int x, int y, int z) { return ((int64_t)z * (ny + 2) + y) * (nx + 2) + x; }; std::vector<float> s((B + 2) * (B + 2) * (B + 2));
  struct Edge { int x, y, z, axis; bool up; }; std::vector<Edge> edges;
  for (int bz = 0; bz < nz; bz += B) for (int by = 0; by < ny; by += B) for (int bx = 0; bx < nx; bx += B) {
    const double half = B * cell / 2; if (fabs(f({lo.x + bx * cell + half, lo.y + by * cell + half, lo.z + bz * cell + half})) > half * 2.6) continue;
    auto at = [&](int x, int y, int z) -> float& { return s[((size_t)z * (B + 2) + y) * (B + 2) + x]; };
    for (int z = 0; z <= B + 1; z++) for (int y = 0; y <= B + 1; y++) for (int x = 0; x <= B + 1;
      x++) at(x, y, z) = (float)f({lo.x + (bx + x) * cell, lo.y + (by + y) * cell, lo.z + (bz + z) * cell});
    // one vertex in every cell the surface passes through (one layer beyond the block, shared with its neighbours)
    for (int z = 0; z <= B; z++) for (int y = 0; y <= B; y++) for (int x = 0; x <= B; x++) {
      float c[8]; int in = 0; for (int k = 0; k < 8; k++) { c[k] = at(x + (k & 1), y + (k >> 1 & 1), z + (k >> 2)); in += c[k] < 0; } if (in == 0 || in == 8) continue;
      const int64_t id = key(bx + x, by + y, bz + z); if (made.count(id)) continue; V sum; int n = 0;
      for (int a = 0; a < 8; a++) for (int d : {1, 2, 4}) { const int b = a | d; if (b == a || (c[a] < 0) == (c[b] < 0)) continue; const double t = c[a] / (c[a] - c[b]);
        sum.add({(a & 1) + (d == 1 ? t : 0), (a >> 1 & 1) + (d == 2 ? t : 0), (a >> 2) + (d == 4 ? t : 0)}); n++; }
      sum.multiplyScalar(1.0 / n); made[id] = g.vert(lo.x + (bx + x + sum.x) * cell, lo.y + (by + y + sum.y) * cell, lo.z + (bz + z + sum.z) * cell);
    }
    for (int z = 0; z < B; z++) for (int y = 0; y < B; y++) for (int x = 0; x < B; x++) {
      const float a = at(x + 1, y + 1, z + 1); const int X = bx + x + 1, Y = by + y + 1, Z = bz + z + 1;
      if ((a < 0) != (at(x + 2, y + 1, z + 1) < 0)) edges.push_back({X, Y, Z, 0, a < 0}); if ((a < 0) != (at(x + 1, y + 2, z + 1) < 0)) edges.push_back({X, Y, Z, 1, a < 0});
        if ((a < 0) != (at(x + 1, y + 1, z + 2) < 0)) edges.push_back({X, Y, Z, 2, a < 0});
    }
  }
  for (auto& e : edges) {   // a quad for every grid edge the surface crosses, joining the four cells round it
    const int u[3][3] = {{0, 1, 0}, {0, 0, 1}, {1, 0, 0}}, w[3][3] = {{0, 0, 1}, {1, 0, 0}, {0, 1, 0}}; uint32_t v[4]; bool ok = true;
    for (int k = 0; k < 4; k++) { const int p = k == 1 || k == 2, q = k >= 2; auto it = made.find(key(e.x - p * u[e.axis][0] - q * w[e.axis][0],
      e.y - p * u[e.axis][1] - q * w[e.axis][1], e.z - p * u[e.axis][2] - q * w[e.axis][2])); if (it == made.end()) { ok = false; break; } v[k] = it->second; }
    if (!ok) continue; if (e.up) { g.tri(v[0], v[1], v[2]); g.tri(v[0], v[2], v[3]); } else { g.tri(v[0], v[2], v[1]); g.tri(v[0], v[3], v[2]); }
  }
  return g.normals();
}
