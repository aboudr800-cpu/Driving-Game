// What the menu says about a car as it stands, with everything fitted: power, weight, top speed, 0 to 60, its class and number, and five bars. Always worked out from the car that is really driven, never written down beforehand.
#pragma once
#include "Driving/CarSpec.h"

namespace Ride
{
	struct Rated { std::string Class; int Score = 0; double Power = 0, Weight = 0, Top = 0, Sixty = 0; std::array<double, 5> Bars{}; }; // hp, kg, m/s, seconds; Bars, 0 to 1: speed, acceleration, launch, handling, braking
	Rated RatedOf(const CarSpec& S); // a millisecond or two, for it drives the car to 60 mph
	double TopSpeed(const CarSpec& S), ToSixty(const CarSpec& S);
}
