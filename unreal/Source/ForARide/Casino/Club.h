// The house's card: whoever plays, wins or loses, climbs from one level to the next and gets something for it; and the board with the biggest wins among friends. Every computer keeps its own copy of the board and tells the others (Net/Floor).
// Plain C++, no Unreal; tested by unreal/Tests/Slots.cpp.
#pragma once
#include <string>
#include <vector>
#include "Casino/Cards.h"

namespace Ride::Casino
{
	enum class Level : uint8_t { Guest, Silver, Gold, Black }; constexpr std::array<double, 4> LevelFrom{0, 5000, 50000, 250000}; // so much put on the line in all. Silver: drinks are on the house; Gold: the high-roller room, friends come along; Black: the place by the door for the car
	const char* LevelName(Level L); const char* LevelGives(Level L); inline Level LevelOf(double Played) { return Played >= LevelFrom[3] ? Level::Black : Played >= LevelFrom[2] ? Level::Gold : Played >= LevelFrom[1] ? Level::Silver : Level::Guest; }
	struct BigWin { std::string Name; Chips Sum = 0; uint8_t On = 0; int Day = 0; bool operator==(const BigWin&) const = default; }; // On: which game, as Net/Tables counts them, or OnSlots, OnWheel; Day: since 1970
	constexpr uint8_t OnSlots = 10, OnWheel = 11; const char* WinName(uint8_t On); constexpr Chips WinShown = 1000, WinTold = 10000, WinCheered = 50000; // from here on: on the board; told to everybody in the casino; the lights and the guests

	class WinBoard
	{
	public:
		static constexpr size_t Most = 8; std::vector<BigWin> Best; bool Add(BigWin W); std::string Text() const; void Read(const std::string& From); // Best: the biggest first. Add: true when it is new and among them
	};
}
