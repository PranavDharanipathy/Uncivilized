// Fish schools, bird flocks and fireflies. The larger animals are in beasts.cpp.
#include "game.h"
#include "foliage.h"
#include "audio.h"
static const V up{0, 1, 0}, Xax{1, 0, 0};

// ================================================================= fish: schooling, depth keeping, rheotaxis, flight
// fusiform body with elliptical section, forked caudal fin, dorsal + pectoral fins, countershading
Geo fishGeometry(double len, double hgt, double wid, uint32_t top, uint32_t belly, uint32_t stripe) {
  Geo g; const int segs = 14, ring = 10; const Color c1(top), c2(belly), c3(stripe);
  auto prof = [](double t) { return pow(sin(PI * clamp(t, 0, 1)), 0.75) * (t < 0.12 ? 0.85 + t * 1.2 : 1) * (t > 0.82 ? std::max(0.18, 1 - (t - 0.82) * 4) : 1); };
    auto put = [&](double x, double y, double z, const Color& c) { uint32_t k = g.vert(x, y, z); g.v[k].c[0] = (float)c.r; g.v[k].c[1] = (float)c.g;
    g.v[k].c[2] = (float)c.b; return k; };
  for (int i = 0; i <= segs; i++) { double t = (double)i / segs, x = (0.5 - t) * len, r = prof(t); for (int j = 0; j < ring; j++) {
    double a = (double)j / ring * TAU, k = smooth(-0.3, 0.5, sin(a)); Color c = c2; c.lerp(c1, k); if (sin(t * 24) > 0.55 && k > 0.3) c.lerp(c3, 0.6);
    put(x, sin(a) * hgt * 0.5 * r, cos(a) * wid * 0.5 * r, c); } }
  for (int i = 0; i < segs; i++) for (int j = 0; j < ring; j++) { uint32_t a = i * ring + j, b = i * ring + (j + 1) % ring, c = a + ring, d = b + ring; g.tri(a, c, b);
    g.tri(b, c, d); }
  auto fin = [&](std::vector<V> v, const Color& c) { uint32_t o = (uint32_t)g.v.size(); V m; for (auto& p : v) { put(p.x, p.y, p.z, c); m.add(p); }
    m.divideScalar((double)v.size()); V n; n.crossVectors(v[1].clone().sub(v[0]), v[2].clone().sub(v[0])).normalize().multiplyScalar(wid * 0.08);
    const uint32_t a = put(m.x + n.x, m.y + n.y, m.z + n.z, c), b = put(m.x - n.x, m.y - n.y, m.z - n.z, c), k = (uint32_t)v.size(); for (uint32_t i = 0; i < k; i++) {
      g.tri(o + i, o + (i + 1) % k, a); g.tri(o + (i + 1) % k, o + i, b); } };   // fins are thin lenses
  const double tx = -len * 0.5;
  fin({{tx + 0.03 * len, 0, 0}, {tx - 0.22 * len, hgt * 0.55, 0}, {tx - 0.12 * len, 0, 0}, {tx - 0.22 * len, -hgt * 0.55, 0}}, c1);
    fin({{len * 0.12, hgt * 0.45, 0}, {-len * 0.12, hgt * 0.85, 0}, {-len * 0.22, hgt * 0.4, 0}}, c1);
  fin({{len * 0.22, -hgt * 0.12, wid * 0.4}, {len * 0.05, -hgt * 0.3, wid * 0.95}, {len * 0.12, -hgt * 0.12, wid * 0.45}}, c2);
    fin({{len * 0.22, -hgt * 0.12, -wid * 0.4}, {len * 0.12, -hgt * 0.12, -wid * 0.45}, {len * 0.05, -hgt * 0.3, -wid * 0.95}}, c2); return g.normals();
}
struct Species { const char* name; double len, h, w; uint32_t top, belly, stripe; double s0, s1; };
static const Species SP[] = {{"tetra", 0.09, 0.03, 0.014, 0x5c7f86, 0xe8eef0, 0x2f6fb0, 0.35, 1.6}, {"cichlid", 0.28, 0.11, 0.04, 0x50684a, 0xd6d2b8, 0x2a3a28, 0.25,
    1.3}, {"trout", 0.32, 0.07, 0.045, 0x55603e, 0xeee4d2, 0xc77a86, 0.4, 2.2}, {"reef", 0.16, 0.08, 0.025, 0x2a7ac8, 0xffe060, 0x1a2a6a, 0.3, 1.5}, {"snapper", 0.42,
    0.14, 0.06, 0xc8664a, 0xf2d6c8, 0xa84a3a, 0.3, 1.8}};
