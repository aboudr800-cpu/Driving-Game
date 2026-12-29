#include "Wheels/Chassis.h"
#include <algorithm>
#include <cmath>

namespace Ride
{
	const std::vector<ChassisDial>& ChassisDials()
	{
		static const std::vector<ChassisDial> D = {
			{"Springs", "Firm holds the body up and answers at once. Soft rides over bumps and finds grip on rough roads", &AxleSetup::Spring, .5, 2.5, .05},
			{"Bump damping", "How hard the dampers push back as a wheel goes up. Too much and it skips over bumps", &AxleSetup::Bump, .3, 3, .1},
			{"Rebound damping", "How slowly the wheel comes back down. Too little and the car bobs, too much and it packs down", &AxleSetup::Rebound, .3, 3, .1},
			{"Anti-roll bars", "Firm at the front and the nose runs wide. Firm at the rear and the tail comes round", &AxleSetup::Bar, 0, 3, .1},
			{"Rake", "Raises or lowers one end. The height of the whole car is under Ride height", &AxleSetup::Height, -25, 25, 1},
			{"Toe", "In is calm on the straight. Out at the front turns in quicker. In at the rear keeps the tail behind", &AxleSetup::Toe, -.6, .6, .05}};
		return D;
	}
	const std::vector<ChassisCard>& ReadyChassis()
	{
		static const std::vector<ChassisCard> R = {
			{"Factory", "As it left the works", {0, {}}},
			{"Comfort", "Soft and slow, for long roads", {1, {{{.7, .8, .8, .7, 0, .05}, {.7, .8, .85, .7, 0, .10}}}}},
			{"Street", "A little firmer all round", {2, {{{1.25, 1.2, 1.25, 1.3, 0, 0}, {1.25, 1.2, 1.25, 1.2, 0, .10}}}}},
			{"Track", "Flat through corners, sharp to answer", {3, {{{1.9, 1.5, 1.7, 1.8, -4, -.10}, {1.8, 1.5, 1.7, 1.6, 2, .15}}}}},
			{"Drift", "Stiff at the back, eager at the front", {4, {{{1.35, 1.2, 1.2, .8, 0, -.30}, {1.75, 1.4, 1.3, 2.2, 0, 0}}}}},
			{"Drag", "Squats and hooks up", {5, {{{.8, .8, .5, .4, 0, 0}, {1.1, 1.8, 1.2, 1.5, -6, .05}}}}},
			{"Rough road", "Long, supple travel", {6, {{{.65, 1.1, 1.2, .4, 12, 0}, {.65, 1.1, 1.2, .5, 12, .10}}}}}};
		return R;
	}
	void Fit(CarSpec& S, const Chassis& C) { for (size_t E = 0; E < 2; E++) { const AxleSetup& A = C.At[E]; S.Springs[E] = {A.Spring, A.Bump, A.Rebound, A.Bar, A.Height / 1000, A.Toe * Pi / 180}; } }

