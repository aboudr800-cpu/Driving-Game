// The slot machines' rules: three reels, one line, and the pot all of them share. What is printed on the glass (tools/unreal/casino_pictures.mjs) is what is paid here, and the strips there have the same signs in the same order. Tested by unreal/Tests/Slots.cpp, which counts every one of the 22 x 22 x 22 ways they can stop.
// Plain C++, no Unreal.
#pragma once
#include <array>
#include <string>
#include "Casino/Cards.h"

namespace Ride::Casino
{
	enum class Symbol : uint8_t { None, Diamond, Seven, Bar3, Bar2, Bar1, Bell, Plum, Cherry }; constexpr int Stops = 22; // places on a reel: a sign, a gap, a sign ... Diamond stands for anything and doubles
	using Stop3 = std::array<uint8_t, 3>; Symbol SymbolAt(int Reel, int Stop); int Pays(Symbol A, Symbol B, Symbol C); inline int Pays(const Stop3& S) { return Pays(SymbolAt(0, S[0]), SymbolAt(1, S[1]), SymbolAt(2, S[2])); } bool Diamonds(const Stop3& S); // Pays: how many times the bet
	constexpr Chips PotStart = 100000, PotFrom = 500; constexpr uint32_t PotOne = 5000; // these three belong together: with a smaller bet or better odds so large a pot gives back more than is put in (Tests/Slots.cpp counts it). What the pot begins with; the smallest bet that plays for it, and puts a hundredth of itself in; besides three diamonds it falls once in so many spins, whatever the reels show
	struct Spun { Stop3 Stop{}; Chips Bet = 0, Won = 0, Pot = 0; }; Spun Spin(Chips Bet, double& Pot, const Luck& L); // Won: by what the reels show; Pot: what came out of the pot besides
	Chips BetBy(Chips Bet, int Steps);                                          // the next bet up or down that the wheel of the mouse chooses. There is no largest one
	constexpr std::array<double, 3> StopsAt{1.0, 1.6, 2.2}; constexpr double SpinLong = 2.45; double ReelAt(int Reel, int Was, int To, double T); // which place of the strip is on the line T seconds after the button, 0 to 22; the strip runs down
}
