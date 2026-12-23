// Insects: thirteen kinds, each built and moved as its own animal. They come by, land and rest on real surfaces, and can be snatched and eaten.
// Sizes, colours, beat rates and stroke angles are from research/r-animals (C68 to C107) unless a line says they are tuned or chosen by eye.
#include "audio.h"
#include "climate.h"
#include "foliage.h"
#include "game.h"
#include "land.h"
#include "shapes.h"

using std::vector; using std::function;
namespace { struct V2 { double x, y; }; }
static V mix(const V& a, const V& b, double t) { return {lerp(a.x, b.x, t), lerp(a.y, b.y, t), lerp(a.z, b.z, t)}; }
std::vector<Bug> BUGS;
enum Kind { Monarch, Morpho, Swallowtail, Owl, Sulphur, Skimmer, Demoiselle, Rhino, Bee, Hawkmoth, Hopper, Cicada, Firefly };
static_assert(Firefly + 1 == BUG_KINDS);
namespace { struct Set3 { double flap = 0, sweep = 0, pitch = 0; }; }                          // how one pair of wings is held, in radians
// smear below 0: the hind wings are pleated shut. legs: 0 standing, 1 drawn in; above 1: lantern lit
namespace { struct BugPose { V p; Q q; Set3 fore, hind; double smear = 0, legs = 0; }; }
namespace { struct Look {
  const char* name; double hz, mid, amp, lag; double speed, accel, turn, pitch; double lo, hi; double food, warm, stay, hum; Set3 fore, hind; double shut;
}; }
static const Look LOOK[BUG_KINDS] = {
  // beats a second, middle and half-swing of the stroke, how far the hind wings lag (share of a beat; below 0 they lead) | m/s, m/s2, rad/s, body tilt | flying height | food,
  // coldest air, rest, hum | at rest
  {"monarch butterfly", 10.4, 0.20, 1.14, 0.03, 1.4, 5, 3.2, 0.25, 0.5, 2.4, 4, 13, 9, 0, {1.535, 0.42, 0}, {1.46, 0.05, 0}, 0},
  {"blue morpho", 6.3, 0.18, 1.06, 0.03, 1.5, 5, 2.6, 0.18, 0.7, 2.8, 5, 17, 9, 0, {1.535, 0.40, 0}, {1.46, 0.05, 0}, 0},
  {"swallowtail", 11, 0.22, 1.05, 0.03, 2.4, 9, 4.5, 0.25, 0.5, 2.6, 4, 13, 7, 0, {1.535, 0.35, 0}, {1.46, 0.05, 0}, 0},
  {"owl butterfly", 6, 0.18, 1.05, 0.03, 1.6, 5, 2.6, 0.18, 0.6, 2.2, 5, 18, 30, 0, {1.535, 0.62, 0}, {1.46, 0.05, 0}, 0},
  {"sulphur butterfly", 11, 0.20, 1.10, 0.03, 2.0, 8, 4.5, 0.25, 0.4, 2.0, 3, 14, 6, 0, {1.535, 0.38, 0}, {1.46, 0.05, 0}, 0},
  {"dragonfly", 28, 0.06, 0.55, -0.25, 4.5, 22, 9, 0.04, 0.6, 2.8, 5, 15, 8, 112, {-0.08, -0.10, 0}, {-0.10, 0.06, 0}, 0},
  {"damselfly", 16, 0.25, 1.15, 0.04, 0.9, 6, 6, 0.30, 0.2, 0.9, 4, 14, 10, 0, {1.47, 1.02, 0}, {1.49, 1.05, 0}, 0},
  {"rhinoceros beetle", 32, 0.15, 1.30, 0, 2.2, 3, 1.6, 0.62, 0.8, 2.4, 8, 18, 30, 96, {0, 0, 0}, {0.02, 1.42, 0}, -1.22},
  {"honeybee", 230, 0.10, 0.79, 0, 2.6, 12, 8, 0.35, 0.3, 1.5, 2, 12, 3, 230, {0.10, 1.18, -0.10}, {0.06, 1.10, -0.06}, 0},
  {"hawkmoth", 26, 0.15, 0.88, 0.03, 3.6, 14, 6, 0.42, 0.5, 2.2, 6, 12, 14, 78, {-0.16, 0.86, -0.10}, {-0.12, 0.62, 0}, 0},
  {"grasshopper", 25, 0.10, 0.90, 0.10, 2.4, 6, 3, 0.20, 0.1, 1.0, 8, 14, 9, 100, {0.10, 1.50, -1.25}, {0.05, 1.50, -1.20}, -0.90},
  {"cicada", 47, 0.10, 1.05, 0.02, 2.2, 8, 3, 0.86, 1.2, 3.5, 7, 20, 40, 188, {0.10, 1.46, -0.72}, {0.05, 1.42, -0.62}, -0.27},
  {"firefly", 40, 0.15, 1.10, 0, 0.6, 3, 3, 0.70, 0.4, 1.5, 2, 15, 12, 0, {0, 0, 0}, {0.02, 1.45, 0}, -0.70}};
const char* bugName(int k) { return LOOK[k].name; } double bugFood(int k) { return LOOK[k].food; }

// ---- building. Models face +x and stand with the wings spread flat; the shader (insectPose) turns each wing about its hinge. uv.x = part x 10 + 1 + sheen x 8,
// ex.xyz = the wing's hinge, or where a leg goes when it is drawn in. Parts: 0 body, 1 front wing (or wing case), 2 hind wing, 4 leg, 5 lantern.
namespace { struct Paint { Color c; double sheen = 0; }; }
using Coloured = function<Paint(const V& p, const V& n)>;
static void put(Geo& g, Geo q, const Coloured& f, int part = 0) {
  for (auto& v : q.v) { const Paint t = f({v.p[0], v.p[1], v.p[2]}, {v.n[0], v.n[1], v.n[2]}); v.c[0] = (float)t.c.r; v.c[1] = (float)t.c.g; v.c[2] = (float)t.c.b;
    v.uv[0] = (float)(part * 10 + 1 + t.sheen * 8); v.uv[1] = 0; v.ex[0] = v.ex[1] = v.ex[2] = v.ex[3] = 0; }
  g.append(q);
}
static void put(Geo& g, Geo q, const Color& c, double sheen = 0, int part = 0) { put(g, std::move(q), [&](const V&, const V&) { return Paint{c, sheen}; }, part); }
static Geo ball(const V& c, double x, double y, double z, int n = 12) { Geo g = gSphere(1, n, n * 2 / 3); g.scale(x, y, z); g.normals(); g.translate(c.x, c.y, c.z); return g; }
// a value that passes smoothly through given points {at, value}
static double through(const vector<V2>& k, double x) {
  const int n = (int)k.size(); if (x <= k[0].x) return k[0].y; if (x >= k[n - 1].x) return k[n - 1].y; int i = 0; while (x > k[i + 1].x) i++;
  auto slope = [&](int j) { const int a = std::max(0, j - 1), b = std::min(n - 1, j + 1); return (k[b].y - k[a].y) / (k[b].x - k[a].x); };
  const double h = k[i + 1].x - k[i].x, t = (x - k[i].x) / h, t2 = t * t, t3 = t2 * t;
  return (2 * t3 - 3 * t2 + 1) * k[i].y + (t3 - 2 * t2 + t) * h * slope(i) + (3 * t2 - 2 * t3) * k[i + 1].y + (t3 - t2) * h * slope(i + 1);
}
// a tube with rings put in by a smooth curve through the given ones, so that stripes and seams have points to sit on
static Geo tube(const vector<Ring>& k, int n, int around) {
  auto run = [&](auto get) { vector<V2> o; for (size_t i = 0; i < k.size(); i++) o.push_back({(double)i, get(k[i])}); return o; };
  const auto X = run([](const Ring& q) { return q.c.x; }), Y = run([](const Ring& q) { return q.c.y; }), Z = run([](const Ring& q) { return q.c.z; });
  const auto A = run([](const Ring& q) { return q.w; }), B = run([](const Ring& q) { return q.h; }); vector<Ring> o;
  for (int i = 0; i <= n; i++) { const double t = (double)(k.size() - 1) * i / n;
    o.push_back({{through(X, t), through(Y, t), through(Z, t)}, std::max(1e-5, through(A, t)), std::max(1e-5, through(B, t))}); }
  return sweep(o, around);
}
// Fur: single hairs, each a thin cone, spread evenly over a surface. They lean back, and are shaded like the skin they stand on, so that the coat reads as soft.
static void hairs(Geo& g, const Geo& over, int count, double len, double thick, double lean, const Coloured& f) {
  vector<double> sum; double all = 0; auto P = [&](uint32_t i) { return V{over.v[i].p[0], over.v[i].p[1], over.v[i].p[2]}; };
    auto N = [&](uint32_t i) { return V{over.v[i].n[0], over.v[i].n[1], over.v[i].n[2]}; };
  for (size_t i = 0; i + 2 < over.i.size(); i += 3) { V c; c.crossVectors(P(over.i[i + 1]).sub(P(over.i[i])), P(over.i[i + 2]).sub(P(over.i[i]))); all += c.length();
    sum.push_back(all); }
  Geo o; for (int i = 0; i < count; i++) { const double at = all * (i + 0.5) / count, u0 = hash2(i, 17), v0 = hash2(i, 91), far_ = u0 + v0 > 1 ? 1 : 0, u = far_ ? 1 - u0 : u0,
    w = far_ ? 1 - v0 : v0;
    const size_t t = std::min(sum.size() - 1, (size_t)(std::lower_bound(sum.begin(), sum.end(), at) - sum.begin())) * 3;
      const V a = P(over.i[t]), b = P(over.i[t + 1]), c = P(over.i[t + 2]);
    const V p = a.clone().addScaledVector(b.clone().sub(a), u).addScaledVector(c.clone().sub(a), w); V n = N(over.i[t]).add(N(over.i[t + 1])).add(N(over.i[t + 2])).normalize();
    V d = n.clone().add({-lean + (hash2(i, 5) - 0.5) * 0.7, (hash2(i, 6) - 0.5) * 0.7, (hash2(i, 7) - 0.5) * 0.7}).normalize(), e, h;
      e.crossVectors(d, fabs(d.x) < 0.8 ? V{1, 0, 0} : V{0, 0, 1}).normalize(); h.crossVectors(d, e);
    const V tip = p.clone().addScaledVector(d, len * (0.55 + 0.75 * hash2(i, 8))); Paint q = f(p, n); const double k = 0.75 + 0.6 * hash2(i, 9); uint32_t id[4];
    for (int j = 0; j < 4; j++) { V x = tip; if (j < 3) { const double y = j * TAU / 3; x = p.clone().addScaledVector(e, cos(y) * thick).addScaledVector(h, sin(y) * thick); }
      const double bright = k * (j < 3 ? 0.65 : 1.2); id[j] = o.vert(x.x, x.y, x.z, n.x, n.y, n.z, 1, 0); Vtx& z = o.v.back(); z.c[0] = (float)(q.c.r * bright);
        z.c[1] = (float)(q.c.g * bright); z.c[2] = (float)(q.c.b * bright);
      z.ex[0] = z.ex[1] = z.ex[2] = z.ex[3] = 0; }
    for (int j = 0; j < 3; j++) o.tri(id[j], id[(j + 1) % 3], id[3]); }
  g.append(o);
}
namespace { struct Spot { double x, z, r, t; int cell; bool top, vein; }; }   // where on a wing: metres from the hinge; share of the way out; place between two veins
namespace { struct Wing {   // private to this file, as birds.cpp has its own
  int part = 1; V hinge; function<V(double a, double r)> at;   // a runs from the front edge to the back edge, r from the root out
  vector<double> veins, rings; double half = 0.0002, thick = 0.00012; function<Paint(const Spot&)> paint; int copies = 1;
  function<bool(int cell, double t, double r)> plain; function<double(double x, double z)> level;   // where no vein shows; how high the skin stands there
}; }
static Wing fan(int part, const V& hinge, vector<V2> edge, double scale, double cup) {   // a broad wing: its veins spread like a fan. edge: {degrees from straight ahead, mm}
  Wing w; w.part = part; w.hinge = hinge; const double a0 = edge.front().x, a1 = edge.back().x;
  w.at = [=](double a, double r) { const double deg = lerp(a0, a1, a), R = through(edge, deg) * scale * r, q = deg * PI / 180;
    return V{cos(q) * R, sin(r * PI * 0.8) * cup, sin(q) * R}; };
  w.level = [=](double x, double z) { return sin(hypot(x, z) / (through(edge, atan2(z, x) * 180 / PI) * scale) * PI * 0.8) * cup; };
  return w;
}
static Wing blade(int part, const V& hinge, vector<V> k, double L, double cup) {         // a long wing: veins run along it. k: {share of the length, front edge, back edge}
  Wing w; w.part = part; w.hinge = hinge; vector<V2> f, b; for (auto& q : k) { f.push_back({q.x, q.y}); b.push_back({q.x, q.z}); }
  w.at = [=](double a, double r) { return V{lerp(through(f, r), through(b, r), a) * L, sin(a * PI) * cup * (1 - r * 0.6), r * L}; };
  return w;
}
static void mount(Geo& g, const Wing& w, int side, double phase = 0) { for (auto& v : g.v) { v.p[0] += (float)w.hinge.x; v.p[1] += (float)w.hinge.y;
  v.p[2] = (float)(side * (v.p[2] + w.hinge.z));
  v.ex[0] = (float)w.hinge.x; v.ex[1] = (float)w.hinge.y; v.ex[2] = (float)(side * w.hinge.z); v.ex[3] = 0; v.uv[1] = (float)phase; if (side < 0) v.n[2] = -v.n[2]; }
  if (side < 0) for (size_t i = 0; i + 2 < g.i.size(); i += 3) std::swap(g.i[i + 1], g.i[i + 2]); }   // mirrored, so its outside must be turned round again
