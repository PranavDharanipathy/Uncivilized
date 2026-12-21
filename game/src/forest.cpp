#include "forest.h"
#include "land.h"

std::vector<Chunk*> NEARBY; std::vector<Bush> BUSHES; std::vector<Timber*> TIMBERS; std::vector<Fallen> FALLEN; std::vector<float> FLEX(8, 0);

// ================================================================= elasticity
// Real green wood bends far less than this under a monkey. The stiffness is lowered so that the movement can be seen and felt; the ledger says so.
static const double E_BOUGH = 0.9e9, E_TRUNK = 0.45e9, WOOD = 780, GREEN_STRENGTH = 52e6, DEADWOOD = 0.035;
static const double TAPER = 5;   // a limb that thins to a fifth gives this much more than an even one: three times the integral of u^2 / (0.2 + 0.8u)^4, which is 5/3
static double inertia(double r) { return PI * r * r * r * r / 4; }
static int newSlot() { FLEX.insert(FLEX.end(), 8, 0); return (int)FLEX.size() / 8 - 1; }

static void addBough(Timber& T, int ti, Seg* s, int parent, double at, double from, double leaf, double dice) {
  Bough b{}; b.s = s; b.parent = parent; b.at = at; b.from = from; b.a0 = s->a; b.b0 = s->b; b.leaf = leaf; const double L = s->len * std::max(from, 1 - from), I = inertia(s->r);
  b.k = 3 * E_BOUGH * I / (L * L * L) / TAPER * (FAULT == Fault::SteelTrees ? 1000 : 1); b.m = std::max(0.8, WOOD * PI * s->r * s->r * L * 0.12 + leaf * 0.35);
  b.c = 2 * 0.07 * sqrt(b.k * b.m) + leaf * 0.5;   // wood damps little, leaves in air much more
  b.strength = dice < DEADWOOD ? GREEN_STRENGTH * 0.12 : GREEN_STRENGTH * (0.75 + 0.5 * fmod(dice * 17, 1));
  s->slot = newSlot(); s->bough = (int)T.boughs.size(); s->timber = ti; T.boughs.push_back(b);
}
static void finishTimber(Timber& T, double crown, double shed) {
  const V top = T.trunk.back()->b, base = T.trunk[0]->a; T.h = std::max(1.0, top.y - base.y); T.crown = crown; T.shed = shed; const double r = T.trunk[0]->r, I = inertia(r * 0.82);
  T.kTrunk = 3 * E_TRUNK * I / (T.h * T.h * T.h); T.mTrunk = 0.15 * WOOD * PI * r * r * T.h + crown * 1.2; T.kTwist = 0.4 * E_TRUNK * 2 * I / T.h; T.iTwist = T.mTrunk * 2.5;
  for (Seg* s : T.trunk) { T.rest.push_back(s->a); T.rest.push_back(s->b); if (s->slot < 0) s->slot = newSlot(); }
}
void initForest() {   // the island's trees were planted before anything could bend; find out what is joined to what
  std::vector<Seg*> roots; for (Seg* s : segs) if (s->kind == K::Trunk && !s->prev && s->next) roots.push_back(s);
  for (Seg* s : roots) { auto* T = new Timber{}; for (Seg* q = s; q; q = q->next) { T->trunk.push_back(q); q->timber = (int)TIMBERS.size(); } TIMBERS.push_back(T); }
  V q; const size_t n = segs.size();
  for (size_t i = 0; i < n; i++) {
    Seg* s = segs[i]; if (s->kind != K::Branch) continue; Seg* host = nullptr; double at = 0, from = 0; bool ends[2]{};
    for (int e = 0; e < 2; e++) {
      const V end = e ? s->b : s->a;
      for (Seg* o : query(end, 0.6)) {
        if (o == s || o->timber < 0 || (o->kind == K::Branch && o->bough < 0)) continue; const double t = segT(end, o); segPt(o, t, q);
          if (q.distanceTo(end) > o->r + 0.08) continue;
        ends[e] = true; if (!host) { host = o; at = t; from = e; }
      }
    }
    if (ends[0] && ends[1]) continue;   // a beam between two trees is held at both ends
    if (!host) for (Seg* o : query(s->c, 0.7)) {   // a bar carried in its middle by a short arm
      if (o == s || o->kind != K::Branch || o->bough < 0) continue; const double t = segT(o->b, s); segPt(s, t, q); if (q.distanceTo(o->b) < 0.35) { host = o; at = 1; from = t;
        break; }
    }
    if (!host) continue; Timber& T = *TIMBERS[host->timber]; const bool onBough = host->kind == K::Branch;
    if (!onBough) for (size_t k = 0; k < T.trunk.size(); k++) if (T.trunk[k] == host) { at = (k + at) / (double)T.trunk.size(); break; }
    addBough(T, host->timber, s, onBough ? host->bough : -1, at, from, s->len * 1.1, 0.5);
  }
  for (Timber* T : TIMBERS) finishTimber(*T, 18, 0);
  for (Seg* v : VINES) for (Seg* o : query(v->top, 0.5)) {
    if (o->kind != K::Branch || o->slot < 0) continue; const double t = segT(v->top, o); segPt(o, t, q); if (q.distanceTo(v->top) < 0.06) { v->host = o; v->hostT = t; break; }
  }
}
void hangLeaves(std::vector<Blob>& list) {
  V q; for (auto& b : list) { double bd = 2.4; for (Seg* s : query(b.p, 2.4)) {
    if (s->kind == K::Vine || s->slot < 0) continue; const double t = segT(b.p, s); segPt(s, t, q); const double d = q.distanceTo(b.p); if (d < bd) { bd = d; b.on = s; b.t = t;
      b.home = q; } } }
}
void loadSeg(Seg* s, double t, const V& f, double mass) {
  if (!s || s->timber < 0) return; Timber& T = *TIMBERS[s->timber]; T.awake = true; T.quiet = 0;
  if (s->bough < 0) { const double y = clamp((lerp(s->a.y, s->b.y, t) - T.rest[0].y) / T.h, 0, 1); T.load.addScaledVector({f.x, 0, f.z}, y * y); return; }
  Bough& b = T.boughs[s->bough]; const double far_ = std::max(b.from, 1 - b.from), u = (t - b.from) / (b.from > 0.5 ? -far_ : far_), sh = u < 0 ? u : pow(u, 1.5);
  b.load.addScaledVector(f, sh); b.added = std::max(b.added, mass * sh * sh);
}
double strainAt(const Seg* s, double t, double force) {
  if (!s || s->timber < 0 || s->bough < 0) return 0; const Timber& T = *TIMBERS[s->timber]; double worst = 0, arm = 0, at = t;
  for (int i = s->bough; i >= 0;) { const Bough& b = T.boughs[i]; arm += fabs(at - b.from) * b.s->len;
    worst = std::max(worst, force * arm * b.s->r / inertia(b.s->r) / b.strength); at = b.at; i = b.parent; }
  return worst;
}
void breakBough(Seg* s) {
  if (!s || s->bough < 0 || s->gone) return; Timber& T = *TIMBERS[s->timber]; std::vector<int> off{s->bough};
  // and all that grows from it
  for (size_t k = 0; k < off.size(); k++) for (int i = 0; i < (int)T.boughs.size(); i++) if (T.boughs[i].parent == off[k] && !T.boughs[i].s->gone) off.push_back(i);
  Fallen f; f.x = s->c; f.v = T.boughs[s->bough].v.clone().multiplyScalar(0.5); f.q.setFromUnitVectors({0, 1, 0}, s->ab.clone().normalize());
  f.w.x = (rnd() - 0.5) * 2; f.w.y = rnd() - 0.5; f.w.z = (rnd() - 0.5) * 2; f.len = s->len; f.r = s->r; f.mass = WOOD * PI * s->r * s->r * s->len * 0.5 + 2;
  static std::vector<Blob*> bl; blobsNear(s->c, s->len + 1.5, bl); Q inv = f.q; inv.invert();
  for (int i : off) {
    Seg* o = T.boughs[i].s; o->gone = true; FLEX[o->slot * 8 + 7] = 1; if (o->next) o->next->prev = nullptr; if (o->prev) o->prev->next = nullptr;
    for (Seg* v : VINES) if (v->host == o) { v->gone = true; v->moved = true; }
    for (Blob* b : bl) if (b->on == o && f.puffs.size() < 8) { Puff u; u.p = b->p.clone().sub(f.x).applyQuaternion(inv); u.r = b->r; u.tint = C(0x35702a); f.puffs.push_back(u); }
  }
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
  s->a = a; s->b = b; s->ab.subVectors(b, a); s->len2 = s->ab.lengthSq(); s->len = sqrt(s->len2); s->c = a.clone().add(b).multiplyScalar(0.5); float* f = &FLEX[s->slot * 8];
  f[0] = (float)(a.x - a0.x); f[1] = (float)(a.y - a0.y); f[2] = (float)(a.z - a0.z); f[4] = (float)(b.x - b0.x); f[5] = (float)(b.y - b0.y); f[6] = (float)(b.z - b0.z);
}
static void settle(Timber& T) {
  T.sway = T.swayV = T.load = V{}; T.twist = T.twistV = T.torque = 0; T.awake = false; for (size_t k = 0; k < T.trunk.size(); k++) {
    const V &a = T.rest[2 * k], &b = T.rest[2 * k + 1]; place(T.trunk[k], a, b, a, b); }
  for (auto& b : T.boughs) { b.d = b.v = b.load = V{}; b.added = 0; if (!b.s->gone) place(b.s, b.a0, b.b0, b.a0, b.b0); }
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
  Seg* s = b.s; V d0 = b.b0.clone().sub(b.a0), joint; const V joint0 = b.a0.clone().lerp(b.b0, b.from); const double rise = clamp((joint0.y - bend.base.y) / T.h, 0, 1);
  if (b.parent < 0) {
    const V c{bend.base.x + T.sway.x * rise * rise, 0, bend.base.z + T.sway.z * rise * rise}; joint = bend.turn(bend.at(joint0).sub(c), rise).add(c); d0 = bend.turn(d0, rise);
  } else {
    const Bough& o = T.boughs[b.parent]; V r0; r0.copy(o.a0).lerp(o.b0, b.at); segPt(o.s, b.at, joint); joint.add(joint0).sub(r0);
    Q turn; d0.applyQuaternion(turn.setFromUnitVectors(o.b0.clone().sub(o.a0).normalize(), o.s->ab.clone().normalize()));
  }
  const double ph = s->id * 1.7, flap = 1 + 0.35 * sin(gameTime * (2.1 + fmod(ph, 1.3)) + ph); V rel = wind.clone().multiplyScalar(flap).sub(b.v);
    const V pull = b.d.clone().multiplyScalar(b.k), ax = d0.clone().normalize();
  V F = rel.multiplyScalar(0.5 * 1.2 * 0.5 * b.leaf * grip * rel.length()).add(b.load).sub(pull).addScaledVector(b.v, -b.c); F.y -= wet * b.leaf * 0.9 * 9.81;
  b.v.addScaledVector(F, h / (b.m + b.added)); b.d.addScaledVector(b.v, h); b.d.addScaledVector(ax, -b.d.dot(ax)); b.v.addScaledVector(ax, -b.v.dot(ax));
  // once it can bend no further, the wood itself takes the rest of the load
  const double far_ = std::max(b.from, 1 - b.from), L = d0.length(), most = L * 0.45; b.borne.lerp(b.load, std::min(1.0, h * 12)); double bears = pull.length();
  if (b.d.length() > most) { b.d.setLength(most); b.v.multiplyScalar(0.4); bears = std::max(bears, b.borne.length()); }
  V dir = d0.clone().addScaledVector(b.d, (b.from > 0.5 ? -1 : 1) / far_); dir.multiplyScalar(L / dir.length()); const V a = joint.clone().addScaledVector(dir, -b.from);
    place(s, a, a.clone().add(dir), b.a0, b.b0);
  // what the limb carries goes on into what carries it, as a push and as a twist
  const double I = inertia(s->r), bending = bears * far_ * L * s->r / I, shear = b.twistLoad * s->r / (2 * I); b.stress = sqrt(bending * bending + 3 * shear * shear);
    b.twistLoad = 0;
  if (b.parent >= 0) {
    Bough& o = T.boughs[b.parent]; const double sh = pow(clamp(fabs(b.at - o.from) / std::max(o.from, 1 - o.from), 0, 1), 1.5); o.load.addScaledVector(pull, sh);
      o.added = std::max(o.added, b.added * sh * sh);
    V tq; tq.crossVectors(s->b.clone().sub(joint), pull); o.twistLoad += fabs(tq.dot(o.s->ab)) / o.s->len;
  } else {
    const V arm{s->b.x - bend.base.x, 0, s->b.z - bend.base.z}; T.load.addScaledVector({pull.x, 0, pull.z}, rise * rise); T.torque += (arm.z * pull.x - arm.x * pull.z) * rise;
  }
  b.load = V{}; b.added = 0;
}
static void bendTree(Timber& T, double h, const V& wind, double wet) {
  const double grip = (1 - T.shed * 0.9) / (1 + wind.length() * 0.06);   // leaves fold up as the wind rises, so the load grows slower than its square
  swayTrunk(T, h, wind, grip); const Bend bend(T);
  for (auto& b : T.boughs) if (!b.s->gone) bendBough(T, b, bend, h, wind, grip, wet);   // parents come before the limbs they carry
  for (auto& b : T.boughs) if (!b.s->gone && b.stress > b.strength) { breakBough(b.s); break; }
}
void bendTrees(double h, const V& at) {
  static std::vector<std::pair<Timber*, V>> live; static int tick = 0; static size_t known = 0;
  if (tick++ % 24 == 0 || known != TIMBERS.size()) {   // ten times a second: which trees are near enough to matter, and the wind each stands in
    live.clear(); known = TIMBERS.size();
    for (Timber* T : TIMBERS) {
      const V& p = T->rest[0]; const double d = hypot(p.x - at.x, p.z - at.z); V w; if (d < 30) { w = windAt({p.x, p.y + T->h * 0.75, p.z}); if (windScale > 0) T->awake = true; }
      if (T->awake && d < 75) live.push_back({T, w}); else if (T->awake) settle(*T);
    }
  }
  const double wet = std::max(WX.soaked * 0.4, WX.snow); bool slept = false;
  for (auto& [T, w] : live) {
    bendTree(*T, h, w, wet); if (w.lengthSq() > 0) continue;   // in still air a tree that has stopped moving is put to sleep
    double e = T->swayV.length(); for (auto& b : T->boughs) e = std::max(e, b.v.length()); T->quiet = e < 0.002 ? T->quiet + h : 0; if (T->quiet > 3) { settle(*T); slept = true; }
  }
  if (slept) live.erase(std::remove_if(live.begin(), live.end(), [](auto& q) { return !q.first->awake; }), live.end());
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
static uint32_t seedAt(int x, int z, int salt) { return (uint32_t)x * 73856093u ^ (uint32_t)z * 19349663u ^ (uint32_t)salt * 83492791u; }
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
int barkOf(Sp s) { switch (s) { case Sp::Teak: case Sp::Acacia: case Sp::Maple: return 0; case Sp::Spruce: return 2; default: return 1; } }
static void standTree(Chunk& c, const TreeAt& t) {
  const Proto& proto = protoOf(t.sp, t.variant); const Species& sp = SPECIES[(int)t.sp]; auto* T = new Timber{}; const int ti = (int)TIMBERS.size();
    std::vector<Seg*> made(proto.segs.size(), nullptr);
  Dice d(seedAt((int)(t.p.x * 10), (int)(t.p.z * 10), 3)); const double cy = cos(t.yaw), sy = sin(t.yaw);
  auto put = [&](const V& p) { return V{t.p.x + (p.x * cy + p.z * sy) * t.scale, t.p.y + p.y * t.scale, t.p.z + (p.z * cy - p.x * sy) * t.scale}; };
  for (size_t i = 0; i < proto.segs.size(); i++) {
    const ProtoSeg& q = proto.segs[i]; V a = put(q.a), b = put(q.b); const bool vine = q.kind == K::Vine; Seg* host = q.parent >= 0 ? made[q.parent] : nullptr;
    if (q.parent == -2) a.y = landH(a.x, a.z) - 0.35; if (vine) a.y = std::max(a.y, landH(a.x, a.z) + 1.1);
      if (b.distanceTo(a) < (vine ? 1.2 : 0.3) || b.y < landH(b.x, b.z) + 0.2) continue;
    if (q.parent >= 0 && !host) continue; Seg* s = made[i] = addSeg(a, b, q.r * (vine ? 1 : t.scale), q.kind); (vine ? c.vines : c.bark).push_back(s);
      if (!vine) c.barkKind.push_back(barkOf(t.sp));
    if (q.prev >= 0) { s->prev = made[q.prev]; made[q.prev]->next = s; } if (q.kind == K::Trunk && q.parent != -2) { T->trunk.push_back(s); s->timber = ti; }
    if (vine) { s->host = host; s->hostT = segT(s->b, host); }
    if (q.kind != K::Branch) continue; const bool onBough = host->kind == K::Branch;
    addBough(*T, ti, s, onBough ? host->bough : -1, onBough ? segT(s->a, host) : clamp((s->a.y - T->trunk[0]->a.y) / (t.scale * proto.h), 0, 1), 0, 1.2 * s->len, d());
  }
  const double fall = sp.shed * leafFall(c.clime), turn = sp.shed > 0.3 ? leafTurn(c.clime) : 0; finishTimber(*T, proto.spread * proto.spread * 0.9 * t.scale * t.scale, fall);
    TIMBERS.push_back(T);
  for (auto& q : proto.puffs) {
    const double shade = d.in(0.82, 1.18), gold = d.in(0.6, 1.4); Seg* s = made[q.seg]; if (!s) continue; Puff f; f.p = put(q.p); f.r = q.r * t.scale; f.on = s; f.t = q.t;
      f.leaf = sp.leaf; f.bare = fall; f.bark = barkOf(t.sp);
    f.tint = C(sp.green); f.tint.lerp(C(sp.autumn), clamp(turn * gold, 0, 1)).scale(shade); c.puffs.push_back(f); if (fall > 0.7) continue;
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
  const int bushes = (int)(30 * (w[0] + w[1] * 0.75 + w[2] * 0.35 + w[3] + w[4] * 0.6 + w[5] * 0.35 + w[6] * 0.2));
  for (int i = 0; i < bushes; i++) {
    const double a = d(), b = d(), e = d(); if (!spot(0.7)) continue; const int kind = w[5] + w[6] > 0.5 ? (a < 0.5 ? 2 : 3) : c->clime.mean > 17 && a < 0.4 ? 1 : 0;
    Bush q{{x, h, z}, 0.5 + b * 0.9, 0, kind}; q.h = q.r * (kind == 2 ? 0.7 : 1.2) + 0.15 * e; c->bushes.push_back(q); addBush(q);
    if (kind == 0 && e < 0.35 && c->clime.mean < 20) for (int m = 0; m < 4; m++) { const double u = d.in(-0.7, 0.7), v = d.in(-0.7, 0.7), y = d.in(0.45, 0.8);
      c->forage.push_back({{x + u * q.r, h + q.h * y, z + v * q.r}, Fo::Berry}); }
  }
  const int stones = (int)(w[6] * 10 + w[5] * 4 + w[4] * 2.5 + 1.5 + smooth(60, 200, c->trees.empty() ? 0 : c->trees[0].p.y) * 5);
  for (int i = 0; i < stones; i++) {
    const double a = d(), b = d(), e = d() * 3, f = d() * 3, g = d() * 3; if (!spot(1.2)) continue; Boulder o; o.r = 0.5 + a * b * 2.6; o.cr = o.r * 0.93;
      o.c = {x, h + o.r * 0.3, z};
    o.q.setXYZ(e, f, g); o.qi = o.q; o.qi.invert(); o.oriented = true; c->rocks.push_back((int)BOULDERS.size()); addBoulder(o);
  }
  for (int i = 0; i < 60; i++) {   // pebbles and stones along the water's edge
    x = (cx + d()) * CHUNK; z = (cz + d()) * CHUNK; const double a = d(), e = d() * 3, f = d() * 3, g = d() * 3; const Water q = waterInfo(x, z); h = landH(x, z);
      if (q.kind == K::None || q.kind == K::Ocean || q.y - h < -0.7 || q.y - h > 0.35) continue;
    Boulder o; o.r = 0.08 + a * a * 0.32; o.cr = o.r * 0.93; o.c = {x, h + o.r * 0.25, z}; o.q.setXYZ(e, f, g); o.qi = o.q; o.qi.invert(); o.oriented = true;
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
