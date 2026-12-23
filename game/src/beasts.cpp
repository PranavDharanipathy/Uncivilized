#include "beasts.h"
#include "audio.h"
#include "land.h"

const BeastKind KINDS[] = {
  // name            mass  size  walk stalk run  stam climb swim sight night loud  weapon       bite  way
  {"jaguar",         85,   0.72, 1.3, 2.0, 10.5, 7,  1.7,  1.7,  36,  0.7,  0.5,  Hurt::Bite,  0.85, BeastKind::Cat},
  {"eagle",          6.5,  0.35, 8,   9,   21,   20, 0,    0,    60,  0,    0.2,  Hurt::Claw,  0.65, BeastKind::Raptor},
  {"croc",           180,  0.4,  0.3, 2.4, 7.5,  3,  0,    2.4,  28,  0.5,  0.4,  Hurt::Bite,  1.1,  BeastKind::Lurker},
  {"panther",        60,   0.66, 1.4, 1.9, 11.5, 6,  2.1,  0.7,  40,  1,    0.35, Hurt::Bite,  0.75, BeastKind::Cat},
  {"clouded leopard", 20,  0.48, 1.2, 1.1, 17,   4,  2.8,  0.6,  75,  0.4,  0.06, Hurt::Claw,  0.6,  BeastKind::Cat},
  {"hawk",           1.4,  0.2,  8,   9,   24,   20, 0,    0,    55,  0,    0.1,  Hurt::Claw,  0.22, BeastKind::Raptor},
  {"vulture",        9,    0.5,  7,   7,   9,    60, 0,    0,    300, 0,    0.3,  Hurt::Peck,  0.45, BeastKind::Scavenger},
  {"shark",          190,  0.5,  1.2, 3.2, 8.5,  9,  0,    3.2,  14,  0,    0,    Hurt::Bite,  1.2,  BeastKind::Shark},
  {"deer",           70,   0.95, 0.9, 2,   13,   30, 0,    1.2,  34,  0,    1,    Hurt::Crush, 0.1,  BeastKind::Grazer},
  {"capybara",       50,   0.55, 0.7, 1.5, 8.5,  12, 0,    1.8,  20,  0,    0.8,  Hurt::Crush, 0.1,  BeastKind::Grazer}};
const char* beastName(Beast b) { return KINDS[(int)b].name; }
std::vector<Creature> PRED; static int nextId = 0; static double lowTime = 0; static const V up{0, 1, 0};

// ================================================================= coming and going
Creature* addBeast(Beast k, const V& at) {
  Creature c; c.kind = k; c.p = c.home = c.target = c.lastSeen = at; c.vit.mass = KINDS[(int)k].mass; c.id = ++nextId; c.body = newBody(k); c.yaw = rnd() * TAU;
    c.ang = rnd() * TAU; c.voice = 4 + rnd() * 14; c.t = rnd() * 6;
  const auto way = KINDS[(int)k].way; c.state = way == BeastKind::Raptor || way == BeastKind::Scavenger ? Mood::Circle : way == BeastKind::Lurker ? Mood::Lurk : Mood::Roam;
    PRED.push_back(c); return &PRED.back();
}
static void retire(size_t i) { freeBody(PRED[i].body); PRED.erase(PRED.begin() + i); for (auto& c : PRED) c.prey = -1; }
void clearBeasts() { while (!PRED.empty()) retire(PRED.size() - 1); lowTime = 0; }
static bool dryGround(double x, double z) { const double h = H(x, z); return h > 2 && waterInfo(x, z).y < h - 0.3; }
static bool place(double r0, double r1, V& out) {
  for (int k = 0; k < 40; k++) { const double a = rnd() * TAU, r = r0 + rnd() * (r1 - r0), x = P.x.x + cos(a) * r, z = P.x.z + sin(a) * r; V n;
    if (dryGround(x, z) && Hn(x, z, n).y > 0.78) { out = {x, H(x, z), z}; return true; } } return false;
}
static bool onMainland() { return rectDist(P.x.x, P.x.z, {GRID.x0, GRID.x0 + GRID.size, GRID.z0, GRID.z0 + GRID.size}) > 0; }
void makeBeasts() {
  clearBeasts(); if (onMainland()) return; V p{P.x.x + 85, H(P.x.x + 85, P.x.z), P.x.z}; place(82, 88, p); addBeast(Beast::Jaguar, p);
    addBeast(Beast::Eagle, P.x.clone().add({40, 45, 0})); addBeast(Beast::Croc, {LAKE.x + 12, LAKE.y - 0.05, LAKE.z - 8});
}
static int count(Beast k) { int n = 0; for (auto& c : PRED) n += c.kind == k && c.alive(); return n; }
static void populate(double dt) {   // who lives here follows from the country, the hour and the state you are in
  static double due = 0; if ((due -= dt) > 0) return; due = 1.5; V at; const bool main_ = onMainland();
  for (size_t i = PRED.size(); i--;) { auto& c = PRED[i]; const double d = c.p.distanceTo(P.x); const bool isle = !main_ && i < 3 && d < 600;
    if ((d > 230 && !isle) || c.dead > 90) retire(i); }
  if (main_) {
    const Clime c = climeAt(P.x.x, P.x.z); auto w = [&](Bio b) { return c.w[(int)b]; }; auto want = [&](Beast k, double n, double r0 = 60, double r1 = 130) {
      const int have = count(k), goal = (int)floor(n + 0.45); if (have < goal && rnd() < 0.5 && place(r0, r1, at)) addBeast(k, at); };
    want(Beast::Jaguar, w(Bio::Rainforest) * 1.1 + w(Bio::Monsoon) * 0.5); want(Beast::Leopard,
      w(Bio::CloudForest) * 0.9 + w(Bio::Taiga) * 1.3 + w(Bio::Alpine) * 1.4 + w(Bio::Temperate) * snowCover(c), 55, 90);
      want(Beast::Deer, w(Bio::Savanna) * 3 + w(Bio::Temperate) * 2 + w(Bio::Monsoon) * 2 + w(Bio::Taiga), 35, 110);
    want(Beast::Capybara, w(Bio::Rainforest) * 1.6 + w(Bio::Monsoon) * 0.6, 30, 100); if (TOD.night < 0.5) {
      if (count(Beast::Eagle) < (w(Bio::Rainforest) > 0.45 ? 1 : 0)) addBeast(Beast::Eagle, P.x.clone().add({50, 60, 0}));
      if (count(Beast::Hawk) < (w(Bio::Rainforest) < 0.5 ? 1 : 0)) addBeast(Beast::Hawk, P.x.clone().add({-60, 55, 20})); }
    if (count(Beast::Panther) < 1 && w(Bio::Alpine) + w(Bio::Taiga) < 0.5) for (auto& q : CAVES) { const double d = q.mouth.distanceTo(P.x); if (d > 35 && d < 170) {
      Creature* b = addBeast(Beast::Panther, q.nodes[std::min<size_t>(3, q.nodes.size() - 1)].p); b->p.y = floorAt(b->p); b->home = b->p; b->ang = (double)q.id; break; } }
    if (c.mean > 17 && count(Beast::Croc) < 1) for (int k = 0; k < 12; k++) { const double a = rnd() * TAU, r = 25 + rnd() * 70, x = P.x.x + cos(a) * r, z = P.x.z + sin(a) * r;
      const Water q = waterInfo(x, z); if ((q.kind == K::Lake || q.kind == K::River) && q.y - H(x, z) > 1.2) { addBeast(Beast::Croc, {x, q.y - 0.1, z}); break; } }
  }
  const Water here = waterInfo(P.x.x, P.x.z); if (here.kind == K::Ocean && here.y - H(P.x.x, P.x.z) > 1.4 && count(Beast::Shark) < 1) for (int k = 0; k < 16; k++) {
    const double a = rnd() * TAU, x = P.x.x + cos(a) * 70, z = P.x.z + sin(a) * 70; if (H(x, z) < -5) { addBeast(Beast::Shark, {x, -2.5, z}); break; } }
  lowTime = SV.on && SV.alive && (SV.health < 32 || P.stam < 0.16) ? lowTime + 1.5 : std::max(0.0, lowTime - 1); if (lowTime > 4 && TOD.night < 0.6 && count(Beast::Vulture) < 3) {
    const double a = rnd() * TAU; addBeast(Beast::Vulture, P.x.clone().add({cos(a) * 90, 60, sin(a) * 90})); if (count(Beast::Vulture) == 1) { ev("vultures", "gather");
    toastMaybe("Vultures are gathering", "They can tell you are weak"); } }
}

