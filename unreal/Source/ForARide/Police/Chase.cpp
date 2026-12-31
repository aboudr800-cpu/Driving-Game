#include "Chase.h"
#include "Sight.h"
#include "Touch.h"

namespace Ride
{
	namespace
	{
		constexpr double HandTime = 1. / 60, Decide = .1, Around = 90; // seconds between moves of the wheel, and between decisions; metres from which a police car takes up its place around the player
		int Whole(double X) { return int(std::floor(X + .5)); }
		double Dist(const Vec& A, const Vec& B) { return std::hypot(A.X - B.X, A.Z - B.Z); }
		double Flat(const Vec& V) { return V.Length(); }

		// What the chase needs of the traffic and the traffic keeps to itself. Traffic.h lets those that are built on it use these, so nothing there has to change.
		struct Inside : Traffic
		{
			using TrafficBody = Body; using TrafficTouch = Touch;
			static std::vector<Body> BodiesOf(const Traffic& T, const Ride::Driver& C) { return (T.*(&Inside::Bodies))(C); }
			static void Push(Traffic& T, CarPhysics& Car, Ride::Driver& C, const Overlapping& H) { const double Was = T.*(&Inside::Hit); (T.*(&Inside::Bump))(Car, C, {H.Depth, H.Nx, H.Nz, H.X, H.Z}); T.*(&Inside::Hit) = Was; } // how hard a player was hit stays as it is
			static double AlongOf(const Traffic& T, const RoadSpot& Q) { return (T.*(&Inside::Along))(Q); }
			static double FarOf(const Traffic& T, double A, double B) { return (T.*(&Inside::Between))(A, B); }
			static double MidOf(const Traffic& T, double S, int Lane) { return (T.*(&Inside::Mid))(S, Lane); }
			static int LanesOf(const Traffic& T, double S) { return (T.*(&Inside::Lanes))(S); }
			// The closest one on the same side ahead of (Dir 1) or behind a stretch of lane: metres and speed. As Traffic::Next, but from the list itself, as someone may just have been taken off the road.
			static std::optional<std::pair<double, double>> NextTo(const Traffic& T, const Ride::Driver& C, double L, int Dir)
			{
				double Best = 1e9, V = 0; bool bAny = false; const auto Try = [&](const Ride::Seen& O)
				{
					if (&O == &C) return;
					const double D = FarOf(T, O.S, C.S) * C.Side * Dir; if (D <= -1 || D > 180) return;
					if (std::abs(O.Lat - L) > (O.Width + C.Width) / 2 + .25 && !(O.Move < 1 && std::abs(MidOf(T, O.S, O.Lane) - L) < 1.6)) return;
					const double G = D - (O.Length + C.Length) / 2; if (G < Best) { Best = G; V = O.V; bAny = true; }
				};
				for (const auto& O : T.List) if ((O->Side > 0) == (C.Side > 0)) Try(*O);
				for (const Ride::Seen& O : T.*(&Inside::Seats)) if ((O.Side > 0) == (C.Side > 0) && std::abs(O.At) < Rail) Try(O);
				for (const Ride::Seen& O : T.*(&Inside::Crossers)) if ((O.Side > 0) == (C.Side > 0)) Try(O);
				if (!bAny) return std::nullopt;
				return std::pair{Best, V};
			}
		};
	}

	Chase::Chase(const RideMap& W, Traffic& Others, const std::string& Id, std::function<double()> Random) : Level(&LevelOf(Id)), Roads(W), World(W), Cars(Others), Rnd(std::move(Random))
	{
		if (!Rnd) { auto A = std::make_shared<uint32_t>(20261229u); Rnd = [A] { *A += 0x6D2B79F5u; uint32_t T = *A; T = (T ^ (T >> 15)) * (1 | T); T = (T + (T ^ (T >> 7)) * (61 | T)) ^ T; return double(T ^ (T >> 14)) / 4294967296.; }; }
		People.reserve(320); Units.reserve(size_t(MostUnits + 1)); Moved.reserve(64); for (Wanted& S : Seats) { S.Past.reserve(64); S.Trail.reserve(512); S.Ideas.reserve(64); }
	}
	void Chase::SetLevel(const std::string& Id) { Level = &LevelOf(Id); for (auto& U : Units) U->Driver.Level = Level; }

	// ---- who plays
	bool Chase::Join(int Id, CarPhysics& Car)
	{
		if (Wanted* W = Find(Id)) { W->Car = &Car; return true; }
		for (Wanted& W : Seats) if (W.Id < 0) { const auto Fresh = [](auto& List) { List.clear(); }; Fresh(W.Past); Fresh(W.Trail); Fresh(W.Ideas); W.Id = Id; W.Car = &Car; W.State = Hunt::Off; W.Know = {}; W.Since = Time; W.Hold = W.Unseen = W.Next = W.Again = W.Mood = W.Hit = W.Spun = 0; W.Calls = W.Came = 0; W.bProvoked = false; W.Pushed = W.Moved = {}; return true; }
		return false;
	}
	void Chase::Leave(int Id)
	{
		Wanted* W = Find(Id); if (!W) return;
		const int Seat = SeatOf(*W); const CarPhysics* Car = W->Car; W->Id = -1; W->Car = nullptr; W->State = Hunt::Off; for (Person& P : People) if (P.Who == Car) P.Who = nullptr;
		for (auto& U : Units) { U->NearTo[size_t(Seat)] = 1e9; U->SeesOf[size_t(Seat)] = false; if (U->Driver.Aim.Skip == Car) U->Driver.Aim.Skip = nullptr; if (U->Of == Seat) { Give(*U, -1); U->bSiren = false; Cruise(*U, Roads.Big(U->Driver.Here.Strip) ? 28 : 18); } } // they drive on, until somebody else needs them or nobody looks
		if (std::none_of(Seats.begin(), Seats.end(), [](const Wanted& O) { return O.Id >= 0; })) Units.clear();
	}
	Wanted* Chase::Find(int Id) { if (Id < 0) return nullptr; for (Wanted& W : Seats) if (W.Id == Id) return &W; return nullptr; }
	bool Chase::Active() const { for (const Wanted& W : Seats) if (W.Active()) return true; return false; }
	bool Chase::Active(int Id) const { for (const Wanted& W : Seats) if (W.Id >= 0 && W.Id == Id) return W.Active(); return false; }
	int Chase::Wants() const { int N = 0; for (const Wanted& W : Seats) N += W.Active(); return N; }
	int Chase::Mine(const Wanted& W, Few& Out, bool bFit) const { int N = 0; const int Seat = SeatOf(W); for (const auto& U : Units) if (U->Of == Seat && !(bFit && U->bOut) && N < int(Out.size())) Out[size_t(N++)] = U.get(); return N; }

