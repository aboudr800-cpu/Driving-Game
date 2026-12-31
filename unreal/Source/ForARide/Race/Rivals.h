// Whoever turns up at the race park, as mixed as in real life: people, what they drive and what they have done to it. Nobody is matched to the player: a bone-stock car may stand next to two thousand horsepower, a sleeper looks like a school run, a beautiful one may be slow, and a fast one may have been tuned by somebody who should not have.
// A stranger wears the same Choices as a player, so that everything that can be built, painted or fitted in the garage and on the dyno, also what is added later, can be on their cars too. Plain C++, no Unreal; tested by unreal/Tests/Meet.cpp.
#pragma once
#include <string>
#include "Driving/CarPhysics.h"
#include "Race/DragStrip.h"
#include "UI/Menu.h"

namespace Ride
{
	struct Luck { uint32_t State; explicit Luck(uint32_t Seed); double Any(); double In(double A, double B) { return A + (B - A) * Any(); } int Pick(int N) { return std::min(N - 1, int(Any() * N)); } bool Won(double Share) { return Any() < Share; } double Bell(); }; // Bell: around 0, mostly between -1 and 1
	struct Temper // how somebody drives; no two runs of the same person are the same either
	{
		double React = .15, Spread = .06;    // seconds after the green light, and how much that wanders
		double Red = .03, Miss = .02;        // how often they go too early; how often a shift goes wrong
		double Foot = .7, Nerve = .7;        // how well they catch spinning tires; how far sideways it may get before they lift
		double Pace = .85, Line = .7, Even = .7, Dare = 1; // on the circuit: share of the grip they use, how well they know the line, how rarely they make a mistake, how hard they push past
		double Breaks = 0;                   // how likely the engine lets go in one run down the strip
	};
	struct Taste { int Car = -1; double MostHp = 1e9, LeastHp = 0; bool bStrip = false; }; // an evening's rules: only this car, no more power than this; bStrip: for the strip, where more of them bring drag cars
	struct Stranger { std::string Name, Kind, Says; Choices Wears; CarSpec Spec; Temper Is; double Hp = 0, Bold = .5; uint32_t Seed = 0; Taste Asked; /* Seed and Asked make the same person again, on any computer */ const std::string& CarId() const; const std::string& CarName() const; }; // Kind: what sort of person that is, for the tests and never shown. Hp: what the engine really makes. Bold: how much money they put on themselves
	const std::string& CarNamed(const std::string& Id); double TopOf(const CarSpec& S); // the most horsepower its engine makes
	Stranger Somebody(uint32_t Seed, const Taste& Rules = {});

	// In the other lane: DragDriver's feet, with a person's reactions, shifts and nerves.
	class StripDriver
	{
	public:
		StripDriver(const Temper& Its, uint32_t Seed); Input Drive(double Dt, const CarPhysics& C, const Place& Line, const DragRace& R, int Lane); bool bBroke = false, bLifted = false, bMissed = false; double Reacts = 0;
	private:
		Temper Is; Luck Dice; DragDriver Hands; int Gear = 1; double Lost = 0, Ease = 1, BreaksAt = -1;
	};
}
