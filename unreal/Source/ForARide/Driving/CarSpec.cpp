#include "CarSpec.h"
#include "RideMath.h"

namespace Ride
{
	double Curve::At(double X) const
	{
		if (X <= Points.front()[0]) return Points.front()[1];
		for (size_t I = 1; I < Points.size(); I++) if (X <= Points[I][0]) { const Pair &A = Points[I - 1], &B = Points[I]; return A[1] + (B[1] - A[1]) * (X - A[0]) / (B[0] - A[0]); }
		return Points.back()[1];
	}

	std::vector<Pair> CarSpec::Hull() const
	{
		const double Back = Wheelbase * (FrontWeight - .5); std::vector<Pair> Out;
		for (const Pair& P : HalfOutline) Out.push_back({P[0], P[1] + Back});
		for (size_t I = HalfOutline.size(); I-- > 0;) if (HalfOutline[I][0] > .001) Out.push_back({-HalfOutline[I][0], HalfOutline[I][1] + Back});
		return Out;
	}

	double CarSpec::Horsepower() const { double Most = 0; for (const Pair& P : Pull.Points) Most = std::max(Most, P[0] * P[1] * Torque * 2 * Pi / 60); return std::floor(Most / 745.7 + .5); }

	CarSpec CarSpec::Fitted(const Mods& Parts) const
	{
		CarSpec S = *this; S.SoundLoud = SoundGain; S.WheelInertia = 1.6; S.RearDownforce = 0; S.Drop = 0;
		const bool bBig = Parts.Engine > 3 && Big; S.Torque *= Tuning[size_t(std::min(Parts.Engine, 3))];
		if (bBig) { S.Torque = Big->Torque; S.Pull = Big->Pull; S.Redline = Big->Redline; }
		if (Parts.Engine > 2) { S.Mass -= 45; S.ShiftTime *= .75; } // race tune: stripped out, and quicker gears
		// Power alone would only spin the tyres: each step also brings some that bite when pulling straight, a cleaner floor, and a top gear long enough for the new top speed.
		const int Step = std::min(3, Parts.Engine); S.Grip *= 1 + .02 * Step; S.Bite = .07 * Step; S.DragArea *= 1 - .05 * Step;
		S.SoundWhistle *= 1 + std::min(2, Parts.Engine) * .5; S.SoundLoud += Parts.Engine * .06;
		if (Parts.bExhaust) { S.Torque *= 1.03; S.SoundLoud *= 1.35; S.SoundBright *= 1.4; S.SoundPops = 1; }
		if (Parts.bWing) { S.RearDownforce = 1.1; S.DragArea += .07; }
		if (Parts.bWide) { S.Track += .06; S.Width += .08; S.Grip *= 1.05; S.DragArea += .02; S.Mass += 10; }
		if (Parts.bLowered) { S.CgHeight -= .04; S.Drop = .035; S.Ride *= 1.2; }
		if (Parts.Ride != 0) { const double Down = -Parts.Ride / 35; S.CgHeight -= .04 * Down; S.Drop += .035 * Down; if (Down > 0) S.Ride *= 1 + .2 * Down; } // a car set lower needs firmer springs, as they have less room to work in
		if (Parts.bWheels) { S.WheelInertia = 1.05; S.Mass -= 18; S.Grip *= 1.01; }
		if (Parts.bSplitter) { S.Downforce += .22; S.DragArea += .012; }
		if (Parts.bSkirts) { S.Downforce += .12; S.DragArea += .006; }
		if (Parts.Kit) { const KitWeight& K = *Parts.Kit; S.Width += K.Width; S.Grip *= K.Grip; S.Mass += K.Mass; S.DragArea += K.DragArea; S.Downforce += K.Downforce; S.RearDownforce = K.RearDownforce; S.Nose = K.Nose; S.Track += K.Track;
			if (K.bTurbos) // they need revs to get going, and then push much harder than the engine breathes by itself; with so much power the gears can be longer. An engine that has been built further keeps its own shape under it
			{
				const std::vector<std::array<double, 2>> Push = {{1000, .33}, {2500, .47}, {3500, .76}, {4500, .97}, {5500, 1}, {7000, 1}, {8000, .95}, {8600, .85}}; const CarSpec* Came = FindCar(Id); S.bTurbos = true; S.Torque *= 1.6; S.Final *= .9; S.SoundPops = 1;
				if (!Came || Came->Pull.Points == S.Pull.Points) S.Pull.Points = Push; else { Curve All; All.Points = Push; double Most = 0; for (auto& P : S.Pull.Points) { P[1] *= All.At(P[0]) / std::max(.1, Came->Pull.At(P[0])); Most = std::max(Most, P[1]); } if (Most > 0) { for (auto& P : S.Pull.Points) P[1] /= Most; S.Torque *= Most; } }
			}
		}
		if (Parts.bHood) S.Mass -= 8;
		if (Parts.bRoof && Id != "svj" && Id != "gtd") { S.Mass -= 6; S.CgHeight -= .004; } // the first is open on top, and the other's is carbon as it comes
		const bool bDrift = bBig && Big->bDrift;
		if (bDrift) // a drift car: sticky tyres to carry speed through the slide, much more steering lock, both rear wheels turning together
		{
			S.Bite = .04; S.Grip *= 1.03; S.RearGrip *= 1.21; S.SteerLock = .98; S.DiffLock = 1400; S.Slide = .22; S.Mass -= 40; S.WheelInertia *= .9; S.CgHeight -= .02; S.ShiftTime = .09;
		}
		if (Step)
		{
			const double Watts = S.Horsepower() * 745.7, Top = std::min(bDrift ? 92.0 : 999.0, std::cbrt(Watts * .94 / (.6 * S.DragArea))), Longer = std::min(1.0, S.Redline * .97 * Pi / 30 * S.WheelRadius / (Top * S.Gears.back() * S.Final));
			const double N = double(S.Gears.size() - 1); for (size_t I = 0; I < S.Gears.size(); I++) S.Gears[I] *= std::pow(Longer, double(I) / N);
		}
		return S;
	}

	const std::vector<CarSpec>& Cars()
	{
		static const std::vector<CarSpec> List = [] { std::vector<CarSpec> L;
#include "Cars.inc"
#include "PrizeCars.inc"
			return L; }();
		return List;
	}
	size_t CarsForAll() { static const size_t N = [] { size_t K = 0; while (K < Cars().size() && !Cars()[K].bPrize) K++; return K; }(); return N; }
	const CarSpec* FindCar(const std::string& Id) { for (const CarSpec& C : Cars()) if (C.Id == Id) return &C; return nullptr; }
}
