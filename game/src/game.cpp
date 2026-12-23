// Survival rules, tutorials, missions, menu actions and settings.
#include "game.h"
#include "audio.h"
#include "beasts.h"
#include "heat.h"
#include "land.h"
Vitals BODY; Survival SV; Game game; std::string screenName = "loading"; bool quitRequested = false, displayChanged = false;
  double toastT = 0, flashDmg = 0, sleepFade = 0, camUnder = 0; std::string toastA, toastB; static std::string prevScreen = "title";
static std::vector<std::pair<double, std::function<void()>>> timers; static void after(double s, std::function<void()> f) { timers.push_back({s, std::move(f)}); }
void runTimers(double dt) { std::vector<std::function<void()>> due; for (size_t i = 0; i < timers.size();) { if ((timers[i].first -= dt) <= 0) { due.push_back(timers[i].second);
  timers.erase(timers.begin() + i); } else i++; } for (auto& f : due) f(); if (toastT > 0) toastT -= dt; flashDmg = std::max(0.0, flashDmg - dt * 3); }
void toast(const std::string& a, const std::string& b) { toastA = a; toastB = b; toastT = 2.2; }
void toastMaybe(const std::string& a, const std::string& b) { static std::string last; static double lt = -99; if (a == last && gameTime - lt < 4 && gameTime >= lt) return;
  last = a; lt = gameTime; toast(a, b); }
std::string key_(const char* a) {
  static const std::map<std::string, std::pair<const char*, const char*>> G_ = {{"move", {"WASD", "L-stick"}}, {"look", {"Mouse", "R-stick"}}, {"grabL", {"Q", "LB"}}, {"grabR",
    {"E", "RB"}}, {"footL", {"Z", "LT"}}, {"footR", {"C", "RT"}}, {"all", {"F", "X"}}, {"leap", {"Space", "A"}}, {"drop", {"X", "B"}}, {"sprint", {"Shift", "L3"}}, {"use", {"R",
    "Y"}}, {"throw", {"T", "D-pad ↓"}}, {"crouch", {"Ctrl", "D-pad ↑"}}};
  auto& p = G_.at(a); return lastDev == Dev::Pad ? std::string("[(") + p.second + ")]" : std::string("[[") + p.first + "]]";
}
CamPose camPose() { Euler e; e.fromQ(camQ); V u = V{0, 1, 0}.applyQuaternion(camQ); return {fmod(fmod(-e.y / D2R, 360) + 360, 360), e.x / D2R, -e.z / D2R, u.y, e.z, e.x}; }

// ================================================================= survival
void feed(double f, double w) { SV.food = clamp(SV.food + f, 0, 100); SV.water = clamp(SV.water + w, 0, 100); SV.eaten++; }
void drink(double w) { SV.water = clamp(SV.water + w, 0, 100); SV.drunk++; }
static void die(const std::string& cause) {
  if (!SV.alive) return; SV.alive = false; SV.health = 0; game.state = "dead"; ev("death", cause, "", SV.day); AU.fail();
    double days = SV.day - 1 + clamp(fmod(TOD.h - 6 + 24, 24) / 24, 0, 1); if (days > survBest) { survBest = floor(days * 100 + 0.5) / 100; saveProgress(); }
  static const char* T[] = {"Taken by the jungle", "The island wins", "Rest in peace, monkey"}; game.deadTitle = T[(int)(rnd() * 3)]; game.deadWhy = "Killed by " + cause + ".";
    game.deadDays = days; after(1.5, [] { if (game.state == "dead" && screenName == "game") showScreen("dead"); });
}
void hurt(double amt, const std::string& cause) { ev("hurt", cause, "", amt); if (!SV.on) { flashDmg = 0.6; return; } SV.health -= amt; SV.regenCd = 8; AU.hurt();
  rumble(1, 0.6, 250); flashDmg = clamp(amt / 40, 0.3, 0.9); if (SV.health <= 0) die(cause); }
