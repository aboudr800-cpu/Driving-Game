#include "Wheels/Handling.h"
#include <algorithm>
#include <cmath>

namespace Ride
{
	static constexpr double Pi_ = 3.14159265358979323846;
	static double Hold(double X, double A, double B) { return std::max(A, std::min(B, X)); }
	static double Curve_(double R, double Slide, double Sharp) { const double Q = .45 * Sharp * (R - 1); return R < 1 ? 1.5 * R - .5 * R * R * R : Slide + (1 - Slide) / (1 + Q * Q); }

	// The five kinds of tyre, next to a good summer road tyre.
	//   Lat, Long   hold sideways, and forwards and backwards    Pull   what comes on top of that when it is driving the car, in a straight line on a dry road
	//   Slip, Grab  the slip angle, and the wheelspin, at which it holds best    Slide  what is left of its hold once it really slides, and Sharp how soon it gets there
	//   Sense       how much it minds being loaded unevenly      Relax  how far it rolls before it answers    Trail  how strongly it turns the steering back, and Late how far into a slide it goes on doing so
	//   Wet, Dirt   what rain takes on top of what it takes from a road tyre, and what is left on grass       Best, Gain  the camber it corners best with, in degrees, and how much there is to win
	//   Tram        how readily it follows the grooves of the road           Harsh, Mass  how much of a bump it passes on, and what it weighs
	struct Compound { double Lat, Long, Pull, Slip, Grab, Slide, Sharp, Sense, Relax, Trail, Late, Wet, Dirt, Best, Gain, Tram, Harsh, Mass; };
	static constexpr Compound Kinds[] = {
		{1, 1, 1, 1, 1, .84, 1, 1, 1, 1, 1, 0, 1, 2.8, .045, 0, 1, 1}, {1.1, 1.1, 1, .87, .92, .83, 1.35, .95, .82, 1.04, .96, .12, .88, 3.2, .052, .12, 1.12, 1}, {1.23, 1.2, 1, .74, .84, .83, 2, .92, .7, 1.02, .9, .42, .62, 3.4, .06, .25, 1.25, .86},
		{.89, .8, 1, 1.05, .95, .93, .7, .92, .86, 1.12, 1.3, .05, .95, 3.6, .042, .06, 1.08, 1.04}, {.88, 1.05, 1.42, 1.2, 1.7, .8, 1.1, 1.15, 1.6, 1.1, 1.05, .38, .62, 1.2, .012, -.05, .75, .9}};

	// Camber: leaning the top in lays the outside tyre flat in a corner, up to an angle; the inside one only loses by it, and going straight a leaning tyre stands on one edge.
	struct Leaning { double Outer, Inner, Flat, Thrust, Tram; };
	static Leaning Lean(double C, const Compound& K, double Wide)
	{
		const double X = std::max(0., C - K.Best) / 2.9, Y = std::max(0., 1 - C / K.Best); return {1 + K.Gain * (1 - Y * Y) - .029 * (X < 2 ? X * X : 4 * X - 4) * Wide, std::max(.5, 1 - (.008 * C + .0013 * C * C) * Wide), std::max(.5, 1 - .0034 * std::pow(C, 1.72) * Wide), .05 * C * Pi_ / 180, .02 * std::pow(C, 1.4) * Wide};
	}
	struct Weight { double Mass, Inertia; };
	static Weight Weigh(const Corner& C, const Compound& K) // a forged rim and its tyre: tread on the outside, walls in between
	{
		const double Size = C.RimR / .0254 * 2, Rim = 10.8 * std::pow(Size / 20, 1.9) * std::pow(C.RimWidth / .254, .7), Tread = 8.3 * C.TireWidth / .285 * C.R / .345, Walls = 4 * (C.R * C.R - C.RimR * C.RimR) / .0545; const auto Sq = [](double V) { return V * V; };
		return {Rim + (Tread + Walls) * K.Mass, Rim * Sq(.8 * C.RimR) + (Tread * Sq(.97 * C.R) + Walls * Sq((C.R + C.RimR) / 2)) * K.Mass};
	}

