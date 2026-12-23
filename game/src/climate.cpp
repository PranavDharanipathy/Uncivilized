#include "climate.h"
#include "heat.h"
#include "land.h"
Calendar YEAR; Weather WX; double windScale = 1;

// ================================================================= biomes
Soil soilOf(const Clime& c) {   // red clay, rusty laterite, laterite again (black clay in the flats), black peat, brown loam, needle humus over grey sand, thin dark earth
  static const double S[BIOS][3] = {{0.185, 0.095, 0.05}, {0.195, 0.092, 0.05}, {0.19, 0.108, 0.06}, {0.036, 0.029, 0.023}, {0.15, 0.097, 0.052}, {0.052, 0.038, 0.026},
    {0.082, 0.062, 0.042}};
  Soil s; s.c = Color(0, 0, 0); for (int k = 0; k < BIOS; k++) { s.c.r += S[k][0] * c.w[k]; s.c.g += S[k][1] * c.w[k]; s.c.b += S[k][2] * c.w[k]; }
  s.clay = c.w[(int)Bio::Savanna]; s.sand = c.w[(int)Bio::Taiga]; return s;
}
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
// What warmth does to the air: land that is warmer than the sea draws the sea air in (up to about 5 m/s), and by night it flows back out; sunny slopes draw air up
// them and cold ones pour it down; and air that has rested on hot ground goes up in columns.
static void stirAir(double dt, const V& at, const Clime& c) {
  static double look = 0, sx = 0, sz = 0; if (WX.run <= 0) look = 0;   // which way the sea lies, and how near: looked for once a second
  if ((look -= dt) <= 0) { look = 1; sx = sz = 0; for (int k = 0; k < 12; k++) { const double a = k * TAU / 12; for (double d : {80.0, 250.0, 600.0})
    if (H(at.x + cos(a) * d, at.z + sin(a) * d) < 0) { sx += cos(a) / d; sz += sin(a) / d; } } const double l = hypot(sx, sz), g = l > 1e-6 ? std::min(1.0, l * 80) / l : 0;
      sx *= g; sz *= g; }
  const double apart = FAULT == Fault::NoBreeze ? 0 : tempNow(c, HEAT.hour) - waterTemp(c, K::Ocean, 0, 0), blow = clamp(apart * 0.8, -2.5, 5), ease = std::min(1.0, dt / 20);
  WX.breezeX += (-sx * blow - WX.breezeX) * ease; WX.breezeZ += (-sz * blow - WX.breezeZ) * ease;
  WX.slopes += (clamp(HEAT.load / 8, -1, 1) * (1 - WX.storm) - WX.slopes) * ease;
  // the speed of rising air, from the heat the ground gives off and the depth of the stirred layer, 1000 m (Allen 2006)
  const double U = hypot(WX.windX, WX.windZ), ra = 208 / std::max(0.7, U), give = std::max(0.0, HEAT.load) / ra; WX.rise = cbrt(give * 1000 * 9.81 / (WX.temp + 273.15));
  WX.driftX += WX.windX * dt; WX.driftZ += WX.windZ * dt; WX.run += (U + 1e-3) * dt;
}
void updateClimate(double dt, const V& at, double hour) {
  const Clime c = climeAt(at.x, at.z); WX.temp = tempNow(c, hour);
  if (WX.active) {
    if (WX.left <= 0 && (WX.next -= dt) <= 0) { const double wet = rainSeason(c); if (rnd() < 0.25 + wet * 0.75) { WX.left = 70 + rnd() * 190 * (0.4 + wet);
      ev("rain", seasonName(c)); } WX.next = 150 + rnd() * 420; }
    if (WX.left > 0) { WX.left -= dt; WX.storm = std::min(1.0, WX.storm + dt * 0.035); } else WX.storm = std::max(0.0, WX.storm - dt * 0.03);
  }
  const double fall = WX.storm * (0.35 + 0.65 * clamp(c.wet * 1.3, 0, 1)), frozen = smooth(1.8, -0.4, WX.temp); WX.rain = fall * (1 - frozen); WX.snow = fall * frozen;
  WX.soaked = clamp(WX.soaked + dt * (WX.rain * 0.12 - (WX.rain > 0.02 ? 0 : 0.008)), 0, 1);
  // Rain that reaches the ground soaks in as fast as the soil allows; what is left over stands in the hollows, and when they are full it runs off (research note
  // 2026-12-21-grass-soil-rain, C100 to C108). Steady intake, mm/h: clay 3, loam 15, sand 120, forest floor 337 (C100, C101, C103). A dry soil takes water
  // faster and slows towards that figure as it wets (Horton, C102: the decay of 3 an hour is from there, the fourfold start is tuned). Tuned, not measured: the
  // heaviest rain is 60 mm/h, the hollows hold 6 mm, and an hour of soaking passes in 50 seconds, as an hour does in the game's twenty-minute day.
  static const double TAKES[4] = {3, 15, 120, 337}; const double hours = dt / 50, mmh = WX.rain * FULL_RAIN_MMH;
  for (int k = 0; k < 4; k++) {
    WX.soakT[k] = clamp(WX.soakT[k] + (mmh > 0.5 || WX.pond[k] > 0 ? hours : -hours * 0.25), 0, 3);
    const double take = TAKES[k] * (1 + 3 * exp(-3 * WX.soakT[k])), gain = (mmh - take) * hours, over = std::max(0.0, WX.pond[k] + gain - PUDDLE_MM);
    WX.pond[k] = clamp(WX.pond[k] + gain, 0, PUDDLE_MM); WX.flow[k] += (over / std::max(hours, 1e-9) - WX.flow[k]) * std::min(1.0, dt / 5);
  }
  // the large-scale wind backs and veers over minutes, and blows up with a storm; on a clear night the air near the ground goes still
  const double t = gameTime, dir = 0.9 + vnoise(t * 0.0021, 3) * 2.4 + vnoise(t * 0.011, 9) * 0.6, low = sunHeight(hour),
    night = (hour < 12 ? smooth(0.45, 0.08, low) : smooth(0.05, -0.12, low)) * (1 - WX.storm),
        /* in the morning it stays still until the sun has warmed the ground enough to stir it */
   
    speed = std::max(0.4, 3.4 + vnoise(t * 0.0047, 17) * 3.2 + vnoise(t * 0.023, 29) * 1.2) * (1 - 0.5 * night) + WX.storm * 8;
  updateHeat(dt, c, hour); stirAir(dt, at, c);
  WX.windX = cos(dir) * speed + WX.breezeX; WX.windZ = sin(dir) * speed + WX.breezeZ; seaState = WX.active ? clamp(0.55 + speed * 0.1, 0.5, 2.2) : 1;
}

