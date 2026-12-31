#include "Race/Meet.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include "Money/Skills.h"
#include "Police/Touch.h"

namespace Ride
{
	static constexpr double House = 150; // what the strip itself adds for the winner
	static std::string Num(double V, int Digits) { char B[32]; std::snprintf(B, sizeof B, "%.*f", Digits, V); return B; }
	static std::string Place_(int N) { return std::to_string(N) + (N % 100 / 10 == 1 ? "th" : N % 10 == 1 ? "st" : N % 10 == 2 ? "nd" : N % 10 == 3 ? "rd" : "th"); }
	std::string Meet::Money(double V) const { return Dollars(V); }

	Meet::Meet(const RideMap& M, TrackDay& D, uint32_t Seed) : Map(M), Day(D), Roads(M), Dice(Seed) { for (const RoadLine& L : M.Lines()) if (L.bLoop && M.LapLine() >= L.From && M.LapLine() < L.From + L.Count) Ring = &L; Day.Over = [this](const DragRace& R) { if (On == Stage::Racing) Judge(R); }; }
	Meet::~Meet() { Enter(nullptr); Day.Over = nullptr; Day.Other = nullptr; }
	void Meet::Clear() { if (Car) Car->Draft = 1; Day.Other = nullptr; Riders.clear(); Mates.clear(); Yes_.clear(); Answered.clear(); Slots.clear(); Mine.reset(); Lights = 0; bGreen = false; Dark = 0; Foe = Caller = 0; TreeAt = 0; bTogether = bAfter = bToldSlip = bToldRed = false; MyTime = 0; }

	// 0 nowhere, 1 where one lines up for the strip, 2 near the circuit's start or in its pits.
	int Meet::Where() const
	{
		if (!Car) return 0; if (Map.DragLine()) { const double F = FrontOf(*Car, *Map.DragLine()), A = std::abs(AsideOf(*Car, *Map.DragLine())); if (F > -130 && F < 2 && A < 12) return 1; } if (!Ring) return 0; const RoadPoint& P = Map.Points()[size_t(Map.LapLine())]; return std::hypot(Car->Pos.X - P.X, Car->Pos.Z - P.Z) < 240 ? 2 : 0;
	}
	static constexpr std::array<double, 9> Rungs{0, 100, 250, 500, 1000, 2500, 5000, 10000, 25000}; // what one can ask a friend for
	void Meet::Ask(bool bFriend)
	{
		bRound = Where() == 2; Bet = 0; On = Stage::Offer; Since = 0; bRematch = false; Foe = 0;
		if (!bRound)
		{
			if (const Friend* F = bFriend ? Beside() : nullptr) { Foe = F->Id; FoeName = F->Name; FoeCar = CarNamed(F->Car->S.Id); Bet = std::min(Rungs[size_t(Rung)], std::floor(std::max(0., Cash) / 50) * 50); return; }
			Taste Any; Any.bStrip = true; Guest = Somebody(uint32_t(Dice.Any() * 4e9), Any); const double Mood = Guest.Bold * Dice.In(.3, 1.5); double Want = Dice.Won(.08) ? 0 : 100 + 4000 * std::pow(Mood, 2.6); if (Dice.Won(.05)) Want *= 4; // now and then somebody means it
			Bet = std::min(std::floor(Want / 50) * 50, std::floor(std::max(0., Cash) / 50) * 50); return;
		}
		Is = Event(); Is.Others = 3 + Dice.Pick(5); Is.Laps = 1 + Dice.Pick(3); const double How = Dice.Any(), Own = TopOf(Car->S); int Same = -1; for (size_t K = 0; K < CarsForAll(); K++) if (CarCards()[K].Id == Car->S.Id) Same = int(K); double Size = 1; /* only what one may enter: the rules hold for the player's car as well */ if (How < .46) Is.Name = "Open grid, run what you brought"; else if (How < .60) { Is.Who.MostHp = std::ceil(Own / 50 + .2) * 50 + 50 * Dice.Pick(5); Is.Name = "Nobody over " + std::to_string(int(Is.Who.MostHp)) + " hp"; Size = .8; } else if (How < .74 && Own > 700) { Is.Who.LeastHp = std::max(600., std::floor(Own / 100 - 3 * Dice.Any()) * 100); Is.Name = "Everybody over " + std::to_string(int(Is.Who.LeastHp)) + " hp"; Size = 1.6; } else if (How >= .74 && How < .90 && Same >= 0) { Is.Who.Car = Same; Is.Name = "All " + CarCards()[size_t(Is.Who.Car)].Name + ", built as they like"; } else if (How >= .90) { Is.Name = "High stakes, anything goes"; Size = 4; } else Is.Name = "Whoever is here";
		Is.Entry = std::floor(Dice.In(1, 9) * Size) * 50; if (Dice.Won(.15)) Is.Entry = 0; Is.Entry = std::min(Is.Entry, std::floor(std::max(0., Cash) / 50) * 50); Pays(Is.Others + 1);
	}
	void Meet::Pays(int Cars) { const double Pot = Is.Entry * Cars * .9 + 300 * Is.Laps + 100 * (Cars - 1); const std::array<double, 3> Share = {.6, .27, .13}; for (size_t K = 0; K < 3; K++) Is.Purse[K] = std::floor(Pot * Share[K] / 50) * 50; }
	void Meet::Next()
	{
		if (On == Stage::Offer && Foe) { if (++Rung < int(Rungs.size()) && Rungs[size_t(Rung)] <= Cash) { Bet = Rungs[size_t(Rung)]; return; } Rung = 0; Ask(false); Since = .3; return; } // more money each time, and after the most of it somebody else
		if (On == Stage::Offer) { Ask(false); Since = .3; } else if (On == Stage::Asking) Off_("Called off"); else if (On == Stage::Asked) { Out_(true); On = Stage::Idle; Foe = Caller = 0; Still = -5; }
	}
	bool Meet::Key()
	{
		if (!Car || !bFree) return false; const auto Back = [this] { if (Put && Map.DragLine()) { Place P = Map.LaneOf(Nr); P.X += std::sin(P.Yaw) * 34; P.Z += std::cos(P.Yaw) * 34; Day.Run.reset(); Put(P); } }; const double Most = std::floor(std::max(0., Cash) / 50) * 50;
		switch (On)
		{
		case Stage::Idle: if (bAfter || !Where()) return false; Ask(); return true;
		case Stage::Offer: if (!bRound) { if (Foe) Dare(); else Come(); } else if (Room && std::any_of(Room->All().begin(), Room->All().end(), [](const auto& F) { return F->bKnown && F->bHere && F->Car; })) AskAll(); else SetOff(); return true;
		case Stage::Asking: if (bRound) SetOff(); else Off_("Called off"); return true;
		case Stage::Asked: if (bRound && !May()) { if (Tip) Tip("Your car is not allowed in that race"); return true; } if (!bRound) Bet = std::min(Bet, Most); Out_(false); if (bRound) { On = Stage::Joined; Until = Time() + 16; } else { const PeerId Id = Foe; const double Sum = Bet; const int N = Number; Against(Id, Sum, N); Caller = Id; } return true;
		case Stage::Result: { Back(); const bool bMore = bRematch; Clear(); On = bMore ? Stage::Offer : Stage::Idle; Since = 0; bRematch = false; Bet = std::min(Bet, Most); Still = 0; return true; }
		case Stage::Board: if (Still_()) { bAfter = true; Mine.reset(); } else Clear(); On = Stage::Idle; Still = -6; return true;
		default: return true;
		}
	}

