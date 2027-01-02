#include "Party.h"
#include <algorithm>
#include "Police/Touch.h"

namespace Ride
{
	Party::Party(PeerId Mine, Carrier& Through, double Now, bool bMade) : I(Mine), Out(Through), Boss(Mine), Clock(Now), Began(Now) { if (bMade) Rank = 1; }
	Party::~Party() { if (OnEnd) OnEnd(); if (OnOver) OnOver(); if (OnShut) OnShut(); if (OnShutFloor) OnShutFloor(); if (OnShutHome) OnShutHome(); if (OnShutShow) OnShutShow(); for (const auto& F : Crew) Post(F->Id, {uint8_t(Mail::Bye)}, true); Leave(); }
	Friend* Party::Find(PeerId Who) { for (const auto& F : Crew) if (F->Id == Who) return F.get(); return nullptr; }
	Friend* Party::Nr(int N) { for (const auto& F : Crew) if (F->Nr == N) return F.get(); return nullptr; }
	bool Party::Alone() const { return std::none_of(Crew.begin(), Crew.end(), [](const auto& F) { return F->bKnown; }); }
	double Party::Since(const Friend& F, double T) const { return F.bSkew ? Clamp(Clock + F.Skew - T - Frame, 0, 1) : .04; } // seconds ago, by their clock, when this picture's own steps, which are still to come, are taken off

	// ---- onto a map and off it
	void Party::Enter(const Stage& What)
	{
		Leave(); On = What; bWas = false; OldTrip = Is.Trip; for (const auto& F : Crew) { F->bHere = false; F->Car.reset(); F->Pull = {}; Dress(*F); } if (On.Road) On.Road->Lead(bHost); if (On.Police) On.Police->Lead(bHost);
	}
	void Party::Leave() { if (On.Road) { On.Road->Friends.clear(); On.Road->Lead(true); } if (On.Police) { for (const auto& F : Crew) On.Police->Leave(F->Nr); On.Police->Lead(true); } On = {}; Theirs.clear(); for (const auto& F : Crew) { F->bHere = false; F->Car.reset(); F->Pull = {}; } }

