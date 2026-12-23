#include "forest.h"
#include "land.h"

std::vector<Chunk*> NEARBY; std::vector<Bush> BUSHES; std::vector<Timber*> TIMBERS; std::vector<Fallen> FALLEN; std::vector<float> FLEX(8, 0);

// ================================================================= elasticity
// Real green wood bends far less than this under a monkey. The stiffness is lowered so that the movement can be seen and felt; the ledger says so.
static const double E_BOUGH = 0.9e9, E_TRUNK = 0.45e9, WOOD = 780, GREEN_STRENGTH = 52e6, DEADWOOD = 0.035;
static const double TAPER = 5;   // a limb that thins to a fifth gives this much more than an even one: three times the integral of u^2 / (0.2 + 0.8u)^4, which is 5/3
static double inertia(double r) { return PI * r * r * r * r / 4; }
static int newSlot() { FLEX.insert(FLEX.end(), 8, 0); return (int)FLEX.size() / 8 - 1; }

// The softening above is there so that a bough can be seen to give. A thin stem or twig gives plenty as it is, so toward finger thickness the wood gets its own stiffness back.
static double slim(double r) { return lerp(1, 8, smooth(0.05, 0.015, r)); }

static int addLink(Timber& T, int ti, Seg* s, int bough) { Bough& b = T.boughs[bough]; s->slot = newSlot(); s->bough = bough; s->timber = ti; s->link = (int)b.links.size();
  b.links.push_back({s, s->a, s->b}); return s->link; }