enum { Tetra, Cichlid, Trout, Reef, Snapper };
struct School; struct Fish { int kind; School* sc; V p, v; double ph, amp = 0.6, flee = 0, respawn = 0; bool alive = true; }; struct School { V home; std::vector<Fish*> fish; };
static std::vector<School*> SCHOOLS; static std::vector<Fish*> FISH; static std::vector<Fish*> byKind[5]; static InstSet* fishSet[5];
static void addSchool(int kind, int n, const V& home) {
  auto* sc = new School{home, {}}; SCHOOLS.push_back(sc);
  for (int i = 0; i < n; i++) { auto* f = new Fish{}; f->kind = kind; f->sc = sc; double a = R(), b = R(), c = R();
    f->p = home.clone().add({(a - 0.5) * 2, (b - 0.5) * 0.4, (c - 0.5) * 2}); a = R(); b = R(); f->v = {a - 0.5, 0, b - 0.5}; f->ph = R() * TAU;
    f->p.y = std::min(f->p.y, waterInfo(f->p.x, f->p.z).y - 0.3); sc->fish.push_back(f); FISH.push_back(f); byKind[kind].push_back(f); }
}
static void buildFish() {
  const V lk{LAKE.x, LAKE.y - 1.5, LAKE.z}; for (int i = 0; i < 4; i++) { double a = R(), b = R();
    addSchool(Tetra, 11, lk.clone().add({(a - 0.5) * 30, 0, (b - 0.5) * 30})); } for (int i = 0; i < 3; i++) { double a = R(), b = R();
    addSchool(Cichlid, 4, lk.clone().add({(a - 0.5) * 26, -1, (b - 0.5) * 26})); }
  addSchool(Tetra, 12, {POND.x, POND_Y - 1, POND.z}); addSchool(Cichlid, 3, {POND.x + 1, POND_Y - 1.4, POND.z});
    for (int k = 1; k < (int)RIVER.nodes.size() - 2; k += 2) addSchool(Trout, 4, {RIVER.nodes[k].first, RIVER.y[k] - 1, RIVER.nodes[k].second});
  int made = 0; for (int t = 0; t < 400 && made < 7; t++) { double a = R() * TAU, x = IC.x + cos(a) * 270, z = IC.z + sin(a) * 270, h = H(x, z); if (h < -2 && h > -9) {
    addSchool(made % 3 ? Reef : Snapper, made % 3 ? 10 : 3, {x, -1.2, z}); made++; } }
  for (int k = 0; k < 5; k++) { auto& s = SP[k]; Mat* m = mat({1, 1, 1}, 0.35)->carve(Relief::Scales, 9, 0.002); m->vcol = true; m->metal = 0.25; m->anim = 1; m->fishLen = s.len;
    fishSet[k] = new InstSet((int)std::max<size_t>(1, byKind[k].size())); fishSet[k]->dynamic = true;
    scene.add(new Node(own(fishGeometry(s.len, s.h, s.w, s.top, s.belly, s.stripe)), m))->inst = fishSet[k]; }
}
void updateFish(double dt, const V& mk, bool inWater) {
  V a, b, c, t; Water w;
  for (auto* sc : SCHOOLS) {
    if (sc->home.distanceTo(mk) >= 140) continue;
    for (auto* f : sc->fish) {
      if (!f->alive) { f->respawn -= dt; if (f->respawn <= 0) { f->alive = true; f->p = sc->home; } continue; }
      auto& sp = SP[f->kind]; a.set(0, 0, 0); b.set(0, 0, 0); c.set(0, 0, 0); int cnt = 0;
      for (auto* o : sc->fish) { if (o == f || !o->alive) continue; double d = f->p.distanceTo(o->p); if (d < sp.len * 8) { b.add(o->v); c.add(o->p); cnt++;
        if (d < sp.len * 2.2) a.addScaledVector(t.subVectors(f->p, o->p).normalize(), (sp.len * 2.2 - d) * 6); } }
      if (cnt) { b.divideScalar(cnt).sub(f->v).multiplyScalar(0.8); c.divideScalar(cnt).sub(f->p).multiplyScalar(0.6); a.add(b).add(c); }
      a.addScaledVector(b.subVectors(sc->home, f->p), 0.08); a.x += sin(gameTime * 0.7 + f->ph) * 0.3; a.z += cos(gameTime * 0.5 + f->ph * 1.3) * 0.3;
        waterInfo(f->p.x, f->p.z, w); double bed = H(f->p.x, f->p.z);
      if (w.y < -1e8 || w.y - bed < 0.35) a.addScaledVector(b.subVectors(sc->home, f->p).normalize(), 4); else { double top = w.y - 0.15, bot = bed + 0.2;
        if (f->p.y > top) a.y -= (f->p.y - top) * 12; if (f->p.y < bot) a.y += (bot - f->p.y) * 12; }
      if (w.kind == K::River) a.addScaledVector(w.cur, -0.9);   // face and swim into the current
      if (f->p.distanceTo(mk) < (inWater ? 2.6 : 1.2)) { f->flee = 1.2; a.addScaledVector(b.subVectors(f->p, mk).normalize(), 9); } f->flee -= dt;
      double vm = sp.s1 * (f->flee > 0 ? 1.8 : 0.6); f->v.addScaledVector(a, dt); double s = f->v.length(); if (s > vm) f->v.multiplyScalar(vm / s);
        if (s < sp.s0) f->v.multiplyScalar(sp.s0 / (s ? s : 1)); f->p.addScaledVector(f->v, dt); if (w.kind == K::River) f->p.addScaledVector(w.cur, dt * 0.85);
      if (w.y > -1e8) f->p.y = clamp(f->p.y, bed + 0.12, w.y - 0.08); f->ph += dt * (4 + s / sp.len * 0.9); f->amp = clamp(0.6 + s / sp.s1 * 0.6, 0.5, 1.3);
    }
  }
  for (int k = 0; k < 5; k++) { auto& L = byKind[k]; for (int i = 0; i < (int)L.size(); i++) { auto* f = L[i]; if (!f->alive || f->p.distanceTo(mk) > 150) {
    fishSet[k]->zero(i); continue; } b = f->v; if (waterInfo(f->p.x, f->p.z, w).kind == K::River) b.addScaledVector(w.cur, -0.6); Q q;
    fishSet[k]->set(i, f->p, q.setFromUnitVectors(Xax, b.normalize()), {1, 1, 1}); fishSet[k]->d[i].aux[0] = (float)fmod(f->ph, TAU * 1000);
    fishSet[k]->d[i].aux[1] = (float)f->amp; } fishSet[k]->dirty = true; }
}
bool catchFish(int i) {
  V root; limbRoot(i, root); Fish* best = nullptr; double bd = 0.55; for (auto* f : FISH) { if (!f->alive) continue; double d = f->p.distanceTo(root);
    if (d < bd + SP[f->kind].len * 0.5) { bd = d; best = f; } } if (!best) return false;
  if (rnd() < (best->flee > 0 ? 0.3 : 0.75)) { best->alive = false; best->respawn = 60; Item* it = makeItem(IT::Fish, best->p); it->state = Item::Held; it->hand = i;
    P.held[i] = it; AU.splash(1); ev("catch", SP[best->kind].name); toastMaybe("Caught a fish!", "Use to eat"); return true; } best->flee = 2; AU.splash(0.5); return false;
}

