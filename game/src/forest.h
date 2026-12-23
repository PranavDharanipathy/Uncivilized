// Trees as living, elastic structures: what grows where, how it bends, sways, twists and breaks, and what can be found in it.
#pragma once
#include <array>
#include "climate.h"

// ---- species. Each has a few grown examples (Proto); every tree on the mainland is one of them, turned and scaled.
enum class Sp { Kapok, Jungle, Banyan, Teak, Acacia, Gnarled, Maple, Spruce, Cecropia, Dipterocarp, Understorey, Oak, Birch, Pine, SilkCotton, N };
enum class Lf { Broad, Glossy, Feathery, Lobed, Needle, N };
struct Species { const char* name; Lf leaf; double shed; uint32_t green, autumn; };   // shed: how fully it drops its leaves
extern const Species SPECIES[];
// parent: the limb it grows from, -1 the trunk itself, -2 rooted in the ground, -3 the rest of a rooted pillar (prev is the length below it). prev: it carries that
// length on, as one limb. held: a pillar stands under it. plank: this is one rail of a plank root, a thin wall of wood between a root and the
// trunk, and the wall reaches this far above and below the rail where it meets the trunk
struct ProtoSeg { V a, b; double r; K kind; int parent, prev; double plank = 0; bool held = false; };
struct ProtoPuff { V p; double r; int seg; double t; V axis; double flat; };   // axis: the way its twigs grow from the limb; flat: how thin the spray is from top to bottom
// How a mass of leaves sits on its limb: its root on the wood, its twigs along `axis`, turned about it by `spin`, or held level when it is a flat spray.
struct PuffPose { Q q; V s; V root; }; PuffPose puffPose(const V& axis, double flat, double spin, double r);
struct Proto { Sp sp; int variant; std::vector<ProtoSeg> segs; std::vector<ProtoPuff> puffs; double h = 0, spread = 0, girth = 0; };
constexpr int VARIANTS = 6;   // six ages, from the old giant to the sapling (AGE in growth.cpp)
const Proto& protoOf(Sp s, int variant);
// wide: how much broader than its example it grew; lx, lz: how far it leans, in metres for each metre up
struct TreeAt { Sp sp; int variant; V p; double yaw, scale; float tint; double wide = 1, lx = 0, lz = 0; bool bare = false; };   // bare: no climbers
inline V standAt(const TreeAt& t, const V& p) {   // where a point of the example is on this tree; askFar in wild.cpp makes the same thing as a matrix
  const double cy = cos(t.yaw), sy = sin(t.yaw), w = t.scale * t.wide, y = p.y * t.scale;
  return {t.p.x + (p.x * cy + p.z * sy) * w + t.lx * y, t.p.y + y, t.p.z + (p.z * cy - p.x * sy) * w + t.lz * y};
}
void plantIsland(); const std::vector<TreeAt>& isleTrees();   // grown trees in the places the island's generator chose, stood by the same rules as every other

