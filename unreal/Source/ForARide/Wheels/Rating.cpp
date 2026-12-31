#include "Wheels/Rating.h"
#include "Driving/CarPhysics.h"

namespace Ride
{
	namespace
	{
		struct FlatRoad : Ground // dry, level and without end
		{
			Surface Sample(double, double, double) const override { return {0, true}; }
			Vec Normal(double, double, double) const override { return {0, 1, 0}; }
			double Slick() const override { return 1; }
			RoadSpot Road(double, double, double) const override { return {}; }
			std::optional<int> Side(double, double, double) const override { return std::nullopt; }
			Barrier RailAt(double, double, std::optional<int>, double) const override { return {}; }
			std::optional<Post> Stub(double, double, double) const override { return std::nullopt; }
			bool Solids(double, double, double, std::vector<Solid>&, double) const override { return false; }
			bool Clear(const RoadSpot&, double, double) const override { return false; }
		};
	}

	// The fastest at which some gear still pushes harder than air and road hold back. Unreal/Tests/Rating.cpp holds it against the car driven flat out.
	double TopSpeed(const CarSpec& S)
	{
		const double Tail = S.WheelRadius * (S.Tires[1].Size + (S.Tires[0].Size - S.Tires[1].Size) * S.FrontDrive);
		for (double V = 190; V > 20; V -= .1)
		{
			const double Held = .6 * S.DragArea * V * V + S.Mass * .012 * Gravity, Down = V * V, Load = (1 - S.FrontWeight) * (S.Mass * Gravity + S.Downforce * Down) + S.RearDownforce * Down;
			const double Slip = .11 * Held * (1 - S.FrontDrive) / (1.5 * S.Grip * .91 * S.RearGrip * Load); // tyres that push always turn a little faster than the road goes by
			for (double G : S.Gears) { const double Rpm = V * (1 + Slip) / Tail * G * S.Final * 30 / Pi; if (Rpm < S.Redline && S.Pull.At(Rpm) * S.Torque * G * S.Final * .9 / Tail > Held) return V; }
		}
		return 0;
	}

	double ToSixty(const CarSpec& S)
	{
		const FlatRoad Road; CarPhysics C(S, Road); Input In; In.Throttle = 1; int N = 0; while (C.Vel.Length() < 26.82 && N < 15 / StepTime) { C.Step(In); N++; } return N * StepTime;
	}

	Rated RatedOf(const CarSpec& S)
	{
		const TireNow &F = S.Tires[0], &R = S.Tires[1]; const auto Turn = [](const TireNow& T) { return T.Lat * T.Even * (.82 * T.Outer + .18 * T.Inner); }; const auto Bar = [](double X) { return Clamp(X, 0, 1); };
		const double Side = std::min(Turn(F), Turn(R)), Away = S.FrontDrive * F.Long * F.Pull + (1 - S.FrontDrive) * R.Long * R.Pull, Stop = .65 * F.Long + .35 * R.Long; // the present tyres next to those it came with
		Rated O; O.Power = S.Horsepower(); O.Weight = S.Mass; O.Top = TopSpeed(S); O.Sixty = ToSixty(S);
		const double Ton = O.Power / (S.Mass / 1000), Hold = S.Grip * Side + (S.Downforce + S.RearDownforce * .4) * .06 + S.Drop * 1.2, Pull = (S.FrontDrive != 0 ? .9 : .72) * S.Grip * Away * (1 + S.Bite);
		const double Raw = 400 + 190 * std::log(Ton / 60) + (Hold - 1.3) * 160; O.Score = int(std::floor(std::max(100., Raw > 940 ? 940 + 59 * (1 - std::exp((940 - Raw) / 59)) : Raw) + .5)); O.Class = Raw > 980 ? "X" : O.Score > 900 ? "S2" : O.Score > 800 ? "S1" : O.Score > 700 ? "A" : O.Score > 600 ? "B" : "C";
		O.Bars = {Bar(O.Top * 2.23694 / 330), Bar(std::log(Ton / 90) / 2.7), Bar((Pull - .6) / 1.1), Bar((Hold - 1) / .75), Bar((S.Brake * S.Grip * Stop - .9) / 1.1)}; return O;
	}
}
