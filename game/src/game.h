// Shared game state and the functions modules call on each other.
#pragma once
#include "climate.h"
#include "gfx.h"
#include "player.h"
#include "vital.h"

// ---- time of day, sky and scene construction (scene.cpp)
struct Tod { double h = 9.5, rain = 0, cover = 0.45, coverT = 0.45, sunI = 0, elev = 0, night = 0, exposure = 1, moonLit = 0; V sunDir{0, 1, 0}, moonDir; Color sunCol; };
extern Tod TOD;
void updateSky(double dt, double shade, double underDepth);
std::string hhmm(double h);
void paintTextures(); void buildSceneMeshes(); void syncVineMesh(const V& cam); void setStars(float v); void initSky();
constexpr double BLOOD_SPREAD = 0.012, SEA_SPREAD = 0.25;   // m2/s: how fast eddies spread a stain in still water, and in the open sea
void updateWaves(double dt, const V& centre); double rippleAt(double x, double z); void stir(const V& p, double metres, double radius);   // waves.cpp
bool flowAt(double x, double z, V& out); double foamAt(double x, double z); double waterStanding();
void bleedInto(const V& at, double ml); double bloodScent(const V& p); double fallSpeed(double mm);
extern Tex *texBark, *texPalm, *texDetail, *texRock, *texSpot, *texScale;
struct Gold { V p; Node *g, *m; bool got; };
extern std::vector<Gold> GOLD; extern std::vector<Node*> ringNodes;
extern Node *flagNode, *finishFlag, *beacon, *beaconRing, *ghostNode;
void ringColor(int i, uint32_t c);
void emitP(const V& at, int count, double speed, uint32_t color, double up = 1, double grav = 1);
void splash(const V& at, double strength); void updateSplash(double dt, const V& cam);   // splash.cpp; strength: the speed it goes in at, m/s
void toss(const V& at, const V& v, double life, float size, double floor_, float bright = 1);
void updateParticles(double dt, const V& cam, double t);

// ---- items (items.cpp)
enum class IT { Coconut, Banana, Peel, Fish, Shell, Forage, Bug, Stick };
void litterSticks();   // dead sticks lying about near the player
struct Forage;   // forest.h
struct Bug { int kind = 0; V p, v; double t = 0; bool alive = false; double ph = 0; V goal;
  int now = 0, id = 0; Seg* seg = nullptr; double along = 0; V spot, up{0, 1, 0}, ahead{1, 0, 0};   // flying, landing or sitting; and what it sits on
  double yaw = 0, pitch = 0, roll = 0, age = 0, wait = 0, power = 1, open = 0, lit = 0; bool fine = false; int bark = 0; }; constexpr int BUG_KINDS = 13;
V woodSkin(const Seg* s, double along, const V& out, int bark); int barkUnder(const Seg* s);   // where the wood is seen: see creatures.cpp
double skinGap(const Seg* s, const V& p, int bark);   // how far a point is from the bark as it is drawn
extern std::vector<Bug> BUGS; void buildInsects(); void updateInsects(double dt); const char* bugName(int k); double bugFood(int k); Geo* bugGeo(int k);
const char* foodName(int fo);   // what grows wild: see Fo in forest.h
enum class Nut { Intact, Cracked, Broken };
struct Item {
  IT type; V p, v, spin; Q q; enum { Free, Tree, Held, Gone } state = Free; int hand = -1; bool rest = false, wet = false;
  double restT = 0, age = 0, life = 0, r = 0, mass = 0, rho = 0, e = 0, ripe = 0.8, water = 1, meat = 1, crack = 0, slipCd = 0; int sub = 0; Nut nut = Nut::Intact;
  PalmTree* palm = nullptr; Node *g = nullptr, *whole = nullptr, *crackLine = nullptr, *halves = nullptr; Mat* mat = nullptr;
};
extern std::vector<Item*> ITEMS; const char* itemName(IT t); const char* nutName(Nut n);
struct ItemCand { Item* item = nullptr; Finger* finger = nullptr; Forage* wild = nullptr; Bug* bug = nullptr; int gi = -1; double score = 1e9;
  explicit operator bool() const { return item || finger || wild || bug; } V at() const; };
extern ItemCand itemCand[2];
void buildItems(); void updateItems(double dt); void ripenBananas(double dt); ItemCand findItem(int i); void pickUp(int i, const ItemCand& c); void releaseItem(int i, bool thro);
bool useItem(int i); void kickItems(); bool tryDrinkWater(); V handPos(int i); Item* makeItem(IT t, const V& p, double ripe = 0.8); void removeItem(Item* it);

// ---- creatures (creatures.cpp)
enum class Mood { Roam, Stalk, Charge, Wait, Flee, Circle, Dive, Climb, Lurk, Approach, Lunge, Rest, Watch, Search, Peck };
void specimen(int k, const V& p, double yaw, int pose, double phase); std::string birdJson(int kind); std::string bugJson(int kind);
void bugSpecimen(int k, const V& p, double yaw, int pose, double phase);
void buildCreatures(); void updateFish(double dt, const V& m, bool inWater); void updateBirds(double dt, const V& m); void updateFlies(double t, const V& cam, double night);
bool catchFish(int i);