// ================================================================= birds: flocks that roam, perch on branch tips, scatter
enum class BS { Fly, Land, Perch }; enum BT { Macaw, Parrot, Egret, Gull };
struct Bird { V p, v, home; BS state = BS::Fly; std::optional<V> perch; double t, flap; };
struct Flock { BT type; uint32_t col, wing, beak; int n; double size, h0, h1; std::vector<Bird> b; InstSet* set = nullptr; };
static Flock FLOCKS[] = {{Macaw, 0xd32a1e, 0x2a5ad8, 0xe8e0c8, 18, 1.25, 14, 30}, {Parrot, 0x3cae3a, 0x1f7a2a, 0x333333, 14, 1, 12, 26}, {Egret, 0xf4f4f0, 0xf0f0ea,
    0xe8b830, 8, 1.7, 6, 16}, {Gull, 0xeeeeee, 0x9aa0a8, 0xe8b830, 10, 1.4, 10, 24}}; static std::vector<V> tips;
static Geo birdGeometry(const Flock& T) {
  Geo g; auto add = [&](Geo q, uint32_t c, bool wing) { q.tint(Color(c)); if (wing) q.each([](Vtx& v) { v.ex[0] = fabsf(v.p[2]); }); g.append(q); };
  add(gSphere(0.1, 14, 10).scale(1.7, 0.8, 0.8), T.col, false); add(gSphere(0.06, 10, 8).translate(0.18, 0.05, 0), T.col, false);
    add(gCone(0.025, 0.07, 6).rotZ(-PI / 2).translate(0.26, 0.04, 0), T.beak, false); add(featherWing(0.22, 0.13).translate(-0.24, 0, 0), T.col, false);
  for (int s : {1, -1}) add(featherWing(0.17, 0.46).translate(0, 0.01, s * 0.22), T.wing, true); return g.normals();
}
static void buildBirds() {
  for (Seg* s : segs) if (s->kind == K::Branch && s->len > 1.5) tips.push_back(s->b);
  for (auto& T : FLOCKS) {
    Mat* m = mat({1, 1, 1}, 0.7)->carve(Relief::Plumage, 4, 0.004); m->vcol = true; m->anim = 2; T.set = new InstSet(T.n); T.set->dynamic = true;
      scene.add(new Node(own(birdGeometry(T)), m, true))->inst = T.set; V c;
      if (T.type == Gull) c.set(IC.x + 200, 0, IC.z + 120); else if (T.type == Egret) c.set(LAKE.x, 0, LAKE.z); else { double a = R(), b = R();
      c.set(10 + (a - 0.5) * 60, 0, -6 + (b - 0.5) * 60); }
    for (int i = 0; i < T.n; i++) { Bird b; double x = R(), y = R(), z = R(); b.p = c.clone().add({(x - 0.5) * 20, T.h0 + y * (T.h1 - T.h0), (z - 0.5) * 20}); x = R();
      z = R(); b.v = V{x - 0.5, 0, z - 0.5}.multiplyScalar(4); b.t = R() * 20; b.flap = R() * 6; b.home = c; T.b.push_back(b); }
  }
}
void updateBirds(double dt, const V& mk) {
  V a, c;
  for (auto& T : FLOCKS) {
    for (int i = 0; i < T.n; i++) {
      Bird& b = T.b[i]; float* fl = T.set->d[i].aux; b.t -= dt; double dm = b.p.distanceTo(mk);
      if (b.state == BS::Perch) {
        b.v.set(0, 0, 0); fl[0] = 0.9f; if (dm < (T.type == Egret ? 8 : 5) || b.t < 0) { b.state = BS::Fly; b.t = 10 + rnd() * 20;
          b.v = V{rnd() - 0.5, 1.5, rnd() - 0.5}.multiplyScalar(4); if (dm < 6) { AU.flutter(clamp((b.p.x - mk.x) * 0.2, -0.8, 0.8)); AU.birdAlarm(); ev("birds_scatter"); } }
      } else if (b.state == BS::Fly) {   // flocking around a slowly roaming centre
        if (T.type < Egret) b.home.set(10 + sin(gameTime * 0.013 + T.n) * 80, 0, -6 + cos(gameTime * 0.011 + T.n) * 70); a.subVectors(b.home, b.p);
          a.y = (T.h0 + (T.h1 - T.h0) * 0.5 + H(b.p.x, b.p.z) * 0.6 - b.p.y) * 0.6; a.multiplyScalar(0.05);
        for (auto& o : T.b) { if (&o == &b || o.state != BS::Fly) continue; double d = o.p.distanceTo(b.p);
          if (d < 3) a.addScaledVector(c.subVectors(b.p, o.p), (3 - d) * 0.6); else if (d < 12) a.addScaledVector(o.v, 0.02); }
          if (dm < 4) a.addScaledVector(c.subVectors(b.p, mk).normalize(), 6);
        b.v.addScaledVector(a, dt * 2); double sp = b.v.length(), vm = T.type == Egret ? 5 : 7; if (sp > vm) b.v.multiplyScalar(vm / sp);
          if (sp < 3) b.v.multiplyScalar(3 / (sp ? sp : 1)); b.p.addScaledVector(b.v, dt); if (b.p.y < H(b.p.x, b.p.z) + 3) b.v.y += dt * 8;
        double gl = T.type >= Egret ? 0.6 : 0.15; b.flap += dt * (T.type == Egret ? 7 : 14); fl[0] = (float)(sin(b.flap) * 0.9 * (sin(b.flap * 0.13 + i) > -gl ? 1 : 0.05) + 0.1);
        if (b.t < 0 && T.type != Gull) { b.perch.reset(); if (T.type == Egret) { double an = rnd() * TAU;
          b.perch = V{LAKE.x + cos(an) * (LAKE.r - 1), LAKE.y + 0.02, LAKE.z + sin(an) * (LAKE.r - 1)}; } else { const V& tp = tips[(size_t)(rnd() * tips.size())];
          if (tp.distanceTo(b.p) < 60) b.perch = tp.clone().add({0, 0.12, 0}); } b.t = 6 + rnd() * 8; if (b.perch) b.state = BS::Land; }
      } else { a.subVectors(*b.perch, b.p); double d = a.length(); b.v.lerp(a.normalize().multiplyScalar(std::min(6.0, d * 2 + 0.5)), dt * 3);
        b.p.addScaledVector(b.v, dt); b.flap += dt * 16; fl[0] = (float)(sin(b.flap) * 0.8); if (d < 0.15) { b.state = BS::Perch; b.p = *b.perch; b.t = 8 + rnd() * 25; } }
      c = b.v; if (c.lengthSq() < 1e-4) c.set(cos(i), 0, sin(i)); Q q; T.set->set(i, b.p, q.setFromUnitVectors(Xax, c.normalize()), {T.size, T.size, T.size});
    } T.set->dirty = true;
  }
}

