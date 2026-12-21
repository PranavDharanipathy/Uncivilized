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
struct Water { double y = -1e9; K kind = K::None; V cur; bool fresh = true; double slope = 0; };
Water& waterInfo(double x, double z, Water& o);
inline Water waterInfo(double x, double z) { Water w; return waterInfo(x, z, w); }
Water& waterAt(const V& p, Water& o);                    // the same, but knows about pools inside caves

struct Seg {
  int id; V a, b; double r, cr; K kind; V ab; double len, len2; V c; double rad; bool vert; Seg *next = nullptr, *prev = nullptr; bool hard;
  int st = 0; std::string name;
  int slot = -1, bough = -1, timber = -1; bool gone = false;   // where its bending is kept (forest.h); gone: broken off
  Seg* host = nullptr; double hostT = 0;                       // a vine hangs from this
  // vines are ropes hanging from `top`
  int vi = -1; V top, dir, rp, gripP; double gripT = 0; bool awake = false; std::vector<V> rope, ropeWas;   // rope: the simulated shape, top to bottom
  int rk = -1, rn = 0; bool held = false, moved = false;
  std::string label() const { return name.empty() ? std::to_string(id) : name; }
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
struct Boulder { V c; double r, cr; Q q, qi; bool oriented = false; };
extern std::vector<Boulder> BOULDERS;
Seg* addSeg(const V& a, const V& b, double r, K kind);    // for the mainland's trees: makes it and files it for query()
void addBlob(const Blob& b); void addBoulder(const Boulder& b);
void blobsNear(const V& p, double r, std::vector<Blob*>& out);
double leafTop(const V& p, Blob** on);                    // height of the springy top of the foliage under p, or -1e9
void buildWorld();

std::vector<Seg*>& query(const V& p, double r);
void boulderNear(const V& p, double r, std::vector<Boulder*>& out);
double boulderRad(const Boulder& b, const V& dir);
double boulderSD(const Boulder& b, const V& p, V& outN);
double boulderTop(const Boulder& b, double x, double z);
double segT(const V& p, const Seg* s);
V& segPt(const Seg* s, double t, V& o);
constexpr int ROPE_N = 12;   // links in a simulated vine
void updateVines(double dt);
void setVineDir(Seg* s, const V& dir);
double canopyAbove(const V& p, double maxUp = 18);
void buildCanopyHash();
