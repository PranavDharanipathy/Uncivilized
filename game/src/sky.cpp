// Sun, moon, sky light and the eye's adaptation to it; rain, snow, drips and the other small things in the air.
#include "audio.h"
#include "forest.h"
#include "game.h"
#include "land.h"

Tod TOD;
// ================================================================= particles
static PointSet partSet, flakeSet, dripSet, cloudSet, splashSet; static struct Speck { V p, v; double life = 0, g = 1; } PT[700]; static int ptK = 0;
struct Drop { V p, v; double life = 0; }; static Drop drips[160]; static int dripK = 0;
constexpr int SPRAYS = 3000; static struct Spray { V v; double life = 0, floor_ = 0; } SPR[SPRAYS]; static int sprK = 0;   // what raindrops throw up where they land
struct Stain { V p; double age = 0, mass = 0, var = 0.02; }; static std::vector<Stain> stains;   // blood in water

void initSky() {
  partSet.d.assign(700, {{0, -999, 0}, 0.06f, {1, 1, 1, 1}}); flakeSet.d.assign(1500, {{0, -999, 0}, 0.035f, {1, 1, 1, 0.9f}});
    dripSet.d.assign(160, {{0, -999, 0}, 0.035f, {0.75f, 0.85f, 0.9f, 0.8f}});
  splashSet.d.assign(SPRAYS, {{0, -999, 0}, 0.012f, {1, 1, 1, 1}});
  for (PointSet* s : {&partSet, &flakeSet, &dripSet, &cloudSet, &splashSet}) pointSets.push_back(s);
}
void emitP(const V& at, int count, double sp, uint32_t color, double upk, double grav) {
  const Color c(color);
  for (int i = 0; i < count; i++) {
    Speck& q = PT[ptK]; q.p = at; q.v.x = (rnd() - 0.5) * sp; q.v.y = rnd() * sp * upk; q.v.z = (rnd() - 0.5) * sp; q.life = 0.6 + rnd() * 0.7; q.g = grav;
      float* d = partSet.d[ptK].c;
    d[0] = (float)c.r; d[1] = (float)c.g; d[2] = (float)c.b; ptK = (ptK + 1) % 700;
  }
}
void bleedInto(const V& at, double ml) {   // a puff of blood that the water will carry off and thin out
  if (!stains.empty() && stains.back().age < 0.25 && stains.back().p.distanceTo(at) < 0.3) { stains.back().mass += ml; return; }
    if (stains.size() > 220) stains.erase(stains.begin()); stains.push_back({at, 0, ml, 0.02});
}
double bloodScent(const V& p) {   // concentration of blood in the water here, ml per cubic metre
  double s = 0; for (auto& b : stains) { const double v = b.var, r2 = p.clone().sub(b.p).lengthSq(); s += b.mass / pow(TAU * v, 1.5) * exp(-r2 / (2 * v)); } return s;
}
static void updateStains(double dt) {   // turbulent diffusion: a Gaussian cloud whose variance grows as 2 D t, drifting with the current
  Water w; cloudSet.d.clear();
  for (size_t i = stains.size(); i--;) {
    auto& b = stains[i]; b.age += dt; waterAt(b.p, w); b.p.addScaledVector(w.cur, dt * 0.8);
      if (FAULT != Fault::NoDrift) b.var += 2 * dt * (w.kind == K::Ocean ? SEA_SPREAD : w.kind == K::River ? SEA_SPREAD * 0.4 : BLOOD_SPREAD); if (b.age > 240) {
      stains.erase(stains.begin() + i); continue; }
    const double sd = sqrt(b.var), peak = b.mass / pow(TAU * sd * sd, 1.5), a = 1 - exp(-peak * sd * 0.06);   // what the eye sees is the blood along the line of sight
    if (a > 0.01) for (int k = 0; k < 5; k++) { const double q = k * 2.4 + i, r = sd * (k ? 0.7 : 0);
      cloudSet.d.push_back({{(float)(b.p.x + cos(q) * r), (float)std::min(w.y - 0.03, b.p.y + sin(q * 1.7) * r * 0.6), (float)(b.p.z + sin(q) * r)}, (float)(sd * 3), {0.23f,
      0.012f, 0.012f, (float)(a * 0.5)}}); }
  }
}

