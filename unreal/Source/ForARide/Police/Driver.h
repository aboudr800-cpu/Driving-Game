// Someone at the wheel: lays a line along the road, sees what is in the way, tries many ways through, picks the quickest safe one and works the pedals and the wheel. The browser game's src/police/driver.js.
// It drives a CarPhysics through the same four inputs a player has, and it knows no more about the car than its data sheet. Pure numbers.
#pragma once
#include "Levels.h"
#include "Roads.h"
#include "../Driving/CarPhysics.h"

namespace Ride
{
	// Everyone on the road, as the drivers see them. Who: whose car it is when it is a driven one. A soft one may be touched. Blink: about to move to the left (-1) or the right (1).
	struct Person { double X = 0, Y = 0, Z = 0, Vx = 0, Vz = 0, Fx = 0, Fz = 0, Length = 0, Width = 0; const CarPhysics* Who = nullptr; bool bSoft = false; int Blink = 0; };

	// Where to, how fast at most, which place across the road and how much that matters, whom not to dodge, and metres to go backwards. Way 0: whichever is shorter.
	struct Goal { bool bTo = false; Stop To; int ToWay = 1, Way = 0; double Cap = 1e3, Pull = 0, Back = 0; std::optional<double> R; const std::vector<Crumb>* Trail = nullptr; int From = 0; Chooser Choose; const CarPhysics* Skip = nullptr; };

	class PoliceDriver
	{
	public:
		PoliceDriver(CarPhysics& Car, RoadNet& Roads, const Skill& Level, std::function<double()> Random);
		const Input& Drive(double Dt, const std::vector<Person>& List); // call it as often as the car is moved, or every few steps
		void Plan(const std::vector<Person>& List);                      // one look at the road: a new route, a new way through, and how fast to be where
		double Sharp(double A, double B) const;                          // the sharpest bend between two places on the route
		int WayNow() const { return On.I < 0 || !Ahead.Way[size_t(On.I)] ? 1 : Ahead.Way[size_t(On.I)]; }
		double Turned(double Unknown) const { return bAimed ? Turn : Unknown; } // how far the nose points to the right of the road

		const Skill* Level; Goal Aim; Route Ahead; Stop Here; OnRoute On; Input State; double Waits = 9; /* seconds it looks for a gap before it turns round all the same */ bool bCalm = false, bFearless = false; double Want = std::numeric_limits<double>::quiet_NaN(); // fearless: passes others flat out, for the runaways of the tests
		Route::Row R{}, V{}; // the chosen way: metres to the right of the road's middle, and how fast to be, at each point of the route

	private:
		struct Other { double S = 0, R = 0, Vs = 0, Vr = 0, Hl = 0, Hw = 0; bool bSoft = false; };
		struct LegOf { double Sa, L, Ra, D, Ta, Va, Top, Bend, Steer, Vb, Tb, Cost; bool bCrash; };
		static constexpr int Wide = 16, Deep = 10; // most places across the road that are tried, and most gates

		double Hold(double Speed) const { const CarSpec& Q = Car.S; return .94 * Mu * World.Slick() * (Gravity + .8 * (Q.Downforce + Q.RearDownforce * .5) * Speed * Speed / Q.Mass); } // metres per second each second: what the tyres hold sideways, what the brakes and the engine do
		double Stopping(double Speed) const { return std::min(Car.S.Brake * Gravity * 1.1, Hold(Speed) * 1.03); }
		double Pull(double Speed) const { const CarSpec& Q = Car.S; return std::min(Hold(Speed) * (Q.FrontDrive != 0 ? .85 : .62), Watts / (Q.Mass * std::max(Speed, 6.))) - .6 * Q.DragArea * Speed * Speed / Q.Mass - .12; }
		double Fast(double Bend, double Share, double Lean) const; double Nerve(double By) const { return bFearless ? 14 + 45 * std::min(By, 4.) : (6 + (7 + 13 * Level->Grip) * std::min(By, 6.)) * Level->Dare; }
		void Watch(const std::vector<Person>& List); void SetOut(int Way, double Speed); bool Gap(double Speed) const; void Speeds(const Route::Row& Along); void Brakes(); void Search(double S0, double R0, double Slope0, double V0); void Leg(LegOf& L, int Near, bool bSlow) const; void Profile(double V0);
		void Wheel(double Bend, double Speed); bool Free(double Dt, double Speed); bool Blocked(double Nose) const;

		CarPhysics& Car; RoadNet& Roads; const RideMap& World; std::function<double()> Rnd; double Mu = 1, Watts = 0, Hl = 2, Hw = 1; // half its length and width
		std::array<Other, 40> Seen; int Count = 0; Route::Row Cap{}, Bent{}, Px{}, Pz{}, Fair{};
		std::array<double, size_t(Wide * Deep)> Gr{}, Gcost{}, Gt{}, Gv{}, Gslope{}; std::array<int, size_t(Wide * Deep)> Gfrom{}; std::array<int, size_t(Deep)> Gn{}; std::array<double, size_t(Deep)> Gs{}; mutable std::array<int, 40> Close{};
		struct { int N = 0; std::array<double, 16> S{}, R{}; double X = 0, Z = 0; } Old; // the way chosen the last time
		double Wait = 0, Judge = 1, Lap = 0, Judging = 1, Reach = 100, Slow = 1e3, Wish = 0, S0_ = 0, Turn = 0, Away = 0, Rest = 0, Back = 0, Backed = 0, BackTo = 0, TurnTo = 0; bool bLost = false, bTurning = false, bAimed = false;
	};
}