	// One axle: C and E as it is now, C0 and E0 as it came.
	static TireNow Axle(const Corner& C, const RimEnd& E, const Corner& C0, const RimEnd& E0)
	{
		const Compound &K = Kinds[int(E.Kind)], &Road = Kinds[0]; const double S = E.Stretch - E0.Stretch, Wide = C.TireWidth / C0.TireWidth, Firm = Hold(std::pow(C.RimWidth / C.TireWidth / (C0.RimWidth / C0.TireWidth), .5) * std::pow(std::max(.03, C0.TireWall) / std::max(.03, C.TireWall), .6), .5, 2.2), Edge = std::sqrt(C.TireWidth / .275);
		const double Deg = std::abs(C.Camber) / (Pi_ / 180), Deg0 = std::abs(C0.Camber) / (Pi_ / 180); const Leaning A = Lean(Deg, K, Edge), B = Lean(Deg0, Road, std::sqrt(C0.TireWidth / .275)); const Weight W = Weigh(C, K), W0 = Weigh(C0, Road); const double Relax = K.Relax * std::pow(Firm, -.6) * std::pow(Wide, .1) * (1 - .12 * S), Slip = K.Slip * std::pow(Wide, -.12) * std::pow(Firm, -.2);
		TireNow T; T.Lat = K.Lat * std::pow(Wide, .16) * std::pow(Firm, .04) * (1 - .035 * std::max(0., S)); T.Long = K.Long * std::pow(Wide, .13) * std::pow(Firm, -.04) * (1 - .02 * std::max(0., S)) * A.Flat / B.Flat; T.Pull = 1 + (K.Pull - 1) * A.Flat; T.Slip = Slip; T.Grab = K.Grab * std::pow(Firm, -.15); T.Slide = K.Slide; T.Sharp = K.Sharp * std::pow(Firm, .3) * (1 + .3 * S) * (1 + .02 * Deg) / (1 + .02 * Deg0);
		T.Sense = K.Sense * std::pow(Wide, -.6); T.Relax = Relax; T.Lag = std::max(0., Relax - 1); T.Trail = K.Trail * std::pow(Wide, -.2) * std::pow(std::min(1., Slip), .5); T.Late = K.Late; T.Wet = Hold(K.Wet + .3 * (Wide - 1), 0, .7); T.Dirt = K.Dirt; T.Outer = A.Outer / B.Outer; T.Inner = A.Inner / B.Inner; T.Thrust = A.Thrust - B.Thrust; T.Tram = std::max(0., K.Tram + A.Tram - B.Tram + .9 * (Wide - 1) + .2 * (Firm - 1)); T.Harsh = Hold(K.Harsh * std::pow(Firm, .6) * (1 + .1 * S), .6, 1.8);
		T.Size = C.R / C0.R; T.Broad = Wide; T.Inertia = W.Inertia / W0.Inertia; T.Mass = 2 * (W.Mass - W0.Mass); T.Wide = 2 * (C.X - C0.X + .35 * (C.R * std::sin(std::abs(C.Camber)) - C0.R * std::sin(std::abs(C0.Camber)))); return T;
	}
	static bool Plain(const TireNow& T) { const TireNow P; return T.Lat == P.Lat && T.Long == P.Long && T.Pull == P.Pull && T.Slip == P.Slip && T.Grab == P.Grab && T.Slide == P.Slide && T.Sharp == P.Sharp && T.Sense == P.Sense && T.Relax == P.Relax && T.Lag == P.Lag && T.Trail == P.Trail && T.Late == P.Late && T.Wet == P.Wet && T.Dirt == P.Dirt && T.Outer == P.Outer && T.Inner == P.Inner && T.Thrust == P.Thrust && T.Tram == P.Tram && T.Harsh == P.Harsh && T.Size == P.Size && T.Broad == P.Broad && T.Inertia == P.Inertia && T.Mass == P.Mass && T.Wide == P.Wide; }

	CarSpec FittedOut(const CarSpec& Base, Mods Parts, const RimSet* Rims, FitWith With)
	{
		if (With.Kit >= 0 && size_t(With.Kit) < Kits().size()) { const BodyKit& K = Kits()[size_t(With.Kit)]; Parts.Kit = KitWeight{K.Width, K.Grip, K.Mass, K.DragArea, K.Downforce, K.RearDownforce, K.Nose, Rims ? 0 : K.Spacers[0] + K.Spacers[1], K.Id == "twin"}; }
		CarSpec S = Base.Fitted(Parts); const int Car = CarNr(Base.Id); if (!Rims || Car < 0) return S;
		const RimSet R = CleanRims(Car, *Rims, With); const auto Was = StockEnds(Car); std::array<TireNow, 2> T; for (int E = 0; E < 2; E++) T[size_t(E)] = Axle(CornerOf(Car, &R, E, With), R.End[size_t(E)], CornerOf(Car, nullptr, E, With), Was[size_t(E)]); if (Plain(T[0]) && Plain(T[1])) return S;
		// A wider stance moves less weight from side to side, and a controller's cars do not feel that by themselves: Even tells them.
		S.Tracks = {S.Track + T[0].Wide, S.Track + T[1].Wide}; const auto Moved = [&S](double Track, double K) { const double M = std::min(1., 2 * 1.1 * S.CgHeight / Track); return 1 - S.LoadSense * K * M * M; }; for (size_t E = 0; E < 2; E++) T[E].Even = Moved(S.Tracks[E], T[E].Sense) / Moved(S.Track, 1);
		S.Scrub = T[0].Wide / 2; S.Mass += T[0].Mass + T[1].Mass; S.DragArea *= 1 + .1 * (T[0].Broad + T[1].Broad - 2); // wide tyres stand in the wind and roll harder
		// With front tyres that hold much better, or answer much sooner, than the rear ones, no car would run straight at speed. Whoever fits such a set has the car set up for it until the tail follows again, and gives away some of what the front could do.
		TireNow &F = T[0], &B = T[1]; const auto Holds = [](const TireNow& Q) { return Q.Lat * Q.Outer * Q.Even; }; const double Most = Holds(B) * (1.015 - .175 * std::min(.2, std::abs(Holds(B) - 1))); if (Holds(F) > Most) F.Lat *= Most / Holds(F);
		const double Calm = Holds(B) / B.Slip * S.RearGrip / (Holds(F) / F.Slip); if (Calm < .98) F.Slip *= .98 / Calm;
		F.Slip += .42 * std::max(0., Holds(F) - 1); F.Relax = std::max(F.Relax, B.Relax * .8); F.Lag = std::max(F.Lag, B.Lag * .4); S.Tires = T; return S;
	}

