// What the computers of a room tell each other about races at the park: who asks and who says yes, when the lights go out, how everybody did, and where the strangers are that somebody's computer drives. See Race/Meet.h.
#include <algorithm>
#include <cmath>
#include "Money/Skills.h"
#include "Net/Wire.h"
#include "Police/Touch.h"
#include "Race/Meet.h"

namespace Ride
{
	enum class Tells : uint8_t { Race = 1, Dare, Yes, No, Off, Set, End, Tree, Slip, Crowd, Moves }; static constexpr double Waits = 12; static constexpr int MostCars = 10;
	// Everything begins with what it is and the number of the race, which whoever asked has given it.
	static Packer Begin_(Tells What, int N) { Packer P(Mail::Meet); P.Whole(uint64_t(What), 1); P.Whole(uint64_t(N), 4); return P; }
	static double Sum_(double V) { return std::isfinite(V) ? Clamp(V, 0, 1e6) : 0; }
	static void PutRules(Packer& P, const Taste& R) { P.Whole(uint64_t(R.Car + 1), 1); P.Exact(R.MostHp); P.Exact(R.LeastHp); P.Whole(R.bStrip, 1); } static Taste GetRules(Reader& R) { Taste T; T.Car = int(R.Whole(1)) - 1; T.MostHp = R.Exact(); T.LeastHp = R.Exact(); T.bStrip = R.Whole(1) != 0; if (T.Car >= int(CarCards().size()) || std::isnan(T.MostHp) || std::isnan(T.LeastHp)) R.bGood = false; return T; }

	Friend* Meet::Pal(PeerId Id) const { if (!Room || !Id) return nullptr; Friend* const F = Room->Find(Id); return F && F->bKnown && F->bHere && F->Car ? F : nullptr; }
	Friend* Meet::Beside() const // somebody who has stopped at the strip as well
	{
		if (!Room || !Map.DragLine()) return nullptr; for (const auto& F : Room->All()) if (F->Visible() && !F->bWalks && F->Car->Vel.Length() < 3) { const double A = FrontOf(*F->Car, *Map.DragLine()); if (A > -130 && A < 4 && std::abs(AsideOf(*F->Car, *Map.DragLine())) < 12) return F.get(); } return nullptr;
	}
	bool Meet::May() const { if (!Car) return false; const double Own = TopOf(Car->S); return Own <= Is.Who.MostHp && Own >= Is.Who.LeastHp && (Is.Who.Car < 0 || CarCards()[size_t(Is.Who.Car)].Id == Car->S.Id); }
	bool Meet::Still_() const { return bTogether && !Caller && !Riders.empty() && std::any_of(Mates.begin(), Mates.end(), [](const auto& M) { return !M->bDone && !M->bOut; }); }
	void Meet::Post(const std::vector<uint8_t>& B, PeerId To) { if (Room) Room->SayRace(B, To); }
	Meet::Rider* Meet::Of_(PeerId Id, uint32_t N) const { for (const auto& R : Theirs) if (R->Of == Id && R->TheirNr == N) return R.get(); return nullptr; }
	std::vector<Meet::Rider*> Meet::Shown() const { std::vector<Rider*> Out; for (const auto& R : Riders) if (!R->bOut) Out.push_back(R.get()); for (const auto& R : Theirs) if (!R->bOut && R->Pull.bHeard && R->Pull.Quiet < 4) Out.push_back(R.get()); return Out; }

	void Meet::Enter(Party* In)
	{
		if (Room == In) return; if (On == Stage::Asking || On == Stage::Asked || On == Stage::Joined || Foe) { Clear(); On = Stage::Idle; } for (const auto& M : Mates) if (!M->bDone) M->bOut = true; if (Room) { Room->OnMeet = nullptr; Room->OnOver = nullptr; } Theirs.clear(); Wishes.clear(); Room = In; CastSum = 0; CastAt = MoveAt = -9; if (Room) Room->OnOver = [this] { Enter(nullptr); }; if (Room) Room->OnMeet = [this](Friend& F, std::span<const uint8_t> What) { Hear(F, What); };
	}
	void Meet::Before() { if (Foe && (On == Stage::Lining || On == Stage::Racing || On == Stage::Result)) { const Friend* const F = Pal(Foe); Day.Other = F ? F->Car.get() : nullptr; } else if (Foe) Day.Other = nullptr; }

