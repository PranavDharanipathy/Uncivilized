// Coconuts, bananas, peels, fish and shells: physics, picking, using, throwing.
#include "game.h"
#include "foliage.h"
#include "audio.h"
#include "forest.h"
std::vector<Item*> ITEMS;
V ItemCand::at() const { return item ? item->p : finger ? finger->p : wild ? wild->p : bug->p; }
const char* foodName(int f) { static const char* n[] = {"fig", "mango", "berries", "pine nuts", "bitterleaf", "aloe", "cinchona", "yarrow", "turmeric"}; return n[f]; }
static const struct { double food, water; uint32_t col; double r; } WILD[] = {{7, 3, 0x6a2a4a, 0.035}, {16, 9, 0xe0932e, 0.05}, {5, 3, 0x7a1630, 0.02}, {9, 0, 0x6b4a2a, 0.035},
  {1, 0, 0x3f7a2c, 0}, {1, 3, 0x6fa06a, 0}, {0, 0, 0x8a4a2a, 0}, {1, 0, 0xd8d4c0, 0}, {2, 0, 0xd88a1e, 0}}; ItemCand itemCand[2];
struct Def { double r, mass, rho, e; }; static const Def DEFS[] = {{0.12, 1.4, 620, 0.3}, {0.05, 0.15, 930, 0.2}, {0.05, 0.04, 450, 0.05}, {0.07, 0.35, 1040, 0.1}, {0.1, 0.25,
  500, 0.2}, {0.04, 0.08, 900, 0.15}, {0.02, 0.004, 600, 0.05}, {0.03, 0.25, 600, 0.25}};
const char* itemName(IT t) { static const char* n[] = {"coconut", "banana", "peel", "fish", "shell", "forage", "bug", "stick"}; return n[(int)t]; }
const char* nutName(Nut n) { static const char* s[] = {"intact", "cracked", "broken"}; return s[(int)n]; }
static double hardness(K k) { switch (k) { case K::Rock: case K::Cliff: return 1; case K::Wood: return 0.85; case K::Mud: return 0.15; case K::Sand: return 0.2;
  case K::Water: return 0; default: return 0.3; } }
Geo fishGeometry(double len, double hgt, double wid, uint32_t top, uint32_t belly, uint32_t stripe);

// a banana finger: curved, tapered, five-sided; bends up toward the light
static Geo fingerGeometry() {
  Geo g; const int N = 14, M = 5;
  for (int i = 0; i <= N; i++) {
    double t = (double)i / N, cx = sin(t * 1.1) * 0.07, cy = t * 0.2, tx = cos(t * 1.1) * 0.077, ty = 0.2, l = hypot(tx, ty), nx = ty / l, ny = -tx / l,
      k = (0.35 + 0.65 * sin(PI * clamp(t * 1.08, 0, 1))) * 0.024;
    for (int j = 0; j <= M; j++) { double a = (double)j / M * TAU, c = cos(a), s = sin(a); g.vert(cx + nx * c * k, cy + ny * c * k, s * k, nx * c, ny * c, s, t, (double)j / M); }
  }
  for (int i = 1; i <= N; i++) for (int j = 1; j <= M; j++) { uint32_t a = (M + 1) * (i - 1) + j - 1, b = (M + 1) * i + j - 1, c = b + 1, d = a + 1; g.tri(a, b, d);
    g.tri(b, c, d); }
  return g.normals();
}
static Geo peelGeometry() {   // four limp strips joined at the stalk
  Geo g; for (int k = 0; k < 4; k++) { const double a = k / 4.0 * TAU + 0.3; addLeaf(g, {0, 0.018, 0}, {cos(a), 0, sin(a)}, {-sin(a), 0, cos(a)}, 0.115, 0.05, 0.007, 0.014, {1, 1,
    1}, 3); } return g.normals();
}
static Color bananaColor(double r) { Color c = r < 0.5 ? Color(lerp(0.35, 0.75, r * 2), lerp(0.55, 0.72, r * 2), lerp(0.12, 0.1, r * 2)) : Color(lerp(0.92, 0.95, r - 0.5),
  lerp(0.8, 0.7, (r - 0.5) * 2), 0.15); return c.toLinear(); }