	// ---- cars that join and leave
	PoliceUnit& Chase::Add(Wanted& W, const SpotAt& At)
	{
		const auto& Fleet = Level->Fleet; const PoliceKind Kind = Fleet[size_t(W.Active() ? W.Came : 0) % Fleet.size()]; auto Fresh = std::make_unique<PoliceUnit>(++Made, Kind, Dispatch(PoliceCarOf(Kind), W.Car->S, W.Car->Set, *Level), Roads, *Level, Rnd); PoliceUnit& U = *Fresh; W.Came++;
		const RoadPoint& P = World.Points()[size_t(At.I)]; const Place Where{double(P.X) - double(P.Dz) * At.Lat, double(P.Z) + double(P.Dx) * At.Lat, std::atan2(-double(P.Dx) * At.Way, -double(P.Dz) * At.Way)}; const auto Put = [&](double V) { U.Car.Launch(Where, V); U.Car.Step({}); }; Put(At.V); U.Car.Hit = 0;
		U.Of = SeatOf(W); U.Seen = U.Took = Time; U.bSiren = W.Active(); U.NearTo.fill(1e9); Goal& G = U.Driver.Aim; G.Choose = [this](const Junction& M, const Junction::End& E, int, int Way) { if (Roads.bMixed) { const Junction::End& T = &E == &M.A ? M.B : M.A; const int Side = Roads.SideOf(T.Strip), Out = T.Out ? T.Out : Side ? Side : Rnd() < .5 ? 1 : -1; if ((Side && Out != Side) || (M.bSlip && Roads.SideOf(E.Strip) != Way) || Roads.Strips[size_t(T.Strip)].bQuiet) return 0; return Rnd() < (M.bBoth ? .05 : .3) ? Out : 0; } return Rnd() < .3 ? &E == &M.A ? M.B.Out : Rnd() < .5 ? 1 : -1 : 0; };
		// No faster than the road allows right there.
		G.Cap = At.V; G.Way = At.Way; U.Driver.Plan({}); const double Most = U.Driver.V[size_t(std::max(0, U.Driver.On.I))] * .92; if (Most > 4 && Most < At.V) Put(Most);
		Units.push_back(std::move(Fresh)); Cars.Leave(U.Car.Pos.X, U.Car.Pos.Z, 9); return U;
	}
	void Chase::Remove(const PoliceUnit* U) { for (Person& P : People) if (P.Who == &U->Car) P.Who = nullptr; std::erase_if(Units, [&](const auto& O) { return O.get() == U; }); }
	void Chase::Drop(const Wanted& W) { Few List; const int N = Mine(W, List, false); for (int I = 0; I < N; I++) Remove(List[size_t(I)]); }
	void Chase::Clear() { Units.clear(); People.clear(); for (Wanted& W : Seats) { W.Ideas.clear(); W.Trail.clear(); W.Know = {}; W.State = Hunt::Off; W.Mood = W.Hold = 0; W.bProvoked = false; } }

	// A free place on the road some way from the player: metres along the road ahead (or behind, below 0), out of sight if there is one.
	std::optional<Chase::SpotAt> Chase::SpotFor(const Wanted& W, double From, double To, bool bHidden)
	{
		const CarPhysics& P = *W.Car; Stop A; Roads.Spot(P.Pos.X, P.Pos.Z, A, P.Pos.Y); if (A.I < 0) return std::nullopt;
		const int Way = Roads.Heading(A, P.Vel.X + P.Fwd.X, P.Vel.Z + P.Fwd.Z); const Ribbon& S = Roads.Strips[size_t(A.Strip)]; std::optional<SpotAt> Any; if (S.bQuiet) return Any;
		for (int K = 0; K < 24; K++)
		{
			const double M = From + (To - From) * K / 23, Lane = 3.2 + 3.6 * std::floor(Rnd() * 3); const int I = World.StepAlong(A.I, Whole(M / Roads.GapOf(A.Strip)) * Way), Legal = S.Side ? S.Side : Way; const RoadPoint& Q = World.Points()[size_t(I)]; const double Lat = Roads.Lane(A.Strip, I, Legal, Lane) * Legal; const Vec At{double(Q.X) - double(Q.Dz) * Lat, double(Q.Y) + 1, double(Q.Z) + double(Q.Dx) * Lat};
			if (Dist(At, P.Pos) < std::min(120., std::abs(M) * .5) || (!S.bLoop && (I <= S.From + 8 || I >= S.From + S.N - 9))) continue;
			if (std::any_of(Cars.List.begin(), Cars.List.end(), [&](const auto& C) { return std::hypot(C->X - At.X, C->Z - At.Z) < 5 + C->Length; }) || std::any_of(Units.begin(), Units.end(), [&](const auto& U) { return Dist(U->Car.Pos, At) < 25; })) continue;
			if (std::any_of(Seats.begin(), Seats.end(), [&](const Wanted& O) { return O.Id >= 0 && &O != &W && (Dist(O.Car->Pos, At) < 60 || (bHidden && Dist(O.Car->Pos, At) < 400 && ClearLine(World, O.Car->Pos + Vec{0, 1.2, 0}, At))); })) continue; // nor in front of another player's nose
			const SpotAt Here{I, Legal, Lat, 24}; if (!Any) Any = Here; if (!bHidden || !ClearLine(World, P.Pos + Vec{0, 1.2, 0}, At)) return Here;
		}
		return Any;
	}
	// Whether a police car may vanish as far as this player is concerned, and as far as all are. The one it was after asks for more than those who only happen to be there.
	bool Chase::Away(const PoliceUnit& U, const Wanted& W) const { const double D = U.NearTo[size_t(SeatOf(W))]; return (D > 260 && !ClearLine(World, W.Car->Pos + Vec{0, 1.2, 0}, U.Car.Pos + Vec{0, .5, 0})) || D > 600; }
	bool Chase::Gone(const PoliceUnit& U) const { for (const Wanted& W : Seats) if (W.Id >= 0 && !Away(U, W)) return false; return true; }

	// ---- how it begins and ends
	void Chase::Begin(int Id) { if (Wanted* W = Find(Id)) Start(*W); }
	void Chase::Start(Wanted& W)
	{
		if (W.Active()) return;
		Few List; int N = Mine(W, List, false); const bool bOthers = Active(); bool bNear = W.State == Hunt::Patrol; if (bNear) { bNear = false; for (int I = 0; I < N; I++) bNear = bNear || List[size_t(I)]->Near < 260; }
		if (!bNear && bOthers) // others are being chased: one of theirs that is right here takes over, if they keep one
		{
			PoliceUnit* Best = nullptr; for (const auto& U : Units) { if (U->bOut || U->Of == SeatOf(W)) continue; Few Own; const bool bFree = U->Of < 0 || !Seats[size_t(U->Of)].Active() || Mine(Seats[size_t(U->Of)], Own, true) > 1; const double D = Dist(U->Car.Pos, W.Car->Pos); if (bFree && D < 260 && (!Best || D < Dist(Best->Car.Pos, W.Car->Pos))) Best = U.get(); }
			if (Best) { Drop(W); Give(*Best, SeatOf(W)); bNear = true; }
		}
		if (!bNear)
		{
			Drop(W); std::optional<SpotAt> P; if (!bOthers || int(Units.size()) < MostUnits) { P = Level->Ram > 0 ? SpotFor(W, -60, -160, false) : SpotFor(W, -110, -260, false); if (!P) P = SpotFor(W, 160, 420); } if (!P && !bOthers) return; // with others about, a car comes over or is called later
			if (P) { const CarPhysics& C = *W.Car; Stop A; Roads.Spot(C.Pos.X, C.Pos.Z, A, C.Pos.Y); if (P->Way == Roads.Heading(A, C.Vel.X + C.Fwd.X, C.Vel.Z + C.Fwd.Z)) P->V = Clamp(Flat(C.Vel), 15, Level->Arrive); Add(W, *P); }
		}
		W.Came = 1; Enter(W, Hunt::Seen); W.Calls = Level->Calls - 1; W.Next = Level->First; W.Unseen = 0; W.Hold = 0; W.Mood = 0; W.bProvoked = false; W.Trail.clear(); Look(W, true);
	}
	void Chase::Patrol() { Wanted* First = nullptr; const bool bBusy = Active(); for (Wanted& W : Seats) if (W.Id >= 0 && !W.Active()) { if (!First && !bBusy) First = &W; else { if (!bBusy) Drop(W); Enter(W, Hunt::Patrol); } } if (First) Watch(*First); }
	// A patrol car near this player. It keeps an eye on everyone.
	void Chase::Watch(Wanted& W) 
	{
		Drop(W); auto P = SpotFor(W, 380, 1000); if (!P) P = SpotFor(W, -300, -900);
		if (P) Add(W, *P);
		W.Mood = 0; Enter(W, Hunt::Patrol);
	}
	void Chase::Enter(Wanted& W, Hunt State)
	{
		if (W.State == State) return;
		W.State = State; W.Since = Time; const int Seat = SeatOf(W); for (auto& U : Units) if (U->Of == Seat) U->bSiren = W.Active() && !U->bOut;
		if (Tell && State != Hunt::Off) Tell(State == Hunt::Patrol ? News::Patrol : State == Hunt::Seen ? News::Seen : State == Hunt::Search ? News::Search : State == Hunt::Lost ? News::Lost : News::Caught, W.Id);
	}
	void Chase::End(Wanted& W, Hunt State) { Enter(W, State); W.Ideas.clear(); }

