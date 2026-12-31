// What a player has done so far, for the wall of trophies in their garage: nine kinds of feats, each with a bronze, a silver and a gold one. The wall fills itself, and an empty place says what is still to be done.
// Plain C++, no Unreal; tested by unreal/Tests/Homes.cpp and Dress.cpp.
#pragma once
#include <array>
#include <functional>
#include <string>
#include "Net/Wire.h"

namespace Ride::Homes
{
	enum class Feat : uint8_t { Street, Strip, Circuit, Quarter, Lap, Speed, Show, Police, Casino, Count };
	enum class Counts : uint8_t { Times, Less, More }; // how often; the lower the better; the higher the better
	struct FeatInfo { const char *Id, *Name; Counts How; std::array<double, 3> Need; std::array<const char*, 3> Goal, Done; }; const FeatInfo& InfoOf(Feat F); constexpr std::array<const char*, 3> MetalNames{"bronze", "silver", "gold"};
	struct Feats
	{
		struct One { double Best = 0; std::array<std::string, 3> Car; std::array<uint16_t, 3> Day{}; bool operator==(const One&) const = default; }; std::array<One, size_t(Feat::Count)> Is; bool operator==(const Feats&) const = default; // Best: how often, or the best there was, 0 for never; Day: when each trophy was won, since 1970
		int Level(Feat F) const; int Many() const;                                          // 0 to 3 trophies of this kind; all of them
		int Add(Feat F, double Is_, const std::string& Car, int Today);                       // Is_: seconds, mph or dollars; for what is counted, how many more. How many trophies that has just brought
		std::array<std::string, 2> Plate(Feat F, int Metal) const;                            // two short lines under a place on the wall
		std::string Text() const; bool Read(const std::string& Row); void Pack(Packer& P) const; void Unpack(Reader& R); // a line each, beginning with "feat"
	};
	std::string DayText(int Day); // "Dec 31, 2026"
}