	// ---- the strip
	void Meet::Come()
	{
		Clear(); auto R = std::make_unique<Rider>(); R->Nr = Numbers++; R->Who = Guest; Nr = AsideOf(*Car, *Map.DragLine()) > 0; R->Lane = 1 - Nr; R->Car = std::make_unique<CarPhysics>(R->Who.Spec, Map); const double Behind = std::max(55., 26 - FrontOf(*Car, *Map.DragLine())); Place P = Map.LaneOf(R->Lane); P.X += std::sin(P.Yaw) * Behind; P.Z += std::cos(P.Yaw) * Behind; R->Car->PutAt(P);
		R->Strip = std::make_unique<StripDriver>(R->Who.Is, uint32_t(Dice.Any() * 4e9)); Day.Other = R->Car.get(); Riders.push_back(std::move(R)); On = Stage::Lining; Since = 0; bTold = false;
	}
	void Meet::Judge(const DragRace& R)
	{
		const TimeSlip &A = R.Lanes[0].Slip, &B = R.Lanes[1].Slip; const std::string Its = Foe ? FoeName : Riders.front()->Who.Name; const bool bGone = !Foe && Riders.front()->bBroke; bWin = R.Winner() == 0; if (bWin && Wins) Wins(true); const bool bNobody = R.Winner() < 0; const double Pot = bNobody ? Bet : bWin ? Bet * 2 + House : 0; if (Pot > 0 && Pay) Pay(Pot); Won = bWin ? Bet + House : -Bet; On = Stage::Result; Since = 0;
		Head = bNobody ? "Nobody made it" : bWin ? "You beat " + Its : Its + " wins"; const auto Say = [](const TimeSlip& S) { return S.bDone ? Num(S.Time, 3) : std::string("no time"); };
		Text = bNobody ? "The money goes back" : B.bRed && !A.bRed ? Its + " left too early" : A.bRed && !B.bRed ? "Red light: you left too early" : bGone && bWin ? Its + "'s engine let go" : A.bDone && B.bDone && bWin && A.Time > B.Time ? "The slower car, but you were awake" : A.bDone && B.bDone && !bWin && B.Time > A.Time ? "Yours was the quicker car. The start was not" : R.Margin() > 0 ? "By " + Num(R.Margin(), 3) + " s" : ""; Text += (Text.empty() ? "" : "   ") + Say(A) + " to " + Say(B); if (Bet > 0 || bWin) Text += "   " + std::string(bWin ? "+" : "-") + Money(std::abs(Won));
		// Some cannot let it be.
		bRematch = !Foe && !bGone && Dice.Won(bWin ? .30 + .35 * Riders.front()->Who.Bold : .25); if (bRematch) { Guest = Riders.front()->Who; Guest.Says = bWin ? std::array{"Says that was luck. Again.", "Missed a shift, they say.", "Double or nothing.", "Wasn't ready, they say."}[size_t(Dice.Pick(4))] : std::array{"Gives you another chance.", "Enjoyed that. Once more?"}[size_t(Dice.Pick(2))]; Bet = std::floor(Bet * (bWin ? Dice.In(1, 2.2) : 1) / 50) * 50; }
	}

