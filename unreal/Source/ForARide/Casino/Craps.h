// Craps: two dice, one shooter after the other, everybody bets on the same throw. The first throw decides at once or sets the point; then it goes on until the point or a seven comes.
// Bets on a point's numbers and the hard ways rest while there is no point, as in every casino. There is no limit on the odds. Tested by unreal/Tests/Casino.cpp and, with friends, Tables.cpp.
#pragma once
#include "Casino/Cards.h"

namespace Ride::Casino
{
	enum class DiceBet : uint8_t { Pass, Dont, Odds, Field, Place4, Place5, Place6, Place8, Place9, Place10, Hard4, Hard6, Hard8, Hard10, Seven, Any, Count }; constexpr int DiceBets = int(DiceBet::Count); // Odds: behind the pass line, once there is a point; Any: two, three or twelve
	std::string DiceName(DiceBet B); std::string DicePays(DiceBet B, int Point); int DiceNumber(DiceBet B); // the number a place or hard bet is on, or 0

	class Craps : public Table
	{
	public:
		enum class Stage : uint8_t { Bets, Roll, Pay }; struct Place { std::array<Chips, size_t(DiceBets)> On{}; Chips Won = 0; }; // Won: what the last throw paid, stakes that came back not among it
		explicit Craps(const Limits& L, Luck From, int Chairs = 6) : Table(Chairs, L, std::move(From)), Places(size_t(Chairs)) {}
		std::vector<Place> Places; Stage On = Stage::Bets; int Shooter = -1, Point = 0; std::array<uint8_t, 2> Dice{3, 4}; uint32_t Thrown = 0; bool bThrow = false; // Point: 0, or what has to come before a seven; Dice: the throw, known from the moment it leaves the hand
		bool May(int S, DiceBet B, Chips Sum) const; bool Bet(int S, int B, Chips Sum); bool Take(int S, int B); bool Clear(int S); bool Throw(int S); // Take: a pass bet stays once there is a point. Throw: only the shooter, and only with a bet of their own
		void Step(double Dt) override; Chips Live(int S) const override; Chips Decide(int S, int A, int B, bool bPays = true); // Decide: what a throw does to this seat's bets; returns what it won
		static constexpr double ForBets = 25, ForRoll = 3.4, ForPay = 2.6;
	private:
		void Rise(int S, bool bLost) override; void Void(int S) override { Places[size_t(S)].On = {}; } void Emptied(int S) override; void Next(); void Check_();
	};
}