// ---- the mainland is planted in square chunks, each made the first time anyone comes near
constexpr double CHUNK = 48;
struct Bush { V p; double r, h; int kind; };                     // kind: 0 leafy, 1 broad-leaved, 2 heather, 3 dwarf conifer
enum class Fo { Fig, Mango, Berry, PineNut, Bitterleaf, Aloe, Cinchona, Yarrow, Turmeric, N };
struct Forage { V p; Fo kind; double gone = 0; };                // gone: seconds until it has grown back
// axis, flat, spin: how the mass sits on its limb (puffPose)
struct Puff { V p; double r = 1; Seg* on = nullptr; double t = 1; Lf leaf = Lf::Broad; Color tint; double bare = 0; int bark = 0; V axis{0, 1, 0}; float flat = 1, spin = 0; };
// How the i-th leaf mass of a tree of this kind is turned and how bright it is. The tree drawn leaf by leaf and its stand-in far away both ask here, so that one
// can take the other's place without anything turning or changing colour.
struct PuffLook { double yaw, shade; }; PuffLook puffLook(Sp sp, int variant, size_t i);
struct Species; Color treeTint(const Species& s, double tint, double turn);   // the colour of one tree's leaves: its own shade of green, and how far it has turned
double meadow(double x, double z, const Clime& c);      // how far trees are kept off by soaked hollows and by old burns and grazing, 0..1
double treeCover(double x, double z, const Clime& c);   // how closed the canopy is over this spot of the mainland, 0..1
void groundKind(double x, double z, double* w);          // how much of the ground here is 0 clay pan or bare rock, 1 loam, 2 sand, 3 forest floor: four shares
int barkOf(Sp s);   // 0 fissured, 1 smooth, 2 flaky
struct Chunk {
  int cx = 0, cz = 0; std::vector<TreeAt> trees; std::vector<Bush> bushes; std::vector<Forage> forage; std::vector<int> rocks;
  std::vector<Seg*> bark, vines; std::vector<int> barkKind; std::vector<Puff> puffs; Clime clime; int serial = 0;
};
std::vector<TreeAt> plantTrees(int cx, int cz);                  // only which trees stand where; safe from any thread
inline uint32_t seedAt(int x, int z, int salt) { return (uint32_t)x * 73856093u ^ (uint32_t)z * 19349663u ^ (uint32_t)salt * 83492791u; }   // a seed from a place
bool plantable(double x, double z, double& h, double steepest);
Chunk* chunkAt(int cx, int cz);                                  // null until made
extern std::vector<Chunk*> NEARBY;                               // around the player now
extern std::vector<Bush> BUSHES;
void addBush(const Bush& b);
const Bush* bushAt(const V& p);                                  // the bush this point is inside, if any
std::vector<Forage*> forageNear(const V& p, double r);
void growForest(const V& at, bool all);                          // make what is needed around a place
void initForest();                                               // give the island's own trees their elasticity
void hangLeaves(std::vector<Blob>& list);                        // each mass of leaves moves with the nearest wood

// ---- elasticity
// A limb is one bending thing from the collar to the tip, though it is made of several straight lengths (links). u runs along it from 0 at the collar to 1 at the tip.
struct Link { Seg* s; V a0, b0; double u0 = 0, u1 = 1, w1 = 1; };   // a0, b0: its ends at rest; w1: how much of the tip's movement its outer end makes
struct Bough {
  std::vector<Link> links; int parent = -1, hostLink = 0; double hostT = 0;   // the limb it grows from, and which length of it, and how far along that
  double at = 0, from = 0, len = 1, r = 0;                       // at: the same place as a share of the whole limb (or of the trunk's height); from: where on itself it is held
  V d, v, load, borne; double added = 0, twistLoad = 0, reach = 0;   // d: how far the tip is from rest; reach: how far out the load is
  double k = 0, m = 0, c = 0, strength = 0, leaf = 0, stress = 0; int weak = 0; bool gone = false, held = false, hangs = false;   // weak: the length that is nearest to breaking
  Seg* tip() const { return links.back().s; }
};
struct Timber {
  std::vector<Seg*> trunk; std::vector<V> rest; std::vector<Bough> boughs; V sway, swayV, load; double twist = 0, twistV = 0, torque = 0;
  double h = 1, kTrunk = 1, mTrunk = 1, kTwist = 1, iTwist = 1, crown = 0, shed = 0, quiet = 0, spread = 0;
  int slot0 = 0, slot1 = -1, used = 0; bool awake = false, dirty = false;   // slot0..slot1: its places in FLEX; used: steps since something pushed on it
};
extern std::vector<Timber*> TIMBERS;
void loadSeg(Seg* s, double t, const V& force, double mass);     // something pushes on it there, this step
void bendTrees(double h, const V& at);                           // one physics step
double strainAt(const Seg* s, double t, double force);           // the fraction of its strength a steady weight there would use
void breakBough(Seg* s);                                         // the limb parts at the inner end of this length; all beyond it comes down
void restOf(const Seg* s, V& a, V& b);                           // where a length of wood is when nothing bends it
struct Fallen { V x, v, w; Q q; double len = 1, r = 0.1, mass = 1, rest = 0, life = 90; std::vector<Puff> puffs; };   // a limb that came down
extern std::vector<Fallen> FALLEN;
void updateFallen(double dt);
extern std::vector<float> FLEX;                                  // 8 floats per slot: how far each end has moved, and whether it is gone
double rustle(const V& p, double* creak);                        // how much the foliage near here is being thrown about
