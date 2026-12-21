// What is left behind: footprints in snow, sand and mud, and blood. On snow a stain soaks outward and fades to pink; on earth it dries dark.
#include "beasts.h"

struct Mark { V p, n; double yaw, r, age = 0, life; int kind; bool snow; };   // kind: 0 cat, 1 hoof, 2 monkey, 3 blood
static std::vector<Mark> marks; static InstSet* sets[4]; static size_t oldest = 0; static int prints = 0; constexpr size_t MOST = 700;

static Geo printShape(int kind) {   // thin lenses pressed against the ground: a pad and its toes
  Geo g; auto pad = [&](double x, double z, double rx, double rz) { g.append(gSphere(1, 10, 6).scale(rx, 0.05, rz).translate(x, 0, z)); };
  if (kind == 0) { pad(-0.2, 0, 0.5, 0.55); for (int k = 0; k < 4; k++) pad(0.5 - fabs(k - 1.5) * 0.14, (k - 1.5) * 0.42, 0.22, 0.17); }
    else if (kind == 1) for (int s : {-1, 1}) pad(0, s * 0.26, 0.6, 0.21);
  else if (kind == 2) { pad(-0.1, 0, 0.62, 0.36); for (int k = 0; k < 4; k++) pad(0.72, (k - 1.5) * 0.22, 0.26, 0.08); pad(0.1, 0.5, 0.24, 0.09); } else { pad(0, 0, 0.8, 0.72);
    for (int k = 0; k < 7; k++) { const double a = k * 2.4, r = 0.8 + 0.3 * (k % 3); pad(cos(a) * r, sin(a) * r, 0.14 + 0.07 * (k % 2), 0.12); } }
  return g;
}
void initMarks() { for (int k = 0; k < 4; k++) { sets[k] = new InstSet((int)MOST); sets[k]->dynamic = true;
  Node* n = scene.add(new Node(own(printShape(k)), mat({1, 1, 1}, k == 3 ? 0.3 : 0.95), false, true)); n->inst = sets[k]; } }
static void add(Mark m) { Hn(m.p.x, m.p.z, m.n); m.p.y = H(m.p.x, m.p.z) + 0.004; if (marks.size() < MOST) marks.push_back(m); else { marks[oldest] = m;
  oldest = (oldest + 1) % MOST; } }
void markBlood(const V& at, double ml) {
  if (at.y - H(at.x, at.z) > 1.6 || at.y < H(at.x, at.z) - 0.5) return; const bool snow = matAt(at.x, at.z) == K::Snow; const double a = rnd(), b = rnd(); Mark m{};
    m.p = {at.x + (a - 0.5) * 0.25, 0, at.z + (b - 0.5) * 0.25}; m.yaw = a * TAU; m.r = 0.03 + 0.028 * sqrt(ml); m.life = snow ? 600 : 240; m.kind = 3; m.snow = snow; add(m);
    ev("blood", snow ? "snow" : "ground", "", ml);
}
void markPrint(const V& at, double yaw, double size, int kind) { const K k = matAt(at.x, at.z); Mark m{}; m.p = at; m.yaw = yaw; m.r = size;
  m.life = k == K::Snow ? 420 : k == K::Sand ? 90 : 150; m.kind = kind; m.snow = k == K::Snow; add(m); prints++; }
int printCount() { return prints; }
void updateMarks(double dt) {
  int at[4]{}; Q q, t; const V up{0, 1, 0};
  for (auto& m : marks) {
    // meltwater carries the stain outward
    m.age += dt * (1 + 3 * WX.rain + 6 * WX.snow); if (m.age > m.life) continue; const int i = at[m.kind]++; if (i >= (int)MOST) continue;
      const double gone = smooth(0.75, 1, m.age / m.life), soak = m.kind == 3 && m.snow ? 1 + 1.4 * (1 - exp(-m.age / 25)) : 1;
    t.setFromUnitVectors(up, m.n); t.multiply(q.setFromAxisAngle(up, m.yaw)); const double r = m.r * soak * (1 - gone * 0.5); sets[m.kind]->set(i, m.p, t, {r, r * (1 - gone), r});
    Color c = m.kind != 3 ? (m.snow ? Color(0.38, 0.45, 0.58) : Color(0.085, 0.062, 0.04)) : Color(0.34, 0.012, 0.01);
      if (m.kind == 3) c.lerp(m.snow ? Color(0.62, 0.16, 0.17) : Color(0.07, 0.015, 0.01), 1 - exp(-m.age / (m.snow ? 60 : 35))); sets[m.kind]->color(i, c);
  }
  for (int k = 0; k < 4; k++) { sets[k]->count = std::min(at[k], (int)MOST); sets[k]->dirty = true; }
}