// parent: the limb it grows from, -1 the trunk; hostLink and hostT say where on that limb
static void addBough(Timber& T, int ti, Seg* s, int parent, int hostLink, double hostT, double from, double leaf, double dice) {
  Bough b; b.parent = parent; b.hostLink = hostLink; b.hostT = hostT; b.from = from; b.leaf = leaf; b.r = s->r;
  b.strength = dice < DEADWOOD ? GREEN_STRENGTH * 0.12 : GREEN_STRENGTH * (0.75 + 0.5 * fmod(dice * 17, 1)); T.boughs.push_back(b); addLink(T, ti, s, (int)T.boughs.size() - 1);
}
static void measure(Bough& b) {   // from its lengths: how long the limb is, and from that how stiff, how heavy and how damped
  b.len = 0; for (auto& l : b.links) b.len += l.a0.distanceTo(l.b0); double u = 0;
  for (auto& l : b.links) { l.u0 = u / b.len; u += l.a0.distanceTo(l.b0); l.u1 = u / b.len; l.w1 = pow(l.u1, 1.5); }
  const double L = b.len * std::max(b.from, 1 - b.from), I = inertia(b.r); const V ax = b.links.back().b0.clone().sub(b.links[0].a0).normalize();
  b.m = std::max(0.8, WOOD * PI * b.r * b.r * L * 0.12 + b.leaf * 0.35); b.k = 3 * E_BOUGH * I / (L * L * L) / TAPER * slim(b.r) * (b.held ? 30 : 1);
  if (b.hangs) b.k += 0.5 * b.m * 9.81 / L * std::max(0.0, -ax.y);   // what hangs is held straight by its own weight as well, as a pendulum is
  b.k = std::min(b.k * (FAULT == Fault::SteelTrees ? 1000 : 1), b.m * (FAULT == Fault::SteelTrees ? 1.5e5 : 6400));   // no faster than the step can follow
  b.c = 2 * 0.07 * sqrt(b.k * b.m) + b.leaf * 0.5;   // wood damps little, leaves in air much more
}
static void finishTimber(Timber& T, double crown, double shed) {
  const V top = T.trunk.back()->b, base = T.trunk[0]->a; T.h = std::max(1.0, top.y - base.y); T.crown = crown; T.shed = shed; const double r = T.trunk[0]->r, I = inertia(r * 0.82);
  T.kTrunk = 3 * E_TRUNK * I / (T.h * T.h * T.h) * slim(r * 0.4); T.mTrunk = 0.15 * WOOD * PI * r * r * T.h + crown * 1.2; T.kTwist = 0.4 * E_TRUNK * 2 * I / T.h;
  T.iTwist = T.mTrunk * 2.5; for (Seg* s : T.trunk) { T.rest.push_back(s->a); T.rest.push_back(s->b); if (s->slot < 0) s->slot = newSlot(); }
  for (auto& b : T.boughs) {
    measure(b); const V& foot = b.links[0].a0; if (b.parent < 0) { b.at = clamp((foot.y - base.y) / T.h, 0, 1); continue; }
    const Link& l = T.boughs[b.parent].links[b.hostLink]; b.at = lerp(l.u0, l.u1, b.hostT); T.spread = std::max(T.spread, hypot(foot.x - base.x, foot.z - base.z));
  }
  T.slot0 = 1 << 30; T.slot1 = 0; auto see = [&](int s) { T.slot0 = std::min(T.slot0, s); T.slot1 = std::max(T.slot1, s); };
  for (Seg* s : T.trunk) see(s->slot); for (auto& b : T.boughs) for (auto& l : b.links) see(l.s->slot);
}
void restOf(const Seg* s, V& a, V& b) {
  a = s->a; b = s->b; if (s->timber < 0) return; const Timber& T = *TIMBERS[s->timber]; if (s->bough >= 0) { const Link& l = T.boughs[s->bough].links[s->link]; a = l.a0; b = l.b0;
    return; } for (size_t i = 0; i < T.trunk.size(); i++) if (T.trunk[i] == s) { a = T.rest[2 * i]; b = T.rest[2 * i + 1]; return; }
}
void initForest() {   // the island's trees were planted before anything could bend; find out what is joined to what
  std::vector<Seg*> roots; for (Seg* s : segs) if (s->kind == K::Trunk && !s->prev && s->next) roots.push_back(s);
  for (Seg* s : HIDDEN) if (!s->prev) roots.push_back(s);   /* the course trees: their limbs last for ever, though the tree round them comes and goes with its chunk */
  for (Seg* s : roots) { auto* T = new Timber{}; for (Seg* q = s; q; q = q->next) { T->trunk.push_back(q); q->timber = (int)TIMBERS.size(); } TIMBERS.push_back(T); }
  V q; const size_t n = segs.size();
  for (size_t i = 0; i < n; i++) {
    Seg* s = segs[i]; if (s->kind != K::Branch) continue; Seg* host = nullptr; double at = 0, from = 0; bool ends[2]{};
    for (auto& r : ROOTED) if (r.s == s) { ends[r.end] = true; if (!host) { host = r.trunk; at = segT(r.end ? s->b : s->a, r.trunk); from = r.end; } }
    for (int e = 0; e < 2; e++) {
      const V end = e ? s->b : s->a;
      for (Seg* o : query(end, 0.6)) {
        if (o == s || o->timber < 0 || (o->kind == K::Branch && o->bough < 0)) continue; const double t = segT(end, o); segPt(o, t, q);
          if (q.distanceTo(end) > o->r + 0.08) continue;
        ends[e] = true; if (!host) { host = o; at = t; from = e; }
      }
    }
    if (ends[0] && ends[1]) continue;   // a beam between two trees is held at both ends
    if (!host) for (Seg* o : query(s->c(), 0.7)) {   // a bar carried in its middle by a short arm
      if (o == s || o->kind != K::Branch || o->bough < 0) continue; const double t = segT(o->b, s); segPt(s, t, q); if (q.distanceTo(o->b) < 0.35) { host = o; at = 1; from = t;
        break; }
    }
    if (!host) continue; Timber& T = *TIMBERS[host->timber]; const bool onBough = host->kind == K::Branch;
    addBough(T, host->timber, s, onBough ? host->bough : -1, onBough ? host->link : 0, at, from, s->len * 1.1, 0.5);
  }
  for (Timber* T : TIMBERS) finishTimber(*T, 18, 0);
  for (Seg* v : VINES) for (Seg* o : query(v->line->top, 0.5)) {
    if (o->kind != K::Branch || o->slot < 0) continue; const double t = segT(v->line->top, o); segPt(o, t, q); if (q.distanceTo(v->line->top) < 0.06) { v->host = o; v->hostT = t;
      break; }
  }
}
void hangLeaves(std::vector<Blob>& list) {
  V q; for (auto& b : list) { double bd = 2.4; for (Seg* s : query(b.p, 2.4)) {
    if (s->kind == K::Vine || s->slot < 0) continue; const double t = segT(b.p, s); segPt(s, t, q); const double d = q.distanceTo(b.p); if (d < bd) { bd = d; b.on = s; b.t = t;
      b.home = q; } } }
}
void loadSeg(Seg* s, double t, const V& f, double mass) {
  if (!s || s->timber < 0 || s->gone) return; Timber& T = *TIMBERS[s->timber]; T.awake = true; T.quiet = 0; T.used = 24;
  if (s->bough < 0) { const double y = clamp((lerp(s->a.y, s->b.y, t) - T.rest[0].y) / T.h, 0, 1); T.load.addScaledVector({f.x, 0, f.z}, y * y); return; }
  Bough& b = T.boughs[s->bough]; const Link& l = b.links[s->link]; const double far_ = std::max(b.from, 1 - b.from),
    u = (lerp(l.u0, l.u1, t) - b.from) / (b.from > 0.5 ? -far_ : far_), sh = u < 0 ? u : pow(u, 1.5);
  b.load.addScaledVector(f, sh); b.added = std::max(b.added, mass * sh * sh); b.reach = std::max(b.reach, u);
}
// The limb is not equally strong all along: it thins, so a weight near the tip may break the tip while the foot would have held. Each length is asked at its inner end.
double strainAt(const Seg* s, double t, double force) {
  if (!s || s->timber < 0 || s->bough < 0 || s->gone) return 0; const Timber& T = *TIMBERS[s->timber]; double worst = 0, arm = 0; const Link& w = T.boughs[s->bough].links[s->link];
  double at = lerp(w.u0, w.u1, t); for (int i = s->bough; i >= 0;) { const Bough& b = T.boughs[i];
    for (size_t j = 0; j < b.links.size(); j++) { const double u = j ? b.links[j].u0 : b.from, r = b.links[j].s->r; if (j && u >= at) break;
      worst = std::max(worst, force * (arm + fabs(at - u) * b.len) * r / inertia(r) / b.strength); }
    arm += fabs(at - b.from) * b.len; at = b.at; i = b.parent; }
  return worst;
}
void breakBough(Seg* s) {
  if (!s || s->bough < 0 || s->gone) return; Timber& T = *TIMBERS[s->timber]; const int root = s->bough, cut = s->link; Bough& B = T.boughs[root];
  std::vector<Seg*> off; for (size_t k = cut; k < B.links.size(); k++) off.push_back(B.links[k].s);
  std::vector<int> lost; for (int i = 0; i < (int)T.boughs.size(); i++) { Bough& b = T.boughs[i]; if (b.gone || i == root) continue;   /* and all that grows from it */
    if (!(b.parent == root && b.hostLink >= cut) && std::find(lost.begin(), lost.end(), b.parent) == lost.end()) continue; lost.push_back(i); b.gone = true;
    for (auto& l : b.links) off.push_back(l.s); }
  const V top = B.tip()->b; Fallen f; f.x = s->a.clone().add(top).multiplyScalar(0.5); f.v = B.v.clone().multiplyScalar(0.5); f.len = std::max(0.2, s->a.distanceTo(top));
  f.r = s->r; f.q.setFromUnitVectors({0, 1, 0}, top.clone().sub(s->a).normalize());
  f.w.x = (rnd() - 0.5) * 2; f.w.y = rnd() - 0.5; f.w.z = (rnd() - 0.5) * 2; f.mass = WOOD * PI * s->r * s->r * f.len * 0.5 + 2;
  static std::vector<Blob*> bl; blobsNear(f.x, f.len + 1.5, bl); Q inv = f.q; inv.invert();
  for (Seg* o : off) {
    o->gone = true; FLEX[o->slot * 8 + 7] = 1; if (o->next) o->next->prev = nullptr; if (o->prev) o->prev->next = nullptr;
    for (Seg* v : VINES) if (v->host == o) { v->gone = true; v->line->moved = true; }
    for (Blob* b : bl) if (b->on == o && f.puffs.size() < 8) { Puff u; u.p = b->p.clone().sub(f.x).applyQuaternion(inv); u.r = b->r; u.tint = C(0x35702a); f.puffs.push_back(u); }
  }
  T.dirty = true; if (!cut) B.gone = true; else {   // a stub is left, shorter and so stiffer, with whatever still grows from it
    B.links.resize(cut); B.leaf *= 0.4; B.d.multiplyScalar(0.3); B.v = V{}; measure(B); for (auto& b : T.boughs) if (!b.gone && b.parent == root) {
      const Link& l = B.links[b.hostLink]; b.at = lerp(l.u0, l.u1, b.hostT); } }
  FALLEN.push_back(f); ev("branch_break", s->label(), kname(s->kind), s->r);
}
void updateFallen(double dt) {   // a rigid rod that lands on its ends
  V n; for (size_t i = FALLEN.size(); i--;) {
    Fallen& f = FALLEN[i]; f.life -= dt; if (f.life <= 0) { FALLEN.erase(FALLEN.begin() + i); continue; } if (f.rest > 1) continue;
    f.v.y -= 9.81 * dt; f.v.multiplyScalar(exp(-dt * 0.35)); f.x.addScaledVector(f.v, dt); bool touch = false;
    Q d; d.set(f.w.x * dt / 2, f.w.y * dt / 2, f.w.z * dt / 2, 0).multiply(f.q); f.q.set(f.q.x + d.x, f.q.y + d.y, f.q.z + d.z, f.q.w + d.w).normalize();
    for (int e : {-1, 1}) {
      const V r = V{0, e * f.len / 2, 0}.applyQuaternion(f.q), p = r.clone().add(f.x); const double pen = H(p.x, p.z) + f.r - p.y; if (pen <= 0) continue;
      touch = true; Hn(p.x, p.z, n); V vel; vel.crossVectors(f.w, r).add(f.v); const double vn = vel.dot(n); f.x.addScaledVector(n, pen * 0.6); if (vn >= 0) continue;
      const V J = n.clone().multiplyScalar(-vn * 0.62 * f.mass).addScaledVector(vel.addScaledVector(n, -vn), -0.35 * f.mass); f.v.addScaledVector(J, 1 / f.mass);
      V t; t.crossVectors(r, J); f.w.addScaledVector(t, 12 / (f.mass * (f.len * f.len + 1)));
    }
    if (touch) f.w.multiplyScalar(exp(-dt * 3)); f.rest = touch && f.v.length() < 0.25 && f.w.length() < 0.3 ? f.rest + dt : 0;
  }
}

