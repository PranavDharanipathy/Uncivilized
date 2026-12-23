#include "core.h"
#include <windows.h>
#include <shlobj.h>
#include <cstdarg>
#include <fstream>
#include <sstream>
#include <random>
#include <mutex>

Q& Q::slerp(const Q& qb, double t) {
  if (t == 0) return *this;
  if (t == 1) return *this = qb;
  double X = x, Y = y, Z = z, W = w, c = W * qb.w + X * qb.x + Y * qb.y + Z * qb.z;
  if (c < 0) { w = -qb.w; x = -qb.x; y = -qb.y; z = -qb.z; c = -c; } else *this = qb;
  if (c >= 1) return set(X, Y, Z, W);
  double s2 = 1 - c * c;
  if (s2 <= 2.220446049250313e-16) { double s = 1 - t; w = s * W + t * w; x = s * X + t * x; y = s * Y + t * y; z = s * Z + t * z; return normalize(); }
  double sh = std::sqrt(s2), h = std::atan2(sh, c), ra = std::sin((1 - t) * h) / sh, rb = std::sin(t * h) / sh;
  return set(X * ra + x * rb, Y * ra + y * rb, Z * ra + z * rb, W * ra + w * rb);
}
Q& Q::setXYZ(double ex, double ey, double ez) {
  double c1 = cos(ex / 2), c2 = cos(ey / 2), c3 = cos(ez / 2), s1 = sin(ex / 2), s2 = sin(ey / 2), s3 = sin(ez / 2);
  return set(s1 * c2 * c3 + c1 * s2 * s3, c1 * s2 * c3 - s1 * c2 * s3, c1 * c2 * s3 + s1 * s2 * c3, c1 * c2 * c3 - s1 * s2 * s3);
}
Q& Q::setYXZ(double ex, double ey, double ez) {
  double c1 = cos(ex / 2), c2 = cos(ey / 2), c3 = cos(ez / 2), s1 = sin(ex / 2), s2 = sin(ey / 2), s3 = sin(ez / 2);
  return set(s1 * c2 * c3 + c1 * s2 * s3, c1 * s2 * c3 - s1 * c2 * s3, c1 * c2 * s3 - s1 * s2 * c3, c1 * c2 * c3 + s1 * s2 * s3);
}
Q& Q::setBasis(const V& X, const V& Y, const V& Z) {
  double m11 = X.x, m12 = Y.x, m13 = Z.x, m21 = X.y, m22 = Y.y, m23 = Z.y, m31 = X.z, m32 = Y.z, m33 = Z.z, tr = m11 + m22 + m33;
  if (tr > 0) { double s = 0.5 / sqrt(tr + 1.0); return set((m32 - m23) * s, (m13 - m31) * s, (m21 - m12) * s, 0.25 / s); }
  if (m11 > m22 && m11 > m33) { double s = 2.0 * sqrt(1.0 + m11 - m22 - m33); return set(0.25 * s, (m12 + m21) / s, (m13 + m31) / s, (m32 - m23) / s); }
  if (m22 > m33) { double s = 2.0 * sqrt(1.0 + m22 - m11 - m33); return set((m12 + m21) / s, 0.25 * s, (m23 + m32) / s, (m13 - m31) / s); }
  double s = 2.0 * sqrt(1.0 + m33 - m11 - m22); return set((m13 + m31) / s, (m23 + m32) / s, 0.25 * s, (m21 - m12) / s);
}
M4& M4::compose(const V& p, const Q& q, const V& s) {
  double x2 = q.x + q.x, y2 = q.y + q.y, z2 = q.z + q.z, xx = q.x * x2, xy = q.x * y2, xz = q.x * z2, yy = q.y * y2, yz = q.y * z2, zz = q.z * z2, wx = q.w * x2, wy = q.w * y2,
    wz = q.w * z2;
  double v[16] = {(1 - (yy + zz)) * s.x, (xy + wz) * s.x, (xz - wy) * s.x, 0, (xy - wz) * s.y, (1 - (xx + zz)) * s.y, (yz + wx) * s.y, 0,
                  (xz + wy) * s.z, (yz - wx) * s.z, (1 - (xx + yy)) * s.z, 0, p.x, p.y, p.z, 1};
  memcpy(e, v, sizeof e); return *this;
}
M4 M4::mul(const M4& a, const M4& b) {
  M4 o;
  for (int c = 0; c < 4; c++) for (int r = 0; r < 4; r++) { double s = 0; for (int k = 0; k < 4; k++) s += a.e[k * 4 + r] * b.e[c * 4 + k]; o.e[c * 4 + r] = s; }
  return o;
}
Euler& Euler::fromQ(const Q& q) {
  M4 m; m.compose({0, 0, 0}, q, {1, 1, 1}); const double* e = m.e;
  double m11 = e[0], m13 = e[8], m21 = e[1], m22 = e[5], m23 = e[9], m31 = e[2], m33 = e[10];
  x = asin(-clamp(m23, -1, 1));
  if (fabs(m23) < 0.9999999) { y = atan2(m13, m33); z = atan2(m21, m22); } else { y = atan2(-m31, m11); z = 0; }
  return *this;
}
Color& Color::setHSL(double h, double s, double l) {
  h = fmod(fmod(h, 1) + 1, 1); s = clamp(s, 0, 1); l = clamp(l, 0, 1);
  if (s == 0) { r = g = b = l; return *this; }
  double p = l <= 0.5 ? l * (1 + s) : l + s - l * s, q = 2 * l - p;
  auto hue = [](double p, double q, double t) { if (t < 0) t += 1; if (t > 1) t -= 1; if (t < 1.0 / 6) return p + (q - p) * 6 * t; if (t < 0.5) return q;
    if (t < 2.0 / 3) return p + (q - p) * 6 * (2.0 / 3 - t); return p; };
  r = hue(q, p, h + 1.0 / 3); g = hue(q, p, h); b = hue(q, p, h - 1.0 / 3); return *this;
}
static double s2l(double c) { return c < 0.04045 ? c * 0.0773993808 : pow(c * 0.9478672986 + 0.0521327014, 2.4); }
Color& Color::toLinear() { r = s2l(r); g = s2l(g); b = s2l(b); return *this; }

