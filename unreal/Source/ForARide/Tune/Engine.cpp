#include "Tune/Engine.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <sstream>
#include "Driving/RideMath.h"

namespace Ride::Bay
{
	const std::array<double, Bands> BandAt = {.35, .55, .78, 1};
	static double HpOf(double Nm, double Rpm) { return Nm * Rpm / 7127; } static double Rise(double X) { return 1 / (1 + std::exp(-X)); }
	static double TopNm(const CarSpec& S) { double Most = 0; for (const Pair& P : S.Pull.Points) Most = std::max(Most, P[1]); return Most * S.Torque; }
	static double TopHp(const CarSpec& S) { double Most = 0; for (const Pair& P : S.Pull.Points) Most = std::max(Most, HpOf(P[1] * S.Torque, P[0])); return Most; }

	// Engines that come out of a crate, or out of another car of the game (bDonor: everything about it is in Cars.inc). Voice: whose recordings are nearest to it.
	struct Crate { const char* Id; bool bDonor; Motor Is; double Torque = 0, Idle = 0, Redline = 0; Curve Pull{}; const char* Voice = ""; double Whistle = 0; };
	static const std::vector<Crate>& Crates()
	{
		static const std::vector<Crate> All = {{"", true, {}}, // one for each part in the slot Swap, the same way round
			{"2jz", false, {3.0, 8.5, Breath::Turbo, .75, 1150, "2JZ-GTE, 3.0 straight six, twin turbo"}, 432, 750, 7200, {{{800, .42}, {2000, .68}, {3000, .86}, {4000, 1}, {5200, .99}, {6000, .90}, {6800, .78}, {7200, .70}, {7600, .58}}}, "nismo", .6},
			{"ls7", false, {7.0, 11.0, Breath::Plain, 0, 950, "LS7, 7.0 V8"}, 637, 800, 7000, {{{800, .56}, {2000, .74}, {3200, .87}, {4800, 1}, {6300, .90}, {7000, .80}, {7400, .68}}}, "nascar"},
			{"trackhawk", true, {}},
			{"rotor4", false, {5.2, 10.0, Breath::Plain, 0, 900, "26B, four rotors"}, 608, 1300, 9500, {{{1000, .36}, {3000, .62}, {5000, .84}, {6500, 1}, {8000, .97}, {9000, .89}, {9500, .82}, {10000, .68}}}, "rx7"},
			{"huracan", true, {}}, {"svj", true, {}}, {"m4", true, {}},
			{"zz632", false, {10.35, 12.0, Breath::Plain, 0, 1700, "632 cubic inches, 10.4 V8"}, 1188, 900, 7000, {{{800, .58}, {2500, .76}, {4000, .92}, {5600, 1}, {6600, .91}, {7000, .84}, {7400, .70}}}, "nascar"}};
		return All;
	}
	static double Heavy(const Motor& M) { return 95 + 22 * M.Litres + (M.How == Breath::Plain ? 0 : 18); } // kg, near enough for any engine
	bool Same(const CarSpec& Stock, Slot S, int N) { if (S == Slot::Swap) return N > 0 && size_t(N) < Crates().size() && Stock.Id == Crates()[size_t(N)].Id; if (S == Slot::Axles) return N == 1 && Stock.FrontDrive < .01; return false; }
	CarSpec Hearted(const CarSpec& Stock, const Build& B)
	{
		const int N = B.Has(Slot::Swap); if (N <= 0 || size_t(N) >= Crates().size() || !Stock.Heart.empty() || Same(Stock, Slot::Swap, N)) return Stock; const Crate& C = Crates()[size_t(N)]; CarSpec S = Stock; const double Was = Heavy(MotorOf(Stock)); S.Heart = C.Id;
		if (C.bDonor) { const CarSpec& D = *FindCar(C.Id); S.Torque = D.Torque; S.Pull = D.Pull; S.Idle = D.Idle; S.Redline = D.Redline; S.SoundBright = D.SoundBright; S.SoundWhistle = D.SoundWhistle; S.SoundGain = D.SoundGain; S.SoundPops = D.SoundPops; S.Voice = D.Id; }
		else { S.Torque = C.Torque; S.Pull = C.Pull; S.Idle = C.Idle; S.Redline = C.Redline; S.Voice = C.Voice; if (const CarSpec* const D = FindCar(C.Voice)) { S.SoundBright = D->SoundBright; S.SoundGain = D->SoundGain; } S.SoundWhistle = C.Whistle; }
		S.Mass += Heavy(MotorOf(S)) - Was; return S;
	}