// ================================================================= being hurt, and hurting
void harmBeast(Creature& c, Part p, Hurt kind, double force) {
  if (!c.alive()) return; c.health -= giveWound(c.vit, p, kind, force); ev("beast_hurt", c.K_().name, hurtName(kind), force); AU.beast(c.kind, Cry::Pain, c.p);
    if (c.health > 0) return; c.health = 0; c.dead = 0.01; c.on = nullptr; ev("beast_dead", c.K_().name, hurtName(kind));
}
static Part partHit(const Creature& c) {   // what it reaches first: a limb stretched toward it, or the body
  V r; double best = 1e9; int hit = -1; for (int i = 0; i < 4; i++) { if (P.lost[i]) continue; const double d = LIMBS[i].vis.distanceTo(c.p) * (0.8 + 0.4 * rnd()); if (d < best) {
    best = d; hit = i; } } toWorld({0, 0.1, 0}, r); return r.distanceTo(c.p) < best * 1.15 || hit < 0 ? (rnd() < 0.12 ? Part::Head : Part::Torso) : (Part)(hit + 2);
}
static void strike(Creature& c, double push, double lift, const char* who) {
  const BeastKind& k = c.K_(); V a = P.x.clone().sub(c.p); a.y = 0; if (a.lengthSq() > 1e-6) a.normalize(); wound(k.weapon, k.bite * (0.8 + 0.4 * rnd()), partHit(c), who);
    P.v.addScaledVector(a, push).add({0, lift, 0}); ev("attack", k.name); AU.beast(c.kind, Cry::Attack, c.p);
}
static bool playerFair() { return SV.alive && SV.health > 0 && game.state == "play"; }

// ================================================================= senses
static double noticed(const Creature& c, double dt) {   // how fast it becomes sure of you, per second: sight, sound and scent on the wind
  const BeastKind& k = c.K_(); V to = P.x.clone().sub(c.p); const double d = std::max(0.5, to.length()), speed = P.v.length(); to.divideScalar(d);
    const V face{cos(c.yaw), 0, -sin(c.yaw)}; const double view = 0.35 + 0.65 * smooth(-0.2, 0.6, face.dot(to));
  const double dark = lerp(1, 0.45 + 0.5 * k.night, TOD.night), cover = (1 - 0.94 * P.hidden) * (1 - 0.3 * P.low), still = 0.4 + 0.6 * smooth(0.1, 2.5, speed), snow = matAt(P.x.x,
    P.x.z) == K::Snow ? 1.25 : 1; V w = windAt(c.p); const double scent = std::max(0.0, -w.dot(to)) * 0.05 * smooth(60, 10, d);
  return clamp((smooth(k.sight, k.sight * 0.35, d) * view * dark * cover * still * snow * 1.4 + smooth(12, 2,
    d) * speed * 0.12 * (1 - 0.6 * P.hidden) * (1 - 0.5 * P.low) + scent * (1 - 0.5 * P.hidden)) * (0.5 + 0.5 * k.night * TOD.night + 0.5 * (1 - k.night)), 0, 3) * dt;
}
double threatNear(const V& p, double r) { double t = 0; for (auto& c : PRED) if (c.alive() && c.K_().bite > 0.3 && c.K_().way != BeastKind::Scavenger) {
  const double d = c.p.distanceTo(p); if (d < r) t = std::max(t,
  (1 - d / r) * (c.state == Mood::Roam || c.state == Mood::Circle || c.state == Mood::Lurk || c.state == Mood::Rest ? 0.3 : 1)); } return t; }