// A wound takes health at once, weakens the part it is in, bleeds, and may fester.
void wound(Hurt kind, double force, Part part, const std::string& cause) {
  if (!SV.on) { hurt(force * 30, cause); return; } const bool had = BODY.lost[(int)part]; const double amt = giveWound(BODY, part, kind, force);
    ev("wound", partName(part), hurtName(kind), force); hurt(amt, cause); P.knock = std::min(1.0, P.knock + force);
  if (!had && BODY.lost[(int)part]) { ev("limb_lost", partName(part)); toast(std::string("You lost your ") + partName(part), "It will not grow back");
    P.grips[(int)part - 2].reset(); } else if (BODY.use[(int)part] < 0.45) toastMaybe(std::string("Your ") + partName(part) + " is badly hurt", "Rest, eat and drink to mend");
}
void treat(int fo) {   // each plant works on what it is known to work on
  if (FAULT == Fault::NoHeal) return; Illness& s = BODY.ill; const char* did = "It did nothing for you"; auto ease = [&](double& v, const char* what) { if (v > 0.01) {
    v = std::max(0.0, v - 0.55); did = what; } };
  switch ((Fo)fo) {
    case Fo::Bitterleaf: ease(s.parasites, "Your stomach settles"); break; case Fo::Cinchona: ease(s.malaria, "The fever breaks"); break;
    case Fo::Yarrow: if (BODY.bleeding() > 0) { BODY.clotting = 1; for (auto& w : BODY.wounds) w.bleed *= 0.3; did = "The bleeding slows"; } break;
    case Fo::Aloe: for (int i = 0; i < (int)Part::N; i++) if (!BODY.lost[i] && BODY.use[i] < 1) { BODY.use[i] = std::min(1.0, BODY.use[i] + 0.22); did = "Your wounds feel cooler";
      } for (auto& w : BODY.wounds) w.dirt *= 0.3; break;
    case Fo::Turmeric: if (s.infection > 0.01) { for (auto& w : BODY.wounds) w.septic = false, w.dirt = 0; ease(s.infection, "The infection eases"); } break; default: return;
  }
  ev("treat", foodName(fo), did); toastMaybe(did, foodName(fo));
}
std::string ailment() {
  const Illness& s = BODY.ill; if (BODY.bleeding() > 0.4) return "Bleeding — yarrow slows it"; if (s.infection > 0.12) return "Infected wound — turmeric";
    if (s.malaria > 0.12) return "Fever — cinchona bark"; if (s.parasites > 0.12) return "Sick stomach — bitterleaf"; if (s.chill > 0.25) return "Freezing — get dry, find shelter";
  for (int i = 2; i < (int)Part::N; i++) if (!BODY.lost[i] && BODY.use[i] < 0.6) return std::string("Hurt ") + partName((Part)i) + " — aloe helps"; return "";
}
static void updateBody_(double dt) {   // the player's body: what wounds and sickness take away, and what they leave behind
  const double fed = SV.food > 30 && SV.water > 30 ? 1 : SV.food > 8 && SV.water > 8 ? 0.4 : 0, ml = updateVitals(BODY, dt, fed); static double drip = 0; Water w; waterAt(P.x, w);
  if (ml > 0) { if (w.y > P.x.y - 0.25) bleedInto({P.x.x, std::min(P.x.y, w.y - 0.1), P.x.z}, ml); else if ((drip += ml) > 1.6) { markBlood(P.x, drip);
    emitP(P.x, 2, 0.3, 0x6a0c0a, 0.4); drip = 0; } }
  // wet fur does not keep the cold out
  Illness& s = BODY.ill; const double cold = smooth(7, -8, WX.temp) * (caveShade(P.x) > 0.3 ? 0.4 : 1) * (0.45 + 1.4 * P.wet);
    s.chill = clamp(s.chill + dt * (cold * 0.011 - 0.006), 0, 1);
  // the body's own warmth: what it burns against what the air or the water takes. Below 35 degrees a body is in danger, and long before that it is slow
  double under = 0; for (auto& cl : COLL) under += cl.sub * cl.vol;
    const double work = P.mode == Mode::Swim ? 0.5 : INP.sprint && P.mode == Mode::Ground ? 0.8 : P.mode == Mode::Climb ? 0.4 : 0.1;
  P.core = clamp(P.core + dt * coreChange(P.core, P.skinAir, windAt(P.x).length(), P.skinWater, under, P.wet, work * hypot(INP.lx, INP.ly)), 20, 42);
  s.chill = clamp(s.chill + dt * smooth(35.5, 32, P.core) * 0.03, 0, 1);
  // mosquitoes
  const Clime c = climeAt(P.x.x, P.x.z); if (TOD.night > 0.6 && c.mean > 21 && s.malaria <= 0.02 && rnd() < dt * 0.00045 * (P.x.y - H(P.x.x, P.x.z) < 6 ? 1 : 0.25)) {
    s.malaria = 0.05; ev("sick", "malaria"); }
  const double ill = std::max(0.0, s.infection - 0.3) * 1.1 + std::max(0.0, s.malaria - 0.35) * 0.9 + std::max(0.0, s.parasites - 0.4) * 0.5 + std::max(0.0, s.chill - 0.5) * 1.6,
    thin = smooth(0.7, 0.45, BODY.blood) * 3; SV.health -= dt * (ill + thin);
  if (SV.health <= 0) die(thin > ill ? "blood loss" : s.chill > 0.6 ? "the cold" : s.infection >= s.malaria ? "an infected wound" : "fever"); P.legs = BODY.legs(false);
    P.effort = 1 + clamp((36 - P.core) * 0.4, 0, 1.5) + 1.2 * s.worst() + (1 - BODY.blood) * 2; for (int i = 0; i < 4; i++) { P.arm[i] = BODY.use[i + 2];
      P.lost[i] = BODY.lost[i + 2]; }
}
void updateSurvival(double dt) {
  if (!SV.on) { P.impact = 0; return; }
  if (!SV.on || !SV.alive || FAULT == Fault::NoDrain) return; const double act = P.mode == Mode::Swim ? 1.6 : INP.sprint && hypot(INP.lx,
    INP.ly) > 0.3 ? 1.5 : P.mode == Mode::Climb ? 1.3 : 1, ds = 20.0 / S.dayLen; const bool open = canopyAbove(P.x, 20) < 0.3;
  SV.food -= dt * 100 / (9 * 60) * act * ds; SV.water -= dt * 100 / (6.5 * 60) * act * (TOD.sunI > 1.5 && open ? 1.3 : 1) * ds;
  if (SV.food <= 0) { SV.food = 0; SV.health -= dt * 1.2; if (SV.health <= 0) die("starvation"); } if (SV.water <= 0) { SV.water = 0; SV.health -= dt * 1.8;
    if (SV.health <= 0) die("thirst"); } if (P.oxy <= 0) { SV.health -= dt * 11; if (SV.health <= 0) die("drowning"); }
  updateBody_(dt); SV.regenCd -= dt; if (SV.alive && SV.regenCd <= 0 && SV.food > 40 && SV.water > 40 && SV.health < 100) SV.health = std::min(100.0, SV.health + dt * 0.7);
  if (P.impact > 9.5) {   // the limbs take a fall first; a worse one reaches the body
    if (FAULT != Fault::NoFallHarm) { const double f = fallHarm(P.impact, MASS); wound(Hurt::Fall, f * 0.7, rnd() < 0.5 ? Part::HindL : Part::HindR,
      P.lastImpactKind == K::Water ? "a belly flop" : "a fall"); if (P.impact > 12 && SV.alive) wound(Hurt::Fall, f * 0.6, Part::Torso, "a fall"); } P.impact = 0; }
  const bool night = TOD.h > 19 || TOD.h < 5;   // sleeping high in the trees at night skips to dawn
  if (INP.useHeld > 1.2 && !P.held[0] && !P.held[1] && SV.sleepT <= 0) {
    bool inTree = (P.mode == Mode::Swing || P.mode == Mode::Suspend || P.mode == Mode::Climb || P.onBranch) && P.x.y - H(P.x.x, P.x.z) > 4, danger = false;
      if (threatNear(P.x, 35) > 0.32) danger = true;
    if (!night) toastMaybe("Not tired yet", "Sleep at night, up in a tree"); else if (!inTree || danger) toastMaybe("Too dangerous to sleep here", "Climb high into a tree first");
      else { SV.sleepT = 2.2; ev("sleep_start"); }
  }
  if (SV.sleepT > 0) { SV.sleepT -= dt; if (SV.sleepT <= 1.1 && SV.sleepT + dt > 1.1) { double hrs = fmod(30 - TOD.h, 24); if (TOD.h > 12) YEAR.day += 1; TOD.h = 6.2;
    for (double& u : BODY.use) if (u > 0) u = std::min(1.0, u + 0.25); SV.food = std::max(0.0, SV.food - hrs * 2.2); SV.water = std::max(0.0, SV.water - hrs * 2.6);
    SV.health = std::min(100.0, SV.health + 25); P.stam = 1; SV.day++; ev("sleep", "", "", hrs); toast("Day " + std::to_string(SV.day), "You slept safely until dawn"); } }
  sleepFade += ((SV.sleepT > 1.1 ? 1 : 0) - sleepFade) * std::min(1.0, dt * 4);
}
void advanceTime(double dt) { double prev = TOD.h; if (game.fixedH) { TOD.h = *game.fixedH; return; } TOD.h = fmod(TOD.h + dt * 24 / (S.dayLen * 60), 24);
  if (TOD.h < prev) YEAR.day += 1; if (SV.on && prev < 6 && TOD.h >= 6) { SV.day++; ev("dawn"); toast("Day " + std::to_string(SV.day), "You survived the night"); } }

