// The big wheel behind the stage: everybody may turn it once a day. As a rule it is money; one of its twenty-four fields is the car on the stage, and there is no other way to get that car.
// The sums are those printed on it (tools/unreal/casino_pictures.mjs), clockwise from the top. Plain C++, no Unreal; tested by unreal/Tests/Slots.cpp.
#pragma once
#include <array>
#include "Casino/Cards.h"

namespace Ride::Casino
{
	constexpr const char* PrizeCar = "";                                         // the car one can win: its id as in Driving/Cars.inc. Empty as long as it is not in the game: a covered one stands on the stage, and its field pays CarAsMoney
	constexpr Chips CarAsMoney = 250000; constexpr int Fields = 24; constexpr std::array<Chips, 24> Prizes{0, 500, 2000, 1000, 5000, 500, 10000, 1000, 2500, 500, 25000, 1000, 5000, 2000, 500, 50000, 1000, 2500, 500, 10000, 2000, 1000, 5000, 100000}; // the first is the car
	double CarChance(int Misses); int DrawField(int Misses, const Luck& L); inline Chips Worth(int Field) { return Field ? Prizes[size_t(Field)] : CarAsMoney; } // Misses: how many days it was not the car. One in sixty, and more the longer it takes: after a hundred days it comes for certain
	constexpr double TurnLong = 8.5; double WheelAt(double Was, int Field, double T); // how far it has turned, radians clockwise as one sees it, T seconds after somebody has turned it
}
