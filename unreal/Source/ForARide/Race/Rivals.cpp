#include "Race/Rivals.h"
#include "Tune/Builds.h"
#include <algorithm>
#include <cmath>
#include <iterator>

namespace Ride
{
	Luck::Luck(uint32_t Seed) : State(Seed * 0x9E3779B9u + 0x7F4A7C15u) { for (int K = 0; K < 3; K++) { State ^= State >> 16; State *= 0x45d9f3bu; } State ^= State >> 16; }
	double Luck::Any() { State += 0x6D2B79F5u; uint32_t T = State; T = (T ^ (T >> 15)) * (T | 1u); T ^= T + (T ^ (T >> 7)) * (T | 61u); return (T ^ (T >> 14)) / 4294967296.; }
	double Luck::Bell() { return (Any() + Any() + Any() - 1.5) / .75; }

	const std::string& Stranger::CarId() const { return CarCards()[size_t(Wears.Car)].Id; } const std::string& Stranger::CarName() const { return CarCards()[size_t(Wears.Car)].Name; }

	using Bay::Slot;
	// The sorts of people. Engine, Fuel, Drive, Light: how far they went with what makes air, what feeds it, gearbox, clutch and tires, and weight, each from and to, as a share of everything there is. Show: how much of it one sees. Tuner: 0 nobody touched the map, 1 as good as a professional. Skill: at the wheel.
	struct Sort { const char* Name; double Often, OftenStrip; std::array<double, 2> Engine, Fuel, Drive, Light; double Gas, Show; std::array<double, 2> Tuner, Skill; double Bold; std::vector<const char*> Says; };
	static const std::vector<Sort>& Sorts()
	{
		static const std::vector<Sort> All = {
			{"stock", 27, 24, {0, 0}, {0, 0}, {0, 0}, {0, 0}, 0, .12, {0, 0}, {.05, .8}, .2, {"Just wants to see what it does.", "First time here.", "Drove it here, and has to drive it home.", "Still has the baby seat in it.", "Asks where one has to stop."}},
			{"bolt-ons", 25, 23, {0, .16}, {.1, .45}, {0, .35}, {0, .35}, .06, .35, {.1, .7}, {.2, .75}, .4, {"Did it all in the driveway.", "Exhaust, intake, good to go.", "Sounds angry at idle.", "Says it's quicker than it looks.", "Bought the parts from a friend."}},
			{"show car", 11, 9, {0, .15}, {0, .3}, {0, .2}, {0, .1}, .05, 1, {0, .4}, {.05, .6}, .45, {"Won a trophy for the paint.", "Please don't touch it.", "Cleaned the tires before the burnout.", "The wheels cost more than the engine."}},
			{"sleeper", 6, 8, {.45, 1}, {.6, 1}, {.4, 1}, {.2, .7}, .3, 0, {.6, 1}, {.5, 1}, .8, {"Says it's stock.", "Nobody has seen the engine bay.", "Loud, and looks slow.", "Asked who is fast around here.", "It belongs to their grandmother."}},
			{"big turbo", 9, 10, {.4, .8}, {.4, .9}, {.15, .7}, {0, .5}, .1, .45, {.3, .9}, {.2, .85}, .65, {"All of it comes in at five thousand.", "Has a laptop on the passenger seat.", "Won the last three.", "Wait until it wakes up."}},
			{"nitrous", 6, 7, {0, .5}, {.3, .8}, {.2, .8}, {0, .5}, 1, .4, {.2, .85}, {.2, .8}, .75, {"Two purge lines, one bottle.", "Smells like a dentist.", "The bottle is warm already.", "Says there's no bottle."}},
			{"drag car", 2, 8, {.7, 1}, {.8, 1}, {.75, 1}, {.6, 1}, .45, .3, {.75, 1}, {.6, 1}, .7, {"Came on a trailer.", "Trailer has out-of-state plates.", "Does this every weekend.", "Doesn't talk much.", "Brought their own tires, and their own crew."}},
			{"track car", 14, 3, {0, .35}, {.1, .5}, {.1, .4}, {.4, .9}, 0, .4, {.4, .95}, {.6, 1}, .45, {"Knows every curb here by name.", "Counts tenths in their sleep.", "Has a spreadsheet for tire pressures.", "Coaches on weekdays."}},
			{"project", 8, 8, {0, 1}, {0, .7}, {0, 1}, {0, .6}, .25, .5, {0, .5}, {.1, .8}, .5, {"Finished it last night. Almost.", "Ran out of money halfway.", "There's a bag of bolts left over.", "The dash lights are supposed to be on."}},
			{"trophy", 7, 5, {0, 0}, {0, .1}, {0, 0}, {0, 0}, 0, .3, {0, 0}, {0, .35}, .9, {"Bought it last week.", "Told everybody what it cost.", "Has a driver for the weekdays.", "Never lost a race. Never drove one."}},
			{"old hand", 7, 7, {.1, .5}, {.2, .6}, {.2, .7}, {.1, .5}, .1, .1, {.6, 1}, {.85, 1}, .6, {"Raced here before it was paved.", "Hands like a surgeon.", "Built the engine twice, to be sure.", "Doesn't look at the clock."}},
			{"wild tune", 6, 7, {.3, .8}, {.1, .5}, {.1, .6}, {0, .4}, .25, .5, {-1, -.3}, {.2, .8}, .85, {"The laptop belongs to their cousin.", "Turned it up until it knocked, then a bit more.", "It only blew up once.", "Smells of fuel from here."}}};
		return All;
	}
	static std::string NameFor(Luck& D)
	{
		static const char* const First[] = {"Dre", "Marisol", "Lou", "Tasha", "Kenji", "Bubba", "Vic", "Priya", "Rook", "Ozzy", "Lena", "Hollis", "Mags", "Tito", "Sable", "Earl", "Nadia", "Cruz", "Wick", "June", "Andre", "Bea", "Cass", "Dmitri", "Elio", "Faye", "Gus", "Hana", "Ivan", "Jo", "Kofi", "Lupe", "Moe", "Nell", "Omar", "Paz", "Quinn", "Rosa", "Sal", "Teo", "Uma", "Vera", "Walt", "Ximena", "Yusuf", "Zeke", "Amir", "Birdie", "Colt", "Dina", "Emmett", "Frankie", "Gia", "Hank", "Inez", "Jamal", "Kat", "Leon", "Mina", "Nico", "Otis", "Pearl", "Rafa", "Stella", "Troy", "Viola", "Wes", "Yara", "Ziggy", "Ada", "Boone", "Celia", "Duke", "Esme", "Flip", "Greta", "Huck", "Imani", "Jett", "Kira"}; static const char* const Nick[] = {"Big", "Lil", "Slim", "Red", "Doc", "Lucky", "Smokey", "Crazy", "Uncle", "Quiet"};
		std::string N = First[D.Pick(int(std::size(First)))]; const double How = D.Any(); if (How < .14) return std::string(Nick[D.Pick(int(std::size(Nick)))]) + " " + N; if (How < .55) return N + " " + char('A' + D.Pick(23)); return N;
	}