// A round mark on a broad wing, in rings of colour from the middle out, just above the skin. faces: 1 above, 2 below, 3 both
static void mark(Geo& out, const Wing& w, double a, double r, double R, const vector<std::pair<double, Paint>>& bands, int faces, int n) {
  const V o = w.at(a, r); for (int side : {-1, 1}) for (int f = 0; f < 2; f++) if (faces >> f & 1) { Geo g; double in = 0;
    const double lift = f ? -w.thick * 0.5 - 0.00032 : w.thick * 0.5 + 0.00010;
    for (auto& [e, paint] : bands) { const uint32_t at = (uint32_t)g.v.size();
      for (int k = 0; k < 2; k++) for (int i = 0; i < n; i++) { const double q = i * TAU / n, d = (k ? e : in) * R, x = o.x + cos(q) * d, z = o.z + sin(q) * d;
          g.vert(x, w.level(x, z) + lift, z, 0, 1, 0, w.part * 10 + 1 + paint.sheen * 8, 0); Vtx& v = g.v.back(); v.c[0] = (float)paint.c.r; v.c[1] = (float)paint.c.g;
            v.c[2] = (float)paint.c.b; }
      for (int i = 0; i < n; i++) { const uint32_t A = at + i, B = at + (i + 1) % n; if (in > 0) g.tri(A, B, A + n); g.tri(B, B + n, A + n); } in = e; }
    g.normals(); mount(g, w, side); out.append(g); }
}
// The skin of a wing: two painted faces a tenth of a millimetre apart, closed round the edge. Its points sit on the veins and just beside them, so a vein is a crisp line.
static void skin(Geo& out, const Wing& w, bool fine) {
  struct Col { double a; int cell; double t; bool vein; int push; }; vector<Col> col; const int C = (int)w.veins.size() - 1;
  for (int c = 0; c < C; c++) { const double a = w.veins[c], b = w.veins[c + 1]; auto add = [&](double t, bool v, int p) { col.push_back({lerp(a, b, t), c, t, v, p}); };
    add(0, true, 1); if (fine) add(0, false, 2); if (fine) { add(0.34, false, 0); add(0.66, false, 0); } else add(0.5, false, 0);
    if (fine) add(1, false, -2); add(1, true, -1); }
  const int n = (int)col.size(), m = (int)w.rings.size();
  for (int k = 0; k < w.copies; k++) for (int side : {-1, 1}) { Geo g;
    for (int f = 0; f < 2; f++) for (int j = 0; j < m; j++) for (int i = 0; i < n; i++) { const Col& q = col[i]; const double r = w.rings[j]; double a = q.a;
      const double across = std::max(1e-5, w.at(w.veins[q.cell], r).distanceTo(w.at(w.veins[q.cell + 1], r))), span = w.veins[q.cell + 1] - w.veins[q.cell];
      a += (q.push > 0 ? 1 : q.push < 0 ? -1 : 0) * std::min(0.22, w.half * (abs(q.push) == 2 ? 1.6 : 1) / across) * span; V p = w.at(a, r);
      const bool bare = w.plain && w.plain(q.cell, q.t, r), vein = q.vein && !bare;
      Paint t = w.paint({p.x, p.z, r, q.t, q.cell, f == 0, vein});
      if (!fine && vein) t.c.lerp(w.paint({p.x, p.z, r, q.t, q.cell, f == 0, false}).c, 0.7);
        /* a thin line, spread over half a cell of the plain shape, would darken all of it */ p.y += (f ? -0.5 : 0.5) * w.thick * (vein ? 2.0 : 1) - (vein || bare ? 0
        : sin(q.t * PI) * across * 0.012);
      g.vert(p.x, p.y, p.z, 0, 1, 0, w.part * 10 + 1 + t.sheen * 8, 0); Vtx& v = g.v.back(); v.c[0] = (float)t.c.r; v.c[1] = (float)t.c.g; v.c[2] = (float)t.c.b; }
    auto quad = [&](uint32_t a, uint32_t b, uint32_t c, uint32_t d) { g.tri(a, b, c); g.tri(b, d, c); }; const uint32_t F = (uint32_t)(n * m);
    for (int j = 0; j + 1 < m; j++) for (int i = 0; i + 1 < n; i++) { const uint32_t A = j * n + i; quad(A, A + n, A + 1, A + n + 1);
      quad(F + A, F + A + 1, F + A + n, F + A + n + 1); }
    const uint32_t E = (uint32_t)((m - 1) * n); for (int i = 0; i + 1 < n; i++) quad(E + i, F + E + i, E + i + 1, F + E + i + 1);
    for (int j = 0; j + 1 < m; j++) { const uint32_t A = j * n; quad(A, F + A, A + n, F + A + n); quad(A + n - 1, A + 2 * n - 1, F + A + n - 1, F + A + 2 * n - 1); }
    g.normals(); mount(g, w, side, w.copies > 1 ? 2.0 * k / (w.copies - 1) - 1 : 0); out.append(g); }
}
// The veins of a clear wing: thin rods along it, a thicker one at the front edge, and small ones across.
static void lattice(Geo& out, const Wing& w, int crossings, double r0, double r1, const Color& c, bool fine) {
  for (int side : {-1, 1}) { Geo g; const int C = (int)w.veins.size(); const double r = w.half;
    auto rod = [&](const vector<V>& p, double a, double b) { vector<Ring> q; const int n = (int)p.size();
      for (int i = 0; i < n; i++) { const double R = lerp(a, b, (double)i / (n - 1));
      q.push_back({p[i], R, R}); } g.append(sweep(q, 3)); };
    for (int k = 0; k < C; k++) { vector<V> p; const int n = fine ? 9 : 3; for (int i = 0; i < n; i++) p.push_back(w.at(w.veins[k], lerp(r0, r1, (double)i / (n - 1))));
      const double R = k == 0 ? r * 1.7 : r;
      rod(p, R, R * 0.55); }
    vector<V> tip; const int nt = fine ? 7 : 3; for (int i = 0; i < nt; i++) tip.push_back(w.at(i / (nt - 1.0), r1)); rod(tip, r * 0.8, r * 0.8);
    if (fine) for (int k = 0; k + 1 < C; k++) for (int i = 0; i < crossings; i++) { const double q = lerp(r0, r1, (i + 0.35 + 0.5 * ((k * 7 + i * 3) % 5) / 5.0) / crossings);
      rod({w.at(w.veins[k], q), w.at(w.veins[k + 1], std::min(r1, q + 0.012))}, r * 0.45, r * 0.45); }
    for (auto& v : g.v) { v.c[0] = (float)c.r; v.c[1] = (float)c.g; v.c[2] = (float)c.b; v.uv[0] = (float)(w.part * 10 + 1); }
    mount(g, w, side); out.append(g); }
}
// a limb drawn in: each point keeps to its own ring of the limb, and goes where that ring goes
static void fold(Geo& g, size_t from, const vector<Ring>& q, const vector<V>& to) { for (size_t i = from; i < g.v.size(); i++) { Vtx& v = g.v[i];
  const V p{v.p[0], v.p[1], v.p[2]}; size_t best = 0; double d = 1e9;
    for (size_t j = 0; j < q.size(); j++) { const double e = p.distanceTo(q[j].c); if (e < d) { d = e; best = j; } } const V t = p.clone().sub(q[best].c).add(to[best]);
      v.ex[0] = (float)t.x; v.ex[1] = (float)t.y; v.ex[2] = (float)t.z; } }
static void leg(Geo& g, const vector<V>& p, double r, const Color& c, bool fine, int spines = 0) {   // hip, knee, ankle, toes; for the left side, mirrored for the right
  const V way[3] = {{-0.60, -0.06, 0.22}, {-0.93, -0.20, 0.02}, {-0.98, -0.12, 0}};               // in flight it lies back along the belly
  for (int side : {-1, 1}) { vector<Ring> q; vector<V> to; const int n = (int)p.size();
    for (int i = 0; i < n; i++) { const double R = r * (i == 0 ? 1.15 : i == 1 ? 0.9 : i == 2 ? 0.6 : 0.42);
      q.push_back({{p[i].x, p[i].y, p[i].z * side}, R, R}); if (!i) to.push_back(q[0].c); else { const V& w = way[std::min(i - 1, 2)];
        const double l = p[i].distanceTo(p[i - 1]); to.push_back(to.back().clone().add({w.x * l, w.y * l, w.z * l * side})); } }
    size_t from = g.v.size(); put(g, sweep(q, fine ? 6 : 3), c, 0, 4); fold(g, from, q, to);
    for (int e = 0; e < spines * 2; e++) { const double f = 0.35 + 0.6 * (e / 2) / spines;
      const V a = mix(q[1].c, q[2].c, f), t{(e & 1 ? 1.6 : -1.6) * r, -1.2 * r, side * 0.5 * r};
      const vector<Ring> k = {{a, r * 0.4, r * 0.4}, {a.clone().add(t), r * 0.05, r * 0.05}};
      const V A = mix(to[1], to[2], f); from = g.v.size(); put(g, sweep(k, 4), c, 0, 4); fold(g, from, k, {A, A.clone().add(t)}); } }
}
static void feeler(Geo& g, const vector<V>& p, double r, double club, const Color& c, const Color& tip, bool fine) {
  for (int side : {-1, 1}) { vector<Ring> q; const int n = (int)p.size(); for (int i = 0; i < n; i++) { const double R = r * (i > n - 3 ? club : 1) * (i == n - 1 ? 0.55 : 1);
    q.push_back({{p[i].x, p[i].y, p[i].z * side}, R, R}); } const double far_ = p.back().distanceTo(p[0]);
    put(g, sweep(q, fine ? 5 : 3), [&](const V& v, const V&) { return Paint{v.distanceTo(V{p[0].x, p[0].y, p[0].z * side}) > far_ * 0.9 ? tip : c}; }); }
}
// an abdomen: rings of plates, each a little wider than the start of the next
static Geo rings(const V& a, const V& b, const vector<V2>& width, double flat, int n, int around, double lip = 0.06) {
  vector<Ring> q; for (int i = 0; i < n; i++) for (int k = 0; k < 5; k++) { if (around < 10 && k % 4) continue;   /* the near model has rings enough to carry bands of colour */
    static const double at[5] = {0, 0.14, 0.48, 0.66, 0.88}, wide[5] = {-1, -0.3, 0.2, 0.4, 0.5}; const double t = (i + at[k]) / n, r = through(width, t) * (1 + lip * wide[k]);
      const V p = mix(a, b, t);
    q.push_back({p, r, r * flat}); }
  q.push_back({b, through(width, 1) * 0.5, through(width, 1) * 0.5 * flat}); return sweep(q, around);
}
namespace { struct Shape { Geo solid, glass; double foot = 0; }; }   // foot: how far below the body's middle its soles are
static double mottle(double x, double z, double f) { return vnoise(x * f + 31.7, z * f + 8.3); }
static Paint black(double k = 0.012) { return {{k, k * 0.95, k * 0.9}}; }

