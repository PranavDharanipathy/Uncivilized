// How the mainland is shown: ground and water at falling detail with distance, forests near and far, caves, and fallen branches.
#pragma once
#include "forest.h"
#include "gfx.h"
void buildLeafShapes();                            // before the island is drawn: it uses the same leaves and stones
void buildWild();                                  // shared shapes and materials; call once, after the island is complete
void updateWild(double dt, const V& cam);          // each frame: ask for what is needed, show what is ready
void wildAllDetail(bool on);                        // show every nearby chunk in full detail, however far: the picture to compare the real one with
void settleWild(const V& cam);                     // wait until the surroundings are there (after a jump to a new place)
void stopWild();
Mat* leafyMat(double rough, int wind, Leafy kind);
Color barkColour(int kind, double v);   // fissured, smooth or flaky
// One length of a limb as the bark shader draws it, joined to the lengths before and after it (limbPos in shaders.hlsl)
struct LimbPart { V a, b, t0, t1; double r0, r1, code, girth; };
LimbPart limbOf(const Seg* s, const std::function<void(const Seg*, V&, V&)>& rest);   // rest: where a length lies when nothing bends it
void limbInst(Inst& o, const LimbPart& w);
double limbThick(const LimbPart& w, double t);   // how thick it is drawn at t along it, lobes of the foot left out
void twigTo(std::vector<Inst>& out, const V& from, const V& to, double r, int slot, double t, int kind, double snow);   // a woody link that rides on one point of a branch
constexpr int GRASS_FORMS = 6;   // as GRASSES in foliage.h
void isleGrass(double x, double h, double z, double size, double yaw, double tone, bool dense);   // a grass plant of the island; dense: only on High and Ultra
bool grassNear(double x, double z, double r, int* tally);   // how many grass plants of each growth form stand within r of a spot, and last the sum of their sizes in
                                                               // hundredths; false where the land is not made
int looseLitter(double x, double z, double r, int& onMud);   // patches of loose dead leaves within r of a spot, and how many lie on a water's soaked margin
Mat* linkMat(); double grassiness(double x, double z, double h, double slope);   // how much grass grows here, 0..1
extern Geo *puffGeo[(int)Lf::N][4], *barkGeo, *barkNear, *rockGeo;