// ---- the motion itself
static void place(Seg* s, const V& a, const V& b, const V& a0, const V& b0) {
  s->a = a; s->b = b; s->ab.subVectors(b, a); s->len = s->ab.length(); float* f = &FLEX[s->slot * 8];
  f[0] = (float)(a.x - a0.x); f[1] = (float)(a.y - a0.y); f[2] = (float)(a.z - a0.z); f[4] = (float)(b.x - b0.x); f[5] = (float)(b.y - b0.y); f[6] = (float)(b.z - b0.z);
}
static void settle(Timber& T) {
  T.sway = T.swayV = T.load = V{}; T.twist = T.twistV = T.torque = 0; T.awake = false; for (size_t k = 0; k < T.trunk.size(); k++) {
    const V &a = T.rest[2 * k], &b = T.rest[2 * k + 1]; place(T.trunk[k], a, b, a, b); }
  for (auto& b : T.boughs) { b.d = b.v = b.load = V{}; b.added = 0; if (!b.gone) for (auto& l : b.links) place(l.s, l.a0, l.b0, l.a0, l.b0); }
}
struct Bend {   // where a point of the trunk goes: a cantilever curve from the foot, turned about the trunk's own axis
  const Timber& T; V base; double sn, cs;
  explicit Bend(const Timber& t) : T(t), base(t.rest[0]), sn(sin(t.twist)), cs(cos(t.twist)) {}
  V at(const V& p) const { const double y = clamp((p.y - base.y) / T.h, 0, 1.15), k = y * y * (3 - y) / 2; return {p.x + T.sway.x * k, p.y, p.z + T.sway.z * k}; }
  V turn(const V& v, double y) const { const double c = 1 + (cs - 1) * y, s = sn * y; return {v.x * c + v.z * s, v.y, v.z * c - v.x * s}; }
};
static void swayTrunk(Timber& T, double h, const V& wind, double grip) {
  V f = wind.clone().sub(T.swayV); f.y = 0; f.multiplyScalar(0.5 * 1.2 * 0.45 * T.crown * grip * f.length()).add(T.load);
  f.addScaledVector(T.sway, -T.kTrunk).addScaledVector(T.swayV, -2 * 0.06 * sqrt(T.kTrunk * T.mTrunk)); T.swayV.addScaledVector(f, h / T.mTrunk);
    T.sway.addScaledVector(T.swayV, h);
  const double most = T.h * 0.09; if (T.sway.length() > most) { T.sway.setLength(most); T.swayV.multiplyScalar(0.5); }
  T.twistV += (T.torque - T.kTwist * T.twist - 2 * 0.08 * sqrt(T.kTwist * T.iTwist) * T.twistV) / T.iTwist * h; T.twist = clamp(T.twist + T.twistV * h, -0.12, 0.12); T.load = V{};
    T.torque = 0;
  const Bend bend(T); for (size_t k = 0; k < T.trunk.size(); k++) place(T.trunk[k], bend.at(T.rest[2 * k]), bend.at(T.rest[2 * k + 1]), T.rest[2 * k], T.rest[2 * k + 1]);
}
static void bendBough(Timber& T, Bough& b, const Bend& bend, double h, const V& wind, double grip, double wet) {
  const Link &first = b.links[0], &last = b.links.back(); const bool chain = b.from == 0; const V joint0 = chain ? first.a0 : first.a0.clone().lerp(first.b0, b.from);
  const double rise = clamp((joint0.y - bend.base.y) / T.h, 0, 1); V joint, c; Q turn; const bool onTrunk = b.parent < 0;
  if (onTrunk) { c = {bend.base.x + T.sway.x * rise * rise, 0, bend.base.z + T.sway.z * rise * rise}; joint = bend.turn(bend.at(joint0).sub(c), rise).add(c); }
  else {
    const Link& o = T.boughs[b.parent].links[b.hostLink]; const V r0 = o.a0.clone().lerp(o.b0, b.hostT); segPt(o.s, b.hostT, joint); joint.add(joint0).sub(r0);
    turn.setFromUnitVectors(o.b0.clone().sub(o.a0).normalize(), o.s->ab.clone().normalize());
  }
  auto turned = [&](const V& v) { if (onTrunk) return bend.turn(v, rise); V q = v; return q.applyQuaternion(turn); };
  const V d0 = turned(chain ? last.b0.clone().sub(joint0) : first.b0.clone().sub(first.a0)); const double reach = std::max(0.05, d0.length());
  const double ph = first.s->id * 1.7, flap = 1 + 0.35 * sin(gameTime * (2.1 + fmod(ph, 1.3)) + ph); V rel = wind.clone().multiplyScalar(flap).sub(b.v);
    const V pull = b.d.clone().multiplyScalar(b.k), ax = d0.clone().divideScalar(reach);
  V F = rel.multiplyScalar(0.5 * 1.2 * 0.5 * b.leaf * grip * rel.length()).add(b.load).sub(pull).addScaledVector(b.v, -b.c); F.y -= wet * b.leaf * 0.9 * 9.81;
  b.v.addScaledVector(F, h / (b.m + b.added)); b.d.addScaledVector(b.v, h); b.d.addScaledVector(ax, -b.d.dot(ax)); b.v.addScaledVector(ax, -b.v.dot(ax));
  // once it can bend no further, the wood itself takes the rest of the load
  const double far_ = std::max(b.from, 1 - b.from), L = b.len, most = reach * 0.45; b.borne.lerp(b.load, std::min(1.0, h * 12)); double bears = pull.length();
  if (b.d.length() > most) { b.d.setLength(most); b.v.multiplyScalar(0.4); bears = std::max(bears, b.borne.length()); }
  if (chain) {   // each joint goes with the curve; the tip comes in as it bends, because the wood does not stretch
    const double in = std::min(0.5 * reach, b.d.lengthSq() / (2 * reach)); V from = joint;
    for (auto& l : b.links) { const V to = turned(l.b0.clone().sub(joint0)).add(joint).addScaledVector(b.d, l.w1).addScaledVector(ax, -in * l.u1 * l.u1);
      place(l.s, from, to, l.a0, l.b0); from = to; }
  } else {
    V dir = d0.clone().addScaledVector(b.d, (b.from > 0.5 ? -1 : 1) / far_); dir.multiplyScalar(L / dir.length()); const V a = joint.clone().addScaledVector(dir, -b.from);
    place(first.s, a, a.clone().add(dir), first.a0, first.b0);
  }
  // what the limb carries goes on into what carries it, as a push and as a twist
  const double I = inertia(b.r), bending = bears * far_ * L * b.r / I, shear = b.twistLoad * b.r / (2 * I); b.stress = sqrt(bending * bending + 3 * shear * shear); b.weak = 0;
  if (b.links.size() > 1 && b.reach > 0.05) { const double at_ = b.borne.length() / pow(b.reach, 1.5); for (size_t j = 1; j < b.links.size() && b.links[j].u0 < b.reach; j++) {
    const double r = b.links[j].s->r, q = at_ * (b.reach - b.links[j].u0) * L * r / inertia(r); if (q > b.stress) { b.stress = q; b.weak = (int)j; } } }
  b.twistLoad = 0; const V tip = last.s->b.clone().sub(joint);
  if (!onTrunk) {
    Bough& o = T.boughs[b.parent]; const Seg* on = o.links[b.hostLink].s; const double sh = pow(clamp(fabs(b.at - o.from) / std::max(o.from, 1 - o.from), 0, 1), 1.5);
    o.load.addScaledVector(pull, sh); o.added = std::max(o.added, b.added * sh * sh); V tq; tq.crossVectors(tip, pull); o.twistLoad += fabs(tq.dot(on->ab)) / on->len;
  } else {
    const V arm{last.s->b.x - bend.base.x, 0, last.s->b.z - bend.base.z}; T.load.addScaledVector({pull.x, 0, pull.z}, rise * rise);
    T.torque += (arm.z * pull.x - arm.x * pull.z) * rise;
  }
  b.load = V{}; b.added = 0; b.reach = 0;
}
static void bendTree(Timber& T, double h, const V& wind, double wet) {
  const double grip = (1 - T.shed * 0.9) / (1 + wind.length() * 0.06);   // leaves fold up as the wind rises, so the load grows slower than its square
  swayTrunk(T, h, wind, grip); const Bend bend(T); if (T.used > 0) T.used--;
  for (auto& b : T.boughs) if (!b.gone) bendBough(T, b, bend, h, wind, grip, wet);   // parents come before the limbs they carry
  for (auto& b : T.boughs) if (!b.gone && b.stress > b.strength) { breakBough(b.links[b.weak].s); break; }
}
void bendTrees(double h, const V& at) {
  struct Live { Timber* T; V w; bool close; }; static std::vector<Live> live; static int tick = 0; static size_t known = 0;
  if (tick++ % 24 == 0 || known != TIMBERS.size()) {   // ten times a second: which trees are near enough to matter, and the wind each stands in
    live.clear(); known = TIMBERS.size();
    for (Timber* T : TIMBERS) {
      const V& p = T->rest[0]; const double d = hypot(p.x - at.x, p.z - at.z) - T->spread; V w; if (d < 30) { w = windAt({p.x, p.y + T->h * 0.75, p.z});
        if (windScale > 0) T->awake = true; }
      if (T->awake && d < 75) live.push_back({T, w, d < 9}); else if (T->awake) settle(*T);
    }
  }
  const double wet = std::max(WX.soaked * 0.4, WX.snow); bool slept = false; int turn = tick;
  for (auto& [T, w, close] : live) {   // a tree nobody is near and nothing pushes on is worked out sixty times a second, a quarter of them at each step
    const bool full = close || T->used > 0; if (!full && turn++ % 4) continue; const double dt = full ? h : 4 * h;
    bendTree(*T, dt, w, wet); if (w.lengthSq() > 0) continue;   // in still air a tree that has stopped moving is put to sleep
    double e = T->swayV.length(); for (auto& b : T->boughs) e = std::max(e, b.v.length()); T->quiet = e < 0.002 ? T->quiet + dt : 0; if (T->quiet > 3) { settle(*T); slept = true; }
  }
  if (slept) live.erase(std::remove_if(live.begin(), live.end(), [](auto& q) { return !q.T->awake; }), live.end());
}
double rustle(const V& p, double* creak) {
  double s = 0, c = 0; for (Timber* T : TIMBERS) {
    if (!T->awake) continue; const double d = hypot(T->rest[0].x - p.x, T->rest[0].z - p.z); if (d > 30) continue;
    double v = 0; for (auto& b : T->boughs) v += b.v.length() * b.leaf * (1 - T->shed); s += v / (12 + d * d); c = std::max(c, T->swayV.length() * 6 / (4 + d));
  }
  if (creak) *creak = c; return s;
}