// ---- rain and snow. Which way is shelter: a small map of the leaves overhead, refreshed as the camera moves.
constexpr int SHN = 13; constexpr double SHS = 2.4; static double shTop[SHN * SHN]; static V shAt{1e9, 0, 0}; static double shAge = 9;
static void mapShelter(const V& cam, double dt) {
  shAge += dt; if (shAge < 0.35 && shAt.distanceTo(cam) < 2) return; shAge = 0; shAt = cam; static std::vector<Blob*> bl; for (double& t : shTop) t = -1e9;
  blobsNear(cam.clone().add({0, 8, 0}), SHN * SHS * 0.75, bl);
  for (Blob* b : bl) for (int j = 0; j < SHN; j++) for (int i = 0; i < SHN; i++) { const double x = cam.x + (i - SHN / 2) * SHS, z = cam.z + (j - SHN / 2) * SHS;
    if (hypot(x - b->p.x, z - b->p.z) < b->r) shTop[j * SHN + i] = std::max(shTop[j * SHN + i], b->p.y); }
}
static bool sheltered(const V& p) {
  const int i = (int)floor((p.x - shAt.x) / SHS + SHN / 2 + 0.5), j = (int)floor((p.z - shAt.z) / SHS + SHN / 2 + 0.5);
    return i >= 0 && j >= 0 && i < SHN && j < SHN && p.y < shTop[j * SHN + i];
}
double fallSpeed(double mm) { return std::max(0.2, 9.65 - 10.3 * exp(-0.6 * mm)); }   // terminal speed of a raindrop by its diameter (Atlas, Srivastava and Sekhon 1973)
static void spray(const V& at, int count, double up, double out, const Color& c, float size) {
  for (int i = 0; i < count; i++) { Spray& q = SPR[sprK]; const double a = rnd() * 6.2832, o = out * rnd(), u = rnd(); q.v.set(cos(a) * o, up * (0.3 + 0.7 * u * u), sin(a) * o);
    q.life = 0.8; q.floor_ = at.y - 0.03; PointV& d = splashSet.d[sprK]; d.p[0] = (float)at.x; d.p[1] = (float)at.y; d.p[2] = (float)at.z; d.size = size;
    d.c[0] = (float)c.r; d.c[1] = (float)c.g; d.c[2] = (float)c.b; d.c[3] = 0.5f; sprK = (sprK + 1) % SPRAYS; }
}
void toss(const V& at, const V& v, double life, float size, double floor_, float bright) {   // one drop of water or fleck of foam on its way through the air
  Spray& q = SPR[sprK]; q.v = v; q.life = life; q.floor_ = floor_; PointV& d = splashSet.d[sprK]; const float lit = (float)(0.1 + 0.9 * (1 - TOD.night)) * bright;
    sprK = (sprK + 1) % SPRAYS;
  d = {{(float)at.x, (float)at.y, (float)at.z}, size, {0.80f * lit, 0.86f * lit, 0.88f * lit, 0.7f}}; }
