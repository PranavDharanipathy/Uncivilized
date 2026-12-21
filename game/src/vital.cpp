#include "vital.h"

const char* partName(Part p) { static const char* n[] = {"head", "body", "left arm", "right arm", "left leg", "right leg"}; return n[(int)p]; }
const char* hurtName(Hurt h) { static const char* n[] = {"bite", "claw", "peck", "fall", "crush"}; return n[(int)h]; }

double Vitals::legs(bool biped) const {   // four legs share the work, so losing one costs less than half; a hurt body slows everything
  const double hind = (use[4] + use[5]) / 2, fore = (use[2] + use[3]) / 2, worst = std::min({use[2], use[3], use[4], use[5]}), limbs = biped ? hind : 0.6 * hind + 0.4 * fore;
  return clamp((0.65 * limbs + 0.35 * worst) * (0.6 + 0.4 * use[1]) * smooth(0.45, 0.8, blood) * (1 - 0.45 * ill.worst()), 0.12, 1);
}
double fallHarm(double speed, double mass) {   // the energy a leg must absorb grows with mass faster than its cross-section does, so safe speed falls as m^(-1/6)
  const double safe = 9.5 * pow(7 / mass, 1 / 6.0); return std::max(0.0, (speed * speed - safe * safe) / (safe * safe) * 0.42);
}
double giveWound(Vitals& v, Part p, Hurt kind, double force) {
  force = clamp(force, 0, 1.4); static const struct { double harm, bleed, cripple, dirt; } KIND[] = {{42, 1.6, 0.75, 0.8}, {34, 2.4, 0.5, 0.35}, {9, 0.5, 0.18, 0.5}, {40, 0.15,
    0.9, 0.05}, {30, 0.1, 0.5, 0}};
  static const double WEIGHT[] = {1.7, 1.15, 0.75, 0.75, 0.85, 0.85}; const auto& k = KIND[(int)kind]; const int i = (int)p; const bool limb = p >= Part::ForeL;
  // already mangled: it is taken off
  if (limb && (kind == Hurt::Bite || kind == Hurt::Crush) && !v.lost[i] && v.use[i] < 0.3 && force > 0.55) { v.lost[i] = true; v.use[i] = 0;
    v.wounds.push_back({p, kind, 1, 0.012 * v.volume(), 0, k.dirt}); return 45 * force; }
  v.use[i] = v.lost[i] ? 0 : std::max(limb ? 0.05 : 0.2, v.use[i] - force * k.cripple);
  if (k.bleed * force > 0.05) v.wounds.push_back({p, kind, force, k.bleed * force * 0.0012 * v.volume(), 0, k.dirt * (0.5 + rnd())});
    if (v.wounds.size() > 12) v.wounds.erase(v.wounds.begin());
  return k.harm * force * WEIGHT[i];
}
double updateVitals(Vitals& v, double dt, double fed) {
  double out = 0, septic = 0; v.clotting = std::max(0.0, v.clotting - dt / 60);
  for (size_t i = v.wounds.size(); i--;) {
    Wound& w = v.wounds[i]; w.age += dt; const double ml = w.bleed * dt; out += ml; w.bleed *= exp(-dt / (38.0 / (1 + 4 * v.clotting)));   // blood clots within a few minutes
    if (!w.septic && w.age > 45 && w.age - dt <= 45 && rnd() < w.dirt * w.size * 0.75) { w.septic = true; ev("infected", partName(w.part)); }   // a dirty wound may fester
    if (w.septic) septic += w.size; if (w.age > 240 + 200 * w.size && !w.septic) v.wounds.erase(v.wounds.begin() + i);
  }
  // what is hurt mends; what is gone does not grow back
  v.blood = clamp(v.blood - out / v.volume() + dt * 0.0012 * fed, 0, 1); for (int i = 0; i < (int)Part::N;
    i++) if (!v.lost[i]) v.use[i] = std::min(1.0, v.use[i] + dt * (0.0035 * fed + 0.0005));
  Illness& s = v.ill; s.infection = clamp(s.infection + dt * (septic > 0 ? 0.0035 * std::min(1.5, septic) : -0.006), 0, 1);
    s.parasites = std::max(0.0, s.parasites + (s.parasites > 0.02 ? dt * (0.0012 - 0.0007 * fed) : 0)); s.parasites = std::min(1.0, s.parasites);
  s.malaria = s.malaria > 0.02 ? clamp(s.malaria + dt * 0.0016, 0, 1) : 0; return out;
}
