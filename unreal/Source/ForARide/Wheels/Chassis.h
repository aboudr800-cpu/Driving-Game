// The suspension somebody sets up in the garage: springs, dampers, anti-roll bars, height and toe of each axle; what that does to a car, in figures; and a rig that shakes the real driving model, so that one sees it.
// Plain C++, no Unreal; tested by unreal/Tests/Chassis.cpp. The browser game does not have this. Camber belongs to the wheels (WheelFit.h).
#pragma once
#include <memory>
#include <string>
#include <vector>
#include "Driving/CarPhysics.h"

namespace Ride
{
	struct AxleSetup { double Spring = 1, Bump = 1, Rebound = 1, Bar = 1, Height = 0, Toe = 0; bool operator==(const AxleSetup&) const = default; }; // so many times the car's own; mm; degrees for each wheel, + in
	struct Chassis { int Ready = 0; std::array<AxleSetup, 2> At; bool bStock() const { return At[0] == AxleSetup() && At[1] == AxleSetup(); } bool operator==(const Chassis&) const = default; }; // Ready: which of ReadyChassis() it is, -1 for one's own
	struct ChassisDial { const char* Name; const char* What; double AxleSetup::* Of; double Min, Max, Step; }; const std::vector<ChassisDial>& ChassisDials();
	struct ChassisCard { const char* Name; const char* What; Chassis Is; }; const std::vector<ChassisCard>& ReadyChassis();
	void Fit(CarSpec& S, const Chassis& C); // onto a car whose figures are otherwise done

	struct ChassisFigures
	{
		std::array<double, 2> Hertz{}, Rate{}, InHalf{}, InRise{};  // how fast each end would bob; newtons for a millimetre at the wheel; how much of the bobbing the dampers take away, pushed in and drawn out: 1 just stops it
		double Roll = 0, Front = .5, Balance = 0;                   // degrees it leans for each g; share of the leaning the front carries; below 0 the tail comes round sooner, above 0 the nose runs wide sooner, next to the car as it came
	};
	ChassisFigures ChassisOf(const CarSpec& S); double DamperForce(const CarSpec& S, int Axle, double Speed); // newtons at m/s, pushed in when above 0
	std::vector<double> Settles(const CarSpec& S, int Axle, int Many, double Every); // where the body is after the wheel went over an edge 1 high, moment by moment

	// Four posts under the wheels.
	class Shaker : public Ground
	{
	public:
		enum Moves : int { Rest, Bump, Sweep, Lean, Twist, Many }; double Time = 0, X = 0, Z = 0, Base = 0; int Does = Bump; double Ahead = 1.2, Behind = 1.2; // the middle of the car
		double Post(bool bFront, bool bRight) const; static double Lasts(int Move);
		Surface Sample(double Px, double Pz, double) const override { return {Base + Post(Pz < Z, Px > X), true}; } Vec Normal(double, double, double) const override { return {0, 1, 0}; }
	};
	class ShakerRig // the car on them, driven by the same physics as on the road
	{
	public:
		explicit ShakerRig(const CarSpec& S); void Refit(const CarSpec& S) { Car->Refit(S); } void Step(double Seconds); Shaker Posts; std::unique_ptr<CarPhysics> Car;
		double Heave() const { return Car->Pos.Y - Car->S.CgHeight; } double LeanNow() const { return std::asin(Clamp(Car->Right.Y, -1, 1)); } double PitchNow() const { return std::asin(Clamp(Car->Fwd.Y, -1, 1)); } // metres above where it stands, radians
		std::vector<std::array<float, 3>> Trace; // the last few seconds, sixty a second: the post under the left front wheel, the body over it, how hard that wheel presses, 1 at rest
	private:
		double Left = 0, Shown = 0, Weight = 1;
	};
}
