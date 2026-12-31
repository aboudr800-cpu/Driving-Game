// What makes racing out of driving fast: sitting in somebody's slipstream, making up one's mind to try it, taking the inside away from whoever is behind, and nerves when somebody fills the mirrors. Police/Driver finds the way and turns the wheel; this only changes what that driver dares and where it would like to be.
// Nobody is ever made faster or slower because of where the player is. Whoever tries harder than they can risks a mistake, and pays for it. Plain C++; tested by unreal/Tests/Racers.cpp.
#pragma once
#include "Police/Driver.h"
#include "Race/Rivals.h"

namespace Ride
{
	double DraftOf(const CarPhysics& C, const std::vector<Person>& Others); // how much of its air drag is left behind other cars: 1 alone, less than .7 close behind one

	class Racecraft
	{
	public:
		Racecraft(const Temper& Its, Skill& Drives, uint32_t Seed);
		struct Around { double Ahead = 1e9, Behind = 1e9, Closing = 0, AheadR = 0, BehindR = 0; bool bLapped = false, bLapping = false; }; // metres of road to the next car in front and behind, nose to tail; how fast the one behind comes closer; where both are across the road, to the right. bLapped: the one behind is a lap further; bLapping: the one in front is a lap behind
		void Think(double Dt, double T, double Speed, const Around& Is, PoliceDriver& Hands); void Change(Input& In, double Dt); // T: seconds since the start. Change: what a mistake does to the pedals
		enum class Does : uint8_t { Drives, Hunts, Lunges, Defends, Yields, Errs }; Does Now = Does::Drives; int Errors = 0, Moves = 0, Lunged = 0;
	private:
		Temper Is; Skill& H; Skill Base; Luck Dice; double Hunt = 0, Rest = 0, Lunge = 0, Slip = 0, Next = 30, Lost = 0, Form = 1, Until = 0, Side = 0; int Kind = 0; bool bDefender = false;
	};
}