	// ---- the circuit
	Place Meet::Slot(int K) const
	{
		const int At = Ring->From + ((Map.LapLine() - Ring->From - 5 - K * 4) % Ring->Count + Ring->Count) % Ring->Count; const RoadPoint& P = Map.Points()[size_t(At)]; const double Side = K % 2 ? 1 : -1, Lat = Side * std::min(double(P.Half) * .5, 3.); return {P.X - P.Dz * Lat, P.Z + P.Dx * Lat, std::atan2(-double(P.Dx), -double(P.Dz))};
	}
	// The first two on the list are the likeliest out of a handful to be a race for this car, by power for its weight. Everybody else is whoever they are.
	Stranger Meet::Match()
	{
		const double Own = std::log(TopOf(Car->S) / Car->S.Mass); Stranger Best; double Off = 1e9; for (int K = 0; K < 7; K++) { Stranger W = Somebody(uint32_t(Dice.Any() * 4e9), Is.Who); const double By = std::abs(std::log(W.Hp / W.Spec.Mass) - Own); if (By < Off) { Off = By; Best = std::move(W); } } return Best;
	}
	void Meet::Line()
	{
		Riders.clear(); if (Put) Put(Slot(Slots[0])); Mine = std::make_unique<LapClock>(Map); Mine->bRace = true; MyLaps = 0; MyTime = 0; MyPlace = Slots[0] + 1; Penalty = 0; PaidAt = 0; for (const auto& M : Mates) { M->Clock = std::make_unique<LapClock>(Map); M->Clock->bRace = true; M->Laps = 0; } On = Stage::Grid; Since = 0; T = 0; GreenAt = bTogether ? GreenClock - Time() : 6.2 + Dice.In(.3, 2.6); /* the lights go out when they want to */ if (Caller) return; // whoever asked drives the strangers
		std::vector<std::string> Known;
		for (int K = 0; K < Is.Others; K++)
		{
			auto R = std::make_unique<Rider>(); R->Nr = Numbers++; for (int Try = 0; Try < 8; Try++) { R->Who = K < 2 ? Match() : Somebody(uint32_t(Dice.Any() * 4e9), Is.Who); if (std::find(Known.begin(), Known.end(), R->Who.Name) == Known.end()) break; } Known.push_back(R->Who.Name); R->Car = std::make_unique<CarPhysics>(R->Who.Spec, Map); R->Car->PutAt(Slot(Slots[size_t(K) + 1 + Mates.size()])); const Temper& Q = R->Who.Is;
			R->How = std::make_unique<Skill>(); Skill& H = *R->How; H.Grip = Q.Pace; H.Line = Q.Line; H.Think = .09 - .04 * Q.Line; H.Look = 3.4 + 1.4 * Q.Even; H.Gates = 4; H.Margin = .95 - .28 * Q.Dare; H.Push = Clamp(.86 + .16 * Q.Pace, .8, 1); H.Dare = Q.Dare; H.Slip = .10 * (1 - Q.Even); H.React = .15 + Q.React * .5;
			R->Round = std::make_unique<PoliceDriver>(*R->Car, Roads, H, [this] { return Dice.Any(); }); R->Round->bFearless = Q.Dare > .9; R->Round->Aim.Way = 1; R->Round->Waits = 1.5; /* after a spin it is always the same way on */ R->Clock = std::make_unique<LapClock>(Map); R->Clock->bRace = true; R->Goes = std::max(.05, Q.React + Dice.Bell() * Q.Spread) + .08; R->Craft = std::make_unique<Racecraft>(Q, H, uint32_t(Dice.Any() * 4e9)); R->BreaksAt = Dice.Won(Q.Breaks * .9) ? Dice.In(20, 150 * Is.Laps) : 0; Riders.push_back(std::move(R));
		}
	}
	void Meet::Steer(Rider& R, double Dt)
	{
		CarPhysics& C = *R.Car; if (R.bBroke) { R.In = Input(); R.In.Steer = R.Round->State.Steer; R.In.Brake = C.Vel.Length() < 4 ? .5 : 0; R.In.bHandbrake = C.Vel.Length() < 1; return; }
		if (R.bDone) R.Round->Aim.R.reset(); else R.Craft->Think(Dt, T, C.Vel.Length(), R.Near, *R.Round); // what one dares, and where one would like to be
		R.Round->Aim.Cap = R.bDone ? 24 : 1e3; R.In = R.Round->Drive(Dt, People); R.Craft->Change(R.In, Dt); if (R.BreaksAt > 0 && T > R.BreaksAt && !R.bDone) { R.bBroke = true; if (Tip) Tip(R.Who.Name + "'s engine let go"); }
	}
	void Meet::Around(double Dt)
	{
		const bool bThink = Tick % 4 == 0; if (bThink)
		{
			People.clear(); const auto Add = [this](const CarPhysics& C) { Person P; P.X = C.Pos.X; P.Y = C.Pos.Y; P.Z = C.Pos.Z; P.Vx = C.Vel.X; P.Vz = C.Vel.Z; const double L = std::max(1e-6, std::hypot(C.Fwd.X, C.Fwd.Z)); P.Fx = C.Fwd.X / L; P.Fz = C.Fwd.Z / L; P.Length = C.S.Length; P.Width = C.S.Width; P.Who = &C; People.push_back(P); }; Add(*Car); for (const auto& R : Riders) if (!R->bOut) Add(*R->Car); if (Room) for (const auto& F : Room->All()) if (F->Visible()) Add(*F->Car);
			Neighbours(); Car->Draft = DraftOf(*Car, People); for (const auto& R : Riders) if (!R->bOut) R->Car->Draft = DraftOf(*R->Car, People);
			for (const auto& R : Riders) { if (R->bOut) continue; if (T < R->Goes) { R->In = Input(); R->In.bHandbrake = true; R->In.Throttle = R->Car->S.Strip.Stall > 0 ? .5 : 0; } else Steer(*R, Dt * 4); R->bBrakes = R->In.Brake > .05 || R->In.bHandbrake; }
		}
		for (const auto& R : Riders) if (!R->bOut) { R->Car->Hit = 0; R->Car->Step(R->In); } for (size_t A = 0; A < Riders.size(); A++) if (!Riders[A]->bOut) { Collide(*Car, *Riders[A]->Car); for (size_t B = A + 1; B < Riders.size(); B++) if (!Riders[B]->bOut) Collide(*Riders[A]->Car, *Riders[B]->Car); if (Room) for (const auto& F : Room->All()) if (F->Visible()) { const Vec Was = F->Car->Pos; if (Collide(*Riders[A]->Car, *F->Car) > 0) { F->Pull.Off += F->Car->Pos - Was; F->Pull.Vel = F->Car->Vel; F->Pull.Ang = F->Car->Ang; } } }
		if (!bThink) return;
		for (const auto& R : Riders)
		{
			if (R->bOut) continue; if (const auto L = R->Clock->Step(Dt * 4, *R->Car)) { R->Laps++; if (!R->Best || L->Time < R->Best) R->Best = L->Time; if (R->Laps >= Is.Laps && !R->bDone) { R->bDone = true; R->Time = T; } }
			R->Stuck = !R->bDone && T > 8 && (R->Car->Vel.Length() < 1.5 || !R->Clock->On) ? R->Stuck + Dt * 4 : 0; /* standing, or not on the circuit any more */ if (R->bBroke || R->bDone) R->Gone += Dt * 4; if ((R->bBroke && R->Gone > 9 && R->Car->Vel.Length() < 2) || (R->bBroke && R->Gone > 40)) R->bOut = true; /* towed away */ if (R->Stuck > 7) Rescue(*R);
		}
		for (const auto& M : Mates) { if (M->bDone || M->bOut) continue; const Friend* const F = Pal(M->Id); if (!F || !F->bHere || !F->Car) { M->bOut = true; continue; } if (M->Clock && M->Clock->Step(Dt * 4, *F->Car)) M->Laps++; }
		if (On != Stage::Laps) return; if (Mine->Step(Dt * 4, *Car)) { MyLaps++; if (MyLaps >= Is.Laps && MyTime <= 0) { MyTime = T + Penalty; Out_(false); } } if (MyTime > 0 && T >= MyTime + (bTogether ? 1.2 : 0)) { Finish(); return; } /* a penalty is waited out, and so is the news of friends: somebody may have come in meanwhile */ const auto All = Order(); for (size_t K = 0; K < All.size(); K++) if (All[K].bMe) MyPlace = int(K) + 1;
		if (std::all_of(All.begin(), All.end(), [](const Standing& S) { return S.bMe || S.bDone || S.bOut; })) { if ((Again += Dt * 4) > 75) { Finish(); } } else Again = 0;
	}
	// Who is next to whom on the road, whichever lap they are on.
	void Meet::Neighbours()
	{
		struct One { double S, R, V, Run, Half; const CarPhysics* C; }; std::vector<One> All; const double Long = Mine ? Mine->Length() : 0; if (Long <= 0) return; const auto Add = [&](const CarPhysics& C, double Metres, int Laps) { const RoadSpot Q = Map.Road(C.Pos.X, C.Pos.Z, C.Pos.Y); if (Q.Index < 0) return; All.push_back({Metres, Q.Lat, C.Vel.X * Q.Dx + C.Vel.Z * Q.Dz, Laps * Long + Metres, C.S.Length / 2, &C}); };
		Add(*Car, Mine->Metres(), MyLaps); for (const auto& M : Mates) if (const Friend* F = M->bOut ? nullptr : Pal(M->Id); F && M->Clock) Add(*F->Car, M->Clock->Metres(), M->Laps); for (const auto& R : Riders) if (!R->bOut) Add(*R->Car, R->Clock->Metres(), R->Laps);
		for (const auto& R : Riders)
		{
			R->Near = {}; const auto Me = std::find_if(All.begin(), All.end(), [&R](const One& O) { return O.C == R->Car.get(); }); if (R->bOut || Me == All.end()) continue;
			for (const One& O : All) if (O.C != Me->C) { double D = O.S - Me->S; D -= std::floor(D / Long + .5) * Long; const double Gap = std::abs(D) - O.Half - Me->Half; if (D >= 0 && Gap < R->Near.Ahead) { R->Near.Ahead = Gap; R->Near.AheadR = O.R; R->Near.bLapping = O.Run < Me->Run - Long / 2; } if (D < 0 && Gap < R->Near.Behind) { R->Near.Behind = Gap; R->Near.BehindR = O.R; R->Near.Closing = O.V - Me->V; R->Near.bLapped = O.Run > Me->Run + Long / 2; } }
		}
	}
	// Whoever cannot get going again is put back on the road, as the player can be, when nobody is close.
	void Meet::Rescue(Rider& R)
	{
		if (!Ring || ((Car->Pos - R.Car->Pos).Length() < 45 && R.Stuck < 14)) return; int At = Ring->From; double Least = 1e18; for (int I = Ring->From; I < Ring->From + Ring->Count; I++) { const RoadPoint& P = Map.Points()[size_t(I)]; const double Dx = P.X - R.Car->Pos.X, Dz = P.Z - R.Car->Pos.Z, D = Dx * Dx + Dz * Dz; if (D < Least) { Least = D; At = I; } }
		for (int K = 0; K < 30; K++) // where nobody is, a little further on if need be
		{
			const int I = Ring->From + (At - Ring->From + K * 2) % Ring->Count; const Place P = Map.OnRoad(I, K % 2 ? 2 : 1); if (std::any_of(People.begin(), People.end(), [&](const Person& O) { return O.Who != R.Car.get() && std::hypot(O.X - P.X, O.Z - P.Z) < 14; })) continue; R.Car->PutAt(P); R.Stuck = 0; R.Rescued++; return;
		}
	}
	std::vector<Meet::Standing> Meet::Order() const
	{
		std::vector<Standing> All; Standing Me; Me.bMe = true; Me.Laps = MyLaps; Me.Metres = Mine ? Mine->Metres() : 0; Me.Time = MyTime; Me.bDone = MyTime > 0; All.push_back(Me); const auto Add = [&All](const Rider& R) { Standing S; S.Who = &R; S.Laps = R.Laps; S.Metres = R.Clock ? R.Clock->Metres() : R.Metres; S.Time = R.Time; S.bDone = R.bDone; S.bOut = (R.bOut || R.bBroke) && !R.bDone; All.push_back(S); }; for (const auto& R : Riders) Add(*R); if (Caller) for (const auto& R : Theirs) if (R->Of == Caller) Add(*R);
		for (const auto& M : Mates) { Standing S; S.With = M.get(); S.Laps = M->Laps; S.Metres = M->Clock ? M->Clock->Metres() : 0; S.Time = M->Time; S.bDone = M->bDone; S.bOut = M->bOut && !M->bDone; All.push_back(S); }
		std::stable_sort(All.begin(), All.end(), [](const Standing& A, const Standing& B) { if (A.bOut != B.bOut) return B.bOut; if (A.bDone != B.bDone) return A.bDone; if (A.bDone) return A.Time < B.Time; return A.Laps != B.Laps ? A.Laps > B.Laps : A.Metres > B.Metres; }); return All;
	}
	void Meet::Finish()
	{
		const auto All = Order(); for (size_t K = 0; K < All.size(); K++) if (All[K].bMe) MyPlace = int(K) + 1; const bool bIn = MyTime > 0; Won = bIn && MyPlace <= 3 ? Is.Purse[size_t(MyPlace - 1)] : 0; if (Won > 0 && Pay) Pay(Won); On = Stage::Board; Since = 0; bWin = bIn && MyPlace == 1; if (bWin && Wins) Wins(false); Again = 0;
		Head = !bIn ? "Too late: the race is over" : bWin ? "You win" : Place_(MyPlace) + " of " + std::to_string(All.size()); Text = bIn ? LapText(MyTime) + (Penalty > 0 ? "  with 5 s for a jump start" : "") : ""; const double Net = Won - Is.Entry; if (Won > 0 || Is.Entry > 0) Text += (Text.empty() ? "" : "   ") + std::string(Net < 0 ? "-" : "+") + Money(std::abs(Net));
	}

