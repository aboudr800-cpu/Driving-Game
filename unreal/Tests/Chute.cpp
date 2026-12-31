//   compiled with all plain .cpp files; ./chute
// The parachute: does it stop a fast car sooner, keep it straight, stay out of the road, and pack itself again; and is a car without one exactly as before.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include "Race/Chute.h"
#include "UI/Menu.h"
using namespace Ride; static int Checks = 0, Wrong = 0; static void Must(bool B, const std::string& W, double Is = 0, double Of = 0) { Checks++; if (!B) { Wrong++; std::printf("  WRONG %s: %.3f %.3f\n", W.c_str(), Is, Of); } }
struct Flat : Ground { Surface Sample(double, double, double) const override { return {0, true}; } Vec Normal(double, double, double) const override { return {0, 1, 0}; } bool Clear(const RoadSpot&, double, double) const override { return true; } };
int main()
{
	Flat G; for (int Car = 0; Car < int(CarCards().size()); Car++)
	{
		Choices Q; Q.Car = Car; Q.Bays[size_t(Car)].Parts[size_t(Bay::Slot::Tires)] = 2; Must(!HasChute(SpecOf(Q, Car)), "slicks alone bring none"); Q.Bays[size_t(Car)].Parts[size_t(Bay::Slot::Tires)] = 3; const CarSpec S = SpecOf(Q, Car); Must(HasChute(S), "big slicks bring one"); double Runs[2]{}, Most = 0, Aside = 0, Peak = 0, Under = 9; const std::string Id = S.Id;
		for (int K = 0; K < 2; K++)
		{
			CarPhysics C(S, G); C.Launch({0, 0, 0}, 67); Parachute P; Input In; In.Brake = .22; double T = 0, Was = 67; for (; T < 40 && C.Vel.Length() > 8; T += StepTime) { if (K && T > .2 && !P.Out() && P.Now == Parachute::Is::Packed && T < .3) Must(P.Throw(C.Vel.Length()), "it goes"); P.Step(StepTime, C, 0); C.Tug = P.Pull; C.TugAt = P.Hook; C.Step(In); Peak = std::max(Peak, P.Open); if (K) { Most = std::max(Most, (Was - C.Vel.Length()) / StepTime / 9.81); Aside = std::max(Aside, std::abs(C.Pos.X)); if (P.Out() && P.Open > .3) Under = std::min(Under, P.Hook.Y + P.Way.Y * (P.Line + P.Cords) - P.Open * P.Radius); } Was = C.Vel.Length(); } Runs[K] = -C.Pos.Z;
			if (K) { for (double X = 0; X < 25 && P.Out(); X += StepTime) { In.Brake = 0; In.bHandbrake = true; P.Step(StepTime, C, 0); C.Tug = P.Pull; C.TugAt = P.Hook; C.Step(In); } Must(!P.Out(), "it is packed again", P.Far); Must(P.Throw(9) == false, "too slow for it"); }
		}
		std::printf("%-10s from 150 mph to 18: %4.0f m without, %4.0f m with it; %.2f g at most, %.2f m aside, opens to %.2f, %.2f m over the road\n", Id.c_str(), Runs[0], Runs[1], Most, Aside, Peak, Under); Must(Runs[1] < Runs[0] * .8, "it stops sooner", Runs[1], Runs[0]); Must(Most > .8 && Most < 3.5, "as hard as a real one", Most); Must(Aside < 4, "straight, with nobody at the wheel", Aside); Must(Peak < 1.2 && Peak > .95, "full, and not more", Peak); Must(Under > -.05, "never in the road", Under);
	}
	{ CarPhysics C(FindCar("m4")->Fitted({}), G); C.Launch({0, 0, 0}, 60); Parachute P; P.Throw(60); Input In; In.Steer = .15; double Turn = 0; for (double T = 0; T < 6; T += StepTime) { P.Step(StepTime, C, 0); C.Tug = P.Pull; C.TugAt = P.Hook; C.Step(In); Turn = std::max(Turn, std::abs(C.Beta)); } Must(Turn < .5, "a bend with it out does not throw the car round", Turn); P.Cut(); for (double T = 0; T < 8; T += StepTime) { P.Step(StepTime, C, 0); C.Tug = P.Pull; C.Step(In); } Must(!P.Out(), "let go while driving"); }
	std::printf("%d checks, %d wrong\n", Checks, Wrong); return Wrong ? 1 : 0;
}