	// ---- every step
	void Chase::Step(double Dt)
	{
		for (Wanted& W : Seats) { W.Hit = W.Spun = 0; W.Pushed = W.Moved = {}; }
		if (Units.empty() && std::all_of(Seats.begin(), Seats.end(), [](const Wanted& W) { return W.Id < 0 || W.State == Hunt::Off; })) return;
		Time += Dt;
		if ((Hand -= Dt) <= 0)
		{
			Hand += HandTime; if (Hand < 0) Hand = 0;
			if ((Wait -= HandTime) <= 0) { Wait += Decide; Think(); }
			Crowd(); for (auto& U : Units) U->Driver.Drive(HandTime, People);
		}
		for (auto& U : Units) { if (Dt > 0) U->Car.Step(U->Driver.State, Dt); U->Touched = std::max(0., U->Touched - Dt); Crashed(*U, true); Bumps(*U); }
		for (size_t I = 0; I < Units.size(); I++)
		{
			PoliceUnit& U = *Units[I]; for (Wanted& W : Seats)
			{
				if (W.Id < 0) continue;
				CarPhysics& C = *W.Car; const Vec P = C.Pos, V = C.Vel; const double S = C.Ang.Y, H = Collide(C, U.Car); W.Moved += C.Pos - P; if (H <= 0) continue;
				W.Pushed += C.Vel - V; W.Spun += C.Ang.Y - S; W.Hit = std::max(W.Hit, H); U.Knock = std::max(U.Knock, H); U.Car.Hit = 0; if (U.Touched <= 0) Log.Touches++;
				U.Touched = 1; if (H > 1 && (W.State == Hunt::Patrol || (bNotice && !W.Active() && U.Of >= 0 && U.Of != SeatOf(W)))) W.bProvoked = true;
			}
			for (size_t J = I + 1; J < Units.size(); J++) { Collide(U.Car, Units[J]->Car); U.Car.Hit = Units[J]->Car.Hit = 0; }
		}
	}
	// A police car against the other cars on the road.
	void Chase::Bumps(PoliceUnit& U)
	{
		CarPhysics& Car = U.Car; Shape Me; for (const auto& C : Cars.List)
		{
			const double R = (C->Length + Car.S.Length) / 2 + 1, Dx = C->X - Car.Pos.X, Dz = C->Z - Car.Pos.Z; if (Dx * Dx + Dz * Dz > R * R || std::abs(Car.Pos.Y - C->Y) > Traffic::All()[size_t(C->Kind)].Height + .6) continue;
			if (!Me.N) Me.Put(Car);
			for (const auto& B : Inside::BodiesOf(Cars, *C)) { Shape It; It.Put(B.Hull, B.X, B.Z, B.Yaw, B.Hw, B.Hl); if (const Overlapping H = Overlap(Me, It); H.bHit) { Inside::Push(Cars, Car, *C, H); Me.Move(Car.Pos.X - Me.X, Car.Pos.Z - Me.Z); } }
		}
		Crashed(U, false);
	}
	void Chase::Crashed(PoliceUnit& U, bool bWall)
	{
		const double H = U.Car.Hit; U.Car.Hit = 0; if (!(H > 0)) return;
		U.Knock = std::max(U.Knock, H); Log.Worst = std::max(Log.Worst, H); if (H > 2 && !(U.Hurt > Time)) { Log.Hits++; U.Hurt = Time + 1; if (OnCrash) OnCrash(U, bWall, H); }
		Wanted* W = U.Of >= 0 ? &Seats[size_t(U.Of)] : nullptr; if (H > Level->Wreck && W && W->Active() && !U.bOut) { U.bOut = true; U.Job = PoliceJob::Out; U.bSiren = false; Log.Wrecks++; W->Next = std::min(W->Next, 4.); if (Tell) Tell(News::Wreck, W->Id); }
	}

	void Chase::Crowd()
	{
		People.clear(); for (const auto& C : Cars.List)
		{
			const double Fx = -std::sin(C->Yaw), Fz = -std::cos(C->Yaw); const auto& M = C->Off; People.push_back({C->X, C->Y, C->Z, M ? M->Vx : Fx * C->V, M ? M->Vz : Fz * C->V, Fx, Fz, C->Length, C->Width, nullptr, false, C->Move < .1 && !M ? int(Sign(C->Signal)) : 0});
		}
		const auto Put = [&](const CarPhysics& C, bool bSoft) { People.push_back({C.Pos.X, C.Pos.Y, C.Pos.Z, C.Vel.X, C.Vel.Z, C.Fwd.X, C.Fwd.Z, C.S.Length, C.S.Width, &C, bSoft, 0}); };
		for (const auto& U : Units) Put(U->Car, false);
		for (const Wanted& W : Seats) if (W.Id >= 0) Put(*W.Car, W.Active());
	}

	// What the police know: where the player was a moment ago, carried on to now. What changed since is missed until it is seen.
	bool Chase::Look(Wanted& W, bool bSure)
	{
		const CarPhysics& P = *W.Car; const size_t Seat = size_t(SeatOf(W)); auto& Past = W.Past; Past.push_back({Time, P.Pos, P.Vel, P.Fwd}); { size_t Old = 0; while (Past.size() - Old > 1 && Past[Old + 1].T <= Time - Level->React) Old++; Past.erase(Past.begin(), Past.begin() + std::ptrdiff_t(Old)); }
		bool bAny = bSure; for (auto& U : Units)
		{
			const bool bOwn = U->Of == int(Seat); const double D = U->NearTo[Seat] = Dist(P.Pos, U->Car.Pos); const bool bSees = U->SeesOf[Seat] = !U->bOut && Sees(World, U->Car, *Level, P.Pos, Reach);
			if (bOwn) { U->Near = D; U->bSees = bSees; } if (bSees && bOwn) U->Seen = Time;
			if (bSees) bAny = true;
		}
		if (bAny && (W.Active() || bSure))
		{
			const Moment& M = Past.front(); const double Late = std::min(Time - M.T, Level->React + .05); Knowledge& K = W.Know; K.bAny = true; K.T = Time; K.Vx = M.Vel.X; K.Vz = M.Vel.Z; K.V = std::hypot(K.Vx, K.Vz); K.Fx = M.Fwd.X; K.Fz = M.Fwd.Z; K.X = M.Pos.X + K.Vx * Late; K.Y = M.Pos.Y; K.Z = M.Pos.Z + K.Vz * Late;
			Roads.Spot(K.X, K.Z, K.Spot); if (K.Spot.I >= 0) K.Way = Roads.Heading(K.Spot, K.V > 2 ? K.Vx : K.Fx, K.V > 2 ? K.Vz : K.Fz);
			auto& T = W.Trail; const double Gone_ = T.empty() ? 1e9 : std::hypot(T.back().X - K.X, T.back().Z - K.Z); if (Gone_ > 3.5) { if (Gone_ > 120) T.clear(); T.push_back({K.X, K.Z}); if (T.size() > 500) T.erase(T.begin(), T.begin() + 100); }
		}
		return bAny;
	}