	// ---- who is here
	void Party::Met(PeerId Who) { if (Who == I || Find(Who) || int(Crew.size()) >= Most - 1) return; auto F = std::make_unique<Friend>(); F->Id = Who; F->Seen = Clock; F->Nr = 1; while (Nr(F->Nr)) F->Nr++; Crew.push_back(std::move(F)); Hello(Who); }
	void Party::Gone(Friend& F) { if (OnGone) OnGone(F); Wins.erase(F.Id); if (On.Police) On.Police->Leave(F.Nr); if (On.Road) std::erase(On.Road->Friends, F.Car.get()); std::erase(Theirs, F.Car.get()); if (F.bKnown && Tip) Tip(F.Name + " left"); std::erase_if(Crew, [&F](const auto& O) { return O.get() == &F; }); Elect(); }
	void Party::Lost(PeerId Who) { if (Friend* F = Find(Who)) Gone(*F); }
	void Party::Hello(PeerId To) { Packer P(Mail::Hello); P.Whole(uint64_t(Rules), 2); uint32_t Last = Rank; for (const auto& F : Crew) Last = std::max(Last, F->Rank); P.Whole(Rank, 4); P.Whole(Last, 4); P.Text(Name, 80); P.Text(Wears); Post(To, P.B, true); }
	void Party::Greeted(Friend& F, Reader& R)
	{
		const int Theirs_ = int(R.Whole(2)); if (Theirs_ != Rules) { Trouble = "A friend has a different version of the game. Bring both up to date."; return; } const uint32_t N = uint32_t(R.Whole(4)), Last = uint32_t(R.Whole(4)); const std::string Called = CleanName(R.Text(80)), Wore = R.Text(); if (!R.Done()) return;
		const bool bFirst = !F.bKnown; F.bKnown = true; F.Rank = N; F.Name = Called.empty() ? "Driver" : Called; Trouble.clear(); if (bFirst || Wore != F.Wears) { F.Wears = Wore; Dress(F); }
		if (!Rank && N) { Rank = std::min(Last, 1000000u); for (const auto& O : Crew) Rank = std::max(Rank, O->Rank); Rank++; for (const auto& O : Crew) Hello(O->Id); } // whoever comes later stands further back
		Elect(); if (bFirst) { if (Tip) Tip(F.Name + " is here"); if (bHost) Worlds(F.Id); if (OnMet) OnMet(F); }
	}
	void Party::Dress(Friend& F)
	{
		if (!F.bKnown || !SpecFor || !On.Map) return; const CarSpec S = SpecFor(F.Wears); F.Dressed++; if (!F.Car) { F.Car = std::make_unique<CarPhysics>(S, *On.Map); F.Car->Pos = F.Car->PrevPos = {0, -500, 0}; F.Pull = {}; F.bApart = false; } else F.Car->Refit(S); if (F.Door.Of != DoorsOf(S.Id)) F.Door = Doors(DoorsOf(S.Id));
	}
	// The host is whoever has been here longest and is awake; everybody works out the same.
	void Party::Elect()
	{
		PeerId Best = 0; uint32_t Least = 0; const auto Try = [&](PeerId Who, uint32_t N) { if (N && (!Least || N < Least || (N == Least && Who < Best))) { Least = N; Best = Who; } }; Try(I, Rank); for (const auto& F : Crew) if (F->bKnown && !F->bAsleep) Try(F->Id, F->Rank); if (!Least) Best = I;
		const bool bWasHost = bHost; const PeerId WasBoss = Boss; bHost = Best == I; Boss = Best; if (bHost == bWasHost && Boss == WasBoss) return; if (On.Road) On.Road->Lead(bHost); if (On.Police) On.Police->Lead(bHost); for (const auto& F : Crew) { F->Pushed = F->Moved = {}; F->CopsT = -1e18; }
		if (bHost && !Alone()) { if (Tip && !bWasHost) Tip("You are the host now"); for (const auto& F : Crew) Worlds(F->Id); }
	}
	void Party::Tell(const std::string& Called, const std::string& Wore) { const std::string N = CleanName(Called); const bool bLook = Look_.Take(Wore, Clock); if (N == Name && !bLook) return; Name = N.empty() ? "Driver" : N; Wears = Look_.Said; for (const auto& F : Crew) Hello(F->Id); }
	void Party::SetWorld(WorldNow To) { if (!bHost) return; To.Trip = uint16_t(Is.Trip + (!Is.Map.empty() && To.Map != Is.Map)); if (To == Is) return; if (To.Trip != Is.Trip) OldTrip = Is.Trip; Is = To; for (const auto& F : Crew) Worlds(F->Id); }
	void Party::Worlds(PeerId To) { WorldAt = Clock; if (Is.Map.empty()) return; Packer P(Mail::World); P.Whole(Is.Trip, 2); P.Text(Is.Map, 40); P.Whole(uint64_t(Is.Mood), 1); P.Whole(uint64_t(Is.Police), 1); P.Num(Is.Amount, .01, 2); P.Whole(Is.bBumps, 1); const std::vector<uint8_t> Sky = SkyOf ? SkyOf() : std::vector<uint8_t>(); P.Whole(Sky.size(), 1); P.B.insert(P.B.end(), Sky.begin(), Sky.end()); Post(To, P.B, true); }
	void Party::Say(Said What, int More) { if (What == Said::Theft && bHost) { if (On.Police) On.Police->Begin(); return; } Packer P(Mail::Say); P.Whole(uint64_t(What), 1); P.Whole(uint64_t(More), 1); for (const auto& F : Crew) Post(F->Id, P.B, true); }
	bool Party::Hears(const Friend& F) const // whoever sits in this car, or is not far from it
	{
		if (!On.Car || !F.bHere) return false; const Vec From = Booth.value_or(On.Car->Pos); if (F.Rides == I && !Booth) return true; const Friend* In = nullptr; if (F.Rides) for (const auto& O : Crew) if (O->Id == F.Rides) In = O.get(); if (!F.bWalks || F.Rides) { const Friend& At = In ? *In : F; return At.Visible() && (At.Car->Pos - From).Length() < 130; } return (Vec{F.Feet.X, F.Feet.Y, F.Feet.Z} - From).Length() < 130;
	}
	bool Party::Near() const { for (const auto& F : Crew) if (Hears(*F)) return true; return false; }
	void Party::Play(double Loud, std::span<const uint8_t> Piece) { if (Piece.size() > 390) return; Packer P(Mail::Music); P.Part(Loud / 1.5); P.B.insert(P.B.end(), Piece.begin(), Piece.end()); for (const auto& F : Crew) if (Hears(*F)) Post(F->Id, P.B, false); }
	void Party::Talk(std::span<const uint8_t> Voice, double Now, uint8_t How) { if (Voice.size() > 1100 || !(How & 3)) return; Packer P(Mail::Voice); P.Exact(Now); P.Whole(How, 1); P.B.insert(P.B.end(), Voice.begin(), Voice.end()); for (const auto& F : Crew) if (F->bKnown && ((How & 2) || Hears(*F))) Post(F->Id, P.B, false); }
	void Party::Film(const std::string& Id, double At, bool bPlays, double Loud, bool bHouse) { Packer P(Mail::Film); P.Text(Id, 16); P.Num(At, .1, 3); P.Whole(uint64_t(int(bPlays) | bHouse << 1), 1); P.Part(Loud / 1.5); for (const auto& F : Crew) if (F->bKnown) Post(F->Id, P.B, true); }