// ---- butterflies
static Shape butterfly(int kind, bool fine) {
  Shape s; const bool brush = kind != Swallowtail && kind != Sulphur;   // the brush-footed family stands on four legs; the front pair is tiny
  const double k = kind == Morpho ? 1.35 : kind == Owl ? 1.5 : kind == Sulphur ? 0.62 : kind == Swallowtail ? 0.82 : 1;
  const Color coat = kind == Sulphur ? C(0xc9b45a) : kind == Swallowtail ? C(0x2a2417) : kind == Monarch ? C(0x14110f) : C(0x33261b),
    pale = kind == Sulphur ? C(0xe8dc92) : kind == Swallowtail ? C(0xd9bf55)
    : kind == Monarch ? C(0x1c1815) : C(0x6a5036); const int ar = fine ? 18 : 7;
  auto fur = [&](const V& p, const V& n) { const double h = mottle(p.x * 1.0 + p.y, p.z, 2600 / k); Color c = coat; c.lerp(pale, clamp(-n.y * 0.8 + 0.1, 0, 1));
    c.scale(0.75 + 0.5 * h);
    if (kind == Monarch && fine) for (int i = 0; i < 9; i++) for (int e : {-1, 1}) if (p.distanceTo(V{0.0085 - i * 0.0014, 0.0013 * (i % 3) - 0.001,
      e * (0.0021 + 0.0007 * (i % 2))}) < 0.00062) return Paint{{0.75, 0.74, 0.7}};
    return Paint{c}; };
  Geo& g = s.solid; const Geo chest = tube({{{0.0052 * k, 0.0004 * k, 0}, 0.0012 * k, 0.0013 * k}, {{0.004 * k, 0.0006 * k, 0}, 0.0024 * k, 0.0026 * k}, {{0.0015 * k,
    0.0008 * k, 0}, 0.0030 * k, 0.0033 * k},
    {{-0.0015 * k, 0.0006 * k, 0}, 0.0028 * k, 0.0031 * k}, {{-0.0042 * k, 0, 0}, 0.0018 * k, 0.0020 * k}}, fine ? 16 : 4, ar); put(g, chest, fur);
  if (fine) hairs(g, chest, kind == Monarch ? 110 : 190, (kind == Monarch ? 0.0007 : 0.0013) * k, 0.00007 * k, 0.8, fur);
  { const Geo tail = rings({-0.0035 * k, 0, 0}, {-0.0215 * k, -0.0018 * k, 0}, {{0, 0.0013 * k}, {0.25, 0.0019 * k}, {0.6, 0.0018 * k}, {0.9, 0.0011 * k}, {1, 0.0006 * k}},
    1.15, 8, ar, 0.09);
    auto banded = [&](const V& p, const V& n) { Paint q = fur(p, n); const double t = (-p.x / k - 0.0035) / 0.018 * 8, f = t - floor(t);
      q.c.scale(f > 0.8 || f < 0.06 ? kind == Sulphur ? 0.85 : 0.6 : 1.0); return q; };
    put(g, tail, banded); if (fine) hairs(g, tail, 80, 0.0005 * k, 0.00006 * k, 1.6, banded); }
  { const Geo face = ball({0.0072 * k, 0.0004 * k, 0}, 0.0018 * k, 0.0017 * k, 0.0018 * k, fine ? 12 : 6); put(g, face, fur);
    if (fine) hairs(g, face, 40, 0.0007 * k, 0.00006 * k, 0.2, fur); } const Color eye = kind == Sulphur ? C(0x6a7a3a) : C(0x1c100a);
  for (int e : {-1, 1}) put(g, ball({0.0077 * k, 0.0006 * k, e * 0.0016 * k}, 0.0013 * k, 0.0015 * k, 0.0010 * k, fine ? 10 : 6), eye, 0.15);
  if (fine) { vector<Ring> q; for (int i = 0; i < 20; i++) { const double a = i * 0.62, r = 0.0011 * k * (1 - i * 0.035);
    q.push_back({{0.0092 * k + cos(a) * r, -0.0008 * k + sin(a) * r, 0}, 0.00016 * k, 0.00016 * k}); }
    put(g, sweep(q, 4), C(0x2a1a10)); }   // the tongue, coiled
  feeler(g, {{0.0084 * k, 0.0016 * k, 0.0006 * k}, {0.0125 * k, 0.0038 * k, 0.0030 * k}, {0.0165 * k, 0.0053 * k, 0.0056 * k}, {0.0203 * k, 0.0060 * k, 0.0080 * k},
    {0.0214 * k, 0.0061 * k, 0.0087 * k}, {0.0226 * k, 0.0061 * k,
    0.0095 * k}}, 0.00017 * k, 2.6, C(0x17110c), kind == Monarch ? C(0x17110c) : C(0x7a4a1c), fine);
  s.foot = 0.0095 * k; for (int i = brush ? 1 : 0; i < 3; i++) { const double x = (0.003 - 0.0024 * i) * k, r = (0.0055 - 0.0065 * i) * k;
    leg(g, {{x, -0.0018 * k, 0.0012 * k}, {x + r * 0.55, -0.0012 * k, 0.0052 * k},
    {x + r * 1.0, -0.0080 * k, 0.0078 * k}, {x + r * 1.35, -s.foot, 0.0092 * k}}, 0.00032 * k, coat, fine); }
  // the wings. Front wing first, then the hind wing, a little lower so that it slides under the front one
  vector<V2> F, H; double S = 0.001;
  if (kind == Monarch) { F = {{56, 24}, {58, 39}, {61, 48.5}, {65, 52.5}, {70, 51.5}, {80, 46.5}, {92, 41.5}, {104, 38.5}, {114, 37.5}, {121, 34}, {126, 24}};
    H = {{84, 24}, {92, 34}, {104, 39}, {120, 40}, {138, 39.5}, {154, 38}, {166, 34}, {175, 27}, {184, 18}}; }
  else if (kind == Morpho) { F = {{52, 34}, {54, 56}, {58, 71}, {63, 77}, {69, 75}, {78, 68}, {90, 62}, {102, 58}, {113, 56}, {121, 51}, {127, 36}};
    H = {{82, 34}, {92, 51}, {106, 58}, {124, 59}, {142, 58}, {158, 56}, {169, 50}, {177, 40}, {185, 26}}; }
  else if (kind == Owl) { F = {{50, 36}, {52, 58}, {56, 73}, {61, 78}, {68, 77}, {79, 72}, {92, 67}, {104, 63}, {115, 60}, {123, 53}, {128, 38}};
    H = {{80, 38}, {90, 55}, {104, 63}, {122, 66}, {140, 66}, {156, 63}, {168, 56}, {177, 44}, {186, 28}}; }
  else if (kind == Swallowtail) { F = {{50, 19}, {52, 32}, {56, 40}, {61, 43}, {67, 41.5}, {78, 36.5}, {90, 33}, {102, 31}, {112, 30}, {119, 27}, {125, 19}};
    H = {{84, 19}, {93, 26}, {106, 29.5}, {118, 30.5}, {130, 32.5}, {140, 33.5}, {149, 35}, {158, 33.5}, {168, 31.5}, {177, 27}, {184, 17}}; }
  else { F = {{54, 13}, {56, 21}, {60, 27}, {65, 29.5}, {71, 28.6}, {82, 26}, {94, 24}, {106, 23}, {116, 22}, {123, 18}, {128, 12}};
    H = {{82, 13}, {92, 19}, {106, 23}, {124, 24.5}, {142, 24.5}, {158, 23}, {170, 20}, {179, 15}, {186, 10}}; }
  Wing f = fan(1, {0.0022 * k, 0.0022 * k, 0.0012 * k}, F, S, 0.0016 * k), h = fan(2, {-0.0012 * k, 0.0017 * k, 0.0012 * k}, H, S, 0.0010 * k);
  f.veins = {0, 0.05, 0.17, 0.27, 0.38, 0.51, 0.65, 0.80, 1}; h.veins = {0, 0.13, 0.26, 0.39, 0.52, 0.64, 0.75, 0.87, 1};
    f.half = h.half = (kind == Monarch ? 0.00042 : kind == Swallowtail ? 0.00034 : 0.00020) * k;
  f.rings = h.rings = fine ? vector<double>{0.05, 0.15, 0.25, 0.34, 0.41, 0.485, 0.505, 0.57, 0.65, 0.715, 0.77, 0.825, 0.865, 0.90, 0.935, 0.97, 1}
    : vector<double>{0.05, 0.3, 0.5, 0.68, 0.8, 0.86, 0.92, 1};
  // the edge is scalloped between the veins
  if (kind != Swallowtail) for (Wing* w : {&f, &h}) { auto base = w->at; const vector<double> vs = w->veins;
    const double deep = kind == Sulphur ? 0.003 : kind == Owl || kind == Morpho ? 0.016 : 0.012;
    w->at = [=](double a, double r) { size_t c = 0; while (c + 2 < vs.size() && a > vs[c + 1]) c++; const double t = clamp((a - vs[c]) / (vs[c + 1] - vs[c]), 0, 1);
      return base(a, r * (1 - deep * sin(t * PI) * sq(r))); }; }
  // within the long closed cell at the wing's middle there are no veins
  for (Wing* w : {&f, &h}) w->plain = [](int c, double t, double r) { return r < 0.49 && c >= 2 && c <= 4 && !(c == 2 && t < 0.02) && !(c == 4 && t > 0.98); };
  const Paint white{{0.74, 0.72, 0.66}}; const int nd = fine ? 10 : 5; auto middle = [](const Wing& w, int c, double t) { return lerp(w.veins[c], w.veins[c + 1], t); };
  for (int hind = 0; hind < 2; hind++) { Wing& w = hind ? h : f; const bool hd = hind;
    if (kind == Monarch) w.paint = [=](const Spot& p) -> Paint { const bool cross = p.r > 0.48 && p.r < 0.51 && p.cell >= 2 && p.cell <= 4;
      Color o = hd && !p.top ? C(0xe0a45c) : C(0xd9620f); o.lerp(C(0xb8480a), 0.5 * smooth(0.5, 0.05, p.r)); o.scale(0.9 + 0.2 * mottle(p.x, p.z, 900));
      if (p.r > 0.86) return black(); if (p.vein || cross) return black();
      if (!hd && p.cell <= 3) { const double lim = p.cell <= 1 ? 0.55 : p.cell == 2 ? 0.62 : 0.70; if (p.r > lim) return black(); }
      return {o}; };
    // eyespots, on the under side only
    else if (kind == Morpho || kind == Owl) { const bool owl = kind == Owl; const int ne = fine ? 26 : 9; const Paint rim{C(0x120c08)}, gold{C(0xb98a3e)};
      auto on = [&](double a, double r, double R) {
        if (!owl) mark(g, w, a, r, R, {{0.20, {{0.60, 0.62, 0.66}}}, {0.55, rim}, {0.82, gold}, {1, rim}}, 2, ne);
        else { mark(g, w, a, r, R, {{0.46, {C(0x0c0907)}}, {0.76, {C(0x3a2314)}}, {0.89, {C(0xc79a48)}}, {1, rim}}, 2, ne); if (R > 0.01) { Wing up = w; up.thick += 0.0002;
          mark(g, up, a - 0.035, r + 0.03, R * 0.13, {{1, {C(0xa9b4c0)}}}, 2, nd); } } };
      if (owl) { if (hd) { on(0.60, 0.58, 0.0125); on(0.16, 0.62, 0.0050); } else on(0.22, 0.80, 0.0038); }
      else if (hd) { on(0.20, 0.66, 0.0058); on(0.57, 0.70, 0.0046); on(0.70, 0.70, 0.0052); on(0.81, 0.70, 0.0044); } else { on(0.22, 0.66, 0.0042); on(0.445, 0.68, 0.0052);
        on(0.58, 0.68, 0.0050); }
      w.paint = [=](const Spot& p) -> Paint { const double m = mottle(p.x, p.z, 420) * 0.6 + mottle(p.x, p.z, 1300) * 0.4;
        if (p.top && !owl) { const double edge = hd ? 0.88 : p.cell <= 1 ? 0.70 : 0.84; if (p.r > edge || (!hd && p.cell == 0)) return {{0.012, 0.012, 0.018}};
          Color c = C(0x1168e8); c.scale(p.vein ? 0.55 : 0.92 + 0.16 * m); if (hd && p.cell == 7) return {C(0x4a3d33)}; if (p.r < 0.12) c.lerp(C(0x1a2a40), 0.6);
            return {c, 0.95}; }
        if (p.top) { Color c = C(0x5a4632); c.lerp(C(0x4a5468), smooth(0.70, 0.25, p.r) * 0.7); if (p.r > (hd ? 0.72 : 0.80)) c = hd ? Color(0.02, 0.017, 0.018) : C(0x2e241b);
          if (!hd && p.r > 0.64 && p.r < 0.76) c.lerp(C(0xb08a4a), 0.55);
          c.scale(p.vein ? 0.6 : 0.85 + 0.3 * m); return {c}; }
        Color c = owl ? C(0x86705a) : C(0x5b4128);
        if (owl) { const double ripple = sin(p.x * 2300 + p.z * 700 + m * 9) * sin(p.z * 900 - p.x * 300);
          c.lerp(C(0x2c2118), clamp(0.45 + ripple * 0.75 + (m - 0.5), 0, 1) * 0.85); if (p.r > 0.93) c.lerp(C(0x3a2a1c), 0.6); }
        else { c.scale(0.8 + 0.4 * m); const double band = fabs(p.r - 0.50 - 0.02 * sin(p.cell * 2.1)); if (band < 0.016) c = C(0xb9a27c);
          if (p.r > 0.86) c = p.r > 0.90 && p.r < 0.94 ? C(0xa8623a) : C(0x8d7a5e); }
        if (p.vein) c.scale(owl ? 0.7 : 0.62); return {c}; }; }
    else if (kind == Swallowtail) w.paint = [=](const Spot& p) -> Paint { Color y = C(p.top ? 0xefcf55 : 0xecd98a); y.scale(0.93 + 0.14 * mottle(p.x, p.z, 1100));
      const Paint ink = black(p.top ? 0.014 : 0.03);
      if (hd) { if (p.r > 0.965) return ink; if (p.r > 0.88) return p.t > 0.25 && p.t < 0.75 ? Paint{y} : ink;
        // a dusting of blue scales on black
        if (p.r > 0.66) { Color c = ink.c; if (p.cell < 7 && !p.vein) c.lerp(C(0x4a6484), 0.75 * smooth(0.70, 0.76, p.r) * smooth(0.86, 0.80, p.r) * smooth(0.05, 0.40,
          std::min(p.t, 1 - p.t))); return {c}; }
        if (p.vein || (p.r > 0.48 && p.r < 0.51 && p.cell >= 2 && p.cell <= 4) || p.cell == 7) return ink; return {y}; }
      if (p.r < 0.26 || p.cell == 0) return ink; if (p.r > 0.72) return p.r > 0.86 && p.r < 0.94 && p.t > 0.2 && p.t < 0.8 && !p.vein ? Paint{y} : ink;
      if (p.cell >= 1 && p.cell <= 4 && ((p.r > 0.33 && p.r < 0.40) || (p.r > 0.475 && p.r < 0.57))) return ink; return p.vein ? ink : Paint{y}; };
    else w.paint = [=](const Spot& p) -> Paint { Color y = C(p.top ? 0xf0dc3c : 0xe2dc86); y.scale((p.vein ? 0.86 : 0.97) + 0.06 * mottle(p.x, p.z, 1500));
      if (p.r > 0.985) y.lerp(C(0x9a8a3a), 0.5); return {y}; };
    // the root is furry, like the body
    { auto painted = w.paint; const Color base = kind == Monarch ? C(0x2a1a10) : coat; w.paint = [=](const Spot& p) { Paint q = painted(p);
      const double k1 = smooth(0.16, 0.05, p.r); q.c.lerp(base, k1); q.sheen *= 1 - k1; return q; }; }
    skin(g, w, fine); const int cells = (int)w.veins.size() - 1;
    if (kind == Monarch) { for (int c = hd ? 0 : 1; c < cells; c++) { mark(g, w, middle(w, c, 0.5), 0.895, 0.00085, {{1, white}}, 3, nd);
      if (fine) for (double t : {0.27, 0.73}) mark(g, w, middle(w, c, t), 0.952, 0.00062, {{1, white}}, 3, nd); }
      if (!hd) for (int c = 0; c < 4; c++) for (double r : {0.67, 0.77}) if (r > 0.7 ? c > 0 : c == 2) mark(g, w, middle(w, c, 0.5), r, 0.00125 - 0.0001 * c, {{1,
        {c < 2 ? Color(0.72, 0.66, 0.54) : C(0xdc8a44)}}}, 3, nd); }
    // silver spots ringed with pink
    if (kind == Sulphur) for (int i = 0; i < (hd ? 2 : 1); i++) mark(g, w, middle(w, 3 + i, 0.45), 0.53 - i * 0.05, 0.0011 - 0.0003 * i, {{0.55, {{0.58, 0.56, 0.52}}}, {1,
      {C(0x9a5348)}}}, 2, nd);
    if (kind == Morpho) for (int c = hd ? 0 : 1; c < cells - (hd ? 1 : 0); c++) mark(g, w, middle(w, c, 0.5), 0.925, hd ? 0.0006 : 0.0010, {{1, {{0.55, 0.60, 0.68}}}}, 1, nd);
    // one red spot in the corner of each
    if (kind == Swallowtail && hd) { const int n = fine ? 18 : 8; mark(g, w, 0.93, 0.75, 0.0021, {{0.72, {C(0xa8341f)}}, {1, black()}}, 3, n);
      // and one narrow tail
      for (int side : {-1, 1}) { const double q = 157 * PI / 180, c = cos(q), z = sin(q); auto at = [&](double d, double off) { return V{c * d - off, 0.0003, z * d}; };
        Geo t = sweep({{at(0.0325, 0), 0.0018, 0.00008}, {at(0.0360, 0.0001), 0.0009, 0.00008}, {at(0.0400, 0.0005), 0.0008, 0.00008}, {at(0.0435, 0.0011), 0.0012, 0.00008},
          {at(0.0455, 0.0016), 0.0007, 0.00008}}, 6);
        for (auto& v : t.v) { v.uv[0] = 21; v.c[0] = v.c[1] = v.c[2] = 0.014f; } mount(t, w, side); g.append(t); } } }
  return s;
}
// ---- dragonfly and damselfly
static Shape odonate(bool damsel, bool fine) {
  Shape s; Geo& g = s.solid; const int ar = fine ? 20 : 6, nt = fine ? 30 : 4; const Color ink{0.015, 0.013, 0.01};
  if (!damsel) { const Color side = C(0xa8924a);
    const Geo chest = tube({{{0.0062, 0.0002, 0}, 0.0016, 0.0020}, {{0.0045, 0.0008, 0}, 0.0028, 0.0038}, {{0.0010, 0.0014, 0}, 0.0031, 0.0046}, {{-0.0030, 0.0010, 0}, 0.0028,
      0.0040}, {{-0.0058, 0.0002, 0}, 0.0018, 0.0024}}, nt, ar);
    // seams run slantwise down the flanks
    auto hide = [&](const V& p, const V& n) { Color c = C(0x7a5226); c.lerp(side, smooth(0.75, 0.1, n.y)); const double q = p.x + p.y * 0.55;
      if (fabs(p.z) < 0.0004 && n.y > 0) c = C(0x3a2814);
      for (double a : {0.0034, 0.0006, -0.0026}) if (n.y < 0.85 && fabs(q - a) < 0.00026) c = C(0x2e2010); c.scale(0.85 + 0.3 * mottle(p.x + p.y, p.z, 2400));
        return Paint{c, 0.03}; };
    put(g, chest, hide); if (fine) hairs(g, chest, 90, 0.0008, 0.00005, 0.3, [&](const V&, const V&) { return Paint{C(0xb09a62)}; });
    put(g, rings({-0.0050, 0.0002, 0}, {-0.0345, 0.0004, 0}, {{0, 0.0021}, {0.10, 0.0024}, {0.22, 0.0018}, {0.35, 0.0016}, {0.65, 0.0018}, {0.85, 0.0015}, {1, 0.0009}}, 1.1,
      10, ar, 0.09), [&](const V& p, const V& n) {
      Color c = C(0xc07a22); c.lerp(C(0xd6a54a), clamp(-n.y, 0, 1)); const double t = (-p.x - 0.005) / 0.0295 * 10; if (n.y > 0.75 && t > 6.6) c = ink;
        else if (fabs(p.z) < 0.00022 && n.y > 0) c.scale(0.3); else if (t - floor(t) > 0.8 || t - floor(t) < 0.05) c.scale(0.45);
      c.scale(0.85 + 0.3 * mottle(p.x, p.z + p.y, 2600)); return Paint{c, 0.04}; });
    for (int e : {-1, 1}) { put(g, sweep({{{-0.0342, 0.0006, e * 0.0005}, 0.0003, 0.0003}, {{-0.0365, 0.0008, e * 0.0010}, 0.00025, 0.00025}, {{-0.0384, 0.0006, e * 0.0009},
      0.0001, 0.0001}}, 4), ink);
      // the eyes meet on top of the head
      put(g, ball({0.0086, 0.0015, e * 0.00150}, 0.0025, 0.0029, 0.0027, fine ? 20 : 8), [&](const V& p, const V&) { Color c = C(0x34180d); c.lerp(C(0x59605f), smooth(0.0022,
        -0.0002, p.y)); return Paint{c, 0.05}; }); }
    put(g, ball({0.0101, -0.0002, 0}, 0.0014, 0.0017, 0.0019, fine ? 12 : 6), [&](const V& p, const V&) { return Paint{p.y < -0.0010 ? C(0x5a4420) : C(0xb8963c)}; });
      s.foot = 0.0105;
    for (int i = 0; i < 3; i++) { const double x = 0.0042 - i * 0.0022, r = 0.0060 - i * 0.0040;
      leg(g, {{x, -0.0030, 0.0012}, {x + r * 0.5, -0.0024, 0.0050}, {x + r, -0.0082, 0.0062}, {x + r * 1.3, -s.foot, 0.0070}}, 0.00030, ink, fine, fine ? 4 : 0); }
    Wing f = blade(1, {0.0022, 0.0050, 0.0014}, {{0, 0.02, -0.04}, {0.1, 0.025, -0.125}, {0.4, 0.03, -0.20}, {0.7, 0.012, -0.205}, {0.88, -0.018, -0.165}, {0.96, -0.045,
      -0.125}, {1, -0.072, -0.090}}, 0.0385, 0.0004),
      h = blade(2, {-0.0026, 0.0048, 0.0014}, {{0, 0.02, -0.16}, {0.07, 0.025, -0.30}, {0.28, 0.03, -0.315}, {0.6, 0.015, -0.26}, {0.85, -0.012, -0.185}, {0.96, -0.05, -0.13},
        {1, -0.078, -0.095}}, 0.0370, 0.0004);
    for (Wing* w : {&f, &h}) { w->veins = {0, 0.07, 0.17, 0.31, 0.46, 0.62, 0.80, 1}; w->half = 0.000085; w->thick = 0.00004;
      w->rings = {0.02, 0.12, 0.3, 0.5, 0.7, 0.85, 0.95, 1}; const bool hind = w == &h;
      w->paint = [=](const Spot& p) -> Paint { return {p.r > 0.93 ? C(0xb59a6a) : hind && p.r < 0.15 && p.cell > 4 ? C(0xd8a040) : C(0xc8ccc6)}; }; skin(s.glass, *w, false);
      lattice(g, *w, 13, 0.02, 0.995, C(0x3a2c1c), fine); Wing mark = *w; mark.rings = {0.865, 0.925}; mark.veins = {0.0, 0.085}; mark.thick = 0.00020;
        mark.paint = [](const Spot&) { return Paint{C(0xa04a18)}; }; skin(g, mark, false);
      Wing nod = *w; nod.rings = {0.485, 0.505}; nod.veins = {0, 0.17}; nod.thick = 0.0002; nod.paint = [&](const Spot&) { return Paint{C(0x3a2c1c)}; }; skin(g, nod, false); } }
  else { const Color blue = C(0x0b4d8c), green = C(0x0a7a5c); auto metal = [&](const V&, const V& n) { Color c = blue; c.lerp(green, clamp(0.45 - n.y * 0.6, 0, 1));
    return Paint{c, 0.8}; };
    put(g, tube({{{0.0046, 0.0004, 0}, 0.0009, 0.0012}, {{0.0034, 0.0008, 0}, 0.0017, 0.0024}, {{0.0002, 0.0010, 0}, 0.0019, 0.0029}, {{-0.0034, 0.0004, 0}, 0.0016, 0.0023},
      {{-0.0052, -0.0002, 0}, 0.0009, 0.0011}}, nt, ar), [&](const V& p, const V& n) { Paint q = metal(p, n); const double a = p.x + p.y * 0.8; for (double b : {0.0030, 0.0006,
      -0.0018}) if (n.y < 0.8 && fabs(a - b) < 0.0002) q.c.scale(0.25); return q; });
    put(g, rings({-0.0048, 0, 0}, {-0.0400, -0.0006, 0}, {{0, 0.0011}, {0.08, 0.0011}, {0.2, 0.00075}, {0.75, 0.00075}, {0.9, 0.0010}, {1, 0.0007}}, 1.05, 10, fine ? 10 : 5,
      0.05), [&](const V& p, const V& n) { Paint q = metal(p, n); const double t = (-p.x - 0.0048) / 0.0352 * 10; if (t - floor(t) > 0.8) q.c.scale(0.4); return q; });
    for (int e : {-1, 1}) { put(g, ball({0.0062, 0.0011, e * 0.0024}, 0.0013, 0.0014, 0.0012, fine ? 12 : 6), C(0x2a1a14), 0.2);
      put(g, sweep({{{-0.0398, 0, e * 0.0004}, 0.00025, 0.00025}, {{-0.0415, -0.0003, e * 0.0007}, 0.0001, 0.0001}}, 4), ink); }
    put(g, ball({0.0060, 0.0007, 0}, 0.0014, 0.0013, 0.0022, fine ? 10 : 6), metal); s.foot = 0.0092;
    for (int i = 0; i < 3; i++) { const double x = 0.0030 - i * 0.0016, r = 0.0062 - i * 0.0034;
      leg(g, {{x, -0.0016, 0.0007}, {x + r * 0.5, -0.0014, 0.0040}, {x + r, -0.0068, 0.0052}, {x + r * 1.25, -s.foot, 0.0060}}, 0.00018, ink, fine, fine ? 5 : 0); }
    for (int hind = 0; hind < 2; hind++) { Wing w = blade(hind ? 2 : 1, {hind ? -0.0026 : 0.0004, 0.0034, 0.0008}, {{0, 0.01, -0.02}, {0.12, 0.015, -0.075}, {0.35, 0.03,
      -0.22}, {0.6, 0.02, -0.30}, {0.8, -0.015, -0.29}, {0.93, -0.07, -0.24}, {1, -0.14, -0.17}},
        hind ? 0.0325 : 0.0335, 0.0005); w.veins = {0, 0.1, 0.25, 0.42, 0.6, 0.8, 1}; w.half = 0.00008; w.thick = 0.00004; w.rings = {0.02, 0.15, 0.3, 0.43};
          w.paint = [](const Spot&) { return Paint{C(0xbfd0c4)}; }; skin(s.glass, w, false);
      Wing band = w; band.rings = fine ? vector<double>{0.40, 0.5, 0.6, 0.7, 0.8, 0.88} : vector<double>{0.40, 0.64, 0.88};
        band.paint = [](const Spot& p) { Color c = C(0x0a1c4a); if (p.vein) c.scale(0.5); return Paint{c, 0.75}; }; skin(g, band, fine);
      w.rings = {0.88, 0.94, 0.98, 1}; w.paint = [](const Spot&) { return Paint{C(0x8f9a94)}; }; skin(s.glass, w, false); lattice(g, w, 14, 0.02, 0.995, C(0x101a2c), fine); } }
  return s;
}
// ---- beetles: hard wing cases over folded clear wings
static Shape beetle(bool firefly, bool fine) {
  Shape s; Geo& g = s.solid; const int ar = fine ? 18 : 9; const double k = firefly ? 0.27 : 1;
    const Color shell = firefly ? C(0x17120f) : C(0x35130a), under = firefly ? C(0x2a1d14) : C(0x4a2310); const double gloss = firefly ? 0 : 0.10;
  auto below = [&](const V& p, const V&) { Color c = under; c.scale(0.7 + 0.5 * mottle(p.x + p.y, p.z, 700 / k)); return Paint{c, firefly ? 0 : 0.04}; };
  // the chest, then the plates of the belly
  if (!firefly) { put(g, tube({{{0.0075, -0.0012, 0}, 0.0082, 0.0058}, {{0.0030, -0.0016, 0}, 0.0096, 0.0062}, {{-0.0030, -0.0014, 0}, 0.0098, 0.0060}}, fine ? 8 : 3, ar),
    below);
    put(g, rings({-0.0020, -0.0012, 0}, {-0.0215, -0.0012, 0}, {{0, 0.0100}, {0.4, 0.0098}, {0.75, 0.0080}, {0.92, 0.0052}, {1, 0.0030}}, 0.62, 6, ar, 0.04), below); }
  if (!firefly) {   // the head shield, the short horn on it and the long forked one that rises from the snout
    put(g, tube({{{0.0050, 0.0010, 0}, 0.0098, 0.0078}, {{0.0095, 0.0014, 0}, 0.0100, 0.0082}, {{0.0145, 0.0010, 0}, 0.0086, 0.0070}, {{0.0180, 0.0000, 0}, 0.0058, 0.0046},
      {{0.0192, -0.0004, 0}, 0.0030, 0.0024}}, fine ? 14 : 5, ar), shell, gloss);
    put(g, tube({{{0.0125, 0.0075, 0}, 0.0021, 0.0022}, {{0.0150, 0.0105, 0}, 0.0013, 0.0014}, {{0.0180, 0.0126, 0}, 0.0010, 0.0010}}, fine ? 8 : 2, 8), shell, gloss);
    for (int e : {-1, 1}) put(g, sweep({{{0.0176, 0.0125, 0}, 0.0009, 0.0009}, {{0.0196, 0.0133, e * 0.0014}, 0.0006, 0.0006}, {{0.0205, 0.0133, e * 0.0024}, 0.0002, 0.0002}},
      6), shell, gloss);
    put(g, ball({0.0205, -0.0014, 0}, 0.0042, 0.0028, 0.0040, fine ? 14 : 8), shell, gloss);
    put(g, tube({{{0.0225, -0.0006, 0}, 0.0022, 0.0020}, {{0.0285, 0.0022, 0}, 0.0014, 0.0014}, {{0.0345, 0.0068, 0}, 0.0013, 0.0013}, {{0.0385, 0.0115, 0}, 0.0016, 0.0013}},
      fine ? 14 : 3, fine ? 12 : 6), shell, gloss);
    for (int e : {-1, 1}) { put(g, sweep({{{0.0380, 0.0110, 0}, 0.0013, 0.0012}, {{0.0410, 0.0142, e * 0.0032}, 0.0010, 0.0010}, {{0.0418, 0.0170, e * 0.0060}, 0.0007, 0.0007},
      {{0.0412, 0.0186, e * 0.0078}, 0.0002, 0.0002}}, 6), shell, gloss);
      put(g, sweep({{{0.0415, 0.0156, e * 0.0045}, 0.0008, 0.0008}, {{0.0440, 0.0176, e * 0.0044}, 0.0002, 0.0002}}, 5), shell, gloss);
        put(g, ball({0.0212, -0.0012, e * 0.0036}, 0.0012, 0.0012, 0.0010, 8), black(0.01).c, 0.1); }
    feeler(g, {{0.0232, -0.0026, 0.0030}, {0.0245, -0.0030, 0.0052}, {0.0262, -0.0034, 0.0060}, {0.0272, -0.0036, 0.0062}}, 0.00035, 2.6, shell, C(0x6a3018), fine); }
  else {            // a pale shield hides the head from above: a black spot with a pink ring in the middle of it
    put(g, ball({0.0034, 0.0004, 0}, 0.0018, 0.0007, 0.0023, fine ? 26 : 8), [&](const V& p, const V& n) { const double d = hypot(p.x - 0.0035, p.z);
      return Paint{n.y < 0.1 ? C(0x3a2a18) : d < 0.00055 ? C(0x120c0a) : d < 0.0010 ? C(0x9c4a38) : hypot((p.x - 0.0034) / 0.0018,
      p.z / 0.0023) > 0.88 ? C(0x4a3a20) : C(0x8c7646)}; });
    for (int e : {-1, 1}) put(g, ball({0.0046, -0.0003, e * 0.0008}, 0.0007, 0.0007, 0.0006, 8), black(0.01).c, 0.1);
    feeler(g, {{0.0050, 0, 0.0004}, {0.0062, 0.0006, 0.0012}, {0.0076, 0.0010, 0.0022}, {0.0088, 0.0010, 0.0030}}, 0.00014, 0.9, shell, shell, fine);
    put(g, tube({{{0.0034, -0.0004, 0}, 0.0010, 0.0006}, {{0.0016, -0.0007, 0}, 0.0019, 0.0011}, {{-0.0004, -0.0008, 0}, 0.0021, 0.0012}, {{-0.0016, -0.0008, 0}, 0.0020,
      0.0011}}, fine ? 8 : 3, ar), below);
    put(g, rings({-0.0010, -0.0008, 0}, {-0.0050, -0.0010, 0}, {{0, 0.0020}, {1, 0.0019}}, 0.52, 4, ar, 0.05), below);   // its last plates but one are the lantern
    put(g, rings({-0.0049, -0.0010, 0}, {-0.0066, -0.0010, 0}, {{0, 0.0019}, {1, 0.0014}}, 0.52, 2, ar, 0.05), C(0x8f8d5c), 0, 5);
      put(g, rings({-0.0065, -0.0010, 0}, {-0.0073, -0.0010, 0}, {{0, 0.0013}, {1, 0.0006}}, 0.52, 1, ar, 0.05), below); }
  // the wing cases: a domed shell cut down the middle, hinged at its front corner
  const double L = firefly ? 0.0092 : 0.0285, W = firefly ? 0.0024 : 0.0118, T = firefly ? 0.0010 : 0.0082, x0 = firefly ? 0.0022 : 0.0060;
    const V hinge{x0 - 0.001 * k, T * 0.45, W * 0.45}; const int na = fine ? 12 : 6, nl = fine ? 16 : 7;
  for (int side : {-1, 1}) { Geo q; for (int f = 0; f < 2; f++) for (int j = 0; j <= nl; j++) for (int i = 0; i <= na; i++) {
    const double u = (double)j / nl, a = lerp(0.015, 1, (double)i / na) * PI * 0.56,
        w = through({{0, 0.80}, {0.12, 0.93}, {0.45, 1}, {0.75, 0.90}, {0.92, 0.60}, {1, 0.20}}, u), in = f ? 0.93 : 1, groove = f || firefly ? 1 : 1 - 0.012 * sq(sin(a * 7));
      const V p{x0 - u * L, cos(a) * T * w * in * groove - 0.0002 * k, sin(a) * W * w * in * groove}; const double rim = firefly && (a > 1.5 || a < 0.10) ? 1 : 0;
        Color c = shell; if (rim > 0) c = C(0xc8a848); if (f) c = under;
      q.vert(p.x, p.y, p.z * side, 0, 1, 0, 11 + 8 * (f ? 0 : gloss), 0); Vtx& v = q.v.back(); v.c[0] = (float)c.r; v.c[1] = (float)c.g; v.c[2] = (float)c.b;
        v.ex[0] = (float)hinge.x; v.ex[1] = (float)hinge.y; v.ex[2] = (float)(hinge.z * side); v.ex[3] = 0; }
    const uint32_t n = na + 1, F = n * (nl + 1); auto quad = [&](uint32_t a, uint32_t b, uint32_t c, uint32_t d) { q.tri(a, b, c); q.tri(b, d, c); };
    for (int j = 0; j < nl; j++) { for (int i = 0; i < na; i++) { const uint32_t A = j * n + i; quad(A, A + n, A + 1, A + n + 1);
      quad(F + A, F + A + 1, F + A + n, F + A + n + 1); }
      const uint32_t A = j * n; quad(A, F + A, A + n, F + A + n); quad(A + na, A + na + n, F + A + na, F + A + na + n); }
    for (uint32_t i = 0; i < (uint32_t)na; i++) { quad(i, i + 1, F + i, F + i + 1); quad(F - n + i, F + F - n + i, F - n + i + 1, F + F - n + i + 1); } q.normals(); g.append(q); }
  s.foot = firefly ? 0.0030 : 0.0135; const double R = firefly ? 0.00022 : 0.00125; const Color lc = firefly ? C(0x1c1410) : C(0x260d07);
  for (int i = 0; i < 3; i++) { const double x = (firefly ? 0.0022 : 0.010) - i * (firefly ? 0.0018 : 0.0075), r = (firefly ? 0.0030 : 0.013) - i * (firefly ? 0.0028 : 0.0125),
    z = firefly ? 0.0012 : 0.0058, y = firefly ? -0.0012 : -0.0060;
    leg(g, {{x, y, z}, {x + r * 0.45, y * 0.6, z * 2.1}, {x + r * 0.9, -s.foot * 0.92, z * 2.9}, {x + r * 1.45, -s.foot, z * 3.4}}, R, lc, fine, !firefly && fine ? 3 : 0);
  }
  const double wl = firefly ? 0.0098 : 0.048;
    Wing h = blade(2, {x0 - 0.0035 * k, T * 0.38, W * 0.42}, {{0, 0.02, -0.12}, {0.15, 0.03, -0.27}, {0.45, 0.03, -0.36}, {0.75, 0.0, -0.32}, {0.92, -0.06, -0.24}, {1, -0.14,
    -0.16}}, wl, 0.0008 * k);
  h.veins = {0, 0.10, 0.24, 0.45, 0.70, 1}; h.half = firefly ? 0.00006 : 0.00024; h.thick = 0.00005; h.rings = {0.02, 0.15, 0.35, 0.55, 0.75, 0.9, 1};
    const Color film = firefly ? C(0x5a5048) : C(0x9a6a34); h.paint = [=](const Spot&) { return Paint{film}; };
  lattice(g, h, firefly ? 0 : 2, 0.02, 0.99, firefly ? C(0x2a2018) : C(0x3a1a0c), fine); h.copies = 3; skin(s.glass, h, false); return s;
}
static Shape honeybee(bool fine) {
  Shape s; Geo& g = s.solid; const int ar = fine ? 14 : 7; const Color fuzz = C(0xa8803c), dark = C(0x1c120b), amber = C(0xb5701e);
  auto furry = [&](const V& p, const V& n) { Color c = fuzz; if (!fine) c.lerp(dark, 0.55); if (n.y > 0.85 && fabs(p.x) < 0.0008) c.lerp(dark, 0.6); return Paint{c}; };
  const Geo thorax = ball({0, 0.0002, 0}, 0.0019, 0.0018, 0.0018, fine ? 20 : 8), skull = ball({0.0029, -0.0004, 0}, 0.0010, 0.0015, 0.0016, fine ? 16 : 6);
  auto skinned = [&](const V&, const V&) { return Paint{C(0x2a1c10)}; }; put(g, thorax, fine ? Coloured(skinned) : Coloured(furry));
    if (fine) { hairs(g, thorax, 480, 0.00075, 0.000038, 0.3, furry); hairs(g, skull, 110, 0.00045, 0.00003, -0.1, furry); }
  const Geo belly = rings({-0.0017, 0, 0}, {-0.0088, -0.0014, 0}, {{0, 0.0010}, {0.10, 0.0018}, {0.40, 0.0021}, {0.75, 0.0015}, {1, 0.0004}}, 0.95, 6, fine ? 20 : 7, 0.06);
    auto part = [](const V& p) { return (-p.x - 0.0017) / 0.0071 * 6; };
  // three amber plates edged with black, then black ones
  put(g, belly, [&](const V& p, const V&) { const double t = part(p), f = t - floor(t); Color c = t < 3 ? f < 0.55 ? amber : dark : dark;
    if (t > 3 && f > 0.75) c = C(0x4a3018); return Paint{c, 0.05}; });
  if (fine) hairs(g, belly, 200, 0.00032, 0.00003, 1.4, [&](const V& p, const V&) { const double t = part(p), f = t - floor(t); return Paint{t < 1 || f < 0.35 ? C(0xb89a60)
    : t < 3 ? C(0x8a5a22) : C(0x33241a)}; });
  put(g, skull, skinned); for (int e : {-1, 1}) put(g, ball({0.0030, -0.0002, e * 0.0014}, 0.0008, 0.0013, 0.0006, fine ? 10 : 6), C(0x120c0a), 0.12);
  feeler(g, {{0.0038, 0.0002, 0.0004}, {0.0050, 0.0008, 0.0009}, {0.0056, 0.0002, 0.0013}, {0.0061, -0.0006, 0.0017}, {0.0065, -0.0013, 0.0020}}, 0.00012, 1, dark, dark, fine);
  s.foot = 0.0042; for (int i = 0; i < 3; i++) { const double x = 0.0012 - i * 0.0010, r = 0.0026 - i * 0.0026;
    leg(g, {{x, -0.0014, 0.0009}, {x + r * 0.4, -0.0016, 0.0024}, {x + r * 0.9, -0.0034, 0.0030}, {x + r * 1.3, -s.foot, 0.0034}}, i == 2 ? 0.00036 : 0.00024, dark, fine); }
  for (int e : {-1, 1}) put(g, ball({-0.0025, -0.0024, e * 0.0027}, 0.0007, 0.0004, 0.0004, fine ? 10 : 6), C(0xa87820));   // pollen, packed on the hind legs
  for (int hind = 0; hind < 2; hind++) { Wing w = hind ? blade(2, {-0.0010, 0.0014, 0.0010}, {{0, 0.02, -0.06}, {0.3, 0.04, -0.24}, {0.7, 0.03, -0.27}, {1, -0.08, -0.12}},
    0.0066, 0.0001)
      : blade(1, {0.0004, 0.0016, 0.0010}, {{0, 0.02, -0.05}, {0.3, 0.03, -0.20}, {0.65, 0.03, -0.32}, {0.9, -0.03, -0.27}, {1, -0.11, -0.15}}, 0.0097, 0.0001);
    w.veins = {0, 0.14, 0.45, 0.75, 1}; w.half = 0.00006; w.thick = 0.00004; w.rings = {0.03, 0.25, 0.5, 0.75, 0.92, 1}; w.paint = [](const Spot&) { return Paint{C(0xa8a098)}; };
    lattice(g, w, 3, 0.03, 0.8, C(0x4a2c14), fine); w.copies = fine ? 5 : 3; skin(s.glass, w, false); }
  return s;
}
static Shape hawkmoth(bool fine) {
  Shape s; Geo& g = s.solid; const int ar = fine ? 22 : 8; const Color grey = C(0x6b6257), dark = C(0x2a2420), pink = C(0x9a5054);
  const Geo chest = tube({{{0.0125, -0.0002, 0}, 0.0028, 0.0028}, {{0.0095, 0.0006, 0}, 0.0056, 0.0054}, {{0.0040, 0.0012, 0}, 0.0070, 0.0068}, {{-0.0030, 0.0008, 0}, 0.0066,
    0.0064}, {{-0.0085, 0, 0}, 0.0050, 0.0048}}, fine ? 18 : 4, ar); auto coat = [&](const V& p, const V& n) {
    Color c = grey; c.scale(0.7 + 0.6 * mottle(p.x * 0.5, p.z + p.y, 2200)); if (n.y > 0.3 && fabs(fabs(p.z) - 0.0034) < 0.0008) c = dark;
      if (n.y < -0.3) c.lerp(C(0xb8aea0), 0.6); return Paint{c}; }; put(g, chest, coat); if (fine) hairs(g, chest, 320, 0.0020, 0.00011, 0.9, coat);
  put(g, rings({-0.0075, 0, 0}, {-0.0370, -0.0020, 0}, {{0, 0.0052}, {0.2, 0.0058}, {0.55, 0.0047}, {0.85, 0.0026}, {1, 0.0008}}, 0.92, 8, ar, 0.05), [&](const V& p,
    const V& n) { const double t = (-p.x - 0.0075) / 0.0295 * 8, f = t - floor(t);
    if (n.y < -0.35) return Paint{C(0xb0a698)}; if (fabs(n.z) > 0.55 && t < 6.5) return Paint{f < 0.55 ? pink : f < 0.68 ? C(0xc8bcae) : dark}; Color c = grey;
      if (fabs(p.z) < 0.0005) c = dark; return Paint{c}; });
  put(g, ball({0.0142, -0.0002, 0}, 0.0034, 0.0032, 0.0036, fine ? 14 : 8), grey);
    for (int e : {-1, 1}) put(g, ball({0.0152, -0.0002, e * 0.0028}, 0.0018, 0.0020, 0.0013, fine ? 12 : 6), C(0x1a120e), 0.15);
  feeler(g, {{0.0165, 0.0016, 0.0014}, {0.0200, 0.0034, 0.0058}, {0.0225, 0.0044, 0.0108}, {0.0238, 0.0046, 0.0150}, {0.0236, 0.0044, 0.0172}}, 0.00055, 0.7, C(0xb0a490),
    C(0x8a7c68), fine);
  s.foot = 0.0120; for (int i = 0; i < 3; i++) { const double x = 0.007 - i * 0.005, r = 0.0085 - i * 0.0085;
    leg(g, {{x, -0.0045, 0.0030}, {x + r * 0.5, -0.0040, 0.0080}, {x + r, -0.0100, 0.0105}, {x + r * 1.5, -s.foot, 0.0120}}, 0.0006, grey, fine); }
  Wing f = blade(1, {0.0060, 0.0040, 0.0040}, {{0, 0.05, -0.16}, {0.15, 0.075, -0.30}, {0.4, 0.085, -0.33}, {0.65, 0.05, -0.31}, {0.85, -0.03, -0.30}, {0.95, -0.11, -0.29}, {1,
    -0.20, -0.255}}, 0.050, 0.0016),
    h = blade(2, {-0.0020, 0.0032, 0.0040}, {{0, 0.10, -0.32}, {0.2, 0.14, -0.50}, {0.5, 0.12, -0.54}, {0.8, 0.0, -0.46}, {0.94, -0.12, -0.36}, {1, -0.20, -0.28}}, 0.029, 0.0008);
  f.veins = {0, 0.08, 0.2, 0.34, 0.5, 0.66, 0.83, 1}; h.veins = {0, 0.2, 0.4, 0.6, 0.8, 1}; f.half = h.half = 0.00022;
    f.rings = h.rings = fine ? vector<double>{0.02, 0.06, 0.10, 0.14, 0.18, 0.22, 0.26, 0.30, 0.34, 0.38, 0.42, 0.46, 0.50, 0.54, 0.58, 0.62, 0.66, 0.70, 0.74, 0.78, 0.82,
    0.86, 0.90, 0.94, 0.97, 1}
    : vector<double>{0.02, 0.25, 0.5, 0.75, 1};
  f.paint = [=](const Spot& p) -> Paint { const double m = mottle(p.x, p.z, 260) * 0.65 + mottle(p.x * 2.4, p.z * 0.7, 500) * 0.35,
    zig = p.r + 0.03 * sin(p.x * 900) + 0.02 * m; Color c = C(p.top ? 0x7a7064 : 0x8a8074); c.scale(0.6 + 0.8 * m);
    for (double b : {0.18, 0.40, 0.52, 0.74, 0.90}) if (fabs(zig - b) < 0.020) c.lerp(dark, p.top ? 0.75 : 0.3);
    if (p.vein) c.scale(0.8); return {c}; };
  h.paint = [=](const Spot& p) -> Paint { const double b = p.r; Color c = C(0x8e8478); if (p.top) { if (b < 0.30) c.lerp(pink, 0.5);
    if (fabs(b - 0.42) < 0.06 || fabs(b - 0.62) < 0.05 || b > 0.86) c.lerp(dark, 0.75); } return {c}; };
  skin(g, f, fine); skin(g, h, fine); return s;
}
static Shape grasshopper(bool fine) {
  Shape s; Geo& g = s.solid; const int ar = fine ? 22 : 7; const Color green = C(0x5e7a26), brown = C(0x6e5430), belly = C(0xa8a058);
  auto hide = [&](const V& p, const V& n) { Color c = green; c.lerp(brown, smooth(0.35, 0.95, n.y)); if (n.y < -0.3) c = belly;
    if (fabs(p.y - 0.0010) < 0.0006 && p.x > 0.0015) c = C(0x2c2413); c.scale(0.8 + 0.4 * mottle(p.x + p.y, p.z, 1700)); return Paint{c}; };
  // a tall face, slanting back
  put(g, tube({{{0.0150, -0.0008, 0}, 0.0016, 0.0022}, {{0.0145, 0.0006, 0}, 0.0025, 0.0040}, {{0.0118, 0.0010, 0}, 0.0030, 0.0043}, {{0.0098, 0.0008, 0}, 0.0030, 0.0040}},
    fine ? 14 : 3, ar), hide);
  // the saddle over its neck
  put(g, tube({{{0.0104, 0.0010, 0}, 0.0032, 0.0043}, {{0.0088, 0.0014, 0}, 0.0037, 0.0047}, {{0.0040, 0.0014, 0}, 0.0040, 0.0048}, {{0.0022, 0.0012, 0}, 0.0041, 0.0050}},
    fine ? 16 : 3, ar), hide);
  put(g, tube({{{0.0026, 0, 0}, 0.0037, 0.0043}, {{-0.0030, 0, 0}, 0.0037, 0.0042}, {{-0.0060, 0.0002, 0}, 0.0033, 0.0038}}, fine ? 12 : 2, ar), hide);
  put(g, rings({-0.0050, 0.0002, 0}, {-0.0250, 0.0008, 0}, {{0, 0.0034}, {0.4, 0.0030}, {0.8, 0.0020}, {1, 0.0009}}, 1.15, 9, ar, 0.05), hide);
  for (int e : {-1, 1}) put(g, ball({0.0136, 0.0030, e * 0.0022}, 0.0014, 0.0018, 0.0010, fine ? 12 : 6), C(0x4a3018), 0.15);
  feeler(g, {{0.0158, 0.0026, 0.0009}, {0.0190, 0.0048, 0.0022}, {0.0225, 0.0068, 0.0038}, {0.0255, 0.0080, 0.0052}}, 0.00026, 1, C(0x7a6034), C(0x4a3820), fine); s.foot = 0.0105;
  for (int i = 0; i < 2; i++) { const double x = 0.0062 - i * 0.0052, r = i ? -0.0045 : 0.0045;
    leg(g, {{x, -0.0034, 0.0024}, {x + r * 0.4, -0.0014, 0.0072}, {x + r, -0.0095, 0.0092}, {x + r * 1.5, -s.foot, 0.0104}}, 0.00062, C(0x6e7a34), fine); }
  const V back{-0.93, -0.22, 0};   // the jumping legs trail straight out behind in flight
  for (int side : {-1, 1}) { V end{-0.0030, -0.0014, side * 0.0036}; auto part = [&](const vector<Ring>& q, const Color& a, const Color& b) { const size_t from = g.v.size();
    vector<V> to{end};
      for (size_t i = 1; i < q.size(); i++) to.push_back(to.back().clone().addScaledVector(back, q[i].c.distanceTo(q[i - 1].c))); end = to.back();
        put(g, sweep(q, fine ? 8 : 5), [&](const V& p, const V& n) { Color c = a; const double f = sin(p.x * 3600 + n.y * 2); if (f > 0.75) c.lerp(b, 0.6); return Paint{c}; },
        4);
      fold(g, from, q, to); }; const V hip{-0.0030, -0.0014, side * 0.0036};
    part({{hip, 0.0012, 0.0016}, {{-0.0064, 0.0024, side * 0.0052}, 0.0014, 0.0027}, {{-0.0110, 0.0064, side * 0.0060}, 0.0011, 0.0019}, {{-0.0162, 0.0106, side * 0.0064},
      0.0006, 0.0008}, {{-0.0178, 0.0116, side * 0.0064}, 0.0007, 0.0009}}, green, C(0x33301a));
    part({{{-0.0178, 0.0116, side * 0.0064}, 0.0006, 0.0006}, {{-0.0155, 0.0040, side * 0.0074}, 0.00045, 0.00045}, {{-0.0128, -0.0090, side * 0.0086}, 0.0005, 0.0005},
      {{-0.0142, -s.foot, side * 0.0090}, 0.0004, 0.0004}, {{-0.0175, -s.foot, side * 0.0094}, 0.0002, 0.0002}}, C(0xa85a34), C(0x33301a)); }
  Wing f = blade(1, {0.0010, 0.0042, 0.0026}, {{0, 0.03, -0.08}, {0.2, 0.05, -0.12}, {0.7, 0.045, -0.12}, {0.92, 0.01, -0.10}, {1, -0.03, -0.06}}, 0.0285, 0.0004), h = blade(2,
    {-0.0022, 0.0040, 0.0024}, {{0, 0.02, -0.40}, {0.25, 0.03, -0.55}, {0.6, 0.02, -0.50}, {0.88, -0.04, -0.30}, {1, -0.12, -0.17}}, 0.0265, 0.0004);
  f.veins = {0, 0.25, 0.5, 0.75, 1}; f.half = 0.00012; f.rings = {0.02, 0.12, 0.22, 0.32, 0.42, 0.52, 0.62, 0.72, 0.82, 0.92, 1};
    f.paint = [=](const Spot& p) -> Paint { Color c = brown; if (p.cell > 1) c.lerp(green, 0.65); if (mottle(p.x * 2, p.z, 420) > 0.62) c.scale(0.45); if (p.vein) c.scale(0.8);
    return {c}; }; skin(g, f, fine);
  h.veins = {0, 0.1, 0.22, 0.36, 0.52, 0.68, 0.84, 1}; h.half = 0.00008; h.thick = 0.00004; h.rings = {0.03, 0.25, 0.5, 0.75, 0.9, 1};
    h.paint = [](const Spot& p) { return Paint{p.r < 0.45 ? C(0xc8b468) : C(0x6a6050)}; }; lattice(g, h, 4, 0.03, 0.98, C(0x3c3020), fine); skin(s.glass, h, false); return s;
}
static Shape cicada(bool fine) {
  Shape s; Geo& g = s.solid; const int ar = fine ? 26 : 8; const Color olive = C(0x3c4a22), dark = C(0x15130d), dust = C(0xa89c78);
  auto hide = [&](const V& p, const V& n) { Color c = dark; if (n.y < -0.35) return Paint{dust}; if (!fine) { c.lerp(olive, 0.3); return Paint{c, 0.03};
    } if (mottle(fabs(p.z) * 1.1, p.x, 620) > 0.52) c = olive; if (fabs(p.z) < 0.0004 || (fabs(p.x - 0.0052) < 0.0005)) c = C(0x6a7a34); return Paint{c, 0.03}; };
  put(g, tube({{{0.0118, 0, 0}, 0.0036, 0.0024}, {{0.0108, 0.0004, 0}, 0.0060, 0.0035}, {{0.0092, 0.0008, 0}, 0.0060, 0.0044}, {{0.0050, 0.0014, 0}, 0.0064, 0.0056}, {{-0.0010,
    0.0014, 0}, 0.0062, 0.0058}, {{-0.0050, 0.0006, 0}, 0.0056, 0.0050}}, fine ? 30 : 5, ar), hide);
  put(g, ball({0.0122, -0.0006, 0}, 0.0022, 0.0028, 0.0026, fine ? 12 : 6), C(0x4a5228));
    for (int e : {-1, 1}) put(g, ball({0.0106, 0.0006, e * 0.0056}, 0.0016, 0.0017, 0.0016, fine ? 12 : 6), C(0x4a1c10), 0.15);
  put(g, rings({-0.0045, 0.0004, 0}, {-0.0180, -0.0020, 0}, {{0, 0.0054}, {0.3, 0.0053}, {0.65, 0.0038}, {1, 0.0010}}, 0.95, 7, ar, 0.05), hide);
    feeler(g, {{0.0130, 0.0010, 0.0022}, {0.0142, 0.0016, 0.0030}, {0.0154, 0.0018, 0.0036}, {0.0162, 0.0018, 0.0040}}, 0.00016, 0.8, dark, dark, fine);
  s.foot = 0.0082; for (int i = 0; i < 3; i++) { const double x = 0.0072 - i * 0.0040, r = 0.0050 - i * 0.0052;
    leg(g, {{x, -0.0036, 0.0028}, {x + r * 0.5, -0.0034, 0.0066}, {x + r, -0.0072, 0.0080}, {x + r * 1.4, -s.foot, 0.0088}}, i ? 0.0005 : 0.0008, C(0x4a4a26), fine); }
  for (int hind = 0; hind < 2; hind++) { Wing w = hind ? blade(2, {-0.0030, 0.0036, 0.0050}, {{0, 0.04, -0.18}, {0.3, 0.06, -0.44}, {0.65, 0.03, -0.44}, {0.9, -0.08, -0.32},
    {1, -0.17, -0.22}}, 0.0199, 0.0004)
      : blade(1, {0.0016, 0.0042, 0.0052}, {{0, 0.02, -0.05}, {0.2, 0.05, -0.15}, {0.5, 0.05, -0.23}, {0.75, 0.0, -0.265}, {0.92, -0.08, -0.24}, {1, -0.155, -0.185}}, 0.0350,
        0.0005);
    w.veins = {0, 0.09, 0.27, 0.46, 0.64, 0.82, 1}; w.half = 0.00015; w.thick = 0.00005; w.rings = {0.02, 0.15, 0.35, 0.55, 0.75, 0.9, 1};
      w.paint = [](const Spot&) { return Paint{C(0xc2c6b4)}; }; lattice(g, w, 2, 0.02, 0.99, C(0x46401e), fine); w.copies = fine ? 3 : 2; skin(s.glass, w, false); }
  return s;
}
static Shape shapeOf(int k, bool fine) { return k <= Sulphur ? butterfly(k, fine) : k == Skimmer ? odonate(false, fine) : k == Demoiselle ? odonate(true,
  fine) : k == Rhino ? beetle(false, fine) : k == Bee ? honeybee(fine)
  : k == Hawkmoth ? hawkmoth(fine) : k == Hopper ? grasshopper(fine) : k == Cicada ? cicada(fine) : beetle(true, fine); }