	Motor MotorOf(const CarSpec& S)
	{
		struct Known { const char* Id; Motor Is; }; static const std::vector<Known> All = {
			{"m4", {3.0, 9.3, Breath::Turbo, 1.5, 0, "S58, 3.0 straight six, twin turbo"}}, {"svj", {6.5, 11.8, Breath::Plain, 0, 0, "L539, 6.5 V12"}}, {"huracan", {5.2, 12.7, Breath::Plain, 0, 0, "5.2 V10"}}, {"trackhawk", {6.2, 9.5, Breath::Blower, .80, 0, "Hellcat, 6.2 V8, supercharged"}}, {"mclaren", {4.0, 8.7, Breath::Turbo, 1.35, 0, "M840T, 4.0 V8, twin turbo"}},
			{"gt2rs", {3.8, 9.0, Breath::Turbo, 1.55, 0, "3.8 flat six, twin turbo"}}, {"nismo", {2.8, 8.5, Breath::Turbo, 1.0, 0, "RBX-GT2, 2.8 straight six, twin turbo"}}, {"rx7", {2.6, 9.0, Breath::Turbo, .75, 0, "13B, twin rotor, turbo"}}, {"nascar", {5.86, 12.0, Breath::Plain, 0, 0, "358 cubic inch pushrod V8"}}, {"gtd", {5.2, 9.5, Breath::Blower, .85, 0, "Predator, 5.2 V8, supercharged"}}, {"sp3", {6.5, 13.6, Breath::Plain, 0, 0, "F140HC, 6.5 V12"}}, {"gt3r", {4.2, 13.5, Breath::Plain, 0, 0, "4.2 flat six, race built"}}};
		if (!S.Heart.empty()) for (const Crate& C : Crates()) if (S.Heart == C.Id && !C.bDonor) return C.Is;
		const std::string& Whose = S.Heart.empty() ? S.Id : S.Heart; Motor M; bool bKnown = false; for (const Known& K : All) if (Whose == K.Id) { M = K.Is; bKnown = true; } if (!bKnown) // a car nobody has written about: about 105 Nm a litre without pressure, and a turbo if its note says so
		{
			const std::string& N = S.Note; const auto Has = [&N](const char* W) { return N.find(W) != std::string::npos; }; M.How = Has("urbo") ? Breath::Turbo : Has("upercharged") ? Breath::Blower : Breath::Plain; M.Boost = M.How == Breath::Turbo ? 1 : M.How == Breath::Blower ? .75 : 0; M.Squeeze = M.How == Breath::Plain ? 11 : 9.3; M.Litres = Clamp(S.Torque / (105 * (1 + M.Boost * .85)), 1, 9); char T[48]; std::snprintf(T, sizeof T, "%.1f litres", M.Litres); M.Says = T;
		}
		if (M.Strong <= 0) M.Strong = TopNm(S) * (M.How == Breath::Plain ? 1.25 : 1.4); return M;
	}