// ================================================================= making a chunk
static std::unordered_map<int, Chunk*> chunks; static std::unordered_map<int, std::vector<int>> bushHash;
static int ckey(int x, int z) { return x * 8192 + z; }
Chunk* chunkAt(int cx, int cz) { auto it = chunks.find(ckey(cx, cz)); return it == chunks.end() ? nullptr : it->second; }
void addBush(const Bush& b) {
  const int a = (int)floor(b.p.x / 6), c = (int)floor(b.p.z / 6); for (int i = a - 1; i <= a + 1; i++) for (int j = c - 1; j <= c + 1;
    j++) bushHash[ckey(i, j)].push_back((int)BUSHES.size());
  BUSHES.push_back(b);
}
const Bush* bushAt(const V& p) {
  auto it = bushHash.find(ckey((int)floor(p.x / 6), (int)floor(p.z / 6))); if (it == bushHash.end()) return nullptr;
  for (int k : it->second) { const Bush& b = BUSHES[k]; if (b.r > 0.45 && hypot(p.x - b.p.x, p.z - b.p.z) < b.r * 0.95 && p.y > b.p.y - 0.3 && p.y < b.p.y + b.h) return &b; }
  return nullptr;
}
int barkOf(Sp s) {   // 0 fissured, 1 smooth, 2 flaky, 3 ringed, 4 birch: thin and white, with dark breathing pores lying across it
  switch (s) { case Sp::Teak: case Sp::Acacia: case Sp::Maple: case Sp::Oak: case Sp::Gnarled: return 0; case Sp::Spruce: case Sp::Pine: case Sp::Dipterocarp: return 2;
    case Sp::Cecropia: return 3; case Sp::Birch: return 4; default: return 1; } }
