// Turns a distance field into a closed mesh (naive surface nets). Used for caves and for the bodies of animals.
#pragma once
#include "gfx.h"
// f is positive outside (in air). Faces point toward positive f. Large empty stretches are skipped, so f must not overstate distance by much.
Geo isoMesh(const V& lo, const V& hi, double cell, const std::function<double(const V&)>& f);
