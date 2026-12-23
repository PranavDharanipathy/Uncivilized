// Fully synthesised sound: a small software synth (oscillators, filtered noise, loops, compressor) streamed through WASAPI.
#pragma once
#include "core.h"
enum class Wave { Sine, Triangle, Square, Saw };
enum class Filt { Low, High, Band };
struct AudioScene { double speed = 0; bool night = false; double rain = 0; bool under = false; double waterNear = 0, alt = 0, jungle = 0, health = 1;
  // leaves: how hard the foliage is thrashing; flow: speed of the water near by
  double leaves = 0, creak = 0, windHere = 0, surf = 0, flow = 0, cave = 0, snow = 0, temp = 25, leafRain = 0; };
struct Audio {
  std::map<std::string, int> counts;   // every effect that was played, for tests
  void init(); void offline(); void render(int samples, std::vector<float>& out); void shutdown();   // offline: no device; render() is asked for the sound instead
   void volume(double v); void mute(bool m); bool running();
  void update(double dt, const AudioScene& s);
  void listen(const V& head, const V& right);       // where the ears are
  Audio& at(const V& p, double gain = 1);           // the next effect comes from there: later, quieter, duller and off to one side with distance
  void beast(Beast who, Cry what, const V& from); void buzz(double hz); void drip(const V& p, bool inWater); void rustle(double s); void snap(double size);
  void grip(K k, double f); void release(); void step(K k, double sp, double pan); void whoosh(double sp); void creak(double g, double f, double d); void hup(); void call();
    void chatter(); void paddle(bool under); void bubble(); void gasp(); void pick(K what);
  void throwS(); void flutter(double pan); void heartbeat(); void thunder(); void frog(double pan); void leap(); void crack(); void breakNut(); void thud(double s);
    void splash(double s); void eat(); void drink(); void slip(); void hurt(); void growl(); void screech(); void croc();
  void banana(); void ring(); void ui(); void sel(); void land(double s, K k); void win(); void fail(); void birdAlarm();
};
extern Audio AU;