// ---- visible body (body.cpp)
// how far the eye is inside its own drawn body (0 when it is not)
void buildBody(); void updateBody(double dt, double t); extern Node* bodyNode; extern double eyeInBody, limbOverlap;

// ---- input (input.cpp)
enum class Dev { Kbm, Pad }; extern Dev lastDev;
enum Key { K_W, K_A, K_S, K_D, K_Q, K_E, K_Z, K_C, K_F, K_X, K_R, K_T, K_V, K_P, K_SPACE, K_SHIFT, K_UP, K_DOWN, K_LEFT, K_RIGHT, K_LBR, K_RBR, K_MINUS, K_EQUAL, K_ENTER, K_ESC,
  K_BACK, K_MOUSEL, K_MOUSER, K_TAB, K_CTRL, K_COUNT };
extern bool keys[K_COUNT]; extern std::vector<int> PRESS; extern double mdx, mdy;
void keyEvent(int k, bool down); void clearKeys(); void pollPad(); void gatherInput(double dt); void menuInput(); void rumble(double strong, double weak, int ms);
  void updateRumble(double dt);

// ---- survival, missions, screens (game.cpp)
struct Survival { bool on = false, alive = true; int day = 1, eaten = 0, drunk = 0; double health = 100, food = 85, water = 85, sleepT = 0, regenCd = 0; };
extern Survival SV; extern Vitals BODY;   // the monkey's own wounds and illnesses
void wound(Hurt kind, double force, Part part, const std::string& cause); void treat(int fo); std::string ailment();   // ailment: the worst thing wrong, in words
void feed(double f, double w); void drink(double w); void hurt(double amt, const std::string& cause);
void toast(const std::string& t, const std::string& sub = ""); void toastMaybe(const std::string& t, const std::string& sub = "");
struct TutState { int i = 0; double yawAcc = 0, sw = 0, inv = 0, t0 = 0, dt = 0; bool swam = false; };
struct Game {
  std::string mode, state = "menu", lastMission, briefId, briefFrom, obj, prog, tip, place, failTitle, failWhy, deadTitle, deadWhy;
    double time = 0, frac = 0, resTime = 0, deadDays = 0;
  std::optional<TutState> tut; std::optional<V> objPos; std::optional<double> fixedH = 9.5; int ringIdx = 0, ringsHit = 0, vIdx = 0, resStars = 0;
};
extern Game game;
struct Mission { std::string name, eye, desc; std::vector<std::string> tips; double s3 = 0, s2 = 0, limit = 0, h = 9; std::function<void()> spawn; };
extern std::map<std::string, Mission> MISSIONS; extern const std::vector<std::string> ORDER;
void initGame(); void startMission(std::string id); void updateMission(double dt); void updateSurvival(double dt); void advanceTime(double dt); void runTimers(double dt);
// by value: callers pass strings owned by menuItems, which a screen change clears
extern std::string screenName; void showScreen(std::string n); void openPause(); void resumeGame(); void doAct(std::string id);
 void adjustSetting(const std::string& k, int d); void setSettingNum(const std::string& k, double v); void setSettingOpt(const std::string& k, int i);
   void applySetting(const std::string& k); void goBack(); void cycleReadout();
struct SetDef { const char *key, *label; char kind; double a, b, step; std::vector<std::string> opts; };   // kind: n number, b bool, o option
extern const std::vector<SetDef> SETDEFS; double settingNum(const std::string& k); std::string settingText(const SetDef& d); int settingIndex(const SetDef& d); int qualityIndex();
extern bool quitRequested, displayChanged;
std::string key_(const char* a);   // keycap markup for the current input device
// What the automation channel has done to this session. Reported in every snapshot so a check can tell play from lab work.
struct DriveAudit { bool playerOnly = false; int blocked = 0, frames = 0, keys = 0, mouse = 0; std::vector<std::string> lab; std::optional<V> tree; };
extern DriveAudit DRIVE;
struct CamPose { double yaw, pitch, roll, upY, rollRad, pitchRad; }; CamPose camPose(); std::string snapshotJson(double fps);
extern double toastT, flashDmg, sleepFade, camUnder; extern std::string toastA, toastB;

// ---- UI (ui.cpp)
struct MenuItem { std::string id; D2D1_RECT_F r; };
extern std::vector<MenuItem> menuItems; extern int focusI;
void uiInit(); void uiDraw(double dt, double t, double fps); void uiLoading(double t, double prog); enum class Ptr { Move, Down, Up };
void uiPointer(Ptr what, double x, double y); void uiWheel(double x, double y, double notches);
std::string uiJson(); void uiReveal(); bool uiOverControl(); bool uiDragging(); void uiScreenChanged();
bool exportFonts(const std::wstring& dir); bool exportIcon(const std::wstring& path);