// ================================================================= fireflies
static PointSet flySet; static std::vector<std::pair<V, double>> FL;
void updateFlies(double t, const V& cam, double night) {
  flySet.visible = night > 0.3; if (!flySet.visible) return;
  for (size_t i = 0; i < FL.size(); i++) { auto& [o, ph] = FL[i];
    double x = cam.x + o.x + sin(t * 0.3 + ph) * 1.5, z = cam.z + o.z + cos(t * 0.25 + ph) * 1.5, y = H(x, z) + o.y + sin(t * 0.9 + ph) * 0.3,
      bl = night > 0.5 ? pow(std::max(0.0, sin(t * 2.2 + ph * 7)), 6) : 0;
    flySet.d[i] = {{(float)x, (float)y, (float)z}, 0.12f, {(float)(0.7 * bl), (float)bl, (float)(0.3 * bl), (float)bl}}; }
}

void buildCreatures() {
  buildFish(); buildBirds(); for (int i = 0; i < 90; i++) { double a = R(), b = R(), c = R(), d = R();
    FL.push_back({{(a - 0.5) * 30, 0.3 + b * 2.5, (c - 0.5) * 30}, d * TAU}); } flySet.d.resize(90); flySet.additive = true; flySet.visible = false;
    flySet.kind = PointKind::Fly; pointSets.push_back(&flySet);
}