	const char* NameOf(Slot S) { static const char* const N[] = {"Block and rods", "Pistons", "Cylinder head", "Camshafts", "Turbo or blower", "Intercooler", "Fuel", "Fuel pumps", "Exhaust", "Nitrous", "Gearbox", "Converter", "Drag tires", "Rear chassis", "Weight", "Engine swap", "Intake", "Turbo control", "Clutch and flywheel", "Differential", "Driven wheels", "Steering", "Brakes", "Floor and air"}; return N[size_t(S)]; }
	const std::vector<Part>& PartsFor(Slot S)
	{
		static const std::array<std::vector<Part>, size_t(Slot::Many)> All = {{
			{{"As it came", "Stands what the factory planned, and a little more", 0}, {"Forged rods", "Half as much again before anything bends", 4500}, {"Built block", "Forged throughout, sleeved, 9,000 rpm", 14000, 4}, {"Billet block", "Cut from one piece: over 3,000 hp", 38000, -6}, {"Stroker", "A longer crank: nearly a tenth more engine, a little less at the top", 11500, 3}},
			{{"As it came", "", 0}, {"Low compression", "Room for more boost, lazy without it", 2600}, {"High compression", "More from every drop, but it knocks sooner", 2600}},
			{{"As it came", "", 0}, {"Ported", "Breathes better high up", 3200}, {"Race head", "Big valves: much better high up, a little worse low down", 9500}, {"Titanium valves", "Light enough to follow far past the red line", 12500, -3}},
			{{"As it came", "", 0}, {"Street cams", "Moves the power up a little", 1400}, {"Race cams", "Weak below, strong above", 2800}, {"Drag cams", "Hardly runs below 4,000 rpm", 4200}},
			{{"As it came", "", 0}, {"Small turbos", "Quick to wake: about 750 hp", 4800, 4}, {"Medium turbo", "The all-rounder: about 1,100 hp", 7200, 6}, {"Large turbo", "Wakes late: about 1,700 hp", 11500, 9}, {"Drag turbo", "Wakes very late: about 2,800 hp", 19000, 14}, {"Twin-screw blower", "All of it at once, from idle, and it costs power to turn", 9800, 26}, {"Centrifugal blower", "Grows with the revs, runs cool", 7600, 14}, {"Bigger wheels in its own", "Looks like the factory's, and moves far more air", 5600, 1}, {"Twin turbos", "Two that share the work: about 1,300 hp, and awake early", 13500, 12}, {"Compound turbos", "A small one feeds a big one: about 2,100 hp without the wait", 24500, 34}, {"Roots blower", "Through the hood. Brutal from idle, hot at the top", 11800, 38}},
			{{"As it came", "", 0}, {"Large intercooler", "Cooler air on long pulls", 1900, 5}, {"Ice tank", "The coldest air there is, for a short run", 4200, 22}, {"Water to air", "Small, close to the engine, and good for lap after lap", 3300, 12}},
			{{"Pump gas, 93", "", 0}, {"E85", "Stands much more boost, and needs a third more of it", 600}, {"Race fuel, 116", "Stands almost anything", 1500}, {"Methanol", "Cold and strong, and needs twice as much", 2400}, {"Race gas, 100", "From the pump at the track: a little safer everywhere", 300}, {"Race ethanol, E98", "More than E85 in every way, its thirst too", 1100}},
			{{"As they came", "", 0}, {"Bigger pump", "Fuel for about 900 hp of gas", 1100, 1}, {"Two pumps and rails", "Fuel for about 1,700 hp", 3400, 3}, {"Mechanical pump", "Fuel for over 4,000 hp", 7800, 6}},
			{{"As it came", "", 0}, {"Sport exhaust", "Turbos wake a little sooner", 1800, -8}, {"Open headers", "The least in the way, and the loudest", 4400, -19}, {"Sleeper exhaust", "As wide as a sport exhaust, as quiet as the factory's", 2600, 2}, {"Straight pipe", "No muffler, no catalyst, no friends", 1500, -24}},
			{{"None", "", 0}, {"75 hp shot", "", 1200, 9}, {"150 hp shot", "", 1900, 11}, {"300 hp shot", "Cool, short and violent", 3900, 16}, {"500 hp, two stages", "Only for an engine built around it", 6900, 24}},
			{{"As it came", "", 0}, {"Quick shifts", "Changes in half the time", 5200, -4}, {"Drag gearbox", "Hardly lets go between two gears", 17500, -9}, {"Sequential dog box", "A bang and the next one is in. Made for lap after lap", 13800, -7}},
			{{"As it came", "", 0}, {"Launch control", "Holds the revs on the line: up to 4,500 rpm", 2400}, {"Drag converter", "Up to 6,000 rpm, and big turbos awake at the start", 6800, 6}, {"Pro converter", "Up to 7,500 rpm", 12500, 4}},
			{{"As fitted", "", 0}, {"Drag radials", "A good deal more off the line, and less in bends", 1600, 2}, {"Slicks", "Need a burnout. Not for rain, not for corners", 2900, 4}, {"Big slicks", "Fifteen inches wide: for thousands of horsepower on a sticky strip", 5400, 11}},
			{{"As it came", "", 0}, {"Drag shocks", "Lets the weight go to the back", 3200}, {"Four-link and wheelie bar", "The nose may come up, but not over", 14500, 18}},
			{{"As it came", "", 0}, {"Lighter", "Seats, carpets and glass", 3500, -90}, {"Stripped", "Nothing left that does not help", 9500, -180}, {"Drag chassis", "Tubes and carbon", 42000, -330}},
			{{"Its own engine", "", 0}, {"2JZ straight six", "Iron block: stands 1,000 hp before anybody opens it", 9500}, {"LS7 V8", "Seven litres, light, and pulls from anywhere", 16500}, {"Hellcat V8", "6.2 litres with a blower on top", 21500}, {"Four-rotor", "26B: small, screams to 9,500", 34000}, {"V10", "5.2 litres, straight from the Hurac\xC3\xA1n", 42000}, {"V12", "6.5 litres, straight from the SVJ", 68000}, {"S58 straight six", "Twin turbo, straight from the M4", 19500}, {"632 big block", "10.4 litres and 1,000 hp without a turbo", 38000}},
			{{"As it came", "", 0}, {"Cold air intake", "Breathes from outside, and can be heard", 650, -1}, {"Carbon ram intake", "The faster, the more air", 2400, -4}, {"Single throttles", "One for each cylinder: sharp, loud, best without a turbo", 7800, -2}},
			{{"As it came", "", 0}, {"Open dump valve", "Nothing but the sound. Everybody knows", 450}, {"Anti-lag", "Keeps the turbo awake with fire in the pipe. Hard on everything", 3900, 2}},
			{{"As it came", "", 0}, {"Light flywheel", "Revs up and down quicker", 900, -5}, {"Twin plate and light flywheel", "Quicker still, and holds twice the torque", 2900, -9}},
			{{"As it came", "", 0}, {"Track differential", "Both wheels pull out of a bend", 2400, 2}, {"Two-way", "Holds them together on and off the gas: for sliding", 3100, 2}, {"Spool", "Both wheels as one. Straight on it cannot be beaten", 900, -6}},
			{{"As it came", "", 0}, {"Rear wheels only", "Lighter, and it slides", 3800, -45}, {"All four, mostly rear", "Away from the line like nothing else", 16500, 62}, {"All four, evenly", "For rain, gravel and launches", 15500, 66}},
			{{"As it came", "", 0}, {"Angle kit", "A third more lock", 1900, 2}, {"Drift setup", "Lock to lock, sticky at the back, low", 6900, -12}},
			{{"As they came", "", 0}, {"Big brakes", "Six pistons, larger discs", 3800, 5}, {"Carbon ceramics", "Lighter, and they never fade", 11500, -16}, {"Race brakes", "Stand on them", 16500, -12}},
			{{"As it came", "", 0}, {"Flat floor", "Less in the way, a little more grip at speed", 1600, 4}, {"Floor and diffuser", "Pressed down through fast bends", 5200, 9}, {"Top speed kit", "Smooth underneath, sealed in front, light on its feet", 4800, 3}}}};
		return All[size_t(S)];
	}
	int Steps(Slot S) { switch (S) { case Slot::Block: case Slot::Head: case Slot::Exhaust: case Slot::Cooler: case Slot::Fuel: case Slot::Nitrous: case Slot::Gearbox: return S == Slot::Head || S == Slot::Exhaust || S == Slot::Cooler || S == Slot::Gearbox ? 3 : 4; case Slot::Charger: return 7; default: return int(PartsFor(S).size()); } }
	double Build::Price() const { double P = 0; for (size_t S = 0; S < Parts.size(); S++) P += PartsFor(Slot(S))[std::min(size_t(Parts[S]), PartsFor(Slot(S)).size() - 1)].Price; return P; }

