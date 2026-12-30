// The big wheel behind the stage: everybody may turn it once a day. As a rule it is money; one of its twenty-four fields is the car on the stage, and there is no other way to get that car.
// The sums are those printed on it (tools/unreal/casino_pictures.mjs), clockwise from the top. Plain C++, no Unreal; tested by unreal/Tests/Slots.cpp.
#pragma once
#include <array>
#include "Casino/Cards.h"

namespace Ride::Casino
{
	constexpr std::array<const char*, 2> PrizeCars{"sp3", "gt3r"}; const char* CarOfDay(int Day); // the cars one can win, as in Driving/PrizeCars.inc, and which of them stands on the stage that day (days since 1970): drawn from the date alone, so that all friends see the same one, and never the same more than three days running
	constexpr Chips CarAsMoney = 250000 /* for who has the car already */; constexpr int Fields = 24; constexpr std::array<Chips, 24> Prizes{0, 500, 2000, 1000, 5000, 500, 10000, 1000, 2500, 500, 25000, 1000, 5000, 2000, 500, 50000, 1000, 2500, 500, 10000, 2000, 1000, 5000, 100000}; // the first is the car
	double CarChance(int Misses); int DrawField(int Misses, const Luck& L); inline Chips Worth(int Field) { return Field ? Prizes[size_t(Field)] : CarAsMoney; } // Misses: how many days it was not the car. One in sixty, and more the longer it takes: after a hundred days it comes for certain
	constexpr Chips CarValue(int Nr) { return Nr ? 650000 : 2250000; } // what the board of the biggest wins says the cars are worth, about
	constexpr double TurnLong = 8.5; double WheelAt(double Was, int Field, double T); // how far it has turned, radians clockwise as one sees it, T seconds after somebody has turned it
}