// ================================================================= moving on the ground and in water
static void fall(Creature& c, double dt) {
  c.v.y -= G * dt; c.v.addScaledVector(windAt(c.p).sub(c.v), dt * 0.02); c.p.addScaledVector(c.v, dt); const double g = floorAt(c.p.clone().add({0, 0.4, 0})); Water w;
    waterAt(c.p, w); if (c.p.y > std::max(g, w.y - 0.2)) return;
  // cats land on their feet, and the feet take it
  const double hit = -c.v.y; c.airborne = false; c.p.y = std::max(g, w.y - 0.2); c.v.y = 0; if (w.y > g + 0.8) { splash(c.p, std::min(8.0, hit)); return; }
    AU.at(c.p).thud(std::min(12.0, hit * c.K_().mass * 0.02)); const double harm = FAULT == Fault::NoFallHarm ? 0 : fallHarm(hit, c.K_().mass); if (harm <= 0) return;
  ev("beast_fell", c.K_().name, "", hit); harmBeast(c, rnd() < 0.5 ? Part::ForeL : Part::ForeR, Hurt::Fall, harm);
    if (c.alive()) harmBeast(c, rnd() < 0.5 ? Part::HindL : Part::HindR, Hurt::Fall, harm * 0.6); c.state = Mood::Flee; c.t = 6; c.cool = 18;
}
static void walk(Creature& c, const V& target, double speed, double rate, double dt) {
  const BeastKind& k = c.K_(); V d = target.clone().sub(c.p); d.y = 0; const double far_ = d.length(); if (far_ > 1e-3) d.divideScalar(far_); V n; Hn(c.p.x, c.p.z, n);
    const double climb = -(n.x * d.x + n.z * d.z) / std::max(0.2, n.y), snow = matAt(c.p.x, c.p.z) == K::Snow && k.mass > 25 ? 0.8 : 1;
  speed *= c.vit.legs(false) * clamp(1 - 0.8 * std::max(0.0, climb), 0.3, 1) * snow; Water w; waterAt(c.p, w); const double deep = w.y - H(c.p.x, c.p.z);
    c.swimming = deep > k.size * 0.9; if (c.swimming) speed = std::min(speed, k.swim);
  // go round rocks and trunks
  static std::vector<Boulder*> bl; V ahead = c.p.clone().addScaledVector(d, 1.5 + speed * 0.35), q; boulderNear(ahead, k.size + 0.3, bl); for (Boulder* b : bl) {
    V o = c.p.clone().sub(b->c); o.y = 0; const double l = std::max(0.3, o.length()); d.addScaledVector(o, 0.9 / l); }
  for (Seg* s : query(ahead, 1)) { if (!s->vert || s->kind == K::Vine || s->r < 0.1) continue; segPt(s, segT(ahead, s), q); V o = ahead.clone().sub(q); o.y = 0;
    const double l = std::max(0.05, o.length()); if (l < s->r + 0.7) { V t{-d.z, 0, d.x}; d.addScaledVector(t, t.dot(o) >= 0 ? 1.1 : -1.1); } }
  if (d.lengthSq() > 1e-6) d.normalize(); c.v.lerp(d.multiplyScalar(far_ < 0.3 ? 0 : speed), std::min(1.0, dt * rate));
}
static void glideOnGround(Creature& c, double dt) {
  const BeastKind& k = c.K_(); V was = c.p; c.p.addScaledVector(c.v, dt); V q; for (Seg* s : query(c.p, 0.6)) { if (!s->vert || s->kind == K::Vine) continue;
    segPt(s, segT(c.p.clone().add({0, k.size * 0.6, 0}), s), q); V o = c.p.clone().sub(q); o.y = 0; const double l = o.length(), m = s->r + 0.2 * k.size + 0.08;
    if (l < m && l > 1e-4) c.p.addScaledVector(o, (m - l) / l); }
  // it will not go in
  Water w; waterAt(c.p, w); const double g = floorAt(c.p.clone().add({0, k.size, 0})), deep = w.y - g; if (deep > k.size && k.swim < 1 && !c.swimming) { c.p = was;
    c.v.multiplyScalar(-0.3); return; }
  V n; Hn(c.p.x, c.p.z, n); if (n.y < 0.62 && H(c.p.x, c.p.z) > was.y + 0.02) { c.p = was; c.v.multiplyScalar(-0.2); return; }
    const double floor_ = deep > k.size * 0.9 ? w.y - k.size * 0.75 : g; if (c.p.y - floor_ > 0.9) { c.airborne = true; return; }
    c.p.y += (floor_ - c.p.y) * std::min(1.0, dt * 14);
  const double sp = hypot(c.v.x, c.v.z); if (sp > 0.15) { const double want = atan2(-c.v.z, c.v.x); double dy = fmod(want - c.yaw + PI * 3, TAU) - PI;
    c.yaw += dy * std::min(1.0, dt * 9); } V f{cos(c.yaw), 0, -sin(c.yaw)}; c.pitch += (atan2(H(c.p.x + f.x * 0.5, c.p.z + f.z * 0.5) - H(c.p.x - f.x * 0.5, c.p.z - f.z * 0.5),
    1.0) * (c.swimming ? 0 : 1) - c.pitch) * std::min(1.0, dt * 8);
  const double gait = k.size * (sp > k.walk * 2.5 ? 3.4 : 1.5); c.ph += dt * sp / gait * TAU; c.stride += dt * sp; if (c.stride > gait * 0.5 && sp > 0.2) {   // a footfall
    c.stride = 0; c.foot ^= 1; const V side{f.z, 0, -f.x}, at = c.p.clone().addScaledVector(side, (c.foot ? 1 : -1) * k.size * 0.17);
      const K m = c.swimming ? K::Water : matAt(at.x, at.z); if (m == K::Snow || m == K::Mud || m == K::Sand) markPrint(at, c.yaw, k.size * 0.11, k.way == BeastKind::Cat ? 0 : 1);
      AU.at(at, k.loud * (0.6 + sp * 0.12)).step(m, sp, 0); }
}