	// ---- the engine itself
	struct Fresh { double Mbt, Knock; }; // best moment to light it, and the latest the fuel allows
	struct State { double Pressure, Heat, Squeeze, Octane, Rpm; };
	static double Quirk(const CarSpec& S, const Build& B, int Salt) { uint32_t H = 2166136261u + uint32_t(Salt) * 97; const auto In = [&H](uint32_t V) { H = (H ^ V) * 16777619u; }; for (const char C : S.Id) In(uint8_t(C)); for (const char C : S.Heart) In(uint8_t(C) + 7u); for (const Slot P : {Slot::Pistons, Slot::Head, Slot::Cam, Slot::Charger, Slot::Fuel}) In(uint32_t(B.Has(P)) + 11); H ^= H >> 15; H *= 0x2c1b3c6du; H ^= H >> 13; return double(H & 0xffff) / 32767.5 - 1; } // -1 to 1: no two engines want quite the same, and nobody can look it up
	static Fresh Timing(const State& Q, double Mix) { Fresh F; const double Turns = Q.Rpm / 7000 - .5; F.Mbt = 30 - 4.5 * (Q.Pressure - 1) - 1.3 * (Q.Squeeze - 10) + 8 * Turns; F.Knock = 28 + (Q.Octane - 93) * .9 - 9 * (Q.Pressure - 1) - 2.2 * (Q.Squeeze - 10) - .10 * (Q.Heat - 40) + 6 * Turns + 30 * (.85 - Mix); return F; }
	static double SparkAt(const Map& M, double Share) { if (Share <= BandAt[0]) return M.Spark[0]; for (size_t K = 1; K < size_t(Bands); K++) if (Share <= BandAt[K]) return Mix(M.Spark[K - 1], M.Spark[K], (Share - BandAt[K - 1]) / (BandAt[K] - BandAt[K - 1])); return M.Spark[size_t(Bands) - 1]; }
	static double TaperAt(const Map& M, double Share) { if (Share <= BandAt[0]) return M.Taper[0]; for (size_t K = 1; K < size_t(Bands); K++) if (Share <= BandAt[K]) return Mix(M.Taper[K - 1], M.Taper[K], (Share - BandAt[K - 1]) / (BandAt[K] - BandAt[K - 1])); return M.Taper[size_t(Bands) - 1]; }
	static double Burn(double Off) { return std::max(.45, 1 - .0007 * Off * Off); } static double Rich(double L, double Best) { return std::max(.5, 1 - 3.2 * (L - Best) * (L - Best) - (L > 1 ? (L - 1) * 2 : 0)); } static double Heatwork(double Squeeze) { return 1 - std::pow(Squeeze, -.35); }
	struct FuelIs { double Octane, Strong, Needs, Cools; }; static const FuelIs& FuelOf(int N) { static const FuelIs F[] = {{93, 1, 1, 0}, {106, 1.035, 1.35, 14}, {116, 1.01, 1.03, 2}, {120, 1.08, 2.05, 34}, {100, 1.005, 1, 0}, {110, 1.045, 1.42, 18}}; return F[std::clamp(N, 0, 5)]; } // Needs: how much more has to flow; Cools: degrees that it takes out of the air
	static double PumpOf(const CarSpec& S, int N) { static const double Hp[] = {0, 900, 1700, 4200}, More[] = {1.28, 1.9, 3.2, 6}; const int K = std::clamp(N, 0, 3); return std::max(TopHp(S) * More[K], Hp[K]); }
	static double SqueezeOf(const Motor& M, const Build& B) { const int P = B.Has(Slot::Pistons); return M.Squeeze + (P == 1 ? -1 : P == 2 ? 1.5 : 0); }
	template<size_t N> static double Share_(const std::array<double, N>& A, const Build& B, Slot S) { return A[std::min(size_t(B.Has(S)), N - 1)]; } static constexpr std::array Stands_{1., 1.55, 2.5, 4.4, 1.9}, Shots_{0., 75., 150., 300., 500.}; // how much more a block stands; horsepower of nitrous
	static double RevsOf(const CarSpec& S, const Build& B) { const double Valves = S.Redline * (1 + .045 * B.Has(Slot::Cam) + Share_(std::array{0., .03, .06, .13}, B, Slot::Head)), Rods = S.Redline * Share_(std::array{1.04, 1.12, 1.24, 1.32, 1.06}, B, Slot::Block); return std::min(Valves + S.Redline * .03, Rods); }

	static constexpr std::array Flows_{0., 1., 2., 1., 2.3}; // how much less an exhaust is in the way
	struct Blown { bool bTurbo = false; double Full = 0, Hp = 1e9, Turns = 0; int Kind = 0; }; // Full: rpm at which it is awake; Hp: how much air it can move. Kind 0 nothing, 1 turbo, 2 screw, 3 centrifugal
	static Blown BlownOf(const CarSpec& S, const Motor& M, const Build& B)
	{
		const int C = B.Has(Slot::Charger); Blown O; const double Sooner = (1 - .035 * Share_(Flows_, B, Slot::Exhaust)) * (B.Has(Slot::Control) == 2 ? .84 : 1); if (C >= 1 && C <= 4) { O.Hp = std::array{750., 1100., 1700., 2800.}[size_t(C - 1)] * (.8 + .2 * std::min(1.6, M.Litres / 3)); O.Full = (1450 + 4.3 * O.Hp / M.Litres) * Sooner; O.Kind = 1; return O; } if (C == 5) { O.Kind = 2; O.Hp = 420 + 190 * M.Litres; return O; } if (C == 6) { O.Kind = 3; O.Hp = 480 + 210 * M.Litres; return O; } if (C == 10) { O.Kind = 2; O.Hp = 560 + 175 * M.Litres; return O; }
		if (C == 8 || C == 9 || (C == 7 && M.How == Breath::Plain)) { O.Kind = 1; O.Hp = (C == 8 ? 1300 : C == 9 ? 2100 : 750) * (.8 + .2 * std::min(1.6, M.Litres / 3)); O.Full = (1450 + 4.3 * O.Hp * (C == 8 ? .62 : C == 9 ? .50 : 1) / M.Litres) * Sooner; return O; }
		O.Hp = TopHp(S) * (C == 7 ? 1.95 : 1.42); if (M.How == Breath::Blower) { O.Kind = 2; return O; } if (M.How == Breath::Plain) return O; O.Kind = 1; O.Full = 3000; for (const Pair& P : S.Pull.Points) if (P[1] >= .97) { O.Full = P[0]; break; } O.Full *= Sooner * (C == 7 ? 1.08 : 1); return O;
	}
	static double Awake(const Blown& W, double Rpm, double Boost, double Limit) { if (W.Kind == 1) { const double Full = W.Full * (1 + .05 * std::max(0., Boost - 1.5)); return Clamp(Rise((Rpm - Full * .82) / (Full * .07)) * 1.0, 0, 1); } if (W.Kind == 2) return Clamp(.55 + Rpm / 5200, 0, 1); if (W.Kind == 3) return std::pow(Clamp(Rpm / Limit, 0, 1.1), 1.8); return 0; }
	static double Eats(const Blown& W, double Boost, double Rpm, const Motor& M) { return W.Kind == 2 ? 21 * M.Litres * Boost * (.6 + .4 * Rpm / 6000) : W.Kind == 3 ? 9 * M.Litres * Boost * Rpm / 6000 : 0; } // newton metres to turn it
	static double Warm(double Boost, int Cooler, int Kind, double Over) { const double Hot = 298 * (std::pow(1 + std::max(0., Boost), .283) - 1) / (Kind == 2 ? .62 : Kind == 3 ? .76 : .72) * (1 + Over), Keeps = std::array{.30, .18, .06, .11}[size_t(std::clamp(Cooler, 0, 3))]; return 25 + Hot * Keeps - (Cooler == 2 && Boost > 0 ? 10 : 0); }
	static double Drags(const Motor& M, double Rpm) { const double T = Rpm / 7000; return M.Litres * (5 + 7 * T * T); }
	static double StockNm(const CarSpec& S, double Rpm) { const Pair& L = S.Pull.Points.back(); const double T = S.Pull.At(Rpm) * S.Torque; return Rpm > L[0] ? T * std::max(.1, 1 - (Rpm / L[0] - 1) * 2.4) : T; }

