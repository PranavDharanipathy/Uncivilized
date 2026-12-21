// The larger animals: what they are like, what they want, and how they move on the ground, in trees, in water and in the air.
#pragma once
#include "forest.h"
#include "game.h"

struct BeastKind {
  // speeds m/s; stamina: seconds of sprint; size: shoulder height m; night: 0 day, 1 night hunter; loud: footfall against a deer's
  const char* name; double mass, size, walk, stalk, run, stamina, climb, swim, sight, night; double loud;
  Hurt weapon; double bite; enum Way { Cat, Grazer, Raptor, Scavenger, Lurker, Shark } way;
};
extern const BeastKind KINDS[];
struct BeastBody;                                                  // how it looks (beastbody.cpp)
struct Creature {
  Beast kind; V p, v, target, home; Mood state = Mood::Roam; double t = 0, cool = 0, ph = 0, yaw = 0, pitch = 0, bank = 0, aware = 0, wind = 1, ang = 0, voice = 0, stride = 0,
    health = 100, dead = 0; int foot = 0;
  Vitals vit; Seg* on = nullptr; double at = 0, side = 0; bool airborne = false, swimming = false; int prey = -1; BeastBody* body = nullptr; int id = 0; V lastSeen; V perch;
  const BeastKind& K_() const { return KINDS[(int)kind]; } bool alive() const { return health > 0; }
};
extern std::vector<Creature> PRED; const char* beastName(Beast b);
void makeBeasts(); void clearBeasts(); void updateBeasts(double dt); Creature* addBeast(Beast k, const V& at);
void harmBeast(Creature& c, Part p, Hurt kind, double force);
double threatNear(const V& p, double r);                           // 0 none, 1 a hunter close and interested
// ---- looks
void buildBeastBodies(); BeastBody* newBody(Beast k); void freeBody(BeastBody* b); void poseBeast(Creature& c, double dt);
// ---- what is left on the ground
// kind: 0 cat, 1 hoof, 2 monkey
void markBlood(const V& at, double ml); void markPrint(const V& at, double yaw, double size, int kind); void updateMarks(double dt); void initMarks(); int printCount();
