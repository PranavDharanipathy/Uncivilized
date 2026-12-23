// Body frame: +Y spine (hips to head), -Z chest, +X right.
#include "player.h"
#include "audio.h"
#include "forest.h"
#include "game.h"
#include "heat.h"
#include "land.h"

static const V INV_IB{1 / 0.24, 1 / 0.075, 1 / 0.24}, up{0, 1, 0};
static const double BODY_VOL = 0.0072;   // m^3: floats, barely
Coll COLL[3] = {{{0, 0.36, -0.03}, 0.11, 0.2}, {{0, 0.12, 0}, 0.15, 0.45}, {{0, -0.19, 0.01}, 0.14, 0.35}};
Limb LIMBS[4] = {{"LH", -1, true, 0.8, {-0.16, 0.25, -0.02}}, {"RH", 1, true, 0.8, {0.16, 0.25, -0.02}}, {"LF", -1, false, 0.66, {-0.11, -0.24, 0}}, {"RF", 1, false,
    0.66, {0.11, -0.24, 0}}};
Player P; Input INP; Ground GP;
V head, camF{0, 0, -1}, camR{1, 0, 0}, camU{0, 1, 0}, camPos; Q camQ; double smSpeed = 0;
static double landSfxT = -9;
const char* modeName(Mode m) { static const char* n[] = {"ground", "air", "swing", "suspend", "climb", "swim", "down", "mount"}; return n[(int)m]; }

// ================================================================= rigid body
V& toWorld(const V& o, V& out) { V t = o; return out.copy(t.applyQuaternion(P.q)).add(P.x); }
static V invIw(const V& vec) {
  Q i = P.q; i.invert(); V o = vec; o.applyQuaternion(i);
  o.set(o.x * INV_IB.x, o.y * INV_IB.y, o.z * INV_IB.z); return o.applyQuaternion(P.q);
}
static void rotateBy(const V& th) {
  Q d; d.set(th.x * 0.5, th.y * 0.5, th.z * 0.5, 0).multiply(P.q);
  P.q.set(P.q.x + d.x, P.q.y + d.y, P.q.z + d.z, P.q.w + d.w).normalize();
}
static double corr = 0, vdt = 0;
// XPBD positional correction of body point pw along n by c; rs < 1 lets a joint's muscles absorb part of the torque
static double pbd(const V& pw, const V& n, double c, double alpha, double h, double rs = 1) {
  V r, a; r.subVectors(pw, P.x); a.crossVectors(r, n);
  double w = INV_M + rs * a.dot(invIw(a)), dl = c / (w + alpha / (h * h));
  P.x.addScaledVector(n, dl * INV_M); corr += fabs(dl * INV_M);
  V f = n; f.multiplyScalar(dl * rs); a.crossVectors(r, f); rotateBy(invIw(a)); return dl;
}
// The same correction as a damped spring (implicit, so it stays stable at any stiffness). n points the way the spring pulls.
static double pbdSpring(const V& pw, const V& n, double stretch, double k, double c, double h, double rs) {
  if (FAULT == Fault::StiffVine) k *= 40;
  V r, a, v; r.subVectors(pw, P.x); a.crossVectors(r, n); v.crossVectors(P.w, r).add(P.v);
  const double w = INV_M + rs * a.dot(invIw(a)), al = 1 / (k * h * h), g = c / (k * h), dl = std::max(0.0, (stretch - g * v.dot(n) * h) / ((1 + g) * w + al));
  P.x.addScaledVector(n, dl * INV_M); corr += fabs(dl * INV_M); V f = n; f.multiplyScalar(dl * rs); a.crossVectors(r, f); rotateBy(invIw(a)); return dl;
}
static void applyForceAt(const V& F, const V& pw, double h) { P.v.addScaledVector(F, h * INV_M); V r, a; r.subVectors(pw, P.x); a.crossVectors(r, F);
  P.w.addScaledVector(invIw(a), h); }
static void applyImpulseAt(const V& J, const V& pw) { P.v.addScaledVector(J, INV_M); V r, a; r.subVectors(pw, P.x); a.crossVectors(r, J); P.w.add(invIw(a)); }
static void pdTorque(const Q& qT, double kp, double kd, double h, double maxErr) {   // critically damped orientation servo
  Q i = P.q; i.invert(); Q a = qT; a.multiply(i); if (a.w < 0) a.set(-a.x, -a.y, -a.z, -a.w);
  double s = sqrt(1 - std::min(1.0, a.w * a.w)), ang = 2 * acos(clamp(a.w, -1, 1));
  V e; if (s > 1e-5) e.set(a.x / s, a.y / s, a.z / s).multiplyScalar(std::min(ang, maxErr));
  e.multiplyScalar(kp).addScaledVector(P.w, -kd); P.w.addScaledVector(e, h);
}
static Q basis(const V& a, const V& b, const V& c) { Q q; return q.setBasis(a, b, c); }

// ================================================================= grips
static double raySegT(const V& p1, const V& d1, const Seg* s) {
  V rr; rr.subVectors(p1, s->a); double a = d1.dot(d1), e = s->len2(), f = s->ab.dot(rr), c = d1.dot(rr), b = d1.dot(s->ab), den = a * e - b * b;
  double S1 = den > 1e-8 ? clamp((b * f - c * e) / den, 0, 1) : 0; return clamp((b * S1 + f) / e, 0, 1);
}
V& anchorOf(const Grip& g, const V& root, V& o) {
  if (g.surf) return o = g.p;
  V ax, nn; segPt(g.seg, g.t, ax); nn.subVectors(root, ax); nn.addScaledVector(g.seg->ab, -nn.dot(g.seg->ab) / g.seg->len2());
  double l = nn.length(); if (!l) l = 1; return o.copy(ax).addScaledVector(nn, g.seg->r * 0.9 / l);
}
V& gripNormal(const Grip& g, const V& root, V& o) {
  if (g.surf) return o = g.n;
  V ax; segPt(g.seg, g.t, ax); o.subVectors(root, ax); o.addScaledVector(g.seg->ab, -o.dot(g.seg->ab) / g.seg->len2()); return o.normalize();
}
static V& terrainClosest(const V& p, V& o) {
  V n; o = p; for (int k = 0; k < 4; k++) { double h = H(o.x, o.z); Hn(o.x, o.z, n); double f = (o.y - h) * n.y; o.addScaledVector(n, -f); }
  o.y = H(o.x, o.z); return o;
}
int nGrips() { int n = 0; for (auto& g : P.grips) n += g.has_value(); return n; }
V& limbRoot(int i, V& out) {   // the shoulders go with the chest: turned, one comes forward and the other goes back
  V o = LIMBS[i].o; if (LIMBS[i].arm && P.twist != 0) { const double c = cos(P.twist), s = sin(P.twist); o.set(o.x * c + o.z * s, o.y, o.z * c - o.x * s); }
  toWorld(o, out); return i == P.leanArm ? out.addScaledVector(camF, P.lean * 0.06) : out;
}
// One hand reaching turns the chest on the hips and pushes that shoulder out, as a stretching arm does; both hands reaching pull it straight again.
static void turnChest(double h) {
  int one = -1; for (int i = 0; i < 2; i++) if (INP.hold[i] && !P.grips[i] && !P.lost[i]) one = one < 0 ? i : 2;
  const bool go = one >= 0 && one < 2 && P.downT <= 0 && FAULT != Fault::StiffTorso; if (go) P.leanArm = one; const double k = std::min(1.0, h * 9);
  P.twist += ((go ? LIMBS[one].side * 35 * D2R : 0) - P.twist) * k; P.lean += ((go ? 1 : 0) - P.lean) * k; if (fabs(P.twist) < 1e-5) P.twist = 0;
}
static V heading() { Euler e; e.fromQ(P.gaze); return {-sin(e.y), 0, -cos(e.y)}; }
static int gripCentroid(int lo, int hi, V& o) {
  int k = 0; V s, r, p; for (int i = lo; i < hi; i++) { if (!P.grips[i]) continue; limbRoot(i, r); anchorOf(*P.grips[i], r, p); s.add(p); k++; }
  if (k) s.divideScalar(k); o = s; return k;
}
static bool barAxis(V& o) {   // horizontal axis of the branch the hands hold
  for (int i = 0; i < 2; i++) { auto& g = P.grips[i]; if (g && g->seg && g->seg->kind != K::Vine && !g->seg->vert) { o = g->seg->ab; o.y = 0;
    if (o.lengthSq() < 1e-4) return false; o.normalize(); return true; } }
  return false;
}
static void swingPivot(V& o) { for (auto& g : P.grips) if (g && g->seg && g->seg->kind == K::Vine) { o = g->seg->line->top; return; } gripCentroid(0, 4, o); }
// spine along `spine`, back toward `back`; when they are nearly parallel the last good twist is kept
static void holdPosture(const V& spine, const V& back, double kp, double h) {
  V b = back; b.addScaledVector(spine, -back.dot(spine)); if (b.lengthSq() > 0.12) P.twRef = b.normalize();
  b = P.twRef; b.addScaledVector(spine, -P.twRef.dot(spine));
  if (b.lengthSq() < 1e-4) { b.set(0, 0, 1).applyQuaternion(P.q); b.addScaledVector(spine, -b.dot(spine)); }
  b.normalize(); P.twRef = b; V a; a.crossVectors(spine, b); pdTorque(basis(a, spine, b), kp, 10, h, 1.0);
}
static void ropeUpdate(double h) {   // a held vine hangs from its top straight toward the limbs holding it
  V root;
  for (int i = 0; i < 4; i++) {
    auto& g = P.grips[i]; if (!g || !g->seg || g->seg->kind != K::Vine) continue; Seg* s = g->seg;
    if (s->line->step != AUDIT.steps) { s->line->step = AUDIT.steps; s->line->reach.set(0, 0, 0); s->line->roots = 0; } s->line->reach.add(limbRoot(i, root)); s->line->roots++;
  }
  for (auto& g : P.grips) {
    if (!g || !g->seg || g->seg->kind != K::Vine) continue; Seg* s = g->seg; if (!s->line->roots) continue;
    V d = s->line->reach; d.divideScalar(s->line->roots).sub(s->line->top); double D = d.length();
    if (D > 0.05) { d.divideScalar(D); setVineDir(s, d); }
    s->line->gripT = g->t; s->line->gripP = s->line->top.clone().addScaledVector(s->line->dir, std::min(D, (1 - g->t) * s->len + P.vineStretch)); s->line->held = true;
      s->line->roots = 0;
  }
}
OGrip findGrab(int i, bool assist, const V* nearP) {
  const Limb& l = LIMBS[i]; V root, pt, tmp; limbRoot(i, root);
  if (l.arm && P.held[i]) return {};
  const double reach = l.L + (assist && S.assist ? 0.34 : 0.14); OGrip best; double bs = 1e9;
  // an arm that already carries the body cannot reach as far behind the back as in front: the shoulder is in the way, until the body turns
  const V back = V{0, 0, 1}.applyQuaternion(P.q); const bool hung = P.mode == Mode::Climb || P.mode == Mode::Suspend || P.mode == Mode::Swing;
  auto armTo = [&](const V& p) { if (!l.arm || !hung || FAULT == Fault::StiffTorso) return reach; V t = p.clone().sub(root); const double L = t.length();
    return L > 1e-6 ? reach * (1 - 0.25 * smooth(0.45, 0.95, t.dot(back) / L)) : reach; };
  const V src = nearP ? *nearP : root; V ray = camF; ray.multiplyScalar(2.2);
  auto ang = [&](const V& p) { V t; t.subVectors(p, head); double L = t.length(); if (!L) L = 1; return acos(clamp(t.dot(camF) / L, -1, 1)); };
  auto holding = [&](Seg* s) { for (auto& g : P.grips) if (g && g->seg == s) return true; return false; };
  auto segGrip = [&](double sc, Seg* s, double t) { if (sc < bs) { bs = sc; Grip g; g.seg = s; g.t = t; best = g; } };
  auto surfGrip = [&](double sc, const V& p, const V& n, K k) { if (sc < bs) { bs = sc; Grip g; g.surf = true; g.p = p; g.n = n; g.kind = k; best = g; } };
  const bool leaping = P.leapT > 0 && P.v.lengthSq() > 4; V vd; if (leaping) vd = P.v.clone().normalize();
  auto &g0 = P.grips[0], &g1 = P.grips[1];
  // hanging from one branch by both hands: the feet swing up to that same branch
  Seg* hangBar = !l.arm && !nearP && g0 && g1 && g0->seg && g0->seg == g1->seg && !g0->seg->vert && !P.grips[2] && !P.grips[3] ? g0->seg : nullptr;
  for (Seg* s : query(root, reach + 2.5)) {
    if (P.leftT > 0 && std::find(P.leftSegs.begin(), P.leftSegs.end(), s) != P.leftSegs.end()) continue;
    const bool handSeg = !l.arm && ((g0 && g0->seg == s) || (g1 && g1->seg == s)), air = P.mode == Mode::Air && l.arm;
    const double same = (!nearP && l.arm && holding(s) ? 0.45 : 0) - (air && !s->vert ? 0.22 : 0) + (air && (s->kind == K::Trunk || s->kind == K::Palm) ? 0.3 : 0) - (handSeg
      && !nearP ? 1.0 : 0);
    double t = segT(src, s); segPt(s, t, pt); double d = root.distanceTo(pt) - s->r;
    // just after a leap, only what lies ahead. The next vine counts even when it is already at arm's length: waiting for it to be further off let it slip past the hand
    if (leaping && tmp.subVectors(pt, P.x).dot(vd) < (s->kind == K::Vine ? 0.0 : 0.5)) continue;
    if (hangBar && s != hangBar) continue;
    const double stub = (t < 0.03 && !s->prev) || (t > 0.97 && !s->next) ? 0.12 : 0;
    if (d < armTo(pt)) segGrip((l.arm && !nearP ? d + 0.5 * ang(pt) : d - 0.3 * (root.y - pt.y)) + (nearP ? pt.distanceTo(*nearP) * 1.5 : 0) + same + stub, s, t);
    if (l.arm && !nearP) { t = raySegT(head, ray, s); segPt(s, t, pt); d = root.distanceTo(pt) - s->r; if (d < armTo(pt)) segGrip(0.3 * d + 0.9 * ang(pt) - 0.25 + same, s, t); }
  }
  static std::vector<Boulder*> bl; boulderNear(root, reach + 0.5, bl); V n;
  for (Boulder* b : bl) {
    n.subVectors(src, b->c).normalize(); pt.copy(b->c).addScaledVector(n, boulderRad(*b, n) * 0.995); boulderSD(*b, pt, n); double d = root.distanceTo(pt);
    if (d < armTo(pt) && n.y < 0.92) surfGrip((l.arm && !nearP ? d + 0.5 * ang(pt) : d) + (nearP ? pt.distanceTo(*nearP) * 1.5 : 0) + 0.05, pt, n, K::Rock);
  }
  bool wall = false; if (const double sd = airSD(root, n, &wall); wall && sd < reach + 0.4 && n.y < 0.75) {   // the wall of a cave
    pt = src; for (int k = 0; k < 4; k++) pt.addScaledVector(n, -airSD(pt, n)); const double d = root.distanceTo(pt);
    if (d < armTo(pt) && n.y < 0.75) surfGrip((l.arm && !nearP ? d + 0.5 * ang(pt) : d) + (nearP ? pt.distanceTo(*nearP) * 1.5 : 0) + 0.08, pt, n, K::Cliff);
  }
  terrainClosest(src, pt); Hn(pt.x, pt.z, n); if (wall) n.y = 1;   // steep terrain is climbable rock
  if (n.y < 0.7) { double d = root.distanceTo(pt); if (d < armTo(pt)) surfGrip((l.arm && !nearP ? d + 0.5 * ang(pt) : d) + (nearP ? pt.distanceTo(*nearP) * 1.5 : 0) + 0.08,
      pt, n, K::Cliff); }
  if (hangBar && best && best->seg != hangBar) return {};
  return best;
}
Ground& groundProbe(const V& p0) {
  const V p = p0; V pt; const double hill = H(p.x, p.z); GP.y = floorAt(p); Hn(p.x, p.z, GP.n); GP.kind = K::Terrain; GP.seg = nullptr; GP.t = 0;
  if (GP.y < hill - 0.2) { airSD({p.x, GP.y + 0.1, p.z}, GP.n); if (GP.n.y < 0.6) GP.n = up; GP.kind = K::Rock; }
  for (Seg* s : query(p, 1.2)) {
    if (s->vert || s->kind == K::Vine || (s == P.ignoreSeg && P.ignoreT > 0)) continue;
    segPt(s, segT(p, s), pt); double dh = hypot(p.x - pt.x, p.z - pt.z);
    if (dh < s->cr + (P.onBranch ? 0.2 : 0.1) && pt.y < p.y + 0.05) {   // feet wrap round a branch, and hold on better once they are on it
      const double top = pt.y + s->cr; if (top <= GP.y) continue;
      GP.y = top; GP.n.copy(up).addScaledVector(s->ab, -s->ab.y / s->len2()).normalize(); GP.kind = K::Branch; GP.seg = s; GP.t = segT(p, s);
    }
  }
  if (Blob* b = nullptr; P.ignoreT <= 0) if (const double top = leafTop(p, &b); top > GP.y && FAULT != Fault::NoCanopy) {   // the matted twigs on top of a crown bear a monkey
    GP.y = top; GP.n = up; GP.kind = K::Canopy; GP.seg = b->on; GP.t = b->t; }
  static std::vector<Boulder*> bl; boulderNear(p, 0.2, bl);
  for (Boulder* b : bl) { double top = boulderTop(*b, p.x, p.z); if (top > GP.y && top < p.y + 0.1) { GP.y = top; boulderSD(*b, {p.x, top, p.z}, GP.n); GP.kind = K::Rock;
    GP.seg = nullptr; } }
  return GP;
}