	Map FactoryMap(const CarSpec& S)
	{
		const Motor M = MotorOf(S); Map O; O.Boost = M.Boost; O.Limit = S.Redline; O.Mix = M.How == Breath::Plain ? .88 : .84; const Build None; const Blown W = BlownOf(S, M, None);
		for (size_t K = 0; K < size_t(Bands); K++) { const double Rpm = BandAt[K] * S.Redline, Bar = M.Boost * Awake(W, Rpm, M.Boost, S.Redline); const Fresh F = Timing({1 + Bar, Warm(Bar, 0, W.Kind, 0), M.Squeeze, 93, Rpm}, O.Mix); O.Spark[K] = std::floor(std::min(F.Mbt, F.Knock) - 2.5); } return O; // the maker leaves some for a hot day and bad gas
	}
	static double Tame(const Blown& W, const Motor& M, const Build& B) { return W.Kind == 0 ? 0 : B.Has(Slot::Charger) == 7 && M.How != Breath::Plain ? M.Boost * 1.3 : W.Kind > 1 ? (B.Has(Slot::Charger) ? std::max(.6, M.Boost * .8 + .2) : M.Boost) : B.Has(Slot::Charger) ? std::max(M.Boost, .8 + .25 * Share_(std::array{0., 1., 2., 3., 4., 0., 0., 1., 2., 4.}, B, Slot::Charger)) : M.Boost; }
	Map ShopMap(const CarSpec& Stock, const Build& B, Care How)
	{
		const CarSpec S = Hearted(Stock, B); { Build Bare = B; Bare.bMapped = false; if (Bare.Plain() && How == Care::Safe) return FactoryMap(S); } const size_t H = size_t(How); const Motor M = MotorOf(S); const Blown W = BlownOf(S, M, B); const FuelIs& Fu = FuelOf(B.Has(Slot::Fuel)); Map O = FactoryMap(S); O.Launch = Share_(std::array{0., 3000., 3800., 4800.}, B, Slot::Converter); O.Pressure = Share_(std::array{26., 22., 16., 11.}, B, Slot::Tires); O.Bar = 7; O.Boost = Tame(W, M, B) * std::array{1., 1.15, 1.4}[H]; O.Limit = std::floor(std::min(RevsOf(S, B), S.Redline * (1 + .03 * B.Has(Slot::Cam) + .03 * (B.Has(Slot::Head) == 3))) / 50) * 50; O.Mix = (W.Kind ? .80 : .85) + std::array{0., .015, .03}[H] * (W.Kind ? 1 : .6);
		const double Spare = std::array{5., 3.5, 2.}[H], Runs = std::array{.90, .94, .975}[H], Bends = std::array{.84, .90, .96}[H]; double Later = 0; for (int Try = 0; Try < 40; Try++)
		{
			for (size_t K = 0; K < size_t(Bands); K++) { const double Rpm = BandAt[K] * S.Redline, Bar = O.Boost * Awake(W, Rpm, O.Boost, O.Limit); const Fresh F = Timing({1 + Bar, Warm(Bar, B.Has(Slot::Cooler), W.Kind, 0) - Fu.Cools, SqueezeOf(M, B), Fu.Octane, Rpm}, O.Mix); O.Spark[K] = std::floor((std::min(F.Mbt, F.Knock) - Spare - Later) * 2) / 2; }
			Build T = B; T.bMapped = true; T.Is = O; const Sheet_ D = Dyno(S, T); if (D.Knock > .005) { Later += std::max(.5, D.Knock); continue; } if (!W.Kind || (D.Fuel < Runs && D.Load < Bends)) break; O.Boost = std::floor(O.Boost * 92) / 100; // no more than pumps and rods stand
		}
		return O;
	}

