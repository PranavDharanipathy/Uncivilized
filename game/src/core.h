// Core: maths (semantics follow three.js r128 so the simulation matches the web original), RNG, noise, settings, events.
#pragma once
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <algorithm>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

constexpr double PI = 3.141592653589793, D2R = PI / 180, TAU = PI * 2;
inline double clamp(double v, double a, double b) { return v < a ? a : v > b ? b : v; }
inline double lerp(double a, double b, double t) { return a + (b - a) * t; }
inline double smooth(double e0, double e1, double x) { x = clamp((x - e0) / (e1 - e0), 0, 1); return x * x * (3 - 2 * x); }
inline double sq(double x) { return x * x; }
inline double sgn(double x) { return x > 0 ? 1 : x < 0 ? -1 : 0; }

struct Q; struct M4;
struct V {
  double x = 0, y = 0, z = 0;
  V& set(double a, double b, double c) { x = a; y = b; z = c; return *this; }
  V& copy(const V& o) { x = o.x; y = o.y; z = o.z; return *this; }
  V clone() const { return *this; }
  V& setY(double v) { y = v; return *this; }
  V& setScalar(double v) { x = y = z = v; return *this; }
  V& add(const V& o) { x += o.x; y += o.y; z += o.z; return *this; }
  V& sub(const V& o) { x -= o.x; y -= o.y; z -= o.z; return *this; }
  V& addVectors(const V& a, const V& b) { return set(a.x + b.x, a.y + b.y, a.z + b.z); }
  V& subVectors(const V& a, const V& b) { return set(a.x - b.x, a.y - b.y, a.z - b.z); }
  V& addScaledVector(const V& o, double s) { x += o.x * s; y += o.y * s; z += o.z * s; return *this; }
  V& multiplyScalar(double s) { x *= s; y *= s; z *= s; return *this; }
  V& divideScalar(double s) { return multiplyScalar(1 / s); }
  V& negate() { x = -x; y = -y; z = -z; return *this; }
  double dot(const V& o) const { return x * o.x + y * o.y + z * o.z; }
  double lengthSq() const { return x * x + y * y + z * z; }
  double length() const { return std::sqrt(lengthSq()); }
  V& normalize() { double l = length(); return divideScalar(l ? l : 1); }
  V& setLength(double l) { return normalize().multiplyScalar(l); }
  V& crossVectors(const V& a, const V& b) { return set(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
  V& cross(const V& b) { V a = *this; return crossVectors(a, b); }
  V& lerp(const V& o, double t) { x += (o.x - x) * t; y += (o.y - y) * t; z += (o.z - z) * t; return *this; }
  double distanceTo(const V& o) const { double a = x - o.x, b = y - o.y, c = z - o.z; return std::sqrt(a * a + b * b + c * c); }
  V& applyQuaternion(const Q& q);
  V& applyAxisAngle(const V& axis, double ang);
};
struct Q {
  double x = 0, y = 0, z = 0, w = 1;
  Q& set(double a, double b, double c, double d) { x = a; y = b; z = c; w = d; return *this; }
  Q& copy(const Q& o) { *this = o; return *this; }
  Q& identity() { return set(0, 0, 0, 1); }
  Q& invert() { x = -x; y = -y; z = -z; return *this; }
  Q& normalize() {
    double l = std::sqrt(x * x + y * y + z * z + w * w);
    if (l == 0) return identity();
    l = 1 / l; x *= l; y *= l; z *= l; w *= l; return *this;
  }
  Q& mul(const Q& a, const Q& b) {
    return set(a.x * b.w + a.w * b.x + a.y * b.z - a.z * b.y, a.y * b.w + a.w * b.y + a.z * b.x - a.x * b.z,
               a.z * b.w + a.w * b.z + a.x * b.y - a.y * b.x, a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z);
  }
  Q& multiply(const Q& b) { Q a = *this; Q c = b; return mul(a, c); }
  Q& premultiply(const Q& b) { Q a = *this; Q c = b; return mul(c, a); }
  Q& setFromAxisAngle(const V& a, double ang) { double h = ang / 2, s = std::sin(h); return set(a.x * s, a.y * s, a.z * s, std::cos(h)); }
  Q& setFromUnitVectors(const V& f, const V& t) {
    double r = f.dot(t) + 1;
    if (r < 2.220446049250313e-16) {
      if (std::abs(f.x) > std::abs(f.z)) set(-f.y, f.x, 0, 0); else set(0, -f.z, f.y, 0);
    } else set(f.y * t.z - f.z * t.y, f.z * t.x - f.x * t.z, f.x * t.y - f.y * t.x, r);
    return normalize();
  }
  Q& slerp(const Q& b, double t);
  Q& setXYZ(double ex, double ey, double ez);   // Euler order XYZ
  Q& setYXZ(double ex, double ey, double ez);   // Euler order YXZ
  Q& setBasis(const V& bx, const V& by, const V& bz);
};
struct Euler { double x = 0, y = 0, z = 0; Euler& fromQ(const Q& q); };   // YXZ order
struct M4 {
  double e[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
  M4& compose(const V& p, const Q& q, const V& s);
  static M4 mul(const M4& a, const M4& b);
  V point(const V& p) const { return {e[0] * p.x + e[4] * p.y + e[8] * p.z + e[12], e[1] * p.x + e[5] * p.y + e[9] * p.z + e[13], e[2] * p.x + e[6] * p.y + e[10] * p.z + e[14]}; }
};
inline V& V::applyQuaternion(const Q& q) {
  double ix = q.w * x + q.y * z - q.z * y, iy = q.w * y + q.z * x - q.x * z, iz = q.w * z + q.x * y - q.y * x, iw = -q.x * x - q.y * y - q.z * z;
  return set(ix * q.w + iw * -q.x + iy * -q.z - iz * -q.y, iy * q.w + iw * -q.y + iz * -q.x - ix * -q.z, iz * q.w + iw * -q.z + ix * -q.y - iy * -q.x);
}
inline V& V::applyAxisAngle(const V& axis, double ang) { Q q; return applyQuaternion(q.setFromAxisAngle(axis, ang)); }

struct Color {
  double r = 1, g = 1, b = 1;
  Color() {}
  Color(double a, double c, double d) : r(a), g(c), b(d) {}
  explicit Color(uint32_t h) : r((h >> 16 & 255) / 255.0), g((h >> 8 & 255) / 255.0), b((h & 255) / 255.0) {}
  Color& setHSL(double h, double s, double l);
  Color& toLinear();
  Color& lerp(const Color& o, double t) { r += (o.r - r) * t; g += (o.g - g) * t; b += (o.b - b) * t; return *this; }
  Color& scale(double s) { r *= s; g *= s; b *= s; return *this; }
};
inline Color C(uint32_t h) { Color c(h); return c.toLinear(); }

// ---- deterministic world RNG (mulberry32, same stream as the original) and free-running randomness ----
double R();
extern int32_t rngSeed;
double rnd();   // non-deterministic, for effects / AI dice (Math.random in the original)
void rndSeed(uint64_t s);

// A small generator for things that are made on demand: seed it from a position and it always makes the same thing there.
struct Dice {
  uint32_t s; explicit Dice(uint32_t seed) : s(seed * 2654435761u ^ 0x9E3779B9u) { if (!s) s = 1; for (int i = 0; i < 3; i++) (*this)(); }
  double operator()() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (s >> 4) / 268435456.0; }
  double in(double a, double b) { return a + (b - a) * (*this)(); }
};

double hash2(int x, int z);
double vnoise(double x, double z);
double fbm(double x, double z, int o = 4);
double ridged(double x, double z, int o = 4);

// ---- everything a thing can be made of ----
enum class K : uint8_t { None, Trunk, Branch, Vine, Palm, Stem, Post, Rock, Cliff, Wood, Sand, Mud, Water, Grass, Ground, Terrain, River, Lake, Pond, Ocean, Snow, Canopy };
const char* kname(K k);

// ---- animals large enough to matter, and the kinds of call they make
enum class Beast { Jaguar, Eagle, Croc, Panther, Leopard, Hawk, Vulture, Shark, Deer, Capybara };
enum class Cry { Idle, Warn, Attack, Pain };

// ---- settings & save data (plain key=value text under %LOCALAPPDATA%\Uncivilized) ----
struct Settings {
  bool comfort = false, ghost = true, haptics = true, inv = false, assist = true, help = true, vsync = true, fullscreen = false;
  double sens = 1, stab = 0.85, vol = 0.7;
  std::string gripMode = "hold", readout = "full", quality = "ultra", freeTime = "cycle";
  int dayLen = 20;
};
extern Settings S;
extern std::wstring dataDir;
void loadSettings();
void saveSettings();
struct Best { int stars = 0; double time = 0; };
extern std::map<std::string, Best> BEST;
extern double survBest;
void loadProgress();
void saveProgress();
std::vector<float> loadGhost(const std::string& id);
void saveGhost(const std::string& id, const std::vector<float>& d);
void logf(const char* fmt, ...);

// ---- event log (drives the tutorials and the automated tests) ----
struct Ev { std::string type; double t; std::string what, kind; double n; };
extern std::vector<Ev> EVENTS;
extern double gameTime;
void ev(const char* type, const std::string& what = "", const std::string& kind = "", double n = 0);

// ---- deliberate sabotage (--fault <name>): proves that the checks notice a broken game. Never active in normal play.
enum class Fault { None, Gravity, NoRise, NoPump, NoDrain, NoBreak, FreeWin, Warp, Flip, LookDrift, ClimbTilt, NoMount, StiffVine, NoDrag,
  NoCanopy, NoShelter, SteelTrees, NoFallHarm, FullMoon, NoDrift, NoHide, NoHeal, NoCatch, NoBar, AirRight, NoBrush, EyeInside, NoRipple, WasteMemory, WasteCard, WasteTime,
  Spiral, SlickBark, SeeThrough, GhostLimbs, NoCrouch, StiffTorso, EvenGrass, StillVines, BareStart, ClockWind, ShadowHops, KeepLand, NoPace,
  NoPhoto, HardShadows, NoMotion, NoHistory, BlackSea, FlatSea, DarkSeam, BlueHills, LeafSpecks, CutRings,
      /* the photographic level: cannot run; shadows of one width; history not moved; no history; no shadows of its own on water */
  FlatDay, NoLapse, NoBreeze, NoGusts, ThinAir, FastWaves, StaleWaves, FlatRivers, LeakyWater, NoAddedMass, FlatFloat, WarmWater,
  AnyBird, FloatingFeet, OpenWings, SlowBeat, AnyBug, FloatingBugs, SlowBugs, SameWings };
extern Fault FAULT;
bool setFault(const std::string& name);
const char* faultName();

struct Audit { int teleports = 0, steps = 0, spawns = 0; double maxCorr = 0; };
extern Audit AUDIT;
