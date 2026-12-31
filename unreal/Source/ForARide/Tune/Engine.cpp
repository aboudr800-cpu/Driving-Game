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

	Motor MotorOf(const CarSpec& S)
	{
		struct Known { const char* Id; Motor Is; }; static const std::vector<Known> All = {
			{"m4", {3.0, 9.3, Breath::Turbo, 1.5, 0, "S58, 3.0 straight six, twin turbo"}}, {"svj", {6.5, 11.8, Breath::Plain, 0, 0, "L539, 6.5 V12"}}, {"huracan", {5.2, 12.7, Breath::Plain, 0, 0, "5.2 V10"}}, {"trackhawk", {6.2, 9.5, Breath::Blower, .80, 0, "Hellcat, 6.2 V8, supercharged"}}, {"mclaren", {4.0, 8.7, Breath::Turbo, 1.35, 0, "M840T, 4.0 V8, twin turbo"}},
			{"gt2rs", {3.8, 9.0, Breath::Turbo, 1.55, 0, "3.8 flat six, twin turbo"}}, {"nismo", {2.8, 8.5, Breath::Turbo, 1.0, 0, "RBX-GT2, 2.8 straight six, twin turbo"}}, {"rx7", {2.6, 9.0, Breath::Turbo, .75, 0, "13B, twin rotor, turbo"}}, {"nascar", {5.86, 12.0, Breath::Plain, 0, 0, "358 cubic inch pushrod V8"}}, {"gtd", {5.2, 9.5, Breath::Blower, .85, 0, "Predator, 5.2 V8, supercharged"}}, {"sp3", {6.5, 13.6, Breath::Plain, 0, 0, "F140HC, 6.5 V12"}}, {"gt3r", {4.2, 13.5, Breath::Plain, 0, 0, "4.2 flat six, race built"}}};
		Motor M; bool bKnown = false; for (const Known& K : All) if (S.Id == K.Id) { M = K.Is; bKnown = true; } if (!bKnown) // a car nobody has written about: about 105 Nm a litre without pressure, and a turbo if its note says so
		{
			const std::string& N = S.Note; const auto Has = [&N](const char* W) { return N.find(W) != std::string::npos; }; M.How = Has("urbo") ? Breath::Turbo : Has("upercharged") ? Breath::Blower : Breath::Plain; M.Boost = M.How == Breath::Turbo ? 1 : M.How == Breath::Blower ? .75 : 0; M.Squeeze = M.How == Breath::Plain ? 11 : 9.3; M.Litres = Clamp(S.Torque / (105 * (1 + M.Boost * .85)), 1, 9); char T[48]; std::snprintf(T, sizeof T, "%.1f litres", M.Litres); M.Says = T;
		}
		if (M.Strong <= 0) M.Strong = TopNm(S) * (M.How == Breath::Plain ? 1.25 : 1.4); return M;
	}

	const char* NameOf(Slot S) { static const char* const N[] = {"Block and rods", "Pistons", "Cylinder head", "Camshafts", "Turbo or blower", "Intercooler", "Fuel", "Fuel pumps", "Exhaust", "Nitrous", "Gearbox", "Converter", "Drag tires", "Rear chassis", "Weight"}; return N[size_t(S)]; }
	const std::vector<Part>& PartsFor(Slot S)
	{
		static const std::array<std::vector<Part>, size_t(Slot::Many)> All = {{
			{{"As it came", "Stands what the factory planned, and a little more", 0}, {"Forged rods", "Half as much again before anything bends", 4500}, {"Built block", "Forged throughout, sleeved, 9,000 rpm", 14000, 4}, {"Billet block", "Cut from one piece: over 3,000 hp", 38000, -6}},
			{{"As it came", "", 0}, {"Low compression", "Room for more boost, lazy without it", 2600}, {"High compression", "More from every drop, but it knocks sooner", 2600}},
			{{"As it came", "", 0}, {"Ported", "Breathes better high up", 3200}, {"Race head", "Big valves: much better high up, a little worse low down", 9500}},
			{{"As it came", "", 0}, {"Street cams", "Moves the power up a little", 1400}, {"Race cams", "Weak below, strong above", 2800}, {"Drag cams", "Hardly runs below 4,000 rpm", 4200}},
			{{"As it came", "", 0}, {"Small turbos", "Quick to wake: about 750 hp", 4800, 4}, {"Medium turbo", "The all-rounder: about 1,100 hp", 7200, 6}, {"Large turbo", "Wakes late: about 1,700 hp", 11500, 9}, {"Drag turbo", "Wakes very late: about 2,800 hp", 19000, 14}, {"Twin-screw blower", "All of it at once, from idle, and it costs power to turn", 9800, 26}, {"Centrifugal blower", "Grows with the revs, runs cool", 7600, 14}},
			{{"As it came", "", 0}, {"Large intercooler", "Cooler air on long pulls", 1900, 5}, {"Ice tank", "The coldest air there is, for a short run", 4200, 22}},
			{{"Pump gas, 93", "", 0}, {"E85", "Stands much more boost, and needs a third more of it", 600}, {"Race fuel, 116", "Stands almost anything", 1500}, {"Methanol", "Cold and strong, and needs twice as much", 2400}},
			{{"As they came", "", 0}, {"Bigger pump", "Fuel for about 900 hp of gas", 1100, 1}, {"Two pumps and rails", "Fuel for about 1,700 hp", 3400, 3}, {"Mechanical pump", "Fuel for over 4,000 hp", 7800, 6}},
			{{"As it came", "", 0}, {"Sport exhaust", "Turbos wake a little sooner", 1800, -8}, {"Open headers", "The least in the way, and the loudest", 4400, -19}},
			{{"None", "", 0}, {"75 hp shot", "", 1200, 9}, {"150 hp shot", "", 1900, 11}, {"300 hp shot", "Cool, short and violent", 3900, 16}},
			{{"As it came", "", 0}, {"Quick shifts", "Changes in half the time", 5200, -4}, {"Drag gearbox", "Hardly lets go between two gears", 17500, -9}},
			{{"As it came", "", 0}, {"Launch control", "Holds the revs on the line: up to 4,500 rpm", 2400}, {"Drag converter", "Up to 6,000 rpm, and big turbos awake at the start", 6800, 6}, {"Pro converter", "Up to 7,500 rpm", 12500, 4}},
			{{"As fitted", "", 0}, {"Drag radials", "A good deal more off the line, and less in bends", 1600, 2}, {"Slicks", "Need a burnout. Not for rain, not for corners", 2900, 4}, {"Big slicks", "Fifteen inches wide: for thousands of horsepower on a sticky strip", 5400, 11}},
			{{"As it came", "", 0}, {"Drag shocks", "Lets the weight go to the back", 3200}, {"Four-link and wheelie bar", "The nose may come up, but not over", 14500, 18}},
			{{"As it came", "", 0}, {"Lighter", "Seats, carpets and glass", 3500, -90}, {"Stripped", "Nothing left that does not help", 9500, -180}, {"Drag chassis", "Tubes and carbon", 42000, -330}}}};
		return All[size_t(S)];
	}
	double Build::Price() const { double P = 0; for (size_t S = 0; S < Parts.size(); S++) P += PartsFor(Slot(S))[std::min(size_t(Parts[S]), PartsFor(Slot(S)).size() - 1)].Price; return P; }

	// ---- the engine itself
	struct Fresh { double Mbt, Knock; }; // best moment to light it, and the latest the fuel allows
	struct State { double Pressure, Heat, Squeeze, Octane, Rpm; };
	static double Quirk(const CarSpec& S, const Build& B, int Salt) { uint32_t H = 2166136261u + uint32_t(Salt) * 97; const auto In = [&H](uint32_t V) { H = (H ^ V) * 16777619u; }; for (const char C : S.Id) In(uint8_t(C)); for (const Slot P : {Slot::Pistons, Slot::Head, Slot::Cam, Slot::Charger, Slot::Fuel}) In(uint32_t(B.Has(P)) + 11); H ^= H >> 15; H *= 0x2c1b3c6du; H ^= H >> 13; return double(H & 0xffff) / 32767.5 - 1; } // -1 to 1: no two engines want quite the same, and nobody can look it up
	static Fresh Timing(const State& Q, double Mix) { Fresh F; const double Turns = Q.Rpm / 7000 - .5; F.Mbt = 30 - 4.5 * (Q.Pressure - 1) - 1.3 * (Q.Squeeze - 10) + 8 * Turns; F.Knock = 28 + (Q.Octane - 93) * .9 - 9 * (Q.Pressure - 1) - 2.2 * (Q.Squeeze - 10) - .10 * (Q.Heat - 40) + 6 * Turns + 30 * (.85 - Mix); return F; }
	static double SparkAt(const Map& M, double Share) { if (Share <= BandAt[0]) return M.Spark[0]; for (size_t K = 1; K < size_t(Bands); K++) if (Share <= BandAt[K]) return Mix(M.Spark[K - 1], M.Spark[K], (Share - BandAt[K - 1]) / (BandAt[K] - BandAt[K - 1])); return M.Spark[size_t(Bands) - 1]; }
	static double Burn(double Off) { return std::max(.45, 1 - .0007 * Off * Off); } static double Rich(double L, double Best) { return std::max(.5, 1 - 3.2 * (L - Best) * (L - Best) - (L > 1 ? (L - 1) * 2 : 0)); } static double Heatwork(double Squeeze) { return 1 - std::pow(Squeeze, -.35); }
	struct FuelIs { double Octane, Strong, Needs, Cools; }; static const FuelIs& FuelOf(int N) { static const FuelIs F[] = {{93, 1, 1, 0}, {106, 1.035, 1.35, 14}, {116, 1.01, 1.03, 2}, {120, 1.08, 2.05, 34}}; return F[std::clamp(N, 0, 3)]; } // Needs: how much more has to flow; Cools: degrees that it takes out of the air
	static double PumpOf(const CarSpec& S, int N) { static const double Hp[] = {0, 900, 1700, 4200}, More[] = {1.28, 1.9, 3.2, 6}; const int K = std::clamp(N, 0, 3); return std::max(TopHp(S) * More[K], Hp[K]); }
	static double SqueezeOf(const Motor& M, const Build& B) { const int P = B.Has(Slot::Pistons); return M.Squeeze + (P == 1 ? -1 : P == 2 ? 1.5 : 0); }
	static double RevsOf(const CarSpec& S, const Build& B) { const double Valves = S.Redline * (1 + .045 * B.Has(Slot::Cam) + .03 * B.Has(Slot::Head)), Rods = S.Redline * std::array{1.04, 1.12, 1.24, 1.32}[size_t(std::min(B.Has(Slot::Block), 3))]; return std::min(Valves + S.Redline * .03, Rods); }

	struct Blown { bool bTurbo = false; double Full = 0, Hp = 1e9, Turns = 0; int Kind = 0; }; // Full: rpm at which it is awake; Hp: how much air it can move. Kind 0 nothing, 1 turbo, 2 screw, 3 centrifugal
	static Blown BlownOf(const CarSpec& S, const Motor& M, const Build& B)
	{
		const int C = B.Has(Slot::Charger); Blown O; const double Sooner = 1 - .035 * B.Has(Slot::Exhaust); if (C >= 1 && C <= 4) { O.Hp = std::array{750., 1100., 1700., 2800.}[size_t(C - 1)] * (.8 + .2 * std::min(1.6, M.Litres / 3)); O.Full = (1450 + 4.3 * O.Hp / M.Litres) * Sooner; O.Kind = 1; return O; } if (C == 5) { O.Kind = 2; O.Hp = 420 + 190 * M.Litres; return O; } if (C == 6) { O.Kind = 3; O.Hp = 480 + 210 * M.Litres; return O; }
		O.Hp = TopHp(S) * 1.42; if (M.How == Breath::Blower) { O.Kind = 2; return O; } if (M.How == Breath::Plain) return O; O.Kind = 1; O.Full = 3000; for (const Pair& P : S.Pull.Points) if (P[1] >= .97) { O.Full = P[0]; break; } O.Full *= Sooner; return O;
	}
	static double Awake(const Blown& W, double Rpm, double Boost, double Limit) { if (W.Kind == 1) { const double Full = W.Full * (1 + .05 * std::max(0., Boost - 1.5)); return Clamp(Rise((Rpm - Full * .82) / (Full * .07)) * 1.0, 0, 1); } if (W.Kind == 2) return Clamp(.55 + Rpm / 5200, 0, 1); if (W.Kind == 3) return std::pow(Clamp(Rpm / Limit, 0, 1.1), 1.8); return 0; }
	static double Eats(const Blown& W, double Boost, double Rpm, const Motor& M) { return W.Kind == 2 ? 21 * M.Litres * Boost * (.6 + .4 * Rpm / 6000) : W.Kind == 3 ? 9 * M.Litres * Boost * Rpm / 6000 : 0; } // newton metres to turn it
	static double Warm(double Boost, int Cooler, int Kind, double Over) { const double Hot = 298 * (std::pow(1 + std::max(0., Boost), .283) - 1) / (Kind == 2 ? .62 : Kind == 3 ? .76 : .72) * (1 + Over), Keeps = std::array{.30, .18, .06}[size_t(std::clamp(Cooler, 0, 2))]; return 25 + Hot * Keeps - (Cooler == 2 && Boost > 0 ? 10 : 0); }
	static double Drags(const Motor& M, double Rpm) { const double T = Rpm / 7000; return M.Litres * (5 + 7 * T * T); }
	static double StockNm(const CarSpec& S, double Rpm) { const Pair& L = S.Pull.Points.back(); const double T = S.Pull.At(Rpm) * S.Torque; return Rpm > L[0] ? T * std::max(.1, 1 - (Rpm / L[0] - 1) * 2.4) : T; }

	Map FactoryMap(const CarSpec& S)
	{
		const Motor M = MotorOf(S); Map O; O.Boost = M.Boost; O.Limit = S.Redline; O.Mix = M.How == Breath::Plain ? .88 : .84; const Build None; const Blown W = BlownOf(S, M, None);
		for (size_t K = 0; K < size_t(Bands); K++) { const double Rpm = BandAt[K] * S.Redline, Bar = M.Boost * Awake(W, Rpm, M.Boost, S.Redline); const Fresh F = Timing({1 + Bar, Warm(Bar, 0, W.Kind, 0), M.Squeeze, 93, Rpm}, O.Mix); O.Spark[K] = std::floor(std::min(F.Mbt, F.Knock) - 2.5); } return O; // the maker leaves some for a hot day and bad gas
	}
	static double Tame(const Blown& W, const Motor& M, const Build& B) { return W.Kind == 0 ? 0 : W.Kind > 1 ? (B.Has(Slot::Charger) ? .6 : M.Boost) : B.Has(Slot::Charger) ? std::max(M.Boost, .8 + .25 * B.Has(Slot::Charger)) : M.Boost; }
	Map ShopMap(const CarSpec& S, const Build& B)
	{
		{ Build Bare = B; Bare.bMapped = false; if (Bare.Plain()) return FactoryMap(S); } const Motor M = MotorOf(S); const Blown W = BlownOf(S, M, B); const FuelIs& Fu = FuelOf(B.Has(Slot::Fuel)); Map O = FactoryMap(S); O.Launch = std::array{0., 3000., 3800., 4800.}[size_t(std::min(B.Has(Slot::Converter), 3))]; O.Pressure = std::array{26., 22., 16., 11.}[size_t(std::min(B.Has(Slot::Tires), 3))]; O.Bar = 7; O.Boost = Tame(W, M, B); O.Limit = std::floor(std::min(RevsOf(S, B), S.Redline * (1 + .03 * B.Has(Slot::Cam))) / 50) * 50; O.Mix = W.Kind ? .80 : .85;
		for (int Try = 0; Try < 24; Try++)
		{
			for (size_t K = 0; K < size_t(Bands); K++) { const double Rpm = BandAt[K] * S.Redline, Bar = O.Boost * Awake(W, Rpm, O.Boost, O.Limit); const Fresh F = Timing({1 + Bar, Warm(Bar, B.Has(Slot::Cooler), W.Kind, 0) - Fu.Cools, SqueezeOf(M, B), Fu.Octane, Rpm}, O.Mix); O.Spark[K] = std::floor(std::min(F.Mbt, F.Knock) - 5); }
			Build T = B; T.bMapped = true; T.Is = O; const Sheet_ D = Dyno(S, T); if (!W.Kind || (D.Fuel < .90 && D.Load < .84)) break; O.Boost = std::floor(O.Boost * 92) / 100; // no more than pumps and rods stand
		}
		return O;
	}

	Row Pull(const CarSpec& S, const Motor& M, const Build& B, double Rpm, bool bNitrous)
	{
		static thread_local std::string Of; static thread_local Map Came; if (Of != S.Id) { Of = S.Id; Came = FactoryMap(S); } const Map& Is = B.bMapped ? B.Is : Came; const Build None; const Blown Was = BlownOf(S, M, None), W = BlownOf(S, M, B); const FuelIs& Fu = FuelOf(B.Has(Slot::Fuel)); const double U = Rpm / S.Redline, Bar0 = M.Boost * Awake(Was, Rpm, M.Boost, S.Redline);
		// What it burnt as it came, at this speed: what the maker says it gave, and what it lost on the way.
		const double Best0 = Came.Mix, Mbt0 = Timing({1 + Bar0, Warm(Bar0, 0, Was.Kind, 0), M.Squeeze, 93, Rpm}, Came.Mix).Mbt, Lost0 = Drags(M, Rpm) + Eats(Was, Bar0, Rpm, M), Burnt = StockNm(S, Rpm) + Lost0, T0 = 273 + Warm(Bar0, 0, Was.Kind, 0), Good0 = Burn(SparkAt(Came, U) - Mbt0);
		// And what it burns now.
		const double Cam = B.Has(Slot::Cam), Head = B.Has(Slot::Head), Breathes = Clamp(1 + Cam * .075 * (U - .62) / .38, .5, 1.5) * (1 + Head * (.012 + .05 * Clamp((U - .5) / .5, -.6, 1.3))) * (1 + B.Has(Slot::Exhaust) * .018 * Clamp(U * 1.3, 0, 1.3)), Squeeze = SqueezeOf(M, B), Own = Quirk(S, B, 1) * 2.6 * (B.Plain() ? 0 : 1), BestMix = Best0 + Quirk(S, B, 2) * .022 * (B.Plain() ? 0 : 1), Pump = PumpOf(S, B.Has(Slot::Pump));
		const double Kindly = Heatwork(Squeeze) / Heatwork(M.Squeeze) * Fu.Strong; Row R; R.Rpm = Rpm; double Asked = (W.Kind ? std::max(0., Is.Boost) : 0) * Awake(W, Rpm, Is.Boost, Is.Limit), Over = 0, Lambda = Is.Mix, Nm = 0;
		for (int K = 0; K < 14; K++) // pressure, heat, fuel and power hang on each other
		{
			R.Heat = Warm(Asked, B.Has(Slot::Cooler), W.Kind, Over) - Fu.Cools; const Fresh F = Timing({1 + Asked, R.Heat, Squeeze, Fu.Octane, Rpm}, Lambda); const double Gas = bNitrous && Rpm >= Is.NitrousFrom && Rpm <= Is.NitrousTo ? std::array{0., 75., 150., 300.}[size_t(std::min(B.Has(Slot::Nitrous), 3))] : 0, Wants = SparkAt(Is, U), Limit = F.Knock + (B.Plain() ? 3 : 0) - Gas * .016; R.Knock = std::max(0., Wants - Limit); R.Spark = Wants - R.Knock * 3.4; // the computer hears it, and takes back a good deal more
			const double Now = Burnt * (1 + Asked) / (1 + Bar0) * T0 / (273 + R.Heat) * Breathes * Kindly * Burn(R.Spark - F.Mbt - Own) / Good0 * Rich(Lambda, BestMix) / Rich(Came.Mix, Best0) - Drags(M, Rpm) - Eats(W, Asked, Rpm, M) + Gas * 7127 / std::max(Rpm, 2500.); Nm = K ? Mix(Nm, Now, .6) : Now;
			const double Air = HpOf(Nm - Gas * 7127 / std::max(Rpm, 2500.) + Drags(M, Rpm), Rpm); Over = std::max(0., Air / W.Hp - .8) * 1.4; if (W.Kind && Air > W.Hp) Asked *= std::pow(W.Hp / Air, .8); R.Fuel = HpOf(std::max(0., Nm), Rpm) * Fu.Needs * (.85 / std::max(.6, Is.Mix)) / Pump; Lambda = R.Fuel > 1 ? Mix(Lambda, Is.Mix * R.Fuel, .5) : Mix(Lambda, Is.Mix, .5);
		}
		R.Nm = std::max(0., Nm); R.Boost = Asked; R.Mix = Lambda; const double Stands = M.Strong * std::array{1., 1.55, 2.5, 4.4}[size_t(std::min(B.Has(Slot::Block), 3))]; R.Load = R.Nm / Stands; R.Hp = HpOf(R.Nm, Rpm); return R;
	}

	Sheet_ Dyno(const CarSpec& S, const Build& B, bool bNitrous)
	{
		const Motor M = MotorOf(S); const Map Is = B.bMapped ? B.Is : FactoryMap(S); Sheet_ O; for (double Rpm = std::max(1000., std::ceil(S.Idle / 250) * 250); Rpm <= Is.Limit + 1; Rpm += 125)
		{
			const Row R = Pull(S, M, B, Rpm, bNitrous); O.Rows.push_back(R); if (R.Hp > O.Hp) { O.Hp = R.Hp; O.HpAt = Rpm; } if (R.Nm > O.Nm) { O.Nm = R.Nm; O.NmAt = Rpm; } O.Knock = std::max(O.Knock, R.Knock); O.Load = std::max(O.Load, R.Load); O.Fuel = std::max(O.Fuel, R.Fuel); O.Heat = std::max(O.Heat, R.Heat);
		}
		double From = 0, To = 0; for (const Row& R : O.Rows) if (R.Knock > .5) { if (From == 0) From = R.Rpm; To = R.Rpm; } char T[128]; const auto Say = [&](const char* How, auto... X) { std::snprintf(T, sizeof T, How, X...); O.Says.push_back(T); };
		if (O.Knock > .5) Say("It knocks from %.0f to %.0f rpm: less ignition there, less boost, or better fuel", From, To); if (O.Fuel > 1) Say("The pumps give up at %.0f%%: it runs lean at the top", O.Fuel * 100); if (O.Load > 1) Say("%.0f%% of what the rods stand: this will not last", O.Load * 100); if (Is.Limit > RevsOf(S, B) + 1) Say("The valves cannot follow above %.0f rpm", RevsOf(S, B)); if (O.Heat > 85) Say("The air goes in at %.0f\xC2\xB0" "F: a better intercooler would help", O.Heat * 1.8 + 32); if (O.Says.empty()) O.Says.push_back("Runs clean"); return O;
	}

	CarSpec Fitted(const CarSpec& Stock, const Build& B, bool bNitrous)
	{
		if (B.Plain()) return Stock; CarSpec S = Stock; const Motor M = MotorOf(Stock); const Map Is = B.bMapped ? B.Is : FactoryMap(Stock); const double Limit = std::min(Is.Limit, RevsOf(Stock, B)); std::vector<Pair> P; double Most = 1; const double Stands = M.Strong * std::array{1., 1.55, 2.5, 4.4}[size_t(std::min(B.Has(Slot::Block), 3))] * 1.12;
		for (double Rpm = 750; Rpm < Limit + 249; Rpm += 250) { const double Nm = std::min(Pull(Stock, M, B, Rpm, bNitrous).Nm, Stands); P.push_back({Rpm, Nm}); Most = std::max(Most, Nm); } // before anything breaks the computer closes the throttle
		for (Pair& Q : P) Q[1] /= Most; S.Pull.Points = P; S.Torque = Most; S.Redline = Limit; for (size_t K = 0; K < B.Parts.size(); K++) S.Mass += PartsFor(Slot(K))[std::min(size_t(B.Parts[K]), PartsFor(Slot(K)).size() - 1)].Mass; S.Mass = std::max(S.Mass, Stock.Mass * .62); S.ShiftTime *= std::array{1., .5, .22}[size_t(std::min(B.Has(Slot::Gearbox), 2))]; if (const int E = B.Has(Slot::Exhaust)) { S.SoundGain *= 1 + .13 * E; S.SoundBright *= 1 + .18 * E; S.SoundPops = std::max(S.SoundPops, .4 + .3 * E); } if (const int C = B.Has(Slot::Charger); C && C < 5) S.SoundWhistle = std::max(S.SoundWhistle, .5 + .25 * C); return S;
	}
	void Finish(CarSpec& S, const CarSpec& Stock, const Build& B)
	{
		if (B.Plain()) return; const Map Set = B.bMapped ? B.Is : ShopMap(Stock, B); StripNow& Q = S.Strip; Q.Stall = std::min(Set.Launch, std::array{0., 4500., 6000., 7500.}[size_t(std::min(B.Has(Slot::Converter), 3))]); if (Q.Stall > 0) Q.Stall = Clamp(Q.Stall, S.Idle * 1.5, S.Redline * .92);
		if (const Motor Of = MotorOf(Stock); Of.How != Breath::Plain || B.Has(Slot::Charger)) { Q.bByGear = true; for (size_t K = 0; K < Q.ByGear.size(); K++) Q.ByGear[K] = (1 + Set.Boost * Clamp(Set.ByGear[K], 0, 1)) / (1 + Set.Boost); } // less boost, less force
		if (const int N = B.Has(Slot::Nitrous)) { Q.Nitrous = std::array{0., 75., 150., 300.}[size_t(std::min(N, 3))]; Q.NitrousFrom = Set.NitrousFrom; Q.NitrousTo = Set.NitrousTo; Q.NitrousAfter = Set.NitrousAfter; }
		if (const int T = B.Has(Slot::Tires)) // the best pressure hangs on the weight on them, the size, and a little on the car
		{
			const double Best = std::array{0., 19., 13., 8.}[size_t(std::min(T, 3))] * std::sqrt(S.Mass * (1 - S.FrontWeight) / 760) * (1 + .09 * Quirk(Stock, B, 3)), Off = (Set.Pressure - Best) / Best; Q.Hold = std::array{1., 1.32, 1.75, 2.30}[size_t(std::min(T, 3))] * std::max(.72, 1 - .9 * Off * Off); Q.Hold = std::max(1.02, Q.Hold); Q.Warm = std::array{0., .12, .24, .30}[size_t(std::min(T, 3))]; for (size_t A = 0; A < 2; A++) { S.Tires[A].Lat *= std::array{1., .92, .80, .72}[size_t(std::min(T, 3))]; S.Tires[A].Wet = std::max(S.Tires[A].Wet, .08 * T); }
		}
		if (const int K = B.Has(Slot::Chassis)) { Q.Lifts = K == 1 ? .45 : 1; Q.Bar = (K == 1 ? 6 : Clamp(Set.Bar, 2, 25)) * Pi / 180; }
 const double Watts = TopHp(S) * 745.7, Step = Clamp(std::log(TopHp(S) / std::max(1., TopHp(Stock))) / std::log(2.2) * 3, 0, 3); S.Grip *= 1 + .02 * Step; S.Bite = std::max(S.Bite, .07 * Step); S.DragArea *= 1 - .05 * Step; // as with the tunes of the garage, Driving/CarSpec.cpp
		const double Top = std::cbrt(Watts * .94 / (.6 * S.DragArea)), Longer = std::min(1., S.Redline * .97 * Pi / 30 * S.WheelRadius / (Top * S.Gears.back() * S.Final)); const double N = double(S.Gears.size() - 1); for (size_t I = 0; I < S.Gears.size(); I++) S.Gears[I] *= std::pow(Longer, double(I) / N);
	}

	std::string Build::Text() const { std::string T = "parts"; for (const uint8_t P : Parts) T += " " + std::to_string(int(P)); if (!bMapped) return T; char L[96]; T += " map"; const auto Put = [&](double V) { std::snprintf(L, sizeof L, " %.6g", V); T += L; }; for (const double V : Is.Spark) Put(V); for (const double V : {Is.Mix, Is.Boost, Is.Limit, Is.Pressure, Is.Bar, Is.Launch, Is.NitrousFrom, Is.NitrousTo, Is.NitrousAfter}) Put(V); for (const double V : Is.ByGear) Put(V); return T; }
	void Build::Read(const std::string& From)
	{
		std::istringstream S(From); std::string W; Build N; if (!(S >> W) || W != "parts") return; for (size_t K = 0; K < N.Parts.size(); K++) { int P = 0; if (!(S >> P)) return; N.Parts[K] = uint8_t(std::clamp(P, 0, int(PartsFor(Slot(K)).size()) - 1)); } if (S >> W && W == "map") // from a file or a friend: anything may stand there
		{
			const auto Get = [&S](double& V, double Low, double High) { double X = 0; if (S >> X && std::isfinite(X)) { V = Clamp(X, Low, High); return true; } return false; }; bool bAll = true; for (double& V : N.Is.Spark) bAll &= Get(V, -10, 60); bAll = bAll && Get(N.Is.Mix, .6, 1.2) && Get(N.Is.Boost, 0, 6) && Get(N.Is.Limit, 3000, 14000) && Get(N.Is.Pressure, 4, 45) && Get(N.Is.Bar, 1, 30) && Get(N.Is.Launch, 0, 14000) && Get(N.Is.NitrousFrom, 0, 14000) && Get(N.Is.NitrousTo, 0, 14000) && Get(N.Is.NitrousAfter, 0, 20); for (double& V : N.Is.ByGear) bAll = bAll && Get(V, 0, 1); N.bMapped = bAll;
		} *this = N;
	}
}
