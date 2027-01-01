// Whole builds somebody else has thought through: a list of parts and how daring the map is, sorted by what the car is for. The same build is another car in every car, as the sums are in Tune/Engine. Also what becomes of the four tunes the garage had before the dyno took over. Plain C++; tested by unreal/Tests/Engine.cpp.
#pragma once
#include <vector>
#include "Tune/Engine.h"

namespace Ride::Bay
{
	enum class For : uint8_t { Street, Track, Drift, Strip, Swaps, Many }; const char* NameOf(For F);
	struct Ready { const char* Name; const char* Does; For Is; Build Of; Care How = Care::Safe; double Gearing = 1, Pops = 0; };
	const std::vector<Ready>& ReadyBuilds(); std::vector<const Ready*> ReadyFor(For F); // ReadyFor: in the order they are shown, mild to wild
	Build Make(const CarSpec& Stock, const Ready& R);                            // the parts and the map for this car; a swap to the engine it has already is left out
	Build Carried(const CarSpec& Stock, int Tune);                               // a car saved with tune 1 to 4 of the old garage: the build that comes nearest to its power
}
