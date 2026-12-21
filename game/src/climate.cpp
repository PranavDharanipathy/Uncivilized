#include "climate.h"
#include "land.h"
Calendar YEAR; Weather WX; double windScale = 1;

// ================================================================= biomes
const char* bioName(Bio b) { static const char* n[] = {"Rainforest", "Monsoon forest", "Savanna", "Cloud forest", "Temperate forest", "Taiga", "Alpine"}; return n[(int)b]; }
Bio Clime::main() const { int b = 0; for (int i = 1; i < BIOS; i++) if (w[i] > w[b]) b = i; return (Bio)b; }
static double hump(double v, double lo, double hi, double soft) { return smooth(lo - soft, lo + soft, v) * smooth(hi + soft, hi - soft, v); }
Clime climeAt(double x, double z, double h) {
  Clime c; const double s = std::max(0.0, inlandKm(x, z) - 0.5), ragged = fbm(x * 0.004, z * 0.004 + 60, 3);   // ragged: no border is a straight line
  c.mean = 26.5 - 23 * smooth(0.6, 7.6, s) - 0.034 * std::max(0.0, h - 12) + ragged * 1.6;   // colder to the north-west, and with height
  c.swing = 1.5 + 10.5 * smooth(1.5, 7, s);
  c.wet = clamp(0.56 + 0.62 * fbm(x * 0.0008 + 21, z * 0.0008 - 3, 3) + 0.3 * smooth(0.9, 0.1, s) + 0.0012 * std::max(0.0, h - 40) + ragged * 0.08, 0, 1);
  const double T = c.mean, M = c.wet, warm = smooth(17.5, 21, T); double* w = c.w;
  w[(int)Bio::Rainforest] = warm * smooth(0.5, 0.66, M); w[(int)Bio::Savanna] = warm * smooth(0.42, 0.28, M); w[(int)Bio::Monsoon] = warm * hump(M, 0.36, 0.58, 0.08);
  w[(int)Bio::CloudForest] = hump(T, 13.5, 19, 1.7) * smooth(0.4, 0.6, M); w[(int)Bio::Temperate] = hump(T, 6.5, 19, 1.7) * (1 - 0.8 * smooth(0.4, 0.6, M) * smooth(12, 15, T));
  w[(int)Bio::Taiga] = hump(T, -1.5, 6.5, 1.6); w[(int)Bio::Alpine] = smooth(0, -3, T);
  double sum = 1e-9; for (int i = 0; i < BIOS; i++) sum += w[i]; for (int i = 0; i < BIOS; i++) w[i] /= sum; return c;
}