	// ---- what comes in
	void Party::Heard(PeerId From, std::span<const uint8_t> What, double Now)
	{
		Clock = std::max(Clock, Now); Frame = Clamp(Clock - Ended, 0, .05); Friend* F = Find(From); if (!F || What.empty()) return; F->Seen = Clock; Reader R(What); const Mail Kind = Mail(What[0]); const bool bBoss = !bHost && From == Boss;
		if (Kind == Mail::Hello) { Greeted(*F, R); return; } if (Kind == Mail::Bye) { Gone(*F); return; }
		if (Kind == Mail::Ping) { const double T = R.Exact(); const uint32_t N = uint32_t(R.Whole(4)); if (!R.Done()) return; Packer P(Mail::Pong); P.Exact(T); P.Exact(Now); Post(From, P.B, false); if (F->bKnown && N != F->Rank) { F->Rank = N; Elect(); } return; }
		if (Kind == Mail::Pong) { const double T = R.Exact(), There = R.Exact(), Trip = Now - T; if (!R.Done() || Trip < 0 || Trip > 5) return; F->Lag += (Trip - F->Lag) * .3; if (Trip <= F->Best) { F->Best = Trip; F->Skew = There - (Now - Trip / 2); F->bSkew = true; } return; } // clocks differ between computers; the quickest bounce of late is the most exact
		if (!F->bKnown) return;
		if (Kind == Mail::World && bBoss)
		{
			WorldNow W; W.Trip = uint16_t(R.Whole(2)); W.Map = R.Text(40); W.Mood = std::min(int(R.Whole(1)), 9); W.Police = std::min(int(R.Whole(1)), 3); W.Amount = Clamp(R.Num(.01, 2), 0, 3); W.bBumps = R.Whole(1) != 0; const size_t Sky = size_t(R.Whole(1)); if (!R.bGood || R.At + Sky != What.size() || W.Map.empty()) return;
			const int By = int16_t(uint16_t(W.Trip - Is.Trip)); if (bTold && By < 0) return; if (Sky && OnSky) OnSky(What.subspan(What.size() - Sky)); if (bTold && W == Is) return; const bool bMap = W.Map != Is.Map || (bTold && By > 0); if (bMap) OldTrip = uint16_t(Is.Trip == W.Trip ? W.Trip - 1 : Is.Trip); bTold = true; Is = W; if (OnWorld) OnWorld(Is, bMap);
		}
		else if (Kind == Mail::Say) { const Said S = Said(R.Whole(1)); const int More = int(R.Whole(1)); if (!R.Done()) return; if (S == Said::Theft) { if (bHost && On.Police && F->bHere) On.Police->Begin(F->Nr); } else if (OnSay && (S != Said::Strike || bBoss)) OnSay(*F, S, More); }
		else if (Kind == Mail::Voice) { const double T = R.Exact(); const uint8_t How = uint8_t(R.Whole(1)); if (R.bGood && T > F->SaidT - 5) { F->SaidT = std::max(F->SaidT, T); F->How = How; if (OnVoice) OnVoice(*F, What.subspan(10)); } }
		else if (Kind == Mail::Film) { const std::string Id = R.Text(16); const double At = R.Num(.1, 3); const uint64_t Bits = R.Whole(1); const bool bOn = Bits & 1; const double Loud = R.Part() * 1.5; if (!R.Done()) return; F->bHouse = Bits & 2; for (const char C : Id) if (!std::isalnum(static_cast<unsigned char>(C)) && C != '-' && C != '_') return; F->Film = Id; F->FilmAt = At; F->FilmT = Clock; F->bFilm = bOn && Id.size() == 11; F->FilmLoud = Loud; }
		else if (Kind == Mail::Race) { if (OnRace && F->bHere) OnRace(*F, What); }
		else if (Kind == Mail::Meet) { if (OnMeet && F->bHere) OnMeet(*F, What); }
		else if (Kind == Mail::Times) { if (OnTimes) OnTimes(*F, What); } // whichever map they are on
		else if (Kind == Mail::Casino) { if (OnCasino) OnCasino(*F, What); }
		else if (Kind == Mail::Floor) { if (OnFloor) OnFloor(*F, What); } else if (Kind == Mail::Home) { if (OnHome) OnHome(*F, What); } else if (Kind == Mail::Show) { if (OnShow && F->bHere) OnShow(*F, What); }
		else if (Kind == Mail::Music) { const double L = R.Part() * 1.5; if (R.bGood && What.size() < 400) { F->Loud = L; if (OnMusic) OnMusic(*F, What.subspan(2)); } }
		else if (Kind == Mail::Car)
		{
			const auto N = CarNow::Read(What); if (!N || (F->Pull.bHeard && N->T <= F->Last.T && F->Last.T - N->T < 5)) return; if (N->Trip != uint8_t(Is.Trip) || !On.Car || !F->Car) { F->bHere = false; F->Last = *N; return; }
			CarPhysics& C = *F->Car; const bool bJump = !F->bHere || N->Jump != F->Last.Jump; F->Last = *N; F->Pull.Take(C, N->Pos, N->Rot, N->Vel, N->Ang, Since(*F, N->T), bJump); F->bHere = true; if (bJump) { F->bApart = false; if (bHost && On.Police) On.Police->Again(F->Nr); }
			Follow(C, F->Pull, *N);
			if (F->DoorHold <= 0 && N->Doors != F->DoorKnown) { F->Door.Unpack(N->Doors); F->DoorKnown = N->Doors; }
		}
		else if (Kind == Mail::Foot)
		{
			const double T = R.Exact(); const uint8_t Trip = uint8_t(R.Whole(1)); const bool bOut = R.Whole(1) != 0; const PeerId In = R.Whole(8); AfootBytes B{}; for (uint8_t& X : B) X = uint8_t(R.Whole(1)); if (!R.Done() || Trip != uint8_t(Is.Trip) || (T <= F->FeetT && F->FeetT - T < 5)) return;
			F->FeetWas = F->bWalks == bOut ? F->Feet : Unpack(B); F->FeetWasT = F->FeetT; F->Feet = Unpack(B); F->FeetT = T; F->bWalks = bOut; F->Rides = In;
		}
		else if (Kind == Mail::Hands) { const uint8_t Trip = uint8_t(R.Whole(1)); if (R.bGood && Trip == uint8_t(Is.Trip) && What.size() < 200) { F->Hands.assign(What.begin() + 2, What.end()); F->HandsNr++; } }
		else if (Kind == Mail::Road && bBoss && On.Road) { if (const auto N = ReadRoad(What); N && N->Trip == TripNow()) On.Road->Hear(N->List, Since(*F, N->T)); }
		else if (Kind == Mail::Blows && bHost && On.Road) { for (int K = int(R.Whole(1)); K > 0 && R.bGood; K--) { Blow B; B.Id = int(R.Whole(2)); B.Jx = R.Num(1, 3); B.Jz = R.Num(1, 3); B.Ox = R.Num(.01, 2); B.Oz = R.Num(.01, 2); if (R.bGood) On.Road->Struck(B); } }
		else if (Kind == Mail::Police && bBoss && On.Police) { const double T = R.Exact(); const uint8_t Trip = uint8_t(R.Whole(1)); const int Mine = int(R.Whole(1)); PoliceNews N; if (R.bGood && Trip == TripNow() && T > F->CopsT && N.Unpack(What.subspan(R.At))) { F->CopsT = T; On.Police->Hear(N, Mine, Since(*F, T)); } }
		else if (Kind == Mail::Shoved && bBoss && On.Car) { Vec P, M; for (double* V : {&P.X, &P.Y, &P.Z}) *V = Clamp(R.Num(.001, 2), -15, 15); for (double* V : {&M.X, &M.Y, &M.Z}) *V = Clamp(R.Num(.0005, 2), -1, 1); const double S = R.Num(.001, 2), H = R.Num(.01, 2); if (R.Done()) { On.Car->Vel += P; On.Car->Pos += M; On.Car->Ang.Y += Clamp(S, -4, 4); On.Car->Hit = std::max(On.Car->Hit, H); } } // what a police car, which only the host really has, did to ours
		else if (Kind == Mail::Door && On.Door) { const uint8_t B = uint8_t(R.Whole(1)); if (R.Done()) On.Door->Unpack(B); }
	}