// ================================================================= tutorials & missions
static double distXZ(const V& a, const V& b) { return hypot(a.x - b.x, a.z - b.z); }
static bool gripOn(Seg* s, double minT = -1) { for (int i = 0; i < 2; i++) if (P.grips[i] && P.grips[i]->seg == s && P.grips[i]->t >= minT) return true; return false; }
static bool since(const char* type, double t0, const char* what = nullptr) { for (auto& e : EVENTS) if (e.t >= t0 && e.type == type && (!what || e.what == what)) return true;
  return false; }
static bool anyGrip(const std::function<bool(Grip&)>& f) { for (auto& g : P.grips) if (g && f(*g)) return true; return false; }
static Item* findIt(const std::function<bool(Item*)>& f) { for (auto* i : ITEMS) if (f(i)) return i; return nullptr; }
struct Step { const char* o; std::function<std::string()> tip; std::function<std::optional<V>()> pos; std::function<bool(TutState&)> check; };
  static std::vector<Step> TRAINING, SKILLS; std::map<std::string, Mission> MISSIONS; const std::vector<std::string> ORDER = {"climb", "bananas", "canopy", "vines"};
static std::vector<float> rec, ghostRun; static double recT = 0;
void initGame() {
  const auto k = key_; static V T1front{0, 0, -6 + 0.45 + 0.75}; T1front.y = H(T1front.x, T1front.z) + 0.2; auto at = [](V p) { return [p]() -> std::optional<V> { return p; }; };
    auto none = []() -> std::optional<V> { return {}; };
  TRAINING = {
    {"Look around", [k] { return "Use " + k("look") + " to look around — your head pose updates live in the top-right."; }, none, [](TutState& c) { return c.yawAcc > 2.2; }},
    {"Walk to the tree", [k] { return k("move") + " to knuckle-walk. Hold " + k("sprint") + " to gallop."; }, at(T1front), [](TutState&) { return distXZ(P.x, T1front) < 1.25; }},
    {"Grab the trunk with both hands", [k] { return "Look at the trunk and hold " + k("grabL") + " + " + k("grabR") + " (or " + k("all") + ").";
      }, at(TR.T1.at(1.2)), [](TutState&) { auto &a = P.grips[0], &b = P.grips[1]; return a && b && a->seg && b->seg && a->seg->kind == K::Trunk && b->seg->kind == K::Trunk; }},
    {"Climb up to the branch", [k] { return "Keep holding and push " + k("move") + " — you climb toward where you look. " + k("move") + " sideways circles the trunk.";
      }, at(TR.T1.at(4.6)), [](TutState&) { return P.mode == Mode::Climb && P.x.y > TR.T1.base.y + 4.4; }},
    {"Grab the branch", [] { return std::string("Let go with one hand, look at the branch and grab it."); }, at(TR.B1->a.clone().lerp(TR.B1->b, 0.3)), [](TutState&) {
      return gripOn(TR.B1); }},
    {"Let go of the trunk", [] { return std::string("Release everything that's still on the trunk — hang from the branch."); }, none, [](TutState&) {
      return gripOn(TR.B1) && !anyGrip([](Grip& g) { return g.seg && g.seg->kind == K::Trunk; }) && (P.mode == Mode::Swing || P.mode == Mode::Suspend); }},
    {"Shimmy to the end", [k] { return "Look along the branch, hold " + k("sprint") + " and push " + k("move") + " — hand over hand."; }, at(TR.B1->b), [](TutState&) {
      return gripOn(TR.B1, 0.8); }},
    {"Build a swing", [k] { return "Hold " + k("move") + " toward where you look — your hips pump the swing higher. Back brakes it."; }, none, [](TutState& c) {
      if (P.mode == Mode::Swing) c.sw = std::max(c.sw, P.swingAmp / D2R); return c.sw > 30; }},
    {"Leap and catch the vine", [k] { return "Face the vine, press " + k("leap") + ", and hold a grab button to catch it mid-air.";
      }, at(TR.V1->a.clone().lerp(TR.V1->b, 0.55)), [](TutState&) { return anyGrip([](Grip& g) { return g.seg == TR.V1; }); }},
    {"Drop to the ground", [k] { return "Let go of everything (" + k("drop") + ") and land."; }, none, [](TutState&) { return P.mode == Mode::Ground && !nGrips() && !P.onBranch;
      }}};
  static PalmTree* pl = PALMS[0]; static BananaPlant* bp = BPLANTS[0]; auto nut = []() -> std::optional<V> { Item* n = findIt([](Item* i) {
    return i->palm == pl && i->state == Item::Tree; }); return n ? n->p : pl->top; }; auto what = [](const char* t, const char* w) { return [t, w](TutState& c) {
    return since(t, c.t0, w); }; };
  SKILLS = {
    {"Walk to the banana plant", [] { return std::string("Banana plants grow huge bunches — the bananas curve up toward the light."); }, at(bp->bunchTop), [](TutState&) {
      return distXZ(P.x, bp->base) < 1.7; }},
    {"Pick a banana", [k] { return "Look at the bunch and press " + k("grabR") + ". A hand that holds food can't grip."; }, at(bp->bunchBot), what("pick", "banana")},
    {"Eat it", [k] { return "Press " + k("use") + " to peel and eat. Green ones are bitter."; }, none, what("eat", "banana")},
    {"Throw the peel away", [k] { return "Press " + k("throw") + " — or " + k("grabR") + " to just drop it."; }, none, [](TutState& c) {
      return since("throw", c.t0, "peel") || since("drop", c.t0, "peel"); }},
    {"Step on the peel", [] { return std::string("Walk over it fast. Careful…"); }, []() -> std::optional<V> { Item* n = findIt([](Item* i) {
      return i->type == IT::Peel && i->state == Item::Free; }); return n ? std::optional<V>(n->p) : std::nullopt; }, what("slip", nullptr)},
    {"Climb the coconut palm", [k] { return "Grab the trunk with everything (" + k("all") + ") and climb toward the crown."; }, at(pl->top), [](TutState&) {
      return anyGrip([](Grip& g) { return g.seg && g.seg->kind == K::Palm; }) && P.x.y > pl->top.y - 2.2; }},
    {"Pick a coconut", [] { return std::string("Look at a coconut and press a hand button. That hand is now full."); }, nut, what("pick", "coconut")},
    {"Drop it from up there", [] { return std::string("Press the hand holding it. From this high it will split open."); }, none, what("coconut_break", nullptr)},
    {"Eat the coconut meat", [k] { return "Get down, pick up the broken coconut and press " + k("use") + "."; }, []() -> std::optional<V> { Item* n = findIt([](Item* i) {
      return i->type == IT::Coconut && i->nut == Nut::Broken && i->state == Item::Free; }); return n ? std::optional<V>(n->p) : std::nullopt; }, what("eat", "coconut")},
    {"Bring a coconut down whole", [] { return std::string("Drop the empty shell, climb back up, take another — and carry it down (or drop it from low)."); }, nut, [](TutState&) {
      for (auto* h : P.held) if (h && h->type == IT::Coconut && h->nut == Nut::Intact && P.mode == Mode::Ground) return true; return false; }},
    {"Smash it on the rock", [k] { return "Stand by the boulder and press " + k("use") + " a few times."; }, at(BOULDERS[0].c), what("coconut_crack", nullptr)},
    {"Drink the coconut water", [k] { return "Press " + k("use") + " again."; }, none, what("drink", "coconut")},
    {"Hang upside down", [k] { return "Jump and grab the bar with both hands, hold " + k("footL") + "+" + k("footR") + " to swing your legs up, then let go with your hands.";
      }, at(JS.bar->c()), [](TutState& c) { bool fo = (P.grips[2] || P.grips[3]) && !P.grips[0] && !P.grips[1];
      c.inv = fo && V{0, 1, 0}.applyQuaternion(P.q).y < -0.5 && camPose().upY < 0 ? c.inv + c.dt : 0; return c.inv > 0.5; }},
    {"Swim across the pond", [] { return std::string("Walk into the water and paddle. You float — keep your head up."); }, at({POND.x + 5, POND_Y, POND.z}), [](TutState& c) {
      if (P.mode == Mode::Swim) c.swam = true; return c.swam && distXZ(P.x, {POND.x + 5, 0, POND.z}) < 1.8; }},
    {"Dive to the bottom", [] { return std::string("Look down and swim. Watch your breath."); }, at({POND.x, POND_Y - 2, POND.z}), [](TutState&) { return P.headDepth > 1.25; }},
    {"Climb out", [] { return std::string("Swim to the bank and walk out."); }, none, [](TutState&) { return P.mode == Mode::Ground && !P.inWater; }}};
  auto grove = [] { spawn({0, H(0, 2) + 0.4, 2}, 0, 0.05); };
  MISSIONS["training"] = {"Training", "Training", "Learn to walk, grab, climb, swing and leap — one move at a time.", {"Follow the yellow marker and the instructions top-left.",
    "Limb chips at the bottom glow green when that limb can grab."}, 0, 0, 0, 9.5, grove};
  MISSIONS["skills"] = {"Jungle Skills", "Training", "Bananas, peels, coconuts, hanging upside down, swimming and diving.",
    {"Food fills a hand — that hand can't grip until you eat, throw or drop it.", "Coconuts break if they fall far; whole ones crack on rock."}, 0, 0, 0, 10, [] {
    spawn(JS.spawn, atan2(-(bp->base.x - JS.spawn.x), -(bp->base.z - JS.spawn.z)), 0.05); }};
  MISSIONS["climb"] = {"First Climb", "Mission 1", "Climb the giant fig to the red flag at the very top.", {"Grab the trunk with every limb and push forward while looking up.",
    "Gallop to the tree to save time."}, 45, 75, 0, 8, [] { spawn({-15, H(-15, -6) + 0.4, -6}, 0, 0.1); }};
  MISSIONS["bananas"] = {"Golden Bananas", "Mission 2", "Collect all 12 golden bananas around the grove before time runs out.",
    {"Some hang under branches, some sit up the trunks, one is on a vine.", "Glowing beams mark every one."}, 120, 170, 240, 10.5, grove};
  MISSIONS["canopy"] = {"Canopy Crossing", "Mission 3", "Cross six trees through the canopy. Touch the ground and you start over.",
    {"Shimmy to the end of a branch, swing, then grab the next one.", "Big gaps: leap and hold a grab button to catch.", "Fly through the gold rings for style."}, 60, 110, 0,
    16.5, [] { Seg* b = CR.bars[0]; V p = b->a.clone().lerp(b->b, 0.6); spawn({p.x, p.y - 0.95, p.z}, -PI / 2, 0.25, {{0, b, 0.56}, {1, b, 0.64}}); }};
  MISSIONS["vines"] = {"Vine Swing", "Mission 4", "Leap from vine to vine across the pond. Fall in and you start over.",
    {"Face the next vine, leap, and keep a grab button held to catch it.", "The gaps get wider as you go."}, 22, 40, 0, 17.6, [] { Seg* v = VS.vines[0];
    V p = v->a.clone().lerp(v->b, 0.5); spawn({p.x - 0.42, p.y, p.z}, -PI / 2, 0.1, {{0, v, 0.55}, {1, v, 0.62}}); }};
  MISSIONS["survival"] = {"Survival", "Survival", "Find food and fresh water, stay out of reach of predators, sleep high in the trees. How many days can you last?",
    {"Health, food, water and stamina are bottom-left. Stamina is your grip — when it runs out, you fall.",
    "Fresh water: rivers, the lake, the pond, coconuts. Sea water makes you thirstier.",
    "Cats climb, but slip on wet wood and weigh more than thin branches bear. Sit still in a bush to hide. Eagles and hawks need open sky.",
    "Wounds bleed and cripple. Wild plants help: yarrow, aloe, turmeric, bitterleaf, cinchona. Sharks smell blood.",
      "Sleep at night: hold Use while high up in a tree. Throwing things scares predators off."}, 0, 0, 0, 7,
    [] { auto* B = BPLANTS[1 + (size_t)(rnd() * (BPLANTS.size() - 1))]; double a = rnd() * TAU, x = B->x + cos(a) * 2.5, z = B->z + sin(a) * 2.5;
      spawn({x, H(x, z) + 0.45, z}, atan2(-(B->x - x), -(B->z - z)), 0); }};
  MISSIONS["free"] = {"Free Roam", "Sandbox", "The island, and over the western sandbar the mainland: forests, savanna, caves, mountains and snow.", {}, 0, 0, 0, 9, grove};
}
static bool isCourse(const std::string& id) { return std::find(ORDER.begin(), ORDER.end(), id) != ORDER.end(); }
void startMission(std::string id) {
  Mission& M = MISSIONS.at(id); timers.clear(); std::string brief = game.briefId; game = Game{}; game.briefId = brief; game.mode = game.lastMission = id;
    if (id == "training" || id == "skills") { game.tut = TutState{}; game.tut->t0 = gameTime; }
  rec.clear(); recT = 0; ghostRun.clear(); if (S.ghost && isCourse(id)) ghostRun = loadGhost(id); ghostNode->visible = false; for (auto& g : GOLD) { g.got = false;
    g.g->visible = id == "bananas"; } for (size_t i = 0; i < ringNodes.size(); i++) { ringNodes[i]->visible = id == "canopy"; ringColor((int)i, 0x8a5a00); }
    finishFlag->visible = id == "canopy";
  if (id == "survival") game.fixedH.reset(); else if (id == "free") { if (S.freeTime == "cycle") game.fixedH.reset();
    else game.fixedH = S.freeTime == "day" ? 11 : S.freeTime == "sunset" ? 17.7 : 23; } else game.fixedH = M.h;
  TOD.h = id == "survival" ? 7 : game.fixedH ? *game.fixedH : 9; SV = Survival{}; BODY = Vitals{}; P.legs = P.effort = 1; P.core = 38; P.hidden = 0;
    P.crouched = false; P.low = P.twist = P.lean = 0; P.eyeNearMin = 9; P.turnT = 0; P.unwind = false; for (int i = 0; i < 4; i++) { P.arm[i] = 1;
    P.lost[i] = false; } SV.on = id == "survival"; YEAR = Calendar{}; resetWeather(240 + rnd() * 300); WX.active = SV.on || (id == "free" && S.freeTime == "cycle");
    P.stamInf = !SV.on; P.stam = 1; sleepFade = flashDmg = 0; for (auto& h : P.held) if (h) { removeItem(h); h = nullptr; } P.handLock[0] = P.handLock[1] = false;
  clearBeasts(); M.spawn(); if (SV.on) makeBeasts(); game.state = "play"; ev("mission_start", id); clearKeys(); showScreen("game");
    if (!game.tut) toast(M.name, SV.on ? "Day 1 — find food and water" : M.desc);
}
static void completeMission() {
  if (game.state != "play") return; game.state = "done"; Mission& M = MISSIONS.at(game.mode); const double t = game.time; int st = 3;
    if (M.s3) st = t <= M.s3 ? 3 : t <= M.s2 ? 2 : 1; if (game.mode == "canopy" && game.ringsHit < 5) st = std::max(1, st - 1);
  if (isCourse(game.mode)) { auto it = BEST.find(game.mode); bool has = it != BEST.end(); if (!has || t < it->second.time) saveGhost(game.mode, rec);
    if (!has || st > it->second.stars || (st == it->second.stars && t < it->second.time)) { BEST[game.mode] = {st, floor(t * 100 + 0.5) / 100}; saveProgress(); } }
  ev("mission_complete", game.mode, "", t); AU.win(); game.resStars = st; game.resTime = t; toast(game.tut ? "Training complete!" : "Mission complete!"); after(1.2, [] {
    if (game.state == "done" && screenName == "game") showScreen("result"); });
}
static void failMission(const std::string& why) { if (game.state != "play") return; game.state = "fail"; ev("mission_fail", game.mode, why); AU.fail();
  static const char* T[] = {"Oops!", "So close!", "Splat."}; game.failTitle = T[(int)(rnd() * 3)]; game.failWhy = why; after(0.9, [] {
  if (game.state == "fail" && screenName == "game") showScreen("fail"); }); }
