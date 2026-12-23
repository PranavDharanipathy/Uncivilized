// The temperature of air, ground and water. The day curve, the laws of moist air and the heat balance of the ground come from the sources named in
// research/2026-12-21-water-air-heat.md; what is chosen by eye or by reasoning alone is marked tuned.
#include "heat.h"
#include "land.h"
Heat HEAT;

// ================================================================= laws
double satVapour(double t) { return 610.78 * exp(17.27 * t / (t + 237.3)); }
double dewPoint(double vapour) { const double g = log(std::max(vapour, 1.0) / 610.78); return 237.3 * g / (17.27 - g); }   // satVapour, turned round
double airPressure(double up) { return 101325 * pow(1 - 0.0065 * up / 288.15, 9.80665 * 0.0289652 / (8.31446 * 0.0065)); }
double airDensity(double t, double vapour, double pressure) { const double k = t + 273.15; return (pressure - vapour) / (287.058 * k) + vapour / (461.495 * k); }
double airViscosity(double t) { const double k = t + 273.15; return 1.716e-5 * pow(k / 273, 1.5) * (273 + 111) / (k + 111); }
static double along(const double* at, const double* v, int n, double x) {   // straight lines between measured points
  if (x <= at[0]) return v[0]; for (int i = 1; i < n; i++) if (x <= at[i]) return lerp(v[i - 1], v[i], (x - at[i - 1]) / (at[i] - at[i - 1])); return v[n - 1]; }
double waterDensity(double t, bool salt) { static const double A[] = {0, 4, 10, 20, 30}, D[] = {999.84, 999.97, 999.70, 998.21, 995.65};
  return along(A, D, 5, t) * (salt ? 1.025 : 1); }
double waterViscosity(double t) { return 2.939e-5 * exp(507.88 / (clamp(t, 0, 60) + 273.15 - 149.3)); }
double waterTension(double t) { static const double A[] = {0, 10, 20, 30}, S[] = {0.07564, 0.07422, 0.07275, 0.07118}; return along(A, S, 4, t); }

// ================================================================= the day
constexpr double LATITUDE = 10, DECLINATION = -4;   // as in the sky (sky.cpp, skyVector)
double sunHeight(double hour) { return sin(LATITUDE * D2R) * sin(DECLINATION * D2R) + cos(LATITUDE * D2R) * cos(DECLINATION * D2R) * cos((hour - 12) / 24 * TAU); }
double dayShape(double hour) {   // a sine by day and a dying curve by night, fitted to air 1.5 m up: warmest A hours after noon, coldest C from sunrise
  constexpr double A = 1.86, B = 2.20, C = -0.17;
  static const double half = acos(-tan(LATITUDE * D2R) * tan(DECLINATION * D2R)) / TAU * 24, rise = 12 - half, set = 12 + half, day = set - rise;
  auto sine = [&](double h) { return sin(PI * (h - rise - C) / (day + 2 * A - 2 * C)); };
  hour = fmod(fmod(hour, 24) + 24, 24); if (hour >= rise + C && hour <= set) return sine(hour);
  const double since = hour > set ? hour - set : hour + 24 - set, night = 24 - day + C, end = exp(-B); return sine(set) * (exp(-B * since / night) - end) / (1 - end);
}
static double dayMean() { static double m = -1; if (m < 0) { m = 0; for (int k = 0; k < 288; k++) m += dayShape(k / 12.0) / 288; } return m; }
// How far the air warms from dawn to afternoon, in the dry and in the wet half of the year. Measured for the first three and the fifth and sixth (Manaus, Chiang Mai,
// Lusaka, Asheville, Fairbanks); cloud forest and high ground are tuned. The damp is the yearly mean where it is measured.
static const double RANGE[BIOS][2] = {{9.6, 7.5}, {16, 7.6}, {17, 9}, {7, 5}, {14, 11}, {13, 9.5}, {11, 9}}, DAMP[BIOS][2] = {{0.75, 0.86}, {0.54, 0.82}, {0.46, 0.82},
  {0.74, 0.97}, {0.66, 0.84}, {0.50, 0.74}, {0.55, 0.75}};
static double blend(const double (*t)[2], const Clime& c) { const double wet = rainSeason(c); double s = 0; for (int k = 0; k < BIOS;
  k++) if (c.w[k] > 0) s += c.w[k] * lerp(t[k][0], t[k][1], wet);
  return s; }
double tempNow(const Clime& c, double hour) {   // open air 1.5 m up. Cloud keeps the sun out by day and the warmth in by night, and rain cools the air it falls through
  const double range = blend(RANGE, c) * (1 - 0.6 * WX.storm);
  return c.mean + c.swing * cos((YEAR.year() - 0.54) * TAU) + (FAULT == Fault::FlatDay ? 0 : range * (dayShape(hour) - dayMean())) - 3 * WX.storm; }