	// ---- decisions, ten times a second
	void Chase::Think()
	{
		Share(); for (Wanted& W : Seats) if (W.Id >= 0) Think(W);
		for (size_t I = Units.size(); I-- > 0;) if (Units[I]->Of < 0) { PoliceUnit& U = *Units[I]; if (U.bOut) U.Driver.Aim.Cap = 0; else Cruise(U, Roads.Big(U.Driver.Here.Strip) ? 28 : 18); if (Gone(U)) Remove(&U); } // whose player has left
	}
	void Chase::Think(Wanted& W)
	{
		const bool bAny = Look(W, false); if (W.State == Hunt::Off && !(bNotice && Active())) return; // nobody looks for them
		Few Own; int N = Mine(W, Own, false); const CarPhysics& P = *W.Car; const double V = Flat(P.Vel);
		if (!W.Active()) { if (W.State != Hunt::Lost && W.State != Hunt::Caught) OnPatrol(W); else { After(W); if (Time - W.Since > 10 && Wants() && bNotice) OnPatrol(W); } return; }
		W.Unseen = bAny ? 0 : W.Unseen + Decide; if (bAny && W.State == Hunt::Search) Enter(W, Hunt::Seen); else if (!bAny && W.State == Hunt::Seen && W.Unseen > .8 + Level->Guess * .5) { Enter(W, Hunt::Search); Imagine(W); }
		// Held: hardly moving, with a police car right there.
		const size_t Seat = size_t(SeatOf(W)); bool bClose = false; for (const auto& U : Units) bClose = bClose || (!U->bOut && ((U->NearTo[Seat] < 13 && Flat(U->Car.Vel) < 9) || (V < .6 && U->NearTo[Seat] < 25 && Flat(U->Car.Vel) < .6))); // the second: other cars wait between them on a narrow road, and the officer walks over
		W.Hold = V < 2.6 && bClose ? W.Hold + Decide : std::max(0., W.Hold - Decide * (V > 6 ? 4 : .7)); if (W.Hold >= Level->Hold) { End(W, Hunt::Caught); return; }
		if (W.Unseen > Level->GiveUp) { End(W, Hunt::Lost); return; }
		// Calling for more, and letting go of those who are out of it.
		W.Next -= Decide; int Left = N; for (int I = 0; I < N; I++)
		{
			PoliceUnit& U = *Own[size_t(I)]; U.Far = U.Near > (U.bOut ? 160 : Level->Sight * 1.15) && !U.bSees ? U.Far + Decide : 0; if (!(U.Far > (U.bOut ? 2 : 8) && (U.bOut || Left > 1 || W.Calls > 0))) continue;
			if (!std::all_of(Seats.begin(), Seats.end(), [&](const Wanted& O) { return O.Id < 0 || &O == &W || Away(U, O); })) continue; // another player is looking at it
			const bool bWreck = U.bOut; Remove(&U); Left--; if (!bWreck) W.Next = std::min(W.Next, 6.);
		}
		Few Fit; const int F = Mine(W, Fit, true); const int Many = Wants(); if (!F && !W.Calls && Many < 2) { End(W, Hunt::Lost); return; }
		// The level's cars are for all together, but there is one for every wanted player, and whoever has the fewest comes first.
		int All = 0; for (const auto& U : Units) All += !U->bOut && U->Of >= 0 && Seats[size_t(U->Of)].Active(); bool bMyTurn = Many < 2 ? F < Level->Cars && int(Units.size()) < FewUnits : All < std::max(Level->Cars, Many) && int(Units.size()) < MostUnits;
		if (Many > 1) for (const Wanted& O : Seats) if (&O != &W && O.State == Hunt::Seen && O.Calls > 0) { Few Theirs; if (Mine(O, Theirs, true) < F) bMyTurn = false; }
		if (W.Calls > 0 && bMyTurn && W.Next <= 0 && (W.State == Hunt::Seen || (!F && W.Unseen < 12))) // the last one crashed: the next knows where that was
		{
			bool bFront = Level->bAhead; for (int I = 0; I < F; I++) if (Fit[size_t(I)]->Job == PoliceJob::Front) bFront = false;
			std::optional<SpotAt> S; if (bFront) S = SpotFor(W, 330, 800); if (!S) S = Level->Ram > 0 ? SpotFor(W, -130, -400) : SpotFor(W, -240, -520);
			W.Next = 2; if (S) { const bool bRam = Level->Ram > 0; if (S->Way == (W.Know.Way ? W.Know.Way : 1)) S->V = bFront ? Roads.Big(W.Know.Spot.Strip) ? bRam ? Clamp(V * .7, 30, 70) : 30 : 17 : Clamp(V * (bRam ? 1.05 : 1), 15, Level->Arrive - 5); PoliceUnit& U = Add(W, *S); U.bSiren = !bFront; W.Calls--; W.Next = Level->Join; if (Tell) Tell(News::Call, W.Id); }
		}
		N = Mine(W, Own, false); if (Roads.Big(W.Know.Spot.Strip)) MakeWay(Own, N);
		if (W.State == Hunt::Search) Seek(W); else { Jobs(W); for (int I = 0; I < F; I++) { PoliceUnit& U = *Fit[size_t(I)]; U.Car.Set.Power = 1 + Level->Lift * Clamp((U.Near - Level->Lag * .375) / (Level->Lag * .625), 0, 1); Pursue(W, U); } }
		for (int I = 0; I < N; I++) if (Own[size_t(I)]->bOut) { Goal& G = Own[size_t(I)]->Driver.Aim; G.bTo = false; G.Trail = nullptr; G.Cap = 0; G.R.reset(); G.Skip = nullptr; G.Back = 0; } // a wreck rolls to a stop
	}