static std::string fmtT(double t) { char b[32]; snprintf(b, sizeof b, "%d:%02d", (int)(t / 60), (int)fmod(t, 60)); return b; }
static std::string num1(double v, int d = 1) { char b[32]; snprintf(b, sizeof b, "%.*f", d, v); return b; }
DriveAudit DRIVE;
void updateMission(double dt) {
  if (game.state != "play") return; game.time += dt; if (FAULT == Fault::FreeWin && game.time > 1) { completeMission(); return; } const std::string& id = game.mode;
    game.objPos.reset(); std::string prog, obj; double frac = 0; const std::string clock = "⏱ **" + fmtT(game.time) + "**";
  recT += dt; if (recT >= 0.1 && rec.size() < 12000) { recT -= 0.1; rec.insert(rec.end(), {(float)P.x.x, (float)P.x.y, (float)P.x.z}); }
  if (!ghostRun.empty()) { double f = game.time / 0.1; size_t i = (size_t)f * 3; if (i + 5 < ghostRun.size()) { double k = f - floor(f);
    ghostNode->at(lerp(ghostRun[i], ghostRun[i + 3], k), lerp(ghostRun[i + 1], ghostRun[i + 4], k), lerp(ghostRun[i + 2], ghostRun[i + 5], k)); ghostNode->visible = true; }
    else ghostNode->visible = false; }
  for (auto& b : GOLD) { if (!b.g->visible || b.got) continue; bool hit = P.x.distanceTo(b.p) < 0.9; for (auto& l : LIMBS) if (l.vis.distanceTo(b.p) < 0.4) hit = true; if (hit) {
    b.got = true; b.g->visible = false; AU.banana(); ev("banana"); toast("🍌"); } }
  if (game.tut) {
    auto& list = id == "training" ? TRAINING : SKILLS; auto& c = *game.tut; c.dt = dt; if (list[c.i].check(c)) { ev("step_complete", list[c.i].o, "", c.i); AU.sel();
      c.t0 = gameTime; if (++c.i >= (int)list.size()) { completeMission(); return; } toast(std::string("✓ ") + list[c.i - 1].o); }
    auto& s = list[c.i]; game.tip = s.tip(); game.objPos = s.pos(); obj = s.o; prog = "Step **" + std::to_string(c.i + 1) + "** / " + std::to_string(list.size());
      frac = (double)c.i / list.size();
  } else if (id == "climb") {
    obj = "Reach the flag at the top"; double hh = std::max(0.0, P.x.y - BIG.base.y); prog = "Height **" + num1(hh) + "** / " + num1(BIG.h, 0) + " m\t" + clock;
      frac = clamp((P.x.y - BIG.base.y) / BIG.h, 0, 1); game.objPos = P.x.distanceTo(BIG.base) > 6 && P.mode != Mode::Climb ? BIG.at(1.2) : flagNode->pos;
      if (flagNode->pos.distanceTo(P.x) < 2.4) completeMission();
  } else if (id == "bananas") {
    int got = 0; for (auto& b : GOLD) got += b.got; double left = MISSIONS["bananas"].limit - game.time; obj = "Collect every golden banana";
      prog = "🍌 **" + std::to_string(got) + "** / " + std::to_string(GOLD.size()) + "\t⏱ **" + fmtT(std::max(0.0, left)) + "**"; frac = (double)got / GOLD.size();
      double bd = 1e9; for (auto& b : GOLD) if (!b.got) { double d = b.p.distanceTo(P.x); if (d < bd) { bd = d; game.objPos = b.p; } }
    if (got == (int)GOLD.size()) completeMission(); else if (left <= 0) failMission("Time ran out with " + std::to_string(GOLD.size() - got) + " bananas left.");
  } else if (id == "canopy") {
    obj = "Cross the canopy — don't touch the ground"; while (game.ringIdx < (int)CR.rings.size() && P.x.x > CR.rings[game.ringIdx].x) { V& r = CR.rings[game.ringIdx];
      if (hypot(P.x.y - r.y, P.x.z - r.z) < 1.9) { game.ringsHit++; ringColor(game.ringIdx, 0x2a8a10); AU.ring(); ev("ring", "", "", game.ringIdx); }
      else ringColor(game.ringIdx, 0x222222); game.ringIdx++; }
    prog = "Rings **" + std::to_string(game.ringsHit) + "** / " + std::to_string(CR.rings.size()) + "\t" + clock; frac = clamp((P.x.x - 18) / (CR.finish->b.x - 18), 0, 1);
      game.objPos = game.ringIdx < (int)CR.rings.size() ? CR.rings[game.ringIdx] : CR.finish->b;
    if (anyGrip([](Grip& g) { return g.seg == CR.finish && g.t > 0.8; })) completeMission();
      else if ((P.mode == Mode::Ground && !P.onBranch) || P.mode == Mode::Swim) failMission("You touched the ground. Monkeys stay up top!");
  } else if (id == "vines") {
    obj = "Swing across the pond"; const int nv = (int)VS.vines.size(); for (auto& g : P.grips) if (g && g->seg) for (int k = game.vIdx + 1; k < nv;
      k++) if (VS.vines[k] == g->seg) { game.vIdx = k; AU.ring(); ev("vine", "", "", k); }
      prog = "Vine **" + std::to_string(game.vIdx + 1) + "** / " + std::to_string(nv) + "\t" + clock; frac = (double)game.vIdx / (nv - 1);
    Seg* n = VS.vines[std::min(game.vIdx + 1, nv - 1)]; game.objPos = n->a.clone().lerp(n->b, 0.55); if (anyGrip([](Grip& g) { return g.seg == VS.finish; })) completeMission();
      else if (P.mode == Mode::Swim || (P.mode == Mode::Ground && !P.onBranch)) failMission(P.inWater ? "Splash! Into the pond you go." : "You hit the ground.");
  } else if (id == "survival") { obj = SV.food < 25 ? "Find food" : SV.water < 25 ? "Find fresh water" : TOD.h > 18.5 || TOD.h < 5 ? "Find a safe high branch to sleep"
    : "Survive"; prog = "Day **" + std::to_string(SV.day) + "**\t🕒 **" + hhmm(TOD.h) + "**\tBest **" + num1(survBest) + "** d"; frac = TOD.h / 24; }
  else { obj = "Explore"; prog = "🕒 **" + hhmm(TOD.h) + "**"; frac = TOD.h / 24; }
  if (id == "survival" || id == "free") { const Clime c = climeAt(P.x.x, P.x.z); game.place = std::string(bioName(c.main())) + " · " + seasonName(c) + " · " + num1(WX.temp,
    0) + "°C"; }
  game.obj = obj; game.prog = prog; game.frac = frac;
}