	// ---- around every step
	void Party::Before(double Dt)
	{
		Theirs.clear(); if (!On.Car) return; for (const auto& P : Crew)
		{
			Friend& F = *P; if (!F.Car || !F.bHere) { if (On.Police) On.Police->Leave(F.Nr); continue; } F.Pull.Step(*F.Car, Dt); F.DoorHold = std::max(0., F.DoorHold - Dt); F.Door.Step(Dt, F.Car->Vel.Length()); if (F.Pull.Quiet > 6) { if (On.Police) On.Police->Leave(F.Nr); continue; } Theirs.push_back(F.Car.get()); if (bHost && On.Police) { if (F.Last.bRaces) On.Police->Leave(F.Nr); else On.Police->Join(F.Nr, *F.Car); } // nobody is chased during a race
			if (!Is.bBumps || F.Pull.Quiet > 1.5) continue; const Vec D = F.Car->Pos - On.Car->Pos; if (std::abs(D.Y) > 1.6 || D.X * D.X + D.Z * D.Z > 64) { F.bApart = true; continue; } if (!F.bApart) { Shape A, B; A.Put(*On.Car); B.Put(*F.Car); F.bApart = !Overlap(A, B).bHit; continue; } // just put down on top of each other: no bang until they have come apart
			const Vec At = F.Car->Pos; if (Collide(*On.Car, *F.Car) > 0) { F.Pull.Off += F.Car->Pos - At; F.Pull.Vel = F.Car->Vel; F.Pull.Ang = F.Car->Ang; } // everybody moves only their own car; until we hear from the other one it is taken to have been pushed as well
		}
		if (On.Road) On.Road->Friends = Theirs;
	}
	void Party::After()
	{
		if (!On.Car) return; if (On.Police) On.Police->Spare(bRaces); for (const auto& P : Crew) { Friend& F = *P; if (const uint8_t B = F.Door.Pack(); F.Car && B != F.DoorKnown) { F.DoorKnown = B; F.DoorHold = .6; Packer O(Mail::Door); O.Whole(B, 1); Post(F.Id, O.B, true); } } // somebody here opened a friend's door
		if (!bHost || !On.Police) return; for (const auto& P : Crew) if (const Wanted* W = On.Police->H->Find(P->Nr)) { P->Pushed += W->Pushed; P->Moved += W->Moved; P->Spun += W->Spun; P->Hit = std::max(P->Hit, W->Hit); }
	}