	// What one sees: the garage's own menu, with somebody else's hands on it, so that whatever there is to choose can be chosen and always fits.
	static void Dress_(Choices& C, Luck& D, double Show, double Low)
	{
		Menu M; M.bOpen = true; M.At = Menu::Garage; const auto Turn = [&](Bench Of, double Share) { if (!D.Won(Share)) return; M.Row = int(Of); const int N = M.Count(C); if (N < 2) return; for (int K = 1 + D.Pick(N - 1); K > 0; K--) M.Take(Press::Right, C); };
		Look& L = C.Looks[size_t(C.Car)]; L = Look(); L.Of[0] = 0; for (auto& X : L.Mixed) X = {D.Any() * 360, D.In(.1, 1), D.In(.03, .95)}; C.Under[size_t(C.Car)] = {}; C.Bays[size_t(C.Car)] = {}; Turn(Bench::Paint, .92); Turn(Bench::Finish, .12 + .6 * Show); Turn(Bench::Second, .5 * Show); Turn(Bench::SecondFin, .4 * Show); Turn(Bench::Stripes, .10 + .22 * Show); Turn(Bench::StripeInk, .6); Turn(Bench::Body, .05 + .45 * Show);
		for (size_t K = ExtrasFor(C.Car).size(); K-- > 0;) D.Won(.04 + .42 * Show); /* no parts bolted on any more; the dice fall as before, so everybody stays who they were */ Turn(Bench::Rims, .15 + .7 * Show); Turn(Bench::Metal, .15 + .6 * Show); Turn(Bench::Stance, .08 + .5 * Show); Turn(Bench::Tires, .2 + .5 * Low); Turn(Bench::Calipers, .2 + .5 * Show); Turn(Bench::Glass, .35); Turn(Bench::Glow, .45 * Show * Show); Turn(Bench::Inside, .4 * Show);
		if (D.Won(.15 + .5 * Low)) { const auto& All = ReadyChassis(); const int K = D.Pick(int(All.size())); C.Under[size_t(C.Car)] = All[size_t(K)].Is; C.Under[size_t(C.Car)].Ready = K; } C.Me.Anybody(uint32_t(D.Any() * 4e9)); C.Me.bGirl = D.Won(.45); C.Crackle = D.In(.5, 9); C.Bangs = D.In(.4, 1.6);
	}

