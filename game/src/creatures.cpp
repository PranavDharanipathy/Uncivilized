// Fish schools, bird flocks and fireflies. The larger animals are in beasts.cpp.
#include "game.h"
#include "foliage.h"
#include "shapes.h"
#include "audio.h"
#include "wild.h"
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
struct FishSort { const char* name; double len, h, w; uint32_t top, belly, stripe; double s0, s1; };
static const FishSort SP[] = {{"tetra", 0.09, 0.03, 0.014, 0x5c7f86, 0xe8eef0, 0x2f6fb0, 0.35, 1.6}, {"cichlid", 0.28, 0.11, 0.04, 0x50684a, 0xd6d2b8, 0x2a3a28, 0.25,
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

// ================================================================= birds (built in birds.cpp)
// How each kind holds itself and beats its wings. Rates and strokes: research/r-animals.
struct Style {
  // beats a second; how high and low the wings go (radians); part of the beat spent going down; how far they close going up
  const char* name; double hz, up, down, share, foldUp, bend, twist;
  // gliding: how high the wings are held and how far closed; closed: how they lie; pitch of the body standing and flying
  double glide, sweep, rest, stand, cruise;
};
static const Style STYLE[BIRD_KINDS] = {
  {"scarlet macaw", 4.6, 0.95, -0.60, 0.5, 0.42, 0.9, 0.9, 0.10, 0.05, -1.25, 0.95, 0.05}, {"toco toucan", 5.1, 0.95, -0.65, 0.5, 0.45, 0.9, 0.9, 0.05, 0.25, -1.2, 0.70, 0.05},
  {"great egret", 2.0, 0.65, -0.45, 0.5, 0.32, 0.6, 0.5, 0.08, 0.05, -1.15, 0.45, 0.02}, {"kelp gull", 3.0, 0.65, -0.45, 0.5, 0.30, 0.6, 0.5, 0.08, 0.10, -1.2, 0.10, 0.02},
  {"turkey vulture", 2.6, 0.70, -0.45, 0.5, 0.30, 0.5, 0.4, 0.24, 0.00, -1.15, 0.65, 0.02}, {"robin", 14.5, 1.15, -0.80, 0.47, 0.66, 5.0, 5.0, 0.10, 0.95, -1.15, 0.56, 0.12},
  {"ruby-throated hummingbird", 42.0, 1.0, -1.0, 0.5, 0.05, 5.0, 25.0, 0.10, 0.10, -1.2, 0.75, 0.85}};
struct Pose { V p; Q q; double flap = 0, fold = 0, bend = 0, twist = 0, legs = 0, yaw = 0, pitch = 0, spread = 0, raise = 0; };
struct Crowd { V foot; CloseUp close, plain; InstSet *near_ = nullptr, *away = nullptr; Node* n[4] = {}; int k0 = 0, k1 = 0; };
static Crowd CROWD[BIRD_KINDS]; static const int CROWD_MAX = 24;
static void beat(const Style& S, double ph, double power, Pose& o) {   // ph: 0 = wings at the top, about to come down. power 0..1: from gliding to full strokes
  ph -= floor(ph); const bool dn = ph < S.share; const double t = dn ? ph / S.share : (ph - S.share) / (1 - S.share), sw = cos(t * PI), rate = sin(t * PI);
  const double mid = (S.up + S.down) / 2, amp = (S.up - S.down) / 2; o.flap = lerp(S.glide, mid + amp * (dn ? sw : -sw), power);
    o.fold = lerp(S.sweep, dn ? 0 : S.foldUp * pow(rate, 0.8), power);
  o.bend = (dn ? 1.0 : -0.55) * rate * S.bend * power + (1 - power) * S.bend * 0.35; o.twist = (dn ? -1 : 0.7) * rate * S.twist * power; o.legs = 1;
}
static void pack(Inst& i, const Pose& o) { i.aux[0] = (float)o.flap; i.aux[1] = (float)o.fold; i.aux[2] = (float)o.bend; i.aux[3] = (float)o.twist; i.c[0] = (float)o.legs;
  i.c[1] = (float)o.yaw; i.c[2] = (float)o.pitch;
  i.c[3] = (float)(clamp(o.spread, 0, 1) + 2 * floor(o.raise * 100)); }
static void show(Crowd& c, const Pose& o, bool fine) { InstSet& s = fine ? *c.near_ : *c.away; int& k = fine ? c.k0 : c.k1; if (k >= CROWD_MAX) return;
  s.set(k, o.p, o.q, {1, 1, 1}); pack(s.d[k++], o); }
static Q bodyTurn(double yaw, double pitch, double roll) { Q a, b; a.setFromAxisAngle({0, 1, 0}, yaw); b.setFromAxisAngle({0, 0, 1}, pitch); a.multiply(b);
  b.setFromAxisAngle({1, 0, 0}, roll); return a.multiply(b); }
static Pose standing(int k, const V& feet, double yaw) { Pose o; o.q = bodyTurn(yaw, STYLE[k].stand, 0); V f = CROWD[k].foot; f.applyQuaternion(o.q); o.p = feet.clone().sub(f);
  o.flap = WING_SHUT; o.fold = 1; o.pitch = -STYLE[k].stand; return o; }
struct Shown { int k; V p; double yaw, ph; int pose; }; static std::vector<Shown> SHOWN;
// for the lab: one bird, held still in a pose, to be looked at
void specimen(int k, const V& p, double yaw, int pose, double ph) { if (k < 0 || k >= 100) bugSpecimen(k < 0 ? -1 : k - 100, p, yaw, pose, ph); if (k >= 100) return;
  if (k < 0) SHOWN.clear(); else SHOWN.push_back({k, p, yaw, ph, pose}); }
// ---- how they live. Groups have a home; when the player has gone far away, a group settles somewhere new near them, but only in country that suits its kind.
// The numbers in Ways are tuned to the kinds' descriptions in research/r-animals; only the cruising speeds of vulture and egret were measured.
enum class Do { Away, Perch, Fly, Land };   // Away: no fitting place near the player, so not drawn at all
struct Ways {
  double cruise, accel, turn, lo, hi, roam;     // m/s; m/s2 it can change its speed by; radians a second; height above the ground it flies at; how far from home it goes
  double rmin, rmax, stay, wary, snap;          // the branches its feet fit; seconds it stays; how near the player may come; how fast its head turns, rad/s
  double glides;                                // share of level flight spent gliding
};
static const Ways WAYS[BIRD_KINDS] = {
  {11, 8, 2.6, 16, 28, 40, 0.015, 0.09, 35, 5, 9, 0.0}, {9, 8, 3.0, 12, 22, 35, 0.015, 0.09, 22, 5, 9, 0.45}, {10, 5, 1.6, 5, 12, 60, 0, 0, 70, 9, 5, 0.1},
  {10, 6, 2.0, 7, 20, 90, 0, 0, 40, 7, 8, 0.5}, {10.4, 4, 0.8, 34, 60, 45, 0.03, 0.14, 90, 12, 6, 0.97}, {8, 18, 9.0, 2, 6, 22, 0.004, 0.04, 9, 4, 16, 0.0},
  {8, 26, 12.0, 1.2, 5, 14, 0.0015, 0.05, 9, 2.2, 18, 0.0}};
struct Bird {
  int kind = 0, group = 0; Do now = Do::Away; V p, v, aim, feet, hopTo, hopFrom; Seg* seg = nullptr; double along = 0, yaw = 0, pitch = 0, roll = 0;
  double open = 0, power = 1, ph = 0, legs = 0, spread = 0, raise = 0, t = 0, id = 0;
  double headYaw = 0, headPitch = 0, toYaw = 0, toPitch = 0, look = 0, act = 0, hop = 0, stride = 0, fear = -1, dip = 0, facing = 0, bow = 0; int doing = 0, spots = 0;
  bool fine = false; int bark = 0;                            // drawn with the near model: only the drawing uses this
};
enum { LOOK, PREEN, CALL, WALK, STARE, SUN };
struct Group { int kind; V home; double wait = 0; bool here = true; }; static std::vector<Group> GROUPS; static std::vector<Bird> BIRDS; static double freshAt = -1;
static double sway(double id, double rate) { return sin(gameTime * rate + id * 2.4) + 0.6 * sin(gameTime * rate * 1.73 + id * 5.1); }   // slow and never quite repeating, -1.6..1.6
static double roomFor(int kind, double x, double z) {   // how well this place suits the kind, 0..1
  const double h = H(x, z); const Clime c = climeAt(x, z, h); const double *w = c.w; auto is = [&](Bio b) { return w[(int)b]; };
  if (FAULT == Fault::AnyBird) return 1;
  switch (kind) {
    case Macaw: return h > 0.5 ? is(Bio::Rainforest) : 0;
    case Toucan: return h > 0.5 ? is(Bio::Rainforest) + is(Bio::Monsoon) + 0.5 * is(Bio::Savanna) : 0;
    case Robin: return h > 0.5 ? is(Bio::Temperate) + is(Bio::Taiga) : 0;
    case Hummingbird: return h > 0.5 ? is(Bio::CloudForest) + is(Bio::Rainforest) : 0;
    case Vulture: return h > 0.5 && c.mean > 12 ? is(Bio::Savanna) + is(Bio::Monsoon) + is(Bio::Rainforest) + 0.6 * is(Bio::Temperate) : 0;
    default: break; }
  for (int i = 0; i < 8; i++) { const double a = i * TAU / 8, r = kind == Gull ? 35 : 12; Water q; const double X = x + cos(a) * r, Z = z + sin(a) * r; waterInfo(X, Z, q);
    if (q.y > H(X, Z) + 0.05 && (kind == Gull) == (q.kind == K::Ocean) && c.mean > 8) return 1; }   // the sea for a gull, fresh water for an egret
  return 0;
}
// The body of the player touches straight round lengths of wood; what is seen is one curve through them, thinner towards its tip and cut by furrows. An animal has to stand
// on what is seen. This is limbPos in shaders.hlsl for one point: the place on the drawn wood at `along` (0..1), on the side that faces `out`.
int barkUnder(const Seg* s) {   // which bark that tree has. Only asked when an animal chooses a place to settle
  if (s->timber < 0) return 0; const int cx = (int)floor(s->a.x / CHUNK), cz = (int)floor(s->a.z / CHUNK);
  for (int i = -1; i <= 1; i++) for (int j = -1; j <= 1; j++) if (const Chunk* c = chunkAt(cx + i, cz + j)) for (size_t k = 0; k < c->bark.size() && k < c->barkKind.size();
    k++) if (c->bark[k] == s) return c->barkKind[k];
  return 1;
}
V woodSkin(const Seg* s, double along, const V& out, int bark) {
  if (s->kind == K::Palm || (s->kind == K::Stem && s->timber < 0) || s->grown < -1500) { V o; segPt(s, along, o);
    return o.addScaledVector(out, s->r * (s->grown < -1500 ? 1 : lerp(1.0, s->kind == K::Palm ? 0.85 : 0.7, along))); }
  const LimbPart w = limbOf(s, [](const Seg* q, V& a, V& b) { a = q->a; b = q->b; }); const V ax = w.b.clone().sub(w.a), mid = w.a.clone().add(w.b).multiplyScalar(0.5);
    const double L = ax.length(), t = along, t2 = t * t, t3 = t2 * t;
  const V d = ax.clone().multiplyScalar(1 / L); const double rm = 0.5 * std::min(w.r0, w.r1);
    auto lean = [&](const V& T) { return T.clone().multiplyScalar(std::min(1.0, rm / (0.15 * L * T.distanceTo(d) + 1e-5))).sub(d); };
  const V U0 = lean(w.t0), U1 = lean(w.t1), c = mid.clone().addScaledVector(ax, t - 0.5).addScaledVector(U0, L * (t3 - 2 * t2 + t)).addScaledVector(U1, L * (t3 - t2));
  const V T = d.clone().addScaledVector(U0, 3 * t2 - 4 * t + 1).addScaledVector(U1, 3 * t2 - 2 * t).normalize(); const double e = 1 / (1 + std::max(T.y, -0.999));
  const V X{1 - T.x * T.x * e, -T.x, -T.x * T.z * e}, Z{-T.x * T.z * e, -T.z, 1 - T.z * T.z * e}; const double x = out.dot(X), z = out.dot(Z), l = std::max(1e-6, hypot(x, z));
    double ang = atan2(x, z); if (ang < 0) ang += TAU;
  const double ph = mid.x * 3.1 + mid.z * 1.7; double r = lerp(w.r0, w.r1, 0.3 * t + 0.7 * smooth(0.55, 1.0, t)); const double on = 1 - smooth(0.45, 1.0, t);
  if (w.code < -500 && w.code > -1500) { const double lobe = 0.5 + 0.3 * cos(ang * 3 + ph) + 0.2 * cos(ang * 5 + ph * 2.3);
    r *= 1 + 0.7 * exp(-std::max(t * L - (-1000 - w.code) / 100, 0.0) / (1.5 * w.r0)) * (0.5 + 0.8 * lobe * lobe) * on; }
    else if (w.code < 0 && w.code > -500) r *= 1 + 0.5 * exp(-std::max(t * L + w.code, 0.0) / (1.2 * w.r0)) * on;
  // barkM in scene.cpp and wild.cpp
  const double tiles = 0.85, deep = 0.045, u = ang / TAU * std::max(1.0, floor(TAU * w.girth * tiles + 0.5)), v = (std::max(w.code, 0.0) + t * L) * tiles;
  r *= 1 + (barkHeight(bark, u, v) - 1) * std::min(deep * 1.3 / std::max(r, 0.02), 0.22); return c.clone().addScaledVector(X, x / l * r).addScaledVector(Z, z / l * r);
}
double skinGap(const Seg* s, const V& p, int bark) {   // how far a point is from the nearest drawn bark: a search over the skin, for the probes only
  V c; segPt(s, segT(p, s), c); const V ax = s->ab.clone().normalize(); V x = fabs(ax.y) < 0.9 ? V{0, 1, 0} : V{1, 0, 0}; x.addScaledVector(ax, -x.dot(ax)).normalize();
    const V z = ax.clone().cross(x);
  double bt = segT(p, s), ba = 0, best = 1e9, wt = std::min(0.5, 0.3 / s->len), wa = PI;
  for (int pass = 0; pass < 7; pass++, wt *= 0.3, wa *= 0.3) { const double t0 = bt, a0 = ba;
    for (int i = -5; i <= 5; i++) for (int k = -8; k <= 8; k++) { const double t = clamp(t0 + wt * i / 5, 0, 1), a = a0 + wa * k / 8;
    const double d = p.distanceTo(woodSkin(s, t, x.clone().multiplyScalar(cos(a)).addScaledVector(z, sin(a)), bark)); if (d < best) { best = d; bt = t; ba = a; } } }
  return best;
}
static V feetOf(const Bird& b) { if (!b.seg) return b.feet; const V d = b.seg->ab.clone().normalize(); const double up = sqrt(std::max(0.05, 1 - d.y * d.y));
  V o = woodSkin(b.seg, b.along, {-d.x * d.y / up, up, -d.z * d.y / up}, b.bark); if (FAULT == Fault::FloatingFeet) o.y += 0.12; return o; }   // the top of the round branch
static double standPitch(const Bird& b) { return STYLE[b.kind].stand + b.bow; }
static V bodyAt(const Bird& b, const V& feet) { V f = CROWD[b.kind].foot; f.applyQuaternion(bodyTurn(b.yaw, b.now == Do::Perch ? b.pitch : standPitch(b), 0));
  return feet.clone().sub(f); }
static bool taken(const Seg* s, double at, const V& p, const Bird* me) { for (auto& o : BIRDS) if (&o != me && (o.now == Do::Perch || o.now == Do::Land)) {
  if (s ? o.seg == s && fabs(o.along - at) * s->len < 0.3 :
    !o.seg && hypot(o.aim.x - p.x, o.aim.z - p.z) < 0.8) return true; } return false; }
static bool findBranch(Bird& b, const V& near_, double r) {
  const Ways& W = WAYS[b.kind]; auto& L = query(near_, r); const size_t n = L.size(); if (!n) return false; const size_t i0 = (size_t)(rnd() * n) % n;
    const double at = 0.3 + rnd() * 0.55;
  for (size_t k = 0; k < n; k++) { Seg* s = L[(i0 + k) % n];
    if (s->gone || s->kind != K::Branch || s->r < W.rmin || s->r > W.rmax || s->len < 0.35 || fabs(s->ab.y) > s->len * 0.5) continue;
    V p; segPt(s, at, p); if (p.distanceTo(near_) > r * 1.3 || p.y < H(p.x, p.z) + 1.2 || taken(s, at, p, &b)) continue; b.seg = s; b.along = at; b.bark = barkUnder(s);
      return true; }
  return false;
}
static bool findGround(Bird& b, const V& home, double r) {   // egrets wade at the edge, gulls stand on the beach, robins feed on open soil
  for (int i = 0; i < 10; i++) { const double a = rnd() * TAU; double d = sqrt(rnd()) * r; if (b.kind == Egret) {   // walk out along a line until the water is a wading depth
      const double want = 0.04 + rnd() * 0.14; Water q; for (d = 0; d < r; d += 0.35) { const double X = home.x + cos(a) * d, Z = home.z + sin(a) * d; waterInfo(X, Z, q);
        if (fabs(q.y - H(X, Z) - want) < 0.07) break; } }
    const V p{home.x + cos(a) * d, 0, home.z + sin(a) * d}; const double h = H(p.x, p.z); Water w; waterInfo(p.x, p.z, w);
    const double deep = w.y - h, slope = hypot(H(p.x + 0.5, p.z) - h, H(p.x, p.z + 0.5) - h) * 2; if (slope > (b.kind == Egret ? 0.9 : 0.5) || taken(nullptr, 0, p, &b)) continue;
    if (b.kind == Egret ? !(deep > 0.01 && deep < 0.24 && w.kind != K::Ocean) : deep > -0.03 || (b.kind == Gull && h > 4)) continue;
    b.seg = nullptr; b.feet = {p.x, h, p.z}; b.aim = b.feet; return true; }
  return false;
}
static bool findPerch(Bird& b, bool anywhere) {
  const V& home = GROUPS[b.group].home; const Ways& W = WAYS[b.kind];
  if (b.kind == Egret || b.kind == Gull) return findGround(b, anywhere ? home : b.p, b.kind == Gull ? 45 : 30) || findGround(b, home, 45);
  if (b.kind == Robin && rnd() < 0.55 && findGround(b, anywhere ? home : b.p, 12)) return true;
  const double a = rnd() * TAU, d = sqrt(rnd()) * W.roam * 0.6; V q = anywhere ? V{home.x + cos(a) * d, 0, home.z + sin(a) * d} : b.p.clone();
    q.y = H(q.x, q.z) + (b.kind == Vulture ? 16 : lerp(W.lo, W.hi, rnd()) * 0.75);
  return findBranch(b, q, b.kind == Robin || b.kind == Hummingbird ? 5 : 9);
}
static void waypoint(Bird& b) {
  const Group& g = GROUPS[b.group]; const Ways& W = WAYS[b.kind]; const double a = rnd() * TAU, d = sqrt(rnd()) * W.roam; b.aim = {g.home.x + cos(a) * d, 0, g.home.z + sin(a) * d};
  b.aim.y = std::max(H(b.aim.x, b.aim.z), 0.0) + lerp(W.lo, W.hi, rnd());
}
static void takeOff(Bird& b, const V* from) {   // a leap first, wings up; the first strokes are the strongest
  const double jump = b.kind == Robin || b.kind == Hummingbird ? 1.8 : 2.4; b.p = bodyAt(b, feetOf(b)); b.now = Do::Fly; b.seg = nullptr; b.doing = LOOK; b.stride = 0;
    b.hop = 0; b.fear = -1; waypoint(b);
  if (from) { V away = b.p.clone().sub(*from); away.y = 0; if (away.lengthSq() < 0.01) away.set(1, 0, 0); away.normalize();
    b.aim = b.p.clone().addScaledVector(away, 25 + rnd() * 20);
    b.aim.y = std::max(H(b.aim.x, b.aim.z), 0.0) + WAYS[b.kind].hi * 0.9; b.yaw = atan2(-away.z, away.x); }
  b.v = {cos(b.yaw) * jump * 0.7, jump, -sin(b.yaw) * jump * 0.7}; b.ph = 0; b.power = 1;
    b.t = b.kind == Vulture ? 90 + rnd() * 120 : b.kind == Gull ? 25 + rnd() * 40 : 4 + rnd() * 9; b.spots = 0;
}
static void settle(Bird& b) { b.now = Do::Perch; b.t = WAYS[b.kind].stay * (0.5 + rnd()); b.look = 0.4; b.doing = LOOK; b.act = 1.5 + rnd() * 2; b.facing = b.yaw;
  b.v.set(0, 0, 0); b.stride = 0; b.bow = 0;
  // it turns across the branch, toes round it
  if (b.seg) { const V d = b.seg->ab; double across = atan2(-d.x, -d.z); if (cos(across - b.yaw) < 0) across += PI; b.facing = across; } }
static double towards(double a, double to, double most) { double d = fmod(to - a, TAU); if (d > PI) d -= TAU; if (d < -PI) d += TAU; return a + clamp(d, -most, most); }
static double ease(double a, double to, double most) { return a + clamp(to - a, -most, most); }

static void perched(Bird& b, double dt, const V& mk, double dm) {
  const Style& S = STYLE[b.kind]; const Ways& W = WAYS[b.kind]; const bool night = TOD.night > 0.6, songbird = b.kind == Robin || b.kind == Hummingbird;
  b.open = ease(b.open, b.doing == SUN ? 1 : FAULT == Fault::OpenWings ? 1 : 0, dt / (b.doing == SUN ? 1.2 : songbird ? 0.12 : 0.35)); b.power = b.doing == SUN ? 0 : b.power;
    b.ph += S.hz * b.power * dt * b.open;
  b.legs = ease(b.legs, 0, dt * 6); b.roll = ease(b.roll, 0, dt * 4); b.pitch = ease(b.pitch, standPitch(b), dt * 3.5); b.spread = ease(b.spread, 0, dt * 3);
  if (b.hop <= 0) b.yaw = towards(b.yaw, b.facing, dt * (songbird ? 14 : 5)); b.t -= dt;
  if (b.hop > 0) {   // both feet together, a flat little arc
    const double T = b.kind == Robin ? 0.17 : 0.26; b.hop += dt / T; const double k = std::min(1.0, b.hop - 1); if (b.seg) b.along = lerp(b.hopFrom.x, b.hopTo.x, k);
      else { b.feet = b.hopFrom.clone().lerp(b.hopTo, k);
      b.feet.y += 4 * k * (1 - k) * (b.kind == Robin ? 0.035 : 0.05); }
    if (k >= 1) { b.hop = 0; if (!b.seg) b.feet = b.hopTo; } }
  if (b.doing == WALK) {   // a wading step at a time: the standing foot stays where it is while the body passes over it
    const double L = CROWD[b.kind].foot.length(), rate = 2.7, reach = 0.27; b.stride += rate * dt; const double step = L * reach * rate * fabs(cos(b.stride)) * dt;
      V n = b.feet.clone().add({cos(b.yaw) * step, 0, -sin(b.yaw) * step});
    Water w; waterInfo(n.x, n.z, w); n.y = H(n.x, n.z); const double deep = w.y - n.y; if (b.kind == Egret ? deep > 0.005 && deep < 0.28 : deep < 0) b.feet = n;
      else { b.facing += 1.2 + rnd(); b.doing = LOOK; b.stride = 0; } }
  // the head: it snaps to a new direction and then holds perfectly still
  b.look -= dt; if (b.look <= 0) { b.look = (songbird ? 0.35 : 0.8) + rnd() * (songbird ? 1.1 : 2.8); const double far_ = b.kind == Egret ? 0.7 : 1.35;
    b.toYaw = (rnd() * 2 - 1) * far_; b.toPitch = rnd() * 0.45 - 0.22;
    if (dm < W.wary * 2.2) { b.toYaw = clamp(towards(0, atan2(-(mk.z - b.p.z), mk.x - b.p.x) - b.yaw, PI) - 0.9, -1.5, 1.5);
      }   /* side on: that is how a bird looks at what worries it */
    if (night) { b.toYaw = 0; b.toPitch = -0.35; b.look = 6; } }
  if (b.doing == PREEN) { b.toYaw = (sin(b.id) < 0 ? -1 : 1) * 1.65; b.toPitch = -0.75 + 0.10 * sin(gameTime * 19) * (sin(gameTime * 2.3 + b.id) > 0); }
  if (b.doing == STARE) { b.toPitch = -0.35; b.toYaw = 0; } if (b.doing == CALL) { b.toPitch = 0.30 + 0.14 * sin(gameTime * 14); b.toYaw = 0; }
  b.headYaw = ease(b.headYaw, b.toYaw, W.snap * dt); b.headPitch = ease(b.headPitch, b.toPitch, W.snap * dt);
  b.raise = ease(b.raise, 0, dt * 1.6);
  b.act -= dt; if (b.act <= 0 && !night && b.hop <= 0) { b.doing = LOOK; b.stride = 0; b.bow = 0; b.act = 1.2 + rnd() * 3; const double q = rnd();
    if (b.kind == Egret) { if (q < 0.45) { b.doing = WALK; b.act = 2 + rnd() * 5; b.facing = b.yaw + (rnd() - 0.5) * 1.2; } else if (q < 0.85) { b.doing = STARE; b.bow = -0.25;
      b.act = 4 + rnd() * 9; } else { b.doing = PREEN; b.act = 3; } }
    else if (b.kind == Vulture) { if (q < 0.45 && WX.rain < 0.05 && TOD.sunDir.y > 0.1) { b.doing = SUN; b.act = 12 + rnd() * 25; } else if (q < 0.7) { b.doing = PREEN;
      b.act = 4 + rnd() * 4; } else b.act = 6; }
    else if (b.kind == Gull && q < 0.35) { b.doing = WALK; b.act = 1 + rnd() * 3; b.facing = b.yaw + (rnd() - 0.5) * 2; }
    else if (q < 0.45 && b.kind != Hummingbird) {   // a hop: along the branch, or over the ground
      if (b.seg) { const double to = clamp(b.along + (rnd() - 0.5) * 0.5 / b.seg->len, 0.12, 0.92); if (!taken(b.seg, to, b.p, &b)) { b.hopFrom.x = b.along; b.hopTo.x = to;
        b.hop = 1; } }
      else { b.facing = b.yaw + (rnd() - 0.5) * 1.5; b.yaw = b.facing; b.hopFrom = b.feet; b.hopTo = b.feet.clone().add({cos(b.yaw) * 0.14, 0, -sin(b.yaw) * 0.14});
        b.hopTo.y = H(b.hopTo.x, b.hopTo.z); Water w;
        if (waterInfo(b.hopTo.x, b.hopTo.z, w).y < b.hopTo.y) b.hop = 1; b.act = rnd() < 0.6 ? 0.22 : 1.5 + rnd() * 2; } }
    else if (q < 0.65) { b.doing = PREEN; b.act = 1.5 + rnd() * 3; }
    else if (q < 0.80) { b.doing = CALL; b.act = 0.9; b.raise = 0.12; if (b.kind == Robin && dm < 25) AU.at(b.p, 0.35).birdAlarm(); }
    else if (b.kind == Robin) { b.raise = 0.35; b.open = 0.22; } }   // the quick flick of wings and tail
  b.p = bodyAt(b, feetOf(b));
  // leaving: frightened, or it has had enough, or the branch broke
  if (dm < W.wary && b.fear < 0) { b.fear = 0; if (dm < 6) { AU.flutter(clamp((b.p.x - mk.x) * 0.2, -0.8, 0.8)); AU.birdAlarm(); ev("birds_scatter"); }
    // one takes fright and the rest follow
    for (auto& o : BIRDS) if (&o != &b && o.group == b.group && o.now == Do::Perch && o.fear < 0 && o.p.distanceTo(b.p) < 10) o.fear = 0.08 + rnd() * 0.5; }
  if (b.fear >= 0) { b.fear -= dt; if (b.fear < 0) takeOff(b, &mk); }
  else if ((b.t < 0 && !night && WX.rain < 0.5) || (b.seg && b.seg->gone)) takeOff(b, nullptr);
}
static void flying(Bird& b, double dt, const V& mk, double dm) {
  const Style& S = STYLE[b.kind]; const Ways& W = WAYS[b.kind]; b.t -= dt; const bool land = b.now == Do::Land, hum = b.kind == Hummingbird; V to;
  if (land && b.seg && b.seg->gone) { b.now = Do::Fly; b.seg = nullptr; b.t = 3; }
  if (land) { b.bow = 0; to = bodyAt(b, feetOf(b)); } else if (b.kind == Vulture) {   // round and round in rising air, drifting with it
    const V& c = GROUPS[b.group].home; const double r = 26 + 9 * sway(b.id, 0.05), a = atan2(b.p.z - c.z, b.p.x - c.x) + 0.55;
      to = {c.x + cos(a) * r, H(c.x, c.z) + lerp(W.lo, W.hi, 0.5 + 0.3 * sway(b.id, 0.02)), c.z + sin(a) * r}; }
  else to = b.aim;
  V d = to.clone().sub(b.p); const double D = d.length(); if (D > 1e-6) d.multiplyScalar(1 / D);
  if (land && b.kind != Robin && !hum && D > 1.5) { d.y -= std::min(0.22, D * 0.02); d.normalize(); }   // big birds come in below the perch and swing up to it
  double want = W.cruise * (b.kind == Vulture ? 1 : 1 + 0.08 * sway(b.id, 0.4)); if (land) want = std::min(want, sqrt(2 * W.accel * 0.45 * D) + 0.7);
  else if (hum) want = std::min(want, 5 * D);   /* it stops dead in the air */
  const double hor = hypot(b.v.x, b.v.z), climb = d.y; V dv = d.clone().multiplyScalar(want).sub(b.v);
  if (!land) for (auto& o : BIRDS) if (&o != &b && o.group == b.group && o.now == Do::Fly) { const V q = b.p.clone().sub(o.p);
    const double e = q.length(), room = b.kind == Vulture ? 8 : 1.8;
    if (e < room && e > 1e-6) dv.addScaledVector(q, (room - e) / e * 2); }
  if (!land && dm < W.wary && b.kind != Vulture) dv.addScaledVector(b.p.clone().sub(mk).normalize(), 6);
  const double most = W.accel * dt; if (dv.length() > most) dv.multiplyScalar(most / dv.length()); b.v.add(dv);
  if (land && D < 0.9) b.v = d.clone().multiplyScalar(std::min(want, D / dt * 0.98));
  if (!land) { const double g = std::max(H(b.p.x, b.p.z), 0.0); if (b.p.y < g + (hum ? 0.8 : 1.5)) b.v.y += dt * 14; }
  b.p.addScaledVector(b.v, dt); const double sp = b.v.length();
  const double was = b.yaw; if (land && D < 0.5 && b.seg) {} else if (hor > 0.4) b.yaw = towards(b.yaw, atan2(-b.v.z, b.v.x), W.turn * 1.6 * dt);
    const double rate = (b.yaw - was) / dt;
  // vultures rock from side to side
  double bank = -atan(rate * hor / 9.81); if (b.kind == Vulture) bank += 0.10 * sway(b.id, 1.9); b.roll = ease(b.roll, clamp(bank, -1.0, 1.0), dt * 4);
  double tilt = S.cruise + atan2(b.v.y, std::max(hor, 1.0)) * 0.55 + 0.95 * sq(clamp(1 - sp / W.cruise, 0, 1)); if (hum) tilt = lerp(0.85, 0.15, clamp(hor / 6, 0, 1));
    if (land && D < 0.6) tilt = STYLE[b.kind].stand + 0.25;
  b.pitch = ease(b.pitch, clamp(tilt, -0.6, 1.15), dt * (hum || b.kind == Robin ? 9 : 4));
  // wings
  const bool soar = !land && climb < 0.15 && sp > W.cruise * 0.6 && sway(b.id, b.kind == Vulture ? 0.23 : 0.9) * 0.36 + 0.5 < W.glides;
    b.power = ease(b.power, soar ? 0 : 1, dt * 3.5); b.ph += S.hz * (FAULT == Fault::SlowBeat ? 0.4 : 1) * dt;
  // small birds bound: a burst of beats, then wings shut
  b.dip = 0; double open = 1; if (b.kind == Robin && !land && b.t < 100) { const double q = fmod(gameTime / 0.62 + b.id * 0.37, 1.0); if (q > 0.68) { open = 0; b.dip = 1; } }
  b.open = ease(b.open, open, dt / (b.kind == Robin ? 0.07 : 0.12)); if (b.dip > 0) b.v.y -= 5 * dt; const bool reach = land && D < std::max(0.5, sp * 0.45);
  b.legs = ease(b.legs, reach ? 0 : 1, dt * (reach ? 5 : 2.2));
    b.spread = ease(b.spread, land && D < 4 ? 1 : b.kind == Vulture ? 0.75 : fabs(b.roll) > 0.3 ? 0.6 : 0.25, dt * 5); b.raise = ease(b.raise, 0, dt * 2);
  b.toYaw = clamp(rate * 0.12, -0.5, 0.5); b.toPitch = clamp(-b.pitch * (b.kind == Egret ? 0.4 : 0.85), -0.9, 0.6); b.headYaw = ease(b.headYaw, b.toYaw, dt * 5);
    b.headPitch = ease(b.headPitch, b.toPitch, dt * 8);
  if (land) { if (D < 0.05 + sp * dt * 0.6) settle(b); else if (b.t < -14) { b.now = Do::Fly; b.seg = nullptr; b.t = 4; waypoint(b); } return; }
  // (two that hold each other off would otherwise hang there for good)
  if (b.t < 0) { b.t = 3 + rnd() * 3; if (findPerch(b, ++b.spots > 3)) { b.now = Do::Land; b.t = 0; return; } if (hum) waypoint(b); }
  if (D < (hum ? 0.12 : 4)) { if (hum) { if (b.look > 0) b.look -= dt; else { b.look = 0.6 + rnd() * 1.6; const double far_ = rnd() < 0.7 ? 0.7 : 6;
    b.aim.add({(rnd() - 0.5) * far_, (rnd() - 0.5) * far_ * 0.5, (rnd() - 0.5) * far_});
        if (b.aim.distanceTo(GROUPS[b.group].home) > 30) waypoint(b); b.aim.y = std::max(b.aim.y, H(b.aim.x, b.aim.z) + 1); } } else waypoint(b); }
}
static void newHome(Group& g, int id, const V& mk) {   // for a group that is far away: a fitting place out of plain sight
  const double a = rnd() * TAU, d = g.kind == Gull || g.kind == Vulture ? 60 + rnd() * 90 : g.kind == Hummingbird ? 26 + rnd() * 20 : 55 + rnd() * 40, x = mk.x + cos(a) * d,
    z = mk.z + sin(a) * d; if (roomFor(g.kind, x, z) < 0.45) return; g.home = {x, H(x, z), z}; g.here = true;
  for (auto& b : BIRDS) if (b.group == id && b.p.distanceTo(mk) > 60) b.now = Do::Away;
}
static void appear(Bird& b, const V& mk) {   // it is simply there, sitting; or, if its kind has no perch here, it comes flying in from far off
  if (findPerch(b, true)) { const V f = feetOf(b); if (f.distanceTo(mk) < (b.kind == Hummingbird ? 20 : 32)) return; b.yaw = rnd() * TAU; settle(b); b.yaw = b.facing;
    b.bow = 0; b.pitch = STYLE[b.kind].stand; b.open = b.legs = b.roll = 0; b.p = bodyAt(b, f); b.t *= rnd(); return; }
  if (b.kind == Hummingbird) {   // it lives on the wing; at this distance it is too small to be seen arriving
    const V& c = GROUPS[b.group].home; if (hypot(c.x - mk.x, c.z - mk.z) < 24) return; b.p = {c.x, std::max(0.0, H(c.x, c.z)) + 2.5, c.z}; b.now = Do::Fly; b.open = b.legs = 1;
      b.t = 6; b.v = V{}; waypoint(b); return; }
  if (b.kind != Vulture && b.kind != Gull) return; const double a = rnd() * TAU; b.p = {mk.x + cos(a) * 170, 0, mk.z + sin(a) * 170};
    b.p.y = std::max(0.0, H(b.p.x, b.p.z)) + WAYS[b.kind].hi; b.now = Do::Fly; b.open = b.legs = 1; b.t = 40;
  waypoint(b); b.v = b.aim.clone().sub(b.p).normalize().multiplyScalar(WAYS[b.kind].cruise); b.yaw = atan2(-b.v.z, b.v.x);
}
void updateBirds(double dt, const V& mk) {
  freshAt = -1;
  for (size_t i = 0; i < GROUPS.size(); i++) { Group& g = GROUPS[i]; g.wait -= dt; if (g.wait > 0) continue; g.wait = 0.8;
    const double far_ = g.kind == Vulture || g.kind == Gull ? 220 : g.kind == Hummingbird ? 75 : 130;
    if (g.here && hypot(g.home.x - mk.x, g.home.z - mk.z) > far_) g.here = false; for (int k = 0; k < 6 && !g.here; k++) newHome(g, (int)i, mk);
        /* on an island most places tried are sea */
    if (g.here) { for (auto& b : BIRDS) if (b.group == (int)i && b.now == Do::Away) { appear(b, mk); break; } }
    else for (auto& b : BIRDS) if (b.group == (int)i && b.p.distanceTo(mk) > far_ * 1.6) { b.now = Do::Away; b.seg = nullptr; } }
  for (auto& b : BIRDS) { if (b.now == Do::Away) continue; const double dm = b.p.distanceTo(mk); if (b.now == Do::Perch) perched(b, dt, mk, dm); else flying(b, dt, mk, dm); }
}
static Pose poseOf(const Bird& b, double ahead) {
  const Style& S = STYLE[b.kind]; Pose o; const bool sit = b.now == Do::Perch; o.q = bodyTurn(b.yaw, b.pitch, b.roll);
    o.p = sit ? bodyAt(b, feetOf(b)) : b.p.clone().addScaledVector(b.v, ahead);
  beat(S, b.ph + (sit ? 0 : S.hz * ahead), b.power, o); if (b.doing == SUN && sit) { o.flap = 0.12; o.fold = 0.05; o.bend = -S.bend * 0.3; } const double k = smooth(0, 1, b.open);
  o.flap = lerp(WING_SHUT, o.flap, k); o.fold = lerp(1, o.fold, k); o.bend *= k; o.twist = sit && b.doing == WALK ? 0.27 * sin(b.stride) : o.twist * k; o.legs = b.legs;
    o.yaw = b.headYaw;
  o.pitch = b.headPitch - (sit ? standPitch(b) : 0) ; o.spread = b.spread; o.raise = b.raise; return o;
}
static void buildBirds() {
  for (int k = 0; k < BIRD_KINDS; k++) { Crowd& c = CROWD[k]; c.foot = birdModel((BirdKind)k, false).foot;
    const double tile = k == Hummingbird ? 150 : k == Robin ? 90 : k == Macaw || k == Toucan ? 26 : 18;
    Mat* soft = mat({1, 1, 1}, 0.78)->carve(Relief::Fur, tile, (k == Egret || k == Gull ? 0.003 : 0.007) / tile); Mat* hard = mat({1, 1, 1}, 0.28);
      for (Mat* m : {soft, hard}) { m->vcol = true; m->anim = 5; }
    c.near_ = new InstSet(CROWD_MAX); c.away = new InstSet(CROWD_MAX); Geo* g[4] = {new Geo, new Geo, new Geo, new Geo};
    for (bool fine : {true, false}) { CloseUp& u = fine ? c.close : c.plain; u.to = {g[fine ? 0 : 2], g[fine ? 1 : 3]};
      u.make = [k, fine] { BirdModel q = birdModel((BirdKind)k, fine); std::vector<Geo> v; v.push_back(std::move(q.soft)); v.push_back(std::move(q.hard)); return v; }; }
    for (int i = 0; i < 4; i++) { Node* n = c.n[i] = scene.add(new Node(g[i], i % 2 ? hard : soft, true, i < 2)); n->inst = i < 2 ? c.near_ : c.away; n->inst->dynamic = true;
      n->visible = false; } }
  // These calls of R() are part of the island's seed: their number and order may not change, even where a result is no longer used.
  struct Flock { int n; double lo, hi; int kind, live; }; static const Flock F[] = {{18, 14, 30, Macaw, 10}, {14, 12, 26, Toucan, 6}, {8, 6, 16, Egret, 5}, {10, 10, 24, Gull, 7}};
  auto add = [](int kind, const V& home, const V& p, double id) { Bird b; b.kind = kind; b.group = (int)GROUPS.size() - 1; b.p = p; b.id = id; b.ph = id; BIRDS.push_back(b);
    (void)home; };
  for (auto& T : F) { V c; if (T.kind == Gull) c.set(IC.x + 200, 0, IC.z + 120); else if (T.kind == Egret) c.set(LAKE.x, 0, LAKE.z); else { const double a = R();
    const double b = R(); c.set(10 + (a - 0.5) * 60, 0, -6 + (b - 0.5) * 60); }
    GROUPS.push_back({T.kind, c});
    for (int i = 0; i < T.n; i++) { double x = R(); const double y = R(); double z = R(); const V p = c.clone().add({(x - 0.5) * 20, T.lo + y * (T.hi - T.lo), (z - 0.5) * 20});
      x = R(); z = R(); const double t = R() * 20; R();
      if (i < T.live) add(T.kind, c, p, t); } }
  Dice D(4177); for (auto [kind, n] : {std::pair<int, int>{Vulture, 3}, {Robin, 3}, {Robin, 3}, {Hummingbird, 3}}) { GROUPS.push_back({kind, V{}, 0, false});
    for (int i = 0; i < n; i++) add(kind, V{}, V{}, D() * 20); }
}
static void drawBirds(const V& cam) {
  for (auto& c : CROWD) c.k0 = c.k1 = 0;
  // birds are worked out every other frame, but drawn in between as well
  const double t = gameTime; if (freshAt < 0) freshAt = t; const double ahead = clamp(t - freshAt, 0, 0.034);
  for (auto& b : BIRDS) { if (b.now == Do::Away) continue; const double d = b.p.distanceTo(cam);
    if (d > 320 || (b.kind == Hummingbird && d > 70) || (b.kind == Robin && d > 110)) continue;
    const double reach = (b.kind == Hummingbird ? 5 : b.kind == Robin ? 8 : 12) * CloseUp::reach; Crowd& c = CROWD[b.kind]; c.plain.want(); if (d < reach * 1.25) c.close.want();
    b.fine = c.close.made && d < (b.fine ? reach * 1.15 : reach); show(c, poseOf(b, ahead), b.fine); }
  for (auto& s : SHOWN) if (s.k < BIRD_KINDS) { Pose o; const Style& S = STYLE[s.k]; if (s.pose == 0) o = standing(s.k, s.p, s.yaw);
    else { beat(S, s.ph, s.pose == 1 ? 1 : 0, o); o.q = bodyTurn(s.yaw, S.cruise, 0);
      o.p = s.p; o.spread = 0.6; o.pitch = -S.cruise; } const bool f = s.p.distanceTo(cam) < 14 && s.ph < 90; CROWD[s.k].plain.want(); if (f) CROWD[s.k].close.want();
        show(CROWD[s.k], o, f && CROWD[s.k].close.made); }
  for (auto& c : CROWD) { c.close.tend(); c.plain.tend(); }
  for (auto& c : CROWD) for (int i = 0; i < 4; i++) { const int n = i < 2 ? c.k0 : c.k1; c.n[i]->visible = n > 0 && c.n[i]->geo->count > 0;
    if (i % 2 == 0) { c.n[i]->inst->count = n; c.n[i]->inst->dirty = n > 0; } }
}
std::string birdJson(int k) {   // for the lab: every living bird of a kind
  std::string s = "["; for (auto& b : BIRDS) if ((k < 0 || b.kind == k) && b.now != Do::Away) { const Pose o = poseOf(b, 0); const V f = b.now == Do::Perch ? feetOf(b) : V{};
    V t = CROWD[b.kind].foot; t.applyQuaternion(o.q).add(o.p); V n; double gap = 0;
    if (b.now == Do::Perch) { if (b.seg) gap = skinGap(b.seg, t, b.bark); else gap = t.y - H(t.x, t.z); }
    char q[420]; snprintf(q, sizeof q, "%s{\"id\":%d,\"kind\":%d,\"name\":\"%s\",\"now\":\"%s\",\"x\":%.3f,\"y\":%.3f,\"z\":%.3f,\"yaw\":%.3f,\"speed\":%.3f,"
      "\"flap\":%.4f,\"fold\":%.4f,\"ph\":%.4f,\"head\":%.4f,\"gap\":%.4f,\"hop\":%s,"
      "\"branch\":%s,\"doing\":%d,\"fx\":%.3f,\"fy\":%.3f,\"fz\":%.3f,\"tris\":[%d,%d]}", s.size() > 1 ? "," : "", (int)(&b - &BIRDS[0]), b.kind, STYLE[b.kind].name,
        b.now == Do::Perch ? "perch" : b.now == Do::Land ? "land" : "fly", o.p.x, o.p.y, o.p.z, b.yaw,
      b.v.length(), o.flap, o.fold, b.ph, o.yaw, gap, b.hop > 0 ? "true" : "false", b.seg ? "true" : "false", b.doing, f.x, f.y, f.z,
      (int)(CROWD[b.kind].n[0]->geo->count + CROWD[b.kind].n[1]->geo->count) / 3, (int)(CROWD[b.kind].n[2]->geo->count + CROWD[b.kind].n[3]->geo->count) / 3); s += q; }
  return s + "]";
}

// ================================================================= fireflies
static PointSet flySet; static std::vector<std::pair<V, double>> FL;
void updateFlies(double t, const V& cam, double night) {
  drawBirds(cam);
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
