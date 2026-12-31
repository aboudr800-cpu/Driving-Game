// Drives the C++ cars through the inputs match_driving.mjs wrote, and writes down where they went.
#include <cstdio>
#include <fstream>
#include <iostream>
#include <string>
#include "../Source/ForARide/Driving/CarPhysics.h"
#include "../Source/ForARide/Wheels/Handling.h"
using namespace Ride;

// 0: endless flat tarmac. 1: rolling hills with patches of dirt. 2: a walled lane with a pillar and the end of a barrier in it. The same as in match_driving.mjs.
struct TestGround : Ground
{
	int Kind = 0;
	double High(double X, double Z) const { return Kind == 1 ? 9 * Noise(X / 61, Z / 61) + .5 * Noise(X / 11, Z / 11) : 0; }
	Surface Sample(double X, double Z, double) const override { return {High(X, Z), Kind != 1 || Noise(X / 40 + 9, Z / 40) < .56}; }
	Vec Normal(double X, double Z, double) const override { if (Kind != 1) return {0, 1, 0}; const double E = .35; return Vec{-(High(X + E, Z) - High(X - E, Z)) / (2 * E), 1, -(High(X, Z + E) - High(X, Z - E)) / (2 * E)}.Unit(); }
	double Slick() const override { return Kind == 1 ? .9 : 1; }
	RoadSpot Road(double X, double, double) const override { RoadSpot R; if (Kind == 2) R.Lat = X; return R; }
	std::optional<int> Side(double X, double, double) const override { if (Kind != 2) return std::nullopt; return X < 0 ? -1 : 1; }
	Barrier RailAt(double X, double, std::optional<int>, double) const override { if (Kind != 2 || std::abs(X) < 6) return {}; return {std::abs(X) - 6, X > 0 ? -1.0 : 1.0, 0}; }
	std::optional<Post> Stub(double, double Z, double) const override { if (Kind != 2) return std::nullopt; return Post{2.5, std::floor(Z / 90 + .5) * 90 + 30, .3}; }
	bool Solids(double, double Z, double, std::vector<Solid>& Out, double) const override { if (Kind != 2) return false; const double M = std::floor(Z / 90 + .5) * 90; Out.push_back({-3, M, .8, .6, 1.2, .5}); return true; }
	bool Clear(const RoadSpot&, double Out, double) const override { return Kind == 2 ? false : Out > Median + 1e9; }
};

int main(int Count, char** Names)
{
	if (Count < 3) return 2;
	std::ifstream In(Names[1]); std::ofstream Out(Names[2]); Out.precision(17); int Runs; In >> Runs;
	for (int Run = 0; Run < Runs; Run++)
	{
		int Car, Kind, Manual, Assists, Wheel, Steps, B[9]; double Speed; Mods M; Tune T; RealWheel W; In >> Car >> M.Engine; for (int& X : B) In >> X;
		M.bExhaust = B[0]; M.bWing = B[1]; M.bWide = B[2]; M.bLowered = B[3]; M.bWheels = B[4]; M.bSplitter = B[5]; M.bSkirts = B[6]; M.bHood = B[7]; M.bRoof = B[8];
		int Shod; FitWith With; RimSet Rims; In >> M.Ride >> With.Kit >> Shod; With.bWide = M.bWide; With.bLowered = M.bLowered; for (RimEnd& E : Rims.End) { int K; In >> E.Size >> E.Width >> E.Concave >> E.Spacing >> E.Camber >> E.Stretch >> K; E.Kind = Tire(K); }
		int Strict, Donuts; In >> Kind >> Manual >> Assists >> Wheel >> W.Help >> W.Catch >> W.TractionControl >> W.AntiLock >> Strict >> Donuts >> T.Grip >> T.Drift >> T.Steering >> T.Stiffness >> T.Power >> T.Realism >> T.Snap >> Speed >> Steps; W.bStrict = Strict; W.bDonuts = Donuts;
		TestGround G; G.Kind = Kind; CarPhysics C(FittedOut(Cars()[size_t(Car)], M, Shod ? &Rims : nullptr, With), G, T); C.bManual = Manual; C.bAssists = Assists; C.Launch({1, 0, 0}, Speed); Input I; if (Wheel) I.Wheel = W; int Left = 0;
		for (int S = 0; S < Steps; S++)
		{
			if (!Left) { int Hand, Way, Gate; In >> Left >> I.Steer >> I.Throttle >> I.Brake >> Hand >> I.Clutch >> Way >> Gate; I.bHandbrake = Hand; if (Gate < 0) I.Gate.reset(); else I.Gate = Gate; if (Way) C.ShiftBy(Way); }
			Left--; C.Step(I); if (S % 60 == 59) Out << C.Pos.X << ' ' << C.Pos.Y << ' ' << C.Pos.Z << ' ' << C.Rot.X << ' ' << C.Rot.Y << ' ' << C.Rot.Z << ' ' << C.Rot.W << ' ' << C.Speed() << ' ' << C.EngineRpm << ' ' << C.Gear << ' ' << C.Steer << ' ' << C.Donut << ' ' << C.Drifting << ' ' << C.Column << ' ' << C.Hit << ' ' << C.Wheels[2].Omega << ' ' << C.Facing << ' ' << C.SlideSound << '\n';
		}
	}
}
