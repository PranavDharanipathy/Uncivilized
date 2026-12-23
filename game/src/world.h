// The island: height field, water bodies, climbable segments, plants, boulders and the spatial queries the physics uses.
#pragma once
#include "core.h"

constexpr struct { double x = 10, z = -20; } IC;
struct GridDef { double x0 = IC.x - 360, z0 = IC.z - 360, size = 720, cell = 1.5; int n = 481; };
constexpr GridDef GRID;
struct Rect { double x0, x1, z0, z1; };
constexpr Rect GROVE{-38, 64, -30, 28};
constexpr struct { double x = -10, z = 9, r = 6.5; } POND;
constexpr struct { double x = -95, z = 62, r = 30, y = 5.2; } LAKE;
extern double POND_Y;
struct River { std::vector<std::pair<double, double>> nodes; std::vector<double> w, y; double depth = 2.1; };
extern River RIVER;
struct RiverHit { double d, y, w, dx, dz, slope; int k; double t; };
bool riverQuery(double x, double z, RiverHit& out);
double rectDist(double x, double z, const Rect& r);
inline bool inGrove(double x, double z, double m = 0) { return rectDist(x, z, GROVE) <= m; }
double landMask(double x, double z);
extern std::vector<float> HG;
void buildTerrainGrid();
extern double seaState;   // how high the swell runs: the wind makes it
double H(double x, double z);
double floorAt(const V& p);                              // the ground below a point: the terrain, or the floor of the cave it is in
double airSD(const V& p, V& n, bool* rock = nullptr);    // distance to solid ground, positive in air; rock: the solid is a cave wall
V& Hn(double x, double z, V& out);
K matAt(double x, double z);
struct Water { double y = -1e9; K kind = K::None; V cur; bool fresh = true; double slope = 0; double sx = 0, sz = 0; };   // sx, sz: how the surface leans under its waves
Water& waterInfo(double x, double z, Water& o);
inline Water waterInfo(double x, double z) { Water w; return waterInfo(x, z, w); }
Water& waterAt(const V& p, Water& o);                    // the same, but knows about pools inside caves