// ================================================================= screens, menu actions, settings
void showScreen(std::string n) { screenName = n; focusI = 0;
  bodyNode->visible = n == "game" || n == "pause" || n == "result" || n == "fail" || n == "dead" || ((n == "settings" || n == "howto") && prevScreen == "pause");
  uiScreenChanged(); AU.mute(false); ev("screen", n); }
void openPause() { if (screenName != "game") return; clearKeys(); if (game.state == "play") game.state = "paused"; prevScreen = "pause"; showScreen("pause"); }
void resumeGame() { if (game.state == "paused") game.state = "play"; clearKeys(); showScreen("game"); }
static void openBrief(std::string id, std::string from) { game.briefId = id; game.briefFrom = from; showScreen("brief"); }
static void toTitle() { timers.clear(); game.state = "menu"; game.mode.clear(); game.objPos.reset(); SV.on = false; sleepFade = flashDmg = 0; toastT = 0; clearBeasts();
  resetWeather(260); prevScreen = "title"; showScreen("title"); }
void goBack() { AU.ui(); if (screenName == "missions" || (screenName == "brief" && game.briefFrom == "title")) showScreen("title");
  else if (screenName == "brief") showScreen("missions"); else if (screenName == "settings" || screenName == "howto") { saveSettings(); showScreen(prevScreen); }
  else if (screenName == "pause") resumeGame(); else if (screenName == "result" || screenName == "fail" || screenName == "dead") toTitle(); }