// ================================================================= spawn, head & gaze
static Q neckFrame() { Q b, o = P.q; b.setFromAxisAngle({1, 0, 0}, P.quad * 83 * D2R * (1 - 0.85 * P.rear)); return o.multiply(b); }
void spawn(const V& pos, double yaw, double pitch, const std::vector<SpawnGrip>& grips) {
  const bool quad = grips.empty();
  P.x = pos; P.v.set(0, 0, 0); P.w.set(0, 0, 0); P.facing = yaw; P.quad = quad ? 1 : 0; P.rear = 0;
  if (quad) { V a = V{-sin(yaw), 0.25, -cos(yaw)}.normalize(), b = V{0, 1, 0}.addScaledVector(a, -a.y).normalize(), c; c.crossVectors(a, b); P.q.setBasis(c, a, b);
    } else P.q.setYXZ(0, yaw, 0);
  P.gaze.setYXZ(pitch, yaw, 0); P.rel = neckFrame().invert().multiply(P.gaze);
  for (int i = 0; i < 4; i++) { P.grips[i].reset(); P.pending[i].reset(); P.latch[i] = P.tog[i] = P.relatch[i] = false; P.limbCd[i] = P.transit[i] = 0; LIMBS[i].init = false; }
  for (auto& g : grips) { Grip n; n.seg = g.seg; n.t = g.t; P.grips[g.limb] = n; P.latch[g.limb] = true; }
  P.mountSeg = nullptr; P.coyote = P.jumpBuf = 0; P.cooldown = 0.15;
    P.slipT = P.downT = P.airT = P.impact = P.ignoreT = P.leftT = P.leapT = P.kickT = P.landDip = 0; P.oxy = 1;
  P.mode = quad ? Mode::Ground : Mode::Swing; P.lastEnd = P.x; AUDIT.spawns++; ev("spawn");
}
static double easeTo(double v, double lim, double dt) { return fabs(v) <= lim ? v : sgn(v) * (lim + (fabs(v) - lim) * exp(-6 * dt)); }   // never snap the view to a limit
void updateGaze(double yawD, double pitD, double rollD, bool level, double dt) {
  Q nf = neckFrame(); P.turnT = fabs(yawD) > 1e-6 ? 0.25 : std::max(0.0, P.turnT - dt); if (P.mode != Mode::Swing) P.unwind = false;
  const bool dragged = FAULT == Fault::ClimbTilt && P.mode == Mode::Climb;   // the old bug: the body pulled the view off the trunk, so "up" was no longer up
  const bool tumbling = P.mode == Mode::Air && P.tumbling;   // thrown off a hold, the head goes with the body
  if (P.mode != Mode::Swing && P.mode != Mode::Suspend && !dragged && !tumbling) {
    // On your feet, in the air, swimming or climbing, only you move the view: the body turns and tilts underneath it. Roll always returns to level.
    Euler e; e.fromQ(P.gaze); e.y += yawD; e.x = easeTo(e.x + pitD, 1.5, 1e3); e.z = rollD ? clamp(e.z + rollD, -0.6, 0.6) : e.z * exp(-dt * (level ? 14 : 7));
    if (FAULT == Fault::Flip && P.mode == Mode::Air) e.z += 6 * dt;   // the old "every jump is a somersault" bug
    if (FAULT == Fault::LookDrift && P.v.length() > 1) e.x -= 0.12 * dt;   // the old bug: moving about tilted the view
    P.gaze.setYXZ(e.x, e.y, e.z); Q i = nf; P.rel = i.invert().multiply(P.gaze);
  } else {
    // Hanging: the view belongs to the swinging body, steadied by eyes and neck, and really does go upside down.
    Q gc = nf; gc.multiply(P.rel); Q ig = P.gaze; ig.invert(); Q a = gc; a.multiply(ig); if (a.w < 0) a.set(-a.x, -a.y, -a.z, -a.w);
    Q b; b.set(0, a.y, 0, a.w).normalize(); a.multiply(b.invert()); b.identity().slerp(a, 1 - S.stab); P.gaze.premultiply(b).normalize();
    if (P.unwind) P.gaze.premultiply(a.setFromAxisAngle(up, P.w.y * dt));   /* the arms turn the body, and the head with it */
    V ax = V{0, 1, 0}.applyQuaternion(nf); P.gaze.premultiply(a.setFromAxisAngle(ax, yawD)); P.gaze.multiply(a.setFromAxisAngle({1, 0, 0}, pitD));
    V f = V{0, 0, -1}.applyQuaternion(P.gaze), r = V{1, 0, 0}.applyQuaternion(P.gaze), c; c.crossVectors(f, up);
    const double upright = smooth(-0.1, 0.5, ax.y);   // upside down, "level" means level with your own body; pulling to the horizon would wedge the view sideways
    if (c.lengthSq() > 0.02 && !level) { c.normalize(); V e; e.crossVectors(r, c);
      P.gaze.premultiply(a.setFromAxisAngle(f, atan2(e.dot(f), r.dot(c)) * std::min(1.0, dt * 5 * upright))); }   // righting reflex
    a = nf; a.invert().multiply(P.gaze); Euler eu; eu.fromQ(a);   // neck limits
    eu.y = easeTo(eu.y, 1.75, dt); eu.x = easeTo(eu.x, 1.35, dt); eu.z = easeTo(eu.z + rollD, 0.6, dt); eu.z *= exp(-dt * (level ? 8 : 5 * (1 - upright)));
    P.rel.setYXZ(eu.x, eu.y, eu.z); P.gaze = nf; P.gaze.multiply(P.rel).normalize();
  }
  camF = V{0, 0, -1}.applyQuaternion(P.gaze); camR = V{1, 0, 0}.applyQuaternion(P.gaze); camU = V{0, 1, 0}.applyQuaternion(P.gaze);
}
// movement direction on a surface with normal n, relative to where you look
static void moveOnPlane(const V& n, double lx, double ly, V& out, bool preferUp) {
  V a = camF, b = camU, c, e = camR; a.addScaledVector(n, -camF.dot(n)); b.addScaledVector(n, -camU.dot(n)); e.addScaledVector(n, -camR.dot(n));
  const double into = fabs(camF.dot(n)), k = preferUp ? smooth(0.3, 0.75, into) : smooth(0.82, 0.97, into);
  if (a.lengthSq() > 1e-6) a.normalize(); if (b.lengthSq() > 1e-6) b.normalize(); if (e.lengthSq() > 1e-6) e.normalize();
  c = a; c.multiplyScalar(1 - k).addScaledVector(b, k * (camF.dot(n) < 0 || preferUp ? 1 : -1)); if (c.lengthSq() > 1e-6) c.normalize();
  out.copy(c).multiplyScalar(ly).addScaledVector(e, lx);
}
// On a trunk, forward means where the eyes are going. Looking up it is up the wood, looking well down it is down the wood, however far round the trunk the head is
// turned; only a level look past the trunk takes the body round it. Sideways is always round.
static void moveOnWood(const V& n, const V& axis, double lx, double ly, V& out) {
  moveOnPlane(n, lx, ly, out, true); if (FAULT == Fault::Spiral) return;
  V side = camR, fwd; side.addScaledVector(n, -camR.dot(n)); side.addScaledVector(axis, -side.dot(axis)); if (side.lengthSq() > 1e-6) side.normalize();
  const double tilt = camF.dot(axis), along = smooth(0.12, 0.38, fabs(tilt)); moveOnPlane(n, 0, 1, fwd, true);
  fwd.multiplyScalar(1 - along).addScaledVector(axis, along * (tilt > 0 || fwd.dot(axis) > 0.5 ? 1 : -1)); if (fwd.lengthSq() > 1e-6) fwd.normalize();
  out.copy(fwd).multiplyScalar(ly).addScaledVector(side, lx);
}