// ================================================================= wind
// What hills, boulders and trunks upwind leave of the wind. swing: how the wake sways from side to side as it sheds its eddies, a fraction of the wind.
constexpr double SHED = 0.198;   // eddies a body sheds for each of its own widths the wind runs
static double openFraction(const V& p, double ux, double uz, double* swing = nullptr) {
  if (FAULT == Fault::NoShelter) return 1; double k = 1; for (double d : {5.0, 12.0, 26.0, 55.0}) { const double rise = (H(p.x - ux * d, p.z - uz * d) - p.y + 0.4) / d;
    if (rise > 0) k *= exp(-rise * 1.6); }
  auto wake = [&](double cx, double cz, double r, double ahead, double inWake) { if (swing) *swing += 0.45 * inWake * smooth(0, r * 3, ahead) *
    sin(TAU * SHED * (WX.run - ahead * 1.2) / (2 * r) + cx * 1.7 + cz * 2.3); };
  static std::vector<Boulder*> bl; boulderNear({p.x - ux * 2.5, p.y, p.z - uz * 2.5}, 2.5, bl);
  for (Boulder* b : bl) { const double ahead = (p.x - b->c.x) * ux + (p.z - b->c.z) * uz, side = fabs((p.x - b->c.x) * uz - (p.z - b->c.z) * ux);
    if (ahead > 0 && p.y < b->c.y + b->r) { const double in = smooth(b->r * 1.3, b->r * 0.4, side) * smooth(b->r * 6, b->r, ahead); k *= 1 - 0.8 * in;
      wake(b->c.x, b->c.z, b->r, ahead, in); } }
  V m{p.x - ux * 2, p.y, p.z - uz * 2}, q; for (Seg* s : query(m, 2)) {   // the wake of a trunk: a few diameters long
    if (!s->vert || s->kind == K::Vine || s->r < 0.15) continue; segPt(s, segT(p, s), q); const double ahead = (p.x - q.x) * ux + (p.z - q.z) * uz,
      side = fabs((p.x - q.x) * uz - (p.z - q.z) * ux);
    if (ahead > 0 && fabs(q.y - p.y) < 0.5) { const double in = smooth(s->r * 2, s->r * 0.5, side) * smooth(s->r * 12, s->r * 2, ahead); k *= 1 - 0.65 * in;
      wake(q.x, q.z, s->r, ahead, in); } }
  return k;
}
// The wind at a height as a share of the wind at 10 m. In the open it grows with the logarithm of the height; among trees of height TALL it dies away downwards
// from their tops as exp(a (z / TALL - 1)), and above them it is logarithmic again over a rougher, lifted ground (Stull).
constexpr double TALL = 18, DENSE = 1.9;
static double profileAt(double up, double leaves, bool sea) {
  const double z0 = sea ? 0.0002 : 0.04, open = log(1 + up / z0) / log(1 + 10 / z0); if (leaves <= 0.01) return std::min(open, 1.7);
  const double over = log(1 + 60 / 0.04) / log(1 + 10 / 0.04) / log((60 - 0.65 * TALL) / (0.1 * TALL)), top = over * log(3.5),
    wood = up > TALL ? over * log((up - 0.65 * TALL) / (0.1 * TALL)) : top * exp(DENSE * (up / TALL - 1));
  return lerp(std::min(open, 1.7), std::min(wood, 1.7), leaves);
}
static double shelter(const V& p, double* swing) {
  const double U = hypot(WX.windX, WX.windZ) + 1e-9, ux = WX.windX / U, uz = WX.windZ / U, bed = H(p.x, p.z), ground = std::max(bed, 0.0);
  if (p.y < bed - 0.5) return 0.04 * (1 - caveShade(p));
  const double up = std::max(0.05, p.y - ground), leaves = canopyAbove({p.x, std::min(p.y, ground + 6), p.z}, 22);
  // the shape the wind meets: the ground, or the sea where that is lower, since the air does not know the sea floor
  auto lie = [&](double d) { return std::max(H(p.x + ux * d, p.z + uz * d), 0.0); };
  const double slope = (lie(12) - lie(-12)) / 24, crest = (2 * ground - lie(30) - lie(-30)) / 60;
  return profileAt(up, leaves, bed < -0.05) * (1 + clamp(crest * 2.2 + slope * 0.5, -0.5, 1.1)) * openFraction(p, ux, uz, swing);
}
double shelterAt(const V& p) { return shelter(p, nullptr);
}
// Gusts: eddies of every size from 900 m down to 6 m, each as strong as the measured spectrum of wind near the ground makes it (Kaimal), carried along by the wind itself.
constexpr int GUSTS = 14; struct Gust { double kx, kz, at, a; };
static const Gust* gusts() {
  static Gust g[GUSTS]; static bool made = false; if (made) return g; made = true; double sum = 0; for (int i = 0; i < GUSTS; i++) {
    const double wave = 900 * pow(6.0 / 900, i / (GUSTS - 1.0)), f = 10 / wave, turn = i * 2.39996; g[i] = {TAU / wave * cos(turn), TAU / wave * sin(turn), fmod(i * 4.1231, TAU),
      sqrt(105 * f / pow(1 + 33 * f, 5.0 / 3))}; sum += sq(g[i].a) / 2; }
  for (int i = 0; i < GUSTS; i++) g[i].a /= sqrt(sum); return g;   // together their variance is 1
}
void gustWaves(float* out) { const Gust* g = gusts(); for (int i = 0; i < 8; i++) { const Gust& q = g[i + 3]; *out++ = (float)q.kx; *out++ = (float)q.kz;
  *out++ = (float)fmod(q.kx * WX.driftX + q.kz * WX.driftZ - q.at, TAU); *out++ = (float)q.a; } }
