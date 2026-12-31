// Does every dial of the suspension do to the car what it says? Driven on an endless plain and shaken on the rig, outside Unreal.
//   g++ -std=c++20 -O2 -ffp-contract=off -Iunreal/Source/ForARide unreal/Tests/Chassis.cpp <Driving, Wheels> -o chassis && ./chassis
#include <cstdio>
#include "Wheels/Chassis.h"
using namespace Ride;
static int Wrong = 0, Checks = 0; static void Must(bool B, const char* What, double V = 0, double W = 0) { Checks++; if (!B) { Wrong++; std::printf("  WRONG %s: %.4g %.4g\n", What, V, W); } }
struct Plain : Ground { double Rough = 0; Surface Sample(double X, double Z, double) const override { return {Rough * (std::sin(X * 1.7) + std::sin(Z * 2.3 + X)), true}; } Vec Normal(double, double, double) const override { return {0, 1, 0}; } };
struct Drove { double Yaw = 0, Lean = 0, Nose = 0, Skip = 0, High = 0; };
// Round a wide bend at a steady speed: how quickly it turns, how far it leans; and over a rough plain, how often a wheel leaves it.
static Drove Go(const CarSpec& S, double Speed, double Steer, double Rough)
{
	Plain P; P.Rough = Rough; Tune T; T.Realism = 1; T.Drift = 0; CarPhysics C(S, P, T); C.Launch({0, 0, 0}, Speed); Drove D; int N = 0; for (int K = 0; K < 240 * 9; K++) { Input In; In.Steer = Steer * Clamp(K / 240., 0, 1); In.Throttle = Clamp((Speed - C.Speed()) * .6 + .12, 0, .7); C.Step(In); if (K > 240 * 5) { N++; D.Yaw += std::abs(C.Ang.Y); D.Lean += std::abs(std::asin(Clamp(C.Right.Y, -1, 1))) * 180 / Pi; D.Nose += std::asin(Clamp(C.Fwd.Y, -1, 1)) * 180 / Pi; D.High += C.Pos.Y; for (const WheelState& W : C.Wheels) D.Skip += !W.bGrounded || W.Load < 400; } }
	D.Yaw /= N; D.Lean /= N; D.Nose /= N; D.Skip /= N * 4.; D.High /= N; return D;
}
int main()
{
	for (const char* Id : {"gt2rs", "m4", "trackhawk"})
	{
		const CarSpec& Own = *FindCar(Id); const auto With = [&Own](auto Change) { Chassis C; Change(C); CarSpec S = Own; Fit(S, C); return S; }; const Drove Was = Go(Own, 30, .5, 0); const ChassisFigures F0 = ChassisOf(Own);
		const auto Both = [](double AxleSetup::* M, double V) { return [M, V](Chassis& C) { C.At[0].*M = V; C.At[1].*M = V; }; }; const auto One = [](int E, double AxleSetup::* M, double V) { return [E, M, V](Chassis& C) { C.At[size_t(E)].*M = V; }; };
		{ const Drove D = Go(With([](Chassis&) {}), 30, .5, 0); Must(D.Yaw == Was.Yaw && D.Lean == Was.Lean, "the factory's setup changes nothing", D.Yaw, Was.Yaw); }
		const Drove Firm = Go(With(Both(&AxleSetup::Spring, 2)), 30, .5, 0), Soft = Go(With(Both(&AxleSetup::Spring, .6)), 30, .5, 0); Must(Firm.Lean < Was.Lean * .85 && Soft.Lean > Was.Lean * 1.1, "firm springs lean less", Firm.Lean, Soft.Lean); Must(ChassisOf(With(Both(&AxleSetup::Spring, 2))).Roll < F0.Roll, "and the figures say so");
		const Drove BarF = Go(With(One(0, &AxleSetup::Bar, 3)), 32, .6, 0), BarR = Go(With(One(1, &AxleSetup::Bar, 3)), 32, .6, 0); Must(BarF.Yaw < BarR.Yaw * .995, "a firm bar in front runs wide, one at the back turns more", BarF.Yaw, BarR.Yaw); Must(ChassisOf(With(One(0, &AxleSetup::Bar, 3))).Balance > .05 && ChassisOf(With(One(1, &AxleSetup::Bar, 3))).Balance < -.05, "and the figures say so");
		const Drove Up = Go(With(One(0, &AxleSetup::Height, 20)), 30, 0, 0), Down = Go(With(One(0, &AxleSetup::Height, -20)), 30, 0, 0), Even = Go(Own, 30, 0, 0); Must(Up.Nose > Even.Nose + .05 && Down.Nose < Even.Nose - .05 && Up.Nose - Down.Nose > .35, "the nose goes up and down", Up.Nose - Even.Nose, Even.Nose - Down.Nose);
		const Drove Out = Go(With(One(0, &AxleSetup::Toe, -.5)), 30, .5, 0), In = Go(With(One(1, &AxleSetup::Toe, .5)), 30, .5, 0); Must(std::abs(Out.Yaw - Was.Yaw) > 1e-4 && std::abs(In.Yaw - Was.Yaw) > 1e-4, "toe is felt", Out.Yaw - Was.Yaw, In.Yaw - Was.Yaw);
		const auto Settle = [&](double B, double R) { ShakerRig Rig(With([B, R](Chassis& C) { for (AxleSetup& A : C.At) A.Bump = B, A.Rebound = R; })); Rig.Posts.Does = Shaker::Bump; Rig.Posts.Time = 0; double After = 0, Most = 0; for (int K = 0; K < 240 * 3; K++) { Rig.Step(StepTime); const double T = Rig.Posts.Time; Most = std::max(Most, std::abs(Rig.Heave())); if (T > 1.0 && T < 1.7) After = std::max(After, std::abs(Rig.Heave())); } Must(Most > .004 && Most < .12, "the rig shakes it", Most); return After; };
		const double Loose = Settle(.3, .3), Tight = Settle(1.6, 1.8); Must(Loose > Tight * 1.3, "weak dampers let it bob", Loose * 1000, Tight * 1000);
		const Drove RSoft = Go(With(Both(&AxleSetup::Spring, .65)), 30, .3, .012), RHard = Go(With([](Chassis& C) { for (AxleSetup& A : C.At) A.Spring = 2.5, A.Bump = 2.6, A.Rebound = 3; }), 30, .3, .012); Must(RHard.Skip > RSoft.Skip, "a hard car skips over a rough road", RHard.Skip, RSoft.Skip);
		for (const ChassisCard& C : ReadyChassis()) { CarSpec S = Own; Fit(S, C.Is); const Drove D = Go(S, 30, .5, .004); const ChassisFigures F = ChassisOf(S); Must(std::isfinite(D.Yaw) && D.Yaw > .05 && D.Lean < 12, C.Name, D.Yaw, D.Lean); const std::vector<double> Y = Settles(S, 0, 120, 1 / 60.); Must(std::abs(Y.back() - 1) < .12, "it comes to rest", Y.back()); if (Id[0] == 'g') std::printf("%-10s %.2f/%.2f Hz, %.0f/%.0f N/mm, leans %.2f deg/g, front %.0f%%, balance %+.2f; turns %.4f rad/s\n", C.Name, F.Hertz[0], F.Hertz[1], F.Rate[0], F.Rate[1], F.Roll, F.Front * 100, F.Balance, D.Yaw); }
	}
	std::printf("%d checks, %d wrong\n", Checks, Wrong); return Wrong ? 1 : 0;
}