PuffLook puffLook(Sp sp, int variant, size_t i) { Dice d(seedAt((int)sp * VARIANTS + variant, (int)i, 17)); PuffLook l; l.yaw = d() * TAU; l.shade = d.in(0.82, 1.16); return l; }
PuffPose puffPose(const V& axis, double flat, double spin, double r) {
  PuffPose o; Q q1, q2; q1.setFromUnitVectors({0, 1, 0}, axis); const V z1 = V{0, 0, 1}.applyQuaternion(q1); V z{0, 1, 0}; z.addScaledVector(axis, -axis.y); double a = spin;
  if (flat < 0.75 && z.lengthSq() > 0.02) { z.normalize(); V c; c.crossVectors(z1, z); a = atan2(c.dot(axis), z1.dot(z)) + (spin > PI ? PI : 0) + 0.12 * sin(spin * 3); }
  o.q = q2.setFromAxisAngle(axis, a); o.q.multiply(q1); o.s = {r * 1.08, r * 0.92, r * 1.08 * flat}; o.root = axis.clone().multiplyScalar(-0.55 * o.s.y); return o;
}
Color treeTint(const Species& s, double tint, double turn) { Color g = C(s.green); const double gold = s.shed > 0.3 ? clamp(turn * (0.6 + 0.8 * tint), 0, 1) : 0;
  g.lerp(C(s.autumn), gold).scale(0.82 + 0.36 * tint); return g; }