// ---- poses
static void beat(int k, double ph, double power, BugPose& o) {   // ph counts beats. power: 1 full strokes, 0 gliding with the wings held a little up
  const Look& L = LOOK[k]; const double a = ph * TAU, b = (ph - (FAULT == Fault::SameWings ? 0 : L.lag)) * TAU; const bool cased = k == Rhino || k == Firefly;
  auto wing = [&](double q) { return Set3{lerp(k == Morpho || k == Owl ? 0.30 : 0.16, L.mid + L.amp * cos(q), power), 0.10 * sin(q) * power,
    -0.42 * sin(q) * power * (k <= Sulphur ? 0.5 : 1)}; };
  o.fore = wing(a); o.hind = wing(b); o.legs = 1; if (cased) { o.fore = {k == Rhino ? 0.95 : 0.8, -1.05, 0}; o.hind = wing(a); }   // the cases are held up and out of the way
  if (k <= Sulphur) { o.fore.sweep -= 0.08; o.hind.flap *= 0.94; } if (k == Hopper) o.fore.flap = o.fore.flap * 0.35 + 0.25;
  // faster than the eye follows: the wing is drawn spread over its whole stroke
  if (L.hz > 45) { o.smear = L.amp; o.fore.flap = o.hind.flap = L.mid; o.fore.pitch = o.hind.pitch = 0; }
}
static void rest(int k, double open, BugPose& o) {   // open: a butterfly warming itself in the sun spreads its wings, 0..1
  const Look& L = LOOK[k]; o.fore = L.fore; o.hind = L.hind; o.smear = L.shut; o.legs = 0; if (FAULT == Fault::SameWings) { o.fore = o.hind = Set3{}; o.smear = 0; return; }
  if (open > 0) { o.fore.flap = lerp(L.fore.flap, 0.18, open); o.hind.flap = lerp(L.hind.flap, 0.14, open); o.fore.sweep = lerp(L.fore.sweep, 0.10, open); }
}
static Q stance(const V& ahead, const V& up) {   // facing `ahead`, with its back towards `up`
  V y = up.clone().normalize(), x = ahead.clone().addScaledVector(y, -ahead.dot(y)); if (x.lengthSq() < 1e-6) x = V{0, 0, 1}.addScaledVector(y, -y.z); x.normalize(); V z;
    z.crossVectors(x, y);
  Q a, b; a.setFromUnitVectors({1, 0, 0}, x); const V y1 = V{0, 1, 0}.applyQuaternion(a); V t; t.crossVectors(y1, y); b.setFromAxisAngle(x, atan2(t.dot(x), y1.dot(y)));
    return b.multiply(a);
}
static void bake(Geo& g, const BugPose& o) {     // the same turning as insectPose in the shader, done once, for an insect held in the hand
  for (auto& v : g.v) { const int part = (int)floor(v.uv[0] * 0.1 + 0.01); if (part != 1 && part != 2) continue; const Set3& w = part == 1 ? o.fore : o.hind;
    const double s = v.ex[2] < 0 ? -1 : 1; const V h{v.ex[0], v.ex[1], v.ex[2]};
    V d = V{v.p[0], v.p[1], v.p[2]}.sub(h); d.z *= s; if (part == 2 && o.smear < 0) { d.x *= 1 + o.smear; d.z *= 1 + o.smear * 0.45;
      } auto turn = [](double& a, double& b, double q) { const double t = a * cos(q) - b * sin(q); b = a * sin(q) + b * cos(q); a = t; };
    turn(d.x, d.y, w.pitch); turn(d.x, d.z, w.sweep); if (w.sweep > 1.3 && o.smear < 0 && o.smear > -0.5) turn(d.x, d.y, -o.smear); turn(d.z, d.y, w.flap);
      v.p[0] = (float)(h.x + d.x); v.p[1] = (float)(h.y + d.y); v.p[2] = (float)(h.z + d.z * s); }
  g.normals();
}
// ---- drawing: a near and a far shape for each kind, every insect of a kind in one call
namespace { struct Swarm { InstSet* at[2] = {}; Node* n[2][3] = {}; int k[2] = {}; double foot = 0; Geo* held = nullptr; CloseUp close, plain; }; }
static Swarm SWARM[BUG_KINDS]; static constexpr int POOL = 22, SWARM_MAX = POOL + 8; namespace { struct Posed { int k; V p; double yaw, ph; int pose; };
  } static vector<Posed> SHOWN;