	// Not wanted yet: whether someone in uniform sees them drive far too fast, or was hit by them.
	void Chase::OnPatrol(Wanted& W)
	{
		Stop On; if (Roads.bMixed) Roads.Spot(W.Car->Pos.X, W.Car->Pos.Z, On, W.Car->Pos.Y); const double Limit = On.Strip >= 0 && Roads.Strips[size_t(On.Strip)].bQuiet ? 1e9 : Roads.Big(On.Strip) ? 40 : 29, V = Flat(W.Car->Vel); const size_t Seat = size_t(SeatOf(W)); bool bFast = false, bPatrols = false; PoliceUnit* Car = nullptr;
		for (auto& U : Units)
		{
			const bool bPatrol = U->Of >= 0 && Seats[size_t(U->Of)].State == Hunt::Patrol, bChase = bNotice && U->Of >= 0 && U->Of != int(Seat) && Seats[size_t(U->Of)].Active(); bPatrols = bPatrols || bPatrol;
			if (U->Of == int(Seat) && bPatrol) { Cruise(*U, Roads.Big(U->Driver.Here.Strip) ? 30 : 19); if (!Car) Car = U.get(); }
			if ((bPatrol || bChase) && U->SeesOf[Seat] && U->NearTo[Seat] < 170 && V > Limit) bFast = true;
		}
		W.Mood = bFast ? W.Mood + Decide : std::max(0., W.Mood - Decide * .5);
		if (W.bProvoked || W.Mood > .6 + Level->React)
		{
			W.bProvoked = false; if (!Car && W.State == Hunt::Patrol) for (auto& U : Units) if (U->Of >= 0 && U->Of != int(Seat) && Seats[size_t(U->Of)].State == Hunt::Patrol && U->NearTo[Seat] < 260) { Give(*U, int(Seat)); break; }
			Start(W); return;
		}
		if (W.State != Hunt::Patrol || Active()) return; // while someone is chased nobody goes on patrol
		if (!Car) { if (!bPatrols) Watch(W); return; }
		if (Car->Near > 1500 || (Car->Near > 260 && !Car->bSees && Time - Car->Seen > 45)) // nothing to see here: over to someone else who is close, or a new one
		{
			for (Wanted& O : Seats) if (O.Id >= 0 && &O != &W && O.State == Hunt::Patrol && Car->NearTo[size_t(SeatOf(O))] < 700) { Give(*Car, SeatOf(O)); Car->Seen = Time; return; }
			Watch(W);
		}
	}
	// It is over: they drive on, or stay with the car they caught until it leaves. Once they are out of the way, a new patrol comes along if there is to be one.
	void Chase::After(Wanted& W)
	{
		const double Over = Time - W.Since; Few Own; const int N = Mine(W, Own, false); int Left = N; for (int I = 0; I < N; I++)
		{
			PoliceUnit& U = *Own[size_t(I)]; U.bSiren = W.State == Hunt::Caught && Over < 6 && !U.bOut; if (U.bOut) U.Driver.Aim.Cap = 0; else if (W.State == Hunt::Lost || Over > 12) Cruise(U, Roads.Big(U.Driver.Here.Strip) ? 28 : 18); else Halt(W, U);
			const bool bFar = (Over > 5 && U.Near > 260 && Away(U, W)) || U.Near > 600; if (bFar && Gone(U)) { Remove(&U); Left--; }
		}
		if (bRoam && Over > 25 && (!Left || Over > 70)) { if (Active()) { if (!Left) Enter(W, Hunt::Patrol); } else if (std::any_of(Units.begin(), Units.end(), [&](const auto& U) { return U->Of >= 0 && Seats[size_t(U->Of)].State == Hunt::Patrol; })) { Drop(W); W.Mood = 0; Enter(W, Hunt::Patrol); } else Watch(W); }
	}

	// ---- several players: who goes after whom
	void Chase::Give(PoliceUnit& U, int Seat)
	{
		U.Of = Seat; U.Job = U.bOut ? PoliceJob::Out : PoliceJob::Chase; U.Plan = PoliceUnit::None; U.Press.reset(); U.Slow = U.Ready = U.Left = U.Far = 0; U.Idea = 0; U.Took = Time; U.Seen = Time; Goal& G = U.Driver.Aim; G.bTo = false; G.Trail = nullptr; G.Skip = nullptr; G.R.reset(); G.Back = 0; G.Way = 0;
		if (Seat >= 0) { U.Near = Dist(U.Car.Pos, Seats[size_t(Seat)].Car->Pos); U.NearTo[size_t(Seat)] = U.Near; U.bSees = false; U.bSiren = Seats[size_t(Seat)].Active() && !U.bOut; } else { U.Near = 1e9; U.bSees = false; }
	}
	// The closest wanted player, but the one it has unless another is clearly closer. Nobody is left without a car, and those whose chase is over help the others.
	void Chase::Share()
	{
		int Players = 0; for (const Wanted& W : Seats) Players += W.Id >= 0; if (Players < 2 && std::none_of(Units.begin(), Units.end(), [](const auto& U) { return U->Of < 0; })) return;
		std::array<int, size_t(MostPlayers)> Has{}; const auto Wanting = [&](int S) { return S >= 0 && Seats[size_t(S)].Active(); }; if (!Wants()) return;
		for (const auto& U : Units) if (!U->bOut && U->Of >= 0) Has[size_t(U->Of)]++;
		// To a player who hides it is as far as to where they were seen last.
		const auto Far = [&](const PoliceUnit& U, int S) { const Wanted& W = Seats[size_t(S)]; return W.State == Hunt::Search && W.Know.bAny ? std::hypot(W.Know.X - U.Car.Pos.X, W.Know.Z - U.Car.Pos.Z) : Dist(W.Car->Pos, U.Car.Pos); }; const auto Move = [&](PoliceUnit& U, int S) { if (U.Of >= 0) Has[size_t(U.Of)]--; Give(U, S); Has[size_t(S)]++; };
		// First whoever has none, if none can be called: the closest car of somebody who has two.
		for (int S = 0; S < MostPlayers; S++) if (Wanting(S) && !Has[size_t(S)])
		{
			PoliceUnit* Best = nullptr; double Least = Seats[size_t(S)].Calls > 0 && int(Units.size()) < MostUnits ? 400 : 3000; for (auto& U : Units) if (!U->bOut && (!Wanting(U->Of) || Has[size_t(U->Of)] > 1) && Far(*U, S) < Least) { Least = Far(*U, S); Best = U.get(); }
			if (Best) Move(*Best, S);
		}
		for (auto& U : Units)
		{
			if (U->bOut || Time - U->Took < 4) continue;
			const int Was = U->Of; const bool bBusy = Wanting(Was); if (Was >= 0 && !bBusy && Seats[size_t(Was)].State == Hunt::Caught && Time - Seats[size_t(Was)].Since < 12 && Has[size_t(Was)] < 2) continue; // one stays with whoever was caught
			int Best = -1; double Least = 1e9; for (int S = 0; S < MostPlayers; S++) if (S != Was && Wanting(S) && Far(*U, S) < Least) { Least = Far(*U, S); Best = S; } if (Best < 0) continue;
			if (!bBusy) { int All = 0; for (int S = 0; S < MostPlayers; S++) if (Wanting(S)) All += Has[size_t(S)]; if (Least < 900 && All < std::max(Level->Cars, Wants())) Move(*U, Best); continue; } // the level's cars are for all together
			const double Now = Far(*U, Was); if (Has[size_t(Was)] > 1) { if (Least < Now * .6 - 30) Move(*U, Best); continue; }
			for (auto& O : Units) if (!O->bOut && O->Of == Best && Time - O->Took >= 4 && Now + Far(*O, Best) > 1.6 * (Least + Far(*O, Was)) + 60) { const int To = Best; Move(*O, Was); Move(*U, To); break; } // each is closer to the other's: they swap
		}
	}

	// ---- on the road
	// Traffic in front of a siren moves over, by the drivers' own rule for changing lanes: only into a gap that is there.
	void Chase::MakeWay(const Few& List, int N)
	{
		std::erase_if(Moved, [&](const auto& M) { return M.second <= Time; }); for (int Nr = 0; Nr < N; Nr++)
		{
			const PoliceUnit& U = *List[size_t(Nr)]; const Stop& H = U.Driver.Here; if (U.bOut || !U.bSiren || Flat(U.Car.Vel) < 15 || H.I < 0) continue;
			const int Side = H.Lat < 0 ? -1 : 1; RoadSpot Q; Q.Index = H.I; Q.T = H.T; Q.Lat = H.Lat; const double S = Inside::AlongOf(Cars, Q), Lat = std::abs(H.Lat);
			for (const auto& P : Cars.List)
			{
				Ride::Driver& C = *P; if ((C.Side > 0) != (Side > 0) || C.Off || C.Move < 1 || std::any_of(Moved.begin(), Moved.end(), [&](const auto& M) { return M.first == C.Id; })) continue;
				const double D = Inside::FarOf(Cars, C.S, S) * Side; if (D < 14 || D > 95 || std::abs(C.Lat - Lat) > 1.9) continue;
				for (const int L : {C.Lane + 1, C.Lane - 1})
				{
					if (L < 0 || L >= Inside::LanesOf(Cars, C.S) || (L == 0 && Traffic::All()[size_t(C.Kind)].bSlow)) continue;
					const double Mid = Inside::MidOf(Cars, C.S, L); const auto A = Inside::NextTo(Cars, C, Mid, 1), B = Inside::NextTo(Cars, C, Mid, -1); if ((A && A->first < 5 + C.V * .3) || (B && B->first < 6 + B->second * .3 + std::max(0., B->second - C.V) * 2.4)) continue;
					C.Signal = L < C.Lane ? -1 : 1; C.Lane = L; C.From = C.Lat; C.Move = -.18; C.Wait = 6; Moved.push_back({C.Id, Time + 4}); break;
				}
			}
		}
	}