static struct { Geo *nut, *half, *halfIn, *crack, *finger, *peel, *fish; Mat *husk[3], *meat, *crackM, *fishM; } A; static InstSet* fingerSet;
  static std::vector<std::pair<BananaPlant*, int>> FR;
static V handTmp;

static void showKind(Item* it) {   // fruit, herbs and insects take their looks from what they are
  if (it->type == IT::Bug) { static Mat* m = nullptr; if (!m) { m = mat({1, 1, 1}, 0.45); m->vcol = m->dbl = true; }
    it->g->add(new Node(bugGeo(it->sub), m, true))->scale.setScalar(1.25); return; }
  static Geo *ball = own(gSphere(1, 14, 10)), *herbs[5]; static Mat* leaf = nullptr; if (!leaf) { leaf = mat({1, 1, 1}, 0.7); leaf->vcol = true; for (int k = 0; k < 5;
    k++) herbs[k] = own(herbPlant(k)); }
  if (it->sub >= (int)Fo::Bitterleaf) { Node* n = it->g->add(new Node(herbs[it->sub - (int)Fo::Bitterleaf], leaf, true)); n->scale.setScalar(0.3); n->pos.y = -0.08; }
  else { it->mat = mat(C(WILD[it->sub].col), 0.45)->carve(Relief::Rind, 11, 0.004); const int m = it->sub == (int)Fo::Berry ? 5 : 1; for (int k = 0; k < m; k++) {
    Node* n = it->g->add(new Node(ball, it->mat, true)); n->scale.setScalar(WILD[it->sub].r); n->at(m > 1 ? cos(k * 2.4) * 0.022 : 0, m > 1 ? 0.012 * (k % 2) : 0,
    m > 1 ? sin(k * 2.4) * 0.022 : 0); } }
}
Item* makeItem(IT type, const V& p, double ripe) {
  auto* it = new Item{}; const Def& d = DEFS[(int)type]; it->type = type; it->p = p; double a = R() * 3, b = R() * 3, c = R() * 3; it->q.setXYZ(a, b, c); it->r = d.r;
    it->mass = d.mass; it->rho = d.rho; it->e = d.e; it->ripe = ripe;
  Node* g = it->g = scene.add(new Node); g->pos = p; auto own_ = [&](Color col, double rough) { return it->mat = mat(col, rough)->carve(Relief::Rind, 6, 0.0045); };
  switch (type) {
    case IT::Coconut: { Mat* hm = A.husk[ripe > 0.6 ? 1 : 0]; it->whole = g->add(new Node(A.nut, hm, true)); it->crackLine = g->add(new Node(A.crack, A.crackM));
      it->crackLine->visible = false; it->halves = g->add(new Node); it->halves->visible = false;
      for (int sd : {1, -1}) { Node* h = it->halves->add(new Node); h->add(new Node(A.half, hm, true)); h->add(new Node(A.halfIn, A.meat)); h->rot(sd < 0 ? PI : 0, 0, sd * 0.5);
        h->pos.x = sd * 0.09; } break; }
    case IT::Banana: g->add(new Node(A.finger, own_(bananaColor(ripe), 0.55), true))->at(0, -0.1, 0); break;
    case IT::Peel: own_(bananaColor(0.9), 0.7); g->add(new Node(A.peel, it->mat, true)); it->life = 180; break;
    case IT::Fish: g->add(new Node(A.fish, A.fishM, true)); break;
    case IT::Shell: for (int sd : {1, -1}) { Node* h = g->add(new Node(A.half, A.husk[2], true)); h->pos.x = sd * 0.1; if (sd < 0) h->rot(PI, 0, 0); } it->life = 240; break;
    case IT::Stick: { static Geo* sg = own(stickShape()); static Mat* sm = nullptr; if (!sm) { sm = mat({0.27, 0.21, 0.15}, 0.95)->carve(Relief::Bark, 3, 0.006, true); }
      Node* n = g->add(new Node(sg, sm, true, true)); const double L = 0.5 + rnd() * 0.9; n->scale.set(L, 1, 1); it->ripe = L; break; }
    default: break;   // see showKind
  }
  ITEMS.push_back(it); return it;
}
void removeItem(Item* it) { if (it->g) { scene.remove(it->g); it->g = nullptr; } it->state = Item::Gone; }
static void setNut(Item* it, Nut s) { it->nut = s; it->whole->visible = s != Nut::Broken; it->crackLine->visible = s == Nut::Cracked; it->halves->visible = s == Nut::Broken;
  if (s == Nut::Broken) it->water = 0; }
