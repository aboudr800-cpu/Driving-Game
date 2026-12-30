// Everything that makes the police easier or harder, in one table of plain numbers. Nothing else in this folder asks which level it is.
// The browser game's src/police/levels.js; tools/unreal/match_police.mjs holds the two against each other.
#pragma once
#include <string>
#include <vector>

namespace Ride
{
	enum class PoliceKind : unsigned char { Explorer, Charger, Viper };

	struct Skill
	{
		const char* Id = ""; const char* Name = ""; std::vector<PoliceKind> Fleet; // which cars they drive, in the order in which they join

		// How it drives
		double Grip = .8;    // share of its tyres' hold it dares to use in bends and when braking; 1 is all of it
		double Line = 0;     // how much of the road's width its line uses: 0 keeps to the middle of its lane, 1 cuts every bend from edge to edge
		double Think = .1;   // seconds between two looks at the road ahead
		double Look = 3;     // how many seconds ahead it searches for a way through traffic
		int Gates = 5;       // in how many steps it plans that way: few only see the next car, many see a gap behind the gap; 7 at most
		double Margin = .5;  // metres it wants to keep to other cars and walls
		double Push = 1;     // share of the pedal's travel it uses to speed up
		double Dare = 1;     // how much faster than a car right beside it it goes past; 1 is a careful driver, 2.5 one who does not lift
		double Slip = 0;     // how far its judgement of a bend can be off, up to this share, wandering over some seconds
		// What it knows
		double React = .3;   // seconds until it acts on what the car in front does
		double Sight = 380;  // metres it can see on a clear day
		double Side = 1.5;   // how far to each side it looks, in radians, once it is chasing
		int Guess = 1;       // how it searches: 0 goes to where the car was last seen, 1 follows the road the way it was going, 2 also thinks of side roads, stopping and turning round
		double GiveUp = 18;  // seconds without anyone seeing the car until the chase is over
		// What it does
		int Cars = 2;        // police cars in the chase at once
		int Calls = 3;       // how many cars may join in all, counting those that take over from one that fell behind
		double First = 22;   // seconds until the first of them is called
		double Join = 22;    // seconds between calling for another car and its coming
		double Arrive = 60;  // the most a car that joins is already doing, in metres per second: it comes at the speed of the chase, not from a standstill
		double Wreck = 11;   // a crash harder than this, in metres per second, and a police car is out of the chase
		bool bAhead = false;    // whether cars that join may come from further along the road, to be there first
		bool bWrongWay = false; // whether it follows against the traffic
		bool bBeside = false, bBlock = false, bNudge = false; // whether it pulls alongside, slows the car from in front, and nudges its rear quarter
		double Slow = 5;     // how hard the one in front brakes the car behind it, in metres per second each second
		double Ram = 0;      // how hard it leans on the rear quarter of the car it chases to turn it round. Nobody ever drives into its back: that only helps it along
		double Rest = 7;     // seconds between two pushes
		double Hold = 3;     // seconds the car has to be held standing until it is caught
		// Its car: power and hold of the tyres next to the car it chases, 1 is exactly as good
		double Power = 1, Tires = 1, Top = 1; // Top: its top speed next to that car's
		double Lift = 0, Lag = 400; // extra engine power when it has fallen behind, all of it from Lag metres on: a share
	};

	const std::vector<Skill>& Levels();             // easy, medium, hard
	const Skill& LevelOf(const std::string& Id);    // medium when there is none of that name
}
