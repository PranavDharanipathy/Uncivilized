// The visible monkey: torso, two-bone IK limbs with finger curl, tail, and the grab-target dots.
#include "game.h"
#include "iso.h"
Node* bodyNode; double eyeInBody = 0, limbOverlap = 0; static Node *trunkN, *headN, *tailN[9], *itemDot; static Geo *cylT, *cylG, *sphG; static const V Yax{0, 1, 0}, up{0, 1, 0};
struct Hand { Node* g; Node *f[4], *j[4], *th; }; static struct { Node *upN, *lo, *dot; Hand hand; } LB[4];
static Node* mk(Geo* g, Mat* m, Node* p) { return p->add(new Node(g, m, true)); }
static Hand buildHand(bool foot, int side, Mat* skin) {
  Hand h; Node* g = h.g = bodyNode->add(new Node); Node* palm = mk(sphG, skin, g); palm->scale.set(foot ? 0.05 : 0.045, foot ? 0.085 : 0.06, 0.024);
    palm->pos.y = foot ? 0.06 : 0.05;
  for (int k = 0; k < 4; k++) { Node* f = h.f[k] = g->add(new Node); f->at((k - 1.5) * 0.021, foot ? 0.13 : 0.1, 0); Node* a = mk(cylG, skin, f);
    a->scale.set(0.009, 0.036, 0.009); a->pos.y = 0.018; Node* j = h.j[k] = f->add(new Node); j->pos.y = 0.036; Node* b = mk(cylG, skin, j);
    b->scale.set(0.0085, 0.03, 0.0085); b->pos.y = 0.015; Node* kn = mk(sphG, skin, j); kn->scale.setScalar(0.0092); Node* tp = mk(sphG, skin, j);
    tp->scale.setScalar(0.0086); tp->pos.y = 0.03; }
  h.th = g->add(new Node); h.th->at(-side * 0.04, 0.04, 0.012); Node* t = mk(cylG, skin, h.th); t->scale.set(0.011, 0.045, 0.011); t->pos.y = 0.022; return h;
}
// ---- the shapes: smooth bodies of overlapping rounded limbs, as in beastbody.cpp, built in the body's own frame (+Y spine, -Z chest, +X right)
struct Lump { V a, b; double ra, rb; };
static double lumps(const std::vector<Lump>& l, const V& p, double k) {
  double s = 0; for (auto& q : l) { const V ab = q.b.clone().sub(q.a); V ap = p.clone().sub(q.a);
    const double t = clamp(ap.dot(ab) / std::max(1e-9, ab.lengthSq()), 0, 1), d = ap.addScaledVector(ab, -t).length() - lerp(q.ra, q.rb, t);
    s += exp(-clamp(d / k, -40, 40)); } return -k * log(std::max(s, 1e-30));
}
static Geo* moulded(const std::vector<Lump>& l, double cell, const std::function<Color(const V&, const V&)>& coat) {
  V lo{1e9, 1e9, 1e9}, hi{-1e9, -1e9, -1e9}; for (auto& q : l) for (const V& p : {q.a, q.b}) { const double r = std::max(q.ra, q.rb) + 0.05;
    lo = {std::min(lo.x, p.x - r), std::min(lo.y, p.y - r), std::min(lo.z, p.z - r)};
    hi = {std::max(hi.x, p.x + r), std::max(hi.y, p.y + r), std::max(hi.z, p.z + r)}; }
  auto* g = new Geo(isoMesh(lo, hi, cell, [&](const V& p) { return lumps(l, p, 0.022); })); g->each([&](Vtx& v) {
    const Color c = coat({v.p[0], v.p[1], v.p[2]}, {v.n[0], v.n[1], v.n[2]});
    v.c[0] = (float)c.r; v.c[1] = (float)c.g; v.c[2] = (float)c.b; }); return g;
}
static Color coatAt(const V& p, const V& n) { Color back(0.30, 0.20, 0.12), front(0.52, 0.40, 0.29); Color c = back;
  c.lerp(front, smooth(0.1, -0.7, n.z) * smooth(0.36, 0.2, p.y)); c.scale(0.9 + 0.2 * vnoise(p.x * 40, p.y * 40 + p.z * 30)); return c; }