	void Chase::Cruise(PoliceUnit& U, double Speed) { Goal& G = U.Driver.Aim; G.Back = 0; G.bTo = false; G.Trail = nullptr; G.Cap = Speed; G.R.reset(); G.Skip = nullptr; const int S = U.Driver.Here.Strip; G.Way = Roads.SideOf(S); U.Driver.bCalm = true; }
	void Chase::Halt(Wanted& W, PoliceUnit& U) { Goal& G = U.Driver.Aim; if (U.Near > 14) { Pursue(W, U, false); G.Cap = std::min(G.Cap, std::sqrt(std::max(0., U.Near - 10) * 6)); } else G.Cap = 0; }

	// Who does what. Closest behind stays behind; one goes alongside; one gets in front and slows down.
	void Chase::Jobs(Wanted& W)
	{
		Few List{}; const int N = Mine(W, List, true); const Stop& K = W.Know.Spot; for (int I = 0; I < N; I++) { PoliceUnit& U = *List[size_t(I)]; const Stop& H = U.Driver.Here; U.Along = K.I >= 0 && H.Strip == K.Strip ? Short(K.Strip, H.I + H.T, K.I + K.T) * W.Know.Way : U.Near; } // metres behind the player, below 0 in front
		Few By = List; std::stable_sort(By.begin(), By.begin() + N, [](const PoliceUnit* A, const PoliceUnit* B) { return A->Along < B->Along; }); const PoliceUnit* Front = nullptr;
		if (Level->bBlock)
		{
			for (int I = N; I-- > 0 && !Front;) if (By[size_t(I)]->Along < -4 && By[size_t(I)]->Along > -70) Front = By[size_t(I)]; // the closest of those in front: one that waits far down the road stops nobody yet
			for (int I = 0; I < N && !Front; I++) if (By[size_t(I)]->Job == PoliceJob::Front && By[size_t(I)]->Along < 45 && By[size_t(I)]->Near < 55) Front = By[size_t(I)]; // still on its way past
			for (int I = 0; I < N && !Front; I++) if (By[size_t(I)]->Along < 40 && By[size_t(I)]->Near < 50) Front = By[size_t(I)]; // nobody is: the first one goes past them, even when it is alone
			for (int I = N; I-- > 0 && !Front;) if (By[size_t(I)]->Along < -4) Front = By[size_t(I)];
		}
		const auto Off = [](const PoliceUnit* U) { return std::abs(U->Along - 9) + (U->Job == PoliceJob::Tail ? -6 : 0); }; const PoliceUnit* Tail = nullptr; int Rest = 0; for (int I = 0; I < N; I++) { const PoliceUnit* U = By[size_t(I)]; if (U == Front || !(U->Along > -30)) continue; Rest++; if (!Tail || Off(U) < Off(Tail)) Tail = U; } if (Rest < (W.Know.V < 4 ? 2 : 3)) Tail = nullptr; // one on each side before anyone stays behind, unless they stand and could back out
		std::array<const PoliceUnit*, 2> Sides{}; for (int M = 0; M < 2; M++) { double Least = 1e9; for (int I = 0; I < N; I++) { const PoliceUnit* U = List[size_t(I)]; if (U == Front || U == Tail || U == Sides[0]) continue; const double D = U->Near - (U->Job == PoliceJob::Beside ? 5 : 0); if (D < Least) { Least = D; Sides[size_t(M)] = U; } } }
		for (int I = 0; I < N; I++) { PoliceUnit& U = *List[size_t(I)]; const PoliceJob Job = &U == Front ? PoliceJob::Front : Level->bBeside && (&U == Sides[0] || &U == Sides[1]) ? PoliceJob::Beside : PoliceJob::Tail; if (Job != U.Job) { U.Job = Job; U.Plan = PoliceUnit::None; } }
	}
	double Chase::Short(int Strip, double I, double J) const { const Ribbon& S = Roads.Strips[size_t(Strip)]; double D = J - I; if (S.bLoop) { D = std::fmod(std::fmod(D, S.N) + S.N, S.N); if (D > S.N / 2.) D -= S.N; } return D * Roads.GapOf(Strip); }