// ================================================================= contacts
struct Contact { V p, n; double l, vin, mu, e; K kind; };
static std::vector<Contact> contacts;
static double contactVin(const V& p, const V& n) { V r, v; r.subVectors(p, P.x); v.crossVectors(P.w, r).add(P.v); return v.dot(n); }
// Skin on bark. Skin sliding on flat cork: 0.76 (r-body B; ledger skin-bark). Bark is not flat: its ridges stop the skin like small steps, which adds the slope of
// the steps to the angle at which it slides (Patton's law for rough joints). The 15 degrees are tuned, not measured.
constexpr double SKIN_BARK = 0.76, BARK_STEP = 15 * D2R;
static void collide(double h) {
  V cw, n, e, d, pt; static std::vector<Boulder*> bl;
  auto hit = [&](const V& nn, double r, double depth, double mu, double rest, K kind) {
    e.copy(cw).addScaledVector(nn, -r); double vin = contactVin(e, nn);
    const double push = std::min(depth, (std::max(0.0, -vin) + 2.0) * h);   // stop what is moving in, but never fire an overlapping body out
    double l = pbd(e, nn, push, 0, h); contacts.push_back({e, nn, l, vin, mu, rest, kind}); };
  for (auto& c : COLL) {
    toWorld(c.o, cw); double gy = H(cw.x, cw.z); Hn(cw.x, cw.z, n); double sd = (cw.y - gy) * n.y - c.r;
    bool wall = false; if (wideWorld) { sd = airSD(cw, n, &wall) - c.r; }
    if (sd < 0) { hit(n, c.r, -sd, P.slipT > 0 ? 0.08 : P.inWater ? 0.25 : 0.9, 0.12, wall ? K::Rock : K::Ground); auto& ct = contacts.back();
      if (ct.vin < -6) ct.kind = matAt(cw.x, cw.z); toWorld(c.o, cw); }
    for (Seg* s : query(cw, c.r + 1.2)) {
      if (s->kind == K::Vine || (s == P.ignoreSeg && P.ignoreT > 0) || cw.distanceTo(s->c()) > s->rad() + c.r + 0.2) continue;
      const double st = segT(cw, s); segPt(s, st, pt); d.subVectors(cw, pt); double D = d.length(), md = s->cr + c.r;
      // a trunk is as thick to the body as it looks, foot and all
      if (s->r > 0.1 && D < 2.1 * s->r + c.r && FAULT != Fault::SeeThrough) md = std::max(md, woodR(s, st, cw) * 0.98 + c.r);
      // a thin twig bends out of the way rather than stopping you
      if (D < md && D > 1e-5) { d.divideScalar(D); const bool twig = s->bough >= 0 && s->r < 0.07 && FAULT != Fault::NoBrush;
        static const double rough = tan(atan(SKIN_BARK) + BARK_STEP);
        hit(d, c.r, (md - D) * (twig ? 0.2 : 1), twig || FAULT == Fault::SlickBark ? 0.8 : rough, 0.05, K::Wood); loadSeg(s, st,
          d.clone().multiplyScalar(-contacts.back().l / (h * h) - (twig ? (md - D) * 2600 : 0)), MASS * 0.4); toWorld(c.o, cw); }
    }
    boulderNear(cw, c.r + 0.3, bl);
    for (Boulder* b : bl) { double sdb = boulderSD(*b, cw, d) - c.r; if (sdb < 0) { hit(d, c.r, -sdb, 0.8, 0.1, K::Rock); toWorld(c.o, cw); } }
  }
  auto bound = [&](double& x, double c) { if (fabs(x - c) > 340) { double dd = c + sgn(x - c) * 340 - x; x += dd; corr += fabs(dd); } };
  if (!wideWorld) { bound(P.x.x, IC.x); bound(P.x.z, IC.z); return; }
  auto edge = [&](double& x, double lo, double hi) { const double q = clamp(x, lo, hi); corr += fabs(q - x); x = q; }; edge(P.x.x, LAND.x0 + 40, LAND.x0 + LAND.size - 40);
    edge(P.x.z, LAND.z0 + 40, LAND.z0 + LAND.size - 40);
}

// ================================================================= hand-over-hand & climbing limbs
static bool junction(Grip& g, int i, const V& mv) {   // at the end of a branch, cross onto the one that joins there
  if (!(g.t > 0.99 || g.t < 0.01)) return false;
  if (g.t > 0.99 && g.seg->next && mv.dot(g.seg->ab) > 0) { g.seg = g.seg->next; g.t = 0.02; return true; }   // the same limb goes on
  if (g.t < 0.01 && g.seg->prev && mv.dot(g.seg->ab) < 0) { g.seg = g.seg->prev; g.t = 0.98; return true; }
  V jp, je; segPt(g.seg, g.t, jp); Seg* bj = nullptr; double bt = 0, bd = 0.3;
  for (Seg* s2 : query(jp, 0.6)) {
    if (s2 == g.seg || s2->vert || s2->kind == K::Vine) continue;
    double t2 = segT(jp, s2); segPt(s2, t2, je); double dj = je.distanceTo(jp) - s2->r;
    if (dj < bd && t2 > 0.02 && t2 < 0.98 && fabs(mv.dot(s2->ab)) / s2->len > 0.45) { bd = dj; bj = s2; bt = t2; }
  }
  if (!bj) return false; g.seg = bj; g.t = bt; ev("junction", bj->label(), "", i); return true;
}
static void shimmy(double h, double mag, const V& mv) {
  if (mag < 0.08) return; const double sp = (INP.sprint ? 2.4 : 1.6) * mag; V root, t, e, d;
  for (int i = 0; i < 4; i++) {
    auto& g = P.grips[i]; if (!g || !g->seg || g->seg->vert) continue;
    limbRoot(i, root); t.copy(root).addScaledVector(mv, LIMBS[i].L * 0.9); double tt = segT(t, g->seg), md = sp * h / g->seg->len; g->t += clamp(tt - g->t, -md, md);
      junction(*g, i, mv);
  }
  if (nGrips() >= 2) for (int i = 0; i < 4; i++) {
    auto& g = P.grips[i]; if (!g || INP.src[i]) continue; limbRoot(i, root); anchorOf(*g, root, e); d.subVectors(e, root);
    if (d.length() > LIMBS[i].L * 0.96 && d.dot(mv) < -0.15) { g.reset(); P.limbCd[i] = 0.35; ev("release", "auto", "", i); }
  }
}
static void letGoAll() { for (int i = 0; i < 4; i++) { P.grips[i].reset(); P.pending[i].reset(); P.relatch[i] = true; } }
static bool anySegGrip() { for (auto& g : P.grips) if (g && g->seg) return true; return false; }
constexpr double CLING = 0.5;   // how hard one planted hand or foot resists sliding round the wood, as a share of body weight
static bool sameWood(const Seg* a, const Seg* b) { return a && b && (a == b || a->next == b || a->prev == b); }
// The wood being climbed is the one most limbs are on, unless the eyes follow another that is held as well: that is how you choose at a fork.
static bool atFork(const Seg* arm) {   // another limb is at the very end of the trunk this arm grows from
  for (auto& q : P.grips) if (q && q->seg && q->seg != arm && q->seg->vert && !q->seg->next && q->t > 0.85) return true; return false; }
// A plank root is a wall that leads up to its trunk. Climbing it, the trunk beside you is the wood you are going up.
static bool onPlank(const Seg* s) { return FAULT != Fault::Spiral && s && s->host && s->kind != K::Vine; }
static Seg* trunkBeside(Seg* rail) {
  Seg* s = rail->host; if (!s || s->gone) return nullptr; while (s->next && segT(P.x, s) > 0.99) s = s->next; V p; segPt(s, segT(P.x, s), p);
    return p.distanceTo(P.x) < s->r + 1.0 ? s : nullptr; }
