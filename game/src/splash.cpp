// What flies when water is hit, breaks or falls over stones: crowns, jets, spray and drips, all of them drops on their own paths. And the seeds that show how the air moves.
#include "audio.h"
#include "beasts.h"
#include "forest.h"
#include "heat.h"
#include "land.h"
#include "water.h"

// A body that goes in fast pushes the water aside: a crown of drops goes up round the hole, the hole closes from its sides, and where they meet a thin jet shoots up from the
// middle (research note 2026-12-21-water-air-heat: Aristoff and Bush for the time the hole takes to close, Worthington for the jet).
struct Jet { V at; double wait = 0, up = 0, r = 0; }; static Jet jets[16]; static int jetK = 0;
// Drops, seeds and spray draw on luck of their own. With rnd() they would shift every later throw of the game's dice: where you wake, what the animals do.
static Dice chance(4177);
void splash(const V& at, double s) {
  stir(at, -0.02 - s * 0.014, 0.22 + s * 0.03); AU.splash(s); const double r0 = 0.10 + 0.015 * s, top = std::min(s, 9.0); const int n = (int)std::min(260.0, 14 + top * top * 7);
  for (int i = 0; i < n; i++) { const double a = chance() * TAU, part = chance(), up = top * (0.18 + 0.42 * part * part), out = top * (0.10 + 0.22 * chance());
    const double size = 0.004 + 0.012 * pow(chance(), 3);
    toss({at.x + cos(a) * r0, at.y + 0.02, at.z + sin(a) * r0}, {cos(a) * out, up, sin(a) * out}, 0.2 + up / 4.9, (float)size, at.y - 0.03); }
  if (s > 1.5) { Jet& j = jets[jetK = (jetK + 1) % 16]; j.at = at; j.r = 0.03 + 0.006 * top; j.wait = 0.25 * sqrt(0.24 / 9.81) * std::max(1.0, top / sqrt(9.81 * 0.12)) + 0.08;
    j.up = std::min(4.5, 0.62 * top); }
}
static void flyJets(double dt) { for (Jet& j : jets) if (j.wait > 0 && (j.wait -= dt) <= 0) { stir(j.at, 0.02 + j.up * 0.012, 0.16);
  for (int i = 0, n = (int)(20 + j.up * 22); i < n; i++) { const double a = chance() * TAU, r = j.r * chance(), up = j.up * (0.35 + 0.65 * i / n);
    const double lean = 0.05 * chance();
    toss({j.at.x + cos(a) * r, j.at.y, j.at.z + sin(a) * r}, {cos(a) * lean * up, up, sin(a) * lean * up}, 0.2 + up / 4.9, (float)(0.007 + 0.008 * chance()), j.at.y - 0.03); } } }