// A drop lands (research note 2026-12-21-grass-soil-rain). On bare soil it digs a small crater and throws grains of the soil itself, as much as 0.6 m up and
// 1.5 m sideways, further for a bigger drop (C81). On standing water it raises a crown and a jet that sheds droplets (C85). The mat of dead leaves under
// trees takes the blow, and no soil flies (C88): soilShare is the part of the ground that is not under that mat.
static void dropLands(const V& hit, double mm, bool water, double soilShare, const Color& grain, const Color& bead) {
  const double k = clamp(mm / 4, 0.25, 1); if (!water && rnd() < soilShare) spray(hit, 3, 3.4 * k, 2.1 * k, grain, 0.011f);
  spray(hit, water ? 4 : 3, (water ? 3.0 : 2.4) * k, (water ? 0.5 : 0.9) * k, bead, 0.012f);
}
static void updateSpray(double dt) {
  for (int i = 0; i < SPRAYS; i++) { Spray& q = SPR[i]; if (q.life <= 0) continue; float* p = splashSet.d[i].p; q.life -= dt; q.v.y -= 9.8 * dt; p[0] += (float)(q.v.x * dt);
    p[1] += (float)(q.v.y * dt); p[2] += (float)(q.v.z * dt); if (q.life <= 0 || p[1] < q.floor_) { q.life = 0; p[1] = -999; } }
}
static void updateRain(double dt, const V& cam, const V& wind) {
  static std::vector<V> at; static std::vector<double> size; const double BX = 26, BY = 18; const int N = 2000;
  if (at.empty()) for (int i = 0; i < N; i++) { const double a = rnd(), b = rnd(), c = rnd(); at.push_back({a * BX, b * BY, c * BX}); size.push_back(0.4 + 1.6 * pow(rnd(), 1.5)); }
  const double in = waterInfo(cam.x, cam.z).y > cam.y || caveShade(cam) > 0.15 ? 0 : 1; rainOpacity = WX.rain > 0.02 ? (0.26 + WX.rain * 0.3) * in : 0; if (WX.rain <= 0.02) return;
  const int live = (int)(N * clamp(WX.rain * 1.1, 0.1, 1)); rainLines.d.assign((size_t)live * 2, {{0, -999, 0}, 0, {1, 1, 1, 1}}); mapShelter(cam, dt);
  // Heavier rain has bigger drops, not just more of them: the size that splits the water in half is 0.9 R^0.21 mm at R mm/h, 0.9 mm in drizzle and 2 mm in a
  // downpour (C76, C78); each streak keeps its place in that spread. What the ground is here is asked four times a second.
  const double d0 = 0.9 * pow(std::max(1.0, WX.rain * FULL_RAIN_MMH), 0.21), lit = 0.1 + 0.9 * (1 - TOD.night); static double kindW[4], since = 9; static Color soilC;
  if ((since += dt) > 0.25) { since = 0; groundKind(cam.x, cam.z, kindW); soilC = soilOf(climeAt(cam.x, cam.z)).c; }
  const double puddles = 0.3 * (kindW[0] * WX.pond[0] + kindW[1] * WX.pond[1]) / PUDDLE_MM, soilShare = (1 - kindW[3]) * 0.6;
  const Color grain(soilC.r * 0.55 * lit, soilC.g * 0.55 * lit, soilC.b * 0.55 * lit), bead(0.6 * lit, 0.66 * lit, 0.69 * lit);
  auto lands = [&](V hit, double mm) { const Water w = waterInfo(hit.x, hit.z); const bool water = w.y > hit.y || rnd() < puddles; if (w.y > hit.y) hit.y = w.y;
    hit.y += 0.02; dropLands(hit, mm, water, soilShare, grain, bead); };
  for (int i = 0; i < live; i++) {
    const double mm = clamp(d0 * size[i], 0.3, 5.5); V& o = at[i]; const V v{wind.x, -fallSpeed(mm) + wind.y * 0.5, wind.z}; o.addScaledVector(v, dt); V p;
      auto wrap = [](double q, double c, double b) {
      return c + fmod(fmod(q - c + b / 2, b) + b, b) - b / 2; };
    p.set(wrap(o.x, cam.x, BX), wrap(o.y, cam.y + 3, BY), wrap(o.z, cam.z, BX)); if (sheltered(p) && (i % 10)) continue;   // leaves catch nine drops in ten; the rest come through
    const double g = H(p.x, p.z); if (p.y < g) { if (p.y > g - 0.35 && in > 0) lands({p.x, g, p.z}, mm); continue; }
    const double len = 0.016 + 0.004 * mm; rainLines.d[i * 2].p[0] = (float)p.x; rainLines.d[i * 2].p[1] = (float)p.y; rainLines.d[i * 2].p[2] = (float)p.z;
      auto& e = rainLines.d[i * 2 + 1]; e.p[0] = (float)(p.x - v.x * len); e.p[1] = (float)(p.y - v.y * len); e.p[2] = (float)(p.z - v.z * len);
  }
  // A streak stands for hundreds of drops: at 10 mm/h about 660 land on each square metre every second (C79). Round the eye more of the landings are shown,
  // thickest close by; still a small part of the real number.
  static double owed = 0; owed += dt * 5000 * WX.rain * in;
  for (; owed >= 1; owed -= 1) { const double a = rnd() * 6.2832, r = 4.5 * rnd(), spread = 0.4 + 1.6 * pow(rnd(), 1.5); V hit{cam.x + cos(a) * r, cam.y, cam.z + sin(a) * r};
    const bool roofed = sheltered(hit); if (roofed && rnd() < 0.9) continue; hit.y = H(hit.x, hit.z); lands(hit, clamp(d0 * spread, 0.3, 5.5)); }
}
static void updateSnow(double dt, const V& cam, const V& wind, double t) {
  static std::vector<V> at; const int N = (int)flakeSet.d.size(); if (at.empty()) for (int i = 0; i < N; i++) { const double a = rnd(), b = rnd(), c = rnd();
    at.push_back({a * 22, b * 14, c * 22}); }
  flakeSet.visible = WX.snow > 0.02 && caveShade(cam) < 0.2; if (!flakeSet.visible) return; const int live = (int)(N * clamp(WX.snow * 1.2, 0.1, 1));
    auto wrap = [](double q, double c, double b) { return c + fmod(fmod(q - c + b / 2, b) + b, b) - b / 2; };
  for (int i = 0; i < N; i++) { V& o = at[i]; const double s = i * 1.7; o.x += (wind.x * 0.9 + sin(t * 1.3 + s) * 0.35) * dt; o.y -= (0.9 + 0.5 * fmod(s, 1)) * dt;
    o.z += (wind.z * 0.9 + cos(t * 1.1 + s) * 0.35) * dt; float* p = flakeSet.d[i].p; if (i >= live) { p[1] = -999; continue; } p[0] = (float)wrap(o.x, cam.x, 22);
    p[1] = (float)wrap(o.y, cam.y + 2, 14); p[2] = (float)wrap(o.z, cam.z, 22); if (p[1] < H(p[0], p[2])) p[1] = -999; }
}
static void updateDrips(double dt, const V& cam) {   // what the leaves caught runs to their tips and falls, long after the rain has gone
  static std::vector<Blob*> bl; static double due = 0; due -= dt * WX.soaked * (14 + WX.rain * 40);
  if (due < 0) { due = 1; blobsNear(cam.clone().add({0, 4, 0}), 9, bl); if (!bl.empty()) { const Blob* b = bl[(size_t)(rnd() * bl.size())];
    const double a = rnd() * TAU, r = b->r * sqrt(rnd()); Drop& d = drips[dripK = (dripK + 1) % 160]; d.p = {b->p.x + cos(a) * r, b->p.y - b->r * 0.6, b->p.z + sin(a) * r};
    d.v = V{}; d.life = 4; } }
  if (const Cave* c = caveNear(cam, 4); c && rnd() < dt * 1.6) { const CaveNode& n = c->nodes[(size_t)(rnd() * c->nodes.size())]; if (n.p.distanceTo(cam) < 16) {
    Drop& d = drips[dripK = (dripK + 1) % 160]; d.p = n.p.clone().add({0, n.r * 0.85, 0}); d.v = V{}; d.life = 3; } }
  for (int i = 0; i < 160; i++) {
    Drop& d = drips[i]; float* p = dripSet.d[i].p; if (d.life <= 0) { p[1] = -999; continue; } d.life -= dt; d.v.y -= 9.81 * dt; d.p.addScaledVector(d.v, dt);
      const double g = floorAt(d.p); const Water w = [&] { Water q; waterAt(d.p, q); return q; }(); const double stop = std::max(g, w.y);
    if (d.p.y < stop) { d.life = 0; d.p.y = stop; emitP(d.p.clone().add({0, 0.02, 0}), 2, 0.7, 0xb8ccd4, 1.2, 1.4); AU.drip(d.p, w.y > g); } p[0] = (float)d.p.x;
      p[1] = (float)d.p.y; p[2] = (float)d.p.z;
  }
}
void updateParticles(double dt, const V& cam, double t) {
  for (int i = 0; i < 700; i++) { Speck& q = PT[i]; if (q.life <= 0) continue; q.life -= dt; q.v.y -= 9.8 * q.g * dt; q.p.addScaledVector(q.v, dt); if (q.life <= 0) q.p.y = -999;
    float* d = partSet.d[i].p; d[0] = (float)q.p.x; d[1] = (float)q.p.y; d[2] = (float)q.p.z; }
  const V w = windAt(cam); updateSpray(dt); updateRain(dt, cam, w); updateSnow(dt, cam, w, t); updateDrips(dt, cam); updateStains(dt); updateSplash(dt, cam);
}