	// The same sums as CarPhysics::Step has: K for one wheel, a damper of .42 of what just stops it, bars of .4 K.
	static double Stiff(const CarSpec& S) { const double W = 2 * Pi * S.Ride; return S.Mass * W * W / 4; }
	double DamperForce(const CarSpec& S, int E, double V) { const double K = Stiff(S), D = 2 * .42 * std::sqrt(K * S.Mass / 4); return D * V * (V > 0 ? .8 * S.Springs[size_t(E)].Bump : 1.1 * S.Springs[size_t(E)].Rebound); }
	ChassisFigures ChassisOf(const CarSpec& S)
	{
		ChassisFigures F; const double K = Stiff(S); std::array<double, 2> Up{}; for (size_t E = 0; E < 2; E++) { const SpringsNow& P = S.Springs[E]; F.Hertz[E] = S.Ride * std::sqrt(P.Spring); F.Rate[E] = K * P.Spring / 1000; F.InHalf[E] = .42 * .8 * P.Bump / std::sqrt(P.Spring); F.InRise[E] = .42 * 1.1 * P.Rebound / std::sqrt(P.Spring); const double T = (S.Tracks[E] != 0 ? S.Tracks[E] : S.Track) / 2; Up[E] = 2 * T * T * (K * P.Spring + 2 * K * .4 * P.Bar); } // newton metres for a radian of lean
		F.Roll = S.Mass * Gravity * S.CgHeight / (Up[0] + Up[1]) * 180 / Pi; F.Front = Up[0] / (Up[0] + Up[1]); const double T0 = S.Tracks[0] != 0 ? S.Tracks[0] : S.Track, T1 = S.Tracks[1] != 0 ? S.Tracks[1] : S.Track, Was = T0 * T0 / (T0 * T0 + T1 * T1);
		F.Balance = Clamp((F.Front - Was) * 4 + (S.Springs[0].Toe + S.Springs[1].Toe) * 180 / Pi * .7, -1, 1); return F;
	}
	std::vector<double> Settles(const CarSpec& S, int E, int Many, double Every)
	{
		const SpringsNow& P = S.Springs[size_t(E)]; const double K = Stiff(S) * P.Spring, M = S.Mass / 4; double Y = 0, V = 0; std::vector<double> O; O.reserve(size_t(Many)); const int N = 12; const double H = Every / N; for (int I = 0; I < Many; I++) { O.push_back(Y); for (int J = 0; J < N; J++) { V += (K * (1 - Y) + DamperForce(S, E, -V)) / M * H; Y += V * H; } } return O;
	}

	double Shaker::Lasts(int M) { return M == Rest ? 1 : M == Bump ? 3.2 : M == Sweep ? 6 : 3.6; }
	double Shaker::Post(bool bFront, bool bRight) const
	{
		const auto Hill = [](double T, double Long, double High) { return T <= 0 || T >= Long ? 0 : High * .5 * (1 - std::cos(2 * Pi * T / Long)); };
		switch (Does)
		{
			case Bump: return Hill(Time - (bFront ? .35 : .65), .22, .055) + Hill(Time - (bFront ? 1.75 : 2.05), .34, bRight ? 0 : .06); // over a ridge with both wheels, then with the left ones
			case Sweep: { const double F = .5 + Time * .62; return .014 * std::sin(2 * Pi * (.5 * Time + .31 * Time * Time)) * Clamp(Time * 2, 0, 1) * Clamp((6 - Time) * 2, 0, 1) * (F > 0 ? 1 : 0); } // up and down, faster and faster
			case Lean: return (bRight ? 1 : -1) * .035 * std::sin(2 * Pi * .7 * Time) * Clamp(Time * 2, 0, 1) * Clamp((3.6 - Time) * 2, 0, 1);
			case Twist: return (bRight == bFront ? 1 : -1) * .03 * std::sin(2 * Pi * .6 * Time) * Clamp(Time * 2, 0, 1) * Clamp((3.6 - Time) * 2, 0, 1);
			default: return 0;
		}
	}
	ShakerRig::ShakerRig(const CarSpec& S) : Car(std::make_unique<CarPhysics>(S, Posts)) { Car->PutAt({0, 0, 0}); Posts.Does = Shaker::Rest; Input Still; Still.bHandbrake = true; for (int K = 0; K < 480; K++) Car->Step(Still); Weight = std::max(1., Car->Wheels[0].Load); }
	void ShakerRig::Step(double Seconds)
	{
		Input Still; Still.bHandbrake = true; Left += std::min(Seconds, .1); while (Left >= StepTime) { Left -= StepTime; Posts.Time += StepTime; if (Posts.Time > Shaker::Lasts(Posts.Does)) { Posts.Time = 0; Posts.Does = Posts.Does + 1 >= Shaker::Many ? int(Shaker::Bump) : Posts.Does + 1; }
			Car->Step(Still); if ((Shown += StepTime) >= 1 / 60.) { Shown -= 1 / 60.; const WheelState& W = Car->Wheels[0]; Trace.push_back({float(Posts.Post(true, false)), float(Heave() + PitchNow() * -W.Z + LeanNow() * W.X), float(W.Load / Weight)}); if (Trace.size() > 240) Trace.erase(Trace.begin()); } }
	}
}