	const std::string& CarNamed(const std::string& Id) { static const std::string None; for (const CarCard& Q : CarCards()) if (Q.Id == Id) return Q.Name; return None; }
	double TopOf(const CarSpec& S) { double Most = 0; for (double R = 1500; R <= S.Redline; R += 125) Most = std::max(Most, S.Pull.At(R) * S.Torque * R / 7127); return Most; }
	Stranger Somebody(uint32_t Seed, const Taste& Rules)
	{
		Stranger Best; double Off = 1e18; for (uint32_t Try = 0; Try < 24; Try++)
		{
			Luck D(Seed * 31u + Try * 7919u); Stranger W; W.Seed = Seed; W.Asked = Rules; W.Name = NameFor(D); const std::vector<Sort>& All = Sorts(); double Sum = 0; for (const Sort& S : All) Sum += Rules.bStrip ? S.OftenStrip : S.Often; double At = D.Any() * Sum; const Sort* Is = &All[0]; for (const Sort& S : All) { At -= Rules.bStrip ? S.OftenStrip : S.Often; if (At <= 0) { Is = &S; break; } }
			W.Kind = Is->Name; W.Says = Is->Says[size_t(D.Pick(int(Is->Says.size())))]; if (D.Won(.12)) { const Sort& Lie = All[size_t(D.Pick(int(All.size())))]; W.Says = Lie.Says[size_t(D.Pick(int(Lie.Says.size())))]; } // now and then what one hears is about somebody else, or simply not true
			// Which car: rare ones are rare, and those who bought theirs to be seen have an expensive one.
			const auto& Cards = CarCards(); std::vector<double> Often; double All_ = 0; for (const CarCard& Q : Cards) { const std::string& I = Q.Id; if (Often.size() >= CarsForAll()) { Often.push_back(0); continue; } /* nobody but who won one drives a prize car */ const double Dear = I == "gt2rs" || I == "svj" || I == "mclaren" ? 1 : I == "nascar" ? .35 : 0, Base = Dear > .9 ? .55 : Dear > 0 ? .3 : 1; Often.push_back(W.Kind == "trophy" ? .1 + Dear * 2 : W.Kind == "sleeper" ? 1.15 - Dear : Base); All_ += Often.back(); }
			double Go = D.Any() * All_; W.Wears.Car = int(Cards.size()) - 1; for (size_t K = 0; K < Often.size(); K++) if ((Go -= Often[K]) <= 0) { W.Wears.Car = int(K); break; } if (Rules.Car >= 0) W.Wears.Car = Rules.Car; const size_t Nr = size_t(W.Wears.Car); const CarSpec& Came = *FindCar(Cards[Nr].Id);
			Dress_(W.Wears, D, Clamp(Is->Show + D.Bell() * .2, 0, 1), W.Kind == "track car" ? 1 : Is->Light[1] * .4);
			// What is under it. Each part for itself, some of them nowhere near the rest, as money and time ran out or a bargain came along.
			Bay::Build& B = W.Wears.Bays[Nr]; const auto Fit = [&](Slot S, const std::array<double, 2>& How) { const int N = Bay::Steps(S); double H = D.In(How[0], How[1]); if (How[1] > 0 && D.Won(How[1] < .3 ? .04 : .12)) H = D.Any(); B.Parts[size_t(S)] = uint8_t(std::clamp(int(H * N), 0, N - 1)); };
			for (const Slot S : {Slot::Block, Slot::Pistons, Slot::Head, Slot::Cam, Slot::Charger}) Fit(S, Is->Engine); for (const Slot S : {Slot::Cooler, Slot::Fuel, Slot::Pump, Slot::Exhaust}) Fit(S, Is->Fuel); for (const Slot S : {Slot::Gearbox, Slot::Converter, Slot::Tires, Slot::Chassis}) Fit(S, Is->Drive); Fit(Slot::Weight, Is->Light); if (Is->Gas > 0 && D.Won(Is->Gas)) B.Parts[size_t(Slot::Nitrous)] = uint8_t(1 + D.Pick(3)); else B.Parts[size_t(Slot::Nitrous)] = 0;
			if (B.Has(Slot::Charger) && D.Won(.25)) B.Parts[size_t(Slot::Charger)] = uint8_t(1 + D.Pick(int(Bay::PartsFor(Slot::Charger).size()) - 1)); if (Is->Engine[1] > .45 && D.Won(.10)) B.Parts[size_t(Slot::Swap)] = uint8_t(1 + D.Pick(int(Bay::PartsFor(Slot::Swap).size()) - 1)); if (!B.Plain() && D.Won(.4)) B.Parts[size_t(Slot::Intake)] = uint8_t(1 + D.Pick(3)); if (B.Has(Slot::Charger) && D.Won(.3)) B.Parts[size_t(Slot::Control)] = uint8_t(1 + D.Pick(2)); /* another engine altogether, now and then */ if (!Rules.bStrip && B.Has(Slot::Tires) > 1 && !D.Won(.12)) B.Parts[size_t(Slot::Tires)] = uint8_t(D.Pick(2)); // hardly anybody brings slicks for the strip to a circuit, but somebody always does
			if (B.Plain() && Is->Engine[1] <= .5 && D.Won(W.Kind == "bolt-ons" ? .7 : W.Kind == "stock" || W.Kind == "trophy" ? .08 : .35)) B.Parts = Bay::ReadyBuilds()[size_t(1 + D.Pick(3))].Of.Parts; // one of the shop's three stages instead
			// The laptop: from nobody, over the shop's careful map, to somebody who measures every half degree, or somebody who should not have touched it.
			const double Tuner = D.In(std::min(Is->Tuner[0], Is->Tuner[1]), std::max(Is->Tuner[0], Is->Tuner[1])); if (!B.Plain())
			{
				B.bMapped = true; B.Is = Bay::ShopMap(Came, B); if (Tuner < 0) { const double Wild = -Tuner; for (double& V : B.Is.Spark) V += D.In(1, 9) * Wild; B.Is.Boost *= 1 + D.In(.1, .7) * Wild; B.Is.Mix = Clamp(B.Is.Mix + D.Bell() * .10 * Wild, .65, 1.05); B.Is.Limit *= 1 + D.In(0, .08) * Wild; }
				else { Bay::Sheet_ A = Bay::Dyno(Came, B); for (int K = 0; K < int(Tuner * 30); K++) { const Bay::Map Had = B.Is; const int What = D.Pick(6); if (What < 4) B.Is.Spark[size_t(What)] += D.In(-.5, 2); else if (What == 4) B.Is.Boost *= 1 + D.In(0, .07); else B.Is.Mix = Clamp(B.Is.Mix + D.In(-.03, .03), .65, 1.05); const Bay::Sheet_ Z = Bay::Dyno(Came, B); if (Z.Hp > A.Hp && Z.Knock < .5 && Z.Load < 1 && Z.Fuel < 1) A = Z; else B.Is = Had; } B.Is.Pressure = Clamp(B.Is.Pressure + D.Bell() * 5 * (1.1 - Tuner), 5, 36); if (B.Is.Launch > 0) B.Is.Launch = std::max(1500., B.Is.Launch * (1 + D.Bell() * .22 * (1.1 - Tuner))); for (int K = 0; K < 3; K++) if (Tuner > .55) B.Is.ByGear[size_t(K)] = std::min(1., .55 + .18 * K + .3 * D.Any()); }
			}
			W.Spec = SpecOf(W.Wears, W.Wears.Car); W.Hp = TopOf(W.Spec);
			// And who sits in it.
			const double Skill = Clamp(D.In(Is->Skill[0], Is->Skill[1]) + D.Bell() * .08, 0, 1); Temper& T = W.Is; T.React = std::max(.015, .035 + (1 - Skill) * D.In(.08, .42)); T.Spread = .015 + (1 - Skill) * D.In(.02, .16); T.Red = D.In(.01, .06) + (D.Won(.3) ? D.In(.05, .22) : 0); T.Miss = .004 + (1 - Skill) * D.In(0, .12); T.Foot = Clamp(Skill + D.Bell() * .2, 0, 1); T.Nerve = Clamp(D.In(.25, 1) + (Skill - .5) * .3, .1, 1);
			T.Pace = Clamp(.67 + .30 * Skill + D.Bell() * .035, .55, .985); T.Line = Clamp(Skill + D.Bell() * .25, 0, 1); T.Even = Clamp(Skill * .8 + D.In(-.1, .3), .05, 1); T.Dare = D.In(.6, 2.3); if (!B.Plain()) { const Bay::Sheet_ Q = Bay::Dyno(Came, B, B.Has(Slot::Nitrous) > 0); T.Breaks = Clamp(std::max(0., Q.Load - .85) * .45 + std::max(0., Q.Fuel - .95) * .2 + std::max(0., Q.Knock - .5) * .03, 0, .5) + (W.Kind == "project" ? .08 : .008); }
			W.Bold = Clamp(Is->Bold + D.Bell() * .25, 0, 1); const double Miss = std::max({0., W.Hp - Rules.MostHp, Rules.LeastHp - W.Hp}); if (Miss < Off) { Off = Miss; Best = std::move(W); } if (Off <= 0) break; // whoever breaks the evening's rules is sent home, and somebody else is let in
		}
		return Best;
	}