static Geo* limbShape(double swell, double at, double end) {   // a limb along +y from -0.5 (the joint it hangs from) to 0.5, its muscle swelling part way down
  Geo g; const int R = 14, S = 12; for (int s = 0; s <= S; s++) { const double u = (double)s / S, r = lerp(1, end,
    u) * (1 + swell * exp(-sq((u - at) / 0.22))) * (u < 0.06 ? 0.8 + u * 3.3 : 1);
    for (int k = 0; k <= R; k++) { const double a = (double)k / R * TAU; g.vert(sin(a) * r, u - 0.5, cos(a) * r, sin(a), 0, cos(a), (double)k / R, u); } }
  for (int s = 0; s < S; s++) for (int k = 0; k < R; k++) { const uint32_t a = s * (R + 1) + k, b = a + R + 1; g.tri(a, b, a + 1); g.tri(a + 1, b, b + 1); }
  g.normals(); g.each([](Vtx& v) { const Color c = coatAt({0, 0.5, 0}, {v.n[0], v.n[1], 0.3}); v.c[0] = (float)c.r; v.c[1] = (float)c.g; v.c[2] = (float)c.b; });
    return own(std::move(g));
}
static Geo *upperArm, *foreArm, *thigh, *shin;
static Node* dotNode(uint32_t c) { static Geo* g = own(gTorus(1, 0.22, 8, 32)); Mat* m = mat(Color(c)); m->type = Shade::Basic; m->transparent = true; m->opacity = 0.95;
  m->depthTest = m->tone = false; Node* n = scene.add(new Node(g, m)); n->order = 10; n->visible = false; return n; }
void buildBody() {
  bodyNode = scene.add(new Node); bodyNode->visible = false; cylT = own(gCylinder(0.78, 1, 1, 14)); cylG = own(gCylinder(1, 1, 1, 10)); sphG = own(gSphere(1, 18, 12));
    Mat *fur = mat(C(0x5e3e26))->carve(Relief::Fur, 4.2, 0.011), *skin = mat(C(0x3a2a21), 0.7)->carve(Relief::Rind, 9, 0.0022), *bel = mat(C(0x96765a))->carve(Relief::Fur, 4.2,
      0.011);
  (void)bel; Mat* coat = mat({1, 1, 1})->carve(Relief::Fur, 4.2, 0.011); coat->vcol = true;
  // ribs, belly, shoulders and hips melt into one body; the head is drawn only in shadow, since a monkey does not see its own head
  trunkN = mk(moulded({{{0, 0.25, 0.01}, {0, 0.08, -0.01}, 0.135, 0.15}, {{0, 0.06, -0.012}, {0, -0.12, 0}, 0.14, 0.118}, {{0, -0.13, 0.01}, {0, -0.23, 0.025}, 0.13, 0.12},
    {{-0.13, 0.25, 0.015}, {0.13, 0.25, 0.015}, 0.07, 0.07}, {{-0.08, -0.2, 0.02}, {0.08, -0.2, 0.02}, 0.09, 0.09}, {{0, 0.27, 0.0}, {0, 0.31, -0.02}, 0.06, 0.05}}, 0.016,
      coatAt), coat, bodyNode);
  headN = mk(moulded({{{0, 0, 0.01}, {0, 0.02, -0.03}, 0.075, 0.07}, {{0, -0.02, -0.06}, {0, -0.035, -0.105}, 0.045, 0.03}, {{-0.065, 0.02, 0.01}, {-0.075, 0.03, 0.015}, 0.022,
    0.018},
    {{0.065, 0.02, 0.01}, {0.075, 0.03, 0.015}, 0.022, 0.018}, {{0, 0.035, -0.05}, {0, 0.04, -0.06}, 0.06, 0.05}}, 0.009, coatAt), coat, bodyNode); headN->shadowOnly = true;
  upperArm = limbShape(0.18, 0.35, 0.72); foreArm = limbShape(0.1, 0.25, 0.62); thigh = limbShape(0.25, 0.3, 0.7); shin = limbShape(0.14, 0.22, 0.58);
  for (int i = 0; i < 4; i++) {
    LB[i].upN = mk(LIMBS[i].arm ? upperArm : thigh, coat, bodyNode); LB[i].lo = mk(LIMBS[i].arm ? foreArm : shin, coat, bodyNode);
      LB[i].hand = buildHand(!LIMBS[i].arm, LIMBS[i].side, skin);
    LB[i].dot = dotNode(LIMBS[i].arm ? 0x6dff4a : 0x4ac8ff); } itemDot = dotNode(0xffd23a); for (auto& t : tailN) t = mk(cylG, fur, bodyNode);
}
static void placeCyl(Node* m, const V& a, const V& b, double r) { V d; d.subVectors(b, a); double L = d.length(); if (!L) L = 1e-4;
  m->pos = a.clone().add(b).multiplyScalar(0.5); m->q.setFromUnitVectors(Yax, d.divideScalar(L)); m->scale.set(r, L, r); }
