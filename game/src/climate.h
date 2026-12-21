// What the air is doing, and where: biomes, regional seasons, temperature, rain, snow and wind.
#pragma once
#include "world.h"

// ---- biomes. Every place is a blend: one kind of country turns into the next over hundreds of metres, as it does in life.
enum class Bio { Rainforest, Monsoon, Savanna, CloudForest, Temperate, Taiga, Alpine, N };
constexpr int BIOS = (int)Bio::N;
struct Clime { double mean = 26, swing = 1.5, wet = 0.8; double w[BIOS]{}; Bio main() const; };   // mean and yearly swing in deg C; wet 0..1; w sums to 1
Clime climeAt(double x, double z, double h);
inline Clime climeAt(double x, double z) { return climeAt(x, z, H(x, z)); }
const char* bioName(Bio b);

// ---- the calendar. A year is 24 days long; what a season is called, and what it does, depends on where you are.
constexpr double YEAR_DAYS = 24, MOON_DAYS = 29.530589;
struct Calendar { double day = 7; double year() const { return fmod(day / YEAR_DAYS, 1); } double moonAge() const { return fmod(day + 9, MOON_DAYS); } };
extern Calendar YEAR;
const char* seasonName(const Clime& c);
double tempNow(const Clime& c, double hour);      // deg C, through the year and the day
double snowCover(const Clime& c);                 // 0 bare, 1 deep
double rainSeason(const Clime& c);                // how likely rain is just now, 0..1
double leafFall(const Clime& c);                  // 0 in full leaf, 1 bare, for trees that shed
double leafTurn(const Clime& c);                  // 0 green, 1 in autumn colour

// ---- weather: one front at a time passes over, and each region makes of it what its climate allows
struct Weather {
  bool active = false; double storm = 0, left = 0, next = 260;   // storm: strength of the front, 0..1
  double rain = 0, snow = 0, temp = 26, soaked = 0;              // at the player; soaked: how wet surfaces are, drying slowly
  double windX = 0, windZ = 0;                                   // the large-scale wind, m/s at 10 m
};
extern Weather WX;
void updateClimate(double dt, const V& at, double hour);
void resetWeather(double firstRain);

// ---- wind
extern double windScale;             // 1; a lab experiment may still the air
V windAt(const V& p);                // velocity of the air at a point: gusts, hills, shelter, canopy and caves included
double shelterAt(const V& p);        // how much of the open wind reaches this point, 0..1 (more on a ridge)
