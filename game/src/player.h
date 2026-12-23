// The monkey: a 7 kg XPBD rigid body with four limbs that grip the world, stepped at 240 Hz.
#pragma once
#include "world.h"
constexpr double EYE_FIELD = 114;   // degrees across: the binocular field of forward-facing primate eyes
constexpr double MASS = 7, INV_M = 1 / MASS, G = 9.81, H_STEP = 1.0 / 240;
struct Item;
struct Grip { bool surf = false; Seg* seg = nullptr; double t = 0; V p, n; K kind = K::None; double L = -1; K mat() const { return seg ? seg->kind : kind; } };
using OGrip = std::optional<Grip>;
enum class Mode { Ground, Air, Swing, Suspend, Climb, Swim, Down, Mount };   // Mount: pulling yourself up onto a branch
const char* modeName(Mode m);
struct Limb { const char* n; int side; bool arm; double L; V o; V vis; bool init = false; double curl = 0.2; };
extern Limb LIMBS[4];
struct Coll { V o; double r, vol; double sub = 0, wy = 0; };
extern Coll COLL[3];
struct Player {
  V x, v, w; Q q; V xp; Q qp;
  OGrip grips[4], cand[4], pending[4];
  bool latch[4]{}, tog[4]{}, relatch[4]{}, handLock[2]{};
  double limbCd[4]{}, transit[4]{};
  Item* held[2]{};
  double cooldown = 0, leftT = 0, leapT = 0, kickT = 0, ignoreT = 0;
  std::vector<Seg*> leftSegs; Seg* ignoreSeg = nullptr;
  Q gaze, rel; double facing = 0, quad = 1, rear = 0;
  Mode mode = Mode::Ground, lastMode = Mode::Ground;
  bool grounded = false, onBranch = false, inWater = false, stamInf = true;
  double headDepth = -1; K waterKind = K::None, lastImpactKind = K::None;
  V cling; Seg* clingOn = nullptr;   // which side of the wood the hands and feet are planted on, while climbing
  double stam = 1, oxy = 1, slipT = 0, downT = 0, impact = 0, airT = 0, phase = 0, climbPhase = 0, fov = 78, landDip = 0, wet = 0;
  double core = 38, skinAir = 26, skinWater = 26, airRho = 1.17;   // the body's own warmth, and the air and water against its skin: deg C, kg/m3
  double coyote = 0, jumpBuf = 0;   // a jump still counts just after stepping off an edge, or just before landing
  Seg* mountSeg = nullptr; V mountAt, mountSide; double mountT = 0; bool mountOver = false;
  double vineStretch = 0; bool onLeaves = false, tumbling = false;
  bool crouched = false; double low = 0;                            // crouching: asked for (it stays until asked again), and how far down the body is
  double twist = 0, lean = 0, turnT = 0; bool unwind = false; int leanArm = -1;   // the chest turned on the hips, and a shoulder pushed out, toward what one hand reaches
  double legs = 1, effort = 1, knock = 0, hidden = 0; double arm[4] = {1, 1, 1, 1}; bool lost[4]{};   // what wounds leave of each limb (vital.h); hidden: 1 = unseen in a bush
  V lastEnd, twRef{0, 0, 1}, pivot;
  double swingAmp = 0, eyePen = 0, eyePenMax = 0, eyeNear = 9, eyeNearMin = 9, spinPeak = 0; int hands = 0, feet = 0;
};
extern Player P;
struct Input {
  double lx = 0, ly = 0; bool hold[4]{}, src[4]{};
  bool jump = false, jumpHeld = false, release = false, sprint = false, brach = false, level = false, use = false, thro = false;
  double rollIn = 0, useHeld = 0, yawD = 0, pitD = 0;
};
extern Input INP;
struct Ground { double y = -1e9; V n{0, 1, 0}; K kind = K::None; Seg* seg = nullptr; double t = 0; };
extern Ground GP;
struct SpawnGrip { int limb; Seg* seg; double t; };

extern V head, camF, camR, camU, camPos; extern Q camQ; extern double smSpeed;
int nGrips();
V& toWorld(const V& o, V& out);
V& limbRoot(int i, V& out); void nearest(const V& a, const V& b, const V& c, const V& d, double& s, double& t);
constexpr double CROUCH = 0.10;   // how far down a crouch goes, m: hips at 72% of standing height (r-body: 70 to 75%)
V& anchorOf(const Grip& g, const V& root, V& o);
V& gripNormal(const Grip& g, const V& root, V& o);
OGrip findGrab(int i, bool assist, const V* nearP = nullptr);
Ground& groundProbe(const V& p);
void spawn(const V& pos, double yaw, double pitch, const std::vector<SpawnGrip>& grips = {});
void updateGaze(double yawD, double pitD, double rollD, bool level, double dt);
void step(double h);
Seg* mountTarget();
void slip();
void sfxFrame(double dt);
void updateCamera(double dt);