// ================================================================= climbing after you
static Seg* heldBy(double& t) {   // what the monkey is on, following a vine to the limb it hangs from
  for (auto& g : P.grips) if (g && g->seg) { Seg* s = g->seg; if (s->kind == K::Vine) { if (!s->host) continue; t = s->hostT; return s->host; } t = g->t; return s; }
    if (P.grounded && GP.seg) { t = GP.t; return GP.seg; } return nullptr;
}
static double trunkHeight(const Timber& T, const Seg* s, double t) { return lerp(s->a.y, s->b.y, t) - T.rest[0].y; }
static void letGo(Creature& c, const char* why) { c.on = nullptr; c.airborne = true; c.v.x += (rnd() - 0.5); c.v.z += (rnd() - 0.5); ev("beast_slip", c.K_().name, why); }
static void climbTree(Creature& c, double dt) {
  const BeastKind& k = c.K_(); Seg* s = c.on; if (s->gone || s->timber < 0) { letGo(c, "broke"); return; } const Timber& T = *TIMBERS[s->timber]; double pt = 0;
    Seg* goal = heldBy(pt); const bool same = goal && goal->timber == s->timber && c.state == Mood::Charge; std::vector<int> path; if (same) for (int i = goal->bough; i >= 0;
    i = T.boughs[i].parent) path.insert(path.begin(), i);
  const double grip = c.vit.use[2] * 0.5 + c.vit.use[3] * 0.5, speed = k.climb * grip * (1 - 0.35 * WX.soaked) / s->len; double want = c.at; Seg* next = nullptr; double nextAt = 0;
  if (s->bough < 0) {   // on the trunk
    const double here = trunkHeight(T, s, c.at); double aim = !same ? -1 : path.empty() ? trunkHeight(T, goal, pt) - 0.5 : T.boughs[path[0]].at * T.h;
      if (same && !path.empty() && fabs(here - aim) < 0.2) { const Bough& b = T.boughs[path[0]]; if (!b.gone && strainAt(b.links[0].s, 0.5, k.mass * G * 1.5) < 0.9) {
      next = b.links[0].s; nextAt = 0.03; } } want = c.at + (aim > here ? 1 : -1) * 2;
    if (!same && here < 0.8) { c.on = nullptr; c.p.y = H(c.p.x, c.p.z); c.state = Mood::Roam; c.cool = 12; c.t = 4; return; } if (c.at > 0.995 && s->next && want > c.at) {
      next = s->next; nextAt = 0.01; } else if (c.at < 0.005 && s->prev && want < c.at) { next = s->prev; nextAt = 0.99; }
  } else {
    // out along a limb, which is a chain of lengths: at is where on the whole limb it is, and to is where it wants to be
    const Bough& me = T.boughs[s->bough]; if (me.gone || s->link >= (int)me.links.size()) { letGo(c, "broke"); return; } const Link& l = me.links[s->link];
    const double at = lerp(l.u0, l.u1, c.at); double to = 0; size_t i = 0; while (i < path.size() && path[i] != s->bough) i++;
    if (!same || i >= path.size()) { to = -1;
      if (!s->link && c.at < 0.02) { if (me.parent >= 0 && !T.boughs[me.parent].gone && me.hostLink < (int)T.boughs[me.parent].links.size()) {
      next = T.boughs[me.parent].links[me.hostLink].s; nextAt = me.hostT; } else for (Seg* q : T.trunk) if (trunkHeight(T, q, 1) >= me.at * T.h || !q->next) { next = q;
      nextAt = clamp((me.at * T.h - trunkHeight(T, q, 0)) / (q->b.y - q->a.y), 0, 1); break; } } }
    else if (i + 1 < path.size()) { const Bough& b = T.boughs[path[i + 1]]; to = b.at; if (fabs(at - to) < 0.06 && !b.gone && strainAt(b.links[0].s, 0.4, k.mass * G * 1.5) < 0.9) {
      next = b.links[0].s; nextAt = 0.03; } } else if (goal->link < (int)me.links.size()) to = lerp(me.links[goal->link].u0, me.links[goal->link].u1, pt);
    want = clamp((to - l.u0) / std::max(1e-6, l.u1 - l.u0), 0, 1);
    if (!next && to > l.u1 && c.at > 0.995 && s->link + 1 < (int)me.links.size()) { next = me.links[s->link + 1].s; nextAt = 0.01; }
      else if (!next && to < l.u0 && c.at < 0.005 && s->link > 0) { next = me.links[s->link - 1].s; nextAt = 0.99; }
    if (strainAt(s, std::max(c.at, std::min(1.0, c.at + 0.15)), k.mass * G * 1.5) > 0.95 && want > c.at) want = c.at;   // it can feel that the branch will not hold it
  }
  if (next) { c.on = s = next; c.at = nextAt; } else { const double step = clamp(want - c.at, -speed * dt, speed * dt); c.at = clamp(c.at + step, 0, 1);
    c.ph += fabs(step) * s->len * 7; }
  V a, ax = s->ab.clone().normalize(), to = P.x.clone(); segPt(s, c.at, a); V out = s->vert ? to.sub(a) : up.clone(); out.addScaledVector(ax, -out.dot(ax));
    if (out.lengthSq() < 1e-4) out = {1, 0, 0}; out.normalize(); const V spot = a.clone().addScaledVector(out, s->r + k.size * (s->vert ? 0.3 : 0.05));
    c.p.lerp(spot, std::min(1.0, dt * 9)); c.v = V{}; if (s->vert) { c.yaw = atan2(out.z, -out.x); c.pitch = 1.35; } else { const bool fwd = want >= c.at;
    c.yaw = atan2(-ax.z * (fwd ? 1 : -1), ax.x * (fwd ? 1 : -1)); c.pitch = asin(ax.y) * (fwd ? 1 : -1); }
  loadSeg(s, c.at, {0, -k.mass * G, 0}, k.mass); if (rnd() < dt * WX.soaked * (s->vert ? 0.10 : 0.06) * (1.4 - grip)) { letGo(c, "wet"); return; }
    if (rnd() < dt * 0.6) AU.at(c.p, 0.8).creak(0.05, 80, 0.4);
  if (c.p.distanceTo(P.x) < 1.25 && c.cool <= 0 && playerFair()) { strike(c, 2.5, 0.5, k.name); c.cool = 3; } if ((c.t -= 0) < -25) c.state = Mood::Roam;
}

// ================================================================= cats
static void findPrey(Creature& c) { c.prey = -1; double best = 30; for (size_t i = 0; i < PRED.size(); i++) { auto& o = PRED[i];
  if (o.K_().way != BeastKind::Grazer || !o.alive()) continue; const double d = o.p.distanceTo(c.p); if (d < best) { best = d; c.prey = (int)i; } } }
