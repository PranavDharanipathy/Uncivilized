// The mainland around the island: 8 x 8 km of terrain, the rivers and lakes that drain it, and the caves beneath it.
// Everything here is a pure function of position with its own noise, so the seeded island (world.cpp) is left exactly as it was.
#pragma once
#include "core.h"

constexpr double TILE = 96, CELL = 1.5; constexpr int TILE_N = 64, TILES = 84;   // height tiles: 64 x 64 cells of 1.5 m, on the island's own grid
struct LandDef { double x0 = -6590, z0 = -6812, size = TILE * TILES; };
constexpr LandDef LAND;
extern bool wideWorld;   // false until the island is complete, so that the mainland cannot disturb how it is made

void buildLand();                      // drainage, rivers, lakes, caves; about a second of work, once
double landH(double x, double z);      // ground height from the 1.5 m tiles (made on demand, safe from any thread)
double landRaw(double x, double z);    // the same surface computed directly, for distant ground
double inlandKm(double x, double z);   // how far north-west of the island, in km: the way to colder country
double barHeight(double x, double z);  // the sandbar that joins the island to the mainland
extern V landfall, barFrom;            // where the sandbar meets the mainland, and where it leaves the island

// ---- fresh water
struct Reach { double ax, az, bx, bz, ay, by, aw, bw; };   // one piece of river: ends, surface heights, half widths
extern std::vector<std::vector<Reach>> STREAMS;
struct ReachHit { double d, y, w, dx, dz, slope; };
bool streamQuery(double x, double z, ReachHit& out, double margin = 14);
struct LakeBody { double y, x0, x1, z0, z1, area; };
extern std::vector<LakeBody> LAKES;
int lakeAt(double x, double z);        // index into LAKES, or -1

// ---- caves: the space inside a chain of rounded chambers, carved out of the hillside
struct CaveNode { V p; double r, depth; int from; };   // depth: metres walked from the mouth
struct CaveSite { V p, n; double size; int kind; };
struct Cave {
  int id; V mouth, in; std::vector<CaveNode> nodes; V lo, hi; double waterY = -1e9; std::vector<CaveSite> gems, art;
};
extern std::vector<Cave> CAVES;
const Cave* caveNear(const V& p, double margin = 1);
double caveSD(const Cave& c, const V& p);                 // negative inside the cave
double caveDepth(const Cave& c, const V& p);              // metres from daylight
double caveShade(const V& p);                             // 0 in the open, towards 1 far inside