void doAct(std::string a) {
  if (a.rfind("set:", 0) == 0) adjustSetting(a.substr(4), 1); else if (a.rfind("mission:", 0) == 0) openBrief(a.substr(8), "missions");
    else if (a == "training" || a == "skills" || a == "survival") openBrief(a, "title"); else if (a == "missions") showScreen("missions");
    else if (a == "free") startMission("free");
  else if (a == "settings" || a == "howto") { prevScreen = screenName; showScreen(a); } else if (a == "back") goBack(); else if (a == "start") startMission(game.briefId);
    else if (a == "resume") resumeGame(); else if (a == "restart") startMission(game.mode); else if (a == "retry") startMission(game.lastMission); else if (a == "quit") toTitle();
    else if (a == "exit") quitRequested = true;
  else if (a == "next") { const std::string l = game.lastMission; auto it = std::find(ORDER.begin(), ORDER.end(), l); if (l == "training") openBrief("skills", "title");
    else if (l == "skills") openBrief("climb", "title"); else if (it != ORDER.end() && it + 1 != ORDER.end()) openBrief(*(it + 1), "missions"); else showScreen("missions"); }
}
const std::vector<SetDef> SETDEFS = {{"sens", "Look sensitivity", 'n', 0.3, 2.5, 0.05, {}}, {"stab", "Head stabilisation", 'n', 0,
  0.98, 0.02, {}}, {"inv", "Invert look Y", 'b', 0, 0, 0, {}}, {"gripMode", "Grip buttons", 'o', 0, 0, 0, {"hold", "toggle"}},
  {"assist", "Grab assist", 'b', 0, 0, 0, {}}, {"help", "Grab target dots", 'b', 0, 0, 0, {}},
  {"readout", "Head-pose readout", 'o', 0, 0, 0, {"full", "compact", "off"}}, {"comfort", "Motion comfort mode", 'b', 0, 0, 0, {}}, {"ghost", "Ghost of best run", 'b', 0, 0, 0,
    {}}, {"haptics", "Rumble / vibration", 'b', 0, 0, 0, {}}, {"dayLen", "Day length (min)", 'o', 0, 0, 0, {"10", "20", "40"}}, {"freeTime", "Free roam time", 'o', 0, 0, 0,
    {"cycle", "day", "sunset", "night"}}, 
    {"quality", "Graphics", 'o', 0, 0, 0, {"photo", "ultra", "high", "low"}}, {"fullscreen", "Fullscreen", 'b', 0, 0, 0, {}}, {"vsync", "V-sync", 'b',
    0, 0, 0, {}}, {"vol", "Volume", 'n', 0, 1, 0.05, {}}};