static void placeFinger(int i) { auto& f = FR[i].first->fingers[FR[i].second]; if (f.taken) fingerSet->zero(i); else { Q q;
  fingerSet->set(i, f.p, q.setYXZ(-0.5, -f.a + PI / 2, 0), {1, 1, 1}); fingerSet->color(i, bananaColor(f.ripe)); } fingerSet->dirty = true; }
void buildItems() {
  Geo nut = gSphere(0.12, 16, 12).scale(1, 1.12, 1); nut.each([](Vtx& v) { double k = 1 + 0.04 * cos(atan2(v.p[2], v.p[0]) * 3); v.p[0] = (float)(v.p[0] * k);
    v.p[2] = (float)(v.p[2] * k); }).normals();
  A.nut = own(nut); A.half = own(gSphere(0.12, 14, 8, 0, TAU, 0, PI / 2).scale(1, 1.12, 1)); A.halfIn = own(gCircle(0.105, 16).rotX(PI / 2)) /* surface: closes the half shell */;
    A.crack = own(gTorus(0.121, 0.005, 4, 28).rotX(PI / 2)); A.finger = own(fingerGeometry()); A.peel = own(peelGeometry());
    A.fish = own(fishGeometry(0.26, 0.08, 0.04, 0x4d6a5a, 0xd8dcd6, 0x2f4a3a));
  uint32_t hc[] = {0x6b8a2c, 0x8a6a3a, 0x5a4026}; for (int i = 0; i < 3; i++) A.husk[i] = mat(C(hc[i]), 0.85)->carve(i ? Relief::Husk : Relief::Rind, i ? 4.5 : 6,
    i ? 0.009 : 0.004); A.meat = mat(C(0xf4f1e6), 0.6)->carve(Relief::Rind, 7, 0.003); A.crackM = mat(Color(0x1a1208));
    A.crackM->type = Shade::Basic; A.fishM = mat({1, 1, 1}, 0.4)->carve(Relief::Scales, 9, 0.002); A.fishM->vcol = true; A.fishM->metal = 0.2;
  for (auto* p : PALMS) for (auto& s : p->slots) { double ripe = R(); Item* it = makeItem(IT::Coconut, s, ripe); it->state = Item::Tree; it->palm = p; p->nuts++; }
  for (auto* B : BPLANTS) for (int k = 0; k < (int)B->fingers.size(); k++) FR.push_back({B, k}); fingerSet = new InstSet((int)FR.size()); fingerSet->dynamic = true;
    Node* n = scene.add(new Node(A.finger, mat({1, 1, 1}, 0.55)->carve(Relief::Rind, 6, 0.0045), true)); n->inst = fingerSet; for (int i = 0; i < (int)FR.size();
      i++) placeFinger(i);
}
void ripenBananas(double dt) { int tick = (int)floor(gameTime); for (int i = 0; i < (int)FR.size(); i++) { auto& f = FR[i].first->fingers[FR[i].second];
  if (f.taken || f.ripe >= 1) continue; f.ripe = std::min(1.0, f.ripe + dt / 2400); if ((i + tick) % 240 == 0) placeFinger(i); } }

// ================================================================= physics
static void impact(Item* it, double speed, K kind) {
  if (it->type != IT::Coconut || it->nut == Nut::Broken || FAULT == Fault::NoBreak) return; const bool hard = hardness(kind) > 0.7;
    const double crackAt = hard ? 6.5 : 10.5, breakAt = hard ? 10.5 : 11.6;
  if (speed >= breakAt) { setNut(it, Nut::Broken); AU.breakNut(); emitP(it->p, 40, 2.2, 0xeef6ff, 1.2); emitP(it->p, 10, 1, 0xf4f1e6, 1);
    ev("coconut_break", "", kname(kind), speed); toastMaybe("The coconut split — the water spilled out", "You can still eat the meat"); }
  else if (speed >= crackAt && it->nut == Nut::Intact) { setNut(it, Nut::Cracked); AU.crack(); ev("coconut_crack", "impact", kname(kind), speed);
    toastMaybe("Cracked it!", "Use it to drink the water"); }
  else if (speed > 2) AU.thud(speed * 0.4);
}