static double vapourNow(const Clime& c, double air) {   // the water in the air stays much the same through a day, so the same air is damp at dawn and dry after noon
  const double e = blend(DAMP, c) * satVapour(c.mean + c.swing * cos((YEAR.year() - 0.54) * TAU)); return lerp(e, std::max(e, 0.95 * satVapour(air)), 0.8 * WX.storm); }

// ================================================================= the ground: force-restore
constexpr double SIGMA = 5.670374e-8, HOUR_S = 50;   // W/m2K4; an hour passes in 50 s in the game's twenty-minute day
struct Skin { double albedo, c1, soak; };            // c1: how much a joule warms it, K m2/J; soak: how freely it dries, 0..1 (tuned)
static const Skin SKIN[GROUND_HEATS] = {{0.25, 8e-6, 0.55}, {0.40, 1.28e-5, 0.04}, {0.20, 4.8e-6, 0}, {0.12, 8e-6, 0.45}, {0.17, 6.4e-6, 1}};
static double sunLoad(double hour) { const double s = std::max(0.0, sunHeight(hour)); return 1000 * pow(s, 1.15) * (1 - 0.75 * WX.storm); }   // tuned: clear sky, sea level
static void stepGround(double s, double air, double vapour, double wind, double sun) {   // s: seconds of the game's own day
  const double k = air + 273.15, ra = 208 / std::max(0.7, wind), rho = airDensity(air, vapour, 101325), sky = clamp(0.52 + 0.0065 * sqrt(vapour) + 0.2 * WX.storm, 0.6, 0.98);
  for (int i = 0; i < GROUND_HEATS; i++) {
    const Skin& g = SKIN[i]; double& T = HEAT.ground[i]; const double t = T + 273.15, soak = clamp(g.soak + (i == RockHeat ? 0.6 : 0.4) * WX.soaked, 0, 1);
    const double gain = (1 - g.albedo) * sun + 0.95 * SIGMA * (sky * sq(sq(k)) - sq(sq(t))) - rho * 1005 * (T - air) / ra -
      soak * std::max(0.0, rho * 2.45e6 * 0.622 / 101325 * (satVapour(T) - vapour)) / (ra + 100);
    // the slope of the losses, so that a long step settles where it should instead of swinging past
    const double slope = 4 * 0.95 * SIGMA * t * t * t + rho * 1005 / ra + soak * rho * 2.45e6 * 0.622 / 101325 * satVapour(T) * 0.06 / (ra + 100), C2 = TAU / 86400;
    T += s * (g.c1 * gain - C2 * (T - HEAT.deep)) / (1 + s * (g.c1 * slope + C2));
  }
}
void updateHeat(double dt, const Clime& c, double hour) {
  const double air = tempNow(c, hour), mean = c.mean + c.swing * cos((YEAR.year() - 0.54) * TAU), wind = hypot(WX.windX, WX.windZ), away = fabs(fmod(hour - HEAT.hour + 36,
    24) - 12);
  HEAT.sun = sunLoad(hour); HEAT.deep = mean + 0.5;
  if (fabs(mean - HEAT.mean) > 1.5 || away > 0.2) {   // somewhere else, or some other time: live through the two days before
    for (double& g : HEAT.ground) g = mean;
    for (int k = 240; k > 0; k--) { const double h = hour - k * 0.2, a = tempNow(c, h); stepGround(720, a, vapourNow(c, a), wind, sunLoad(fmod(h + 96, 24))); }
  }
  HEAT.hour = hour; HEAT.mean = mean; stepGround(dt * 3600 / HOUR_S, air, vapourNow(c, air), wind, HEAT.sun); HEAT.open = air; HEAT.vapour = vapourNow(c, air);
    HEAT.load = HEAT.ground[GrassHeat] - air;
}

// ================================================================= water: it follows the air and the sun late and little, the more so the deeper it is mixed
double waterTemp(const Clime& c, K kind, double below, double shade) {
  // d: how deep the water is stirred through; a heat exchange of 30 W/m2K with the air makes the time it takes to follow (tuned, a light wind)
  const double d = kind == K::Ocean ? 20 : kind == K::Lake ? 2 : kind == K::Pond ? 0.8 : 0.35, late = 998 * 4182 * d / 30, w = TAU / 86400, lag = atan(w * late),
    small_ = 1 / hypot(1, w * late);
  const double yearly = kind == K::Ocean ? 0.75 : 0.95, mean = c.mean + c.swing * yearly * cos((YEAR.year() - (kind == K::Ocean ? 0.64 : 0.55)) * TAU);
  const double sun = (1 - 0.85 * shade) * (1 - 0.6 * WX.storm), swing = 0.5 * blend(RANGE, c) + 13 * sun;   // 13: half the noon sun over the same exchange
  double t = mean + 1.5 * sun + swing * small_ * cos((HEAT.hour - 13) / 24 * TAU - lag);
  // the sun warms a skin on still water, and under a lake's stirred layer lies the cold of the last cool season
  if (kind == K::Lake || kind == K::Pond) { t += 1.6 * HEAT.sun / 900 * sun * exp(-std::max(0.0, below) / 0.4) / (1 + 0.15 * sq(hypot(WX.windX, WX.windZ)));
    t = lerp(t, std::min(t, mean - 1.5 - 0.7 * c.swing), smooth(1.5, 4, below)); }
  return std::max(t, kind == K::Ocean ? -1.8 : 0.0);
}