	// After the player, and into place around them.
	void Chase::Pursue(Wanted& W, PoliceUnit& U, bool bPlayer)
	{
		const Knowledge& Know = W.Know; const Stop& K = Know.Spot; PoliceDriver& D = U.Driver; Goal& G = D.Aim; const Stop& H = D.Here; D.bCalm = false; U.bSiren = U.bSiren || U.Near < 220; const auto To = [&](bool bGo) { G.bTo = bGo; if (bGo) G.To = K; };
		G.Cap = 1e3; G.R.reset(); G.Pull = 0; G.Skip = nullptr; G.Back = 0; G.Way = 0; G.Trail = nullptr; To(K.bOn); G.ToWay = Know.Way ? Know.Way : 1;
		if (!K.bOn) { Track(W, U); if (!G.Trail) To(K.I >= 0); G.Cap = Clamp(Know.V + 4 + (U.Near - 14) * .35, 2.5, 60); return; }
		if (!Level->bWrongWay && Roads.SideOf(K.Strip) && Roads.SideOf(K.Strip) != Know.Way) { G.bTo = false; G.Way = H.Strip >= 0 ? Roads.SideOf(H.Strip) : 1; G.Cap = 24; return; } // not against the traffic
		if (H.Strip != K.Strip || H.I < 0) { if (U.Near < 26) G.Cap = std::max(8., Know.V + 3); return; }
		// In front of someone who is coming: there is no need to turn round, only to be in the right place when they arrive.
		if (Know.V > 5 && (U.Along < -4 || (U.Along < 25 && U.Near < 40))) { G.bTo = false; G.Way = Know.Way; }
		if (Know.V < 3 && U.Along < -9 && U.Near < 60 && U.Car.Speed() < 2 && std::abs(D.Turned(9)) < .7) { const int Way = D.WayNow(); G.bTo = false; G.Way = Way; G.R = K.Lat * Way; G.Pull = .05; G.Cap = 0; G.Back = -U.Along - 6; return; } // they have stopped behind: back up to them
		if (Know.V < 8 && U.Near < 26 && std::abs(D.Turned(0)) < 1.2) { G.bTo = false; G.Way = D.On.I < 0 ? 0 : D.Ahead.Way[size_t(D.On.I)]; }
		Few Own; const int N = Mine(W, Own, true); const auto Beside = [&](double Near) -> const PoliceUnit* { for (int I = 0; I < N; I++) if (Own[size_t(I)]->Job == PoliceJob::Beside && Own[size_t(I)]->Near < Near) return Own[size_t(I)]; return nullptr; };
		const OnRoute& Me = D.On; const int Way = D.WayNow(); const PoliceUnit* Guard = Beside(12); const double Vt = Know.Vx * Me.Dx + Know.Vz * Me.Dz, Ahead = Short(K.Strip, H.I + H.T, K.I + K.T) * Way, Drift = -Know.Vx * Me.Dz + Know.Vz * Me.Dx, V = Flat(U.Car.Vel);
		const double Keep = U.Car.S.Width / 2 + .35 + Level->Margin * .5, Meet = K.Lat * Way + (U.Job == PoliceJob::Front ? Clamp(Drift * .45, -2.5, 2.5) - (Guard ? Guard->Side : 0) * .7 : U.Job == PoliceJob::Beside ? Clamp(Drift * .25, -1.5, 1.5) : 0), Tr = U.Job == PoliceJob::Front ? Clamp(Meet, Roads.Lo(K.Strip, K.I, Way) + Keep, Roads.Hi(K.Strip, K.I, Way) - Keep) : Meet; // where they will be in a moment; and the one in front leans towards the side nobody guards, as far as there is road: whoever hugs the barrier is not to be let through because of that
		if (Know.V > 5 && Vt > -3 && Ahead < -14 && U.Job != PoliceJob::Front) { G.Cap = Clamp(Know.V * (Ahead < -40 ? .5 : .8), 3, 60); G.R = Tr + (U.Side < 0 ? -3 : 3); G.Pull = .03; return; } // further down the road than it is needed: it lets them come
		if (std::abs(Ahead) > Around && Vt > -3 && U.Job != PoliceJob::Front) return; // from further away it only has to get here
		if (Vt < -5 && Ahead > 0) { G.Cap = Clamp(Ahead * .28 - 2, 7, 60); if (Level->bBlock && Ahead < 70) { G.R = Tr; G.Pull = .05; } return; } // it comes the other way: slow down in its path, ready to turn round
		const double Wide = bPlayer ? (U.Car.S.Width + W.Car->S.Width) / 2 : 1.9;
		if (Know.V < (Level->bBlock ? 8 : 5) && Vt > -3) // it stands: stop around it
		{
			const bool bPin = Level->bBlock && U.Near < 14; const double Long = (U.Car.S.Length + W.Car->S.Length) / 2, Off = U.Job == PoliceJob::Front ? (bPin ? -Long - .3 : -7) : U.Job == PoliceJob::Beside ? 0 : bPin ? Long + .7 : 7.5; // the one behind stops short of them: touching would push them on
			if (bPin && U.Job == PoliceJob::Front && Ahead < -3.8 && Ahead > -9 && std::abs(Me.R - Tr) < 1.9) { U.Press = std::max(0., std::min(Know.V, U.Press.value_or(Know.V)) - Decide * 3); G.R = Tr; G.Pull = .3; G.Cap = *U.Press; return; }
			if ((U.Job == PoliceJob::Front && Ahead > -2) || U.Job == PoliceJob::Beside) { G.R = Tr + Room(W, U, Way, Tr, Wide) * (U.Job == PoliceJob::Front ? .3 : bPin ? Wide + .1 : Wide + .7); G.Pull = .12; } else if (U.Job == PoliceJob::Front) { G.R = Tr; G.Pull = .2; }
			G.Cap = std::abs(Ahead) < 60 ? Clamp(std::max(0., Vt) * (Ahead - Off > -1 ? 1 : .3) + std::sqrt(std::max(0., Ahead - Off) * 5), Ahead - Off > .6 ? 1.6 : 0, 60) : 1e3; return;
		}
		if (U.Job == PoliceJob::Tail) { const double Want = (U.Car.S.Length + W.Car->S.Length) / 2 + 1.6 + Vt * (Level->Ram > 0 ? .06 : .1); G.Cap = std::max(3., Vt + (Ahead - Want) * (Ahead > Want ? .55 : 1.6)); if (Ahead < 40) { const PoliceUnit* O = Beside(30); G.R = Tr - (O ? O->Side * .9 : 0); G.Pull = .012; } return; }
		if (U.Job == PoliceJob::Front) InFront(W, U, Ahead, Tr); else Flank(W, U, Ahead, Tr, Vt, Wide, Way, V);
		if (const double Long = (U.Car.S.Length + W.Car->S.Length) / 2; Ahead > Long - .6 && std::abs(Me.R - Tr) < Wide + .15) G.Cap = std::min(G.Cap, std::max(0., Vt + (Ahead - Long - 1.4 - Vt * .05) * 1.3)); // right behind them on its way past: first aside, then faster, never into their back
	}
	// The side of the player with more room, kept as long as there is any.
	int Chase::Room(Wanted& W, PoliceUnit& U, int Way, double Tr, double Wide) { const Stop& K = W.Know.Spot; const double L = Tr - Roads.Lo(K.Strip, K.I, Way), R = Roads.Hi(K.Strip, K.I, Way) - Tr, Need = Wide + 1.6; for (const auto& O : Units) if (O.get() != &U && O->Of == U.Of && !O->bOut && O->Job == PoliceJob::Beside && U.Job == PoliceJob::Beside && O->Side == U.Side && O->Near < U.Near && (U.Side < 0 ? R : L) > Need) return U.Side = -U.Side; // one on each side
		if (U.Side < 0 ? L > Need : R > Need) return U.Side; return U.Side = L > R ? -1 : 1; }
	// Alongside; and from there, if it knows how, a push at the rear quarter that turns the car round.
	void Chase::Flank(Wanted& W, PoliceUnit& U, double Ahead, double Tr, double Vt, double Wide, int Way, double V)
	{
		Goal& G = U.Driver.Aim; const bool bRam = Level->Ram > 0; const int Side = Room(W, U, Way, Tr, Wide); const double At = Level->bNudge ? 3 : 1, Off = U.Driver.On.R - Tr; double Gap = Wide + .75; const bool bCalm = std::abs(U.Driver.Sharp(U.Driver.On.S, U.Driver.On.S + 60)) < 1. / 160;
		if (U.Plan == PoliceUnit::Push) { U.Left -= Decide; Gap = .5; G.Skip = W.Car; if (U.Left <= 0 || Ahead > 7 || Ahead < -1) { U.Plan = PoliceUnit::Rest; U.Left = bRam ? Level->Rest : 5 + Rnd() * 4; } }
		else if (U.Plan == PoliceUnit::Rest) { if ((U.Left -= Decide) <= 0) U.Plan = PoliceUnit::None; }
		else if (Level->bNudge && bCalm && V > 14 && V < 95 && Ahead > 1.4 && Ahead < 4.6 && std::abs(std::abs(Off) - Wide - .7) < .8 && std::abs(V - Vt) < 5) { U.Ready += Decide; if (U.Ready > (bRam ? .15 : .5)) { U.Plan = PoliceUnit::Push; U.Left = 1.3; U.Ready = 0; } }
		else U.Ready = 0;
		const bool bPush = U.Plan == PoliceUnit::Push; G.R = Tr + Side * Gap; G.Pull = bPush ? .5 : Ahead < 45 ? .05 : .01; G.Cap = std::max(4., Vt + (Ahead - At) * (Ahead > At ? .5 : 1.1) + (bPush ? 1.5 + Level->Ram * .3 : 0));
	}
	// In front: lets the player come, then sits in their way and slows down bit by bit.
	void Chase::InFront(Wanted& W, PoliceUnit& U, double Ahead, double Tr)
	{
		Goal& G = U.Driver.Aim; const double V = W.Know.V, Back = -Ahead, By = U.Driver.On.R - Tr; G.R = Tr; G.Pull = Back < 32 ? .2 : Back < 60 ? .05 : .01;
		if (Ahead > (std::abs(By) < 1.7 ? -4 : -5.5)) { G.R = std::abs(By) < 2.4 && Ahead < -4 ? Tr : Tr + (By < 0 ? -2.8 : 2.8); G.Cap = V + 7 + Level->Ram; return; }
		if (Back < 11.5 && std::abs(By) < 1.7) { U.Press = std::max(0., std::min(V + 1, U.Press.value_or(V)) - Decide * Level->Slow); G.Skip = W.Car; G.Pull = .3; G.Cap = *U.Press; return; } // right in front of them: slower and slower, whether they like it or not
		U.Press.reset(); U.Slow = Back < 28 ? U.Slow + Decide * 1.6 : std::max(0., U.Slow - Decide * 3);
		G.Cap = Back > 70 ? Clamp(V * (V > 30 ? .65 : .45), 2, 75) : Clamp(V - (Back - 11) * (Back > 11 ? std::min(.3, V * .008) : 1.4) - std::min(U.Slow, V * .5), 1.5, 80);
	}