static bool waterSpot(const V& from, V& out) { for (int k = 0; k < 30; k++) { const double a = rnd() * TAU, r = 6 + rnd() * 60, x = from.x + cos(a) * r, z = from.z + sin(a) * r;
  const Water w = waterInfo(x, z); if (w.kind != K::None && w.kind != K::Ocean && w.y - H(x, z) > 0.3 && w.y - H(x, z) < 1.6) { out = {x, 0, z}; return true; } } return false; }
static void roamCat(Creature& c, double dt) {
  const BeastKind& k = c.K_(); const double there = hypot(c.target.x - c.p.x, c.target.z - c.p.z);
  // lies up in its cave by day
  if (c.kind == Beast::Panther && TOD.night < 0.4 && c.home.distanceTo(c.p) < 1.6) { c.v.multiplyScalar(exp(-dt * 4)); c.state = Mood::Rest; return; }
  if (c.t < 0 || there < 1.2) {
    // jaguars are drawn to water
    c.t = 9 + rnd() * 12; V w; const double a = rnd() * TAU, r = 14 + rnd() * 26; c.target = c.kind == Beast::Panther && TOD.night < 0.4 ? c.home : V{c.p.x + cos(a) * r, 0,
      c.p.z + sin(a) * r}; if (c.kind == Beast::Jaguar && rnd() < 0.5 && waterSpot(c.p, w)) { c.target = w; c.t = 25; ev("beast_swim", k.name); }
    if (c.kind != Beast::Jaguar && waterInfo(c.target.x, c.target.z).y > H(c.target.x, c.target.z) + 0.2) c.target = c.p; if (rnd() < 0.35) findPrey(c);
  }
  if (c.prey >= 0 && c.prey < (int)PRED.size() && PRED[c.prey].alive()) { auto& q = PRED[c.prey]; const double d = q.p.distanceTo(c.p); if (d > 45) { c.prey = -1; return; }
    walk(c, q.p, d < 13 ? k.run : k.stalk, d < 13 ? 4 : 2, dt); if (d < 1.3) { harmBeast(q, Part::Torso, k.weapon, k.bite); q.state = Mood::Flee; q.t = 8; c.prey = -1; } return; }
  walk(c, c.target, c.swimming ? k.swim * 0.6 : k.walk, 2, dt);
}
static bool seekTrunk(Creature& c, double dt) {   // run to the foot of the tree you are in, and go up it
  double t; Seg* s = heldBy(t); if (!s || s->timber < 0 || c.K_().climb <= 0 || c.vit.lost[2] || c.vit.lost[3]) return false; Seg* foot = TIMBERS[s->timber]->trunk[0];
    if (foot->r < 0.14 || foot->kind != K::Trunk) return false; const V a = foot->a; walk(c, a, c.K_().run * 0.7, 4, dt);
  if (hypot(c.p.x - a.x, c.p.z - a.z) < foot->r + 1.1) { c.on = foot; c.at = clamp((c.p.y + 0.9 - a.y) / (foot->b.y - a.y), 0, 1); c.t = 30; c.airborne = false;
    ev("beast_climb", c.K_().name); AU.at(c.p).grip(K::Trunk, 1.2); } return true;
}
static void hunt(Creature& c, double dt) {
  const BeastKind& k = c.K_(); const V& mk = P.x; const double d = c.p.distanceTo(mk), flat = hypot(mk.x - c.p.x, mk.z - c.p.z), above = mk.y - c.p.y;
    const bool wet = P.inWater && k.swim < 1, seen = c.aware > 0.5; if (seen) c.lastSeen = mk;
  const bool leopard = c.kind == Beast::Leopard, looked = camF.dot(c.p.clone().sub(camPos).normalize()) > 0.82 && d < 90;
  switch (c.state) {
    case Mood::Rest: c.v.multiplyScalar(exp(-dt * 4)); if (TOD.night > 0.5) c.state = Mood::Roam; if (c.aware > 1 && c.cool <= 0 && d < 22) { c.state = Mood::Stalk;
      AU.beast(c.kind, Cry::Warn, c.p); ev("predator", k.name, "stalk"); } break;
    case Mood::Roam: roamCat(c, dt); if (c.aware > 1 && c.cool <= 0) { c.state = leopard && d > 24 ? Mood::Watch : Mood::Stalk; c.t = 12 + rnd() * 14; c.prey = -1;
      ev("predator", k.name, leopard ? "watch" : "stalk"); if (!leopard) { AU.beast(c.kind, Cry::Warn, c.p);
      toastMaybe("You hear a low growl…", "It can climb. Hide, or get out of reach"); } } break;
    case Mood::Watch: {   // far off, low and still; it moves only when you look elsewhere
      c.v.multiplyScalar(exp(-dt * 5)); if (!looked) { V a = c.p.clone().sub(mk); a.y = 0; a.normalize();
        walk(c, mk.clone().addScaledVector(a, std::max(13.0, d - 6)), k.stalk * 1.6, 3, dt); } else c.yaw += (fmod(atan2(-(mk.z - c.p.z), mk.x - c.p.x) - c.yaw + PI * 3,
        TAU) - PI) * std::min(1.0, dt * 4);
      if (d < 17 || (c.t < -25 && d < 30)) { c.state = Mood::Charge; c.wind = k.stamina; ev("predator", k.name, "charge"); } if (d > 110 || c.aware < 0.1) c.state = Mood::Roam;
        break; }
    case Mood::Stalk: walk(c, seen ? mk : c.lastSeen, k.stalk, 2, dt); if (!seen && c.p.distanceTo(c.lastSeen) < 3) { c.state = Mood::Search; c.t = 7;
      ev("predator", k.name, "lost"); } else if (flat < 11 && seen) { c.state = Mood::Charge; c.wind = k.stamina; ev("predator", k.name, "charge"); }
      if (d > 60) c.state = Mood::Roam; break;
    // it lost you: sniff about, then give up
    case Mood::Search: if (hypot(c.target.x - c.p.x, c.target.z - c.p.z) < 1 || rnd() < dt * 0.4) { const double a = rnd() * TAU;
      c.target = c.lastSeen.clone().add({cos(a) * 5, 0, sin(a) * 5}); } walk(c, c.target, k.walk, 2, dt); if (c.aware > 0.9) c.state = Mood::Charge; if (c.t < 0) {
      c.state = Mood::Roam; c.cool = 12; c.aware = 0; } break;
    case Mood::Charge:
      c.wind -= dt; if (above > 2.2 && flat < 14) { if (!seekTrunk(c, dt)) { c.state = Mood::Wait; c.t = 9; } } else if (wet) { c.state = Mood::Wait; c.t = 8; }
        else walk(c, mk.clone().addScaledVector(P.v, 0.3), c.wind > 0 ? k.run : k.run * 0.45, leopard ? 6 : 4, dt);
      // springs up at you
      if (d < 1.1 + k.size * 0.6 && above < 2.4 && c.cool <= 0 && playerFair()) { strike(c, 4, 2, k.name); c.cool = 2.5; if (c.ang++ > 1 || leopard) { c.state = Mood::Flee;
        c.t = 6; c.cool = 18; c.ang = 0; } } else if (above > 1.2 && above < 2.2 && flat < 2.4 && !c.airborne && c.cool <= 0) { c.v.y = sqrt(2 * G * above); c.airborne = true; }
      if (c.wind < -6 || (!seen && d > 9)) { c.state = Mood::Search; c.t = 7; } break;
    case Mood::Wait: c.v.multiplyScalar(exp(-dt * 3)); if (above < 2 && d < 14 && !wet) { c.state = Mood::Charge; c.wind = k.stamina; } if (c.t < 0) { c.state = Mood::Roam;
      c.cool = 20; } break;
    default: walk(c, c.p.clone().multiplyScalar(2).sub(mk), k.run * 0.7, 3, dt); if (c.t < 0) c.state = Mood::Roam;
  }
}