static Seg* climbedWood() {
  Seg* best = nullptr; double bs = -1e9;
  for (auto& g : P.grips) if (g && g->seg && g->seg->kind != K::Vine && (g->seg->vert || (FAULT != Fault::Spiral && fabs(g->seg->ab.y) > 0.3 * g->seg->len && atFork(g->seg)))) {
    Seg* s = g->seg; if (FAULT == Fault::Spiral) return s; double n = 0;
    for (auto& q : P.grips) if (q && sameWood(q->seg, s)) n++;
    const double sc = n + 4 * camF.dot(s->ab) / s->len * sgn(s->ab.y) + s->r * 0.5; if (sc > bs) { bs = sc; best = s; } }
  if (onPlank(best)) if (Seg* s = trunkBeside(best)) return s;
  return best;
}
// A branch beside the way up is a rung, not an anchor. Once the shoulder has come level with it the limb steps on, back to the wood being climbed, instead of
// holding the body there and turning it round the branch. A hold you are looking at is kept: that is how you ask to stay on it.
static bool stepPast(int i, const Grip& g, Seg* wood, const V& mv, const V& root, const V& hold) {
  const bool wall = onPlank(g.seg); if (!wood || FAULT == Fault::Spiral || sameWood(g.seg, wood) || nGrips() < (wall ? 2 : 3)) return false;
    const double L = LIMBS[i].L, up_ = mv.dot(wood->ab) / wood->len;
  if (fabs(up_) < 0.6) return false; V d = hold, look; d.sub(root); look.subVectors(hold, head).normalize();
  if (!wall && d.dot(mv) > (i < 2 ? 0.3 : -0.35) * L && d.length() < L * 0.98) return false; if (!wall && look.dot(camF) > 0.94 && d.length() < L) return false;
  V to = root; to.addScaledVector(mv, L * (i < 2 ? 0.55 : 0.2)); Seg* s = wood; double t = segT(to, s);
  if (up_ > 0 && t > 0.9 && !s->next) return false;   // the way up has run out here: the arm of the fork is the way on
  if (t > 0.99 && s->next) { s = s->next; t = segT(to, s); } else if (t < 0.01 && s->prev) { s = s->prev; t = segT(to, s); }
  V p; segPt(s, t, p); if (p.distanceTo(root) - s->r > L + 0.2) return false; Grip n; n.seg = s; n.t = t; P.pending[i] = n; P.transit[i] = 0.14; return true;
}
// Where the wood being climbed ends in a fork, a limb reaches on to whichever arm of the fork you are looking along, one limb at a time.
static bool stepFork(int i, const Grip& g, const V& mv, const V& root) {
  if (FAULT == Fault::Spiral || nGrips() < 3 || !g.seg) return false; Seg* s = g.seg; const double go = mv.dot(s->ab) / s->len;
  if (go < 0.6 || g.t < 0.93 || s->next) return false; V tip, p, mid, dir; segPt(s, 1, tip); Seg* best = nullptr; double bs = 0.1, bt = 0; const double L = LIMBS[i].L;
  for (Seg* o : query(tip, 1.0)) {
    if (o == s || o->kind == K::Vine || o->r < 0.05 || o->r > s->r * 1.6) continue; const double t0 = segT(tip, o); segPt(o, t0, p);
      if (p.distanceTo(tip) > s->r + o->r + 0.15) continue;
    for (const double way : {1.0, -1.0}) {   // both ways along the arm, if there is wood that way
      const double t = t0 + way * 0.3 / o->len; if (t < 0 || t > 1) continue; segPt(o, t, mid); if (mid.distanceTo(root) - o->r > L + 0.15) continue;
      dir.copy(o->ab).multiplyScalar(way / o->len); const double sc = camF.dot(dir) + 0.4 * dir.dot(mv); if (dir.dot(mv) > 0.05 && sc > bs) { bs = sc; best = o; bt = t; } }
  }
  if (!best) return false; Grip n; n.seg = best; n.t = bt; P.pending[i] = n; P.transit[i] = 0.14; return true;
}
static void climbLimbs(double h, const V& mv, double mag, double spd, Seg* wood) {
  int inTransit = 0; for (double t : P.transit) if (t > 0) inTransit++; V root, t, e, d;
  for (int i = 0; i < 4; i++) {
    auto& g = P.grips[i]; if (!g) continue; limbRoot(i, root); const double L = LIMBS[i].L;
    if (g->seg) {
      Seg* s = g->seg;
      if (mag > 0.05) {
        t.copy(root).addScaledVector(mv, L * 0.9); double tt = segT(t, s), md = spd * 1.25 * h / s->len, ph = sin(P.climbPhase + (i == 0 || i == 3 ? 0 : PI)) * 0.5 + 0.5;
          g->t += clamp(tt - g->t, -md, md) * (0.4 + ph);
        if (g->t > 0.995 && s->next && mv.dot(s->ab) > 0) { g->seg = s->next; g->t = 0.01; } else if (g->t < 0.005 && s->prev && mv.dot(s->ab) < 0) { g->seg = s->prev;
          g->t = 0.99; }
      }
      anchorOf(*g, root, e); d.subVectors(e, root);
      if (mag > 0.1 && inTransit == 0 && (stepPast(i, *g, wood, mv, root, e) || (wood && stepFork(i, *g, mv, root)))) { g.reset(); inTransit++; ev("step", "", "", i); continue; }
      if (d.length() > L + 0.42) { g.reset(); ev("release", "auto", "", i); }
    } else {   // rock: step a trailing limb forward while at least two others stay planted
      anchorOf(*g, root, e); d.subVectors(e, root); double dist = d.length();
      if (mag > 0.1 && inTransit == 0 && stepPast(i, *g, wood, mv, root, e)) { g.reset(); inTransit++; ev("step", "", "", i); continue; }   // off the rock, on to the tree
      if (mag > 0.1 && inTransit == 0 && nGrips() >= 3 && (d.dot(mv) < -0.15 * L || dist > 0.9 * L)) {
        V target = root; target.addScaledVector(mv, L * 0.55); OGrip ng = findGrab(i, true, &target);
        if (ng && ng->surf && ng->p.distanceTo(g->p) > 0.08) { g.reset(); P.transit[i] = 0.14; P.pending[i] = ng; inTransit++; }
      } else if (dist > L + 0.25) { g.reset(); ev("release", "auto", "", i); }
    }
  }
  for (int i = 0; i < 4; i++) if (P.pending[i] && P.transit[i] <= 0) { if (INP.hold[i] && !P.relatch[i]) P.grips[i] = P.pending[i]; P.pending[i].reset(); }
  if (mag > 0.3 && mv.y > 0.5 && !anySegGrip()) {   // pull over the top when the way up runs out
    t.copy(P.x).addScaledVector(mv, 0.5).add({0, 1.0, 0}); Ground& g = groundProbe(t);
    if (g.n.y > 0.8 && g.y < P.x.y + 0.9 && g.y > P.x.y - 0.2) { letGoAll(); P.leftT = 0.3; P.cooldown = 0.35;
      double vy = clamp(sqrt(2 * G * std::max(0.05, g.y + 0.45 - P.x.y)), 1.2, 3.6); P.v.set(mv.x * 1.4, vy, mv.z * 1.4); ev("mantle"); }
  }
  if (!anySegGrip()) { Ground& g = groundProbe(P.x); if (g.kind == K::Rock && g.n.y > 0.8 && P.x.y - g.y < 0.5) { letGoAll(); P.cooldown = 0.3; ev("topout"); }
    }   // topped out: stand up
}

// ================================================================= the step, split into its phases
static void gripPhase(double h) {
  for (int i = 0; i < 4; i++) {
    auto& gr = P.grips[i]; if (i < 2 && P.held[i]) { gr.reset(); continue; } if (P.lost[i]) { gr.reset(); continue; }
    // a hurt hand cannot hold on for long
    if (gr && !P.stamInf && P.arm[i] < 0.5 && rnd() < h * (0.5 - P.arm[i]) * 0.9) { gr.reset(); P.limbCd[i] = 0.8; ev("grip_fail", "wounded", "", i); continue; }
    if (!INP.hold[i]) P.relatch[i] = false;
    if (!INP.hold[i] || INP.release) { if (gr) { gr.reset(); AU.release(); ev("release", "", "", i); } continue; }
    if (!gr && !P.relatch[i] && !P.pending[i] && P.cooldown <= 0 && P.limbCd[i] <= 0 && P.transit[i] <= 0 && !(i < 2 && P.handLock[i])) {
      OGrip ng = findGrab(i, true);
      if (ng) { gr = ng; AU.grip(ng->mat(), 0.5 + P.v.length() * 0.15); rumble(0.25, 0.5, 60); ev("grab", ng->seg ? ng->seg->label() : kname(ng->kind), kname(ng->mat()), i); }
    }
  }
  for (int i = 0; i < 4; i++) if (P.pending[i] && P.transit[i] <= 0) { if (INP.hold[i] && !P.grips[i] && !P.relatch[i]) { P.grips[i] = P.pending[i];
    AU.grip(P.pending[i]->mat(), 0.35); } P.pending[i].reset(); }
  if (!P.stamInf && P.stam <= 0) for (int i = 0; i < 4; i++) if (P.grips[i] && rnd() < h * 1.5) { P.grips[i].reset(); P.limbCd[i] = 1.2; ev("grip_fail", "", "", i); }
  if (INP.release) P.cooldown = 0.3;
}
static double faceDy(); static V facingDir(); static void standUp(const V& nose, const V& upDir, double kp, double kd, double h, double maxErr);
// High on a trunk and looking up: the top of the crown overhead, which you can push up through and come out on.
static Seg* crownAbove(V& at) {
  if (camF.y < 0.5) return nullptr; Seg* hold = nullptr; for (auto& g : P.grips) if (g && g->seg && g->seg->vert && g->seg->kind != K::Vine) hold = g->seg;
    if (!hold) return nullptr;
  static std::vector<Blob*> near_; blobsNear(P.x.clone().add({0, 1.6, 0}), 0.9, near_); double best = P.x.y + 0.5;
  for (Blob* b : near_) { if (b->r < BEARS) continue; const double top = b->p.y + b->r * 0.47; if (top > best && top < P.x.y + 4.4 && hypot(b->p.x - P.x.x,
    b->p.z - P.x.z) < b->r * 0.9) { best = top; at = {lerp(P.x.x, b->p.x, 0.5), top, lerp(P.x.z, b->p.z, 0.5)}; } }
  // not while there is more tree above
  if (best <= P.x.y + 0.5) return nullptr; for (Blob* b : near_) if (b->r >= BEARS && b->p.y + b->r * 0.47 > best + 1) return nullptr; return hold;
}
// Which branch would a pull-up put you on? The one you hang from when you look up, or the one you look at while on a trunk.
Seg* mountTarget() {
  if (P.held[0] && P.held[1]) return nullptr;
  Seg* bar = nullptr; bool trunk = false; for (int i = 0; i < 4; i++) { auto& g = P.grips[i]; if (!g || !g->seg) continue;
    if (g->seg->vert && g->seg->kind != K::Vine) trunk = true; else if (i < 2 && g->seg->kind != K::Vine) bar = g->seg; }
  if (bar && !trunk) return camF.y > 0.6 ? bar : nullptr;
  if (!trunk) return nullptr; V top; if (Seg* s = crownAbove(top)) return s;
  Seg* best = nullptr; double bs = 0.5; V ray = camF, pt, d; ray.multiplyScalar(2.2);
  for (Seg* s : query(P.x, 2)) {
    if (s->vert || s->kind == K::Vine || s->len < 1) continue;
    segPt(s, std::max(raySegT(head, ray, s), std::min(0.9, 0.7 / s->len)), pt); d.subVectors(pt, head); const double L = d.length();
      if (L > 1.9 || pt.y < P.x.y - 1 || pt.y > P.x.y + 1.4) continue;
    const double a = acos(clamp(d.dot(camF) / std::max(L, 1e-6), -1, 1)); if (a < bs) { bs = a; best = s; }
  }
  return best;
}
static bool startMount() {
  if (FAULT == Fault::NoMount) return false;
  Seg* s = mountTarget(); if (!s) return false;
  V crown; const bool out = s->vert && crownAbove(crown) == s;
  V ax = s->ab, pt, look = head; ax.normalize(); look.addScaledVector(camF, 0.8); const double keep = std::min(0.45, 0.7 / s->len);
    segPt(s, clamp(segT(nGrips() && P.mode == Mode::Climb ? look : P.x, s), keep, 1 - keep), pt);
  V side; side.subVectors(P.x, pt); side.y = 0; side.addScaledVector(ax, -side.dot(ax)); if (side.length() < 0.08) { side.crossVectors(ax, up);
    if (side.dot(camF) > 0) side.negate(); } side.y = 0; side.normalize();
  if (out) { pt = crown; pt.y -= s->cr; }
  for (auto& g : P.grips) g.reset(); for (int i = 0; i < 4; i++) { P.latch[i] = P.tog[i] = false; P.relatch[i] = true; }
  P.mountSeg = s; P.mountAt = pt; P.mountSide = side; P.mountT = 0; P.mountOver = false; AU.hup(); ev(out ? "emerge" : "mount", s->label()); return true;
}
// arms pull the body up beside the branch and then over it
static void forceMount(double h, V& f) {
  Seg* s = P.mountSeg; P.mountT += h; P.ignoreSeg = s; P.ignoreT = 0.1; P.stam -= P.stamInf ? 0 : 0.06 * h; const double top = P.mountAt.y + s->cr + 0.36;
  if (P.x.y > P.mountAt.y + 0.28) P.mountOver = true;
  V to = P.mountAt; if (P.mountOver) to.y = top; else { to.addScaledVector(P.mountSide, 0.4); to.y = top; }
  V v = to.clone().sub(P.x).multiplyScalar(8); if (v.length() > 2.8) v.setLength(2.8); v.sub(P.v).multiplyScalar(16); if (v.length() > 40) v.setLength(40);
    f.addScaledVector(v, MASS); f.y += MASS * G;
  P.facing += faceDy() * std::min(1.0, h * 5); V nose = facingDir(); nose.y = P.mountOver ? 0.2 : 0.9; standUp(nose.normalize(), up, 60, 14, h, 0.8);
  if (P.mountOver && to.distanceTo(P.x) < 0.1) { P.mountSeg = nullptr; P.ignoreT = 0; P.v.multiplyScalar(0.3); P.onBranch = true; ev("mounted", s->vert ? "canopy" : s->label());
    } else if (P.mountT > 2.2) { P.mountSeg = nullptr; P.ignoreT = 0; }
}
static void jumpPhase(int& n) {
  if (n > 0) {
    P.leftSegs.clear(); for (auto& q : P.grips) { if (q && q->seg) P.leftSegs.push_back(q->seg); } for (auto& q : P.grips) q.reset();
    P.leftT = 0.6; P.cooldown = 0.06; P.leapT = 0.35; n = 0;
    {
      double vf = std::max(0.0, P.v.dot(camF)), push = clamp(5.2 - 0.55 * vf, 2.2, 5.2);   // arms add less when the body already moves that way
      P.v.multiplyScalar(0.8).addScaledVector(camF, push).addScaledVector(up, 1.6); P.w.multiplyScalar(0.5); ev("leap"); rumble(0, 0.35, 80);
        if (P.v.length() > 6 && rnd() < 0.35) AU.call();
    }
    AU.leap();
  } else if (P.inWater) { P.v.y = std::max(P.v.y, 2.6); P.v.addScaledVector(camF.clone().setY(0), 1.2); ev("stroke"); stir(P.x, -0.03, 0.35); }
  else if (P.mode == Mode::Ground || (P.mode == Mode::Air && P.coyote > 0)) { P.coyote = P.jumpBuf = 0;
    // from a crouch the legs push over a longer way, and speed goes with the square root of that way for the same force
    P.v.y = 4.7 * sqrt(1 + CROUCH * P.low / 0.30) * (P.stamInf || P.stam > 0.1 ? 1 : 0.6) * (0.45 + 0.55 * P.legs); P.crouched = false;
    if (GP.seg) loadSeg(GP.seg, GP.t, {0, -MASS * 4.7 / H_STEP, 0}, 0);   // what it stands on is kicked down
    P.v.addScaledVector({-sin(P.facing), 0, -cos(P.facing)}, INP.ly * 1.3); ev("jump"); AU.hup(); P.stam -= 0.04; }
  else if (P.mode == Mode::Down) P.downT = std::min(P.downT, 0.1);
}
static double faceDy() { double dy = fmod(atan2(-camF.x, -camF.z) - P.facing + PI * 3, TAU) - PI; return camF.y < -0.97 || camF.y > 0.97 ? 0.0 : dy; }
static V facingDir() { return {-sin(P.facing), 0, -cos(P.facing)}; }
// a branch just under a falling body that its feet could land on
static Seg* branchBelow() {
  Seg* best = nullptr; double bd = 0.4; V pt; for (Seg* s : query(P.x, 1)) { if (s->vert || s->kind == K::Vine || (s == P.ignoreSeg && P.ignoreT > 0)) continue;
    segPt(s, segT(P.x, s), pt); const double dh = hypot(pt.x - P.x.x, pt.z - P.x.z), dy = P.x.y - pt.y; if (dy > 0.2 && dy < 1.6 && dh < bd) { bd = dh; best = s; } } return best;
}
static void standUp(const V& nose, const V& upDir, double kp, double kd, double h, double maxErr) { V b, c;
  b.copy(upDir).addScaledVector(nose, -upDir.dot(nose)).normalize(); c.crossVectors(nose, b); pdTorque(basis(c, nose, b), kp, kd, h, maxErr); }