	// Where there is no road: along the way the player went.
	void Chase::Track(Wanted& W, PoliceUnit& U)
	{
		const auto& T = W.Trail; double Best = 16 * 16; int B = -1; for (size_t I = 0; I + 1 < T.size(); I++) { const double X = T[I].X - U.Car.Pos.X, Z = T[I].Z - U.Car.Pos.Z, D = X * X + Z * Z; if (D <= Best) { Best = D; B = int(I); } }
		if (B >= 0) { U.Driver.Aim.Trail = &T; U.Driver.Aim.From = std::max(0, B - 1); }
	}

	// ---- searching
	void Chase::Imagine(Wanted& W)
	{
		auto& Ideas = W.Ideas; Ideas.clear(); const Knowledge& K = W.Know; if (!K.bAny || K.Spot.I < 0) return;
		const int Strip = K.Spot.Strip, I = K.Spot.I; const double V = std::max(K.V, 12.); const auto Think_ = [&](int S, int At, int Way, double Speed, double Likely, double Rest) { Idea O; O.Id = ++LastIdea; O.Strip = S; O.I = At; O.Way = Way; O.V = Speed; O.W = Likely; O.Rest = Rest; Ideas.push_back(O); };
		if (Level->Guess < 1) { Think_(Strip, I, K.Way, 0, 1, 0); return; } Think_(Strip, I, K.Way, V * .97, 1, 0); if (Level->Guess < 2) return;
		Think_(Strip, I, K.Way, V * .55, .45, 0); Think_(Strip, I, -K.Way, V * .7, .35, 0); Think_(Strip, I, K.Way, 0, .3, 0);
		if (Roads.Big(Strip)) for (const int Nr : Roads.MeetsOn(Strip)) { const Junction& M = Roads.Meets[size_t(Nr >> 1)]; if (!M.bBoth) continue; const int At = M.A.I; const double D = Roads.Span(Strip, I, At, K.Way) * Roads.GapOf(Strip); if (D < 300) Think_((Nr & 1 ? M.A : M.B).Strip, At, -K.Way, V * .8, .5, D / V); }
	}
	void Chase::Seek(Wanted& W)
	{
		auto& Ideas = W.Ideas; Few Own; const int N = Mine(W, Own, false); const double Sight = std::min(230., Level->Sight * .7);
		for (size_t Nr = Ideas.size(); Nr-- > 0;)
		{
			Ideas[Nr].W *= 1 - .012 * Decide; if (Ideas[Nr].Rest > 0) { Ideas[Nr].Rest -= Decide; continue; }
			Ideas[Nr].F += Ideas[Nr].V * Decide / Roads.GapOf(Ideas[Nr].Strip); while (Ideas[Nr].F >= 1)
			{
				Ideas[Nr].F--; const Idea O = Ideas[Nr]; const int Next = Roads.Next(O.I, O.Way); // a copy, as more ideas may come at the end of the list
				if (Level->Guess > 1 && !Roads.bHighway && Ideas.size() < 14) for (const int End : Roads.MeetsOn(O.Strip)) if (const Junction& M = Roads.Meets[size_t(End >> 1)]; !M.bBoth && (End & 1 ? M.B : M.A).I == O.I) { const auto* E = End & 1 ? &M.B : &M.A; const auto& T = E == &M.A ? M.B : M.A; for (const int Way : {1, -1}) { if (T.Out && T.Out != Way) continue; Idea S; S.Id = ++LastIdea; S.Strip = T.Strip; S.I = T.I; S.Way = Way; S.V = O.V * .85; S.W = O.W * .6; Ideas.push_back(S); } }
				if (Next == O.I) { Ideas[Nr].V = 0; break; } Ideas[Nr].I = Next;
			}
			const RoadPoint& P = World.Points()[size_t(Ideas[Nr].I)]; const Vec At{P.X, P.Y, P.Z}; for (int I = 0; I < N; I++) if (Dist(At, Own[size_t(I)]->Car.Pos) < Sight && Sees(World, Own[size_t(I)]->Car, *Level, At)) { Ideas[Nr].Empty += Decide; if (Ideas[Nr].Empty > .5 && Level->Guess) { Ideas.erase(Ideas.begin() + std::ptrdiff_t(Nr)); break; } }
		}
		if (Ideas.empty() && W.Unseen > 3 && Level->Guess > 1 && !(W.Again > Time))
		{
			W.Again = Time + 6; const Knowledge& K = W.Know; const double Far = K.V * std::min(W.Unseen, 20.); for (const int Way : {1, -1}) for (const double E : {.35, .8}) if (K.Spot.I >= 0) { Idea O; O.Id = ++LastIdea; O.Strip = K.Spot.Strip; O.I = World.StepAlong(K.Spot.I, Whole(Far * E / Roads.GapOf(K.Spot.Strip)) * Way * K.Way); O.Way = Way * K.Way; O.V = K.V * .5; O.W = .4; Ideas.push_back(O); }
		}
		std::array<int, size_t(MostUnits + 1)> Taken{}; size_t Took = 0; for (int I = 0; I < N; I++)
		{
			PoliceUnit& U = *Own[size_t(I)]; if (U.bOut) continue;
			Goal& G = U.Driver.Aim; const Stop& H = U.Driver.Here; const Idea* Best = nullptr; double Most = -1; if (H.I >= 0 && H.Strip >= 0) for (const Idea& O : Ideas)
			{
				Stop To; To.Strip = O.Strip; To.I = O.I; const double D = Roads.Find(H, To, Roads.Heading(H, U.Car.Fwd.X, U.Car.Fwd.Z)).D, Q = O.W * (std::find(Taken.begin(), Taken.begin() + std::ptrdiff_t(Took), O.Id) != Taken.begin() + std::ptrdiff_t(Took) ? .25 : 1) * (U.Idea == O.Id ? 1.3 : 1) / (1 + D / 600); if (Q > Most) { Most = Q; Best = &O; }
			}
			G.Trail = nullptr; G.Skip = nullptr; G.Back = 0; G.R.reset(); G.Pull = 0; G.Way = 0; U.Driver.bCalm = false; U.Idea = Best ? Best->Id : 0; if (!Best) { Cruise(U, Roads.Big(U.Driver.Here.Strip) ? 34 : 20); continue; }
			Taken[Took++] = Best->Id; G.bTo = true; G.To = {}; G.To.Strip = Best->Strip; G.To.I = Best->I; G.ToWay = Best->Way; const RoadPoint& P = World.Points()[size_t(Best->I)]; G.Cap = Best->V != 0 ? 1e3 : std::max(9., std::hypot(P.X - U.Car.Pos.X, P.Z - U.Car.Pos.Z) * .35); if (!Level->bWrongWay && (Roads.bHighway || Roads.SideOf(H.Strip))) G.Way = Roads.SideOf(H.Strip);
		}
	}
}