// ================================================================= seasons
static double yearWave(double peak) { return cos((YEAR.year() - peak) * TAU); }   // year 0 is midwinter
double tempNow(const Clime& c, double hour) { return c.mean + c.swing * yearWave(0.54) + (2.2 + 2.5 * (1 - c.wet)) * cos((hour - 14.5) / 24 * TAU) - 3 * WX.storm; }
double snowCover(const Clime& c) { return smooth(2.0, -3.5, c.mean + c.swing * yearWave(0.58)); }   // lags the cold: snow outlasts the frost that brought it
double rainSeason(const Clime& c) {
  const double tropical = smooth(15, 21, c.mean), monsoon = 0.5 + 0.5 * yearWave(0.6);   // the tropics have a wet and a dry half; further north it rains all year
  return clamp(c.wet * lerp(0.75, lerp(pow(monsoon, 1.5) * 1.35, 0.55 + 0.5 * monsoon, smooth(0.5, 0.75, c.wet)), tropical), 0, 1);
}
double leafFall(const Clime& c) {
  const double cold = smooth(9.5, 3.5, c.mean + c.swing * yearWave(0.56)), dry = smooth(17, 21, c.mean) * smooth(0.62, 0.4, c.wet) * smooth(0.25, 0.75, 0.5 + 0.5 * yearWave(0.2));
  return clamp(std::max(cold, dry * 0.85), 0, 1);
}
double leafTurn(const Clime& c) { const double y = YEAR.year(), t = c.mean + c.swing * yearWave(0.56); return smooth(0.6, 0.72, y) * smooth(15, 8.5, t); }
const char* seasonName(const Clime& c) {
  const double y = YEAR.year(); auto pick = [&](std::initializer_list<std::pair<double, const char*>> l) { const char* r = (l.end() - 1)->second;
    for (auto& [from, n] : l) if (y >= from) r = n; return r; };
  switch (c.main()) {
    case Bio::Rainforest: return pick({{0.0, "Drier months"}, {0.32, "First rains"}, {0.44, "Wet season"}, {0.82, "Rains easing"}, {0.92, "Drier months"}});
    case Bio::Monsoon: return pick({{0.0, "Cool dry season"}, {0.16, "Leaf-fall, hot and dry"}, {0.38, "Pre-monsoon storms"}, {0.46, "Monsoon"}, {0.76, "After the rains"}, {0.9,
      "Cool dry season"}});
    case Bio::Savanna: return pick({{0.0, "Long dry season"}, {0.4, "First storms"}, {0.48, "Green season"}, {0.76, "Grass curing"}, {0.88, "Long dry season"}});
    case Bio::CloudForest: return pick({{0.0, "Clear season"}, {0.3, "Mists gathering"}, {0.42, "Cloud season"}, {0.85, "Clear season"}});
    case Bio::Temperate: return pick({{0.0, "Winter"}, {0.2, "Early spring"}, {0.28, "Spring"}, {0.44, "Summer"}, {0.66, "Autumn"}, {0.8, "Late autumn"}, {0.9, "Winter"}});
    case Bio::Taiga: return pick({{0.0, "Deep winter"}, {0.28, "Thaw"}, {0.42, "Short summer"}, {0.62, "First frosts"}, {0.74, "Freeze-up"}, {0.84, "Deep winter"}});
    default: return pick({{0.0, "Deep snow"}, {0.4, "Melt"}, {0.5, "Alpine summer"}, {0.64, "First snow"}, {0.76, "Deep snow"}});
  }
}

// ================================================================= weather
void resetWeather(double firstRain) { const double x = WX.windX, z = WX.windZ; WX = Weather{}; WX.windX = x; WX.windZ = z; WX.next = firstRain; }
void updateClimate(double dt, const V& at, double hour) {
  const Clime c = climeAt(at.x, at.z); WX.temp = tempNow(c, hour);
  if (WX.active) {
    if (WX.left <= 0 && (WX.next -= dt) <= 0) { const double wet = rainSeason(c); if (rnd() < 0.25 + wet * 0.75) { WX.left = 70 + rnd() * 190 * (0.4 + wet);
      ev("rain", seasonName(c)); } WX.next = 150 + rnd() * 420; }
    if (WX.left > 0) { WX.left -= dt; WX.storm = std::min(1.0, WX.storm + dt * 0.035); } else WX.storm = std::max(0.0, WX.storm - dt * 0.03);
  }
  const double fall = WX.storm * (0.35 + 0.65 * clamp(c.wet * 1.3, 0, 1)), frozen = smooth(1.8, -0.4, WX.temp); WX.rain = fall * (1 - frozen); WX.snow = fall * frozen;
  WX.soaked = clamp(WX.soaked + dt * (WX.rain * 0.12 - (WX.rain > 0.02 ? 0 : 0.008)), 0, 1);
  // the large-scale wind backs and veers over minutes, and blows up with a storm
  const double t = gameTime, dir = 0.9 + vnoise(t * 0.0021, 3) * 2.4 + vnoise(t * 0.011, 9) * 0.6, speed = std::max(0.4, 3.4 + vnoise(t * 0.0047, 17) * 3.2 + vnoise(t * 0.023,
    29) * 1.2) + WX.storm * 8;
  WX.windX = cos(dir) * speed; WX.windZ = sin(dir) * speed; seaState = WX.active ? clamp(0.55 + speed * 0.1, 0.5, 2.2) : 1;
}