	// ---- what goes out
	void Party::Send(double Now, const Mine_& Me)
	{
		Clock = Ended = std::max(Clock, Now); if (!Rank && Clock - Began > 8 && Alone()) { Rank = 1; Elect(); }
		if (Clock - Beat > .5)
		{
			Beat = Clock; bool bWoke = false; for (const auto& F : Crew) { const bool bSlept = F->bAsleep; F->bAsleep = Clock - F->Seen > 3.5; bWoke |= bSlept != F->bAsleep; F->Best *= 1.005; Packer P(Mail::Ping); P.Exact(Clock); P.Whole(Rank, 4); Post(F->Id, P.B, false); if (!F->bKnown) Hello(F->Id); } if (bWoke) Elect();
			for (size_t K = Crew.size(); K-- > 0;) if (Clock - Crew[K]->Seen > 120) Gone(*Crew[K]); // no goodbye, and nothing for longer than any map takes to load
		}
		if (bHost && Clock - WorldAt > 3) for (const auto& F : Crew) Worlds(F->Id);
		if (!On.Car) return; const CarPhysics& C = *On.Car; if (bWas && std::hypot(C.Pos.X - Was.X, C.Pos.Z - Was.Z) > 10 + C.Vel.Length() * .5) { Jump++; for (const auto& F : Crew) F->bApart = false; } Was = C.Pos; bWas = true; if (Crew.empty()) return;
		const auto Each = [this](const std::vector<uint8_t>& B) { for (const auto& F : Crew) if (F->bKnown) Post(F->Id, B, false); };
		if (Clock - CarAt > .031) { CarAt = Clock; CarNow N = CarNow::Of(C); N.T = Clock; N.Trip = TripNow(); N.Jump = Jump; N.Doors = On.Door ? On.Door->Pack() : 0; N.bBrake = Me.bBrake; N.bLights = Me.bLights; N.bTalks = Me.bTalks; N.bHorn = Me.bHorn; N.bRaces = bRaces; N.bChute = Me.bChute; N.Window = Me.Window; N.Lamps = Me.Lamps; Each(N.Pack()); }
		if (Clock - FeetAt > (Me.bWalks ? .05 : .4)) { FeetAt = Clock; Packer P(Mail::Foot); P.Exact(Clock); P.Whole(TripNow(), 1); P.Whole(Me.bWalks, 1); const Friend* In = Me.InCar ? Nr(Me.InCar) : nullptr; P.Whole(In ? In->Id : 0, 8); for (const uint8_t B : Pack(Me.Feet)) P.Whole(B, 1); Each(P.B); }
		if (!Me.Hands.empty()) { const uint8_t Now_ = Me.Hands[0]; if (Now_) HandsOn = Clock; if (Clock - HandsOn < 1 && (Now_ != WasDoing || Clock - HandsAt > .2)) { HandsAt = Clock; Packer P(Mail::Hands); P.Whole(TripNow(), 1); P.B.insert(P.B.end(), Me.Hands.begin(), Me.Hands.end()); Each(P.B); } WasDoing = Now_; } // five times a second and with every new movement; a second longer than there is something in them, in case the last one is lost
		if (!bHost) { if (On.Road && !On.Road->Blows.empty() && Boss != I) { auto& B = On.Road->Blows; Packer P(Mail::Blows); const size_t N = std::min(B.size(), size_t(20)); P.Whole(N, 1); for (size_t K = 0; K < N; K++) { P.Whole(uint64_t(B[K].Id), 2); P.Num(B[K].Jx, 1, 3); P.Num(B[K].Jz, 1, 3); P.Num(B[K].Ox, .01, 2); P.Num(B[K].Oz, .01, 2); } B.clear(); Post(Boss, P.B, true); } return; }
		if (On.Road && Clock - RoadAt > .08) { RoadAt = Clock; const double Far = ++Round % 4 ? 560 : 1400; for (const auto& F : Crew) if (F->bKnown && F->bHere) for (const auto& B : PackRoad(On.Road->Near_(F->Car->Pos.X, F->Car->Pos.Z, Far), Clock, TripNow())) Post(F->Id, B, false); } // what is far off is told a quarter as often
		if (On.Police && Clock - CopsAt > .05)
		{
			CopsAt = Clock; std::vector<uint8_t> News; On.Police->H->Now().Pack(News); for (const auto& F : Crew) if (F->bKnown && F->bHere)
			{
				Packer P(Mail::Police); P.Exact(Clock); P.Whole(TripNow(), 1); P.Whole(uint64_t(F->Nr), 1); P.B.insert(P.B.end(), News.begin(), News.end()); Post(F->Id, P.B, false);
				if (F->Pushed.Length() + F->Moved.Length() > 1e-3 || F->Hit > 0) { Packer S(Mail::Shoved); for (const double V : {F->Pushed.X, F->Pushed.Y, F->Pushed.Z}) S.Num(V, .001, 2); for (const double V : {F->Moved.X, F->Moved.Y, F->Moved.Z}) S.Num(V, .0005, 2); S.Num(F->Spun, .001, 2); S.Num(F->Hit, .01, 2); Post(F->Id, S.B, true); F->Pushed = F->Moved = {}; F->Spun = F->Hit = 0; }
			}
		}
	}