void kickItems() {   // a body that runs into a loose thing shoves it along
  V cw; for (Item* it : ITEMS) { if (it->state != Item::Free || fabs(it->p.x - P.x.x) > 1.2 || fabs(it->p.z - P.x.z) > 1.2) continue;
    for (auto& c : COLL) { toWorld(c.o, cw); V d = it->p.clone().sub(cw); const double L = d.length(), m = c.r + it->r + (it->type == IT::Stick ? it->ripe * 0.35 : 0);
      if (L >= m || L < 1e-6) continue;
      d.divideScalar(L); it->p.addScaledVector(d, m - L); const double push = P.v.dot(d) - it->v.dot(d); if (push > 0) {
        it->v.addScaledVector(d, push * 1.3).add({0, push * 0.15, 0}); it->spin.add({d.z * push * 9, 0, -d.x * push * 9});
        it->rest = false; it->restT = 0; if (push > 1) { AU.at(it->p, 0.6).step(K::Wood, push, 0); ev("kick", itemName(it->type)); } } } }
}
static std::vector<std::pair<int, std::vector<Item*>>> strewn;   // which places have their sticks out
void litterSticks() {
  auto spawn = [](double x, double z, Dice& d, std::vector<Item*>& out) { const double h = H(x, z); if (waterInfo(x, z).y > h - 0.1) return;
    Item* it = makeItem(IT::Stick, {x, h + 0.03, z}); it->q.setFromAxisAngle({0, 1, 0}, d() * TAU); it->rest = true; out.push_back(it); };
  if (strewn.empty()) { Dice d(97); std::vector<Item*> isle; for (Seg* s : segs) if (s->kind == K::Trunk && !s->prev && d() < 0.45) for (int k = 0; k < 2; k++) {
    const double a = d() * TAU, r = d.in(0.8, 3.5); spawn(s->a.x + cos(a) * r, s->a.z + sin(a) * r, d, isle); } strewn.push_back({-1, isle}); }
  for (Chunk* c : NEARBY) { const int key = c->cx * 8192 + c->cz; bool have = false; for (auto& [k, v] : strewn) if (k == key) have = true; if (have || c->trees.empty()) continue;
    Dice d((uint32_t)key * 2654435761u ^ 77u); std::vector<Item*> v; for (auto& t : c->trees) if (d() < 0.5) { const double a = d() * TAU, r = d.in(1, 4); double h;
      if (plantable(t.p.x + cos(a) * r, t.p.z + sin(a) * r, h, 0.9)) spawn(t.p.x + cos(a) * r, t.p.z + sin(a) * r, d, v); } strewn.push_back({key, v}); }
  for (size_t i = strewn.size(); i-- > 1;) { const int key = strewn[i].first, cx = (int)floor((double)key / 8192 + 0.5), cz = key - cx * 8192; bool near_ = false;
    for (Chunk* c : NEARBY) if (c->cx == cx && c->cz == cz) near_ = true;
    if (near_) continue; for (Item* it : strewn[i].second) if (it->state == Item::Free) removeItem(it); strewn.erase(strewn.begin() + i); }
}
void updateItems(double dt) {
  const int steps = std::max(1, (int)ceil(dt * 120)); const double h = dt / steps; static std::vector<Boulder*> bl; V n, t, p;
  for (int k = (int)ITEMS.size() - 1; k >= 0; k--) {
    Item* it = ITEMS[k]; if (it->state == Item::Gone) { for (auto& c : itemCand) if (c.item == it) c = {}; delete it; ITEMS.erase(ITEMS.begin() + k); continue; }
      if (it->state == Item::Tree || it->rest) { if (!it->life) continue; }
    if (it->life > 0) {
      it->age += dt; if (it->type == IT::Peel) { double a = clamp(it->age / it->life, 0, 1); it->mat->color = bananaColor(0.9).lerp(Color(0.12, 0.07, 0.02), smooth(0.05, 0.6, a));
        it->g->scale.setScalar(1 - smooth(0.7, 1, a) * 0.9); }
      if (it->age >= it->life && it->state == Item::Free) { if (it->type == IT::Peel) ev("peel_decayed"); removeItem(it); continue; }
    }
    if (it->state == Item::Held) { it->p = handPos(it->hand); it->g->pos = it->p; it->g->q = P.gaze; continue; } if (it->rest) continue;
    for (int s = 0; s < steps; s++) {
      it->v.y -= G * h; Water wi; waterAt(it->p, wi); if (wi.y > -1e8) wi.y += rippleAt(it->p.x, it->p.z);
        if (it->v.length() > 1 && it->mass < 0.1) it->v.addScaledVector(windAt(it->p).sub(it->v), h * 1.2);
        double sub = clamp((wi.y - (it->p.y - it->r)) / (2 * it->r), 0, 1);
      if (sub > 0) { it->v.y += 1000 * G / it->rho * sub * h; t = wi.cur; t.sub(it->v); it->v.addScaledVector(t, std::min(1.0, h * 3 * sub)); if (!it->wet && sub > 0.2) {
        it->wet = true; if (it->v.length() > 2) splash(it->p, it->v.length() * 0.5); } } else { it->wet = false; it->v.multiplyScalar(1 - 0.01 * h); }
      it->p.addScaledVector(it->v, h); double gy = floorAt(it->p);
      if (it->p.y - it->r < gy) { Hn(it->p.x, it->p.z, n); double vn = it->v.dot(n); it->p.y = gy + it->r;
        if (vn < 0) { impact(it, -vn, vn < -2 ? matAt(it->p.x, it->p.z) : K::Ground); it->v.addScaledVector(n, -(1 + it->e) * vn); t = it->v; t.addScaledVector(n, -it->v.dot(n));
          it->v.addScaledVector(t, -std::min(1.0, h * (it->type == IT::Coconut ? 2.5 : 8))); it->spin.crossVectors(n, it->v).divideScalar(it->r); } }
      for (Seg* sg : query(it->p, it->r + 0.6)) { if (sg->kind == K::Vine) continue; segPt(sg, segT(it->p, sg), p); n.subVectors(it->p, p);
        double d = n.length(), md = sg->cr + it->r; if (d < md && d > 1e-5) { n.divideScalar(d); it->p.addScaledVector(n, md - d); double vn = it->v.dot(n); if (vn < 0) {
        impact(it, -vn, K::Wood); it->v.addScaledVector(n, -(1 + it->e) * vn); it->v.multiplyScalar(0.97); } } }
      boulderNear(it->p, it->r + 0.2, bl); for (Boulder* b : bl) { double sd = boulderSD(*b, it->p, n) - it->r; if (sd < 0) { it->p.addScaledVector(n, -sd);
        double vn = it->v.dot(n); if (vn < 0) { impact(it, -vn, K::Rock); it->v.addScaledVector(n, -(1 + it->e) * vn); } } }
    }
    // a stick rolls about its own length only
    if (it->type == IT::Stick) { const V ax = V{1, 0, 0}.applyQuaternion(it->q); it->spin = ax.clone().multiplyScalar(it->spin.dot(ax)); }
    if (it->spin.lengthSq() > 1e-6) { Q q; V ax = it->spin; it->q.premultiply(q.setFromAxisAngle(ax.normalize(), it->spin.length() * dt)); it->spin.multiplyScalar(exp(-dt * 1.5));
      }
    if (it->v.lengthSq() < 0.0025 && fabs(it->p.y - it->r - H(it->p.x, it->p.z)) < 0.03) { it->restT += dt; if (it->restT > 1) { it->rest = true; it->v.set(0, 0, 0); } }
      else it->restT = 0;
    it->g->pos = it->p; it->g->q = it->q;
  }
}
static void wake(Item* it) { it->rest = false; it->restT = 0; }