// ================================================================= wind
static double openFraction(const V& p, double ux, double uz) {   // what hills, boulders and trunks upwind leave of the wind
  if (FAULT == Fault::NoShelter) return 1; double k = 1; for (double d : {5.0, 12.0, 26.0, 55.0}) { const double rise = (H(p.x - ux * d, p.z - uz * d) - p.y + 0.4) / d;
    if (rise > 0) k *= exp(-rise * 1.6); }
  static std::vector<Boulder*> bl; boulderNear({p.x - ux * 2.5, p.y, p.z - uz * 2.5}, 2.5, bl);
  for (Boulder* b : bl) { const double ahead = (p.x - b->c.x) * ux + (p.z - b->c.z) * uz, side = fabs((p.x - b->c.x) * uz - (p.z - b->c.z) * ux);
    if (ahead > 0 && p.y < b->c.y + b->r) k *= 1 - 0.8 * smooth(b->r * 1.3, b->r * 0.4, side) * smooth(b->r * 6, b->r, ahead); }
  V m{p.x - ux * 2, p.y, p.z - uz * 2}, q; for (Seg* s : query(m, 2)) {   // the wake of a trunk: a few diameters long
    if (!s->vert || s->kind == K::Vine || s->r < 0.15) continue; segPt(s, segT(p, s), q); const double ahead = (p.x - q.x) * ux + (p.z - q.z) * uz,
      side = fabs((p.x - q.x) * uz - (p.z - q.z) * ux);
    if (ahead > 0 && fabs(q.y - p.y) < 0.5) k *= 1 - 0.65 * smooth(s->r * 2, s->r * 0.5, side) * smooth(s->r * 12, s->r * 2, ahead); }
  return k;
}
double shelterAt(const V& p) {
  const double U = hypot(WX.windX, WX.windZ) + 1e-9, ux = WX.windX / U, uz = WX.windZ / U, ground = H(p.x, p.z); if (p.y < ground - 0.5) return 0.04 * (1 - caveShade(p));
  // the logarithmic wind profile
  const double up = std::max(0.05, p.y - ground), leaves = canopyAbove(p, 22), z0 = 0.04 + 0.5 * leaves, profile = clamp(log(1 + up / z0) / log(1 + 10 / z0), 0, 1.7);
  const double slope = (H(p.x + ux * 12, p.z + uz * 12) - H(p.x - ux * 12, p.z - uz * 12)) / 24, crest = (2 * ground - H(p.x + ux * 30, p.z + uz * 30) - H(p.x - ux * 30,
    p.z - uz * 30)) / 60;
  return profile * (1 + clamp(crest * 2.2 + slope * 0.5, -0.5, 1.1)) * (1 - 0.55 * leaves) * openFraction(p, ux, uz);
}
V windAt(const V& p) {
  if (windScale <= 0) return {}; const double wx = WX.windX, wz = WX.windZ, t = gameTime; if (p.y < H(p.x, p.z) - 0.5) return {};
  // gusts are patches of faster air carried along by the wind itself; slower, larger patches make lasting lanes of stronger and weaker wind
  const double gx = p.x - wx * t, gz = p.z - wz * t, gust = 1 + 0.45 * vnoise(gx * 0.021, gz * 0.021) + 0.28 * vnoise(gx * 0.075, gz * 0.075 + 5),
    lane = 1 + 0.6 * fbm(p.x * 0.0055 + t * 0.0016, p.z * 0.0055 - t * 0.0012, 2);
  const double turn = 0.5 * vnoise(gx * 0.012 + 31, gz * 0.012) + 0.45 * vnoise(p.x * 0.008 + 3, p.z * 0.008), k = std::max(0.05, gust * lane) * shelterAt(p) * windScale,
    c = cos(turn), s = sin(turn);
  V w{(wx * c - wz * s) * k, 0, (wx * s + wz * c) * k}, n; Hn(p.x, p.z, n); const double up = std::max(0.0, p.y - H(p.x, p.z)), into = w.x * n.x + w.z * n.z;
  w.y = -into * exp(-up / 35) / std::max(0.4, n.y) * 0.8;   // air has to climb the hill it meets
  if (n.y < 0.95) { w.x -= n.x * into * 0.5 * exp(-up / 12); w.z -= n.z * into * 0.5 * exp(-up / 12); }   // and is steered along it close to the ground
  return w;
}