	Row Pull(const CarSpec& S, const Motor& M, const Build& B, double Rpm, bool bNitrous)
	{
		static thread_local std::string OfCar; static thread_local Map Came; static thread_local std::string Heart; if (OfCar != S.Id || Heart != S.Heart) { OfCar = S.Id; Heart = S.Heart; Came = FactoryMap(S); } const Map& Is = B.bMapped ? B.Is : Came; const Build None; const Blown Was = BlownOf(S, M, None), W = BlownOf(S, M, B); const FuelIs& Fu = FuelOf(B.Has(Slot::Fuel)); const double U = Rpm / S.Redline, Bar0 = M.Boost * Awake(Was, Rpm, M.Boost, S.Redline);
		// What it burnt as it came, at this speed: what the maker says it gave, and what it lost on the way.
		const double Best0 = Came.Mix, Mbt0 = Timing({1 + Bar0, Warm(Bar0, 0, Was.Kind, 0), M.Squeeze, 93, Rpm}, Came.Mix).Mbt, Lost0 = Drags(M, Rpm) + Eats(Was, Bar0, Rpm, M), Burnt = StockNm(S, Rpm) + Lost0, T0 = 273 + Warm(Bar0, 0, Was.Kind, 0), Good0 = Burn(SparkAt(Came, U) - Mbt0);
		// And what it burns now.
		const double Cam = B.Has(Slot::Cam), Head = Share_(std::array{0., 1., 2., 1.5}, B, Slot::Head), Intake = Share_(std::array{1., 1.012, 1 + .034 * Clamp(U, 0, 1.2), W.Kind ? 1.015 : 1 + .055 * Clamp(U * 1.2, 0, 1.2)}, B, Slot::Intake), Stroke = B.Has(Slot::Block) == 4 ? 1.10 - .05 * Clamp(U, 0, 1.2) : 1, Breathes = Clamp(1 + Cam * .075 * (U - .62) / .38, .5, 1.5) * (1 + Head * (.012 + .05 * Clamp((U - .5) / .5, -.6, 1.3))) * (1 + Share_(Flows_, B, Slot::Exhaust) * .018 * Clamp(U * 1.3, 0, 1.3)) * Intake * Stroke, Squeeze = SqueezeOf(M, B), Own = Quirk(S, B, 1) * 2.6 * (B.Plain() ? 0 : 1), BestMix = Best0 + Quirk(S, B, 2) * .022 * (B.Plain() ? 0 : 1), Pump = PumpOf(S, B.Has(Slot::Pump));
		const double Kindly = Heatwork(Squeeze) / Heatwork(M.Squeeze) * Fu.Strong; Row R; R.Rpm = Rpm; double Asked = (W.Kind ? std::max(0., Is.Boost) * TaperAt(Is, U) : 0) * Awake(W, Rpm, Is.Boost, Is.Limit), Over = 0, Lambda = Is.Mix, Nm = 0;
		for (int K = 0; K < 14; K++) // pressure, heat, fuel and power hang on each other
		{
			R.Heat = Warm(Asked, B.Has(Slot::Cooler), W.Kind, Over) - Fu.Cools; const Fresh F = Timing({1 + Asked, R.Heat, Squeeze, Fu.Octane, Rpm}, Lambda); const double Gas = bNitrous && Rpm >= Is.NitrousFrom && Rpm <= Is.NitrousTo ? Share_(Shots_, B, Slot::Nitrous) : 0, Wants = SparkAt(Is, U), Limit = F.Knock + (B.Plain() ? 3 : 0) - Gas * .016; R.Knock = std::max(0., Wants - Limit); R.Spark = Wants - R.Knock * 3.4; // the computer hears it, and takes back a good deal more
			const double Now = Burnt * (1 + Asked) / (1 + Bar0) * T0 / (273 + R.Heat) * Breathes * Kindly * Burn(R.Spark - F.Mbt - Own) / Good0 * Rich(Lambda, BestMix) / Rich(Came.Mix, Best0) - Drags(M, Rpm) - Eats(W, Asked, Rpm, M) + Gas * 7127 / std::max(Rpm, 2500.); Nm = K ? Mix(Nm, Now, .6) : Now;
			const double Air = HpOf(Nm - Gas * 7127 / std::max(Rpm, 2500.) + Drags(M, Rpm), Rpm); Over = std::max(0., Air / W.Hp - .8) * 1.4; if (W.Kind && Air > W.Hp) Asked *= std::pow(W.Hp / Air, .8); R.Fuel = HpOf(std::max(0., Nm), Rpm) * Fu.Needs * (.85 / std::max(.6, Is.Mix)) / Pump; Lambda = R.Fuel > 1 ? Mix(Lambda, Is.Mix * R.Fuel, .5) : Mix(Lambda, Is.Mix, .5);
		}
		R.Nm = std::max(0., Nm); R.Boost = Asked; R.Mix = Lambda; const double Stands = M.Strong * Share_(Stands_, B, Slot::Block) * (B.Has(Slot::Control) == 2 ? .94 : 1); R.Load = R.Nm / Stands; R.Hp = HpOf(R.Nm, Rpm); return R;
	}

