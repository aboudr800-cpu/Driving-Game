#include "Net/Race.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace Ride
{
	static constexpr double RaceMile = 1609.344, RaceFoot = .3048, RaceNear = 91, RaceLead = 305, RaceRoll = 26.8;                                          // 300 ft to be asked, 1,000 ft ahead to win by pulling away, 60 mph at the start
	static constexpr double RaceAsk = 10, RaceSet = 5.2, RacePlace = 1.2, RaceHold = RaceSet - RacePlace, RaceRow = 11, RaceWait = 45, RaceShow = 14, RaceSure = 3; // seconds, and metres between two rows of cars
	static double HalfTurn(double A) { return std::atan2(std::sin(A), std::cos(A)); }
	static bool KnownKind(const RaceKind& K) { return std::find(RaceKinds.begin(), RaceKinds.end(), K) != RaceKinds.end(); }
	static bool InList(const std::vector<PeerId>& L, PeerId Id) { return std::find(L.begin(), L.end(), Id) != L.end(); }
	std::string RaceName(const RaceKind& K) { return K.bAway ? "Pull 1,000 ft ahead to win" : "Sprint, " + std::to_string(K.Miles) + " miles"; }
	static std::string RaceTime(double S) { const long T = std::max(0L, std::lround(S * 10)); char B[32]; std::snprintf(B, sizeof B, "%ld:%02ld.%ld", T / 600, T / 10 % 60, T % 10); return B; }
	static std::string RaceFar(double M, bool bMiles) { char B[32]; if (bMiles && M / RaceMile < .1) std::snprintf(B, sizeof B, "%ld ft", std::max(0L, std::lround(M / RaceFoot / 10) * 10)); else if (bMiles) std::snprintf(B, sizeof B, "%.1f mi", M / RaceMile); else if (M < 950) std::snprintf(B, sizeof B, "%ld m", std::max(0L, std::lround(M / 5) * 5)); else std::snprintf(B, sizeof B, "%.1f km", M / 1000); return B; }
	static std::string Thousands(int V) { std::string S = std::to_string(V); if (S.size() > 3) S.insert(S.size() - 3, ","); return S; }
	static std::string CardLine(const RaceCard& C) { return C.Car + ", " + C.Class + ", " + Thousands(C.Power) + " hp"; }
	static const char* RaceOrdinal(size_t N) { static const char* const Names[] = {"", "1st", "2nd", "3rd", "4th", "5th", "6th", "7th", "8th", "9th", "10th"}; return Names[std::min(N, size_t(10))]; }

	// ---- the road
	const RoadLine& Course::Line(int I) const { const auto& L = Map.Lines(); for (const RoadLine& R : L) if (I >= R.From && I < R.From + R.Count) return R; return L.front(); }
	std::optional<Course::Way> Course::Find(double X, double Z, const Vec& F, double Y) const
	{
		const RoadSpot Q = Map.Road(X, Z, Y); if (Q.Index < 0 || !std::isfinite(Q.Lat) || Line(Q.Index).bOneWay) return std::nullopt; /* no race begins on a ramp */ const double On = F.X * Q.Dx + F.Z * Q.Dz; return Way{Q.Index, Two(Q.Index) ? (On < 0 ? -1 : 1) : Q.Lat < 0 ? -1 : 1}; // with a barrier in the middle, only the side one is on will do
	}
	double Course::Bend(int I, int Side, double M) const
	{
		const double Gap = double(Line(I).Gap); const int K = std::max(1, int(std::lround(15 / Gap))); double Most = 0; for (double At = 0; At < M; At += 15) { const int A = Map.StepAlong(I, Side * int(std::lround(At / Gap))), B = Map.StepAlong(A, Side * K); const RoadPoint &P = Map.Points()[size_t(A)], &Q = Map.Points()[size_t(B)]; Most = std::max(Most, std::abs(std::atan2(double(P.Dx) * Q.Dz - double(P.Dz) * Q.Dx, double(P.Dx) * Q.Dx + double(P.Dz) * Q.Dz)) / (K * Gap)); } return Most;
	}
	double Course::Left(int I, int Side) const { const RoadLine& L = Line(I); return L.bLoop ? L.Count * double(L.Gap) * .9 : (Side > 0 ? L.From + L.Count - 1 - I : I - L.From) * double(L.Gap); }
	std::optional<Course::Start_> Course::Start(int I, int Side) const
	{
		const double Gap = double(Line(I).Gap); std::optional<Start_> Best; for (double M = 30; M < 900 && Left(I, Side) > M + 1000; M += 30) { const int At = Map.StepAlong(I, Side * int(std::lround(M / Gap))); const double V = std::min(RaceRoll, std::sqrt(3.2 / std::max(1e-5, Bend(At, Side, RaceHold * RaceRoll + 60)))); if (!Best || V > Best->V + .1) Best = Start_{At, Side, V}; if (V >= RaceRoll) break; } return Best;
	}
	void Course::Slot(int I, int Side, int Nr, double& Lat, double& Back) const
	{
		std::vector<double> L; for (const float V : Line(I).Lanes) if (V != 0) L.push_back(double(V)); if (L.size() == 1) L.push_back(-L[0]); if (L.empty()) L = {2, -2}; const int Many = int(L.size()); Lat = Side * L[size_t(Nr % Many)]; Back = Nr / Many * RaceRow;
	}
	std::optional<std::array<double, 2>> Course::Band(int I) const
	{
		std::vector<double> L; for (const float V : Line(I).Lanes) if (V != 0) L.push_back(double(V)); if (L.size() < 2) return std::nullopt; return std::array<double, 2>{Map.DivideAt(I) + .09, L.back() + (L.back() - L[L.size() - 2]) / 2};
	}
	Place Course::Spot(int I, int Side, double M, double Lat) const
	{
		const double F = M / double(Line(I).Gap), A = std::floor(F), T = F - A; const auto At = [&](double K) -> const RoadPoint& { return Map.Points()[size_t(Map.StepAlong(I, Side * int(K)))]; }; const RoadPoint &P = At(A), &Q = At(A + 1), &D = At(double(std::lround(F)));
		return {double(P.X) + (double(Q.X) - P.X) * T - double(D.Dz) * Lat, double(P.Z) + (double(Q.Z) - P.Z) * T + double(D.Dx) * Lat, std::atan2(-double(D.Dx) * Side, -double(D.Dz) * Side)};
	}
	double Course::Along(Mark& R, double X, double Z) const
	{
		const RoadSpot Q = Map.Road(X, Z); const RoadLine& L = Line(R.I0); if (Q.Index < L.From || Q.Index >= L.From + L.Count || !std::isfinite(Q.Lat)) return 0; const double At = Q.Index + Q.T; double D = At - R.At; if (L.bLoop) D -= std::round(D / L.Count) * L.Count; R.At = At; return D * double(L.Gap);
	}

	// ---- what is said
	static void WriteCard(Packer& P, const RaceCard& C) { P.Text(C.Car, 40); P.Text(C.Class, 4); P.Whole(uint64_t(std::clamp(C.Power, 0, 9999)), 2); }
	static RaceCard ReadCard(Reader& R) { RaceCard C; C.Car = R.Text(40); C.Class = R.Text(4); C.Power = std::min(int(R.Whole(2)), 9999); return C; }
	std::vector<uint8_t> Race::News::Pack() const
	{
		Packer P(Mail::Race); P.Whole(uint64_t(What), 1); P.Whole(uint64_t(N), 4); if (What == Do::Ask || What == Do::Set) { P.Whole(Kind.bAway, 1); P.Whole(uint64_t(Kind.Miles), 1); P.Whole(Who.size(), 1); for (const PeerId Id : Who) P.Whole(Id, 8); } if (What == Do::Ask || What == Do::In) WriteCard(P, Its);
		if (What == Do::Set) { P.Whole(uint64_t(I), 4); P.Whole(Side > 0, 1); P.Num(V, .001, 3); P.Exact(At); P.Num(In, .001, 2); } if (What == Do::End) { P.Whole(uint64_t(How), 1); P.Exact(Time); } if (What == Do::Won) P.Whole(uint64_t(Wins), 3); return P.B;
	}
	std::optional<Race::News> Race::News::Read(std::span<const uint8_t> From)
	{
		Reader R(From); News M; const int W = int(R.Whole(1)); if (W < 1 || W > int(Do::Won)) return std::nullopt; M.What = Do(W); M.N = int(R.Whole(4) & 0x7fffffff); if (M.What == Do::Ask || M.What == Do::Set) { M.Kind.bAway = R.Whole(1) != 0; M.Kind.Miles = int(R.Whole(1)); const size_t Many = size_t(R.Whole(1)); if (Many > size_t(MostPlayers) || !KnownKind(M.Kind)) return std::nullopt; for (size_t K = 0; K < Many; K++) M.Who.push_back(R.Whole(8)); } if (M.What == Do::Ask || M.What == Do::In) M.Its = ReadCard(R);
		if (M.What == Do::Set) { M.I = int(R.Whole(4) & 0x7fffffff); M.Side = R.Whole(1) ? 1 : -1; M.V = R.Num(.001, 3); M.At = R.Exact(); M.In = R.Num(.001, 2); } if (M.What == Do::End) { const int H = int(R.Whole(1)); if (H < 1 || H > 3) return std::nullopt; M.How = Ended(H); M.Time = R.Exact(); } if (M.What == Do::Won) M.Wins = int(R.Whole(3)); if (!R.Done()) return std::nullopt; return M;
	}

	// ---- who is here
	void Race::Enter(Party* In)
	{
		if (Room == In) return; Stop(); if (Room) { Room->OnRace = nullptr; Room->OnGone = nullptr; Room->OnMet = nullptr; Room->OnEnd = nullptr; } Room = In; if (!Room) return; Room->OnEnd = [this] { Enter(nullptr); };
		Room->OnRace = [this](Friend& F, std::span<const uint8_t> What) { Hear(F, What); }; Room->OnGone = [this](Friend& F) { Gone(F); }; Room->OnMet = [this](Friend& F) { Met(F); };
	}
	std::vector<Friend*> Race::Others() const { std::vector<Friend*> Out; if (Room) for (const auto& F : Room->All()) if (F->bKnown && F->bHere && F->Car) Out.push_back(F.get()); return Out; }
	Race::Racer* Race::Of(PeerId Id) { for (Racer& R : All) if (R.Id == Id) return &R; return nullptr; }
	Race::Racer* Race::Me() { return Room ? Of(Room->Me()) : nullptr; }
	const Race::Racer* Race::Mine() const { return const_cast<Race*>(this)->Me(); }
	int Race::WinsOf(PeerId Id) const { if (!Room) return 0; const auto W = Room->Wins.find(Id); return W == Room->Wins.end() ? 0 : W->second; }
	void Race::Gone(const Friend& F)
	{
		if ((On == Stage::Asked || On == Stage::Joined) && Asker.Id == F.Id) On = Stage::Idle; if (On == Stage::Asking) { std::erase_if(Yes, [&F](const Guest& Y) { return Y.Id == F.Id; }); std::erase(Near, F.Id); }
		if (Busy()) if (Racer* R = Of(F.Id); R && R->State == Ended::No) Marks(*R, Ended::Quit, T() - T0);
	}
	void Race::Met(const Friend& F) { if (const int W = WinsOf(Room->Me())) { News M; M.What = Do::Won; M.Wins = W; Say(M, F.Id); } }
	void Race::Stop() { On = Stage::Idle; Sweep.reset(); All.clear(); End.reset(); Yes.clear(); Near.clear(); Dark = 0; bPlaced = false; } // out of the room, or off the map

	// ---- asking
	void Race::Next() { Kind = (Kind + 1) % int(RaceKinds.size()); Word("Race: " + RaceName(RaceKinds[size_t(Kind)])); }
	void Race::Key()
	{
		const double Now = T(); if (!Room || !Car) { Word("Races are with friends: make a room or join one first"); return; }
		if (On == Stage::Asked) { On = Stage::Joined; Until = std::max(Until, Now) + 4; News M; M.What = Do::In; M.N = AskN; M.Its = MyCard(); Say(M, Asker.Id); }
		else if (On == Stage::Asking) { if (!Yes.empty()) Go(); else { News M; M.What = Do::Off; M.N = N; Say(M); On = Stage::Idle; Word("Race called off"); } }
		else if (On == Stage::Run) { const Racer* R = Me(); if (R && R->State != Ended::No) return; if (Now < Sure) Quit("You left the race"); else Sure = Now + RaceSure; }
		else if (On == Stage::Over) { std::vector<PeerId> Them; for (const Racer& R : All) if (!Mine_(R.Id)) Them.push_back(R.Id); Challenge(&Them); }
		else if (On == Stage::Idle) Challenge(nullptr);
	}
	// Again: the ones of the last race, wherever they are by now.
	void Race::Challenge(const std::vector<PeerId>* Again)
	{
		if (!bFree) return; const auto Them = Others(); if (Them.empty()) { Word(Again ? "The others have left" : "Races are with friends: make a room or join one first"); return; } std::vector<PeerId> Close; for (const Friend* F : Them) if (Again ? InList(*Again, F->Id) : F->Pull.Quiet < 3 && !F->bWalks && std::hypot(F->Car->Pos.X - Car->Pos.X, F->Car->Pos.Z - Car->Pos.Z) < RaceNear) Close.push_back(F->Id);
		if (Close.empty()) { Word(Again ? "The others have left" : "Nobody within 300 ft to race"); return; } if (!Here()) { Word("Drive onto a longer road to race"); return; }
		Plan = Again ? Is.Kind : RaceKinds[size_t(std::clamp(Kind, 0, int(RaceKinds.size()) - 1))]; On = Stage::Asking; End.reset(); Until = T() + RaceAsk; Yes.clear(); Near = Close; N++; News M; M.What = Do::Ask; M.N = N; M.Kind = Plan; M.Its = MyCard(); if (Again) M.Who = Close; Say(M);
	}
	std::optional<Course::Start_> Race::Here() const // on a road that ends, the other way will do as well
	{
		const auto Q = Road.Find(Car->Pos.X, Car->Pos.Z, Car->Fwd, Car->Pos.Y); if (!Q) return std::nullopt; if (const auto S = Road.Start(Q->I, Q->Side)) return S; if (Road.Line(Q->I).bLoop || !Road.Two(Q->I)) return std::nullopt; return Road.Start(Q->I, -Q->Side);
	}
	// Everybody who wants to is in: off we go.
	void Race::Go()
	{
		const auto At = Here(); if (!At) { News M; M.What = Do::Off; M.N = N; Say(M); On = Stage::Idle; Word("Drive onto a longer road to race"); return; }
		News M; M.What = Do::Set; M.N = N; M.Kind = Plan; M.I = At->I; M.Side = At->Side; M.V = At->V; M.At = T() + RaceSet; M.In = RaceSet; for (const Guest& Y : Yes) M.Who.push_back(Y.Id); M.Who.push_back(Room->Me()); Say(M); Begin(M, M.At);
	}
	bool Race::Begin(const News& M, double At)
	{
		const double Rolls = M.V * RaceHold; Sweep = Sweep_{At - RaceHold, M.I, M.Side}; if (!InList(M.Who, Room->Me())) return false;
		Is = M; On = Stage::Set; bPlaced = false; T0 = At; Metres = std::min(M.Kind.Miles * RaceMile, Road.Left(M.I, M.Side) - Rolls - 120); First = 0; Sure = Edged = -1e18; bWas = bThen = false; All.clear();
		for (size_t K = 0; K < M.Who.size(); K++) { Racer R; R.Id = M.Who[K]; const Friend* F = Room->Find(R.Id); R.Name = Mine_(R.Id) ? Room->Called() : F ? F->Name : "Driver"; Road.Slot(M.I, M.Side, int(K), R.Lat, R.Back); R.At = {M.I, double(M.I)}; R.S = -Rolls - R.Back; All.push_back(R); }
		End = Road.Spot(M.I, M.Side, Rolls + Metres, 0); return true;
	}

	// ---- what the others say. Anything may come in, so everything is looked at first.
	void Race::Hear(Friend& F, std::span<const uint8_t> What)
	{
		if (!Room || !Car || !F.Car) return; const auto Read = News::Read(What); if (!Read) return; const News& M = *Read; const double Now = T();
		switch (M.What)
		{
		case Do::Ask:
		{
			if (!bFree || !(M.Who.empty() ? std::hypot(F.Car->Pos.X - Car->Pos.X, F.Car->Pos.Z - Car->Pos.Z) < RaceNear * 1.3 : InList(M.Who, Room->Me()))) return;
			const bool bBoth = On == Stage::Asking && InList(Near, F.Id); if (bBoth ? F.Id > Room->Me() : On != Stage::Idle && On != Stage::Over) return; // two who ask each other at once both want to: the lower one's race it is
			if (bBoth) { News O; O.What = Do::Off; O.N = N; Say(O); } End.reset(); Asker = {F.Id, F.Name, M.Its}; AskN = M.N; AskKind = M.Kind; On = Stage::Asked; Until = Now + RaceAsk; if (bBoth) Key(); return;
		}
		case Do::In:
			if (On != Stage::Asking || M.N != N) { News O; O.What = Do::Off; O.N = M.N; Say(O, F.Id); return; } if (int(Yes.size()) >= MostPlayers - 1 || std::any_of(Yes.begin(), Yes.end(), [&F](const Guest& Y) { return Y.Id == F.Id; })) return;
			Yes.push_back({F.Id, F.Name, M.Its}); if (std::all_of(Near.begin(), Near.end(), [this](PeerId Id) { return std::any_of(Yes.begin(), Yes.end(), [Id](const Guest& Y) { return Y.Id == Id; }); })) Go(); return;
		case Do::Off: if ((On == Stage::Asked || On == Stage::Joined) && Asker.Id == F.Id && AskN == M.N) { On = Stage::Idle; Word("The race was called off"); } return;
		case Do::Set:
		{
			std::vector<PeerId> Each = M.Who; std::sort(Each.begin(), Each.end()); if (M.I >= int(Road.Map.Points().size()) || !(M.V > 3 && M.V <= RaceRoll + .01) || Each.size() < 2 || std::adjacent_find(Each.begin(), Each.end()) != Each.end()) return;
			const double At = F.bSkew ? M.At - F.Skew : Now + Clamp(M.In, 0, RaceSet); if (std::abs(At - Now - RaceSet) > 3) return; if (Busy()) { if (!Sweep) Sweep = Sweep_{At - RaceHold, M.I, M.Side}; return; }
			const bool bAsked = (On == Stage::Asked || On == Stage::Joined) && Asker.Id == F.Id && AskN == M.N, bJoined = bAsked && On == Stage::Joined; News Mine_N = M; if (!bJoined) std::erase(Mine_N.Who, Room->Me()); if (!Begin(Mine_N, At) && bAsked) { On = Stage::Idle; Word("They started without you"); } return;
		}
		case Do::End: if (Racer* R = Of(F.Id); R && R->State == Ended::No) { if (On == Stage::Run) Marks(*R, M.How, Clamp(M.Time, 0, 36000)); else if (On == Stage::Set && M.How == Ended::Quit) Marks(*R, Ended::Quit, 0); } return;
		case Do::Won: if (M.Wins < 100000 && M.Wins > WinsOf(F.Id)) Room->Wins[F.Id] = M.Wins; return;
		}
	}

	// ---- how it ends for somebody
	void Race::Marks(Racer& R, Ended How, double Time) { R.State = How; R.Time = Time; if (How == Ended::Done && (First == 0 || Time < First)) First = Time; }
	void Race::MineEnds(Ended How, double Time) { if (Racer* R = Me()) Marks(*R, How, Time); News M; M.What = Do::End; M.N = Is.N; M.How = How; M.Time = Time; Say(M); }
	void Race::Quit(const std::string& Why) { if (!Busy()) return; if (const Racer* R = Me(); R && R->State == Ended::No) MineEnds(Ended::Quit, T() - T0); On = Stage::Idle; End.reset(); Dark = 0; if (!Why.empty()) Word(Why); }

	void Race::Put(const Place& P, double V) { Car->Launch(P, V); if (Car->bManual) { int G = 1; while (G < int(Car->S.Gears.size()) && Car->WheelRpm(G) > Car->S.Redline * .55) G++; Car->Gear = G; } bWas = false; if (Placed) Placed(); }
	// A computer that stuttered during the count puts its car where it should be, so that nobody starts behind.
	void Race::Level(double Now) { const Racer* R = Me(); if (!R) return; Course::Mark P{Is.I, double(Is.I)}; const double Should = Is.V * (Now - T0 + RaceHold) - R->Back, At = Road.Along(P, Car->Pos.X, Car->Pos.Z) * Is.Side; if (std::abs(At - Should) > 4 || std::abs(Car->Vel.Length() - Is.V) > 4) Put(Road.Spot(Is.I, Is.Side, Should, R->Lat), Is.V); }

	void Race::Tick()
	{
		if (!Room || !Car) { if (On != Stage::Idle) Stop(); return; } const double Now = T(); if (Sweep && Now >= Sweep->At) { const Place A = Road.Spot(Sweep->I, Sweep->Side, 120, 0); Sweep.reset(); if (Clear) Clear(A.X, A.Z, 330); } // the host's traffic counts, whether they race or not
		Dark = On != Stage::Set ? 0 : Now < T0 - RaceHold ? Clamp((Now - T0 + RaceSet) / .9, 0, 1) : Clamp(1 - (Now - T0 + RaceHold - .25) / .6, 0, 1);
		if (On == Stage::Asking && Now > Until) { if (!Yes.empty()) Go(); else { On = Stage::Idle; Word("Nobody joined the race"); } }
		else if ((On == Stage::Asked || On == Stage::Joined) && Now > Until) { if (On == Stage::Joined) Word("The race was called off"); On = Stage::Idle; }
		else if (On == Stage::Over && Now > Until) { On = Stage::Idle; End.reset(); }
		if (On == Stage::Set)
		{
			if (!bPlaced && Now >= T0 - RaceHold) { bPlaced = true; if (const Racer* R = Me()) Put(Road.Spot(Is.I, Is.Side, Is.V * (Now - T0 + RaceHold) - R->Back, R->Lat), Is.V); }
			if (Now >= T0) { if (std::count_if(All.begin(), All.end(), [](const Racer& R) { return R.State == Ended::No; }) < 2) { On = Stage::Idle; End.reset(); Dark = 0; Word("The others have left"); } else { Level(Now); On = Stage::Run; bWas = false; bFresh = true; for (Racer& R : All) R.At = {Is.I, double(Is.I)}; } }
		}
		if (On == Stage::Run) Running(Now);
	}
	void Race::Running(double Now)
	{
		const double Time = Now - T0, V = Car->Vel.Length(); if (bFresh) { bFresh = false; for (Racer& R : All) R.S = -Is.V * RaceHold; } // from here on the road is measured from the start line
		if (bWas && std::hypot(Car->Pos.X - Last.X, Car->Pos.Z - Last.Z) > 150 + V * 1.5) { Quit("You left the race"); return; } Last = Car->Pos; bWas = true; Racer* const Mine_R = Me(); if (!Mine_R) { Stop(); return; }
		for (Racer& R : All)
		{
			const CarPhysics* C = Car; if (&R != Mine_R) { const Friend* F = Room->Find(R.Id); C = F && F->bHere ? F->Car.get() : nullptr; if (R.State == Ended::No && (!C || F->Pull.Quiet > 6)) Marks(R, Ended::Quit, Time); } if (C && R.State == Ended::No) { R.Was = R.S; R.S += Road.Along(R.At, C->Pos.X, C->Pos.Z) * Is.Side; }
		}
		if (Racer& R = *Mine_R; R.State == Ended::No)
		{
			double Best = -1e18; for (const Racer& O : All) if (O.State != Ended::Quit && O.State != Ended::Out) Best = std::max(Best, O.S);
			if (R.S >= Metres) { const double D = R.S - R.Was; MineEnds(Ended::Done, Time - (D > .01 && bThen ? Clamp((R.S - Metres) / D, 0, 1) * (Time - Then) : 0)); } else if (Is.Kind.bAway && Time > 6 && Best - R.S > RaceLead) MineEnds(Ended::Out, Time);
		}
		Then = Time; bThen = true; const auto Open = std::count_if(All.begin(), All.end(), [](const Racer& R) { return R.State == Ended::No; }); const bool bDone = std::any_of(All.begin(), All.end(), [](const Racer& R) { return R.State == Ended::Done; }); if (!Open || (Open == 1 && !bDone) || (bDone && Time > First + RaceWait)) Finished(Now);
	}
	void Race::Finished(double Now) { On = Stage::Over; Until = Now + RaceShow; if (const Racer* W = Order().front(); Mine_(W->Id)) { News M; M.What = Do::Won; M.Wins = ++Room->Wins[Room->Me()]; Say(M); if (Wins) Wins(); } }

	// First whoever has finished, by time; then those on the road, by how far they are; then whoever fell behind, the last one to do so first; then whoever left.
	std::vector<const Race::Racer*> Race::Order() const
	{
		std::vector<const Racer*> L; for (const Racer& R : All) L.push_back(&R); const auto Rank = [](Ended E) { return E == Ended::Done ? 0 : E == Ended::No ? 1 : E == Ended::Out ? 2 : 3; };
		std::sort(L.begin(), L.end(), [&](const Racer* A, const Racer* B) { if (A->State != B->State) return Rank(A->State) < Rank(B->State); if (A->State == Ended::No) { if (A->S != B->S) return A->S > B->S; } else if (A->Time != B->Time) return A->State == Ended::Done ? A->Time < B->Time : A->Time > B->Time; return A->Id < B->Id; }); return L;
	}

	// Keeps the car in its lane, level with the others, until the start.
	Input Race::Hands()
	{
		Input Out; const Racer* R = Me(); if (!R || !Car) return Out; const double Should = Is.V * (T() - T0 + RaceHold) - R->Back, V = Car->Speed(); Course::Mark P{Is.I, double(Is.I)}; const RoadSpot Q = Road.Map.Road(Car->Pos.X, Car->Pos.Z, Car->Pos.Y); const double At = Q.Index >= 0 && std::isfinite(Q.Lat) ? Road.Along(P, Car->Pos.X, Car->Pos.Z) * Is.Side : Should;
		const Place To = Road.Spot(Is.I, Is.Side, std::max(0., At) + 8 + V * .7, R->Lat); const double X = To.X - Car->Pos.X, Z = To.Z - Car->Pos.Z, Angle = std::atan2(X * -Car->Fwd.Z + Z * Car->Fwd.X, X * Car->Fwd.X + Z * Car->Fwd.Z), Push = (Is.V + Clamp((Should - At) * .8, -4, 4) - V) * .4;
		Out.Steer = Clamp(Angle * (5 - std::min(3., V / 14)), -1, 1); Out.Throttle = Clamp(Push, 0, .9); Out.Brake = Push < -.15 ? Clamp(-Push, 0, .8) : 0; return Out;
	}

	// On the highway racers stay within their three lanes: the shoulder and the openings in the middle are closed to them. After every step of the car.
	// The edge gives way to nobody, but takes speed as a barrier would, so that leaning on it through a bend is no way to win.
	int Race::Keep(double Dt)
	{
		if (On != Stage::Run || !Car) return 0; if (const Racer* R = Me(); !R || R->State != Ended::No) return 0; CarPhysics& C = *Car; const RoadSpot Q = Road.Map.Road(C.Pos.X, C.Pos.Z, C.Pos.Y); if (Q.Index < 0 || !std::isfinite(Q.Lat)) return 0; const auto B = Road.Band(Q.Index); const double Lat = Q.Lat * Is.Side; if (!B || Lat < 0) return 0;
		const double Ax = Q.Dx * Is.Side, Az = Q.Dz * Is.Side, Straight = std::min(1., std::abs(C.Fwd.X * Ax + C.Fwd.Z * Az)), Half = C.S.Width / 2 * Straight + C.S.Length / 2 * std::sqrt(1 - Straight * Straight), Over = Lat + Half - (*B)[1], Under = (*B)[0] - Lat + Half; const int Out = Over > 0 ? 1 : Under > 0 ? -1 : 0; if (!Out) return 0;
		const double Nx = -Az * Out, Nz = Ax * Out, By = std::min(Out > 0 ? Over : Under, 9 * Dt), Into = C.Vel.X * Nx + C.Vel.Z * Nz; C.Pos.X -= Nx * By; C.Pos.Z -= Nz * By; if (Out > 0) Edged = T() + 1.2;
		if (Into > 0) { const double V = C.Vel.X * Ax + C.Vel.Z * Az, Lose = std::copysign(std::min(std::abs(V), Into * .4), V); C.Vel.X -= Nx * Into + Ax * Lose; C.Vel.Z -= Nz * Into + Az * Lose; const double Turn = HalfTurn(std::atan2(-Ax, -Az) - std::atan2(-C.Fwd.X, -C.Fwd.Z)); if (std::abs(Turn) < 1) C.Ang.Y += Turn * 6 * Dt; } return Out;
	}

	// ---- what to show
	RaceWords Race::Says(const std::string& Button, bool bMiles) const
	{
		RaceWords W; const double Now = T(); const std::string Secs = std::to_string(std::max(0, int(std::ceil(Until - Now)))); if (On == Stage::Idle || !Room) return W;
		if (On == Stage::Asking) { W.Head = "Who wants to race?"; W.Line = RaceName(Plan); for (const Guest& Y : Yes) W.Rows.push_back({0, Y.Name, CardLine(Y.Its), "", false}); W.Hint = Yes.empty() ? Button + " to call it off (" + Secs + ")" : Button + " to start now, or in " + Secs + " s"; return W; }
		if (On == Stage::Asked || On == Stage::Joined) { W.Head = Asker.Name + " wants to race"; W.Line = RaceName(AskKind); W.Rows = {{0, Asker.Name, CardLine(Asker.Its), "", false}, {0, "You", CardLine(MyCard()), "", true}}; W.Hint = On == Stage::Joined ? "You are in. Waiting for the others" : Button + " to join (" + Secs + ")"; return W; }
		if (On == Stage::Set) { const double Left = T0 - Now; W.bBig = bPlaced && Left <= 3; W.Head = W.bBig ? std::to_string(std::max(1, int(std::ceil(Left)))) : "Get ready"; W.Line = RaceName(Is.Kind); return W; }
		const auto L = Order(); const Racer* const R = Mine(); if (!R || L.empty()) return W; const size_t Place_ = size_t(std::find(L.begin(), L.end(), R) - L.begin()) + 1; const std::string Of_ = std::to_string(L.size());
		const auto Result = [&](const Racer* O) -> std::string { if (O->State == Ended::Done) { if (O == L[0]) return RaceTime(O->Time); char B[32]; std::snprintf(B, sizeof B, "+%.1f s", O->Time - L[0]->Time); return B; } if (O->State == Ended::Out) return "Left behind"; if (O->State == Ended::Quit) return "Left"; if (On == Stage::Over) return O == L[0] ? "Won" : "Did not finish"; return RaceFar(std::max(0., Metres - O->S), bMiles) + " to go"; };
		const auto Rows = [&](const auto& Text) { for (size_t K = 0; K < L.size(); K++) { const int Won = WinsOf(L[K]->Id); W.Rows.push_back({int(K) + 1, L[K]->Name, Text(L[K]), On == Stage::Over && Won ? std::to_string(Won) + (Won == 1 ? " win" : " wins") : "", L[K] == R}); } };
		if (On == Stage::Over) { W.bOver = true; W.Head = Place_ == 1 ? "You won" : L[0]->Name + " won"; W.Line = std::string("You were ") + RaceOrdinal(Place_) + " of " + Of_; Rows(Result); W.Hint = Button + " for a rematch (" + Secs + ")"; return W; }
		if (R->State != Ended::No) { W.bOver = true; W.Head = R->State == Ended::Out ? "Left behind" : std::string("You finished ") + RaceOrdinal(Place_); W.Line = "Waiting for the others"; Rows(Result); return W; }
		W.bBig = Now - T0 < 1.2; W.Head = W.bBig ? "Go" : std::string(RaceOrdinal(Place_)) + " of " + Of_; const Racer* const Him = !Is.Kind.bAway ? nullptr : L[0] == R ? L.size() > 1 ? L[1] : nullptr : L[0];
		if (Him) { const double D = Him->S - R->S; W.Line = RaceFar(std::abs(D), bMiles) + (D > 0 ? " behind, 1,000 ft wins" : " ahead, 1,000 ft wins"); W.Bar = Clamp(std::abs(D) / RaceLead, 0, 1); } else { W.Line = RaceFar(Metres - R->S, bMiles) + " to go"; W.Bar = Clamp(R->S / Metres, 0, 1); }
		Rows([&](const Racer* O) -> std::string { const double D = O->S - R->S; return O == R ? "" : O->State != Ended::No ? Result(O) : RaceFar(std::abs(D), bMiles) + (D > 0 ? " ahead" : " behind"); }); W.Hint = Now < Sure ? Button + " again to leave the race" : Now < Edged ? "Stay in the three lanes" : ""; return W;
	}

	RaceGate RaceGate::Of(const RideMap& Map, const Place& At)
	{
		RaceGate G; const RoadSpot On = Map.Road(At.X, At.Z); if (On.Index < 0) return G; const RoadPoint& P = Map.Points()[size_t(On.Index)]; const Vec Fwd{-std::sin(At.Yaw), 0, -std::cos(At.Yaw)}, Right{std::cos(At.Yaw), 0, -std::sin(At.Yaw)}; const bool bTwo = Course(Map).Two(On.Index); const double Mid = On.Lat * (Right.X * -On.Dz + Right.Z * On.Dx > 0 ? 1 : -1), From = bTwo ? -double(P.Half) : 1.2, To = P.Half; // Mid: how far right of the middle of the road the line's own point is
		const auto Put = [&](double A, double B, double Up) { const double X = At.X + Right.X * (A - Mid) + Fwd.X * B, Z = At.Z + Right.Z * (A - Mid) + Fwd.Z * B; const RoadSpot Q = Map.Road(X, Z); return Vec{X, Q.Height + Q.Lat * Q.Bank + Up, Z}; };
		const int N = std::max(2, int(std::round((To - From) / 1.2))); const double Size = (To - From) / N; for (int I = 0; I < N; I++) for (int J = 0; J < 2; J++) { const Vec L = Put(From + I * Size, (J + .5) * Size, .03), R = Put(From + (I + 1) * Size, (J + .5) * Size, .03), Along = R - L; const double Long = Along.Length(); const Vec E = Along * (1 / Long); G.Tiles.push_back({(L + R) * .5, E, Vec{E.Y * -Right.X, 1, E.Y * -Right.Z}, Size, (I + J) % 2 == 0}); }
		if (P.Kind == RoadKind::Tunnel) return G; const double A = From - (bTwo ? 1.2 : 0), B = To + 1.2; const Vec L = Put(A, Size, 0), R = Put(B, Size, 0); const double Top = std::max(L.Y, R.Y) + 6.6, Wide = B - A; const int M = std::max(4, int(std::round(Wide / .6))); const double S = Wide / M; G.Posts = {{L, Vec{L.X, Top + .15, L.Z}}, {R, Vec{R.X, Top + .15, R.Z}}};
		for (int I = 0; I < M; I++) for (int J = 0; J < 2; J++) { const double T = (I + .5) / M; G.Tiles.push_back({Vec{L.X + (R.X - L.X) * T, Top - (J + .5) * S, L.Z + (R.Z - L.Z) * T}, Right, Fwd * -1., S, (I + J) % 2 == 0}); } return G;
	}
}
