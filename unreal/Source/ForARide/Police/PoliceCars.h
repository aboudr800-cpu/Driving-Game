// The police cars: one for each level, not in the player's garage. Pure numbers. The browser game's src/police/cars.js and dispatch() of chase.js.
#pragma once
#include "../Driving/CarPhysics.h"
#include "Levels.h"

namespace Ride
{
	// What the police mechanics did, next to the player's car once the level has matched it: a Charger pulls harder and holds less, a Viper is good at both. Stock: never more than the real car has.
	struct Edge { double Power = 1, Tires = 1; bool bStock = false; };
	struct PoliceCar { PoliceKind Kind; const char* Voice; Edge Extra; CarSpec Spec; }; // Voice: whose engine it is heard with

	const PoliceCar& PoliceCarOf(PoliceKind Kind);
	// The police car for this chase. It keeps its own weight, size, drive and manners; how much power it has for its weight and how well its tyres hold follow the player's car, as the level and the
	// car itself say, or else one player could never get away and another never be caught. A stock car gets no better than it left the factory.
	CarSpec Dispatch(const PoliceCar& Base, const CarSpec& Player, const Tune& Set, const Skill& Level);
}