	// ---- in the other lane
	StripDriver::StripDriver(const Temper& Its, uint32_t Seed) : Is(Its), Dice(Seed ^ 0xA5A5u), Hands(Clamp(1 - (Its.React - .03) * 2.2, 0, 1), Seed | 1)
	{
		Reacts = Dice.Won(Is.Red) ? -Dice.In(.24, .40) /* the tires need about a quarter of a second to leave the beam: who goes with the ambers is too early */ : std::max(.004, Is.React + Dice.Bell() * Is.Spread); Hands.Goes = Reacts; if (Dice.Won(Is.Breaks)) BreaksAt = Dice.In(30, 390); // how far down the strip
	}
	Input StripDriver::Drive(double Dt, const CarPhysics& C, const Place& Line, const DragRace& R, int Nr)
	{
		Input In = Hands.Drive(Dt, C, Line, R, Nr); if (R.Is != DragRace::Phase::Racing || R.Lanes[size_t(Nr)].Slip.bDone || R.Since < Reacts) { Gear = C.Gear; return In; } const double Front = FrontOf(C, Line);
		if (BreaksAt > 0 && Front > BreaksAt) bBroke = true; if (bBroke) { In.Throttle = 0; return In; } // it lets go, and rolls out
		if (C.Gear > Gear && Dice.Won(Is.Miss)) { Lost = Dice.In(.25, .8); bMissed = true; } Gear = C.Gear; if (Lost > 0) { Lost -= Dt; In.Throttle = 0; return In; }
		// Tires that spin: a good foot eases off just enough, a bad one stays on it. Sideways: some lift, some do not.
		double Spin = 0; for (const WheelState& W : C.Wheels) Spin = std::max(Spin, W.Slide); const double Want = Spin > 2.5 ? 1 - .5 * Is.Foot : 1; Ease += (Want - Ease) * std::min(1., Dt * (Want < Ease ? 6 + 10 * Is.Foot : 2 + 3 * Is.Foot)); In.Throttle *= Ease; const double Aside = std::abs(C.Vel.Dot(C.Fwd.Cross({0, 1, 0}))); if (Aside > 1.2 + 3.5 * Is.Nerve) { bLifted = true; Lost = .35; } return In;
	}
}