static void forceGround(double h, double mag, double above, const Ground& gp, V& f) {
  // rear up on the hind legs to reach high food
  const bool rear = mag < 0.15 && camF.y > 0.42 && !P.onBranch && !P.crouched; P.rear += ((rear ? 1 : 0) - P.rear) * std::min(1.0, h * 4);
  const double soft = gp.kind == K::Canopy ? 0.55 : 1, kL = MASS * 160 * soft, cL = MASS * 21 * soft, Fn = std::max(0.0,
    kL * (0.36 + 0.26 * P.rear - CROUCH * P.low - above) - cL * P.v.y + MASS * G * 0.97); f.y += Fn;
  if (gp.seg) loadSeg(gp.seg, gp.t, {0, -Fn, 0}, MASS);
  V mv, g, a, d; moveOnPlane(gp.n, INP.lx, INP.ly, mv, false);
  double along = 0;
  const bool narrow = P.onBranch && gp.seg && gp.kind == K::Branch;
  if (narrow) {   // run along it whenever you push roughly that way; push straight sideways to step off
    d.copy(gp.seg->ab).normalize(); along = mv.lengthSq() > 1e-6 ? mv.dot(d) / mv.length() : 1; if (fabs(along) > 0.45 && mag > 0.05) mv.copy(d).multiplyScalar(sgn(along));
  }
  // slower uphill, a little faster down
  V go = mv; if (go.lengthSq() > 1e-6) go.normalize(); const double climb = go.y, hill = clamp(1 - 0.75 * std::max(0.0, climb) + 0.12 * std::max(0.0, -climb), 0.45, 1.1);
  const double deepSnow = matAt(P.x.x, P.x.z) == K::Snow && gp.kind == K::Terrain ? 0.72 : 1;
  const double spd = (INP.sprint && (P.stamInf || P.stam > 0.05) ? 7 : 3) * (P.onBranch ? 0.85 : 1) * (P.inWater ? 0.5 : 1) * (gp.kind == K::Rock ? 1 : hill) * deepSnow * P.legs
    * (1 - 0.45 * P.low);
  g.copy(mv).multiplyScalar(spd * mag).sub(a.copy(P.v).addScaledVector(gp.n, -P.v.dot(gp.n))); const double fric = 1.2 * Fn;   // a monkey's palms and soles hold in the wet
  g.multiplyScalar(MASS * 12); if (g.length() > fric) g.setLength(fric); f.add(g);
  if (narrow && (mag < 0.1 || fabs(along) > 0.45)) {   // balance: lean back over the branch
    V pt; segPt(gp.seg, segT(P.x, gp.seg), pt); a.subVectors(pt, P.x); a.y = 0; a.addScaledVector(d, -a.dot(d)); V v = P.v; v.y = 0; v.addScaledVector(d, -v.dot(d));
    a.multiplyScalar(70).addScaledVector(v, -14); if (a.length() > 30) a.setLength(30); f.addScaledVector(a, MASS);
  }
  const double dy = faceDy(); if (mag > 0.1 || fabs(dy) > 1.1) P.facing += dy * std::min(1.0, h * (fabs(dy) > 1.1 ? 14 : 6));
  a = facingDir(); a.addScaledVector(gp.n, -a.dot(gp.n)).normalize(); a.addScaledVector(gp.n, 0.22 + 3.2 * P.rear).normalize(); standUp(a, gp.n, 140, 24, h, 2.2);
  P.phase += h * (3 + hypot(P.v.x, P.v.z) * 2.2);
}
static void forceClimb(double h, double mag, Seg* climbSeg, V& f) {
  V nn, root, t, d, mv, g, a, b;
  const bool wood = climbSeg && climbSeg->kind != K::Vine && FAULT != Fault::Spiral;   // which way the body faces is set by what it climbs, not by a branch in one hand
  for (int i = 0; i < 4; i++) if (auto& q = P.grips[i]; q && (!wood || sameWood(q->seg, climbSeg))) { limbRoot(i, root); gripNormal(*q, root, t); nn.add(t); }
  // every hold is still on the plank root that leads to it
  if (nn.lengthSq() < 1e-6) for (int i = 0; i < 4; i++) if (auto& q = P.grips[i]) { limbRoot(i, root); gripNormal(*q, root, t); nn.add(t); }
  nn.normalize();
  if (climbSeg) { d.copy(climbSeg->ab).normalize(); if (d.y < 0) d.negate(); } else d.copy(up).addScaledVector(nn, -up.dot(nn)).normalize();
  if (climbSeg) moveOnWood(nn, d, INP.lx, INP.ly, mv); else moveOnPlane(nn, INP.lx, INP.ly, mv, true);
  const double spd = (INP.sprint ? 2.4 : 1.5) * mag;
  if (climbSeg && climbSeg->r < 0.08) {   // on a vine the body swings round so that it faces where you look
    g = camF; g.y = 0;
    if (g.lengthSq() > 0.05) { g.normalize().negate(); t = nn; t.setY(0).normalize(); V tang; tang.crossVectors(up, t);
      double side = tang.dot(g), behind = t.dot(g), err = behind > 0 ? side : sgn(side ? side : 1); f.addScaledVector(tang, MASS * (9 * err - 5 * P.v.dot(tang))); }
  }
  // Skin on bark does not slide until the push round the wood beats the friction of the holds, so the body stays on the side it chose until the player goes round.
  if (wood) {
    V at, side; segPt(climbSeg, segT(P.x, climbSeg), at); side.subVectors(P.x, at); const double out = side.addScaledVector(d, -side.dot(d)).length(); side.normalize();
    V round = mv; round.addScaledVector(d, -mv.dot(d)).addScaledVector(side, -round.dot(side));
    if (!P.clingOn || !sameWood(P.clingOn, climbSeg) || P.cling.lengthSq() < 0.5 || round.length() * mag > 0.12) P.cling = side;
    P.clingOn = climbSeg; P.cling.addScaledVector(d, -P.cling.dot(d)).normalize(); V slip = P.cling; slip.addScaledVector(side, -slip.dot(side)).multiplyScalar(out * MASS * 60);
    const double hold = nGrips() * CLING * MASS * G, s = slip.length(); if (s > hold) slip.multiplyScalar(hold / s); f.add(slip);
  }
  if (climbSeg && climbSeg->kind == K::Vine) f.addScaledVector(d, MASS * (9 * (mv.dot(d) * spd - P.v.dot(d)) + G * 0.97 * d.y));
  else { f.y += MASS * G * 0.97; g.copy(mv).multiplyScalar(spd).sub(P.v); f.addScaledVector(g, MASS * 9); }
  b = nn; b.addScaledVector(d, -b.dot(d)).normalize(); a.crossVectors(d, b); pdTorque(basis(a, d, b), 70, 16, h, 0.9); P.climbPhase += h * mag * spd * 3.2;
    climbLimbs(h, mv, mag, spd, wood ? climbSeg : nullptr);
}
// a driven pendulum: the stick sets the swing you want, hips and legs pump energy in (or out) in phase with the motion
static void forceSwing(double h, double mag, int hands, V& f) {
  V r2, vt, root, e, cw, g; swingPivot(P.pivot); r2.subVectors(P.x, P.pivot); const double Lr = std::max(0.3, r2.length()); r2.divideScalar(Lr); vt = P.v;
    vt.addScaledVector(r2, -P.v.dot(r2));
  const double E = 0.5 * P.v.lengthSq() + G * (P.x.y - (P.pivot.y - Lr)); P.swingAmp = acos(clamp(1 - E / (G * Lr), -1, 1));
  const bool lift = hands > 0 && ((INP.hold[2] && !P.grips[2]) || (INP.hold[3] && !P.grips[3]));
  if (mag > 0.1 && !lift && FAULT != Fault::NoPump) {
    V hd = heading(), rt{-hd.z, 0, hd.x}, dd, sm, ba; const bool brake = INP.ly < -0.35 && fabs(INP.lx) < 0.6;
    if (brake) { dd = vt; dd.y = 0; if (dd.lengthSq() < 1e-4) dd = hd; } else dd.copy(hd).multiplyScalar(std::max(0.0, INP.ly)).addScaledVector(rt, INP.lx);
    double k = mag; if (!brake && INP.brach) for (int i = 0; i < 2; i++) { auto& q = P.grips[i]; if (q && q->seg && !q->seg->vert && q->seg->kind != K::Vine) junction(*q, i, dd); }
    if (!brake && INP.brach && hands > 0 && barAxis(ba)) {   // hand over hand along the branch
      double al = dd.dot(ba); if (fabs(al) > 0.2) { sm = ba; sm.multiplyScalar(sgn(al)); shimmy(h, fabs(al) * mag, sm);
        f.addScaledVector(sm, MASS * (3 * fabs(al) * mag * 1.6 - 3 * P.v.dot(sm))); }
      dd.addScaledVector(ba, -al); k = mag * std::min(1.0, dd.length());
    }
    if (dd.lengthSq() > 0.04) {
      dd.normalize(); const double At = brake ? 0 : k * 1.3, Et = G * Lr * (1 - cos(At)); V dt = dd; dt.addScaledVector(r2, -dd.dot(r2)); const double dl = dt.length();
      if (dl > 0.2) { dt.divideScalar(dl); double vd = vt.dot(dt), sg = fabs(vd) > 0.25 ? sgn(vd) : 1;
        if (!(brake && fabs(vd) < 0.25)) f.addScaledVector(dt, MASS * clamp(1.8 * (Et - E) / Lr, -5.5, 5.5) * sg); }
      V pe; pe.crossVectors(dd, up).normalize(); pe.addScaledVector(r2, -pe.dot(r2)); f.addScaledVector(pe, -MASS * 3 * vt.dot(pe));
    }
  }
  V hc, sp; gripCentroid(hands > 0 ? 0 : 2, hands > 0 ? 2 : 4, hc); if (hands > 0) sp.subVectors(hc, P.x); else sp.subVectors(P.x, hc); sp.normalize();
  if (hands < 2 || P.turnT > 0) P.unwind = false;   // crossed arms push the body back round until the player turns, lets go, or they hang straight again
  if (P.unwind) { V r1, e0, e1; limbRoot(0, root); limbRoot(1, r1); anchorOf(*P.grips[0], root, e0); anchorOf(*P.grips[1], r1, e1); r1.sub(root); e1.sub(e0);
    P.unwind = r1.x * e1.x + r1.z * e1.z < 0.7 * hypot(r1.x, r1.z) * hypot(e1.x, e1.z); }
  if (!lift) holdPosture(sp, P.unwind ? V{0, 0, 1}.applyQuaternion(P.q) : heading().negate(), hands > 0 ? 34 : 26, h);
  if (lift && !P.cand[2] && !P.cand[3]) {   // asking for a foot grip swings the hips up toward the hands
    auto& hg = P.grips[0] ? P.grips[0] : P.grips[1];
    if (hg && !(P.kickT > 0) && P.x.y - H(P.x.x, P.x.z) < 0.6 && P.v.y < 1) { P.v.y += 3.4; P.kickT = 0.8; ev("kick"); }
    if (hg) { limbRoot(P.grips[0] ? 0 : 1, root); anchorOf(*hg, root, e); toWorld(COLL[2].o, cw); g.subVectors(e, cw).normalize().multiplyScalar(MASS * 7);
      applyForceAt(g, cw, h); f.addScaledVector(g, -0.6); }
  }
  P.kickT -= h;
}
// Slung under a limb that slopes, forward means what it means on a trunk: looking well up it is up the limb, looking well down it is down the limb.
static void alongSlope(V& mv) {
  if (FAULT == Fault::Spiral || INP.ly <= 0) return; Seg* s = nullptr;
  for (auto& g : P.grips) if (g) { if (!g->seg || g->seg->kind == K::Vine || (s && !sameWood(s, g->seg))) return; if (!s) s = g->seg; }
  if (!s || fabs(s->ab.y) < 0.3 * s->len) return; const double k = smooth(0.6, 0.85, fabs(camF.y)) * INP.ly; if (k <= 0) return;
  mv.multiplyScalar(1 - k).addScaledVector(s->ab, k * sgn(s->ab.y) * sgn(camF.y) / s->len);
}
static void forceSuspend(double h, double mag, V& f) {
  V mv, g, hc, fc, sp; moveOnPlane(up, INP.lx, INP.ly, mv, false); alongSlope(mv); shimmy(h, mag, mv);
    g.copy(mv).multiplyScalar((INP.sprint ? 1.8 : 1.2) * mag).sub(P.v.clone().setY(0));
    f.addScaledVector(g, MASS * 5);
  const int kh = gripCentroid(0, 2, hc), kf = gripCentroid(2, 4, fc);
  if (kh && kf) { sp.subVectors(hc, fc); if (sp.lengthSq() < 1e-4) sp = up; holdPosture(sp.normalize(), {0, -1, 0}, 30, h); }   // sloth hang
  else { sp.subVectors(kh ? hc : fc, P.x); if (!kh) sp.negate(); holdPosture(sp.normalize(), heading().negate(), 30, h); }
  P.w.multiplyScalar(exp(-2 * h));
}
static void forceSwim(double h, double mag, V& f) {
  V mv, d, b, a, cw; const bool atSurf = P.headDepth < 0.3; moveOnPlane(up, INP.lx, INP.ly, mv, false);
    if (!atSurf || camF.y < -0.42) mv.copy(camF).multiplyScalar(INP.ly).addScaledVector(camR, INP.lx);
  f.addScaledVector(mv, MASS * (INP.sprint && (P.stamInf || P.stam > 0.05) ? 8 : 5) * mag); if (INP.jumpHeld && !atSurf && FAULT != Fault::NoRise) f.y += MASS * 5;
  if (atSurf && !(camF.y < -0.42 && mag > 0.1)) { toWorld(COLL[0].o, cw); applyForceAt({0, MASS * 3.2 * clamp(P.headDepth + 0.12, 0, 0.5) / 0.5, 0}, cw, h); }
  d = mag > 0.1 ? mv : camF; if (atSurf) { d.y = std::max(d.y, 0.0) * 0.3; d.addScaledVector(up, 0.35); } d.normalize();
  b.copy(up).addScaledVector(d, -up.dot(d)).normalize(); if (b.lengthSq() < 0.1) b.set(0, 0, 1); a.crossVectors(d, b); pdTorque(basis(a, d, b), 40, 12, h, 0.7);
    P.phase += h * (2 + mag * 5);
}
// A vine is a tension-only spring: it sags under your weight, stretches at the bottom of a swing and never pushes.
static const double VINE_K = 620, VINE_C = 46; static V pulls[4];   // how hard each limb pulls on what it holds, smoothed over 30 ms: the branch answers with its own spring
static void passOn(int i, Seg* s, double t, const V& n, double dl, double h) { pulls[i].lerp(n.clone().multiplyScalar(-dl / (h * h)), std::min(1.0, h * 33));
  loadSeg(s, t, pulls[i], MASS / std::max(1, nGrips())); }
