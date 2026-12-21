// Insects that come by, and can be snatched out of the air and eaten.
#include "audio.h"
#include "climate.h"
#include "foliage.h"
#include "game.h"
#include "land.h"

std::vector<Bug> BUGS; static InstSet* sets[BUG_KINDS]; static Geo* shapes[BUG_KINDS]; constexpr int PER = 8;
static const struct { const char* name; double speed, food, size, quick; bool night; double warm; }
  LOOK[BUG_KINDS] = {{"butterfly", 1.3, 4, 1, 9, false, 12}, {"dragonfly", 4.5, 5, 1, 70, false, 15}, {"beetle", 1.8, 7, 1, 55, false, 10}, {"moth", 1.2, 4, 1, 12, true, 8},
  {"grasshopper", 2.4, 8, 1, 40, false, 14}};
const char* bugName(int k) { return LOOK[k].name; } double bugFood(int k) { return LOOK[k].food; } Geo* bugGeo(int k) { return shapes[k]; }

static Geo bugShape(int kind) {
  static const Color BODY[] = {{0.03, 0.025, 0.02}, {0.03, 0.22, 0.2}, {0.05, 0.10, 0.03}, {0.25, 0.2, 0.14}, {0.16, 0.26, 0.04}}, WING[] = {{0.10, 0.30, 0.75}, {0.55, 0.62,
    0.66}, {0.45, 0.42, 0.3}, {0.45, 0.38, 0.27}, {0.35, 0.38, 0.16}}; Geo g; auto part = [&](Geo q, Color c) { q.tint(c); g.append(q); };
    const Color b = BODY[kind], w = WING[kind];
  if (kind == 2) { part(gSphere(0.014, 12, 8).scale(1.5, 0.8, 1), b); part(gSphere(0.007, 8, 6).translate(0.022, 0, 0), b); } else {
    const double L = kind == 1 ? 0.055 : kind == 4 ? 0.045 : 0.026; part(gSphere(1, 10, 6).scale(L / 2, 0.0045 + 0.002 * (kind == 4), 0.0045 + 0.002 * (kind == 4)), b);
    part(gSphere(0.006, 8, 6).translate(L / 2, 0.001, 0), b); }
  for (int s : {-1, 1}) { part(gCylinder(0.0005, 0.0005, 0.022, 3).rotZ(-0.9).translate(0.03, 0.009, s * 0.004), b); for (int k = 0; k < 3;
    k++) part(gCylinder(0.0006, 0.0008, 0.018, 3).rotX(s * 0.8).translate((k - 1) * 0.009, -0.007, s * 0.008), b); }
  Geo wings; for (int s : {-1, 1}) for (int k = 0; k < 2; k++) { const double len = kind == 0 ? 0.048 - 0.012 * k : kind == 1 ? 0.05 : kind == 3 ? 0.034 - 0.008 * k : 0.03,
    wide = kind == 0 || kind == 3 ? len * 0.85 : len * 0.24; const V d = V{k ? -0.55 : 0.35, 0, (double)s}.normalize(); Color c = w; if (k) c.scale(0.8);
    addLeaf(wings, {0.004 - 0.008 * k, 0.003, s * 0.003}, d, {d.z, 0, -d.x}, len, wide, 0.0012, 0.001, c, 3); }
  wings.normals(); wings.each([](Vtx& v) { v.ex[0] = std::max(0.002f, fabsf(v.p[2])); }); g.append(wings); return g;
}
void buildInsects() { for (int k = 0; k < BUG_KINDS; k++) { shapes[k] = own(bugShape(k)); sets[k] = new InstSet(PER); sets[k]->dynamic = true; Mat* m = mat({1, 1, 1}, 0.45);
  m->vcol = true; m->anim = 2; m->dbl = true; scene.add(new Node(shapes[k], m, true, true))->inst = sets[k]; for (int i = 0; i < PER;
  i++) BUGS.push_back({k, {0, -999, 0}, {}, rnd() * 4, false, rnd() * 100}); } }
void updateInsects(double dt) {
  int at[BUG_KINDS]{}; Q q; const Clime c = climeAt(P.x.x, P.x.z); const double chill = WX.temp, wet = WX.rain;
  for (auto& b : BUGS) {
    const auto& L = LOOK[b.kind]; const int i = at[b.kind]++; b.t -= dt; b.ph += dt * L.quick;
    if (!b.alive) { sets[b.kind]->zero(i); if (b.t > 0) continue; b.t = 2 + rnd() * 5; if (game.mode != "survival" && game.mode != "free") continue;
      if (chill < L.warm || wet > 0.35 || (TOD.night > 0.5) != L.night || caveShade(P.x) > 0.3) continue;
      const double a = rnd() * TAU, r = 5 + rnd() * 7, x = P.x.x + cos(a) * r, z = P.x.z + sin(a) * r, y = std::max(H(x, z), waterInfo(x, z).y) + 0.5 + rnd() * 2,
      high = P.x.y - H(P.x.x, P.x.z); b.p = {x, high > 3 ? P.x.y + (rnd() - 0.4) * 2 : y, z}; b.v = V{}; b.alive = true;
      b.goal = P.x.clone().add({(rnd() - 0.5) * 3, 0.4, (rnd() - 0.5) * 3}); b.t = 3; (void)c; }
    const double d = b.p.distanceTo(P.x); if (d > 17) { b.alive = false; b.t = rnd() * 4; continue; }
    if (b.t < 0) { b.t = b.kind == 1 ? 0.5 + rnd() : 1.2 + rnd() * 2.2; const double near_ = rnd() < 0.5 ? 1.2 : 5;
      b.goal = P.x.clone().add({(rnd() - 0.5) * 2 * near_, 0.1 + rnd() * 1.3, (rnd() - 0.5) * 2 * near_}); const double g = H(b.goal.x, b.goal.z) + 0.25;
      b.goal.y = std::max(b.goal.y, g); }
    // it dodges a rush
    V to = b.goal.clone().sub(b.p); const double l = std::max(0.05, to.length()); to.multiplyScalar(L.speed * std::min(1.0, l) / l);
      if (P.v.length() > 3.5 && d < 2.5) to.addScaledVector(b.p.clone().sub(P.x).normalize(), 3);
    const double s = b.ph * 0.35 + i; to.x += sin(s * 1.3) * 0.5; to.y += sin(s * 2.1) * (b.kind == 0 || b.kind == 3 ? 0.8 : 0.2); to.z += cos(s * 1.7) * 0.5;
      b.v.lerp(to, std::min(1.0, dt * 4)); b.p.addScaledVector(b.v, dt).addScaledVector(windAt(b.p), dt * 0.45);
      const double g = std::max(H(b.p.x, b.p.z), waterInfo(b.p.x, b.p.z).y) + 0.12; if (b.p.y < g) b.p.y = g;
    V f{b.v.x, b.v.y * 0.3, b.v.z}; if (f.lengthSq() < 1e-4) f.set(1, 0, 0); sets[b.kind]->set(i, b.p, q.setFromUnitVectors({1, 0, 0}, f.normalize()), {1.25, 1.25, 1.25});
      sets[b.kind]->d[i].aux[0] = (float)(sin(b.ph) * (b.kind == 0 || b.kind == 3 ? 1.2 : 0.6) + 0.25);
    if (d < 2.2 && rnd() < dt * 5 && L.quick > 30) AU.at(b.p, 0.5).buzz(L.quick * 3.2);
  }
  for (auto* s : sets) s->dirty = true;
}