	// ---- for the game
	Afoot Friend::Shown(double Now) const { const double T = Now + Skew - .1; return FeetT > FeetWasT && FeetT - FeetWasT < 1 ? Between(FeetWas, Feet, Clamp((T - FeetWasT) / (FeetT - FeetWasT), 0, 1.3)) : Feet; }
	std::vector<NearCar> Party::Cars() { std::vector<NearCar> Out_; for (const auto& F : Crew) if (F->Visible()) { NearCar N = NearOf(*F->Car, &F->Door, F->Nr); for (const auto& O : Crew) if (O->bWalks && O->Rides == F->Id) N.Taken |= uint8_t(1 << std::max<int>(1, O->Feet.Seat)); if (F->bWalks) N.bStands = N.bStands && !F->Rides; Out_.push_back(N); } return Out_; }
	std::optional<Place> Party::Beside(const Friend& F, double& Speed) const
	{
		if (!F.Visible() || !On.Map) return std::nullopt; const CarPhysics& C = *F.Car; const auto Busy = [&](double X, double Z, double Room) { if (On.Road) for (const auto& O : On.Road->List) if (std::hypot(O->X - X, O->Z - Z) < Room + O->Length / 2) return true; return std::any_of(Crew.begin(), Crew.end(), [&](const auto& O) { return O->Visible() && std::hypot(O->Car->Pos.X - X, O->Car->Pos.Z - Z) < std::min(6., Room); }); };
		const RoadSpot Q = On.Map->Road(C.Pos.X, C.Pos.Z, C.Pos.Y); if (Q.Index >= 0 && std::abs(Q.Lat) < double(On.Map->Points()[size_t(Q.Index)].Half)) { const int Side = Q.Lat < 0 ? -1 : 1; Speed = Clamp(C.Vel.Dot({Q.Dx * Side, 0, Q.Dz * Side}), 0, 60); for (int N = 3; N < 30; N++) { const Place P = On.Map->OnRoad(On.Map->StepAlong(Q.Index, -N * Side), Side); if (!Busy(P.X, P.Z, 9)) return P; } } // behind them on the road
		Speed = 0; const double Yaw = std::atan2(-C.Fwd.X, -C.Fwd.Z); for (const auto& [A, B] : {Pair{3.6, 0}, Pair{-3.6, 0}, Pair{7.2, 0}, Pair{-7.2, 0}, Pair{0, 9}, Pair{4, 9}}) { const Place P{C.Pos.X + std::cos(Yaw) * A + std::sin(Yaw) * B, C.Pos.Z - std::sin(Yaw) * A + std::cos(Yaw) * B, Yaw}; if (!Busy(P.X, P.Z, 3.4) && std::abs(On.Map->Sample(P.X, P.Z, C.Pos.Y).Height - (C.Pos.Y - C.S.CgHeight)) < .6) return P; } return std::nullopt;
	}
	// Newcomers park next to each other instead of inside each other.
	Place Party::Slot(const Place& S) const
	{
		for (int N = 0; N < 12; N++) { const double Back = N * 8; const int K = On.Map ? On.Map->Road(S.X, S.Z).Index : -1; Place P = S; if (N && K >= 0) { const RoadSpot Q = On.Map->Road(S.X, S.Z); const double Way = -std::sin(S.Yaw) * Q.Dx - std::cos(S.Yaw) * Q.Dz; P = On.Map->OnRoad(On.Map->StepAlong(K, int(Way > 0 ? -N * 2 : N * 2)), Way > 0 ? 1 : -1); } else P.X += std::sin(S.Yaw) * Back, P.Z += std::cos(S.Yaw) * Back;
			if (std::none_of(Crew.begin(), Crew.end(), [&P](const auto& F) { return F->Visible() && std::hypot(F->Car->Pos.X - P.X, F->Car->Pos.Z - P.Z) < 6; })) return P; } return S;
	}
}