int32_t rngSeed = 7741;
static inline uint32_t imul(uint32_t a, uint32_t b) { return a * b; }
double R() {
  uint32_t s = (uint32_t)rngSeed + 0x6D2B79F5u; rngSeed = (int32_t)s;
  uint32_t t = imul(s ^ s >> 15, 1 | s);
  t = (t + imul(t ^ t >> 7, 61 | t)) ^ t;
  return (t ^ t >> 14) / 4294967296.0;
}
static std::mt19937_64 gen{std::random_device{}()};
double rnd() { return (gen() >> 11) * (1.0 / 9007199254740992.0); }
void rndSeed(uint64_t s) { gen.seed(s); }

double hash2(int x, int z) {
  uint32_t h = imul((uint32_t)x, 374761393u) + imul((uint32_t)z, 668265263u);
  h = imul(h ^ h >> 13, 1274126177u);
  return (h ^ h >> 16) / 4294967296.0;
}
double vnoise(double x, double z) {
  double fx = floor(x), fz = floor(z); int xi = (int)fx, zi = (int)fz; double xf = x - fx, zf = z - fz, u = xf * xf * (3 - 2 * xf), w = zf * zf * (3 - 2 * zf);
  double a = hash2(xi, zi), b = hash2(xi + 1, zi), c = hash2(xi, zi + 1), d = hash2(xi + 1, zi + 1);
  return lerp(lerp(a, b, u), lerp(c, d, u), w) * 2 - 1;
}
double fbm(double x, double z, int o) { double s = 0, a = 0.5, f = 1, n = 0; for (int i = 0; i < o; i++) { s += a * vnoise(x * f + i * 17.3, z * f - i * 9.1); n += a; a *= 0.5;
  f *= 2.03; } return s / n; }