Geo* bugGeo(int k) {   // the one held in the hand. Built when the first of its kind is caught, so that thirteen copies do not lie in memory
  // items.cpp shows what is held at 1.25 times its size
  Swarm& s = SWARM[k]; if (!s.held) { Geo h = shapeOf(k, true).solid; BugPose o; rest(k, 0, o); bake(h, o); h.scale(0.8, 0.8, 0.8); s.held = own(std::move(h)); }
  return s.held; }
// for the lab: one insect held still
void bugSpecimen(int k, const V& p, double yaw, int pose, double ph) { if (k < 0) SHOWN.clear(); else SHOWN.push_back({k, p, yaw, ph, pose}); }
void buildInsects() {
  Mat* body = mat({1, 1, 1}, 0.88); body->vcol = body->dbl = true; body->anim = 6; Mat* film = mat({1, 1, 1}, 0.18); film->vcol = film->dbl = film->transparent = true;
    film->depthWrite = false; film->anim = 6; film->opacity = 0.17;
  for (int k = 0; k < BUG_KINDS; k++) { Swarm& s = SWARM[k]; for (int far_ = 0; far_ < 2; far_++) { if (far_) s.foot = shapeOf(k, false).foot;
    InstSet* set = s.at[far_] = new InstSet(SWARM_MAX); set->dynamic = true; set->count = 0;
      Node* a = s.n[far_][0] = new Node(new Geo, body, !far_, true); a->inst = set; a->visible = false; scene.add(a);
      if (k > Sulphur && k != Hawkmoth) { Node* b = s.n[far_][1] = new Node(new Geo, film, false, true); b->inst = set; b->visible = false; b->order = 3;
        /* after the water */ scene.add(b); }
      CloseUp& c = far_ ? s.plain : s.close; { c.to = {a->geo}; if (s.n[far_][1]) c.to.push_back(s.n[far_][1]->geo); c.make = [k, far_] { Shape q = shapeOf(k, !far_);
        vector<Geo> v; v.push_back(std::move(q.solid)); v.push_back(std::move(q.glass)); return v; }; } } }
  for (int i = 0; i < POOL; i++) { Bug b; b.t = rnd() * 3; b.ph = rnd() * 100; b.id = i; BUGS.push_back(b); }
}
static void show(int k, const BugPose& o, bool fine) { Swarm& s = SWARM[k]; const int f = fine ? 0 : 1; int& n = s.k[f]; if (n >= SWARM_MAX) return; InstSet& t = *s.at[f];
  t.set(n, o.p, o.q, {1, 1, 1}); Inst& i = t.d[n++];
  const double a[8] = {o.fore.flap, o.fore.sweep, o.fore.pitch, o.legs, o.hind.flap, o.hind.sweep, o.hind.pitch, o.smear}; for (int j = 0; j < 4; j++) { i.aux[j] = (float)a[j];
    i.c[j] = (float)a[j + 4]; } }