static void orient(Node* o, const V& yDir, const V& zHint) { V y = yDir, z = zHint, x; y.normalize(); z.addScaledVector(y, -zHint.dot(y)); if (z.lengthSq() < 1e-6) {
  z.set(1, 0, 0); z.cross(y); } z.normalize(); x.crossVectors(y, z); o->q.setBasis(x, y, z); }
// The four drawn limbs, worked out together before any is drawn, so that none is drawn through another or through the chest: an elbow or a knee that would be in the
// way swings round the line from shoulder to hand (which leaves both where they are), and a free hand moves aside.
struct Bent { V root, el, wr, dir, palm, side; double len = 0, up = 0, lo = 0; bool free = true, off = false; };
static Bent BENT[4]; static V bendWas[4];
static void setElbow(Bent& b, const V& want) {   // the elbow lies on a circle round the middle of the line from shoulder to wrist
  V mid = b.root.clone().add(b.wr).multiplyScalar(0.5); V ax = b.wr.clone().sub(b.root); const double d = ax.length(); if (d < 1e-5) return; ax.divideScalar(d);
  V s = want.clone().sub(mid); s.addScaledVector(ax, -s.dot(ax)); if (s.lengthSq() < 1e-9) s = b.side; s.normalize(); b.side = s;
  b.el = mid.addScaledVector(s, sqrt(std::max(0.0, b.len * b.len / 4 - d * d / 4)));
}
static double partLimbs(bool push) {   // returns the deepest overlap left
  double worst = 0; const std::pair<V, double> core[3] = {{{0, 0.2, 0}, 0.15}, {{0, 0.02, -0.01}, 0.14}, {{0, -0.18, 0.01}, 0.13}}; V c[3];
  for (int k = 0; k < 3; k++) toWorld(core[k].first, c[k]);
  for (int pass = 0; pass < (push ? 5 : 1); pass++) { worst = 0;
    for (int i = 0; i < 4; i++) for (int j = i + 1; j < 4; j++) { Bent &A = BENT[i], &B = BENT[j]; if (A.off || B.off) continue;
      for (int p = 0; p < 4; p++) { const bool la = p & 1, lb = p & 2; const V a0 = la ? A.el : A.root, a1 = la ? A.wr : A.el, b0 = lb ? B.el : B.root, b1 = lb ? B.wr : B.el;
        double s, t; nearest(a0, a1, b0, b1, s, t); V n = a0.clone().lerp(a1, s).sub(b0.clone().lerp(b1, t)); const double D = n.length(),
          over = (la ? A.lo : A.up) + (lb ? B.lo : B.up) - D; if (over <= 0 || D < 1e-5) continue;
        if (!(la && lb && s > 0.93 && t > 0.93 && !A.free && !B.free)) worst = std::max(worst, over);   // two hands may hold the same place
        if (!push) continue; n.divideScalar(D);
        auto move = [&](Bent& X, bool low, double u, double sign) { V el = X.el.clone(); if (low && X.free) X.wr.addScaledVector(n, sign * over * 0.6 * u);
          setElbow(X, el.addScaledVector(n, sign * over * (low ? 1.5 - u : 0.5 + u))); }; move(A, la, s, 1); move(B, lb, t, -1); } }
    for (int i = 0; i < 4; i++) { Bent& A = BENT[i]; if (A.off) continue; for (int k = 0; k < 3; k++) { const V ab = A.wr.clone().sub(A.el);
      const double s = clamp(c[k].clone().sub(A.el).dot(ab) / std::max(ab.lengthSq(), 1e-9), 0, 1); V n = A.el.clone().addScaledVector(ab, s).sub(c[k]);
        const double D = n.length(),
        over = core[k].second + A.lo - D; if (over <= 0 || D < 1e-5) continue; if (s < 0.9) worst = std::max(worst, over); if (!push) continue; n.divideScalar(D);
      if (A.free) A.wr.addScaledVector(n, over * s); setElbow(A, A.el.clone().addScaledVector(n, over * (1.4 - s))); } }
    if (worst < 1e-3) break; }
  return worst;
}
void updateBody(double dt, double t) {
  const V bX = V{1, 0, 0}.applyQuaternion(P.q), bY = V{0, 1, 0}.applyQuaternion(P.q), bZ = V{0, 0, 1}.applyQuaternion(P.q);
    const double walk = P.mode == Mode::Ground ? clamp(hypot(P.v.x, P.v.z) / 2.5, 0, 1) : 0;
  V a, b, r2, tgt, pn, tmp; trunkN->pos = P.x; trunkN->q = P.q;
    if (P.twist != 0) { Q half; half.setFromAxisAngle(Yax, P.twist * 0.5); trunkN->q.multiply(half); } toWorld(COLL[0].o, headN->pos); headN->q = camQ;
      const double gy = groundProbe(P.x).y;
    const bool playing = screenName == "game" && S.help;
  for (int i = 0; i < 4; i++) {
    Limb& l = LIMBS[i]; auto& g = P.grips[i]; double curl; V palm; limbRoot(i, r2);
      if (l.arm) r2.addScaledVector(bY, -0.08).addScaledVector(bZ, 0.05).addScaledVector(bX, l.side * 0.05); const double VL = l.arm ? l.L + 0.12 : l.L;
    if (g) { anchorOf(*g, r2, tgt); palm = gripNormal(*g, r2, pn).clone().negate(); curl = 0.95;
      if (g->seg && g->seg->r < 0.09 && l.arm) tgt.addScaledVector(camR, l.side * 0.055).addScaledVector(camU, i ? 0.07 : -0.03); }
    else if (l.arm && P.held[i]) { tgt = handPos(i); palm = camF; curl = 0.7; }
    else if (P.transit[i] > 0 && P.pending[i]) { anchorOf(*P.pending[i], r2, tgt); tgt.addScaledVector(P.pending[i]->surf ? P.pending[i]->n : up, 0.12); palm = camF; curl = 0.3; }
    else if (P.mode == Mode::Mount && l.arm) { tgt = P.mountAt; V ax = P.mountSeg ? P.mountSeg->ab.clone().normalize() : bX; if (ax.dot(bX) < 0) ax.negate();
      tgt.addScaledVector(ax, l.side * 0.22); tgt.y += 0.1; palm = V{0, -1, 0}; curl = 0.9; }
    else if (P.mode == Mode::Ground) { const double ph = P.phase + (i == 0 ? 0 : i == 1 ? PI : i == 2 ? PI * 0.5 : PI * 1.5);
      tgt.copy(r2).addScaledVector(bY, (l.arm ? 0.18 : -0.02) + sin(ph) * 0.22 * walk).addScaledVector(bX, l.side * 0.05);
      tgt.y = gy + 0.04 + std::max(0.0, cos(ph)) * 0.1 * walk; palm = bY.clone().negate(); curl = l.arm ? 1 : 0.25; }
    else if (P.mode == Mode::Swim) { const double ph = P.phase + i * PI * 0.5;
      tgt.copy(r2).addScaledVector(bY, (l.arm ? 0.3 : -0.35) + sin(ph) * 0.15).addScaledVector(bZ, -0.25 + cos(ph) * 0.1).addScaledVector(bX, l.side * 0.12);
      palm = bY.clone().negate(); curl = 0.2; }
    else if (l.arm) { tgt.copy(r2).addScaledVector(camF, INP.hold[i] ? 0.62 : 0.42).addScaledVector(camU, 0.04).addScaledVector(camR, l.side * 0.1); palm = camF;
      curl = INP.hold[i] ? 0.35 : 0.15; }
    else { tgt.copy(r2).addScaledVector(bY, -0.5).addScaledVector(bZ, -0.15); palm = bZ.clone().negate(); curl = 0.4; }
    if (!l.init) { l.vis = tgt; l.init = true; } l.vis.lerp(tgt, std::min(1.0, dt * (g ? 32 : 14))); l.curl += (curl - l.curl) * std::min(1.0, dt * 14);
    V dd; dd.subVectors(l.vis, r2); double d = dd.length(), Lv = VL * 0.98; if (d > Lv) { dd.multiplyScalar(Lv / d); d = Lv; l.vis = r2.clone().add(dd); } V dir = dd;
      dir.divideScalar(d ? d : 1), tmp = dir;
    V hint = l.arm ? bY.clone().negate().addScaledVector(bX, l.side * 0.7).addScaledVector(bZ, 0.3) : bZ.clone().negate().addScaledVector(bY, -0.2).addScaledVector(bX,
        l.side * 0.3); hint.addScaledVector(dir, -hint.dot(dir)).normalize();
    // the elbow goes on from where it was, so one that was pushed aside eases back
    V& was = bendWas[i]; if (was.lengthSq() > 0.5) hint = was.clone().lerp(hint, std::min(1.0, dt * 9)); Bent& B = BENT[i]; B.root = r2; B.wr = l.vis; B.dir = dir; B.palm = palm;
    B.len = VL; B.side = hint; B.free = !g; B.off = P.lost[i]; B.up = l.arm ? 0.046 : 0.065; B.lo = l.arm ? 0.038 : 0.05;
    setElbow(B, r2.clone().addScaledVector(dd, 0.5).add(hint));
  }
  limbOverlap = partLimbs(FAULT != Fault::GhostLimbs);
  for (int i = 0; i < 4; i++) {
    Limb& l = LIMBS[i]; auto& g = P.grips[i]; Bent& B = BENT[i]; bendWas[i] = B.side; r2 = B.root; if (B.free) l.vis = B.wr; const V palm = B.palm, el = B.el;
    V dir = B.wr.clone().sub(r2).normalize(); const V wr = B.wr.clone().addScaledVector(dir, -0.02);
      placeCyl(LB[i].upN, r2, el, l.arm ? 0.046 : 0.065); placeCyl(LB[i].lo, el, wr, l.arm ? 0.038 : 0.05);
    // the eye is never inside the body: a part that comes right up against it is not drawn, as the eye could not see it anyway
    auto away = [&](const V& p, const V& q) { V ab = q.clone().sub(p), ap = camPos.clone().sub(p);
      return ap.addScaledVector(ab, -clamp(ap.dot(ab) / std::max(ab.lengthSq(), 1e-9), 0, 1)).length(); };
    const bool hide = FAULT != Fault::EyeInside; if (i == 0) { eyeInBody = 0; for (const auto& [o, rr] : {std::pair<V, double>{{0, 0.2, 0}, 0.165}, {{0, 0.02, -0.01}, 0.15}, {{0,
      -0.18, 0.01}, 0.14}}) { V c; toWorld(o, c); eyeInBody = std::max(eyeInBody, rr - c.distanceTo(camPos)); } }
    eyeInBody = std::max({eyeInBody, (l.arm ? 0.06 : 0.075) - away(r2, el), 0.05 - away(el, wr)});   // how far the eye would be inside a drawn limb
    if (!hide) { LB[i].upN->visible = LB[i].lo->visible = LB[i].hand.g->visible = !P.lost[i]; continue; }
    // a part that is not drawn cannot be seen into
    if (away(r2, el) <= (l.arm ? 0.11 : 0.13)) eyeInBody = std::max(0.0, eyeInBody - 1); if (away(el, wr) <= 0.1) eyeInBody = std::max(0.0, eyeInBody - 1);
    LB[i].upN->visible = !P.lost[i] && away(r2, el) > (l.arm ? 0.11 : 0.13); LB[i].lo->visible = !P.lost[i] && away(el, wr) > 0.1;
      LB[i].hand.g->visible = !P.lost[i] && wr.distanceTo(camPos) > 0.11;
    Hand& h = LB[i].hand; h.g->pos = wr; orient(h.g, wr.clone().sub(el), palm); for (int k = 0; k < 4; k++) { h.f[k]->rot(l.curl * 1.35, 0, 0);
      h.j[k]->rot(l.curl * 1.6, 0, 0); } h.th->rot(l.curl * 0.9, 0, l.side * 0.9);
    Node* dot = LB[i].dot; dot->visible = false; if (playing && P.cand[i] && !g) { limbRoot(i, r2); anchorOf(*P.cand[i], r2, dot->pos); dot->visible = true;
      dot->q = camQ; dot->scale.setScalar(dot->pos.distanceTo(camPos) * (l.arm ? 0.016 : 0.011) * (1 + sin(t * 10) * 0.15)); }
  }
  const ItemCand& ic = itemCand[1] ? itemCand[1] : itemCand[0]; itemDot->visible = false; if (playing && ic) { itemDot->pos = ic.at();
    itemDot->visible = true; itemDot->q = camQ; itemDot->scale.setScalar(itemDot->pos.distanceTo(camPos) * 0.02 * (1 + sin(t * 8) * 0.2)); }
  toWorld({0, -0.3, 0.08}, b); V dir = bY.clone().multiplyScalar(-0.5).addScaledVector(bZ, 0.6).normalize();   // tail: a chain that lags behind the body's motion
  for (int k = 0; k < 9; k++) { dir.addScaledVector(up, 0.12 - (P.mode == Mode::Swing || P.mode == Mode::Suspend ? 0.25 : 0)).addScaledVector(bX,
      sin(t * 1.7 + k * 0.7) * 0.1).addScaledVector(P.v, -0.012).normalize(); a = b.clone().addScaledVector(dir, 0.1); placeCyl(tailN[k], b, a, 0.032 - k * 0.0024);
        tailN[k]->visible = a.distanceTo(camPos) > 0.08; b = a; }
}