	// ---- asking, and the answers
	void Meet::AskAll() { Number++; On = Stage::Asking; Since = 0; Until = Time() + Waits; Yes_.clear(); Answered.clear(); Packer P = Begin_(Tells::Race, Number); P.Text(Is.Name, 80); PutRules(P, Is.Who); P.Whole(uint64_t(Is.Laps), 1); P.Exact(Is.Entry); P.Exact(Is.Purse[0]); Post(P.B); }
	void Meet::Dare() { Number++; On = Stage::Asking; Since = 0; Until = Time() + Waits; Yes_.clear(); Answered.clear(); Packer P = Begin_(Tells::Dare, Number); P.Exact(Bet); Post(P.B, Foe); }
	void Meet::Off_(const std::string& Why) { Post(Begin_(Tells::Off, Number).B, bRound ? 0 : Foe); if (!Why.empty() && Tip) Tip(Why); Clear(); On = Stage::Idle; Still = -3; }
	// The answer to whoever asked; or, in a race, that the own part of it is over.
	void Meet::Out_(bool bQuit)
	{
		if (On == Stage::Asked) { Packer P = Begin_(bQuit ? Tells::No : Tells::Yes, Number); P.Exact(Bet); Post(P.B, Foe ? Foe : Caller); return; } if (On == Stage::Joined) { Post(Begin_(Tells::No, Number).B, Caller); return; }
		if (Foe) { if (On == Stage::Lining || On == Stage::Racing) { Packer P = Begin_(Tells::Slip, Number); TimeSlip S; S.bOut = true; for (const double V : {S.Reaction, S.Sixty, S.Eighth, S.Time, S.Mph}) P.Exact(V); P.Whole(4, 1); Post(P.B, Foe); } return; } if (!bTogether) return; Packer P = Begin_(Tells::End, Number); P.Whole(bQuit, 1); P.Exact(MyTime); for (const auto& M : Mates) Post(P.B, M->Id);
	}
	void Meet::SetOff()
	{
		const std::vector<std::pair<PeerId, std::string>> With_ = Yes_; Clear(); for (const auto& [Id, N] : With_) if (Pal(Id) && int(Mates.size()) < MostCars - 1) { auto M = std::make_unique<Mate>(); M->Id = Id; M->Name = N; Mates.push_back(std::move(M)); }
		Is.Others = std::min(Is.Others, MostCars - 1 - int(Mates.size())); const int Cars = Is.Others + 1 + int(Mates.size()); Pays(Cars); Slots.resize(size_t(Cars)); for (int K = 0; K < Cars; K++) Slots[size_t(K)] = K; for (size_t K = Slots.size(); K-- > 1;) std::swap(Slots[K], Slots[size_t(Dice.Pick(int(K) + 1))]); /* places by lot */ for (size_t K = 0; K < Mates.size(); K++) Mates[K]->Slot = Slots[K + 1]; bTogether = !Mates.empty();
		if (bTogether)
		{
			const double In = .6 + 6.2 + Dice.In(.3, 2.6); GreenClock = Time() + In; Packer P = Begin_(Tells::Set, Number); P.Exact(GreenClock); P.Num(In, .001, 2); P.Whole(uint64_t(Is.Laps), 1); P.Exact(Is.Entry); for (const double V : Is.Purse) P.Exact(V); P.Whole(Mates.size() + 1, 1); P.Whole(Room->Me(), 8); P.Whole(uint64_t(Slots[0]), 1); for (const auto& M : Mates) { P.Whole(M->Id, 8); P.Whole(uint64_t(M->Slot), 1); } for (const auto& M : Mates) Post(P.B, M->Id);
		}
		On = Stage::Dimming; Since = 0; Is.Entry = std::min(Is.Entry, std::floor(std::max(0., Cash) / 50) * 50); if (Is.Entry > 0 && Pay) Pay(-Is.Entry);
	}