// ================================================================= sun and moon
static V skyVector(double hourAngle, double dec) {   // seen from 10 degrees north
  const double LAT = 10 * D2R, e = -cos(dec) * sin(hourAngle), n = sin(dec) * cos(LAT) - cos(dec) * cos(hourAngle) * sin(LAT),
    u = sin(dec) * sin(LAT) + cos(dec) * cos(hourAngle) * cos(LAT); return V{e, u, -n}.normalize();
}
static void placeMoon(double h) {   // it lags the sun a little more each day, and comes round in 29.5 of them; its path is tilted 5 degrees to the sun's
  const double behind = (YEAR.moonAge() + (h - 12) / 24) / MOON_DAYS * TAU, ha = (h - 12) / 24 * TAU - (FAULT == Fault::FullMoon ? PI : behind),
    dec = (-4 * cos(behind) + 5.1 * sin(YEAR.day / 27.32 * TAU)) * D2R;
  TOD.moonDir = skyVector(ha, dec); TOD.moonLit = (1 - TOD.moonDir.dot(TOD.sunDir)) / 2; FP.moonUp = skyVector(ha, dec + 0.2).addScaledVector(TOD.moonDir, -0.97).normalize();
}

// ================================================================= sky light: wavelength-dependent transmittance, ambient, fog, eye adaptation
void updateSky(double dt, double shade, double under) {
  static const double TX[3] = {0.0407 + 0.165, 0.0973 + 0.218, 0.2219 + 0.282};   // Rayleigh + tropical aerosol optical depths
  TOD.sunDir = skyVector((TOD.h - 12) / 24 * TAU, -4 * D2R); placeMoon(TOD.h); TOD.elev = asin(clamp(TOD.sunDir.y, -1, 1)) / D2R; TOD.rain = WX.rain;
  // Kasten & Young air mass
  const double zd = 90 - TOD.elev, m = zd < 89.5 ? 1 / (cos(zd * D2R) + 0.50572 * pow(96.07995 - zd, -1.6364)) : 38; double T[3]; for (int i = 0; i < 3;
    i++) T[i] = exp(-TX[i] * m) / exp(-TX[i]);
  const double above = smooth(-1.2, 1.5, TOD.elev), lum = 0.2126 * T[0] + 0.7152 * T[1] + 0.0722 * T[2]; TOD.sunCol = Color(T[0], T[1] * 0.985, T[2] * 0.955);
  const Clime c = climeAt(FP.camPos.x, FP.camPos.z); TOD.coverT = clamp(0.30 + 0.28 * c.wet + 0.1 * vnoise(gameTime * 0.004, 5) + WX.storm * 0.55, 0, 1);
    TOD.cover += (TOD.coverT - TOD.cover) * std::min(1.0, dt * 0.2);
  const double cloudDim = 1 - 0.65 * smooth(0.62, 0.97, TOD.cover); TOD.sunI = 2.7 * above * std::min(1.0, lum * 1.15) * cloudDim; TOD.night = 1 - smooth(-12, -2, TOD.elev);
  const double moonUp = smooth(-2, 6, asin(clamp(TOD.moonDir.y, -1, 1)) / D2R), moonI = moonUp * pow(TOD.moonLit, 1.7), day = smooth(-6, 20, TOD.elev), tw = smooth(-8, 2,
    TOD.elev) * (1 - smooth(2, 14, TOD.elev));
  Color hc(lerp(0.012, 0.42, day) + tw * 0.30, lerp(0.016, 0.56, day) + tw * 0.16, lerp(0.035, 0.82, day) + tw * 0.06), ac = hc; ac.scale(0.55 + 0.45 * cloudDim);
  // snow throws light back up
  Color gnd(0.10 + 0.2 * day, 0.12 + 0.2 * day, 0.06 + 0.08 * day); gnd.scale(cloudDim * 0.8 + 0.2); const double white = snowCover(c);
    gnd.lerp(Color(0.42 * day + 0.06, 0.46 * day + 0.07, 0.55 * day + 0.1), white * 0.7);
  const double hemiI = (lerp(0.19, 0.75, day) + 0.15 * moonI * (1 - day)) * (1 - 0.25 * shade); double sunInt; FP.hemiSky = ac; FP.hemiSky.scale(hemiI); FP.hemiGnd = gnd;
    FP.hemiGnd.scale(hemiI);
  if (TOD.sunI > 0.02) { FP.sunCol = TOD.sunCol; sunInt = TOD.sunI; FP.sunDir = TOD.sunDir; } else { FP.sunCol = Color(0.55, 0.65, 0.95);
    sunInt = 0.36 * moonI * (1 - TOD.cover * 0.6); FP.sunDir = TOD.moonDir; } FP.sunCol.scale(sunInt);
  Color fg = hc; fg.lerp(TOD.sunCol, 0.25 * tw).scale(lerp(0.12, 1.15, day) + tw * 0.3); fg.lerp(Color(0.45 * day + 0.02, 0.47 * day + 0.02, 0.5 * day + 0.03), std::max(WX.rain,
    WX.snow) * 0.6);
  const double mist = c.w[(int)Bio::CloudForest] * (0.35 + 0.65 * smooth(0.4, 0.5, YEAR.year())) * 0.0035;
    FP.fogDensity = 0.00055 + 0.00035 * c.wet + mist + 0.004 * WX.rain + 0.007 * WX.snow + 0.0003 * TOD.night;
  const double cave = caveShade(FP.camPos); if (under > 0) { double k = exp(-under * 0.25) * (0.25 + 0.75 * day) * (1 - cave * 0.9);
    fg = Color(FP.murk.r * k, FP.murk.g * k, FP.murk.b * k);
    FP.fogDensity = 0.11 + under * 0.01; } else if (cave > 0) { fg.scale(1 - cave * 0.97); FP.fogDensity *= 1 - cave * 0.5; } FP.fog = fg; FP.under = under;
  FP.skySun = TOD.sunDir; FP.moonDir = TOD.moonDir; FP.moonVis = moonUp * lerp(0.35, 1, TOD.night); FP.moonBright = TOD.moonLit; FP.turbidity = 3.2 + WX.storm * 6;
    FP.cover = TOD.cover; FP.skyTime = gameTime + TOD.h * 500; FP.skySunCol = TOD.sunCol; FP.skySunCol.scale(above * 0.9 + 0.05); FP.skyAmb = ac;
  // the drier the air, the higher it must rise before it condenses
  FP.cloudX += WX.windX * 2.4 * dt; FP.cloudZ += WX.windZ * 2.4 * dt; FP.storm = WX.storm; FP.cloudBase = 560 + 900 * (1 - c.wet) + 120 * vnoise(gameTime * 0.003, 2);
  FP.wind = windAt({FP.camPos.x, H(FP.camPos.x, FP.camPos.z) + 3, FP.camPos.z}); FP.blown.addScaledVector(FP.wind, dt); FP.wet = WX.soaked; FP.rain = WX.rain; FP.snow = white;
  for (int k = 0; k < 4; k++) { FP.pond[k] = WX.pond[k] / PUDDLE_MM; FP.flow[k] = clamp(WX.flow[k] / RUNOFF_FULL_MMH, 0, 1); }
    FP.yearCos = cos((YEAR.year() - 0.58) * TAU);
  FP.stars = (float)(TOD.night * (1 - TOD.cover * 0.8)); const double lamps = FP.lamps.empty() ? 0 : 0.25;
  const double E = (TOD.sunI * (1 - shade * 0.85) * std::max(0.2,
    TOD.sunDir.y) + hemiI * 0.9 * (1 - shade * 0.4) + sunInt * (TOD.sunI > 0.02 ? 0 : 1) * 2) * (1 - cave * 0.985) + cave * lamps;
    double tg = clamp(pow(2.2 / (E + 0.05), 0.55), 0.62, 3.6 + cave); if (under > 0) tg *= 1.25;
  TOD.exposure += (tg - TOD.exposure) * std::min(1.0, dt * (tg < TOD.exposure ? 2.5 : 0.9)); FP.exposure = TOD.exposure;   // eyes adapt fast to bright light, slowly to the dark
  FP.wSun = TOD.sunCol; FP.wSun.scale(std::min(TOD.sunI, 2.7) / 2.7); FP.wSky = Color(FP.hemiSky.r / hemiI * 1.2, FP.hemiSky.g / hemiI * 1.2, FP.hemiSky.b / hemiI * 1.3);
    FP.wHor = fg;
  FP.wLight = (0.35 * (qualityIndex() >= 2 ? 0.1 + 0.9 * day : 1) + hemiI * 0.9 + TOD.sunI * std::max(0.0, TOD.sunDir.y) * 0.45) * (1 - cave * 0.94); if (cave > 0) {
    FP.wSky.scale(1 - cave * 0.95); FP.wSun.scale(1 - cave); }
}
std::string hhmm(double h) { h = fmod(fmod(h, 24) + 24, 24); int a = (int)h; char b[16]; snprintf(b, sizeof b, "%02d:%02d", a, (int)((h - a) * 60)); return b; }