// Where two straight lines come closest: s along a-b, t along c-d.
void nearest(const V& a, const V& b, const V& c, const V& d, double& s, double& t) {
  const V u = b.clone().sub(a), v = d.clone().sub(c), w = a.clone().sub(c); const double uu = std::max(u.lengthSq(), 1e-9), vv = std::max(v.lengthSq(), 1e-9), uv = u.dot(v),
    uw = u.dot(w), vw = v.dot(w), D = uu * vv - uv * uv; s = D > 1e-9 * uu * vv ? clamp((uv * vw - vv * uw) / D, 0, 1) : 0; t = clamp((uv * s + vw) / vv, 0, 1);
  s = clamp((uv * t - uw) / uu, 0, 1);
}
// Two limbs that hold on, crossed: they lie against each other and cannot pass through. Each pushes the other's shoulder aside, equally and oppositely, and that is
// what turns a body hanging by crossed arms back the way it came (the way a swing with twisted ropes unwinds). A slack limb bends out of the way instead.
constexpr double LIMB_GAP = 0.09;   // two forearms side by side
static void crossedLimbs(double h) {
  if (FAULT == Fault::GhostLimbs) return; V r[4], e[4]; bool taut[4]{}; double s, t;
  for (int i = 0; i < 4; i++) if (auto& q = P.grips[i]) { limbRoot(i, r[i]); anchorOf(*q, r[i], e[i]); taut[i] = r[i].distanceTo(e[i]) > 0.85 * LIMBS[i].L; }
  for (int i = 0; i < 4; i++) for (int j = i + 1; j < 4; j++) if (taut[i] && taut[j]) {
    nearest(r[i], e[i], r[j], e[j], s, t); V n = r[i].clone().lerp(e[i], s).sub(r[j].clone().lerp(e[j], t)); const double D = n.length();
    // hands may hold the same place
    if (D >= LIMB_GAP || D < 1e-5 || (s > 0.97 && t > 0.97)) continue; if (j == 1 && P.turnT <= 0) P.unwind = true; n.divideScalar(D); const double c = LIMB_GAP - D;
    pbd(r[i], n, c * (1 - s), 1e-5, h); pbd(r[j], n.negate(), c * (1 - t), 1e-5, h); }
}
static void constrainLimbs(double h) {
  V root, e, d; int onVine = 0; P.vineStretch = 0;   // only limbs that are pulling share the load
  for (int i = 0; i < 4; i++) { auto& q = P.grips[i]; if (q && q->seg && q->seg->kind == K::Vine && limbRoot(i,
      root).distanceTo(q->seg->line->top) > (1 - q->t) * q->seg->len + std::max(q->L, LIMBS[i].L)) onVine++; }
  onVine = std::max(onVine, 1); const double rsj = P.mode == Mode::Climb ? 1 : 0.3;   // shoulders and hips are ball joints
  for (int i = 0; i < 4; i++) {
    auto& q = P.grips[i]; if (!q) continue; limbRoot(i, root); anchorOf(*q, root, e); d.subVectors(root, e); const double len = d.length(), L0 = LIMBS[i].L;
    if (q->L < 0) q->L = std::max(L0, len); q->L = std::max(L0, q->L - 2.2 * h); const double L = q->L;   // a long-reach catch is reeled in, not snapped
    if (q->seg && q->seg->kind == K::Vine) { Seg* sv = q->seg; d.subVectors(root, sv->line->top); double D = d.length(), Lr = (1 - q->t) * sv->len + L; if (D > Lr) {
      d.divideScalar(D).negate(); P.vineStretch = std::max(P.vineStretch, D - Lr); const double dl = pbdSpring(root, d, D - Lr, VINE_K / onVine, VINE_C / onVine, h, rsj);
        if (sv->host) passOn(i, sv->host, sv->hostT, d, dl, h); } }
    else if (len > L) { d.divideScalar(len).negate(); const double dl = pbd(root, d, len - L, 2e-6, h, rsj); if (q->seg) passOn(i, q->seg, q->t, d, dl, h); }
    else pulls[i].multiplyScalar(exp(-33 * h));
    if (P.mode == Mode::Climb && len > 0.62 * L) { limbRoot(i, root); d.subVectors(root, e); double l2 = d.length(); if (l2 > 0.62 * L) { d.divideScalar(l2).negate();
      pbd(root, d, l2 - 0.62 * L, 0.0025, h); } }
  }
  crossedLimbs(h);
  if (P.mode == Mode::Swing || P.mode == Mode::Suspend) for (int i = 0; i < 4; i++) {
    auto& q = P.grips[i]; if (!q) continue; limbRoot(i, root); const double gl = q->L > 0 ? q->L : LIMBS[i].L; double over;
    if (q->seg && q->seg->kind == K::Vine) over = root.distanceTo(q->seg->line->top) - ((1 - q->t) * q->seg->len + gl); else { anchorOf(*q, root, e);
      over = root.distanceTo(e) - gl; }
    if (over > (q->seg && q->seg->kind == K::Vine ? 1.2 : 0.3)) { q.reset(); P.limbCd[i] = 0.3; ev("release", "auto", "", i); }
  }
}
static void contactVelocities(double h) {   // friction and restitution
  V r, vr, t, a;
  for (auto& ct : contacts) {
    r.subVectors(ct.p, P.x); vr.crossVectors(P.w, r).add(P.v); double vn = vr.dot(ct.n); t.copy(vr).addScaledVector(ct.n, -vn); double vt = t.length();
    if (vt > 1e-4) { t.divideScalar(vt); a.crossVectors(r, t); double wt = INV_M + a.dot(invIw(a)), J = std::min(vt / wt, ct.mu * fabs(ct.l) / h * 0.9);
      applyImpulseAt(t.clone().multiplyScalar(-J), ct.p); }
    if (ct.vin < -1.5) {
      r.subVectors(ct.p, P.x); vr.crossVectors(P.w, r).add(P.v); double vn2 = vr.dot(ct.n), want = -ct.vin * ct.e;
      if (vn2 < want) { a.crossVectors(r, ct.n); double wn = INV_M + a.dot(invIw(a)); applyImpulseAt(ct.n.clone().multiplyScalar((want - vn2) / wn), ct.p); }
    }
  }
}
static std::vector<std::pair<Seg*, double>> brushing;   // the limbs whose leaves the body is pushing through
static V air; static bool inLeaves = false;   // the wind where the body is, and whether it is crashing through a crown
static void feelAir() {
  if (AUDIT.steps % 60 == 1) { const HeatAt q = heatAt(P.x); P.skinAir = q.air; P.airRho = FAULT == Fault::ThinAir ? 0.8 : q.rho; if (q.water) P.skinWater = q.water; }
  if (AUDIT.steps % 4) return; air = windAt(P.x); static std::vector<Blob*> bl; blobsNear(P.x, 0, bl); inLeaves = !bl.empty(); brushing.clear();
    for (Blob* b : bl) if (b->on) brushing.push_back({b->on, b->t}); if (const Bush* b = bushAt(P.x);
    b && P.mode == Mode::Ground) air.multiplyScalar(0.3);
}
// What the water does to the body, part by part (head and chest, belly, hips). Each part is lifted by the water it pushes aside, pressed towards the hollows of a sloping
// surface, and dragged by the water that moves past it; where the flow differs from one end of the body to the other, it turns the body.
static double carriedWater = 0;   // kg of water that has to speed up with the body: half of what it pushes aside, as for a sphere
static void waterForces(double h, double sub, const Water* wi, V& f, V& still) {
  V cw, vr, run[3], mean, axis = V{0, 1, 0}.applyQuaternion(P.q);
    const double salt = wi[1].fresh ? 1 : 1.025, rho = FAULT == Fault::FlatFloat ? 900 : waterDensity(P.skinWater) * salt; double all = 0;
  for (int k = 0; k < 3; k++) { auto& cl = COLL[k]; if (cl.sub <= 0) continue; toWorld(cl.o, cw); V own; flowAt(cw.x, cw.z, own); run[k] = own.add(wi[k].cur);
    const double lift = rho * G * BODY_VOL * cl.vol * cl.sub * 1.04, under = exp(-1.5 * std::max(0.0, wi[k].y - cw.y - cl.r)), e = 0.15;
    const double sx = wi[k].sx + (rippleAt(cw.x + e, cw.z) - rippleAt(cw.x - e, cw.z)) / (2 * e), sz = wi[k].sz + (rippleAt(cw.x, cw.z + e) - rippleAt(cw.x, cw.z - e)) / (2 * e);
    applyForceAt({-lift * under * clamp(sx, -0.6, 0.6), lift, -lift * under * clamp(sz, -0.6, 0.6)}, cw, h); mean.addScaledVector(run[k], cl.sub * cl.vol); all += cl.sub * cl.vol;
      }
  if (all > 0) mean.multiplyScalar(1 / all);
  // tuned
  for (int k = 0; k < 3; k++) if (auto& cl = COLL[k]; cl.sub > 0) { toWorld(cl.o, cw); applyForceAt(run[k].clone().sub(mean).multiplyScalar(45 * cl.sub * cl.vol), cw, h); }
  // drag grows with the square of the speed; a body lying along its way slips through at half of what it meets broadside. Cold water is thicker, which the slow part feels
  const double deep = clamp((P.headDepth - 0.4) / 1.6, 0, 1); vr.copy(still).sub(mean.multiplyScalar(1 - 0.65 * deep));
      /* still: P.v already holds this step's lift, but not the weight */
    const double speed = vr.length(), along = speed > 1e-6 ? fabs(vr.dot(axis)) / speed : 1,
    part = std::min(1.0, sub * 1.4), thick = pow(waterViscosity(P.skinWater) / waterViscosity(26), 0.2);
  f.addScaledVector(vr, -(0.5 * rho * lerp(0.062, 0.034, along) * speed + 9 * thick) * part); P.w.multiplyScalar(exp(-6 * h * sub));
  // going in, the body has to set the water round it moving: that is the slap
  const double was = carriedWater; carriedWater = FAULT == Fault::NoAddedMass ? 0 : 0.5 * rho * BODY_VOL * sub;
    if (carriedWater > was) { const double slap = -(carriedWater - was) / (MASS + carriedWater); P.v.addScaledVector(vr, slap); still.addScaledVector(vr, slap); }
}
void step(double h) {
  AUDIT.steps++; if (P.x.distanceTo(P.lastEnd) > 1e-6) { AUDIT.teleports++; ev("audit_teleport"); }
  if (FAULT == Fault::Warp && AUDIT.steps % 480 == 0) { P.x.x += 3; P.lastEnd = P.x; }   // a teleport that hides from the game's own audit
  P.xp = P.x; P.qp = P.q; corr = vdt = 0; contacts.clear();
  P.cooldown -= h; P.leapT -= h; P.ignoreT -= h; P.leftT -= h; P.slipT -= h; P.jumpBuf -= h;
    P.coyote = P.mode == Mode::Ground ? 0.12 : P.coyote - h; for (int i = 0; i < 4; i++) { P.limbCd[i] -= h; P.transit[i] -= h; }
  // the branch came away in your hand
  for (int i = 0; i < 4; i++) if (auto& g = P.grips[i]; g && g->seg && g->seg->gone) { g.reset(); P.limbCd[i] = 0.4; ev("release", "broken", "", i); }
  // the leaves give way, and the limb carrying them with them
  feelAir(); if (FAULT != Fault::NoBrush) for (auto [s, t] : brushing) if (!s->gone) loadSeg(s, t, P.v.clone().multiplyScalar(26), 0);
  gripPhase(h); int n = nGrips(); V cw, f, vr, root;
  // water at the three body spheres
  double sub = 0; Water wi[3];
  for (int k = 0; k < 3; k++) { auto& cl = COLL[k]; toWorld(cl.o, cw); waterAt(cw, wi[k]); if (wi[k].y > -1e8) wi[k].y += rippleAt(cw.x, cw.z);
    cl.sub = clamp((wi[k].y - (cw.y - cl.r)) / (2 * cl.r), 0, 1);
    cl.wy = wi[k].y; sub += cl.sub * cl.vol; }
  toWorld(COLL[0].o, cw); P.headDepth = wi[0].y - (cw.y + 0.04); P.inWater = sub > 0.3; P.waterKind = wi[1].kind;
  if (INP.jump && P.mode == Mode::Air && P.coyote <= 0 && n == 0) P.jumpBuf = 0.12;
  if (P.mountSeg) { if (INP.release) P.mountSeg = nullptr; } else if (INP.jump || (P.jumpBuf > 0 && P.mode == Mode::Ground)) { if (!startMount()) jumpPhase(n); n = nGrips(); }
  // What kind of hold is this?  climb: braced on something rigid, or wrapped round a rope;  swing: a pendulum about one pivot;  suspend: slung under spread holds
  Seg *climbSeg = nullptr, *ropeVine = nullptr; int wall = 0, vineH = 0, vineF = 0, hands = 0, feet = 0;
  for (int i = 0; i < 4; i++) {
    auto& q = P.grips[i]; if (!q) continue; (i < 2 ? hands : feet)++;
    if (q->surf) wall++; else if (q->seg->kind == K::Vine) { (i < 2 ? vineH : vineF)++; ropeVine = q->seg; } else if (q->seg->vert) { wall++; if (!climbSeg) climbSeg = q->seg; }
  }
  Mode hold = Mode::Air;
  if (n > 0) {
    if (wall > 0 && n >= 2) { hold = Mode::Climb; if (climbSeg) climbSeg = climbedWood(); } else if (vineH > 0 && vineF > 0) { hold = Mode::Climb; climbSeg = ropeVine;
      } else if (hands > 0 && feet > 0) hold = Mode::Suspend;
    else {
      V ap[4]; int k = 0; for (int i = 0; i < 4; i++) if (P.grips[i]) { limbRoot(i, root); anchorOf(*P.grips[i], root, ap[k++]); }
      double spread = 0; for (int x = 0; x < k; x++) for (int y = x + 1; y < k; y++) spread = std::max(spread, ap[x].distanceTo(ap[y]));
      if (vineH > 0) { Seg* v0 = nullptr; int cnt = 0; bool diff = false; for (auto& q : P.grips) if (q && q->seg && q->seg->kind == K::Vine) { cnt++;
        if (!v0) v0 = q->seg; else if (q->seg != v0) diff = true; } spread = diff || cnt < n ? 9 : 0; }
      hold = spread < (P.mode == Mode::Suspend ? 0.5 : 0.7) ? Mode::Swing : Mode::Suspend;
    }
  }
  ropeUpdate(h);
  const Ground gp = groundProbe(P.x); const double above = P.x.y - gp.y;
  const bool canStand = gp.n.y > 0.6 && above < (P.inWater ? 0.66 : 0.55) + 0.3 * P.rear && P.v.y < 3 && P.slipT <= 0 && P.downT <= 0;
  if (P.mountSeg) P.mode = Mode::Mount; else if (n > 0) P.mode = hold;
    else if (P.inWater && !(gp.n.y > 0.6 && above < 0.62 && P.headDepth < -0.05 && P.slipT <= 0)) P.mode = Mode::Swim;
  else if (P.slipT > 0 || P.downT > 0) P.mode = Mode::Down; else P.mode = canStand ? Mode::Ground : Mode::Air;
  P.hands = hands; P.feet = feet; if (P.mode != Mode::Climb) P.clingOn = nullptr;
  if (P.mode == Mode::Air && (P.lastMode == Mode::Swing || P.lastMode == Mode::Suspend || P.lastMode == Mode::Climb)) P.tumbling = V{0, 1, 0}.applyQuaternion(P.q).y < 0.35;
    else if (P.mode != Mode::Air) P.tumbling = false;
  if (P.mode != P.lastMode) { if (P.mode == Mode::Swing || P.mode == Mode::Suspend || P.mode == Mode::Climb) ev("hold", modeName(P.mode)); P.lastMode = P.mode; }
  P.grounded = P.mode == Mode::Ground; P.onBranch = P.grounded && (gp.kind == K::Branch || gp.kind == K::Canopy); P.onLeaves = P.grounded && gp.kind == K::Canopy;
    const double mag = std::min(1.0, hypot(INP.lx, INP.ly));
  // forces
  f.set(0, -G * MASS * (FAULT == Fault::Gravity ? 0.5 : 1), 0);
  V still = P.v; if (sub > 0) { waterForces(h, sub, wi, f, still);   /* still: before any force of this step, lift and weight alike, since all of them move the same mass */
  // drag against moving air, by how heavy the air is; twigs break a fall
  } else { carriedWater = 0; const V rel = air.clone().sub(P.v); f.addScaledVector(rel, 0.5 * P.airRho * 0.133 * rel.length());
    if (inLeaves && P.mode == Mode::Air) f.addScaledVector(P.v, -0.9 * P.v.length()); }
  // how far the neck is bent back: fully when the body is level (walking, jumping, swimming), not at all when it hangs or climbs upright
  const bool level = P.mode != Mode::Swing && P.mode != Mode::Suspend && P.mode != Mode::Climb;
  P.low += ((P.crouched && P.mode == Mode::Ground ? 1 : 0) - P.low) * std::min(1.0, h * 9); if (P.low < 1e-4) P.low = 0; turnChest(h);
  P.quad += ((level ? 1 : 0) - P.quad) * std::min(1.0, h * 5); if (P.mode != Mode::Ground) P.rear += (0 - P.rear) * std::min(1.0, h * 5);
  switch (P.mode) {
    case Mode::Ground: forceGround(h, mag, above, gp, f); break;
    case Mode::Climb: forceClimb(h, mag, climbSeg, f); break;
    case Mode::Swing: forceSwing(h, mag, hands, f); break;
    case Mode::Suspend: forceSuspend(h, mag, f); break;
    case Mode::Swim: forceSwim(h, mag, f); break;
    case Mode::Air: {
      if (P.v.y < 1 && P.leapT <= 0) if (Seg* s = branchBelow()) { V pt; segPt(s, segT(P.x, s), pt); V e = pt; e.sub(P.x); e.y = 0; V v = P.v; v.y = 0; V ax = s->ab;
        ax.y = 0; ax.normalize(); v.addScaledVector(ax, -v.dot(ax)); e.multiplyScalar(45).addScaledVector(v, -9); if (e.length() > 14) e.setLength(14);
        f.addScaledVector(e, MASS); }
      // In the air nothing rights the body: it keeps turning as it was turning when it left (only the old reflex, kept as a fault, did otherwise)
      P.facing += faceDy() * std::min(1.0, h * 8); V a = facingDir(); a.y = 0.22 + clamp(P.v.y * 0.05, -0.25, 0.25);
        if (FAULT == Fault::AirRight) standUp(a.normalize(), up, 60, 14, h, 1.6);
        f.addScaledVector(facingDir(), MASS * INP.ly * 1.2); break; }
    case Mode::Mount: forceMount(h, f); break;
    case Mode::Down:
      if (P.slipT <= 0) P.downT -= h;
      if (P.downT < 0.5 && P.slipT <= 0) { standUp(facingDir().addScaledVector(up, 0.2).normalize(), up, 60, 14, h, 0.6); f.y += MASS * G * 0.9 * (0.5 - P.downT) * 2; }
  }
  // integrate, then solve constraints and derive velocities
  P.v.addScaledVector(f, h * INV_M); if (carriedWater > 0) { const double heavy = MASS / (MASS + carriedWater); P.v.sub(still).multiplyScalar(heavy).add(still); }
  if (P.v.length() > 30) P.v.setLength(30); P.x.addScaledVector(P.v, h); vdt += P.v.length() * h; rotateBy(P.w.clone().multiplyScalar(h));
  constrainLimbs(h); collide(h);
  P.v.subVectors(P.x, P.xp).divideScalar(h);
  { Q i = P.qp; i.invert(); Q a = P.q; a.multiply(i); if (a.w < 0) a.set(-a.x, -a.y, -a.z, -a.w); P.w.set(a.x, a.y, a.z).multiplyScalar(2 / h); double wl = P.w.length();
    if (wl > 14) P.w.multiplyScalar(14 / wl); P.spinPeak = std::max(P.spinPeak, P.w.length()); }
  contactVelocities(h);
  // landings, stamina, breath
  double imp = 0; K ik = K::None; P.knock *= exp(-h * 2); for (auto& ct : contacts) if (-ct.vin > imp) { imp = -ct.vin; ik = ct.kind; }
  if (imp > 4 && P.airT > 0.15) {
    P.landDip = std::min(0.22, imp * 0.02); AU.land(imp, ik == K::Ground ? matAt(P.x.x, P.x.z) : ik); landSfxT = gameTime; rumble(std::min(1.0, imp * 0.08), 0.3, 120);
      ev("land", "", kname(ik), imp);
    if (imp > 9.5) { P.impact = imp; P.lastImpactKind = ik; if (imp > 13) { P.downT = 1.4; P.slipT = 0.01; } }
  }
  if (P.mode == Mode::Air || (P.mode == Mode::Down && P.slipT > 0)) P.airT += h; else P.airT = 0;
  double load = -0.05;
  switch (P.mode) {
    case Mode::Swing: load = n == 1 ? (P.grips[0] || P.grips[1] ? 0.045 : 0.03) : 0.02; break; case Mode::Suspend: load = 0.01; break;
      case Mode::Climb: load = 0.02 * (0.4 + mag); break;
    case Mode::Swim: load = 0.012 + mag * 0.02; break; case Mode::Ground: load = INP.sprint && mag > 0.2 ? 0.03 : -0.1; break; case Mode::Air: load = 0; break; default:;
  }
  P.stam = P.stamInf ? 1 : clamp(P.stam - load * h * (load > 0 ? P.effort : 1 / P.effort), 0, 1);
  P.oxy = P.headDepth > 0.02 ? std::max(0.0, P.oxy - h / 32) : std::min(1.0, P.oxy + h / 4);
  P.wet = P.inWater ? 1 : std::max(WX.rain * 0.7, P.wet - h / 90);
  const double disp = P.x.distanceTo(P.xp); AUDIT.maxCorr = std::max(AUDIT.maxCorr, corr); if (disp > vdt + corr + 0.02) { AUDIT.teleports++;
    ev("audit_jump", "", "", disp); } P.lastEnd = P.x;
}
void slip() {
  if (P.slipT > 0 || P.mode != Mode::Ground) return;
  P.slipT = 0.45; P.downT = 1.3; P.v.addScaledVector(facingDir(), 2.4).add({0, 1.6, 0}); P.w.addScaledVector(V{1, 0, 0}.applyQuaternion(P.q), 9); AU.slip(); ev("slip");
    rumble(0.7, 0.7, 200);
}