// What only a vine has, kept apart: there are some fifty thousand lengths of wood round the player and a few hundred vines.
// rope: the simulated shape, top to bottom; mode: its sway in the wind; gripP, gripT: where it is held
// top: where it hangs from; reach, roots: the holds on it this step; awake: swinging freely; held: by the player; moved: must be drawn again
struct Line { V dir, gripP; double gripT = 0; std::vector<V> rope, ropeWas, mode; V top, reach; int step = -1, roots = 0; bool awake = false, held = false, moved = false; };
struct Seg {
  V a, b, ab; double r, cr, len; Seg *next = nullptr, *prev = nullptr; int id, st = 0; K kind; bool vert, hard, gone = false;   // gone: broken off
  int slot = -1, bough = -1, timber = -1, link = 0;   // where its bending is kept (forest.h)
  Seg* host = nullptr; double hostT = 0;                       // a vine hangs from this; the wall of a plank root leans on it
  double grown = 0;                                            // how wood is rooted (limbInst in wild.cpp): it says how far the foot of a length swells
  std::unique_ptr<Line> line; std::unique_ptr<std::string> name;   // only what a vine has; only the few pieces of the courses have names
  V c() const { return {(a.x + b.x) * 0.5, (a.y + b.y) * 0.5, (a.z + b.z) * 0.5}; }   // its middle
  double rad() const { return len / 2 + r; } double len2() const { return len * len; }
  bool is(const std::string& n) const { return name && *name == n; } void call(const std::string& n) { name = std::make_unique<std::string>(n); }
  std::string label() const { return name ? *name : std::to_string(id); }
};
extern std::vector<Seg*> segs;
extern std::vector<Seg*> VINES;
struct Blob { V p; double r; Seg* on = nullptr; double t = 1; V home; };   // a mass of leaves, carried by a branch (home: that point of the branch at rest)
extern std::vector<Blob> blobs;
struct Tree { V base, mid, top; Seg *s1, *s2; double h, r; V at(double y) const; V atAbs(double Y) const { return at(Y - base.y); } };
struct Training { Tree T1, T2; Seg *B1, *B2, *V1; }; extern Training TR;
extern Tree BIG;
struct Canopy { std::vector<Tree> trees; std::vector<Seg*> bars; Seg *vine, *finish; std::vector<V> rings; double z; }; extern Canopy CR;
struct VineCourse { std::vector<Seg*> vines; Seg* finish; }; extern VineCourse VS;
struct Skills { double barY; Seg* bar; V rock, spawn; }; extern Skills JS;
struct PalmTree { V top; std::vector<Seg*> chain; double h, az, x, z; std::vector<V> slots; int nuts = 0; };
extern std::vector<PalmTree*> PALMS;
struct Finger { V p; double a; bool taken; double ripe; };
struct Leaf { double a, tilt, len; };
struct BananaPlant { double x, z; V base, top; Seg* stem; V dir; double az; V bunchTop, bunchBot; int hands; std::vector<Finger> fingers; double ripe; std::vector<Leaf> leaves; };
extern std::vector<BananaPlant*> BPLANTS;
struct Boulder { V c; double r, cr; Q q, qi; bool oriented = false, hewn = false; };   // hewn: a weathered block of the mainland, not a rolled round one
extern std::vector<Boulder> BOULDERS;
Seg* addSeg(const V& a, const V& b, double r, K kind);    // for the mainland's trees: makes it and files it for query()
void addBlob(const Blob& b); void addBoulder(const Boulder& b);
void blobsNear(const V& p, double r, std::vector<Blob*>& out);
constexpr double BEARS = 0.9;   // a mass of leaves at least this big across has twigs enough, matted together, to hold a monkey up (m, tuned)
double leafTop(const V& p, Blob** on);                    // height of the springy top of the foliage under p, or -1e9
void buildWorld();
// The generated island is the one the web version has, and parity holds it to that. Its trees were two straight posts with sticks in them, so the game then takes them
// away and stands grown trees in their places (plantIsland in growth.cpp). Only the limbs the courses are named for stay, each rooted in the new trunk.
struct OldTree { V foot; double h, r; int mission; double bar, clear; };   // mission: -1 a jungle tree; bar: height its course limb leaves it, clear: no limb below this
struct Root { Seg* s; int end; Seg* trunk; };                              // a course limb, which end is rooted, and the undrawn trunk length that carries it
extern std::vector<Root> ROOTED; extern std::vector<Seg*> HIDDEN; extern int goneBark, goneBlobs;
std::vector<OldTree> takeTrees(); void reseat(int mission, const std::vector<V>& line, double r); void fileIsle();

std::vector<Seg*>& query(const V& p, double r);
void boulderNear(const V& p, double r, std::vector<Boulder*>& out);
double boulderRad(const Boulder& b, const V& dir);
double stoneForm(const V& dir);   // how far out the face of a weathered block lies in that direction, for a block of size 1
double boulderSD(const Boulder& b, const V& p, V& outN);
double boulderTop(const Boulder& b, double x, double z);
double segT(const V& p, const Seg* s);
V& segPt(const Seg* s, double t, V& o);
// Wood as it is drawn, for whatever must agree with the picture: the eye, and a body against a trunk. lobe: 0.75 is the middle of a foot's ridges, 1.3 their tops.
double limbWidth(double t, double L, double r0, double r1, double code, double lobe);
double limbFoot(double code, double r0, double L);
double woodR(const Seg* s, double t, const V& p, double turn = 0);   // how thick the drawn wood is on the side facing p
V& woodMid(const Seg* s, double t, V& o);
constexpr int ROPE_N = 12;   // links in a simulated vine
void updateVines(double dt, const V* eye = nullptr);   // eye: vines near it feel the wind
void setVineDir(Seg* s, const V& dir);
// Light and rain come down from a wide piece of sky, not from one point of it: the leaf masses over a circle of 4 m count by their area, and leaves over
// leaves hide the sky by Beer and Lambert's law, as in a real canopy.
struct Overhead { double area = 0;
  void add(double dx, double dz, double r) { const double in = (4 + r - sqrt(dx * dx + dz * dz)) / (2 * std::min(r, 4.0)); if (in > 0) area += r * r * std::min(1.0, in); }
  double cover() const { return 1 - exp(-1.2 * area / 16); } };
double canopyAbove(const V& p, double maxUp = 18);   // how much of the sky over a point is leaves, 0..1
void buildCanopyHash();