// ================================================================= hands
V handPos(int i) { return head.clone().addScaledVector(camF, 0.34).addScaledVector(camU, -0.17).addScaledVector(camR, LIMBS[i].side * 0.13); }
ItemCand findItem(int i) {
  ItemCand best; if (P.held[i]) return best; V root, t; limbRoot(i, root); const double reach = LIMBS[i].L + 0.3;
  auto score = [&](const V& p) { double d = root.distanceTo(p); if (d > reach) return 1e9; t.subVectors(p, head); double L = t.length(); if (!L) L = 1;
    double an = acos(clamp(t.dot(camF) / L, -1, 1)); return an > 0.75 ? 1e9 : d * 0.6 + an; };
  for (Item* it : ITEMS) { if (it->state > Item::Tree || fabs(it->p.x - root.x) > reach + 0.3 || fabs(it->p.z - root.z) > reach + 0.3) continue; double s = score(it->p);
    if (s < best.score) { best.score = s; best.item = it; best.finger = nullptr; } }
  int gi = 0; for (auto* B : BPLANTS) { if (fabs(B->bunchTop.x - root.x) <= reach + 0.6 && fabs(B->bunchTop.z - root.z) <= reach + 0.6) for (int k = 0; k < (int)B->fingers.size();
    k++) { auto& f = B->fingers[k]; if (f.taken) continue; double s = score(f.p) + 0.05; if (s < best.score) { best.score = s; best.finger = &f; best.item = nullptr;
    best.gi = gi + k; } } gi += (int)B->fingers.size(); }
  for (Forage* f : forageNear(root, reach + 0.2)) { const double lift = f->kind >= Fo::Bitterleaf ? 0.2 : 0, s = score(f->p.clone().add({0, lift, 0})) + 0.04;
    if (s < best.score) { best = {}; best.score = s; best.wild = f; } }
  // only one you are looking straight at: the same button grabs branches
  for (Bug& b : BUGS) if (b.alive && acos(clamp(b.p.clone().sub(head).normalize().dot(camF), -1, 1)) < 0.2) { const double s = score(b.p) - 0.1;
    if (s < best.score) { best = {}; best.score = s; best.bug = &b; } }
  return best;
}
void pickUp(int i, const ItemCand& c) {
  Item* it; if (c.wild) { if (c.wild->gone > 0) return; c.wild->gone = 420; it = makeItem(IT::Forage, c.wild->p); it->sub = (int)c.wild->kind; showKind(it);
    ev("pick", foodName(it->sub)); }
  else if (c.bug) {   // a snatch can miss, and a fast insect is harder to take
    AU.throwS(); if (!c.bug->alive || FAULT == Fault::NoCatch || rnd() < 0.12 + c.bug->v.length() * 0.06) { c.bug->v.addScaledVector(camR, rnd() < 0.5 ? 4 : -4).add({0, 2, 0});
      ev("bug_miss"); return; }
    c.bug->alive = false; c.bug->t = 8; it = makeItem(IT::Bug, c.bug->p); it->sub = c.bug->kind; showKind(it); ev("catch", bugName(it->sub)); ev("pick", "bug");
      toastMaybe(std::string("Caught a ") + bugName(it->sub), "Use to eat"); }
  else if (c.finger) { if (c.finger->taken) return; c.finger->taken = true; placeFinger(c.gi); it = makeItem(IT::Banana, c.finger->p, c.finger->ripe);
    ev("pick", "banana", "", c.finger->ripe); }
  else { it = c.item; if (it->state > Item::Tree) return; ev("pick", itemName(it->type), it->palm ? "palm" : "ground"); if (it->state == Item::Tree && it->palm) it->palm->nuts--;
    wake(it); it->palm = nullptr; }
  it->state = Item::Held; it->hand = i; P.held[i] = it; P.grips[i].reset(); AU.pick(it->type == IT::Coconut ? K::Palm : it->type == IT::Banana ? K::Stem : K::None);
    for (auto& k : itemCand) k = {};
}
void releaseItem(int i, bool thro) {
  Item* it = P.held[i]; if (!it) return; P.held[i] = nullptr; it->state = Item::Free; it->hand = -1; wake(it); it->p = handPos(i); it->v = P.v;
  if (thro) { it->v.addScaledVector(camF, 9).addScaledVector({0, 1, 0}, 1.2); it->spin.set(rnd() * 8, rnd() * 8, rnd() * 8); AU.throwS(); }
    ev(thro ? "throw" : "drop", itemName(it->type)); P.handLock[i] = true;
}
static K hardNear(const V& p) {   // something hard near the hand to smash a coconut on
  static std::vector<Boulder*> bl; boulderNear(p, 0.6, bl); for (Boulder* b : bl) if (p.distanceTo(b->c) < b->r + 0.55) return K::Rock; V q;
  for (Seg* s : query(p, 0.8)) { if (!s->hard) continue; segPt(s, segT(p, s), q); if (p.distanceTo(q) < s->r + 0.5) return K::Wood; }
    return p.y - H(p.x, p.z) < 0.7 && matAt(p.x, p.z) == K::Rock ? K::Rock : K::None;
}
static void swapHeld(int i, IT t) { removeItem(P.held[i]); Item* n = makeItem(t, handPos(i)); n->state = Item::Held; n->hand = i; P.held[i] = n; }
bool useItem(int i) {
  Item* it = P.held[i]; if (!it) return false;
  if (it->type == IT::Banana) { bool ripe = it->ripe > 0.45; feed(ripe ? 18 : 7, ripe ? 3 : -2); AU.eat(); if (ripe) AU.chatter(); ev("eat", "banana"); swapHeld(i, IT::Peel);
    toastMaybe(ripe ? "Mmm, banana" : "Ugh — unripe", "Throw the peel away"); return true; }
  if (it->type == IT::Coconut) {
    if (it->nut == Nut::Intact) {
      K hard = hardNear(handPos(i)); if (hard == K::None) { toastMaybe("Need something hard", "Smash it on rock or wood"); return false; }
      it->crack += 0.36 + rnd() * 0.1; AU.crack(); P.landDip = 0.04; rumble(0.6, 0.4, 90); emitP(handPos(i), 6, 1, 0x8a6a3a, 1); ev("smash", "", kname(hard), it->crack);
        if (it->crack >= 1) { setNut(it, Nut::Cracked); ev("coconut_crack", "smash", kname(hard)); toastMaybe("Cracked open!", "Use again to drink"); } return true;
    }
    if (it->nut == Nut::Cracked && it->water > 0) { it->water = 0; drink(35); AU.drink(); ev("drink", "coconut"); toastMaybe("Coconut water", "Use again to eat the meat");
      return true; }
    feed(28, 0); AU.eat(); ev("eat", "coconut"); swapHeld(i, IT::Shell); toastMaybe("Coconut meat", "Drop the empty shell"); return true;
  }
  if (it->type == IT::Bug) { feed(bugFood(it->sub), 0.5); AU.eat(); ev("eat", "bug"); toastMaybe("Crunchy", "Insects are good food"); removeItem(it); P.held[i] = nullptr;
    return true; }
  if (it->type == IT::Forage) { const int f = it->sub; feed(WILD[f].food, WILD[f].water); AU.eat(); ev("eat", foodName(f)); if (f >= (int)Fo::Bitterleaf) treat(f); removeItem(it);
    P.held[i] = nullptr; return true; }
  if (it->type == IT::Fish) { if (SV.on && rnd() < 0.08) BODY.ill.parasites = std::max(BODY.ill.parasites, 0.12); feed(24, 2); AU.eat(); ev("eat", "fish"); removeItem(it);
    P.held[i] = nullptr; return true; } return false;
}
bool tryDrinkWater() {   // straight from the surface
  if (P.headDepth < -0.32) return false; Water here; waterAt(head, here); K wk = P.waterKind != K::None ? P.waterKind : here.kind; if (wk == K::None) return false;
  if (SV.on && (wk == K::Pond || wk == K::Lake) && rnd() < 0.05) BODY.ill.parasites = std::max(BODY.ill.parasites, 0.1);   // still water is not always clean
  if (wk == K::Ocean) { drink(-6); ev("drink", "ocean"); toastMaybe("Salt water!", "It makes you thirstier"); return true; } drink(14); AU.drink(); ev("drink", kname(wk));
    return true;
}