static void bodyWater(double dt) {   // the player going in, stroking, and running off afterwards
  static double under[3], rest = 0, owe = 0; V cw; rest -= dt;
  for (int k = 0; k < 3; k++) { auto& c = COLL[k]; if (c.sub > 0.02 && under[k] <= 0.02 && P.v.y < -0.9 && rest <= 0) { toWorld(c.o, cw); splash({cw.x, c.wy, cw.z}, -P.v.y);
    rest = 0.35; }
    under[k] = c.sub; }
  const double pace = hypot(P.v.x, P.v.z); if (P.inWater && P.headDepth < 0.25 && pace > 0.5) { owe += dt * (pace - 0.3) * 26; for (; owe >= 1; owe -= 1) {
    const int i = (int)(chance() * 4) & 3; limbRoot(i, cw); const double a = chance() * TAU, up = pace * (0.3 + 0.7 * chance()), out = pace * 0.5 * chance();
      const double y = COLL[i < 2 ? 1 : 2].wy;
    if (fabs(cw.y - y) < 0.3) toss({cw.x + cos(a) * 0.12, y + 0.01, cw.z + sin(a) * 0.12}, {P.v.x * 0.5 + cos(a) * out, up, P.v.z * 0.5 + sin(a) * out}, 0.2 + up / 4.9,
      (float)(0.004 + 0.006 * chance()), y - 0.03); } }
  if (!P.inWater && P.wet > 0.75) { static double drip = 0; drip += dt * 28 * pow((P.wet - 0.75) * 4, 3); for (; drip >= 1; drip -= 1) { const int k = (int)(chance() * 3) % 3;
    toWorld(COLL[k].o, cw);
    const double a = chance() * TAU, r = COLL[k].r * 0.8 * chance(); const V at{cw.x + cos(a) * r, cw.y - COLL[k].r * 0.8, cw.z + sin(a) * r}; Water w; waterAt(at, w);
      const double g = std::max(H(at.x, at.z), w.y);
    toss(at, {P.v.x, P.v.y * 0.5, P.v.z}, 2, 0.006f, g); if (w.y >= g) stir({at.x, g, at.z}, -0.003, 0.09); } }
}
static void whiteWater(double dt, const V& cam, const V& wind) {   // a stream running fast enough to break throws drops, and so does a wave that falls over on the shore
  for (int k = 0; k < 4; k++) { const double a = chance() * TAU, r = 1 + 15 * chance(); const double x = cam.x + cos(a) * r, z = cam.z + sin(a) * r;
    const Water w = waterInfo(x, z);
    if (w.y < -1e8) continue;
    const double g = H(x, z), deep = w.y - g; if (w.kind == K::River && deep > 0.02) { const double v = hypot(w.cur.x, w.cur.z), froude = v / sqrt(9.81 * std::max(0.05, deep));
      if (froude < 0.8 || v < 1.3) continue;
      for (int i = 0, n = (int)(v * 2 * froude); i < n && i < 12; i++) { const double b = chance() * TAU, up = v * (0.2 + 0.45 * chance());
        toss({x + cos(b) * 0.1, w.y + 0.02, z + sin(b) * 0.1},
        {w.cur.x * 0.7 + cos(b) * 0.3 + wind.x * 0.1, up, w.cur.z * 0.7 + sin(b) * 0.3 + wind.z * 0.1}, 0.15 + up / 4.9, (float)(0.004 + 0.008 * chance()), w.y - 0.04); } }
    else if (w.kind == K::Ocean && deep > 0.05 && deep < 1.6) { WaveAt s; wavesAt(K::Ocean, x, z, deep, 0, s, true); if (s.y < 0.45 * BREAK_H * deep || s.vy > 0) continue;
      for (int i = 0; i < 9; i++) { const double b = chance() * TAU, up = 0.6 + 1.6 * chance();
        toss({x + cos(b) * 0.15, s.y + 0.02, z + sin(b) * 0.15}, {s.vx * 1.3 + cos(b) * 0.3 + wind.x * 0.15, up,
        s.vz * 1.3 + sin(b) * 0.3 + wind.z * 0.15}, 0.2 + up / 4.9, (float)(0.005 + 0.009 * chance()), -0.5); } } }
}
// Winged and tufted seeds go where the air goes: they rise in a warm column, race through a gap and circle behind a trunk. On dry, warm days only.
constexpr int SEEDS = 48; static PointSet seedSet; static struct Seed { V p, v; bool up = false; } SEED[SEEDS];
static void flySeeds(double dt, const V& cam) {
  if (seedSet.d.empty()) { seedSet.d.assign(SEEDS, {{0, -999, 0}, 0.011f, {0.9f, 0.88f, 0.8f, 0.9f}}); pointSets.push_back(&seedSet); } static int turn = 0;
  const bool fly = WX.rain < 0.05 && WX.snow < 0.02 && WX.soaked < 0.4 && HEAT.sun > 150 && FP.under <= 0; const float lit = (float)(0.25 + 0.65 * clamp(HEAT.sun / 700, 0, 1));
  for (int i = 0; i < SEEDS; i++) { Seed& q = SEED[i]; float* p = seedSet.d[i].p; if (i % 8 == turn) {   // a few ask the wind each frame; in between they keep their way
      const bool gone = q.up && (q.p.distanceTo(cam) > 16 || q.p.y < H(q.p.x, q.p.z) + 0.02); if (gone) q.up = false;
      if (!q.up && fly && i % 3 != 2) { const double a = chance() * TAU, r = 3 + 11 * chance(); const double e = 0.3 + 3.5 * chance();
        q.p = {cam.x + cos(a) * r, 0, cam.z + sin(a) * r};
        q.p.y = floorAt({q.p.x, cam.y, q.p.z}) + e;
        q.up = true; q.v = {}; }
      if (q.up) { V w = windAt(q.p); w.y -= 0.28; q.v.lerp(w, 0.55); } }   // 0.28 m/s: how fast a tufted seed sinks in still air (tuned)
    if (!q.up) { p[1] = -999; continue; } q.p.addScaledVector(q.v, dt); p[0] = (float)q.p.x; p[1] = (float)q.p.y; p[2] = (float)q.p.z; float* c = seedSet.d[i].c;
      c[0] = 0.95f * lit; c[1] = 0.92f * lit; c[2] = 0.84f * lit; }
  turn = (turn + 1) % 8;
}
// Under water nothing is clear: bits of leaf, algae and silt hang in it, go where it goes and sink a few millimetres a second.
constexpr int MOTES = 140; static PointSet moteSet;
static void driftMotes(double dt, const V& cam) {
  if (FP.under <= 0) { if (moteSet.visible) { moteSet.visible = false; } return; } const bool fresh = moteSet.d.empty();
  if (fresh) { moteSet.d.assign(MOTES, {{0, -999, 0}, 0.005f, {1, 1, 1, 1}}); pointSets.push_back(&moteSet); } moteSet.visible = true;
  const V cur = waterInfo(cam.x, cam.z).cur; const double top = cam.y + FP.under - 0.03; static double turn = 0; turn += dt;
    const float lit = (float)(0.08 + 0.4 * (1 - TOD.night));
  for (int i = 0; i < MOTES; i++) { PointV& m = moteSet.d[i]; const double sink = 0.002 + 0.006 * ((i * 37) % 100) / 100.0;
    m.p[0] += (float)((cur.x + 0.02 * sin(turn * 0.7 + i)) * dt);
    m.p[1] += (float)((0.012 * sin(turn * 0.5 + i * 2.1) - sink) * dt); m.p[2] += (float)((cur.z + 0.02 * cos(turn * 0.6 + i * 1.3)) * dt);
    if (V{m.p[0], m.p[1], m.p[2]}.distanceTo(cam) > 3.2 || m.p[1] > top) { const double a = chance() * TAU, y = 2 * chance() - 1, r = 3 * cbrt(chance()), f = sqrt(1 - y * y);
      const float k = lit * (float)(0.4 + 0.6 * chance());
      m.p[0] = (float)(cam.x + r * f * cos(a)); m.p[1] = (float)std::min(top, cam.y + r * y); m.p[2] = (float)(cam.z + r * f * sin(a));
        m.size = (float)(0.002 + 0.005 * pow(chance(), 3));
      m.c[0] = 0.8f * k; m.c[1] = 0.78f * k; m.c[2] = 0.6f * k; m.c[3] = 0.55f; } }
}
static void lookForMist(double dt, const V& cam) {   // fog that lies: over water warmer than the air, and in hollows on still nights
  static int wait = 0; static double want = 0, base = 0; if (--wait <= 0) { wait = 10; const double g = H(cam.x, cam.z); const Water w = waterInfo(cam.x, cam.z);
    base = std::max(g, w.y);
    want = heatAt({cam.x, base + 0.3, cam.z}).mist; }
  FP.mist += (want * 0.05 - FP.mist) * std::min(1.0, dt * 0.4); FP.mistBase += (base - FP.mistBase) * (fabs(base - FP.mistBase) > 15 ? 1 : std::min(1.0, dt * 0.6)); FP.mistTop = 4;
}
void updateSplash(double dt, const V& cam) { const V wind = windAt(cam); flyJets(dt); bodyWater(dt); whiteWater(dt, cam, wind); flySeeds(dt, cam); driftMotes(dt, cam);
  lookForMist(dt, cam); }
