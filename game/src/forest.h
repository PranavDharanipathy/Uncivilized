// Trees as living, elastic structures: what grows where, how it bends, sways, twists and breaks, and what can be found in it.
#pragma once
#include <array>
#include "climate.h"

// ---- species. Each has a few grown examples (Proto); every tree on the mainland is one of them, turned and scaled.
enum class Sp { Kapok, Jungle, Banyan, Teak, Acacia, Gnarled, Maple, Spruce, N };
enum class Lf { Broad, Glossy, Feathery, Lobed, Needle, N };
struct Species { const char* name; Lf leaf; double shed; uint32_t green, autumn; };   // shed: how fully it drops its leaves
extern const Species SPECIES[];
struct ProtoSeg { V a, b; double r; K kind; int parent, prev; };   // parent: the limb it grows from, -1 the trunk itself, -2 rooted in the ground
struct ProtoPuff { V p; double r; int seg; double t; };
struct Proto { Sp sp; int variant; std::vector<ProtoSeg> segs; std::vector<ProtoPuff> puffs; double h = 0, spread = 0; };
constexpr int VARIANTS = 4;
const Proto& protoOf(Sp s, int variant);
struct TreeAt { Sp sp; int variant; V p; double yaw, scale; float tint; };

// ---- the mainland is planted in square chunks, each made the first time anyone comes near
constexpr double CHUNK = 48;
struct Bush { V p; double r, h; int kind; };                     // kind: 0 leafy, 1 broad-leaved, 2 heather, 3 dwarf conifer
enum class Fo { Fig, Mango, Berry, PineNut, Bitterleaf, Aloe, Cinchona, Yarrow, Turmeric, N };
struct Forage { V p; Fo kind; double gone = 0; };                // gone: seconds until it has grown back
struct Puff { V p; double r = 1; Seg* on = nullptr; double t = 1; Lf leaf = Lf::Broad; Color tint; double bare = 0; int bark = 0; };
int barkOf(Sp s);   // 0 fissured, 1 smooth, 2 flaky
struct Chunk {
  int cx = 0, cz = 0; std::vector<TreeAt> trees; std::vector<Bush> bushes; std::vector<Forage> forage; std::vector<int> rocks;
  std::vector<Seg*> bark, vines; std::vector<int> barkKind; std::vector<Puff> puffs; Clime clime; int serial = 0;
};
std::vector<TreeAt> plantTrees(int cx, int cz);                  // only which trees stand where; safe from any thread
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
struct Bough {
  Seg* s; int parent; double at, from; V a0, b0;                 // at: where on its parent it grows; from: where on itself it is held
  V d, v, load, borne; double added = 0, twistLoad = 0;                 // d: how far the tip is from rest
  double k = 0, m = 0, c = 0, strength = 0, leaf = 0, stress = 0;
};
struct Timber {
  std::vector<Seg*> trunk; std::vector<V> rest; std::vector<Bough> boughs; V sway, swayV, load; double twist = 0, twistV = 0, torque = 0;
  double h = 1, kTrunk = 1, mTrunk = 1, kTwist = 1, iTwist = 1, crown = 0, shed = 0, quiet = 0; bool awake = false, dirty = false;
};
extern std::vector<Timber*> TIMBERS;
void loadSeg(Seg* s, double t, const V& force, double mass);     // something pushes on it there, this step
void bendTrees(double h, const V& at);                           // one physics step
double strainAt(const Seg* s, double t, double force);           // the fraction of its strength a steady weight there would use
void breakBough(Seg* s);
struct Fallen { V x, v, w; Q q; double len = 1, r = 0.1, mass = 1, rest = 0, life = 90; std::vector<Puff> puffs; };   // a limb that came down
extern std::vector<Fallen> FALLEN;
void updateFallen(double dt);
extern std::vector<float> FLEX;                                  // 8 floats per slot: how far each end has moved, and whether it is gone
double rustle(const V& p, double* creak);                        // how much the foliage near here is being thrown about
