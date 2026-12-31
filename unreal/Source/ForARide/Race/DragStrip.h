// A drag race as it is run at a real strip: the two beams one rolls into, the tree, red lights, the clocks along the lane and the slip at the end; somebody who drives the other lane; and whoever turns up to race, in whatever they have built.
// Everything is measured from the front tires, in metres past the start line. Plain C++, no Unreal; tested by unreal/Tests/Strip.cpp. For two players each computer times its own car and tells the other (the tree is started by the host).
#pragma once
#include <functional>
#include <optional>
#include <string>
#include "Driving/CarPhysics.h"
#include "Tune/Engine.h"

namespace Ride
{
	constexpr double Feet_ = .3048, QuarterMile = 1320 * Feet_, EighthMile = 660 * Feet_;
	struct TimeSlip { double Reaction = 0, Sixty = 0, At330 = 0, Eighth = 0, EighthMph = 0, At1000 = 0, Time = 0, Mph = 0; bool bRed = false, bDone = false, bOut = false; }; // seconds; the clock starts when the front tires leave the beam, not with the green light. bOut: never came to the line, or stopped on the way
	class DragRace
	{
	public:
		enum class Phase : uint8_t { Staging, Tree, Racing, Over }; struct Lane { bool bIn = true, bPre = false, bStaged = false, bFar = false; /* bFar: a friend, whose own computer runs the clock and says what it showed */ TimeSlip Slip; double Front = -99, Speed = 0, Left = -1, StagedFor = 0, WasFront = -99, Slow = 0; };
		explicit DragRace(bool bPro_ = true, bool bEighth_ = false, bool bAlone = false) : bPro(bPro_), bEighth(bEighth_) { Lanes[1].bIn = !bAlone; }
		void Step(double Dt, double Front0, double Speed0, double Front1 = -99, double Speed1 = 0); // once after every step of the physics
		Phase Is = Phase::Staging; std::array<Lane, 2> Lanes; double Since = 0;                  // Since: seconds in the tree or, below 0, before the green light; after it, from the green on
		std::array<bool, 3> Ambers() const; bool Green() const { return (Is == Phase::Racing || Is == Phase::Tree) && Since >= 0; } bool Red(int L) const { return Lanes[size_t(L)].Slip.bRed; } int Winner() const { return Won; } double Margin() const { return By; } // -1 nobody
		bool bAsk = false, bReady = false; void Start(double Since_) { Is = Phase::Tree; Since = Since_; } /* bAsk: the tree does not start by itself but says that it could, bReady; two computers start it at the same moment */ bool bPro, bEighth; double Hold = 1.1;                                                 // pro: three ambers at once and green .4 s later; otherwise half a second each. Hold: how long the tree waits once both stand
	private:
		void Clock(Lane& L, double Dt); void Judge(); int Won = -1; double By = 0, Wait = 0, Long = 0; int First = -1; double Crossed[2] = {-1, -1};
	};
	double FrontOf(const CarPhysics& C, const Place& Line); double AsideOf(const CarPhysics& C, const Place& Line); // how far the front tires are past a start line that looks along Yaw, and how far the car is to the right of its middle

	// The computer in the other lane: a burnout if the tires want one, rolls into the beams, holds the revs, goes on the tree and shifts by itself.
	class DragDriver
	{
	public:
		explicit DragDriver(double Skill_ = .7, uint32_t Seed = 1) : Skill(Skill_), Dice(Seed | 1) {} Input Drive(double Dt, const CarPhysics& C, const Place& Line, const DragRace& R, int Lane); double Skill; std::optional<double> Goes; /* seconds after the green light that it lets go, below 0 too early; without it, as its skill has it */ // 0 has never done it, 1 does it for a living: reaction, how evenly it stages
	private:
		double Any() { Dice = Dice * 1664525u + 1013904223u; return Dice / 4294967296.; } uint32_t Dice; double Time = 0, Burnt = 0, Reacts = -1, Steer = 0; bool bBurnt = false, bGone = false, bBack = false;
	};

	struct Rival { std::string Name, Car, Says; Bay::Build Engine; double Skill = .5, Runs = 11, Purse = 0; int Paint = 0; uint32_t Seed = 0; CarSpec Spec() const; }; // Runs: what it does over the quarter mile, seconds, which nobody is told. Says: what one would hear about it in the pits, true or not
	Rival Challenger(uint32_t Seed, double Near = 0); // somebody with some car. Near: about as fast as this many seconds, 0 anything
	TimeSlip Practise(const CarSpec& S, double Skill = 1, double Sticky = 1); // one run alone on a flat, prepared strip
}