double ridged(double x, double z, int o) { double s = 0, a = 0.5, f = 1, n = 0; for (int i = 0; i < o; i++) { double v = 1 - fabs(vnoise(x * f + i * 31.7, z * f + i * 7.9));
  s += a * v * v; n += a; a *= 0.5; f *= 2.1; } return s / n; }

const char* kname(K k) {
  static const char* n[] = {"", "trunk", "branch", "vine", "palm", "stem", "post", "rock", "cliff", "wood", "sand", "mud", "water", "grass", "ground", "terrain", "river", "lake",
    "pond", "ocean", "snow", "canopy"};
  return n[(int)k];
}

// ---------------------------------------------------------------- persistence
Settings S; std::wstring dataDir; std::map<std::string, Best> BEST; double survBest = 0;
using KV = std::map<std::string, std::string>;
static KV readKV(const std::wstring& f) {
  KV m; std::ifstream in(f.c_str()); std::string l;
  while (std::getline(in, l)) { if (!l.empty() && l.back() == '\r') l.pop_back(); auto p = l.find('=');
    if (p != std::string::npos && l[0] != '#') m[l.substr(0, p)] = l.substr(p + 1); }
  return m;
}
// write to a temp file and swap it in, so a crash can never leave a half-written save
static void writeFile(const std::wstring& f, const std::string& s) {
  std::wstring t = f + L".tmp"; { std::ofstream o(t.c_str(), std::ios::binary); o << s; if (!o) return; }
  MoveFileExW(t.c_str(), f.c_str(), MOVEFILE_REPLACE_EXISTING);
}
static double num(const std::string& s, double d) { try { double v = std::stod(s); return std::isfinite(v) ? v : d; } catch (...) { return d; } }
void loadSettings() {
  if (wchar_t e[512]; dataDir.empty() && GetEnvironmentVariableW(L"MONKEY_DATA", e, 512) - 1u < 511u) dataDir = e;   // set by launcher/test.ps1
  if (dataDir.empty()) { PWSTR p = nullptr; SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &p); dataDir = std::wstring(p ? p : L".") + L"\\Uncivilized";
    const std::wstring old = std::wstring(p ? p : L".") + L"\\MonkeySimulator"; MoveFileW(old.c_str(), dataDir.c_str());   // saves from before the rename
    CoTaskMemFree(p); }
  CreateDirectoryW(dataDir.c_str(), nullptr);
  KV m = readKV(dataDir + L"\\settings.cfg");
  auto B = [&](const char* k, bool& v) { if (m.count(k)) v = m[k] == "1"; };
  auto N = [&](const char* k, double& v, double a, double b) { if (m.count(k)) v = clamp(num(m[k], v), a, b); };
  auto E = [&](const char* k, std::string& v, std::initializer_list<const char*> o) { if (m.count(k)) for (auto s : o) if (m[k] == s) v = s; };
  B("comfort", S.comfort); B("ghost", S.ghost); B("haptics", S.haptics); B("inv", S.inv); B("assist", S.assist); B("help", S.help); B("vsync", S.vsync);
    B("inFullscreen", S.fullscreen);
  N("sens", S.sens, 0.3, 2.5); N("stab", S.stab, 0, 0.98); N("vol", S.vol, 0, 1);
  E("gripMode", S.gripMode, {"hold", "toggle"}); E("readout", S.readout, {"full", "compact", "off"}); E("quality", S.quality, {"photo", "ultra", "high", "low"});
    E("freeTime", S.freeTime, {"cycle", "day", "sunset", "night"});
  double d = S.dayLen; N("dayLen", d, 10, 40); S.dayLen = d < 15 ? 10 : d < 30 ? 20 : 40;
}
void saveSettings() {
  std::ostringstream o;
  o << "# Uncivilized settings\n" << "inFullscreen=" << S.fullscreen << "\nvsync=" << S.vsync << "\nquality=" << S.quality << "\nsens=" << S.sens << "\nstab=" << S.stab << "\nvol=" << S.vol
    << "\ninv=" << S.inv << "\ngripMode=" << S.gripMode << "\nassist=" << S.assist << "\nhelp=" << S.help << "\nreadout=" << S.readout << "\ncomfort=" << S.comfort << "\nghost=" << S.ghost
    << "\nhaptics=" << S.haptics << "\ndayLen=" << S.dayLen << "\nfreeTime=" << S.freeTime << "\n";
  writeFile(dataDir + L"\\settings.cfg", o.str());
}
void loadProgress() {
  KV m = readKV(dataDir + L"\\progress.cfg"); survBest = num(m["survBest"], 0);
  for (auto id : {"climb", "bananas", "canopy", "vines"}) { std::string k = id; if (m.count(k + ".stars")) BEST[k] = {(int)clamp(num(m[k + ".stars"], 0), 0, 3),
    num(m[k + ".time"], 0)}; }
}
void saveProgress() {
  std::ostringstream o; o << "survBest=" << survBest << "\n"; for (auto& [k, b] : BEST) o << k << ".stars=" << b.stars << "\n" << k << ".time=" << b.time << "\n";
  writeFile(dataDir + L"\\progress.cfg", o.str());
}
static std::wstring ghostPath(const std::string& id) { return dataDir + L"\\ghost_" + std::wstring(id.begin(), id.end()) + L".bin"; }
std::vector<float> loadGhost(const std::string& id) {
  std::ifstream f(ghostPath(id).c_str(), std::ios::binary); std::vector<float> d; float v; while (d.size() < 40000 && f.read((char*)&v, 4)) d.push_back(v); return d;
}
void saveGhost(const std::string& id, const std::vector<float>& d) { writeFile(ghostPath(id), std::string((const char*)d.data(), d.size() * 4)); }
void logf(const char* fmt, ...) {
  static std::mutex mx; std::lock_guard<std::mutex> g(mx); static FILE* f = nullptr;
  if (!f) { f = _wfsopen((dataDir + L"\\game.log").c_str(), L"w", 0x20); if (!f) return; }
  va_list a; va_start(a, fmt); vfprintf(f, fmt, a); va_end(a); fputc('\n', f); fflush(f);
}

