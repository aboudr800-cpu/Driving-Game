#include "Tune/Builds.h"
#include <algorithm>
#include <cmath>

namespace Ride::Bay
{
	const char* NameOf(For F) { static const char* const N[] = {"Street", "Track", "Drift", "Strip", "Engine swaps"}; return N[std::min(size_t(F), std::size(N) - 1)]; }
	const std::vector<Ready>& ReadyBuilds()
	{
		using S = Slot; const auto Fit = [](std::initializer_list<std::pair<Slot, int>> P) { Build B; for (const auto& [K, N] : P) B.Parts[size_t(K)] = uint8_t(N); return B; };
		static const std::vector<Ready> All = {
			{"As it came", "Nothing but what the factory put in", For::Street, {}},
			{"Stage 1", "A laptop, an intake and better gas. Back to stock in an hour", For::Street, Fit({{S::Intake, 1}, {S::Fuel, 4}}), Care::Street},
			{"Stage 2", "Exhaust, intercooler, pump and a map to match", For::Street, Fit({{S::Intake, 1}, {S::Exhaust, 1}, {S::Cooler, 1}, {S::Pump, 1}, {S::Fuel, 1}, {S::Brakes, 1}}), Care::Street, 1, .3},
			{"Stage 3", "Bigger turbos, or the first ones, and rods to stand it", For::Street, Fit({{S::Block, 1}, {S::Charger, 7}, {S::Intake, 2}, {S::Exhaust, 1}, {S::Cooler, 1}, {S::Pump, 2}, {S::Fuel, 1}, {S::Cam, 1}, {S::Clutch, 1}, {S::Brakes, 1}}), Care::Street, 1, .4},
			{"Sleeper", "As quiet as it left the factory, and nothing like it", For::Street, Fit({{S::Block, 2}, {S::Charger, 8}, {S::Cooler, 3}, {S::Exhaust, 3}, {S::Pump, 2}, {S::Fuel, 1}, {S::Head, 1}, {S::Clutch, 1}, {S::Brakes, 1}}), Care::Street},
			{"Supercharged", "All of it the moment the foot goes down", For::Street, Fit({{S::Block, 1}, {S::Charger, 5}, {S::Cooler, 3}, {S::Exhaust, 1}, {S::Pump, 2}, {S::Fuel, 1}, {S::Cam, 1}}), Care::Street},
			{"Street king", "Four figures, and still goes for groceries", For::Street, Fit({{S::Block, 2}, {S::Charger, 9}, {S::Cooler, 1}, {S::Exhaust, 2}, {S::Pump, 3}, {S::Fuel, 5}, {S::Head, 1}, {S::Cam, 1}, {S::Gearbox, 1}, {S::Clutch, 2}, {S::Diff, 1}, {S::Brakes, 2}}), Care::Race, 1, .5},

			{"Track day", "Brakes and a differential first, power after", For::Track, Fit({{S::Intake, 1}, {S::Exhaust, 1}, {S::Cooler, 3}, {S::Fuel, 4}, {S::Diff, 1}, {S::Brakes, 1}, {S::Aero, 1}, {S::Weight, 1}}), Care::Street},
			{"Endurance", "Nothing near its limit: runs all night", For::Track, Fit({{S::Block, 2}, {S::Intake, 2}, {S::Exhaust, 1}, {S::Cooler, 3}, {S::Pump, 2}, {S::Fuel, 4}, {S::Cam, 1}, {S::Head, 1}, {S::Gearbox, 3}, {S::Diff, 1}, {S::Brakes, 3}, {S::Aero, 2}, {S::Weight, 2}}), Care::Safe},
			{"Screamer", "No turbo added: cams, valves and throttles, far past the red line", For::Track, Fit({{S::Block, 2}, {S::Pistons, 2}, {S::Head, 3}, {S::Cam, 2}, {S::Intake, 3}, {S::Exhaust, 2}, {S::Fuel, 2}, {S::Pump, 1}, {S::Clutch, 2}, {S::Gearbox, 3}, {S::Diff, 1}, {S::Brakes, 2}, {S::Aero, 1}, {S::Weight, 1}}), Care::Race, 1.06, .3},
			{"Time attack", "One lap, and nothing left over", For::Track, Fit({{S::Block, 2}, {S::Charger, 8}, {S::Control, 2}, {S::Intake, 2}, {S::Exhaust, 2}, {S::Cooler, 3}, {S::Pump, 3}, {S::Fuel, 5}, {S::Head, 1}, {S::Cam, 1}, {S::Gearbox, 3}, {S::Clutch, 2}, {S::Diff, 1}, {S::Axles, 2}, {S::Brakes, 3}, {S::Aero, 2}, {S::Weight, 2}}), Care::Race, 1, .8},
			{"Top speed", "Long gears and a slippery body, for the longest road there is", For::Track, Fit({{S::Block, 2}, {S::Charger, 3}, {S::Cooler, 1}, {S::Intake, 2}, {S::Exhaust, 2}, {S::Pump, 3}, {S::Fuel, 2}, {S::Head, 2}, {S::Cam, 2}, {S::Gearbox, 1}, {S::Brakes, 2}, {S::Aero, 3}}), Care::Race, .94},

			{"First slides", "More lock, both wheels together, rear wheels only", For::Drift, Fit({{S::Steer, 1}, {S::Diff, 2}, {S::Axles, 1}, {S::Exhaust, 1}, {S::Intake, 1}, {S::Clutch, 1}}), Care::Street, 1.05, .5},
			{"Street drift", "Power that is there at once, and lock to hold it", For::Drift, Fit({{S::Block, 1}, {S::Charger, 7}, {S::Control, 1}, {S::Steer, 1}, {S::Diff, 2}, {S::Axles, 1}, {S::Exhaust, 2}, {S::Cooler, 1}, {S::Pump, 1}, {S::Fuel, 1}, {S::Clutch, 2}, {S::Weight, 1}}), Care::Street, 1.05, .7},
			{"Competition drift", "Smoke from the first corner to the last", For::Drift, Fit({{S::Block, 2}, {S::Charger, 8}, {S::Control, 2}, {S::Steer, 2}, {S::Diff, 2}, {S::Axles, 1}, {S::Exhaust, 4}, {S::Cooler, 3}, {S::Pump, 3}, {S::Fuel, 1}, {S::Head, 1}, {S::Cam, 1}, {S::Gearbox, 3}, {S::Clutch, 2}, {S::Weight, 2}, {S::Brakes, 1}}), Care::Street, 1, 1},
			{"Drift, four rotors", "Screams sideways. 1,500 hp and more", For::Drift, Fit({{S::Swap, 4}, {S::Block, 3}, {S::Charger, 9}, {S::Control, 2}, {S::Steer, 2}, {S::Diff, 2}, {S::Axles, 1}, {S::Exhaust, 4}, {S::Cooler, 2}, {S::Pump, 3}, {S::Fuel, 3}, {S::Head, 1}, {S::Gearbox, 3}, {S::Clutch, 2}, {S::Weight, 2}, {S::Brakes, 1}}), Care::Race, 1, 1},

			{"Bracket racer", "The same time every run. Simple, cheap, hard to beat", For::Strip, Fit({{S::Exhaust, 2}, {S::Intake, 1}, {S::Fuel, 2}, {S::Pump, 1}, {S::Cam, 1}, {S::Converter, 1}, {S::Tires, 1}, {S::Chassis, 1}, {S::Weight, 1}}), Care::Safe},
			{"On the bottle", "A plain engine and 150 horsepower out of a can", For::Strip, Fit({{S::Block, 1}, {S::Exhaust, 2}, {S::Intake, 1}, {S::Cooler, 1}, {S::Fuel, 2}, {S::Pump, 2}, {S::Nitrous, 2}, {S::Converter, 1}, {S::Tires, 1}, {S::Chassis, 1}}), Care::Street},
			{"Big street", "Drives there, runs tens, drives home", For::Strip, Fit({{S::Block, 1}, {S::Charger, 2}, {S::Cooler, 1}, {S::Exhaust, 1}, {S::Fuel, 1}, {S::Pump, 2}, {S::Cam, 1}, {S::Head, 1}, {S::Tires, 1}, {S::Converter, 1}}), Care::Street},
			{"Roll racer", "From sixty upward nobody comes past", For::Strip, Fit({{S::Block, 2}, {S::Charger, 3}, {S::Cooler, 2}, {S::Exhaust, 2}, {S::Fuel, 5}, {S::Pump, 3}, {S::Cam, 2}, {S::Head, 1}, {S::Gearbox, 1}, {S::Clutch, 2}, {S::Tires, 1}, {S::Aero, 3}}), Care::Race, .96},
			{"Small tire", "Ten inches of slick and far too much power", For::Strip, Fit({{S::Block, 2}, {S::Charger, 3}, {S::Cooler, 2}, {S::Exhaust, 2}, {S::Fuel, 2}, {S::Pump, 3}, {S::Cam, 2}, {S::Head, 2}, {S::Gearbox, 1}, {S::Weight, 2}, {S::Tires, 2}, {S::Converter, 2}, {S::Chassis, 1}}), Care::Street},
			{"Pro mod", "Hardly a car any more. Wheels up, parachute out", For::Strip, Fit({{S::Block, 3}, {S::Charger, 4}, {S::Cooler, 2}, {S::Exhaust, 2}, {S::Fuel, 3}, {S::Pump, 3}, {S::Cam, 3}, {S::Head, 2}, {S::Gearbox, 2}, {S::Weight, 3}, {S::Pistons, 1}, {S::Tires, 3}, {S::Converter, 3}, {S::Chassis, 2}, {S::Diff, 3}}), Care::Race},

			{"2JZ, single turbo", "The one everybody knows: a big turbo on an iron block", For::Swaps, Fit({{S::Swap, 1}, {S::Block, 1}, {S::Charger, 2}, {S::Cooler, 1}, {S::Exhaust, 1}, {S::Fuel, 1}, {S::Pump, 2}, {S::Cam, 1}, {S::Control, 1}}), Care::Street, 1, .5},
			{"LS7, cammed", "Seven litres that lope at the lights", For::Swaps, Fit({{S::Swap, 2}, {S::Cam, 2}, {S::Head, 1}, {S::Intake, 1}, {S::Exhaust, 2}, {S::Fuel, 4}, {S::Pump, 1}}), Care::Street, 1, .4},
			{"Hellcat, fed well", "The blower whines, the tires give up", For::Swaps, Fit({{S::Swap, 3}, {S::Block, 1}, {S::Intake, 2}, {S::Cooler, 3}, {S::Exhaust, 1}, {S::Fuel, 1}, {S::Pump, 2}, {S::Clutch, 2}}), Care::Street},
			{"Four rotors, no turbo", "9,500 rpm and nothing in the pipes", For::Swaps, Fit({{S::Swap, 4}, {S::Intake, 3}, {S::Exhaust, 4}, {S::Head, 1}, {S::Fuel, 2}, {S::Pump, 1}, {S::Clutch, 2}, {S::Weight, 1}}), Care::Race, 1.04, .8},
			{"V12 heart", "Six and a half litres where they never belonged", For::Swaps, Fit({{S::Swap, 6}, {S::Intake, 2}, {S::Exhaust, 2}, {S::Fuel, 2}, {S::Pump, 1}, {S::Brakes, 2}}), Care::Race, 1, .4},
			{"632 on the bottle", "1,000 hp from the crate, and 300 more in a can", For::Swaps, Fit({{S::Swap, 8}, {S::Block, 1}, {S::Exhaust, 2}, {S::Intake, 1}, {S::Fuel, 2}, {S::Pump, 2}, {S::Nitrous, 3}, {S::Gearbox, 1}, {S::Converter, 2}, {S::Tires, 2}, {S::Chassis, 1}}), Care::Street}};
		return All;
	}
	std::vector<const Ready*> ReadyFor(For F) { std::vector<const Ready*> O; for (const Ready& R : ReadyBuilds()) if (R.Is == F) O.push_back(&R); return O; }
	Build Make(const CarSpec& Stock, const Ready& R)
	{
		Build B = R.Of; for (size_t K = 0; K < B.Parts.size(); K++) if (Same(Stock, Slot(K), B.Parts[K])) B.Parts[K] = 0; if (B.Plain() && R.How == Care::Safe) return B;
		if (MotorOf(Hearted(Stock, B)).How != Breath::Turbo && !B.Has(Slot::Charger)) B.Parts[size_t(Slot::Control)] = 0; // nothing there to blow off
		B.bMapped = true; B.Is = ShopMap(Stock, B, R.How); B.Is.Gearing = R.Gearing; B.Is.Pops = R.Pops; return B;
	}
	Build Carried(const CarSpec& Stock, int Tune)
	{
		if (Tune <= 0) return {}; Mods M; M.Engine = Tune; const bool bBig = Tune > 3 && Stock.Big; const double Want = Stock.Fitted(M).Horsepower(); Build Best; double Off = 1e9; const auto Try = [&](const Ready& R) { const Build B = Make(Stock, R); const double Is = Dyno(Stock, B).Hp, D = std::abs(std::log(Is / Want)); if (D < Off) { Off = D; Best = B; } };
		if (bBig && Stock.Big->bDrift) { for (const Ready& R : ReadyBuilds()) if (R.Is == For::Drift && R.Of.Has(Slot::Swap)) Try(R); return Best; } for (const Ready& R : ReadyBuilds()) if (R.Is == For::Street && !R.Of.Plain()) Try(R); if (bBig) for (const Ready& R : ReadyBuilds()) if (R.Is == For::Strip && !R.Of.Has(Slot::Nitrous) && R.Of.Has(Slot::Charger)) { Ready Q = R; for (const Slot S : {Slot::Tires, Slot::Converter, Slot::Chassis, Slot::Weight}) Q.Of.Parts[size_t(S)] = 0; Q.How = Care::Race; Try(Q); } return Best; // no slicks and no cage on a car that had none
	}
}