static double* numRef(const std::string& k) { return k == "sens" ? &S.sens : k == "stab" ? &S.stab : &S.vol; }
static bool* boolRef(const std::string& k) { static const std::map<std::string, bool*> m = {{"inv", &S.inv}, {"assist", &S.assist}, {"help", &S.help},
  {"comfort", &S.comfort}, {"ghost", &S.ghost}, {"haptics", &S.haptics}, {"fullscreen", &S.fullscreen}, {"vsync", &S.vsync}}; return m.at(k); }
static std::string* strRef(const std::string& k) { return k == "gripMode" ? &S.gripMode : k == "readout" ? &S.readout : k == "freeTime" ? &S.freeTime : &S.quality; }
double settingNum(const std::string& k) { return *numRef(k); } int qualityIndex() { return S.quality == "photo" ? 3 : S.quality == "ultra" ? 2 : S.quality == "high" ? 1 : 0; }
std::string settingText(const SetDef& d) { std::string k = d.key; if (d.kind == 'b') return *boolRef(k) ? "On" : "Off"; if (d.kind == 'o') {
  std::string v = k == "dayLen" ? std::to_string(S.dayLen) : *strRef(k);
  if (k == "quality" && v == "photo") return "Photographic"; v[0] = (char)toupper(v[0]); return v; } double v = settingNum(k); char b[32];
  if (k == "sens") snprintf(b, 32, "%.2f×", v); else snprintf(b, 32, "%.0f%%", v * 100); return b; }
// Takes effect at once and is saved. A slider calls setSettingNum while it moves and applySetting when it is let go.
void applySetting(const std::string& k) {
  ev("setting", k);
  saveSettings();
  if (k == "quality") gfxQuality(qualityIndex());
  if (k == "fullscreen") displayChanged = true;
}
static const SetDef* setDef(const std::string& k) { for (auto& s : SETDEFS) if (k == s.key) return &s; return nullptr; }
void setSettingNum(const std::string& k, double v) {
  const SetDef* s = setDef(k); if (!s || s->kind != 'n') return;
  *numRef(k) = floor(clamp(s->a + floor((v - s->a) / s->step + 0.5) * s->step, s->a, s->b) * 1000 + 0.5) / 1000;
  if (k == "vol") AU.volume(S.vol);
}
void setSettingOpt(const std::string& k, int i) {
  const SetDef* s = setDef(k); if (!s) return;
  if (s->kind == 'b') *boolRef(k) = i != 0; else if (k == "dayLen") S.dayLen = atoi(s->opts[i].c_str()); else *strRef(k) = s->opts[i];
  applySetting(k);
}
int settingIndex(const SetDef& s) {
  const std::string k = s.key; if (s.kind == 'b') return *boolRef(k);
  return (int)(std::find(s.opts.begin(), s.opts.end(), k == "dayLen" ? std::to_string(S.dayLen) : *strRef(k)) - s.opts.begin());
}
void adjustSetting(const std::string& k, int d) {
  const SetDef* s = setDef(k); if (!s) return;
  if (s->kind == 'n') { setSettingNum(k, settingNum(k) + d * s->step); applySetting(k); return; }
  const int n = s->kind == 'b' ? 2 : (int)s->opts.size(); setSettingOpt(k, ((settingIndex(*s) + d) % n + n) % n);
}
void cycleReadout() { S.readout = S.readout == "full" ? "compact" : S.readout == "compact" ? "off" : "full"; saveSettings(); toast("Readout: " + S.readout); }

