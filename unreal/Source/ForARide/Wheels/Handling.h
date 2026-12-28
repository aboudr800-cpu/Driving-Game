// What tires, rims, stance, ride height and body kits do to the way a car drives, and the figures of it for the garage. A copy of the browser game's tires.js, held against it by tools/unreal/match_driving.mjs and match_wheels.mjs.
#pragma once
#include "Driving/CarSpec.h"
#include "Wheels/WheelFit.h"

namespace Ride
{
	CarSpec FittedOut(const CarSpec& Base, Mods Parts, const RimSet* Rims, FitWith With = {}); // everything on it; Rims: null for its own wheels. A car as it came gets exactly the numbers it always had
	struct Figures { double Corner = 0, Launch = 0, Stop = 0, Sharp = 0, Slide = 0; }; Figures FiguresOf(const CarSpec& S); // g; seconds to 60 mph; feet from 60 mph; how directly it answers; how long of the time a driver holds a slide, 0 to 1
	std::array<double, 5> BarsOf(const Figures& F); // the same as bars, 0 to 100
}