	// ---- one on one with a friend: each computer runs its own lane's clock, whoever asked starts the tree for both
	void Meet::Against(PeerId Id, double Stake, int N) { const std::string Its = FoeName; Clear(); Foe = Id; FoeName = Its; Bet = Stake; Number = N; Nr = Map.DragLine() ? AsideOf(*Car, *Map.DragLine()) > 0 : 0; On = Stage::Lining; Since = 0; bTold = false; Day.Run.reset(); Before(); }
	void Meet::Duel(double Dt)
	{
		const Friend* const F = Pal(Foe); DragRace* const Q = Day.Run && Day.Run->Lanes[1].bIn ? Day.Run.get() : nullptr; if (Q) { Q->Lanes[1].bFar = true; if (Q->Is == DragRace::Phase::Staging) Q->bAsk = true; }
		if (Q && On != Stage::Lining) { const TimeSlip& S = Q->Lanes[0].Slip; const bool bEnd = S.bDone || S.bOut; if ((bEnd && !bToldSlip) || (S.Reaction != 0 && !bToldRed)) { bToldRed = true; bToldSlip |= bEnd; Packer P = Begin_(Tells::Slip, Number); for (const double V : {S.Reaction, S.Sixty, S.Eighth, S.Time, S.Mph}) P.Exact(V); P.Whole(uint64_t(int(S.bRed) | S.bDone << 1 | S.bOut << 2), 1); Post(P.B, Foe); } } // also when one's own time has just decided it: the other computer is still waiting for that
		if (On == Stage::Lining)
		{
			if (!F || !bFree || Since > 150 || (Where() != 1 && !TreeAt)) { if (Tip) Tip(F ? "That race did not happen" : FoeName + " has left"); if (F) Out_(true); Clear(); On = Stage::Idle; Still = -4; return; } if (Q) { const bool bSame = (AsideOf(*F->Car, *Map.DragLine()) > 0) == (Day.Lane == 1); if (bSame && !bTold && Tip && Since > 1) Tip("You are both in the same lane"); bTold = bSame; if (bSame) Q->bReady = false; }
			if (!Caller && Q && Q->bReady && !TreeAt) { TreeAt = Time() + .35; Packer P = Begin_(Tells::Tree, Number); P.Exact(TreeAt); P.Num(.35, .001, 2); Post(P.B, Foe); }
			if (TreeAt && Time() >= TreeAt) { On = Stage::Racing; Since = 0; Bet = std::min(Bet, std::floor(std::max(0., Cash) / 50) * 50); if (Bet > 0 && Pay) Pay(-Bet); if (Q) Q->Start((Q->bPro ? -.4 : -1.5) + Time() - TreeAt); } return;
		}
		if (On == Stage::Racing)
		{
			if (Q) { TimeSlip& O = Q->Lanes[1].Slip; if ((!F || Since > 75) && !O.bDone) O.bOut = true; }
			else { Out_(true); On = Stage::Result; bWin = false; Head = FoeName + " wins"; Text = "You never got there" + (Bet > 0 ? "   -" + Dollars(Bet) : std::string()); bRematch = false; Since = 0; } return;
		}
		if (Since > 45) { Clear(); On = Stage::Idle; Still = 0; } (void)Dt;
	}