// ================================================================= grazers
static void graze(Creature& c, double dt) {
  const BeastKind& k = c.K_(); double danger = c.p.distanceTo(P.x) < 13 * (1 - 0.6 * P.hidden) * (1 - 0.35 * P.low) * (0.5 + 0.2 * std::min(4.0, P.v.length())) ? 1 : 0;
    V from = P.x;
    for (auto& o : PRED) if (o.K_().way == BeastKind::Cat && o.alive() && o.p.distanceTo(c.p) < 12) { danger = 1; from = o.p; }
  if (danger > 0 && c.state != Mood::Flee) { c.state = Mood::Flee; c.t = 5 + rnd() * 4; c.lastSeen = from; AU.beast(c.kind, Cry::Warn, c.p); } if (c.state == Mood::Flee) {
    V away = c.p.clone().sub(c.lastSeen); away.y = 0; away.normalize(); V to = c.p.clone().addScaledVector(away, 12), w;
    if (c.kind == Beast::Capybara && rnd() < dt && waterSpot(c.p, w)) to = w; walk(c, to, k.run, 4, dt); if (c.t < 0) { c.state = Mood::Roam; c.t = 3; } return; }
  if (c.t < 0) { c.t = 4 + rnd() * 9; const double a = rnd() * TAU, r = rnd() < 0.55 ? 0 : 4 + rnd() * 9; c.target = {c.p.x + cos(a) * r, 0, c.p.z + sin(a) * r}; }
    walk(c, c.target, k.walk, 2, dt);
}

// ================================================================= birds of prey and vultures
static void fly(Creature& c, const V& want, double rate, double dt) { c.v.lerp(want, std::min(1.0, dt * rate)); const V air = windAt(c.p);
  c.p.addScaledVector(c.v, dt).addScaledVector(air, dt * 0.5); const double h = H(c.p.x, c.p.z) + 0.5; if (c.p.y < h) { c.p.y = h; c.v.y = std::max(0.0, c.v.y); }
  const double want_ = atan2(-c.v.z, c.v.x), dy = fmod(want_ - c.yaw + PI * 3, TAU) - PI; c.yaw += dy * std::min(1.0, dt * 4);
    c.bank += (clamp(dy * 1.6, -0.9, 0.9) - c.bank) * std::min(1.0, dt * 3); c.pitch = atan2(c.v.y, std::max(0.1, hypot(c.v.x, c.v.z))); }
static void circle(Creature& c, double r, double height, double dt) { c.ang += dt * c.K_().walk / r;
  const double g = std::max(P.x.y, H(P.x.x, P.x.z)), lift = 2 * sin(gameTime * 0.2 + c.id); V at{P.x.x + cos(c.ang + c.id * 2.1) * r, g + height + lift,
  P.x.z + sin(c.ang + c.id * 2.1) * r}; V a = at.sub(c.p); const double d = a.length(); fly(c, a.multiplyScalar(std::min(1.4 * c.K_().walk, d * 0.7 + 3) / std::max(d, 1e-6)), 1.2,
  dt); }
