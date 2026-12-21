// How the mainland is shown: ground and water at falling detail with distance, forests near and far, caves, and fallen branches.
#pragma once
#include "forest.h"
#include "gfx.h"
void buildLeafShapes();                            // before the island is drawn: it uses the same leaves and stones
void buildWild();                                  // shared shapes and materials; call once, after the island is complete
void updateWild(double dt, const V& cam);          // each frame: ask for what is needed, show what is ready
void settleWild(const V& cam);                     // wait until the surroundings are there (after a jump to a new place)
void stopWild();
Mat* leafyMat(double rough, int wind, Leafy kind);
Color barkColour(int kind, double v);   // fissured, smooth or flaky
void twigTo(std::vector<Inst>& out, const V& from, const V& to, double r, int slot, double t, int kind, double snow);   // a woody link that rides on one point of a branch
Mat* linkMat(); double grassiness(double x, double z, double h, double slope);   // how much grass grows here, 0..1
extern Geo *grassGeo, *grassFar, *puffGeo[(int)Lf::N][4], *barkGeo, *barkNear, *rockGeo;