// ================================================================= telemetry for the automated tests
std::string snapshotJson(double fps) {
  std::string o = "{"; char b[256]; auto N = [&](const char* k, double v) { snprintf(b, sizeof b, "\"%s\":%.6g,", k, std::isfinite(v) ? v : 0); o += b; };
    auto T = [&](const char* k, const std::string& v) { o += std::string("\"") + k + "\":\"" + v + "\","; }; auto V3 = [&](const char* k, const V& v) {
    snprintf(b, sizeof b, "\"%s\":[%.5f,%.5f,%.5f],", k, v.x, v.y, v.z); o += b; }; auto Bl = [&](const char* k, bool v) {
    o += std::string("\"") + k + "\":" + (v ? "true," : "false,"); };
  CamPose c = camPose(); N("t", gameTime); T("screen", screenName); T("focus", focusI >= 0 && focusI < (int)menuItems.size() ? menuItems[focusI].id : ""); T("mode", game.mode);
    T("state", game.state); N("missionTime", game.time); T("objective", game.obj); N("step", game.tut ? game.tut->i : -1); if (game.objPos) V3("objPos", *game.objPos);
    V3("pos", camPos); V3("body", P.x); V3("vel", P.v); V3("camF", camF); N("yaw", c.yaw); N("pitch", c.pitch); N("roll", c.roll); N("upY", c.upY); N("fov", P.fov);
    T("move", modeName(P.mode)); Bl("onBranch", P.onBranch); Bl("onLeaves", P.onLeaves); N("hidden", P.hidden); Bl("crouched", P.crouched); N("low", P.low); V3("shore", barFrom);
      V3("mainland", landfall);
    Bl("inWater", P.inWater); N("headDepth", P.headDepth); N("stamina", P.stam); N("oxygen", P.oxy); N("vineStretch", P.vineStretch); Bl("canMount", mountTarget() != nullptr);
    N("swingAmp", P.swingAmp / D2R);
  o += "\"grips\":["; for (int i = 0; i < 4; i++) { auto& g = P.grips[i]; o += g ? std::string("\"") + (g->seg ? g->seg->label() : kname(g->kind)) + "\"" : "null";
    o += i < 3 ? "," : "],"; } o += "\"reach\":["; for (int i = 0; i < 4; i++) { o += P.cand[i] ? "true" : "false"; o += i < 3 ? "," : "],"; } o += "\"held\":["; for (int i = 0;
    i < 2; i++) { Item* h = P.held[i]; o += h ? std::string("\"") + itemName(h->type) + (h->type == IT::Coconut ? std::string(":") + nutName(h->nut) : "") + "\"" : "null";
    o += i ? "]," : ","; } snprintf(b, sizeof b, "\"gripT\":[%.4f,%.4f,%.4f,%.4f],", P.grips[0] ? P.grips[0]->t : 0, P.grips[1] ? P.grips[1]->t : 0,
    P.grips[2] ? P.grips[2]->t : 0, P.grips[3] ? P.grips[3]->t : 0); o += b; V3("pivot", P.pivot);
  o += "\"itemReach\":["; for (int i = 0; i < 2; i++) { auto& q = itemCand[i];
    o += q ? std::string("\"") + (q.finger ? "banana" : q.wild ? "wild" : q.bug ? "bug" : itemName(q.item->type)) + "\"" : "null"; o += i ? "]," : ","; } o += "\"goldLeft\":["; {
    bool f1 = true; for (auto& q : GOLD) if (q.g->visible && !q.got) { snprintf(b, sizeof b, "%s[%.3f,%.3f,%.3f]", f1 ? "" : ",", q.p.x, q.p.y, q.p.z); o += b; f1 = false; } }
    o += "],\"predators\":["; for (size_t i = 0; i < PRED.size(); i++) { snprintf(b, sizeof b, "%s\"%s:%.1f\"", i ? "," : "", beastName(PRED[i].kind), PRED[i].p.distanceTo(P.x));
    o += b; } o += "],";
  N("rings", game.ringsHit); N("vine", game.vIdx); int gold = 0; for (auto& g : GOLD) gold += g.got; N("gold", gold); N("time", TOD.h); N("sunElev", TOD.elev);
    N("exposure", TOD.exposure); N("day", SV.day); N("health", SV.health); N("food", SV.food); N("water", SV.water); Bl("alive", SV.alive); N("teleports", AUDIT.teleports);
    N("maxCorr", AUDIT.maxCorr); N("eyePenMax", P.eyePenMax); N("steps", AUDIT.steps); N("spinPeak", P.spinPeak / D2R); N("fps", fps); T("gpu", gfxAdapter);
    Bl("audio", AU.running());
  o += uiJson(); T("fault", faultName()); N("frames", DRIVE.frames); N("keyEvents", DRIVE.keys); N("mouseEvents", DRIVE.mouse); N("blocked", DRIVE.blocked);
    Bl("playerOnly", DRIVE.playerOnly); if (DRIVE.tree) V3("tree", *DRIVE.tree);
  o += "\"lab\":["; { bool f1 = true; for (auto& l : DRIVE.lab) { o += std::string(f1 ? "\"" : ",\"") + l + "\""; f1 = false; } } o += "],";
  { const BananaPlant* best = nullptr; double bd = 40; for (auto* q : BPLANTS) { double d = hypot(q->x - P.x.x, q->z - P.x.z); if (d < bd) { bd = d; best = q; } }
    if (best) V3("nearFood", best->bunchBot); }
  { const Bug* b = nullptr; double bd = 6; for (auto& q : BUGS) if (q.alive) { const double d = q.p.distanceTo(P.x); if (d < bd) { bd = d; b = &q; } } if (b) V3("nearBug", b->p);
    const Bush* u = nullptr; bd = 60; for (auto& q : BUSHES) { const double d = q.p.distanceTo(P.x); if (q.r > 0.8 && q.kind < 2 && d < bd) { bd = d; u = &q; } }
    if (u) V3("nearBush", u->p); }
  o += "\"sounds\":{"; bool first = true; for (auto& [k, v] : AU.counts) { snprintf(b, sizeof b, "%s\"%s\":%d", first ? "" : ",", k.c_str(), v); o += b; first = false; }
    o += "},\"events\":["; first = true; for (auto& e : EVENTS) { snprintf(b, sizeof b, "%s{\"type\":\"%s\",\"t\":%.3f,\"n\":%.4g,\"what\":\"", first ? "" : ",", e.type.c_str(),
    e.t, e.n); o += b + e.what + "\",\"kind\":\"" + e.kind + "\"}"; first = false; } return o + "]}";
}