	void Meet::Quit(const std::string& Why)
	{
		if (On == Stage::Idle) return; if (Busy() && Tip) Tip(Why.empty() ? "You left the race" : Why); if (On == Stage::Asking) { Off_(""); return; } if ((bTogether && MyTime <= 0) || On == Stage::Asked || On == Stage::Joined || Foe) Out_(true); if (Still_() && (On == Stage::Laps || On == Stage::Board)) { bAfter = true; Mine.reset(); } else Clear(); On = Stage::Idle; Still = -3;
	}
	void Meet::Step(double Dt)
	{
		if (!Car) return; Tick++; Since += Dt; const double V = Car->Vel.Length(); const int Here = Tick % 24 == 0 || On == Stage::Idle ? Where() : Count; Count = Here; Far(Dt); Tell(Dt);
		if (bAfter && On == Stage::Idle) { T += Dt; Around(Dt); if (!Still_() || (PaidAt += Dt) > 240) Clear(); } // the strangers drive on for friends who are still racing
		if (Foe && (On == Stage::Lining || On == Stage::Racing || On == Stage::Result)) { Duel(Dt); return; }
		switch (On)
		{
		case Stage::Idle: Still = V < 2.5 && Here && bFree && !bAfter ? Still + Dt : std::min(Still, 0.); if (Still > 1.6 && !(Here == 1 && FrontOf(*Car, *Map.DragLine()) > -5)) Ask(); break; // right at the lights one wants to run alone
		case Stage::Offer: if (!Here || !bFree || (Here == 2) != bRound || V > 14 || (Here == 1 && FrontOf(*Car, *Map.DragLine()) > -4 && V < 1 && Since > 3)) { On = Stage::Idle; Still = -8; } break;
		case Stage::Lining: case Stage::Racing: case Stage::Result:
		{
			Rider& R = *Riders.front(); static const DragRace None(true, false, false); const DragRace* const Q = Day.Run && Day.Run->Lanes[1].bIn ? Day.Run.get() : nullptr; if (Q || On != Stage::Result) R.In = R.Strip->Drive(Dt, *R.Car, Map.LaneOf(R.Lane), Q ? *Q : None, 1); else { R.In = Input(); R.In.Brake = R.Car->Vel.Length() > 3 ? .45 : 0; R.In.bHandbrake = R.Car->Vel.Length() < 3; } R.bBroke |= R.Strip->bBroke; R.bBrakes = R.In.Brake > .05 || R.In.bHandbrake; if (!R.Chute.Out() && HasChute(R.Car->S) && R.Car->Vel.Length() > 40 && FrontOf(*R.Car, *Map.DragLine()) > QuarterMile + 12) R.Chute.Throw(R.Car->Vel.Length()); /* past the line, and quick: that is what it is for */ R.Chute.Step(Dt, *R.Car, Map.Sample(R.Car->Pos.X, R.Car->Pos.Z, R.Car->Pos.Y).Height); R.Car->Tug = R.Chute.Pull; R.Car->TugAt = R.Chute.Hook; R.Car->Hit = 0; R.Car->Step(R.In); Collide(*Car, *R.Car);
			if (On == Stage::Lining) { if (Q && Q->Is != DragRace::Phase::Staging) { On = Stage::Racing; Since = 0; Bet = std::min(Bet, std::floor(std::max(0., Cash) / 50) * 50); if (Bet > 0 && Pay) Pay(-Bet); } else if (!Here || !bFree || Since > 150) { if (Tip) Tip(R.Who.Name + " has gone to find somebody else"); Clear(); On = Stage::Idle; Still = -4; break; } if (Since > 1 && Day.Run) { const bool bWrong = Day.Lane == R.Lane; if (bWrong && !bTold && Tip) Tip("That's " + R.Who.Name + "'s lane"); bTold = bWrong; } }
			else if (On == Stage::Racing && !Day.Run) { On = Stage::Result; bWin = false; Head = R.Who.Name + " wins"; Text = "You never got there" + (Bet > 0 ? "   -" + Money(Bet) : std::string()); bRematch = false; Since = 0; }
			else if (On == Stage::Result && Since > 45) { Clear(); On = Stage::Idle; Still = 0; } break;
		}
		case Stage::Dimming: Dark = Clamp(Since / .45, 0, 1); if (Since > .5) { Line(); Dark = 1; } break;
		case Stage::Grid:
			Dark = Clamp(1 - (Since - .25) / .6, 0, 1); T = Since - GreenAt; if (bTogether) T = Time() - GreenClock; if (const int Lit = std::clamp(int(Since - 1.2), 0, 5); Lit != Lights) { Lights = Lit; Beep = 1; } if (Tick % 4 == 0) for (const auto& R : Riders) { R->In = Input(); R->In.bHandbrake = true; } for (const auto& R : Riders) { R->Car->Hit = 0; R->Car->Step(R->In); } if (Since < 1.2) From = Car->Pos; else if (!Penalty && (Car->Pos - From).Length() > .5) { Penalty = 5; if (Tip) Tip("Jump start: 5 seconds"); } if (T >= 0) { On = Stage::Laps; Lights = 0; bGreen = true; Beep = 2; Since = 0; if (!bTogether) T = 0; } break;
		case Stage::Laps: if ((Car->Pos - From).Length() > 60) { Quit(); break; } From = Car->Pos; /* went somewhere else by the map */ T += Dt; if (bTogether) { const double Off = Time() - GreenClock - T; T += std::abs(Off) > .3 ? Off : Off * std::min(1., Dt * 4); } if (T > 3) bGreen = false; Around(Dt); if (On == Stage::Laps && !bFree) Quit(); break;
		case Stage::Board: T += Dt; Around(Dt); if (Since > 40 && !Still_()) { Clear(); On = Stage::Idle; Still = -6; } break;
		case Stage::Asking: { const int All_ = Room ? int(std::count_if(Room->All().begin(), Room->All().end(), [](const auto& F) { return F->bKnown && F->bHere; })) : 0; if (!bFree || !Room) Off_(""); else if (Time() > Until || (bRound && All_ > 0 && int(Answered.size()) >= All_)) { if (bRound) SetOff(); else Off_(FoeName + " did not answer"); } else if (!bRound && !Answered.empty() && Yes_.empty()) Off_(FoeName + " does not want to"); break; }
		case Stage::Asked: case Stage::Joined: if (Time() > Until || !bFree || !Pal(Foe ? Foe : Caller)) { if (On == Stage::Joined && Tip) Tip("That race did not happen"); On = Stage::Idle; Foe = Caller = 0; Still = -3; } break;
		}
	}