	// ---- the strangers this computer drives, for everybody else who is here: who they are, over and over, since somebody may just have come; and twenty times a second where they are
	void Meet::Tell(double)
	{
		if (!Room || Tick % 4) return; const double Now = Time(); std::vector<const Rider*> Mine_; uint64_t Sum = 1; for (const auto& R : Riders) if (!R->bOut && Mine_.size() < size_t(MostCars)) { Mine_.push_back(R.get()); Sum = Sum * 1000003 + R->Nr; }
		if (Sum != CastSum || (Sum != 1 && Now - CastAt > 3)) { CastSum = Sum; CastAt = Now; Packer P = Begin_(Tells::Crowd, Number); P.Whole(Mine_.size(), 1); for (const Rider* R : Mine_) { P.Whole(R->Nr, 4); P.Whole(R->Who.Seed, 4); PutRules(P, R->Who.Asked); } Post(P.B); }
		if (Mine_.empty() || Now - MoveAt < .049) return; MoveAt = Now; Packer P = Begin_(Tells::Moves, Number); P.Exact(Now); P.Whole(Mine_.size(), 1); for (const Rider* R : Mine_) { CarNow N = CarNow::Of(*R->Car); N.bBrake = R->bBrakes; N.bChute = R->Chute.Out() && R->Chute.Now != Parachute::Is::Falling; const auto B = N.Pack(); P.Whole(R->Nr, 4); P.Whole(uint64_t(int(R->bDone) | R->bBroke << 1), 1); P.Whole(uint64_t(R->Laps), 1); P.Num(R->Clock ? R->Clock->Metres() : 0, .1, 3); P.Num(R->Time, .0001, 4); P.Whole(B.size(), 1); P.B.insert(P.B.end(), B.begin(), B.end()); }
		for (const auto& F : Room->All()) if (F->bKnown && F->bHere) Room->Drop(P.B, F->Id);
	}
	void Meet::Far(double Dt)
	{
		if (!Wishes.empty() && Tick % 6 == 0) { const Wish W = Wishes.front(); Wishes.erase(Wishes.begin()); auto R = std::make_unique<Rider>(); R->Nr = Numbers++; R->Of = W.Of; R->TheirNr = W.Nr; R->Who = Somebody(W.Seed, W.Who); R->Car = std::make_unique<CarPhysics>(R->Who.Spec, Map); Theirs.push_back(std::move(R)); }
		if (Tick % 60 == 0) std::erase_if(Theirs, [this](const auto& R) { return !Pal(R->Of); });
		for (const auto& R : Theirs)
		{
			if (!R->Pull.bHeard) continue; R->Pull.Step(*R->Car, Dt); R->Chute.Step(Dt, *R->Car, R->Chute.Out() ? Map.Sample(R->Car->Pos.X, R->Car->Pos.Z, R->Car->Pos.Y).Height : 0); if (R->Pull.Quiet > 1.5) continue; const Vec D = R->Car->Pos - Car->Pos; if (std::abs(D.Y) > 1.6 || D.X * D.X + D.Z * D.Z > 64) { R->Stuck = 1; continue; } if (R->Stuck <= 0) { Shape A, B; A.Put(*Car); B.Put(*R->Car); if (!Overlap(A, B).bHit) R->Stuck = 1; continue; } // Stuck: has once been apart from the own car, so that nothing bangs that was put there
			const Vec At = R->Car->Pos; if (Collide(*Car, *R->Car) > 0) { R->Pull.Off += R->Car->Pos - At; R->Pull.Vel = R->Car->Vel; R->Pull.Ang = R->Car->Ang; }
		}
	}