	Sheet_ Dyno(const CarSpec& Stock, const Build& B, bool bNitrous)
	{
		const CarSpec S = Hearted(Stock, B); const Motor M = MotorOf(S); const Map Is = B.bMapped ? B.Is : FactoryMap(S); Sheet_ O; for (double Rpm = std::max(1000., std::ceil(S.Idle / 250) * 250); Rpm <= Is.Limit + 1; Rpm += 125)
		{
			const Row R = Pull(S, M, B, Rpm, bNitrous); O.Rows.push_back(R); if (R.Hp > O.Hp) { O.Hp = R.Hp; O.HpAt = Rpm; } if (R.Nm > O.Nm) { O.Nm = R.Nm; O.NmAt = Rpm; } O.Knock = std::max(O.Knock, R.Knock); O.Load = std::max(O.Load, R.Load); O.Fuel = std::max(O.Fuel, R.Fuel); O.Heat = std::max(O.Heat, R.Heat);
		}
		double From = 0, To = 0; for (const Row& R : O.Rows) if (R.Knock > .5) { if (From == 0) From = R.Rpm; To = R.Rpm; } char T[128]; const auto Say = [&](const char* How, auto... X) { std::snprintf(T, sizeof T, How, X...); O.Says.push_back(T); };
		if (O.Knock > .5) Say("It knocks from %.0f to %.0f rpm: less ignition there, less boost, or better fuel", From, To); if (O.Fuel > 1) Say("The pumps give up at %.0f%%: it runs lean at the top", O.Fuel * 100); if (O.Load > 1) Say("%.0f%% of what the rods stand: this will not last", O.Load * 100); if (Is.Limit > RevsOf(S, B) + 1) Say("The valves cannot follow above %.0f rpm", RevsOf(S, B)); if (O.Heat > 85) Say("The air goes in at %.0f\xC2\xB0" "F: a better intercooler would help", O.Heat * 1.8 + 32); if (O.Says.empty()) O.Says.push_back("Runs clean"); return O;
	}

	CarSpec Fitted(const CarSpec& Stock, const Build& B, bool bNitrous)
	{
		if (B.Plain()) return Stock; const CarSpec Has_ = Hearted(Stock, B); CarSpec S = Has_; const Motor M = MotorOf(Has_); const Map Is = B.bMapped ? B.Is : FactoryMap(Has_); const double Limit = std::min(Is.Limit, RevsOf(Has_, B)); std::vector<Pair> P; double Most = 1; const double Stands = M.Strong * Share_(Stands_, B, Slot::Block) * (B.Has(Slot::Control) == 2 ? .94 : 1) * 1.12;
		for (double Rpm = 750; Rpm < Limit + 249; Rpm += 250) { const double Nm = std::min(Pull(Has_, M, B, Rpm, bNitrous).Nm, Stands); P.push_back({Rpm, Nm}); Most = std::max(Most, Nm); } // before anything breaks the computer closes the throttle
		for (Pair& Q : P) Q[1] /= Most; S.Pull.Points = P; S.Torque = Most; S.Redline = Limit; for (size_t K = 0; K < B.Parts.size(); K++) if (!Same(Stock, Slot(K), B.Parts[K])) S.Mass += PartsFor(Slot(K))[std::min(size_t(B.Parts[K]), PartsFor(Slot(K)).size() - 1)].Mass; S.Mass = std::max(S.Mass, Stock.Mass * .62); S.ShiftTime *= Share_(std::array{1., .5, .22, .32}, B, Slot::Gearbox) * Share_(std::array{1., .92, .82}, B, Slot::Clutch);
		if (const int E = B.Has(Slot::Exhaust)) { S.SoundGain *= Share_(std::array{1., 1.13, 1.26, .92, 1.36}, B, Slot::Exhaust); S.SoundBright *= Share_(std::array{1., 1.18, 1.36, .95, 1.5}, B, Slot::Exhaust); if (E != 3) S.SoundPops = std::max(S.SoundPops, Share_(std::array{0., .7, 1., 0., 1.1}, B, Slot::Exhaust)); } S.SoundGain *= Share_(std::array{1., 1.03, 1.04, 1.10}, B, Slot::Intake); S.SoundBright *= Share_(std::array{1., 1.05, 1.06, 1.15}, B, Slot::Intake);
		if (const int C = B.Has(Slot::Charger); C && BlownOf(Has_, M, B).Kind == 1) S.SoundWhistle = std::max(S.SoundWhistle, Share_(std::array{0., .75, 1., 1.25, 1.5, 0., 0., .8, 1., 1.3}, B, Slot::Charger)); if (const int C = B.Has(Slot::Control); C && S.SoundWhistle > 0) { S.SoundWhistle *= 1.45; if (C == 2 && BlownOf(Has_, M, B).Kind == 1) { S.SoundPops = 1.2; S.bTurbos = true; } /* only a turbo is kept turning like this: a blower hangs on the belt, and the GTD threw the flames of a car with two turbos */ } S.SoundPops = std::max(S.SoundPops, Is.Pops * 1.2); // bTurbos: it throws long flames
		if (const int D = B.Has(Slot::Diff)) S.DiffLock = std::max(S.DiffLock, std::array{0., 800., 1200., 2200.}[size_t(std::min(D, 3))]); if (const int A = B.Has(Slot::Axles)) S.FrontDrive = std::array{0., 0., .3, .45}[size_t(std::min(A, 3))]; S.Brake = std::min(1.9, S.Brake * Share_(std::array{1., 1.08, 1.14, 1.22}, B, Slot::Brakes)); S.DragArea *= Share_(std::array{1., .975, 1.005, .90}, B, Slot::Aero); S.Downforce = S.Downforce * Share_(std::array{1., 1., 1., .6}, B, Slot::Aero) + Share_(std::array{0., .16, .42, 0.}, B, Slot::Aero); return S;
	}
	void Finish(CarSpec& S, const CarSpec& Stock, const Build& B)
	{
		if (B.Plain()) return; const CarSpec Has_ = Hearted(Stock, B); const Map Set = B.bMapped ? B.Is : ShopMap(Has_, B); StripNow& Q = S.Strip; Q.Stall = std::min(Set.Launch, std::array{0., 4500., 6000., 7500.}[size_t(std::min(B.Has(Slot::Converter), 3))]); if (Q.Stall > 0) Q.Stall = Clamp(Q.Stall, S.Idle * 1.5, S.Redline * .92);
		if (MotorOf(Has_).How != Breath::Plain || B.Has(Slot::Charger)) { Q.bByGear = true; for (size_t K = 0; K < Q.ByGear.size(); K++) Q.ByGear[K] = (1 + Set.Boost * Clamp(Set.ByGear[K], 0, 1)) / (1 + Set.Boost); } // less boost, less force
		if (const int N = B.Has(Slot::Nitrous)) { Q.Nitrous = Shots_[size_t(std::min(N, 4))]; Q.NitrousFrom = Set.NitrousFrom; Q.NitrousTo = Set.NitrousTo; Q.NitrousAfter = Set.NitrousAfter; }
		if (const int T = B.Has(Slot::Tires)) // the best pressure hangs on the weight on them, the size, and a little on the car
		{
			const double Best = std::array{0., 19., 13., 8.}[size_t(std::min(T, 3))] * std::sqrt(S.Mass * (1 - S.FrontWeight) / 760) * (1 + .09 * Quirk(Stock, B, 3)), Off = (Set.Pressure - Best) / Best; Q.Hold = std::array{1., 1.32, 1.75, 2.30}[size_t(std::min(T, 3))] * std::max(.72, 1 - .9 * Off * Off); Q.Hold = std::max(1.02, Q.Hold); Q.Warm = std::array{0., .12, .24, .30}[size_t(std::min(T, 3))]; for (size_t A = 0; A < 2; A++) { S.Tires[A].Lat *= std::array{1., .92, .80, .72}[size_t(std::min(T, 3))]; S.Tires[A].Wet = std::max(S.Tires[A].Wet, .08 * T); }
		}
		if (const int K = B.Has(Slot::Chassis)) { Q.Lifts = K == 1 ? .45 : 1; Q.Bar = (K == 1 ? 6 : Clamp(Set.Bar, 2, 25)) * Pi / 180; }
		const double Watts = TopHp(S) * 745.7, Step = Clamp(std::log(TopHp(S) / std::max(1., TopHp(Stock))) / std::log(2.2) * 3, 0, 3); S.Grip *= 1 + .02 * Step; S.Bite = std::max(S.Bite, .07 * Step); S.DragArea *= 1 - .05 * Step; // power alone would only spin the tires
		S.WheelInertia *= Share_(std::array{1., .95, .90}, B, Slot::Clutch); const int Turns = B.Has(Slot::Steer); if (Turns) S.SteerLock = std::max(S.SteerLock, Turns == 1 ? .80 : .98); if (Turns == 2) { S.Bite = std::min(S.Bite, .04); S.Grip *= 1.03; S.RearGrip *= 1.21; S.Slide = .22; S.CgHeight -= .02; } // a drift car: sticky tires to carry speed through the slide
		const double Top = std::min(Turns == 2 ? 92. : 999., std::cbrt(Watts * .94 / (.6 * S.DragArea))), Longer = std::min(1., S.Redline * .97 * Pi / 30 * S.WheelRadius / (Top * S.Gears.back() * S.Final)); const double N = double(S.Gears.size() - 1); for (size_t I = 0; I < S.Gears.size(); I++) S.Gears[I] *= std::pow(Longer, double(I) / N); S.Final *= Set.Gearing;
	}