static void raptor(Creature& c, double dt) {
  const BeastKind& k = c.K_(); const V& mk = P.x; const double mh = mk.y - H(mk.x, mk.z); V a; const double cover = caveShade(mk) > 0.1 ? 1 : canopyAbove(mk, 25);
  if (c.state == Mood::Circle) {
    const bool exposed = TOD.night < 0.5 && ((!P.inWater && cover < 0.25 && mh > 0.3) || mh > 14) && P.hidden < 0.5; circle(c, 35, c.kind == Beast::Hawk ? 28 : 42, dt);
      c.aware = exposed && c.cool <= 0 ? c.aware + dt : std::max(0.0, c.aware - dt * 2);
    if (c.aware > (c.kind == Beast::Hawk ? 11 : 7)) { c.state = Mood::Dive; AU.beast(c.kind, Cry::Attack, c.p); ev("predator", k.name, "dive");
      toastMaybe("A shadow overhead!", "Get under leaves"); }
  } else if (c.state == Mood::Dive) {
    a = mk.clone().add({0, 0.3, 0}).sub(c.p); const double d = a.length(); if (c.kind == Beast::Eagle) fly(c, a.normalize().multiplyScalar(21), 3, dt);
      else fly(c, a.normalize().multiplyScalar(k.run), 3, dt); if ((cover > 0.4 && d < 14) || TOD.night > 0.6) { c.state = Mood::Climb; c.t = 5; ev("predator", k.name, "abort"); }
    if (d < 1.3 && playerFair()) { strike(c, 0, 3, c.kind == Beast::Eagle ? "a harpy eagle" : "a hawk"); P.v.add({c.v.x * 0.3 * k.mass / 6.5, 0, c.v.z * 0.3 * k.mass / 6.5});
      c.state = Mood::Climb; c.t = 6; c.cool = 40; }
  } else { fly(c, {c.v.x, 6, c.v.z}, 1, dt); if (c.t < 0) { c.state = Mood::Circle; c.aware = 0; } }
}
static void vulture(Creature& c, double dt) {
  const BeastKind& k = c.K_(); const double d = c.p.distanceTo(P.x), g = H(c.p.x, c.p.z); const bool dying = SV.on && SV.alive && SV.health < 18,
    weak = SV.on && SV.alive && (SV.health < 45 || P.stam < 0.4), open = canopyAbove(P.x, 25) < 0.5 && !P.inWater && caveShade(P.x) < 0.2; if (c.voice < 0 && d < 40) {
    c.voice = 6 + rnd() * 9; AU.beast(c.kind, Cry::Idle, c.p); }
  switch (c.state) {
    case Mood::Circle: circle(c, 16, 24 + 4 * (c.id % 3), dt); if (dying && open && c.cool <= 0 && d < 60) { c.state = Mood::Approach; ev("vultures", "descend");
      toastMaybe("They are coming down", "Move! Throw something!"); } if (!weak && c.t < -20) { c.state = Mood::Climb; c.t = 60; } break;
    case Mood::Approach: { const double a = c.id * 2.1; V to = P.x.clone().add({cos(a) * 1.7, 0.2, sin(a) * 1.7}).sub(c.p); const double l = to.length();
      fly(c, to.multiplyScalar(std::min(k.run, l * 1.2 + 1) / std::max(l, 1e-6)), 2.2, dt); if (c.p.y - g < 0.8 && l < 2.5) { c.state = Mood::Peck; c.t = 1; }
      if (!dying) c.state = Mood::Climb; break; }
    case Mood::Peck: {   // hops in, jabs, hops back
      V to = P.x.clone().sub(c.p); to.y = 0; const double l = to.length(); c.yaw = atan2(-to.z, to.x); c.pitch = c.bank = 0; const bool in = fmod(gameTime + c.id, 2.6) < 1.1;
        c.v = to.multiplyScalar((in ? (l > 0.75 ? 1.6 : 0) : l < 1.6 ? -1.1 : 0) / std::max(l, 1e-6)); c.p.addScaledVector(c.v, dt);
        c.p.y = H(c.p.x, c.p.z) + fabs(sin(gameTime * 7 + c.id)) * 0.07;
      if (l < 0.85 && c.t < 0 && P.x.y - c.p.y < 1.3 && playerFair()) { c.t = 1.5 + rnd() * 1.6; strike(c, 0.3, 0, "vultures"); }
        if (P.v.length() > 3.2 || !SV.alive || SV.health > 26 || l > 6) { c.state = SV.alive && l > 6 && dying ? Mood::Approach : Mood::Climb; c.t = 9; c.cool = 7;
        AU.at(c.p).flutter(0); } break; }
    default: { const V o = c.p.clone().sub(P.x); fly(c, {clamp(o.x, -5, 5), 5, clamp(o.z, -5, 5)}, 1, dt); if (c.t < 0 && weak) c.state = Mood::Circle;
      if (!weak && d > 150) c.dead = 999; }
  }
}

// ================================================================= in the water
static void lurk(Creature& c, double dt) {
  const V& mk = P.x; const double d = c.p.distanceTo(mk); const Water w = waterInfo(c.p.x, c.p.z), pw = waterInfo(mk.x, mk.z);
    const bool near_ = pw.kind == w.kind && (P.inWater || mk.y - H(mk.x, mk.z) < 0.8) && hypot(mk.x - c.p.x, mk.z - c.p.z) < 30;
  auto steer = [&](double sp, double rate) { V a = mk.clone().sub(c.p); a.y = 0; c.v.lerp(a.normalize().multiplyScalar(sp * c.vit.legs(false)), dt * rate); };
  if (c.state == Mood::Lurk) { if (c.t < 0) { c.t = 10; const double a = rnd() * TAU; c.v = {cos(a) * 0.3, 0, sin(a) * 0.3}; } if (near_ && c.cool <= 0 && d < 28) {
    c.state = Mood::Approach; ev("predator", "croc", "approach"); } }
  else if (c.state == Mood::Approach) { steer(2.4, 1); if (d < 4.5) { c.state = Mood::Lunge; c.t = 0; } if (!near_) c.state = Mood::Lurk; }
  else if (c.state == Mood::Lunge) { steer(7.5, 5); if (d < 1.6 && playerFair()) { strike(c, 0, -2.5, "a crocodile"); c.state = Mood::Flee; c.t = 10; c.cool = 25; }
    else if (c.t < -3) c.state = Mood::Lurk; }
  else { c.v.multiplyScalar(exp(-dt)); if (c.t < 0) c.state = Mood::Lurk; }
  const V was = c.p; c.p.addScaledVector(c.v, dt); const Water n = waterInfo(c.p.x, c.p.z); if (n.kind != w.kind || n.y - H(c.p.x, c.p.z) < 0.75) { c.p = was;
    c.v.multiplyScalar(-0.4); } c.p.y = waterInfo(c.p.x, c.p.z).y - (c.state == Mood::Lurk ? 0.18 : 0.1); if (c.v.lengthSq() > 0.01) c.yaw = atan2(-c.v.z, c.v.x);
    c.ph += dt * (1.5 + c.v.length() * 2);
}
static void shark(Creature& c, double dt) {   // it follows blood up the gradient of its scent, and needs to be close to find you any other way
  const BeastKind& k = c.K_(); const V& mk = P.x; const double d = c.p.distanceTo(mk); const bool sea = waterInfo(mk.x, mk.z).kind == K::Ocean && P.inWater;
    const double e = 1.5, s0 = bloodScent(c.p), SMELL = 2e-5; V to; double sp = k.walk;
  const V g{bloodScent(c.p.clone().add({e, 0, 0})) - bloodScent(c.p.clone().add({-e, 0, 0})), 0, bloodScent(c.p.clone().add({0, 0, e})) - bloodScent(c.p.clone().add({0, 0, -e}))};
  if (c.state == Mood::Roam) { if (c.t < 0) { c.t = 8 + rnd() * 8; const double a = rnd() * TAU; c.target = c.p.clone().add({cos(a) * 25, 0, sin(a) * 25}); } to = c.target;
    if (s0 > SMELL) { c.state = Mood::Stalk; ev("shark_scent", "", "", s0); } else if (sea && d < k.sight && c.cool <= 0) { c.state = Mood::Stalk; ev("predator", k.name, "stalk");
    } }
  else if (c.state == Mood::Stalk) { sp = k.stalk; if (sea && d < k.sight * 1.4) to = mk;
    else if (s0 > SMELL * 0.3 && g.lengthSq() > 0) to = c.p.clone().addScaledVector(g.clone().normalize(), 10); else { to = c.target; c.state = Mood::Roam; }
    if (sea && d < 9 && c.cool <= 0) { c.state = Mood::Lunge; c.t = 4; toastMaybe("Something brushed past you", "Get out of the water!"); } }
  else if (c.state == Mood::Lunge) { sp = k.run; to = mk; if (d < 1.5 && playerFair()) { strike(c, 1, -1.5, "a shark"); c.state = Mood::Flee; c.t = 8; c.cool = 14; }
    if (c.t < 0 || !sea) c.state = Mood::Stalk; }
  else { sp = k.stalk; to = c.p.clone().multiplyScalar(2).sub(mk); if (c.t < 0) c.state = Mood::Roam; }
  V a = to.clone().sub(c.p); const double bed = H(c.p.x, c.p.z); a.y = 0; if (a.lengthSq() > 1e-6) a.normalize(); c.v.lerp(a.multiplyScalar(sp * c.vit.legs(false)), dt * 1.8);
    const V was = c.p; c.p.addScaledVector(c.v, dt); if (H(c.p.x, c.p.z) > -1.5 || waterInfo(c.p.x, c.p.z).kind != K::Ocean) { c.p = was; c.v.multiplyScalar(-0.5); c.t = -1;
    c.target = c.p.clone().add({-c.v.x * 9, 0, -c.v.z * 9}); }
  const double y = c.state == Mood::Lunge || c.state == Mood::Stalk ? clamp(mk.y - 0.2, bed + 0.7, -0.35) : clamp(-1.8, bed + 0.7, -0.4);
    c.p.y += (y - c.p.y) * std::min(1.0, dt * 1.5); if (c.v.lengthSq() > 0.01) c.yaw += (fmod(atan2(-c.v.z, c.v.x) - c.yaw + PI * 3, TAU) - PI) * std::min(1.0, dt * 4);
    c.ph += dt * (2 + c.v.length() * 1.6);
}

