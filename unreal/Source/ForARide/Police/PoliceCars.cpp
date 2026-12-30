#include "PoliceCars.h"
#include "../Wheels/Rating.h"
#include <cmath>

namespace Ride
{
	const PoliceCar& PoliceCarOf(PoliceKind Kind)
	{
		static const std::vector<PoliceCar> List = []
		{
			const auto Body = [](const char* Id) { return FindCar(Id)->Fitted({}); }; // what is not said here comes from this car
			CarSpec E = Body("m4"); E.Id = "explorer"; E.Name = "Ford Explorer Police Interceptor Utility"; E.Column = 0; E.Eye = {-.469, 1.453, -.219}; E.SoundBright = 1.05; E.SoundWhistle = 0; E.SoundGain = E.SoundLoud = 1; E.SoundPops = 0;
			E.Mass = 2130; E.Wheelbase = 3.025; E.Track = 1.69; E.FrontWeight = .53; E.CgHeight = .62; E.Length = 5.27; E.Width = 2; E.Height = 1.78; E.WheelRadius = .396; E.Nose = .2;
			E.Torque = 353; E.Pull.Points = {{700, .66}, {1500, .82}, {2500, .93}, {4000, 1}, {5000, .97}, {6500, .88}, {6600, .8}}; E.Idle = 700; E.Redline = 6600; E.Gears = {4.7, 2.99, 2.15, 1.77, 1.52, 1.28, 1, .85, .69, .64}; E.Reverse = 4.87; E.Final = 3.73; E.ShiftTime = .2;
			E.FrontDrive = .35; E.DiffLock = 200; E.DragArea = 1.12; E.Downforce = .1; E.Grip = 1.02; E.RearGrip = 1.06; E.Ride = 1.4; E.Brake = 1.02; E.SteerLock = .62;
			E.HalfOutline = {{0.384, -2.546}, {0.877, -2.083}, {0.969, -1.317}, {0.967, 1.209}, {0.952, 1.932}, {0.783, 2.516}, {0.39, 2.628}, {0.0, 2.656}};

			CarSpec C = Body("gtd"); C.Id = "charger"; C.Name = "Dodge Charger SRT Hellcat"; C.Column = 0; C.Eye = {-.387, 1.143, .268}; C.SoundBright = 1.1; C.SoundWhistle = 0; C.SoundGain = C.SoundLoud = 1.05; C.SoundPops = .4;
			C.Mass = 2075; C.Wheelbase = 3.058; C.Track = 1.62; C.FrontWeight = .55; C.CgHeight = .54; C.Length = 5.27; C.Width = 2.03; C.Height = 1.51; C.WheelRadius = .367; C.Nose = .13;
			C.Torque = 900; C.Pull.Points = {{700, .5}, {2000, .78}, {3500, .93}, {4800, 1}, {6000, .94}, {6200, .88}}; C.Idle = 700; C.Redline = 6200; C.Gears = {4.71, 3.14, 2.1, 1.67, 1.29, 1, .84, .67}; C.Reverse = 3.3; C.Final = 2.62; C.ShiftTime = .14;
			C.FrontDrive = 0; C.DiffLock = 400; C.DragArea = .86; C.Downforce = .3; C.Grip = 1.2; C.RearGrip = 1.14; C.Bite = .2; C.Ride = 1.55; C.Brake = 1.2; C.SteerLock = .62;
			C.HalfOutline = {{0.372, -2.572}, {0.832, -2.15}, {0.928, -1.951}, {0.974, -1.425}, {0.98, 1.391}, {0.858, 2.278}, {0.627, 2.555}, {0.0, 2.635}};

			CarSpec V = Body("mclaren"); V.Id = "viper"; V.Name = "SRT Viper GTS"; V.Column = 0; V.Eye = {-.382, .99, .563}; V.SoundBright = 1.1; V.SoundWhistle = 0; V.SoundGain = V.SoundLoud = 1; V.SoundPops = .6;
			V.Mass = 1535; V.Wheelbase = 2.51; V.Track = 1.6; V.FrontWeight = .5; V.CgHeight = .44; V.Length = 4.44; V.Width = 1.94; V.Height = 1.3; V.WheelRadius = .346; V.Nose = .12;
			V.Torque = 814; V.Pull.Points = {{800, .62}, {2000, .82}, {3500, .93}, {5000, 1}, {6200, .91}, {6500, .84}}; V.Idle = 800; V.Redline = 6500; V.Gears = {2.26, 1.58, 1.19, 1, .77, .63}; V.Reverse = 2.9; V.Final = 3.55; V.ShiftTime = .16;
			V.FrontDrive = 0; V.DiffLock = 480; V.DragArea = .8; V.Downforce = 1.2; V.Grip = 1.42; V.RearGrip = 1.13; V.Ride = 1.95; V.Brake = 1.42; V.SteerLock = .6;
			V.HalfOutline = {{0.0, -2.107}, {0.745, -1.907}, {0.905, -1.572}, {0.93, 0.693}, {0.903, 1.604}, {0.805, 1.966}, {0.597, 2.146}, {0.0, 2.263}};

			std::vector<PoliceCar> L; for (CarSpec* S : {&E, &C, &V}) S->Big.reset();
			L.push_back({PoliceKind::Explorer, "explorer", {1, 1}, E}); L.push_back({PoliceKind::Charger, "trackhawk", {1.08, .97}, C}); L.push_back({PoliceKind::Viper, "viper", {1, 1}, V}); return L;
		}();
		return List[size_t(Kind) < List.size() ? size_t(Kind) : 1];
	}

	CarSpec Dispatch(const PoliceCar& Base, const CarSpec& Player, const Tune& Set, const Skill& Level)
	{
		const auto Best = [](const CarSpec& Q) { return std::min(Q.Tires[0].Lat * Q.Tires[0].Outer, Q.Tires[1].Lat * Q.Tires[1].Outer) * Q.Grip; };
		CarSpec S = Base.Spec; const Edge& E = Base.Extra; const double Ton = Player.Horsepower() * Set.Power / Player.Mass;
		S.Torque *= Clamp(Ton * Level.Power * E.Power * S.Mass / S.Horsepower(), .15, 14); S.Grip = Clamp(Best(Player) * Set.Grip * Level.Tires * E.Tires, .9, 2.4); S.Tires = {}; S.Bite = std::max(Base.Spec.Bite, Player.Bite);
		S.Brake = std::max(S.Brake, Player.Brake * Level.Tires * E.Tires); S.Downforce = std::max(S.Downforce, Player.Downforce * Level.Tires * E.Tires); S.RearDownforce = Player.RearDownforce;
		// As fast as the player's car and a little more: the air holds it back just that much. Its gears are long enough for that, and for the extra power it gets when it has fallen behind.
		const double Top = TopSpeed(Player) * std::cbrt(Set.Power) * Level.Top; S.DragArea = Clamp(S.Horsepower() * 745.7 * .94 / (.6 * Top * Top * Top), .15, 6);
		const double Long = S.Redline * .97 * Pi / 30 * S.WheelRadius / (Top * 1.12 * S.Gears.back() * S.Final), N = double(S.Gears.size() - 1);
		if (Long < 1) for (size_t I = 0; I < S.Gears.size(); I++) S.Gears[I] *= std::pow(Long, double(I) / N);
		for (int K = 0; K < 2; K++) { const double Is = TopSpeed(S) / Top; S.DragArea = Clamp(S.DragArea * Is * Is * Is, .15, 6); } // the tyres' rolling takes its share too
		return S;
	}
}