	std::string Build::Text() const { std::string T = "built " + std::to_string(Parts.size()); for (const uint8_t P : Parts) T += " " + std::to_string(int(P)); if (!bMapped) return T; char L[96]; T += " map"; const auto Put = [&](double V) { std::snprintf(L, sizeof L, " %.6g", V); T += L; }; for (const double V : Is.Spark) Put(V); for (const double V : {Is.Mix, Is.Boost, Is.Limit, Is.Pressure, Is.Bar, Is.Launch, Is.NitrousFrom, Is.NitrousTo, Is.NitrousAfter}) Put(V); for (const double V : Is.ByGear) Put(V); for (const double V : Is.Taper) Put(V); Put(Is.Gearing); Put(Is.Pops); return T; }
	void Build::Read(const std::string& From)
	{
		std::istringstream S(From); std::string W; Build N; if (!(S >> W) || (W != "parts" && W != "built")) return; const bool bOld = W == "parts"; size_t Many = 15; if (!bOld && (!(S >> Many) || Many > 99)) return; /* "parts": from before there were swaps and the rest, fifteen of them */ for (size_t K = 0; K < Many; K++) { int P = 0; if (!(S >> P)) return; if (K < N.Parts.size()) N.Parts[K] = uint8_t(std::clamp(P, 0, int(PartsFor(Slot(K)).size()) - 1)); } if (S >> W && W == "map") // from a file or a friend: anything may stand there
		{
			const auto Get = [&S](double& V, double Low, double High) { double X = 0; if (S >> X && std::isfinite(X)) { V = Clamp(X, Low, High); return true; } return false; }; bool bAll = true; for (double& V : N.Is.Spark) bAll &= Get(V, -10, 60); bAll = bAll && Get(N.Is.Mix, .6, 1.2) && Get(N.Is.Boost, 0, 6) && Get(N.Is.Limit, 3000, 14000) && Get(N.Is.Pressure, 4, 45) && Get(N.Is.Bar, 1, 30) && Get(N.Is.Launch, 0, 14000) && Get(N.Is.NitrousFrom, 0, 14000) && Get(N.Is.NitrousTo, 0, 14000) && Get(N.Is.NitrousAfter, 0, 20); for (double& V : N.Is.ByGear) bAll = bAll && Get(V, 0, 1); if (!bOld) { for (double& V : N.Is.Taper) bAll = bAll && Get(V, 0, 1); bAll = bAll && Get(N.Is.Gearing, .7, 1.4) && Get(N.Is.Pops, 0, 1); } N.bMapped = bAll;
		} *this = N;
	}
}
