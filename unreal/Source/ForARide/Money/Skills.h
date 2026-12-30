// Money for driving well: near misses, drifts, jumps and speed fill a pot that grows by a multiplier. Three seconds without anything new and it is the driver's; a crash before that, and it is gone. And what getting away from the police is worth, and what an arrest costs.
// Plain C++, no Unreal; tested by unreal/Tests/Money.cpp. RideCar steps it with the physics, UI/MoneyView shows it. All sums are dollars. What anything pays stands in Pays and nowhere else.
#pragma once
#include <string>
#include <unordered_map>
#include <vector>
#include "Driving/CarPhysics.h"
#include "Driving/Traffic.h"

namespace Ride
{
	struct Pays
	{
		double Miss = 25, Close = .9, Oncoming = 1.6;          // passing somebody within Close metres; up to half as much again the closer it is; so many times that when they come towards you
		double Drift = 14, Air = 40;                           // a second: a drift of 30 degrees at 25 m/s; all four wheels in the air
		double Fast = .9, From = 42;                           // a second, for going faster than From (94 mph); twice that at 84 m/s
		double Calm = 3, Most = 5;                             // seconds until the pot is paid out; the highest multiplier
		double Bang = 3.5, Chased = 9;                         // m/s of a crash that costs the pot; with the police about they push, and it takes more
		double Fine = 1000, Share = .25;                       // an arrest: the fine, and how much of the rest of the cash is gone as well. The bank is safe
		double Away[3] = {1000, 2500, 6000}, Full = 75;        // getting away from easy, medium and hard police, after a chase of Full seconds or longer; less for a shorter one
	};
	struct Skill_ { std::string What; double Worth = 0, Age = 0; }; // one line on the screen

	class Skills
	{
	public:
		Pays Is; double Pot = 0, Times = 1, Still = 0, Cruise = 0; bool bDrifts = false; double DriftWorth = 0, DriftFor = 0, Angle = 0; std::vector<Skill_> Lines; // Pot: before the multiplier. Still: seconds since the last skill. Cruise: earned by speed alone, paid with the next pot or by itself. Lines: newest first
		// Every step of the physics, after traffic has moved. bMine: the player drives, and not a test lap or somebody under arrest. bChase: the police are after them.
		void Step(double Dt, const CarPhysics& C, const Traffic* Road, bool bMine, bool bChase);
		double Take() { const double T = Won; Won = 0; return T; }                   // what has been earned since it was last asked
		double Escaped(const std::string& Level, double Seconds); double Arrested(double& Cash); // what getting away has just brought, already in the next Take; what an arrest took out of the pockets
		void Drop() { Pot = Cruise = 0; Times = 1; Still = 0; Stop(false); Passing.clear(); bWas = false; } // the car was put somewhere else
		double Paid = 0, PaidAge = 99, Lost = 0, LostAge = 99; std::string PaidFor;    // for the screen: the last pot that was paid out, or lost, and how long ago

	private:
		struct Pass { double Gap = 1e9, Quick = 0; bool bFrom = false, bToward = false; };
		void Add(const std::string& What, double Worth, double Up); void Stop(bool bKeep); void Pay(double Sum, const std::string& For); void Near(const CarPhysics& C, const Traffic& Road);
		std::unordered_map<int, Pass> Passing; std::unordered_map<int, double> Known; double Won = 0, Time = 0, Aloft = 0, Slack = 0, Worn = 0; Vec Was, Spot; bool bWas = false, bSpot = false;
	};
	std::string Dollars(double D); // $1,240
}