// ================================================================= sounds made by the body
void markPrint(const V& at, double yaw, double size, int kind);   // marks.cpp
static void tracks(int k) { const V f = facingDir(), r{-f.z, 0, f.x}; markPrint(P.x.clone().addScaledVector(r, k % 2 ? 0.11 : -0.11).addScaledVector(f, k % 4 < 2 ? 0.16 : -0.1),
  P.facing + PI / 2, 0.055, 2); }
static struct { int step = 0, climb = 0, swim = 0; double side = 0, under = 0, vy = 0; Mode mode = Mode::Ground; } SFX;
static K footMat() { return P.inWater ? K::Water : GP.kind == K::Canopy ? K::Canopy : GP.kind == K::Branch ? K::Wood : GP.kind == K::Rock ? K::Rock : matAt(P.x.x, P.x.z); }
void sfxFrame(double dt) {
  AU.listen(head, camR); static double lastR = 0; if (inLeaves && P.v.length() > 0.8 && gameTime - lastR > 0.35) { lastR = gameTime; AU.rustle(P.v.length() * 0.3); }
  const double sp = hypot(P.v.x, P.v.z); Grip* g0 = nullptr; for (auto& q : P.grips) if (q) { g0 = &*q; break; }
  if (P.mode == Mode::Ground && sp > 0.35) { int k = (int)floor(P.phase / (PI / 2)); if (k != SFX.step) { SFX.step = k; const K m = footMat(); AU.step(m, sp, k % 2 ? 0.3 : -0.3);
    if (m == K::Snow || m == K::Mud || m == K::Sand) tracks(k); if (bushAt(P.x)) AU.rustle(sp * 0.3); }
    }   // four footfalls per stride
  if (P.mode == Mode::Climb) { int k = (int)floor(P.climbPhase / PI); if (k != SFX.climb) { SFX.climb = k; if (g0) AU.grip(g0->mat(), 0.4); } }
  if (P.mode == Mode::Swing && P.swingAmp > 0.3) {   // passing the bottom of the arc
    double side = sgn((P.x.x - P.pivot.x) * P.v.x + (P.x.z - P.pivot.z) * P.v.z);
    if (SFX.side < 0 && side > 0) { AU.whoosh(P.v.length()); if (g0 && g0->seg) AU.creak(std::min(0.08, 0.03 + P.swingAmp * 0.04), g0->seg->kind == K::Vine ? 90 : 70,
        0.45); } SFX.side = side;
  } else SFX.side = 0;
  if (P.mode == Mode::Swim && hypot(INP.lx, INP.ly) > 0.2) { int k = (int)floor(P.phase / PI); if (k != SFX.swim) { SFX.swim = k; AU.paddle(P.headDepth > 0.15); } }
  if (P.mode == Mode::Ground && SFX.mode == Mode::Air && gameTime - landSfxT > 0.3 && SFX.vy < -1.5) { K k = footMat(); AU.land(-SFX.vy * 0.6, k); AU.step(k, 4, -0.2);
    AU.step(k, 4, 0.2); }
  SFX.mode = P.mode; SFX.vy = P.v.y;
  if (P.headDepth > 0.25) SFX.under += dt; else if (P.headDepth < 0) { if (SFX.under > 2.5) AU.gasp(); SFX.under = 0; }
}