// ================================================================= every frame
static void updateOne(Creature& c, double dt) {
  const BeastKind& k = c.K_(); c.t -= dt; c.cool -= dt; c.voice -= dt; const double ml = updateVitals(c.vit, dt, 0.7); if (ml > 0) { static double drip = 0; drip += ml; Water w;
    waterAt(c.p, w); if (w.y > c.p.y) bleedInto(c.p, ml); else if (drip > 6) { markBlood(c.p, drip); drip = 0; } if (c.vit.blood < 0.5 && c.alive()) { c.health = 0; c.dead = 0.01;
    ev("beast_dead", k.name, "blood"); } }
  if (!c.alive()) { c.dead += dt; c.v.x *= exp(-dt * 4); c.v.z *= exp(-dt * 4); if (k.way != BeastKind::Shark && k.way != BeastKind::Lurker) { c.airborne = true;
    const double g = std::max(H(c.p.x, c.p.z), waterInfo(c.p.x, c.p.z).y - 0.2); c.v.y -= G * dt; c.p.addScaledVector(c.v, dt); if (c.p.y < g) { c.p.y = g; c.v.y = 0; } } return; }
  if (c.voice < 0 && k.way != BeastKind::Scavenger) { c.voice = (k.loud < 0.1 ? 60 : 14) + rnd() * 26;
    if (c.state == Mood::Roam || c.state == Mood::Circle || c.state == Mood::Rest) AU.beast(c.kind, Cry::Idle, c.p); }
  if (k.way == BeastKind::Raptor) { raptor(c, dt); return; } if (k.way == BeastKind::Scavenger) { vulture(c, dt); return; } if (k.way == BeastKind::Lurker) { lurk(c, dt); return;
    } if (k.way == BeastKind::Shark) { shark(c, dt); return; }
  if (c.airborne) { fall(c, dt); if (c.kind != Beast::Deer && c.cool <= 0 && c.alive() && c.p.distanceTo(P.x) < 1.3 && k.way == BeastKind::Cat && playerFair()) {
    strike(c, 3, 1, k.name); c.cool = 3; } return; } if (c.on) { climbTree(c, dt); return; }
  if (k.way == BeastKind::Grazer) graze(c, dt); else { const double n = noticed(c, dt); c.aware = clamp(c.aware + n - dt * (n < dt * 0.05 ? 0.28 : 0.05), 0, 1.6); hunt(c, dt); }
    if (c.on) return; glideOnGround(c, dt);
}
void updateBeasts(double dt) {
  if (SV.on || game.mode == "free") populate(dt); P.hidden += ((SV.on && bushAt(P.x) && P.mode == Mode::Ground && P.v.length() < 1.6 && FAULT != Fault::NoHide ? 1
    : 0) - P.hidden) * std::min(1.0, dt * 2.5);
  for (auto& c : PRED) {
    // a good throw
    for (Item* it : ITEMS) if (c.alive() && it->state == Item::Free && it->v.length() >= 5 && it->p.distanceTo(c.p.clone().add({0, c.K_().size * 0.6,
      0})) < 0.7 + c.K_().size * 0.5) {
      const auto way = c.K_().way; c.state = way == BeastKind::Raptor || way == BeastKind::Scavenger ? Mood::Climb : Mood::Flee; c.t = 12; c.cool = 14; c.aware = 0;
        harmBeast(c, rnd() < 0.3 ? Part::Head : Part::Torso, Hurt::Crush, clamp(it->mass * it->v.lengthSq() / (c.K_().mass * 12), 0, 0.8)); it->v.multiplyScalar(-0.3);
        if (c.on && rnd() < 0.5) letGo(c, "hit"); ev("predator_hit", beastName(c.kind)); toastMaybe("Direct hit!", "It backs off"); }
    updateOne(c, dt); poseBeast(c, dt);
  }
}
