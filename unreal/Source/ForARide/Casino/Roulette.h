// Roulette with one zero, as in Europe. Every spot chips can lie on, 157 of them, is in one list: on a number, on the line between two, on a corner, on the edge of a row, or on the fields outside.
#pragma once
#include "Casino/Cards.h"

namespace Ride::Casino
{
	enum class Kind : uint8_t { Straight, Split, Street, Corner, Line, Dozen, Column, Red, Black, Odd, Even, Low, High };
	struct Spot { Kind Is = Kind::Straight; std::vector<int> On; double X = 0, Y = 0; int Pays() const { return 36 / int(On.size()) - 1; } bool Has(int N) const; bool Inside() const { return Is <= Kind::Line; } std::string Name() const; }; // Pays: so many to 1. X, Y: where it lies on the felt, in fields: number 1 is at 0, 0, number 3 at 0, 2, number 34 at 11, 0, zero at -1, 1
	const std::vector<Spot>& Spots(); int SpotAt(double X, double Y); // SpotAt: the nearest one to a place on the felt, or -1
	extern const std::array<uint8_t, 37> Wheel; bool Red(int N); int Pocket(int N); // the order round the wheel, clockwise; where on it a number is

	class Roulette : public Table
	{
	public:
		enum class Stage : uint8_t { Bets, Spin, Pay }; struct Stake { uint8_t Spot = 0; Chips Sum = 0; }; struct Place { std::vector<Stake> Bets, Last; Chips Won = 0; bool bReady = false; }; // Won: everything paid back in the last spin
		explicit Roulette(const Limits& L, Luck Dice, int Chairs = 6) : Table(Chairs, L, std::move(Dice)), Places(size_t(Chairs)) {}
		std::vector<Place> Places; Stage On = Stage::Bets; int Number = -1; uint32_t Spun = 0; std::vector<uint8_t> Before; // Number: where the ball lands, known from the moment nobody can bet any more; Spun: counts the spins; Before: the last numbers, the newest first.
		bool Bet(int S, int On_, Chips Sum); bool Take(int S, int On_); bool Clear(int S); bool Again(int S); bool Ready(int S); // Bet: put so much more on a spot; Take: everything back that lies on that spot; Again: the same as last time
		void Step(double Dt) override; Chips Live(int S) const override;
		static constexpr double ForBets = 25, ForSpin = 9, ForPay = 6;
	private:
		void Rise(int S, bool bLost) override; void Void(int S) override { Places[size_t(S)].Bets.clear(); } void Emptied(int S) override { Places[size_t(S)] = {}; } void Check_();
	};
}
