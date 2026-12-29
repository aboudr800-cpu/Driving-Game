// What a police driver can see: how far, which way they are looking, and whether a hill, a bend in a cutting or a tunnel's wall is in the way. The browser game's src/police/sight.js.
#pragma once
#include "../Driving/CarPhysics.h"
#include "../Driving/RideMap.h"
#include "Levels.h"

namespace Ride
{
	bool ClearLine(const RideMap& World, const Vec& A, const Vec& B); // whether no ground stands between two places a little above it
	bool Sees(const RideMap& World, const CarPhysics& Car, const Skill& Level, const Vec& At, double Reach = 1); // Reach is less at night and in fog
}