// ---- how they live
enum { Fly, Land, Sit };
// Where each kind is found: rainforest, monsoon forest, savanna, cloud forest, temperate forest, taiga, alpine. Chosen from what the research says of each kind's country; the
// shares are tuned.
static const double HOME[BUG_KINDS][BIOS] = {{0, 0.3, 0.7, 0, 1, 0.1, 0}, {1, 0.35, 0, 0.6, 0, 0, 0}, {0, 0.1, 0.2, 0, 1, 0.4, 0.5}, {0.9, 0.5, 0, 0.4, 0, 0, 0}, {0.35, 1, 1,
  0, 0.4, 0, 0}, {0.7, 1, 1, 0.2, 0.8, 0.2, 0},
  {1, 1, 0.6, 0.4, 1.2, 0.3, 0}, {1, 1, 0.1, 0.5, 0.2, 0, 0}, {0.35, 0.7, 0.8, 0.5, 1, 0.4, 0.5}, {0.8, 0.9, 0.7, 0.6, 0.9, 0.2, 0}, {0, 0.6, 1, 0, 0.9, 0.2, 0.5}, {0.9, 0.9,
    0.5, 0.3, 0.4, 0, 0}, {0.6, 1, 0.3, 0.4, 1, 0, 0}};
static bool byStream(double x, double z) { Water w; for (int i = 0; i < 9; i++) { const double a = i * TAU / 8, r = i < 8 ? 5 : 0, X = x + cos(a) * r, Z = z + sin(a) * r;
  waterInfo(X, Z, w); if (w.y > H(X, Z) + 0.03 && w.kind != K::Ocean) return true; } return false; }