// ================================================================= at a point
HeatAt heatAt(const V& p) {
  HeatAt r; const double gy = H(p.x, p.z), up = p.y - gy, hour = HEAT.hour; const Clime c = climeAt(p.x, p.z, gy); r.open = tempNow(c, hour); r.vapour = vapourNow(c, r.open);
  const double cave = caveShade(p), wind = hypot(WX.windX, WX.windZ), night = smooth(0.05, -0.12, sunHeight(hour)), clear = (1 - WX.storm) * smooth(5, 1.5, wind);
  r.shade = canopyAbove({p.x, std::max(p.y, gy + 0.3), p.z}, 22); r.sun = HEAT.sun * (1 - 0.92 * r.shade) * (1 - cave); r.pressure = airPressure(std::max(0.0, p.y));
  // leaves overhead take the top off the day (about 4 degrees) and keep a degree of it for the night
  r.air = r.open + r.shade * (1 - 5 * dayShape(hour)) * (1 - 0.6 * WX.storm);
  if (night * clear > 0.01) {   // cold air is heavy: on a still, clear night it drains into the hollows
    double rim = 0; for (int k = 0; k < 6; k++) rim += H(p.x + cos(k * TAU / 6) * 45, p.z + sin(k * TAU / 6) * 45) / 6;
    r.air -= 3 * night * clear * smooth(0, 14, rim - gy) * smooth(20, 2, up); }
  const Water w = waterInfo(p.x, p.z); const bool wetHere = w.y > gy; const double below = wetHere ? w.y - p.y : 0;
  if (wetHere) { r.water = waterTemp(c, w.kind, below, r.shade); r.ground = r.water; }
  else {   // the ground here is a mix of the kinds stepped above, moved along with the air of this place, and shaded by what stands over it
    const K s = matAt(p.x, p.z); const int g = s == K::Sand ? SandHeat : s == K::Rock ? RockHeat : s == K::Mud ? MudHeat : GrassHeat;
    const double shift = r.open - HEAT.open, litter = HEAT.ground[LitterHeat] + shift;
    r.ground = lerp(HEAT.ground[g] + shift, litter - 0.92 * std::max(0.0, litter - r.air), r.shade); }
  // close to the ground the air takes its warmth (a logarithmic layer, from 1 cm to 1.5 m); above that it cools as it is lifted, or warms on a still night
  const double near_ = clamp(log(1.5 / clamp(up, 0.01, 1.5)) / log(150), 0, 1); if (!wetHere) r.air = lerp(r.air, r.ground, near_ * 0.8);
  else if (below < 0) r.air = lerp(r.air, r.water, 0.35 * exp(below / 1.5));
  if (up > 1.5) r.air += (up - 1.5) * (FAULT == Fault::NoLapse ? 0 : lerp(-0.0065 - 0.0033 * smooth(100, 500, HEAT.sun), 0.05 * clear * smooth(120, 60, up), night * clear));
  if (cave > 0) r.air = lerp(r.air, c.mean, cave);   // deep in the rock it is the mean of the year, day and night
  if (wetHere) r.vapour = lerp(r.vapour, std::max(r.vapour, 0.98 * satVapour(r.water)), 0.35 * exp(-std::max(0.0, -below) / 2)); r.vapour *= 1 + 0.08 * r.shade;
  const double full = satVapour(r.air), over = r.vapour / full; r.mist = smooth(0.96, 1.06, over) * smooth(6, 1, wind); r.vapour = std::min(r.vapour, full);
  r.damp = r.vapour / full; r.dew = dewPoint(r.vapour); r.rho = airDensity(r.air, r.vapour, r.pressure); r.mu = airViscosity(r.air); return r;
}

// ================================================================= a warm body of 7 kg
double coreChange(double core, double airT, double wind, double waterT, double under, double soaked, double work) {
  constexpr double AREA = 0.43, HOLDS = 7 * 3470;                                  // m2 of skin and J/K: from body mass by the usual scaling (tuned)
  if (FAULT == Fault::WarmWater) under = 0; const double shiver = clamp((37 - core) * 1.5, 0, 3), makes = 45 * AREA * (1 + work * 6 + shiver);   // resting: 45 W/m2, macaque
  const double dry = 10.4 * (1 + 0.12 * sqrt(std::max(0.0, wind))) * (1 + 0.9 * soaked), wet = 32;     // W/m2K: macaque in air; soaked fur and water are tuned
  const double loses = AREA * (dry * (1 - under) * (core - airT) * 0.55 + wet * under * (core - waterT)), sweat = std::max(0.0, core - 38.6) * 160;
  return (makes - loses * clamp(1 + (core - 38) * 0.35, 0.45, 1.6) - sweat) / HOLDS;   // a cold body shuts the blood out of its skin, a hot one opens it
}