Fault FAULT = Fault::None;
static const char* FAULT_NAMES[] = {"", "gravity", "no_rise", "no_pump", "no_drain", "no_break", "free_win", "warp", "flip",
  "look_drift", "climb_tilt", "no_mount", "stiff_vine", "no_drag", "no_canopy", "no_shelter", "steel_trees", "no_fall_harm", "full_moon", "no_drift", "no_hide", "no_heal",
    "no_catch", "no_bar", "air_right", "no_brush", "eye_inside", "no_ripple", "waste_memory", "waste_card", "waste_time",
    "spiral", "slick_bark", "see_through", "ghost_limbs", "no_crouch", "stiff_torso", "even_grass", "still_vines", "bare_start", "clock_wind", "shadow_hops", "keep_land",
    "no_pace",
    "no_photo", "hard_shadows", "no_motion", "no_history", "black_sea", "flat_sea", "dark_seam", "blue_hills", "leaf_specks", "cut_rings",
    "flat_day", "no_lapse", "no_breeze", "no_gusts", "thin_air", "fast_waves", "stale_waves", "flat_rivers", "leaky_water", "no_added_mass", "flat_float", "warm_water",
    "any_bird", "floating_feet", "open_wings", "slow_beat", "any_bug", "floating_bugs", "slow_bugs", "same_wings"};
bool setFault(const std::string& name) {
  for (int i = 1; i < (int)std::size(FAULT_NAMES); i++) if (name == FAULT_NAMES[i]) { FAULT = (Fault)i; return true; }
  return false;
}
const char* faultName() { return FAULT_NAMES[(int)FAULT]; }

std::vector<Ev> EVENTS; double gameTime = 0; Audit AUDIT;
void ev(const char* type, const std::string& what, const std::string& kind, double n) {
  EVENTS.push_back({type, gameTime, what, kind, n}); if (EVENTS.size() > 600) EVENTS.erase(EVENTS.begin(), EVENTS.begin() + 100);
}