	RaceWords Meet::Says(const std::string& Yes, const std::string& Else, bool) const
	{
		RaceWords W; const auto Keys = [&](const std::string& A, const std::string& B) { return Yes + "  " + A + (B.empty() ? "" : "      " + Else + "  " + B); };
		switch (On)
		{
		case Stage::Offer:
			if (bRound) { W.Head = Is.Name; W.Line = std::to_string(Is.Others + 1) + " cars, " + std::to_string(Is.Laps) + (Is.Laps > 1 ? " laps. " : " lap. ") + (Is.Entry > 0 ? Money(Is.Entry) + " to enter, " : "Free to enter, ") + Money(Is.Purse[0]) + " for the winner"; W.Hint = Keys("Take part", "Another race"); }
			else if (Foe) { W.Head = "Race " + FoeName + (Bet > 0 ? " for " + Money(Bet) : std::string(" for fun")); W.Line = FoeCar.empty() ? "Next to you" : FoeCar; W.Hint = Keys("Ask them", "More money, or somebody else"); }
			else { W.Head = Guest.Name + (Bet > 0 ? " wants " + Money(Bet) + " on it" : " wants to run, just for fun"); W.Line = Guest.CarName() + ".  " + Guest.Says; W.Hint = Keys("Race", "Somebody else"); } break;
		case Stage::Lining: if (!Day.Run) { W.Head = (Foe ? FoeName : Riders.front()->Who.Name) + " lines up beside you"; W.Line = "Roll up to the lights" + (Bet > 0 ? ".  " + Money(Bet) + " each" : std::string()); } break;
		case Stage::Result: W.Head = Head; W.Line = Text; W.bOver = true; W.Hint = Yes + "  " + (bRematch ? "Back to the line: " + Guest.Name + " wants another" + (Bet > 0 ? ", " + Money(Bet) : std::string()) : "Back to the line"); break;
		case Stage::Laps: case Stage::Board:
		{
			const auto All = Order(); const double Front = !All.empty() && All[0].bDone ? All[0].Time : 0; for (size_t K = 0; K < All.size(); K++) { const Standing& S = All[K]; RaceWords::Row R; R.Place = S.bOut ? 0 : int(K) + 1; R.bMe = S.bMe; R.Name = S.Who ? S.Who->Who.Name : S.With ? S.With->Name : "You"; R.More = S.Who ? S.Who->Who.CarName() : ""; if (S.With) if (const Friend* F = Pal(S.With->Id); F && F->Car) R.More = CarNamed(F->Car->S.Id); if (S.bOut) R.Text = "Out"; else if (S.bDone) R.Text = K && Front > 0 ? GapText(S.Time - Front) : LapText(S.Time); else if (On == Stage::Laps && T > 4) { const Standing& Me = *std::find_if(All.begin(), All.end(), [](const Standing& X) { return X.bMe; }); const double L = Mine ? Mine->Length() : 0, D = (S.Laps - Me.Laps) * L + S.Metres - Me.Metres; if (!S.bMe) R.Text = (D > 0 ? "+" : "-") + Num(std::abs(D), 0) + " m"; } W.Rows.push_back(R); }
			if (On == Stage::Board) { W.Head = Head; W.Line = Text; W.bOver = true; W.Hint = Yes + "  Done"; } else if (T < 1.4) { W.Head = "Go"; W.bBig = true; } else { W.Head = "Lap " + std::to_string(std::min(MyLaps + 1, Is.Laps)) + " of " + std::to_string(Is.Laps) + "    " + Place_(MyPlace); W.Line = Mine && Mine->bLap ? LapText(Mine->Time).substr(0, LapText(Mine->Time).size() - 2) : ""; if (Mine && Mine->bLap && Mine->Length() > 0) W.Bar = (MyLaps + Mine->Metres() / Mine->Length()) / Is.Laps; } break;
		}
		case Stage::Asking: W.Head = bRound ? "Waiting for friends" : "Waiting for " + FoeName; W.Line = bRound ? Is.Name : Bet > 0 ? Money(Bet) + " each" : "Just for fun"; W.Bar = Clamp((Until - Time()) / 12, 0, 1); W.Hint = bRound ? Keys("Start now", "Call it off") : Yes + "  Call it off"; if (bRound) for (const auto& [Id, N] : Yes_) { RaceWords::Row R; R.Name = N; R.Text = "Is in"; W.Rows.push_back(R); } break;
		case Stage::Asked: W.Bar = Clamp((Until - Time()) / 12, 0, 1); if (bRound) { W.Head = FoeName + ": " + Is.Name; W.Line = std::to_string(Is.Laps) + (Is.Laps > 1 ? " laps. " : " lap. ") + (Is.Entry > 0 ? Money(Is.Entry) + " to enter, " : "Free to enter, ") + "about " + Money(Is.Purse[0]) + " for the winner"; W.Hint = May() ? Keys("Take part", "Not now") : "Your car is not allowed in this one"; } else { W.Head = FoeName + (Bet > 0 ? " wants " + Money(Bet) + " on it" : " wants to race you"); W.Line = FoeCar; W.Hint = Keys("Race", "Not now"); } break;
		case Stage::Joined: W.Head = "You're in"; W.Line = "Waiting for " + FoeName + " to start"; break;
		default: break;
		}
		return W;
	}
}