static double suits(int k, const Clime& c, double x, double z) {   // how likely this kind is here, now
  if (FAULT == Fault::AnyBug) return 1; const Look& L = LOOK[k]; const double n = TOD.night, h = TOD.h; double w = 0; for (int i = 0; i < BIOS; i++) w += HOME[k][i] * c.w[i];
  if (WX.temp < L.warm || WX.rain > 0.35 || w < 0.05) return 0; const bool dusk = n > 0.12 && n < 0.9;
  switch (k) { case Owl: return n > 0.7 ? 0 : dusk ? w * 1.5 : w * 0.35;   // rests on a trunk by day, flies towards dusk
    case Rhino: return n > 0.5 ? w : 0; case Hawkmoth: return n > 0.3 ? w : 0; case Firefly: return n > 0.15 ? w * (dusk ? 2 : 0.8) : 0;
    case Cicada: return n < 0.2 && h > 9 && h < 18.5 ? w : 0; case Demoiselle: return n < 0.2 && byStream(x, z) ? w * 2.5 : 0;
      case Skimmer: return n < 0.3 ? w * (byStream(x, z) ? 1.6 : 0.7) : 0; default: return n < 0.25 ? w : 0; }
}
static double floorAt(double x, double z) { return std::max(H(x, z), waterInfo(x, z).y); }
static V feetOf(const Bug& b) { return b.seg ? woodSkin(b.seg, b.along, b.up, b.bark) : b.spot; }
static bool findRest(Bug& b) {   // something real to stand on: a trunk, a twig or a stem that suits it, or the ground
  const bool trunk = b.kind == Owl || b.kind == Rhino || b.kind == Cicada || b.kind == Hawkmoth, twig = b.kind == Skimmer || b.kind == Demoiselle,
    ground = b.kind == Hopper || (!trunk && !twig && rnd() < 0.45);
  if (!ground) { auto& L = query(b.p, trunk ? 6 : 4.5); const size_t n = L.size(); const size_t i0 = n ? (size_t)(rnd() * n) % n : 0; const double at = rnd(), a = rnd() * TAU;
    for (size_t i = 0; i < n; i++) { Seg* s = L[(i0 + i) % n]; if (s->gone || s->len < 0.05) continue;
      const bool wood = s->kind == K::Trunk || s->kind == K::Branch || s->kind == K::Stem || s->kind == K::Post || s->kind == K::Palm; if (!wood) continue;
      if (trunk ? s->r < 0.03 || fabs(s->ab.y) < s->len * 0.6 : twig ? s->r > 0.03 : s->r > 0.12) continue; V p; segPt(s, at, p);
        const double g = floorAt(p.x, p.z), hi = trunk ? 3.2 : 4; const double base = std::max(g, std::min(b.p.y - 3, g + 40));
      if (p.y < g + 0.15 || p.y > std::max(g + hi, base + hi) || p.distanceTo(b.p) > 8) continue; const V ax = s->ab.clone().normalize();
        V side = fabs(ax.y) > 0.6 ? V{cos(a), 0, sin(a)} : V{0, 1, 0}; side.addScaledVector(ax, -side.dot(ax)).normalize();
      b.seg = s; b.along = at; b.up = side; b.bark = barkUnder(s); double best = 0;
      for (int q = 0; q < 12; q++) {   // it settles on a ridge of the bark, not down in a furrow
        const double t = clamp(at + (rnd() - 0.5) * 0.3 / s->len, 0.02, 0.98); const double turn = trunk ? (rnd() - 0.5) * 0.35 / s->r : 0; Q spun;
          spun.setFromAxisAngle(ax, clamp(turn, -1.2, 1.2)); const V to = side.clone().applyQuaternion(spun);
        V c; segPt(s, t, c); const double out = woodSkin(s, t, to, b.bark).distanceTo(c); if (out > best) { best = out; b.along = t; b.up = to; } }
      b.ahead = ax.y < 0 ? ax.clone().multiplyScalar(-1) : ax; if (twig) b.ahead = b.ahead.clone().multiplyScalar(0.3).add({cos(a), 0, sin(a)}); return true;
        } if (trunk && b.kind != Rhino) return false; }
  for (int i = 0; i < 5; i++) { const double a = rnd() * TAU, d = b.kind == Hopper ? 0 : 0.4 + rnd() * 2.5, x = b.p.x + cos(a) * d, z = b.p.z + sin(a) * d, h = H(x, z);
    if (waterInfo(x, z).y > h - 0.01) { if (b.kind == Hopper) return false; continue; }
    b.seg = nullptr; b.spot = {x, h, z}; b.up = V{h - H(x + 0.05, z), 0.05, h - H(x, z + 0.05)}.normalize(); b.ahead = {cos(a), 0, sin(a)}; return true; }
  return false;
}
static void wander(Bug& b) {   // the next place to fly to. Curious kinds come and look at a warm, salty monkey; the rest keep their distance
  const Look& L = LOOK[b.kind]; const bool curious = b.kind <= Sulphur || b.kind == Bee || b.kind == Skimmer || b.kind == Firefly;
    const double a = rnd() * TAU, r = curious && rnd() < 0.4 ? 0.5 + rnd() * 1.2 : 2 + rnd() * 6;
  const double x = P.x.x + cos(a) * r, z = P.x.z + sin(a) * r, high = P.x.y - floorAt(P.x.x, P.x.z), g = floorAt(x, z);
    b.goal = {x, (high > 3 ? std::max(g, P.x.y - 1.2) : g) + lerp(L.lo, L.hi, rnd()), z};
}
static void takeOff(Bug& b, const V* from) {
  b.now = Fly; b.t = b.kind == Hopper ? 9 : 5 + rnd() * 10; b.wait = 0; wander(b); V away = from ? b.p.clone().sub(*from) : V{b.goal.x - b.p.x, 0, b.goal.z - b.p.z};
    away.y = 0; if (away.lengthSq() < 1e-4) away.set(1, 0, 0); away.normalize();
  if (from) b.goal = b.p.clone().addScaledVector(away, 5 + rnd() * 3).add({0, 0.8, 0}); b.seg = nullptr; b.power = 1; const double up = b.kind == Hopper ? 2.3 : 0.5;
  b.v = away.multiplyScalar(b.kind == Hopper ? 1.7 + rnd() : 0.3).addScaledVector(b.up, b.kind == Hopper ? 0 : 0.5); b.v.y += up;   // a grasshopper leaps; the others push off
}
static void spawn(Bug& b, const Clime& here) {
  b.t = 0.5 + rnd() * 2; if (game.mode != "survival" && game.mode != "free") return; if (caveShade(P.x) > 0.3) return; (void)here;
  const double a = rnd() * TAU, r = 8 + rnd() * 6, x = P.x.x + cos(a) * r, z = P.x.z + sin(a) * r; const Clime c = climeAt(x, z); double w[BUG_KINDS], sum = 0;
    for (int k = 0; k < BUG_KINDS; k++) { w[k] = suits(k, c, x, z); sum += w[k]; }
  for (auto& o : BUGS) if (o.alive && w[o.kind] > 0) { const double cut = w[o.kind] * 0.35; w[o.kind] -= cut; sum -= cut; }   // a mixture, not a cloud of one kind
  if (sum <= 1e-6 || rnd() > sum * 1.5) return; double q = rnd() * sum; int k = 0; while (k < BUG_KINDS - 1 && (q -= w[k]) > 0) k++; if (w[k] <= 0) return;
  const Look& L = LOOK[k]; b.kind = k; const double g = floorAt(x, z), high = P.x.y - floorAt(P.x.x, P.x.z);
    b.p = {x, (high > 3 ? std::max(g, P.x.y - 1.2) : g) + lerp(L.lo, L.hi, rnd()), z}; b.v = V{}; b.up = {0, 1, 0}; b.yaw = rnd() * TAU; b.pitch = b.roll = 0; b.age = 0;
    b.open = 0; b.power = 1; b.wait = 0;
  b.now = Fly; b.seg = nullptr; b.lit = 0; b.fine = false; b.alive = true; b.t = 4 + rnd() * 8; wander(b);
    if (rnd() < (k == Cicada || k == Owl || k == Hopper ? 0.9 : 0.35) && findRest(b)) { b.now = Sit; b.t = L.stay * rnd();
    } else if (k == Hopper || k == Cicada) b.alive = false;
}
static void turnTo(double& a, double want, double rate) { double d = want - a; d -= TAU * floor(d / TAU + 0.5); a += clamp(d, -rate, rate); }
static void fly(Bug& b, double dt, double d) {
  const Look& L = LOOK[b.kind]; V to = b.goal.clone().sub(b.p); const double far_ = std::max(1e-3, to.length()); V want; double acc = L.accel, face = 1;
    const double id = b.id * 2.4 + 1; b.power += (1 - b.power) * std::min(1.0, dt * 9);
  if (b.now == Land) { const V feet = feetOf(b); to = feet.clone().addScaledVector(b.up, SWARM[b.kind].foot + (far_ > 0.25 ? 0.08 : 0)).sub(b.p); b.goal = feet;
    const double l = to.length();
    if (l < 0.008 || (b.t < -4 && l < 0.03)) { b.now = Sit; b.t = L.stay * (0.4 + rnd() * 1.2); b.v = V{}; b.roll = 0; b.open = 0; return; } if (b.t < -8) { b.now = Fly;
      b.t = 3; b.seg = nullptr; wander(b); return; }
    want = to.multiplyScalar(std::min(L.speed, 0.12 + l * 2.2) / std::max(l, 1e-4)); acc = L.accel * 2.5; }
  else switch (b.kind) {
    // never straight: it swings from side to side of its course, rising on a few beats and sinking on a glide
    case Monarch: case Swallowtail: case Sulphur: case Morpho: case Owl: {
      const double sway = (sin(b.age * 4.1 + id) + 0.7 * sin(b.age * 6.7 + id * 3)) * (b.kind == Sulphur || b.kind == Swallowtail ? 0.75 : 0.55), l = std::max(0.05, hypot(to.x,
        to.z)); const V dir{to.x / l, 0, to.z / l};
      const bool big = b.kind == Morpho || b.kind == Owl, glide = sin(b.age * (big ? 5.2 : 3.1) + id * 5) > (big ? -0.05 : 0.45) && b.p.y > b.goal.y - 0.4;
        if (glide) b.power += (0 - b.power) * std::min(1.0, dt * 16);
      want = {dir.x * cos(sway) - dir.z * sin(sway), 0, dir.z * cos(sway) + dir.x * sin(sway)}; want.multiplyScalar(L.speed);
        want.y = clamp(to.y * 0.8, -0.5, 0.5) + (glide ? -0.45 : 0.45); if (far_ < 0.6) wander(b); break; }
    // hangs still, then darts
    case Skimmer: b.wait -= dt; if (b.wait > 0) { want.set(0, sin(b.age * 2 + id) * 0.05, 0); acc = 30; face = 0;
      } else { want = to.multiplyScalar((L.speed + 2 * sin(id * 3 + floor(b.age))) / far_); if (far_ < 0.5) { b.wait = 0.4 + rnd() * 1.1; wander(b); } } break;
    // slow and dancing, close over the bank
    case Demoiselle: { const double l = std::max(far_, 0.05); want = to.multiplyScalar(L.speed / l); want.y += sin(b.age * 5 + id) * 0.25; if (far_ < 0.3) { wander(b);
      b.t -= 2; } break; }
    case Bee: b.wait -= dt; if (b.wait > 0) { want = {sin(b.age * 7 + id) * 0.22, sin(b.age * 4.3) * 0.12, cos(b.age * 5.6 + id) * 0.22}; face = 0;
      } else { want = to.multiplyScalar(L.speed / far_); want.x += sin(b.age * 9 + id) * 0.5; want.z += cos(b.age * 8 + id) * 0.5;
        // from plant to plant, hanging in front of each
        if (far_ < 0.35) { b.wait = 0.5 + rnd() * 1.5; wander(b); b.goal.y = floorAt(b.goal.x, b.goal.z) + 0.3 + rnd() * 0.7; } } break;
    case Hawkmoth: b.wait -= dt; if (b.wait > 0) { want = {sin(b.age * 3 + id) * 0.25, 0, cos(b.age * 2.6 + id) * 0.25}; face = 0;
      } else { want = to.multiplyScalar(L.speed / far_); if (far_ < 0.5) { b.wait = 0.8 + rnd() * 1.6; wander(b); } } break;
    case Hopper: want = {b.v.x * 0.98, b.v.y - 5.2 * dt * 10, b.v.z * 0.98}; acc = 5.2; break;   // thrown by its legs, half carried by its wings
    // a J in the air, lit as it climbs
    case Firefly: { const double T = fmod(b.age + id, 6.0), l = std::max(0.05, hypot(to.x, to.z)); const bool rise = T > 0.5 && T < 1.15;
      want = {to.x / l * L.speed, T < 0.5 ? -0.7 : rise ? 1.05 : clamp(to.y, -0.3, 0.3), to.z / l * L.speed}; acc = 7;
      b.lit += ((rise ? 1 : 0) - b.lit) * std::min(1.0, dt * (rise ? 14 : 5)); if (far_ < 0.5) wander(b); break; }
    default: want = to.multiplyScalar(L.speed / far_); want.y += sin(b.age * 1.7 + id) * 0.2; if (far_ < 0.7) wander(b); }   // beetle and cicada: heavy, straight, loud
  if (b.now == Fly && b.kind != Hopper && P.v.length() > 3.5 && d < 2.5) want.addScaledVector(b.p.clone().sub(P.x).normalize(), 3);   // it dodges a rush
  V push = want.clone().sub(b.v); const double pl = push.length(), most = acc * dt; if (pl > most) push.multiplyScalar(most / pl); b.v.add(push); const V was = b.v;
  b.p.addScaledVector(b.v, dt); if (b.now == Fly) b.p.addScaledVector(windAt(b.p), dt * (b.kind <= Sulphur ? 0.45 : 0.2));
    const double g = floorAt(b.p.x, b.p.z) + SWARM[b.kind].foot; if (b.now == Fly && b.p.y < g + (b.kind == Hopper ? 0 : 0.08)) { b.p.y = g + (b.kind == Hopper ? 0 : 0.08);
    if (b.kind == Hopper) { if (findRest(b)) { b.now = Sit; b.t = L.stay * (0.3 + rnd()); b.v = V{}; } else { b.v = {b.v.x, 2.4, b.v.z}; } return; } b.v.y = std::max(0.0, b.v.y); }
  const double sp = hypot(b.v.x, b.v.z), old = b.yaw; if (b.now == Land && to.length() < 0.3) { turnTo(b.yaw, atan2(-b.ahead.z, b.ahead.x), L.turn * dt);
    } else if (sp > 0.12 && face > 0) turnTo(b.yaw, atan2(-b.v.z, b.v.x), L.turn * dt * 1.6);
  else if (face == 0) turnTo(b.yaw, atan2(-(b.goal.z - b.p.z), b.goal.x - b.p.x), L.turn * dt); double turned = b.yaw - old; turned -= TAU * floor(turned / TAU + 0.5);
  b.roll += (clamp(turned / dt * std::max(0.4, sp) * 0.06, -0.7, 0.7) - b.roll) * std::min(1.0, dt * 8);
    b.pitch += (L.pitch * (sp < 0.4 && b.kind != Skimmer ? 1.3 : 1) + clamp(b.v.y * 0.15, -0.3, 0.3) - b.pitch) * std::min(1.0, dt * 6); (void)was;
  if (b.now == Fly && b.t < 0 && b.kind != Hopper) { if (findRest(b)) { b.now = Land; b.t = 0; b.wait = 0; } else b.t = 2 + rnd() * 3; }
}
static void sit(Bug& b, double dt, double d) {
  const Look& L = LOOK[b.kind]; const V f = feetOf(b); b.p = f.clone().addScaledVector(b.up, b.kind >= 0 ? SWARM[b.kind].foot + (FAULT == Fault::FloatingBugs ? 0.05 : 0) : 0);
    b.lit += (0 - b.lit) * std::min(1.0, dt * 4);
  const bool sun = b.kind <= Sulphur && b.kind != Owl && TOD.night < 0.1;
    const double basking = sun ? smooth(0.1, 0.8, sin(b.age * 0.9 + b.id * 2) * 0.7 + 0.25 * sin(b.age * 2.3 + b.id)) : 0; b.open += (basking - b.open) * std::min(1.0, dt * 5);
  const double scare = b.kind == Owl || b.kind == Rhino || b.kind == Cicada ? 0.35 : 0.7;
    if ((d < scare + 0.6 && P.v.length() > 1.6) || (b.seg && b.seg->gone)) { takeOff(b, &P.x); return; }
  // out of its hours, or in rain or cold, it stays where it sits
  if (b.kind == Cicada && d < 14 && TOD.night < 0.2 && fmod(b.age + b.id * 3.1, 9) < 5 && rnd() < dt * 9) AU.at(b.p, 0.5).buzz(900);
    if (b.t < 0) { if (suits(b.kind, climeAt(b.p.x, b.p.z), b.p.x, b.p.z) > 0) takeOff(b, nullptr); else b.t = 4 + rnd() * 4; }
}
static BugPose poseOf(const Bug& b) {
  BugPose o; if (b.now == Sit) { rest(b.kind, b.open, o); o.p = b.p; o.q = stance(b.ahead, b.up); }
  else { beat(b.kind, b.ph, b.power, o); Q y, z, x; y.setFromAxisAngle({0, 1, 0}, b.yaw); z.setFromAxisAngle({0, 0, 1}, b.pitch); x.setFromAxisAngle({1, 0, 0}, b.roll);
    o.q = y.multiply(z).multiply(x); o.p = b.p;
    if (b.kind <= Sulphur) o.p.y += (b.kind == Morpho || b.kind == Owl ? 0.012 : 0.0066) * sin(b.ph * TAU) * b.power;   // each downstroke lifts the light body, a quarter beat late
    if (b.now == Land) o.legs = clamp((b.p.distanceTo(feetOf(b)) - 0.04) / 0.2, 0, 1); }
  if (b.kind == Firefly && b.lit > 0.02) o.legs = 1 + b.lit; return o;
}
static int trisOf(int k, int far_) { int n = 0; for (Node* m : SWARM[k].n[far_]) if (m) n += (int)m->geo->count / 3; return n; }
std::string bugJson(int kind) {
  std::string o = "["; char t[640]; bool first = true; for (auto& b : BUGS) if (b.alive && (kind < 0 || b.kind == kind)) { const BugPose p = poseOf(b); double gap = 0;
    if (b.now == Sit) { V f{0, -SWARM[b.kind].foot, 0}; f.applyQuaternion(p.q); f.add(p.p);
      if (b.seg) gap = skinGap(b.seg, f, b.bark); else gap = f.y - H(f.x, f.z); } const Clime c = climeAt(b.p.x, b.p.z); Water w;
    snprintf(t, sizeof t, "%s{\"id\":%d,\"kind\":%d,\"name\":\"%s\",\"now\":\"%s\",\"x\":%.4f,\"y\":%.4f,\"z\":%.4f,\"yaw\":%.3f,\"speed\":%.3f,\"ph\":%.4f,\"fore\":%.3f,"
      "\"hind\":%.3f,\"sweep\":%.3f,\"gap\":%.4f,\"on\":\"%s\",\"biome\":\"%s\",\"suits\":%.3f,"
      "\"stream\":%d,\"night\":%.3f,\"temp\":%.1f,\"lit\":%.2f,\"up\":[%.2f,%.2f,%.2f],\"tris\":[%d,%d]}", first ? "" : ",", b.id, b.kind, LOOK[b.kind].name,
        b.now == Fly ? "fly" : b.now == Land ? "land" : "sit", b.p.x, b.p.y, b.p.z, b.yaw, b.v.length(), b.ph, p.fore.flap, p.hind.flap,
      p.fore.sweep, gap, b.seg ? "wood" : "ground", bioName(c.main()), HOME[b.kind][(int)c.main()], byStream(b.p.x, b.p.z) ? 1 : 0, TOD.night, WX.temp, b.lit, b.up.x, b.up.y,
        b.up.z, trisOf(b.kind, 0), trisOf(b.kind, 1)); o += t; first = false; }
  return o + "]";
}
void updateInsects(double dt) {
  for (auto& s : SWARM) s.k[0] = s.k[1] = 0; const Clime here = climeAt(P.x.x, P.x.z);
  for (auto& b : BUGS) {
    b.t -= dt; if (!b.alive) { if (b.t < 0) spawn(b, here); if (!b.alive) continue; } b.age += dt; const Look& L = LOOK[b.kind]; const double d = b.p.distanceTo(P.x);
      if (d > 20 || (game.mode != "survival" && game.mode != "free")) { b.alive = false; b.t = rnd() * 3; continue; }
    b.ph += dt * L.hz * (FAULT == Fault::SlowBugs ? 0.4 : 1) * (b.kind <= Sulphur ? b.power > 0.5 ? 1 : 0 : 1); if (b.now == Sit) sit(b, dt, d); else fly(b, dt, d);
    if (b.now != Sit && L.hum > 0 && d < 2.2 && rnd() < dt * 5) AU.at(b.p, 0.5).buzz(L.hum); const double c = b.p.distanceTo(camPos); CloseUp& close = SWARM[b.kind].close;
      SWARM[b.kind].plain.want(); const double part = CloseUp::reach; if (c < 2.8 * part) close.want();   /* at 2 m a butterfly is about fifteen pixels high */
    b.fine = close.made && c < (b.fine ? 2.4 : 2.1) * part; show(b.kind, poseOf(b), b.fine);
  }
  for (auto& s : SHOWN) { BugPose o; if (s.pose == 0 || s.pose == 3) { rest(s.k, s.pose == 3 ? 1 : 0, o); o.q = stance({cos(s.yaw), 0, -sin(s.yaw)}, {0, 1, 0});
    } else { beat(s.k, s.ph, s.pose == 1 ? 1 : 0, o); o.q = stance({cos(s.yaw), 0, -sin(s.yaw)}, {0, 1, 0}); if (s.k == Firefly) o.legs = 1.8; }
    o.p = s.p; SWARM[s.k].plain.want(); if (s.ph < 90) SWARM[s.k].close.want(); show(s.k, o, s.ph < 90 && SWARM[s.k].close.made); }
  for (auto& s : SWARM) { s.close.tend(); s.plain.tend(); }
  for (auto& s : SWARM) for (int f = 0; f < 2; f++) { s.at[f]->count = s.k[f]; s.at[f]->dirty = true; for (Node* n : s.n[f]) if (n) n->visible = s.k[f] > 0 && n->geo->count > 0; }
}