	// ---- what comes in
	void Meet::Hear(Friend& F, std::span<const uint8_t> What)
	{
		Reader R(What); const Tells Is_ = Tells(R.Whole(1)); const int N = int(R.Whole(4) & 0x7fffffff); if (!R.bGood || !Car) return; const double Now = Time(); const auto Here = [&](double There, double In) { return F.bSkew ? There - F.Skew : Now + In; }; // a moment by their clock, by ours
		const bool bIdle = On == Stage::Idle || On == Stage::Offer; switch (Is_)
		{
		case Tells::Race:
		{
			Event E; E.Name = R.Text(80); E.Who = GetRules(R); E.Laps = int(R.Whole(1)); E.Entry = Sum_(R.Exact()); E.Purse[0] = Sum_(R.Exact()); if (!R.Done() || E.Laps < 1 || E.Laps > 20 || !bIdle || !bFree || bAfter || !Ring) return; Clear(); Is = E; bRound = true; Caller = F.Id; FoeName = F.Name; Number = N; On = Stage::Asked; Since = 0; Until = Now + Waits; Beep = std::max(Beep, 1); return;
		}
		case Tells::Dare: { const double Sum = Sum_(R.Exact()); if (!R.Done() || !bIdle || !bFree || bAfter || Where() != 1) return; Clear(); bRound = false; Foe = F.Id; FoeName = F.Name; FoeCar = F.Car ? CarNamed(F.Car->S.Id) : ""; Bet = std::min(Sum, std::floor(std::max(0., Cash) / 50) * 50); Number = N; On = Stage::Asked; Since = 0; Until = Now + Waits; Beep = std::max(Beep, 1); return; }
		case Tells::Yes: case Tells::No:
			if (On == Stage::Asking && N == Number) { const double Sum = Is_ == Tells::Yes ? Sum_(R.Exact()) : 0; if (std::find(Answered.begin(), Answered.end(), F.Id) == Answered.end()) Answered.push_back(F.Id); std::erase_if(Yes_, [&F](const auto& Y) { return Y.first == F.Id; }); if (Is_ == Tells::No || !R.bGood) return; Yes_.emplace_back(F.Id, F.Name); if (!bRound && F.Id == Foe) Against(F.Id, std::min(Bet, Sum), N); }
			return;
		case Tells::Off: if ((On == Stage::Asked || On == Stage::Joined) && N == Number && F.Id == (Foe ? Foe : Caller)) { if (Tip) Tip(F.Name + " called it off"); Clear(); On = Stage::Idle; Still = -3; } return;
		case Tells::Set:
		{
			const double There = R.Exact(), In = R.Num(.001, 2); Event E = Is; E.Laps = int(R.Whole(1)); E.Entry = Sum_(R.Exact()); for (double& V : E.Purse) V = Sum_(R.Exact()); const size_t Many = size_t(R.Whole(1)); if (On != Stage::Joined || N != Number || F.Id != Caller || Many < 2 || Many > size_t(MostPlayers) || E.Laps < 1 || E.Laps > 20) return; std::vector<std::pair<PeerId, int>> All; for (size_t K = 0; K < Many; K++) { const PeerId Id = R.Whole(8); All.emplace_back(Id, int(R.Whole(1))); } if (!R.Done()) return;
			int Own = -1; for (const auto& [Id, S] : All) { if (S >= MostCars * 2) return; if (Id == Room->Me()) Own = S; } if (Own < 0) return; const double At = Here(There, In); if (!(At - Now > .5 && At - Now < 15)) return; const PeerId By = Caller; Clear(); Caller = By; Is = E; bRound = true; bTogether = true; GreenClock = At; Slots = {Own}; for (const auto& [Id, S] : All) if (Id != Room->Me()) { auto M = std::make_unique<Mate>(); M->Id = Id; M->Slot = S; const Friend* const P = Room->Find(Id); M->Name = P ? P->Name : "Driver"; Mates.push_back(std::move(M)); }
			On = Stage::Dimming; Since = 0; Is.Entry = std::min(Is.Entry, std::floor(std::max(0., Cash) / 50) * 50); if (Is.Entry > 0 && Pay) Pay(-Is.Entry); return;
		}
		case Tells::End: { const bool bQuit = R.Whole(1) != 0; const double At = R.Exact(); if (!R.Done() || !bTogether || N != Number || !std::isfinite(At)) return; for (const auto& M : Mates) if (M->Id == F.Id && !M->bDone && !M->bOut) { if (bQuit) M->bOut = true; else { M->bDone = true; M->Time = At; } } return; }
		case Tells::Tree: { const double There = R.Exact(), In = R.Num(.001, 2); if (R.Done() && On == Stage::Lining && Foe == F.Id && N == Number && Caller) TreeAt = std::max(1e-9, Clamp(Here(There, In - .05), Now - 1, Now + 1)); return; }
		case Tells::Slip:
		{
			TimeSlip S; for (double* V : {&S.Reaction, &S.Sixty, &S.Eighth, &S.Time, &S.Mph}) { *V = R.Exact(); if (!std::isfinite(*V)) return; } const auto Flags = R.Whole(1); S.bRed = Flags & 1; S.bDone = Flags & 2; S.bOut = Flags & 4; if (!R.Done() || Foe != F.Id || N != Number) return; if (On == Stage::Lining && !TreeAt && S.bOut) { if (Tip) Tip(F.Name + " does not want to any more"); Clear(); On = Stage::Idle; Still = -3; return; } if (On == Stage::Racing && Day.Run && Day.Run->Lanes[1].bFar) Day.Run->Lanes[1].Slip = S; return;
		}
		case Tells::Crowd:
		{
			const size_t Many = size_t(R.Whole(1)); if (Many > size_t(MostCars)) return; std::vector<Wish> All; for (size_t K = 0; K < Many; K++) { Wish W; W.Of = F.Id; W.Nr = uint32_t(R.Whole(4)); W.Seed = uint32_t(R.Whole(4)); W.Who = GetRules(R); All.push_back(W); } if (!R.Done()) return; const auto Named = [&All](uint32_t X) { return std::any_of(All.begin(), All.end(), [X](const Wish& W) { return W.Nr == X; }); };
			std::erase_if(Wishes, [&](const Wish& W) { return W.Of == F.Id && !Named(W.Nr); }); for (const auto& O : Theirs) if (O->Of == F.Id && !Named(O->TheirNr)) O->bOut = true; if (!(Caller == F.Id && bTogether)) std::erase_if(Theirs, [&](const auto& O) { return O->Of == F.Id && O->bOut; }); /* in a race they stay on the list, as out */ for (const Wish& W : All) if (!Of_(F.Id, W.Nr) && std::none_of(Wishes.begin(), Wishes.end(), [&](const Wish& O) { return O.Of == F.Id && O.Nr == W.Nr; })) Wishes.push_back(W); return;
		}
		case Tells::Moves:
		{
			const double T0 = R.Exact(); const size_t Many = size_t(R.Whole(1)); if (Many > size_t(MostCars)) return; for (size_t K = 0; K < Many && R.bGood; K++)
			{
				const uint32_t X = uint32_t(R.Whole(4)); const auto Flags = R.Whole(1); const int L = int(R.Whole(1)); const double M = R.Num(.1, 3), At = R.Num(.0001, 4); const size_t Size = size_t(R.Whole(1)); if (!R.bGood || R.At + Size > What.size()) return; const auto C = CarNow::Read(What.subspan(R.At, Size)); R.At += Size; Rider* const O = Of_(F.Id, X); if (!C || !O || O->bOut || (T0 <= O->T && O->T - T0 < 5)) continue; O->T = T0; O->Laps = L; O->Metres = M; O->bDone = Flags & 1; O->bBroke = Flags & 2; O->Time = At; O->bBrakes = C->bBrake;
				const bool bJump = O->Pull.bHeard && (O->Car->Pos - C->Pos).Length() > 25; O->Pull.Take(*O->Car, C->Pos, C->Rot, C->Vel, C->Ang, F.bSkew ? Clamp(Now + F.Skew - T0, 0, 1) : .04, bJump); Follow(*O->Car, O->Pull, *C); if (C->bChute) O->Chute.Throw(99); else O->Chute.Cut();
			} return;
		}
		}
	}
}
