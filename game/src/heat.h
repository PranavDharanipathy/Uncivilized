// Heat: how warm the air, the ground and the water are at any place and hour, how damp the air is, and what that makes of its weight and thickness.
#pragma once
#include "climate.h"

// ---- the laws, each checked by an experiment. Temperatures in deg C, pressures in Pa.
double satVapour(double t);                                  // the most water vapour air can hold
double dewPoint(double vapour);                              // where air this damp starts to drip
double airPressure(double up);                               // at a height above the sea, m
double airDensity(double t, double vapour, double pressure); // kg/m3: warm, damp and high air is thinner
double airViscosity(double t);                               // Pa s: warm air is thicker to stir (Sutherland)
double waterDensity(double t, bool salt = false);            // kg/m3, heaviest at 4 degrees
double waterViscosity(double t);                             // Pa s: cold water is syrupy
double waterTension(double t);                               // N/m
double sunHeight(double hour);                               // sine of the height of the sun
double dayShape(double hour);                                // 0 at the coldest moment of the day, 1 at the warmest

// ---- the state: temperatures of five kinds of ground in the open where the player is, stepped by the heat that reaches and leaves them
enum GroundHeat { GrassHeat, SandHeat, RockHeat, LitterHeat, MudHeat, GROUND_HEATS };
// sun: W/m2 on level open ground; load: ground minus air
struct Heat { double ground[GROUND_HEATS]{}, deep = 26, hour = -99, mean = -99, sun = 0, load = 0, open = 26, vapour = 2700; };
extern Heat HEAT;
void updateHeat(double dt, const Clime& c, double hour);
struct HeatAt { double open = 0, air = 0, ground = 0, water = 0, vapour = 0, damp = 0, dew = 0, pressure = 0, rho = 0, mu = 0, mist = 0, sun = 0, shade = 0; };
HeatAt heatAt(const V& p);                                   // everything at one point; damp: relative humidity 0..1; mist: 0..1
double waterTemp(const Clime& c, K kind, double below, double shade);   // of a stream, pond, lake or the sea, so many metres under the surface
// ---- a warm body: what it makes, and what it loses to moving air or to water. Returns the change of its core, deg C per second.
double coreChange(double core, double airT, double wind, double waterT, double under, double soaked, double work);