// ================================================================= camera
// The head is carried on a springy neck: it lags the body a little when the body is thrown about, and rises and falls with each stride.
// Only its place moves. Where it points is the player's business.
static V headMotion(double dt) {
  static V lag, vel, was; V acc = P.v.clone().sub(was).divideScalar(std::max(dt, 1e-3)); was = P.v; if (acc.length() > 60) acc.setLength(60); if (S.comfort) { lag = vel = V{};
    return lag; }
  const double w = 17; V a = acc.multiplyScalar(-0.16).addScaledVector(lag, -w * w).addScaledVector(vel, -2 * 0.8 * w); vel.addScaledVector(a, dt); lag.addScaledVector(vel, dt);
    if (lag.length() > 0.035) lag.setLength(0.035);
  static double stride = 0; const double sp = P.mode == Mode::Ground ? hypot(P.v.x, P.v.z) : 0;
    stride += (smooth(0.4, 3, sp) * (0.011 + 0.010 * smooth(3.5, 7, sp)) - stride) * std::min(1.0, dt * 8);
  return lag.clone().add({0, sin(P.phase * 2) * stride * (1 - 0.6 * P.low), 0}).addScaledVector(camR, cos(P.phase) * stride * 0.45);
}
void updateCamera(double dt) {
  P.landDip *= exp(-dt * 6); V cp, n, q; toWorld(COLL[0].o, cp); cp.addScaledVector(camF, 0.05).addScaledVector(camU, 0.03);
  cp.add(headMotion(dt)); cp.y -= P.landDip;
  // Each thing that moves the eye may move it into another, so they take turns until it is clear of all of them.
  // The near plane of the view is 0.071 m away at its corners: any closer to a surface than that and the view cuts a hole in it.
  const bool holes = FAULT == Fault::SeeThrough; const double m = 0.075, corner = 0.071; double pen = 0; static std::vector<Boulder*> bl; boulderNear(cp, 0.5, bl);
  for (int pass = 0; pass < (holes ? 1 : 4); pass++) {
  // nor inside its own chest, belly or hips
  if (FAULT != Fault::EyeInside) for (const auto& [o, r] : {std::pair<V, double>{{0, 0.2, 0}, 0.2}, {{0, 0.02, -0.01}, 0.19}, {{0, -0.18, 0.01}, 0.18}}) {
    V c; toWorld(o, c); V d = cp.clone().sub(c); const double l = d.length(); if (l < r && l > 1e-6) cp.addScaledVector(d, (r - l) / l); }
  // the eye never goes inside rock, ground or wood
  for (Boulder* b : bl) { double sd = boulderSD(*b, cp, n); if (!pass) pen = std::max(pen, -sd); if (sd < m) cp.addScaledVector(n, m - sd); }
  double sdt = airSD(cp, n); if (!pass) pen = std::max(pen, -sdt); if (sdt < m) cp.addScaledVector(n, m - sdt);
  for (Seg* s : query(cp, 1.5)) {
    if (s->kind == K::Vine) continue; double t = segT(cp, s); (holes ? segPt(s, t, q) : woodMid(s, t, q)); n.subVectors(cp, q); double d = n.length(), md = s->r + m;
    if (!pass) pen = std::max(pen, s->r * (1 - 0.28 * t * (s->kind == K::Trunk || s->kind == K::Branch || s->kind == K::Post)) - d);
      if (!holes) md = std::max({woodR(s, t, cp), woodR(s, t, cp, 0.12), woodR(s, t, cp, -0.12)}) + corner + 0.012;
        if (d < md && d > 1e-5) cp.addScaledVector(n.divideScalar(d), md - d);
  } }
  P.eyeNear = 9; for (Seg* s : query(cp, 1.5)) if (s->kind != K::Vine) { const double t = segT(cp, s); woodMid(s, t, q);
    P.eyeNear = std::min(P.eyeNear, cp.distanceTo(q) - woodR(s, t, cp)); }
  P.eyeNearMin = std::min(P.eyeNearMin, P.eyeNear);
  P.eyePen = pen; P.eyePenMax = std::max(P.eyePenMax, pen); camPos = cp; camQ = P.gaze; head = cp;
  smSpeed += (P.v.length() - smSpeed) * std::min(1.0, dt * 3);
  // The monkey's own field of view, never a setting: as wide across as the part both eyes see. The screen shows it flat, so height follows from its shape.
  P.fov = 2 * atan(tan(EYE_FIELD / 2 * D2R) * gfxH / std::max(1, gfxW)) / D2R;
}