	Figures FiguresOf(const CarSpec& S)
	{
		const TireNow &F = S.Tires[0], &R = S.Tires[1]; constexpr double G = 9.81; const double Mu = S.Grip * .91, Long = 1.05 * Mu, Fr = S.FrontWeight, Tall = S.CgHeight / S.Wheelbase; const auto Turn = [](const TireNow& T) { return T.Lat * T.Even * (.82 * T.Outer + .18 * T.Inner); }; Figures O; O.Corner = Mu * .97 * std::min(Turn(F), Turn(R) * S.RearGrip);
		double Stop = 1; for (int I = 0; I < 6; I++) { const double Front = std::min(.95, Fr + Stop * Tall); Stop = Long * (Front * F.Long + (1 - Front) * R.Long * S.RearGrip); }
		// To 60 mph: as much as the driven tyres hold, and at most what the engine gives, through the gears.
		double Turning = S.Mass * .045; for (const TireNow* T : {&F, &R}) Turning += 2 * S.WheelInertia * T->Inertia / (S.WheelRadius * S.WheelRadius); const double Bite = 1 + S.Bite; double Time = .25, V = .1, A = .4; size_t Gear = 0;
		for (; V < 26.82 && Time < 20; Time += .02)
		{
			double Rpm = V / S.WheelRadius * S.Gears[Gear] * S.Final * 30 / Pi_; if (Rpm > S.Redline * .97 && Gear + 1 < S.Gears.size()) { Gear++; Time += S.ShiftTime; continue; } Rpm = std::max(Rpm, S.Redline * .42);
			const double Back = Fr - A * Tall, Tail = (1 - Back) * R.Long * R.Pull * S.RearGrip, Held = Long * Bite * (S.FrontDrive != 0 ? std::min(Back * F.Long * F.Pull / S.FrontDrive, Tail / (1 - S.FrontDrive)) : Tail), Push = (S.Torque * S.Pull.At(Rpm) * S.Gears[Gear] * S.Final * .9 / S.WheelRadius - .6 * S.DragArea * V * V) / (S.Mass + Turning) / G; A += (std::min(Held, Push) - A) * .2; V += std::max(.05, A) * G * .02;
		}
		const auto Answer = [](const TireNow& T) { return T.Lat * T.Outer / T.Slip; }; O.Sharp = std::pow(Answer(F), .7) * std::pow(Answer(R), .3) / std::pow(.45 + .55 * (.7 * F.Relax + .3 * R.Relax), .8) * std::pow(S.Grip, .5) / std::pow(std::max(1., S.Mass / 1700), .3);
		// How long of the time a driver holds a slide: a curve through what 54 drivers managed on 270 cars and sets.
		double Left = 0; for (double X : {2., 3., 4.}) Left += Curve_(X / R.Slip, R.Slide, R.Sharp) / 3; const double At = -1.95 + 1.72 * std::log(S.Horsepower() / S.Mass) - 9.04 * std::log(Turn(R) * Left) + 4.57 * std::log(Turn(F)) - 1.94 * std::log(R.Long * R.Pull) - 7.1 * std::log(S.Grip) + 6.99 * Fr - 3.89 * std::log(S.SteerLock);
		O.Launch = Time; O.Stop = 26.82 * 26.82 / 2 / (Stop * G) * 3.281; O.Slide = 1 / (1 + std::exp(-At)); return O;
	}
	std::array<double, 5> BarsOf(const Figures& F) { const auto Bar = [](double X, double A, double B) { return std::floor(100 * Hold((X - A) / (B - A), 0, 1) + .5); }; return {Bar(F.Corner, .55, 1.85), Bar(1 / F.Launch, 1. / 8, 1. / 2), Bar(1 / F.Stop, 1. / 170, 1. / 62), Bar(F.Sharp, .4, 2.4), Bar(F.Slide, 0, 1)}; }
}