// How far the foot of a trunk must go down so that no side of it hangs over the slope: to the lowest ground round it, and a hand deeper.
static double footY(const V& a, double r) { double y = H(a.x, a.z); for (int k = 0; k < 8; k++) y = std::min(y, H(a.x + cos(k * TAU / 8) * r * 1.5, a.z +
  sin(k * TAU / 8) * r * 1.5)); return y - 0.2; }
static double stood(double bury) { return -1000 - clamp(bury, 0, 4.9) * 100; }   // Seg::grown for a foot in the ground: how much of it is under the soil
static void standTree(Chunk& c, const TreeAt& t) {
  const Proto& proto = protoOf(t.sp, t.variant); const Species& sp = SPECIES[(int)t.sp]; auto* T = new Timber{}; const int ti = (int)TIMBERS.size();
    std::vector<Seg*> made(proto.segs.size(), nullptr);
  Dice d(seedAt((int)(t.p.x * 10), (int)(t.p.z * 10), 3)); auto put = [&](const V& p) { return standAt(t, p); }; const int bark = barkOf(t.sp);
  for (size_t i = 0; i < proto.segs.size(); i++) {
    const ProtoSeg& q = proto.segs[i]; V a = put(q.a), b = put(q.b); const bool vine = q.kind == K::Vine, pillar = q.parent <= -2 && !q.plank;
    Seg *host = q.parent >= 0 ? made[q.parent] : nullptr, *was = q.prev >= 0 ? made[q.prev] : nullptr; double code = 0; const double r = q.r * t.scale;
    if (q.parent >= 0 && !host) continue; if (q.prev >= 0 && !was) continue; if (was) a = was->b;   // one limb: each length starts exactly where the last one ended
    const bool stem = q.kind == K::Trunk && !pillar && !q.plank;
    if (q.plank) { if (q.parent == -2) a.y = H(a.x, a.z) - 0.35; code = -2000 - q.plank * t.scale; }
    else if (q.parent == -2) { const double g = H(a.x, a.z); a.y = g - 0.35; code = stood(0.35); }
    else if (stem && !was) { const double g = H(a.x, a.z); a.y = footY(a, r); code = stood(g - a.y); }
    else if (!was && !vine) code = -host->r;
    if (vine) { if (t.bare) continue; a.y = std::max(a.y, H(a.x, a.z) + 1.1); }
    if (!stem && (b.distanceTo(a) < (vine ? 1.2 : 0.12) || b.y < H(b.x, b.z) + (q.kind == K::Branch ? 0.35 : 0.05))) continue;
    Seg* s = made[i] = addSeg(a, b, vine ? q.r : r, q.kind); (vine ? c.vines : c.bark).push_back(s);
    if (vine) { s->host = host; s->hostT = segT(s->b, host); continue; }
    c.barkKind.push_back(bark); s->grown = code; s->vert |= q.plank > 0;   /* the edge of a wall: you climb it, you do not hang from it */
    if (was) { s->prev = was; was->next = s; } if (stem) { T->trunk.push_back(s); s->timber = ti; } if (q.kind != K::Branch) continue;
    const V along = s->ab.clone().divideScalar(s->len); const bool hangs = r < 0.03 && along.y < -0.85; const double leaf = s->len * (hangs ? 0.05 : 1.2);
    if (was && was->bough >= 0) { addLink(*T, ti, s, was->bough); T->boughs[s->bough].leaf += leaf; }
    else addBough(*T, ti, s, host->bough, host->bough >= 0 ? host->link : 0, host->bough >= 0 ? segT(s->a, host) : 0, 0, leaf, d());
    Bough& o = T->boughs[s->bough]; o.held |= q.held; o.hangs |= hangs;
  }
  if (!T->trunk.empty()) for (size_t i = 0; i < made.size(); i++) if (made[i] && proto.segs[i].plank) made[i]->host = T->trunk[0];
  const double fall = sp.shed * leafFall(c.clime), turn = sp.shed > 0.3 ? leafTurn(c.clime) : 0, wide = proto.spread * t.scale * t.wide; finishTimber(*T, wide * wide * 0.9, fall);
    TIMBERS.push_back(T);
  for (auto& q : proto.puffs) {
    const double shade = d.in(0.82, 1.18), gold = d.in(0.6, 1.4); (void)shade; (void)gold;   /* still drawn, so that the fruit after them stays where it was */
    const PuffLook look = puffLook(t.sp, t.variant, (size_t)(&q - proto.puffs.data())); Seg* s = made[q.seg]; if (!s) continue; Puff f; f.p = put(q.p); f.r = q.r * t.scale;
      f.on = s; f.t = q.t;
      f.leaf = sp.leaf; f.bare = fall; f.bark = bark;
    f.axis = q.axis; f.axis.applyAxisAngle({0, 1, 0}, t.yaw); f.flat = (float)q.flat; f.spin = (float)look.yaw; f.tint = treeTint(sp, t.tint, turn).scale(look.shade);
      c.puffs.push_back(f);
      if (fall > 0.7) continue;
    Blob b; b.p = f.p; b.r = f.r; b.on = s; b.t = q.t; segPt(s, q.t, b.home); addBlob(b);
  }
  const int fruit = t.sp == Sp::Banyan ? 14 : t.sp == Sp::Jungle && d() < 0.3 ? 6 : 0;
  for (int k = 0; k < fruit; k++) { const auto& q = proto.puffs[(size_t)(d() * proto.puffs.size())]; const double x = d.in(-0.5, 0.5), z = d.in(-0.5, 0.5);
    c.forage.push_back({put(q.p).add({x, -q.r * 0.6, z}), t.sp == Sp::Banyan ? Fo::Fig : Fo::Mango}); }
}
static Chunk* makeChunk(int cx, int cz) {
  static int serial = 0; auto* c = new Chunk{}; c->serial = ++serial; c->cx = cx; c->cz = cz; c->clime = climeAt((cx + 0.5) * CHUNK, (cz + 0.5) * CHUNK);
    c->trees = plantTrees(cx, cz); for (auto& t : c->trees) standTree(*c, t);
  Dice d(seedAt(cx, cz, 2)); double h, x, z; const double* w = c->clime.w; auto spot = [&](double steep) { x = (cx + d()) * CHUNK; z = (cz + d()) * CHUNK;
    return plantable(x, z, h, steep); };
  const int bushes = (int)(64 * (w[0] + w[1] * 0.75 + w[2] * 0.2 + w[3] + w[4] * 0.6 + w[5] * 0.35 + w[6] * 0.2));
  for (int i = 0; i < bushes; i++) {
    const double a = d(), b = d(), e = d(); if (!spot(0.7)) continue; const int kind = w[5] + w[6] > 0.5 ? (a < 0.5 ? 2 : 3) : c->clime.mean > 17 && a < 0.4 ? 1 : 0;
    Bush q{{x, h, z}, 0.5 + b * 0.9, 0, kind}; q.h = q.r * (kind == 2 ? 0.7 : 1.2) + 0.15 * e; c->bushes.push_back(q); addBush(q);
    if (kind == 0 && e < 0.35 && c->clime.mean < 20) for (int m = 0; m < 4; m++) { const double u = d.in(-0.7, 0.7), v = d.in(-0.7, 0.7), y = d.in(0.45, 0.8);
      c->forage.push_back({{x + u * q.r, h + q.h * y, z + v * q.r}, Fo::Berry}); }
  }
  const int stones = (int)(w[6] * 10 + w[5] * 4 + w[4] * 2.5 + 1.5 + smooth(60, 200, c->trees.empty() ? 0 : c->trees[0].p.y) * 5);
  for (int i = 0; i < stones; i++) {
    const double a = d(), b = d(), e = d() * 3, f = d() * 3, g = d() * 3; if (!spot(1.2)) continue; Boulder o; o.r = 0.5 + a * b * 2.6; o.cr = o.r * 0.93;
      o.c = {x, h + o.r * lerp(0.05, 0.3, e / 3), z}; o.hewn = true;
    o.q.setXYZ(e, f, g); o.qi = o.q; o.qi.invert(); o.oriented = true; c->rocks.push_back((int)BOULDERS.size()); addBoulder(o);
  }
  for (int i = 0; i < 60; i++) {   // pebbles and stones along the water's edge
    x = (cx + d()) * CHUNK; z = (cz + d()) * CHUNK; const double a = d(), e = d() * 3, f = d() * 3, g = d() * 3; const Water q = waterInfo(x, z); h = landH(x, z);
      if (q.kind == K::None || q.kind == K::Ocean || q.y - h < -0.7 || q.y - h > 0.35) continue;
    Boulder o; o.r = 0.08 + a * a * 0.32; o.cr = o.r * 0.93; o.c = {x, h + o.r * 0.25, z}; o.hewn = true; o.q.setXYZ(e, f, g); o.qi = o.q; o.qi.invert(); o.oriented = true;
      c->rocks.push_back((int)BOULDERS.size()); addBoulder(o); }
  auto herb = [&](Fo f, double chance) { if (d() < chance && spot(0.6)) c->forage.push_back({{x, h, z}, f}); };   // each medicine has its own country
  herb(Fo::Bitterleaf, 0.4 * w[0] + 0.25 * w[1]); herb(Fo::Turmeric, 0.3 * w[0] + 0.3 * w[1]); herb(Fo::Aloe, 0.5 * w[2] + 0.12 * w[1]);
    herb(Fo::Cinchona, 0.5 * w[3] + 0.06 * w[0]);
  herb(Fo::Yarrow, 0.45 * w[4] + 0.25 * w[5] + 0.35 * w[6]); if (w[5] + w[6] > 0.3) for (int i = 0; i < 3; i++) if (spot(0.7)) c->forage.push_back({{x, h + 0.04, z}, Fo::PineNut});
  chunks[ckey(cx, cz)] = c; return c;
}
std::vector<Forage*> forageNear(const V& p, double r) {
  std::vector<Forage*> o; const double reach = CHUNK / 2 + r + 8;
  for (Chunk* c : NEARBY) if (fabs((c->cx + 0.5) * CHUNK - p.x) < reach && fabs((c->cz + 0.5) * CHUNK - p.z) < reach) for (auto& f : c->forage) if (f.gone <= 0
    && f.p.distanceTo(p) < r) o.push_back(&f);
  return o;
}
void growForest(const V& at, bool all) {   // the innermost chunks are always there before anyone can touch them; the rest arrive one a frame
  const int x = (int)floor(at.x / CHUNK), z = (int)floor(at.z / CHUNK); bool made = false; NEARBY.clear();
  for (int ring = 0; ring <= 2; ring++) for (int i = -ring; i <= ring; i++) for (int j = -ring; j <= ring; j++) {
    if (std::max(abs(i), abs(j)) != ring) continue; Chunk* c = chunkAt(x + i, z + j); if (!c && (ring < 2 || all || !made)) { c = makeChunk(x + i, z + j); made = true; }
      if (c) NEARBY.push_back(c);
  }
}