V windAt(const V& p) {
  if (windScale <= 0) return {}; const double ground = H(p.x, p.z); if (p.y < ground - 0.5) return {}; const double U = hypot(WX.windX, WX.windZ) + 1e-9, ux = WX.windX / U,
    uz = WX.windZ / U, up = std::max(0.0, p.y - std::max(ground, 0.0)); double swing = 0, along = 0, across = 0, big = 0;
  const Gust* g = gusts(); for (int i = 0; i < GUSTS; i++) { const double a = g[i].kx * (p.x - WX.driftX) + g[i].kz * (p.z - WX.driftZ) + g[i].at, c = g[i].a * cos(a);
    along += c; across += g[i].a * sin(a); if (i < 5) big += c; }
  // turbulence: variance 6 u*2, where u* is 0.41 / ln(10 / z0) of the wind: gusty over land (z0 0.03 m), steadier over smooth water (0.0002 m); hot ground stirs it further
  const double k = shelter(p, &swing), stir_ = FAULT == Fault::NoGusts ? 0 : lerp(0.173 * U + 0.35 * WX.rise, 0.093 * U, smooth(0, -2, ground)), u = std::max(-0.3 * U,
    U + stir_ * along) * k,
    v = (0.75 * stir_ * across + swing * U) * k;
  V w{ux * u - uz * v, 0, uz * u + ux * v}, n; Hn(p.x, p.z, n); const double into = w.x * n.x + w.z * n.z;
  w.y = -into * exp(-up / 35) / std::max(0.4, n.y) * 0.8;   // air has to climb the hill it meets
  if (n.y < 0.95) { w.x -= n.x * into * 0.5 * exp(-up / 12); w.z -= n.z * into * 0.5 * exp(-up / 12); }   // and is steered along it close to the ground
  if (n.y < 0.995 && ground > 1) {   // up the slope when the sun has warmed it, down it at night: a layer some 20 m deep, thickest over steep ground
    const double tilt = sqrt(1 - n.y * n.y), s = 3 * WX.slopes * smooth(0.05, 0.5, tilt) * up / (up + 0.6) * exp(-up / 20) * std::max(0.25, k > 1 ? 1 : k) / tilt;
    w.x -= n.x * s; w.z -= n.z * s; w.y += s * tilt * tilt / std::max(0.4, n.y); }
  // a column where the air is drawn together over warm land; over water, which the sun hardly warms, it only sinks to make up for what rises elsewhere
  if (WX.rise > 0.2 && up > 1) { const double z = std::min(up, 900.0) / 1000, land = 1 - smooth(0, 1, waterInfo(p.x, p.z).y - ground);
    w.y += WX.rise * cbrt(z) * (1 - 1.1 * z) * (smooth(0.2, 1.4, big) * 1.6 * land - 0.3); }
  return w.multiplyScalar(windScale);
}
