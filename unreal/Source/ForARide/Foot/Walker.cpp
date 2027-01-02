#include "Foot/Walker.h"
#include <cmath>
#include <cstring>
#include "World/RidePlants.h"

namespace Ride
{
	static Vec Facing(double Yaw) { return {-std::sin(Yaw), 0, -std::cos(Yaw)}; }
	static double Near(double A, double B) { return std::remainder(A - B, 2 * Pi); } // from B to A the short way round
	static double YawOf(const Vec& F) { return std::atan2(-F.X, -F.Z); }
	static double Ease(double T) { T = Clamp(T, 0, 1); return T * T * T * (T * (T * 6 - 15) + 10); }

	// A car's own measure, as in the list of doors: x right, y up from the ground, z back from the middle between the axles.
	static double Middle(const NearCar& C) { return C.S->Wheelbase * (C.S->FrontWeight - .5); } static double Floor(const NearCar& C) { return C.S->CgHeight + C.S->Drop; }
	static Vec ToCar(const NearCar& C, const Vec& P) { const Vec D = P - C.Pos; return {D.Dot(C.Right), D.Dot(C.Up) + Floor(C), -D.Dot(C.Fwd) - Middle(C)}; }
	static Vec OfCar(const NearCar& C, const Vec& L) { return C.Pos + C.Right * L.X + C.Up * (L.Y - Floor(C)) - C.Fwd * (L.Z + Middle(C)); }
	static const DoorLeaf* LeafOf(const NearCar& C, int Which) { return C.D && C.D->Of ? &C.D->Of->Leaf[Which < 0 ? 0 : 1] : nullptr; }
	static std::array<Vec, 2> LeafAt(const DoorLeaf& L, double At) { return {Carried(L, At, {L.Hinge.X, .6, L.Hinge.Z}), Carried(L, At, {L.Hinge.X, .6, L.Rear})}; } // from its hinges to its back edge
	static double OffLine(double X, double Z, const Vec& A, const Vec& B, double* Nx = nullptr, double* Nz = nullptr) { const double Ex = B.X - A.X, Ez = B.Z - A.Z, L = Ex * Ex + Ez * Ez, T = L > 0 ? Clamp(((X - A.X) * Ex + (Z - A.Z) * Ez) / L, 0, 1) : 0, Dx = X - A.X - Ex * T, Dz = Z - A.Z - Ez * T, D = std::hypot(Dx, Dz); if (Nx) { *Nx = D > 1e-9 ? Dx / D : 1; *Nz = D > 1e-9 ? Dz / D : 0; } return D; }
	NearCar NearOf(const CarPhysics& C, Doors* D, int Id) { NearCar N; N.Pos = C.Pos; N.Right = C.Right; N.Up = C.Up; N.Fwd = C.Fwd; N.Vel = C.Vel; N.Spin = C.Ang.Y; N.S = &C.S; N.D = D; N.Id = Id; N.bStands = C.Vel.Length() < .7 && C.Up.Y > .8 && C.GroundedWheels > 2; return N; }
	CarShape ShapeOf(const NearCar& C)
	{
		CarShape S; S.Pos = C.Pos; S.Right = C.Right; S.Fwd = C.Fwd; S.Vel = C.Vel; S.Spin = C.Spin; S.Low = -Floor(C); S.Top = C.S->Height - C.S->CgHeight; S.Hull = C.S->Hull();
		for (const int W : {-1, 1}) if (const DoorLeaf* L = LeafOf(C, W); L && !L->Lifts() && C.D->At(W > 0) > .03 && C.D->Wanted(W > 0)) { const auto [A, B] = LeafAt(*L, C.D->At(W > 0)); S.Leaves.push_back({Pair{A.X, A.Z + Middle(C)}, Pair{B.X, B.Z + Middle(C)}}); } // one that falls shut waits for whoever stands there
		return S;
	}
	CarShape ShapeOf(const CarPhysics& C) { CarShape S; S.Pos = C.Pos; S.Right = C.Right; S.Fwd = C.Fwd; S.Vel = C.Vel; S.Spin = C.Ang.Y; S.Low = -C.S.CgHeight - C.S.Drop; S.Top = C.S.Height - C.S.CgHeight; S.Hull = C.S.Hull(); return S; }

	// How far a round person is inside an outline, and the way out. The outline may bend inwards a little.
	struct Way { double Deep, Nx, Nz; };
	static std::optional<Way> Inside(const std::vector<Pair>& H, double X, double Z, double R)
	{
		double Best = 1e18, Bx = 0, Bz = 0; bool bIn = false; for (size_t I = 0, J = H.size() - 1; I < H.size(); J = I++)
		{
			const double Ax = H[J][0], Az = H[J][1], Ex = H[I][0] - Ax, Ez = H[I][1] - Az, L = Ex * Ex + Ez * Ez, T = L > 0 ? Clamp(((X - Ax) * Ex + (Z - Az) * Ez) / L, 0, 1) : 0, Dx = X - Ax - Ex * T, Dz = Z - Az - Ez * T, D = Dx * Dx + Dz * Dz; if (D < Best) { Best = D; Bx = Dx; Bz = Dz; }
			if ((H[I][1] > Z) != (H[J][1] > Z) && X < (H[J][0] - H[I][0]) * (Z - H[I][1]) / (H[J][1] - H[I][1]) + H[I][0]) bIn = !bIn;
		}
		const double D = std::sqrt(Best); if (!bIn && D >= R) return std::nullopt;
		if (D < 1e-9) return Way{R, 1, 0};
		return bIn ? Way{R + D, -Bx / D, -Bz / D} : Way{R - D, Bx / D, Bz / D};
	}

	// Guard rails, bridge railings, tunnel walls and the barrier in the middle of a highway, close by.
	void Walker::Fences(double X, double Z, std::vector<Fence>& Out) const
	{
		Out.clear(); const RoadSpot Q = Map.Road(X, Z, Pos.Y); if (Q.Index < 0 || !(std::abs(Q.Lat) < 60) || Q.Past > .5) return;
		const RoadPoint& P = Map.Points()[size_t(Q.Index)]; const double Nx = -Q.Dz, Nz = Q.Dx; // to the right of the road's middle
		for (const int S : {-1, 1}) if (const bool bWall = P.Kind != RoadKind::Ground; bWall || RideMap::Stands(S < 0 ? P.GuardLeft : P.GuardRight) || (!Map.Mixed() && (S < 0 ? P.GuardLeft : P.GuardRight))) Out.push_back({Q.Lat * S - double(S < 0 ? P.Left : P.Right), Nx * S, Nz * S, .1, !bWall});
		if (const double Half = Map.DivideAt(Q.Index); Half > 0 && !P.bOpen) { const int S = Q.Lat < 0 ? 1 : -1; Out.push_back({Q.Lat * S, Nx * S, Nz * S, Half - .05, true}); } // met from either side: beyond is always the other one
	}

	bool Walker::Free(const Vec& P, const std::vector<CarShape>& All, double Slack) const
	{
		const double R = Wide + Slack; for (const CarShape& C : All) { const Vec D = P - C.Pos; if (std::abs(D.X) + std::abs(D.Z) > 14 || D.Y > C.Top || D.Y + Tall < C.Low) continue; const double X = D.Dot(C.Right), Z = -D.Dot(C.Fwd); if (Inside(C.Hull, X, Z, R)) return false; for (const auto& L : C.Leaves) if (OffLine(X, Z, {L[0][0], 0, L[0][1]}, {L[1][0], 0, L[1][1]}) < R + .05) return false; }
		Blocks(P.X, P.Z, R); if (!Walls.empty()) return false;
		Fences(P.X, P.Z, Rails); for (const Fence& F : Rails) if (std::abs(F.Off) < R + F.Thick) return false;
		if (Things) { Rounds.clear(); Things(P.X, P.Z, R + 2, Rounds); for (const Round& T : Rounds) if (std::hypot(P.X - T.X, P.Z - T.Z) < R + T.R) return false; }
		return true;
	}

	// Out of whatever stands in the way. True when something did; bFeel: and a moving car knocks one over.
	bool Walker::Push(Vec& P, const std::vector<CarShape>& All, bool bFeel)
	{
		bool bMet = false; const auto Out = [&](double Deep, double Nx, double Nz, const Vec& Of) { Deep = std::min(Deep, .03 + std::hypot(Of.X, Of.Z) * StepTime); P.X += Nx * Deep; P.Z += Nz * Deep; bMet = true; const double Into = (Vel.X - Of.X) * Nx + (Vel.Z - Of.Z) * Nz; if (Into < 0) { Vel.X -= Nx * Into; Vel.Z -= Nz * Into; } };
		for (const CarShape& C : All)
		{
			const Vec D = P - C.Pos; if (std::abs(D.X) + std::abs(D.Z) > 14 || D.Y > C.Top || D.Y + Tall < C.Low) continue;
			const double Lx = D.Dot(C.Right), Lz = -D.Dot(C.Fwd), Lr = std::hypot(C.Right.X, C.Right.Z); for (const auto& L : C.Leaves) if (double Nx, Nz; OffLine(Lx, Lz, {L[0][0], 0, L[0][1]}, {L[1][0], 0, L[1][1]}, &Nx, &Nz) < Wide + .05) { const Vec N = C.Right * Nx - C.Fwd * Nz; Out(Wide + .05 - OffLine(Lx, Lz, {L[0][0], 0, L[0][1]}, {L[1][0], 0, L[1][1]}), N.X / Lr, N.Z / Lr, C.Vel); }
			const auto W = Inside(C.Hull, Lx, Lz, Wide); if (!W) continue;
			const Vec N = C.Right * W->Nx - C.Fwd * W->Nz, At = C.Vel + Vec{C.Spin * D.Z, 0, -C.Spin * D.X}; const double L = std::hypot(N.X, N.Z), Hits = (At.X - Vel.X) * N.X / L + (At.Z - Vel.Z) * N.Z / L;
			if (bFeel && Hits > 2.4 && State == Doing::Walking) { Out(W->Deep, N.X / L, N.Z / L, At); const double V = std::min(9.0, Hits); Vel = {N.X / L * V * .8 + At.X * .1, 1 + V * .22, N.Z / L * V * .8 + At.Z * .1}; bAir = true; Top = P.Y; State = Doing::Fallen; Since = 0; Fallen = 1.1 + V * .16; return true; } // nobody is hurt: one tumbles, and gets up
			Out(W->Deep, N.X / L, N.Z / L, At);
		}
		Blocks(P.X, P.Z, Wide); for (const Solid& S : Walls)
		{
			const double Dx = P.X - S.X, Dz = P.Z - S.Z, U = Dx * S.Ux + Dz * S.Uz, V = Dz * S.Ux - Dx * S.Uz; const std::vector<Pair> Box = {{-S.A, -S.B}, {S.A, -S.B}, {S.A, S.B}, {-S.A, S.B}}; if (const auto W = Inside(Box, U, V, Wide)) Out(W->Deep, W->Nx * S.Ux - W->Nz * S.Uz, W->Nx * S.Uz + W->Nz * S.Ux, {});
		}
		Fences(P.X, P.Z, Rails); for (const Fence& F : Rails) if (const double R = Wide + F.Thick, O = std::abs(F.Off); O < R) { const double E = F.Off < 0 ? -1 : 1; Out(R - O, F.Nx * E, F.Nz * E, {}); }
		if (Things) { Rounds.clear(); Things(P.X, P.Z, Wide + 2, Rounds); for (const Round& T : Rounds) { const double Dx = P.X - T.X, Dz = P.Z - T.Z, L = std::hypot(Dx, Dz); if (L < Wide + T.R && L > 1e-6) Out(Wide + T.R - L, Dx / L, Dz / L, {}); } }
		return bMet;
	}

	void TrunksOf(const CellPlants& Of, double X, double Z, double Far, std::vector<Round>& Out)
	{
		const auto Take = [&](Plant P, auto Thick) { for (const Standing& T : Of.Of[size_t(P)]) { const double R = Thick(double(T.Size)); if (R > .03 && std::abs(double(T.X) - X) < Far + R && std::abs(double(T.Z) - Z) < Far + R) Out.push_back({double(T.X), double(T.Z), R}); } };
		Take(Plant::Old, [](double S) { return S * .0125; }); Take(Plant::Tree, [](double S) { return S * .011; }); Take(Plant::Young, [](double S) { return S > 2.5 ? .04 : 0; }); Take(Plant::Rock, [](double S) { return S > .6 ? S * .38 : 0; }); Take(Plant::Stump, [](double S) { return S * .24; }); // what is lower than a knee is stepped over
	}

	// ---- The car's door
	struct Bench { const char* Car; double X, Y, Z; }; static const Bench* BenchOf(const CarSpec& S) { static constexpr Bench All[] = {{"m4", .36, 1.10, .92}, {"trackhawk", .40, 1.39, .94}, {"nismo", .33, 1.08, .80}}; for (const Bench& B : All) if (S.Id == B.Car) return &B; return nullptr; }
	int SeatsIn(const CarSpec& S) { return S.Id == "nascar" || S.Id == "gt3r" ? 1 : BenchOf(S) ? 4 : 2; }
	Vec SeatOf(const CarSpec& S, int Seat) { const double Way = Seat == 0 || Seat == 3 ? 1 : -1; if (const Bench* B = Seat > 1 ? BenchOf(S) : nullptr) return {(S.Eye[0] < 0 ? -1 : 1) * Way * B->X, B->Y, B->Z}; return {S.Eye[0] * Way, S.Eye[1], S.Eye[2]}; }
	static int SideOf(const NearCar& C, int Seat) { return (C.S->Eye[0] < 0 ? -1 : 1) * (Seat == 0 || Seat == 3 ? 1 : -1); }
	Vec Walker::DoorAt(const NearCar& C, int Which) const { Vec P = OfCar(C, {Which * (C.S->Width / 2 + .5), 0, C.S->Eye[2] - .12}); P.Y = Height(P.X, P.Z); return P; }
	// How far a door can swing before it touches something, 0 to 1.
	double Walker::Room(const NearCar& C, int Which, const std::vector<CarShape>& All) const
	{
		const DoorLeaf* L = LeafOf(C, Which); if (!L) return 1;
		if (C.D->Wanted(Which > 0)) return C.D->Room(Which > 0);
		double Good = 0; for (int K = 2; K <= 20; K++)
		{
			const auto [A, B] = LeafAt(*L, K / 20.); for (const double T : {.55, 1.}) // its middle and its back edge
			{
				const Vec P = OfCar(C, A + (B - A) * T); const double R = .05; Blocks(P.X, P.Z, R); if (!Walls.empty()) return Good;
				Fences(P.X, P.Z, Rails); for (const Fence& F : Rails) if (F.Off > -(R + F.Thick) && F.Off < 1.2) return Good;
				if (Things) { Rounds.clear(); Things(P.X, P.Z, R + 1, Rounds); for (const Round& Q : Rounds) if (std::hypot(P.X - Q.X, P.Z - Q.Z) < R + Q.R) return Good; }
				for (const CarShape& O : All) { const Vec D = P - O.Pos; if ((O.Pos - C.Pos).Length() < .05 || std::abs(D.X) + std::abs(D.Z) > 14 || D.Y > O.Top || D.Y < O.Low) continue; if (Inside(O.Hull, D.Dot(O.Right), -D.Dot(O.Fwd), R)) return Good; }
				if (Height(P.X, P.Z) > P.Y - .25) return Good; // a bank beside the road
			}
			Good = K / 20.;
		}
		return Good;
	}
	std::optional<Walker::Door_> Walker::DoorBy(const std::vector<NearCar>& Cars) const
	{
		std::optional<Door_> Best; double Least = 9; for (size_t K = 0; K < Cars.size(); K++)
		{
			const NearCar& C = Cars[K]; if (!C.bStands) continue;
			const int Own = SideOf(C, K ? 1 : 0); // at a friend's car: beside them if nobody sits there, else in the back; at their own door, behind them
			for (const int S : {Own, -Own}) { int To_ = 0; if (K) { for (const int Q : S == Own ? std::array<int, 3>{1, 2, 3} : std::array<int, 3>{3, 2, 0}) if (!To_ && C.IsFree(Q)) To_ = Q; if (!To_) continue; } const Vec P = DoorAt(C, S), D = P - Pos; const double L = std::hypot(D.X, D.Z) + (S == Own ? 0 : .6); if (L < 1.5 && L < Least && std::abs(D.Y) < .9 && (Pos - C.Pos).Dot(C.Right) * S > 0) { Least = L; Best = Door_{&C, S, To_}; } }
		}
		return Best;
	}
	std::optional<Walker::Spot> Walker::FindSpot(const NearCar& C, int Which, const std::vector<CarShape>& All) const
	{
		// One's own door; if a wall or another car stands there, over to the other side. Clear of the open door as well.
		const int Own = SideOf(C, Which); for (const int S : {Own, -Own})
		{
			const double Wide_ = Room(C, S, All); if (Wide_ < .45) continue;
			const DoorLeaf* L = LeafOf(C, S); for (const double Back : {0., .2, .4, -.3})
			{
				Vec P = DoorAt(C, S) - C.Fwd * Back; P.Y = Height(P.X, P.Z); if (std::abs(P.Y - (C.Pos.Y - Floor(C))) > .7 || !Free(P, All, -.02)) continue;
				if (L && !L->Lifts()) { const auto [A, B] = LeafAt(*L, Wide_); const Vec Q = ToCar(C, P); if (OffLine(Q.X, Q.Z, A, B) < Wide + .05) continue; }
				return Spot{P, S, Wide_};
			}
		}
		return std::nullopt;
	}
	Walker::Offer Walker::Offers(const std::vector<NearCar>& Cars) const
	{
		if (State == Doing::Walking) { const auto D = DoorBy(Cars); return !D ? Offer::None : D->Seat ? Offer::RideAlong : Offer::GetIn; }
		if (Riding()) for (const NearCar& C : Cars) if (C.Id == Where && C.bStands) return Offer::GetOut;
		return Offer::None;
	}
	double Walker::Hand() const { return State == Doing::GettingOut ? Ease(Since / .2) * (1 - Ease((Go - .15) / .3)) : State == Doing::GettingIn ? Ease((Since - Reach + .2) / .2) * (1 - Ease(Go / .3)) : 0; }
	double Walker::InSeat(bool bView) const
	{
		if (Seat) return 0;
		return State == Doing::Sitting ? 1 : State == Doing::GettingOut ? 1 - (bView ? Ease(Since / .35) : Ease((Go - .1) / 1.3)) : State == Doing::GettingIn ? bView ? Ease((Go - 1.37) / .35) : Ease((Go - .3) / 1.42) : 0;
	}
	bool Walker::Drop(const std::vector<CarShape>& All)
	{
		const Vec Mid = State == Doing::Walking ? Pos : Last; State = Doing::Walking; Seat = 0; Where = -1; Since = 0; Vel = {}; Speed = Gait = Low = Dip = DipV = 0; bAir = false; Body = Yaw; Pos = Mid; Pos.Y = Height(Mid.X, Mid.Z);
		for (int K = 0; K < 200; K++) { const double A = K * 2.4, R = .28 * std::sqrt(double(K)); Vec P{Mid.X + R * std::cos(A), 0, Mid.Z + R * std::sin(A)}; P.Y = Height(P.X, P.Z); if (std::abs(P.Y - Mid.Y) < 2.5 && Free(P, All, 0)) { Pos = P; return true; } }
		return false;
	}
	// The door one came through is given a push once one is clear of it.
	void Walker::Leave(const std::vector<NearCar>& Cars)
	{
		if (Behind < 0) return;
		for (const NearCar& C : Cars) if (C.Id == Behind)
		{
			const DoorLeaf* L = LeafOf(C, BehindSide); if (!L || !C.D->Wanted(BehindSide > 0)) break;
			const Vec P = ToCar(C, Pos); const double Far = std::hypot(P.X - L->Hinge.X, P.Z - L->Hinge.Z), Out_ = std::abs(P.X) - C.S->Width / 2; if (L->Lifts() ? Out_ < .8 && std::abs(P.Z - C.S->Eye[2]) < .9 : Far < L->Rear - L->Hinge.Z + Wide + .06 && P.Z > L->Hinge.Z - Wide) return; // still in its way
			C.D->Shut(BehindSide > 0); break;
		}
		Behind = -1;
	}
	// Beside the driver: the head is free to look about, and leans against what the car does.
	void Walker::Sitting(const WalkInput& In, const NearCar& C, double Dt)
	{
		if (In.bJump) for (int K = 1; K < C.Seats(); K++) if (const int To_ = 1 + (Seat - 1 + K) % (C.Seats() - 1); C.IsFree(To_)) { Moved += SeatOf(*C.S, Seat) - SeatOf(*C.S, To_); Seat = To_; break; } Moved = Moved * std::exp(-Dt * 4.5); // climbing over
		Head = Clamp(Head - In.TurnBy, -2.3, 2.3); Nod = Clamp(Nod + In.LookBy, -1.2, 1.2); const Vec A = (C.Vel - WasVel) * (1 / Dt); WasVel = C.Vel; const double L = A.Length(); if (L < 200) { const Vec To_{Clamp(A.Dot(C.Right) * -.0045, -.05, .05), Clamp(A.Dot(C.Up) * -.0012, -.02, .02), Clamp(A.Dot(C.Fwd) * .0045, -.05, .05)}; const double K = 1 - std::exp(-Dt * 5); Pull += (To_ - Pull) * K; }
		CarRight = C.Right; CarUp = C.Up; CarFwd = C.Fwd; SeatEye = OfCar(C, SeatOf(*C.S, Seat) + Moved); Last = Pos = C.Pos; const Vec D = CarFwd * std::cos(Head) - CarRight * std::sin(Head); Yaw = YawOf(D); Body = YawOf(CarFwd); Pitch = Nod;
	}

	Sole Walker::Beneath() const
	{
		double H = Pos.Y; if (Floors && Floors(Pos.X, Pos.Z, H)) return H > Map.Sample(Pos.X, Pos.Z, Pos.Y).Height + .155 ? Sole::Tile : Sole::Concrete;
		if (!Map.Sample(Pos.X, Pos.Z, Pos.Y).bPaved) return Ground ? Ground(Pos.X, Pos.Z) : Sole::Dirt;
		const RoadSpot Q = Map.Road(Pos.X, Pos.Z, Pos.Y); return Q.Index >= 0 && Map.Points()[size_t(Q.Index)].Kind != RoadKind::Ground ? Sole::Concrete : Sole::Asphalt;
	}
	// Up onto a floor at the height of one's hips or chest: out of a pool at any place along its edge. The hands go on it, then a knee.
	bool Walker::Onto(const Vec& Along)
	{
		if (!Floors) return false;
		for (const double Turned : {0., .5, -.5, 1., -1., 1.35, -1.35}) // also where one walks at the edge at a slant
		{
			const double C = std::cos(Turned), S = std::sin(Turned); Vec P{Pos.X + (Along.X * C - Along.Z * S) * (2 * Wide + .4), 0, Pos.Z + (Along.X * S + Along.Z * C) * (2 * Wide + .4)}; double H = Pos.Y + 1; if (!Floors(P.X, P.Z, H) || H - Pos.Y < .56 || H - Pos.Y > 1.55) continue;
			const double Was = Pos.Y; Pos.Y = H; Blocks(P.X, P.Z, Wide); Pos.Y = Was; if (!Walls.empty()) continue; // what stands up there, as one meets it up there
			P.Y = H; State = Doing::Vaulting; Since = 0; From = Pos; To = P; Vel = {}; return true;
		}
		return false;
	}
	// Over a guard rail: a hand on it, one leg after the other. Only where it is low and the ground beyond is about as high.
	bool Walker::Over(const Vec& Along)
	{
		Fences(Pos.X, Pos.Z, Rails); for (const Fence& F : Rails)
		{
			if (!F.bLow || std::abs(F.Off) > Wide + F.Thick + .35) continue;
			const double E = F.Off < 0 ? 1 : -1; if ((Along.X * F.Nx + Along.Z * F.Nz) * E < .5) continue;
			const double By = std::abs(F.Off) + F.Thick + Wide + .22; Vec P{Pos.X + F.Nx * E * By, 0, Pos.Z + F.Nz * E * By}; P.Y = Height(P.X, P.Z); if (std::abs(P.Y - Pos.Y) > 1.3) continue;
			Blocks(P.X, P.Z, Wide); if (!Walls.empty()) continue;
			bool bTree = false; if (Things) { Rounds.clear(); Things(P.X, P.Z, Wide + 2, Rounds); for (const Round& T : Rounds) bTree |= std::hypot(P.X - T.X, P.Z - T.Z) < Wide + T.R; }
			if (bTree) continue;
			State = Doing::Vaulting; Since = 0; From = Pos; To = P; Vel = {}; return true;
		}
		return false;
	}

	void Walker::Step(const WalkInput& In, const std::vector<NearCar>& Cars, const std::vector<CarShape>& All, double Dt)
	{
		Since += Dt; Idle += Dt; const double WasY = Pos.Y; DipV += (-Dip * 190 - DipV * 20) * Dt; Dip += DipV * Dt; // knees: a spring that gives when the feet come down
		if (Cars.empty()) return;
		if (State == Doing::Sitting || State == Doing::GettingOut || State == Doing::GettingIn)
		{
			const NearCar* C = nullptr; if (Seat == 0) { C = &Cars[0]; Where = C->Id; } else for (const NearCar& N : Cars) if (N.Id == Where) C = &N;
			if (!C) { if (State == Doing::GettingIn && Go < .2) { State = Doing::Walking; Since = 0; } else Drop(All); return; } // its owner has left the game
			const double Fast = C->Vel.Length(); if (State != Doing::GettingIn) Last = C->Pos; SeatEye = OfCar(*C, SeatOf(*C->S, Seat) + Moved); SeatYaw = YawOf(C->Fwd); CarRight = C->Right; CarUp = C->Up; CarFwd = C->Fwd;
			const bool bDoor = C->D && C->D->Of; const auto OpenBy = [&](bool bInside) { if (bDoor) C->D->Open(Side > 0, bInside, Open); }; const auto IsOpen = [&] { return !bDoor || C->D->Share(Side > 0) > .5; };
			if (State == Doing::Sitting)
			{
				if (Seat) Sitting(In, *C, Dt); else { Yaw = SeatYaw; Pitch = 0; Pos = C->Pos; }
				if (!In.bUse || !C->bStands) return;
				const auto S = FindSpot(*C, Seat, All); if (!S) return;
				State = Doing::GettingOut; Since = 0; Go = -1; Side = S->Side; Open = S->Room; StandAt = ToCar(*C, S->At); To = S->At; FromYaw = Seat ? Head : 0; FromPitch = Seat ? Nod : 0; Vel = {}; Speed = Low = Dip = DipV = Gait = 0; Head = Nod = 0; Pull = {}; bAir = false; return;
			}
			if (State == Doing::GettingOut)
			{
				// The hand to the handle, and as soon as the door has swung out of the way, the feet after it.
				if (Go < 0) { if (Since > .22) OpenBy(true); if (Fast > Doors::Away) { State = Doing::Sitting; return; } if (Since > .3 && IsOpen()) Go = 0; else if (Since > 2.5) { State = Doing::Sitting; return; } }
				if (Go >= 0) { const double Was = Go; Go += Dt; for (const double T : {.55, 1.12}) if (Was < T && Go >= T) { bLeftNext = !bLeftNext; Heard.push_back({Ground && !Map.Sample(To.X, To.Z, To.Y).bPaved ? Ground(To.X, To.Z) : Sole::Asphalt, T < 1 ? .35 : .5, bLeftNext, false}); } }
				if (Go < .5) To = OfCar(*C, StandAt); // from then on the feet stand on the road
				To.Y = Height(To.X, To.Z); Pos = To; const double T = std::max(0., Go), Look = Ease(Since / .3) * (1 - Ease(T / .5)); Body = Yaw = SeatYaw + FromYaw * (1 - Ease(Since / .4)) - Side * (.5 * Look + 1.05 * Ease(T / .8) * (1 - .5 * Ease((T - .7) / .7))); Pitch = FromPitch * (1 - Ease(Since / .4)) - .24 * Look;
				if (Go >= 1.4) { State = Doing::Walking; Since = 0; Behind = bDoor ? C->Id : -1; BehindSide = Side; Seat = 0; Where = -1; } return;
			}
			// In: the hand to the handle, a step back as it swings, down and in, and the door after one.
			const Vec Stand = OfCar(*C, StandAt), Ready = OfCar(*C, ReadyAt); if (Go < 0)
			{
				if (Since > Reach) OpenBy(false);
				if (Fast > Doors::Away || Since > Reach + 3) { State = Doing::Walking; Since = 0; Seat = 0; Where = -1; if (bDoor) { Behind = C->Id; BehindSide = Side; } return; } // they drove off
				const double T = Ease(Since / (Reach + .35)); Pos = From + (Ready - From) * T; Pos.Y = Height(Pos.X, Pos.Z); const Vec D = OfCar(*C, HandAt) - (Pos + Vec{0, Tall - Eye, 0}); const double L = Ease(Since / std::max(.25, Reach)); Yaw = FromYaw + Near(YawOf(D), FromYaw) * L * .8; Pitch = FromPitch + (Clamp(std::atan2(D.Y, std::hypot(D.X, D.Z)), -.9, .3) * .6 - FromPitch) * L; Body = Yaw;
				if (Since > Reach + .35 && IsOpen()) { Go = 0; From = Pos; FromYaw = Yaw; FromPitch = Pitch; } return;
			}
			Go += Dt; Stand_ = Stand; const double T = Go / 1.7; Pos = From + (Stand - From) * Ease(T * 1.8); Pos.Y = Height(Pos.X, Pos.Z); Yaw = FromYaw + Near(SeatYaw, FromYaw) * Ease(T * 1.1); Body = Yaw; Pitch = FromPitch * (1 - Ease(T)); if (Go >= 1.35 && bDoor) C->D->Shut(Side > 0); // pulled shut by whoever sits down
			if (Go >= 1.72) { State = Doing::Sitting; Vel = {}; Speed = Gait = 0; Head = Nod = 0; Pull = {}; WasVel = C->Vel; } return;
		}
		Yaw -= In.TurnBy; Yaw = std::remainder(Yaw, 2 * Pi); Pitch = Clamp(Pitch + In.LookBy, -1.45, 1.45);
		if (State == Doing::Vaulting)
		{
			const double T = Since / .8, E = Ease(T); Pos = From + (To - From) * E; Pos.Y = Mix(From.Y, To.Y, E) + .62 * std::sin(Pi * Clamp(T, 0, 1)); if (T >= 1) { State = Doing::Walking; Since = 0; Pos = To; DipV -= 1.1; Heard.push_back({Beneath(), .9, bLeftNext, true}); } return;
		}

		const Vec Fwd = Facing(Yaw), Right{-Fwd.Z, 0, Fwd.X}; const Surface On = Map.Sample(Pos.X, Pos.Z, Pos.Y);
		if (State == Doing::Fallen && Since > Fallen && !bAir) { State = Doing::Walking; Since = 0; }
		const bool bUp = State == Doing::Walking; Low += ((In.bCrouch && bUp ? 1 : 0) - Low) * (1 - std::exp(-Dt * 9));

		// Doors first, then feet.
		Leave(Cars); if (In.bUse && bUp && !bAir) if (const auto D = DoorBy(Cars))
		{
			const NearCar& C = *D->Car; const DoorLeaf* L = LeafOf(C, D->Side); const bool bOpen = L && C.D->Share(D->Side > 0) > .5; const double Swing = Room(C, D->Side, All); if (Swing >= .45)
			{
				const Gaze Was = Eyes(1); State = Doing::GettingIn; Since = 0; Go = -1; Side = D->Side; Seat = D->Seat; Where = C.Id; Open = Swing; Behind = -1; From = Pos; Last = Pos; Vel = {}; Speed = 0; FromYaw = Yaw; FromPitch = Pitch; Moved = {}; SeatEye = OfCar(C, SeatOf(*C.S, Seat)); SeatYaw = YawOf(C.Fwd); StandAt = ToCar(C, DoorAt(C, Side)); HandAt = L ? L->Hand : Vec{Side * C.S->Width / 2, 1, C.S->Eye[2]};
				Vec Go_ = StandAt; if (L && !bOpen) { if (L->Lifts()) Go_.X += Side * .3; else Go_ = {Side * (C.S->Width / 2 + .42), 0, L->Rear + .3}; } // where the door swings past one
				Vec P = OfCar(C, Go_); P.Y = Height(P.X, P.Z); ReadyAt = ToCar(C, Free(P, All, -.04) ? P : Pos); Reach = bOpen ? 0 : std::max(.2, .8 * (OfCar(C, ReadyAt) - Pos).Length() - .3); Slip = {}; Slip = Was.At - Eyes(1).At; SlipRoll = Was.Roll; return; // at a walking pace
			}
		}
		if (In.bDoor && bUp) { const NearCar* Of = nullptr; int Which = 0; double Least = 1.35; for (const NearCar& C : Cars) for (const int S : {-1, 1}) if (const DoorLeaf* L = LeafOf(C, S)) { const Vec D = OfCar(C, Carried(*L, C.D->At(S > 0), L->Hand)) - Pos; if (const double Far = std::hypot(D.X, D.Z); Far < Least) { Least = Far; Of = &C; Which = S; } } if (Of && Of->bStands) { if (Of->D->Wanted(Which > 0)) { Behind = Of->Id; BehindSide = Which; } else if (const double Swing = Room(*Of, Which, All); Swing > .2) { Of->D->Open(Which > 0, false, Swing); if (Behind == Of->Id) Behind = -1; } } }
		double Ask = std::hypot(In.Along, In.Across); Vec Way = Fwd * In.Along + Right * In.Across; if (Ask > 1) { Way *= 1 / Ask; Ask = 1; } const Vec Unit = Ask > .01 ? Way * (1 / Ask) : Vec{};
		if (bUp && In.bJump && !bAir) { if (Ask > .1 ? Over(Unit) || Onto(Unit) : Over(Fwd) || Onto(Fwd)) return; if (Low < .4) { Vel.Y = 2.75; bAir = true; Top = Pos.Y; } }

		// How steep it is that way: uphill one is slower, a little downhill one is quickest (W. Tobler's measure of hikers), and what is too steep to stand on one slides down.
		double Own = Pos.Y; const bool bFloor = Floors && Floors(Pos.X, Pos.Z, Own); const double E = .25, Gx = (Ahead(Pos.X + E, Pos.Z, bFloor) - Ahead(Pos.X - E, Pos.Z, bFloor)) / (2 * E), Gz = (Ahead(Pos.X, Pos.Z + E, bFloor) - Ahead(Pos.X, Pos.Z - E, bFloor)) / (2 * E), Steep = std::hypot(Gx, Gz), Climb = Clamp(Unit.X * Gx + Unit.Z * Gz, -1.2, 1.2);
		const double Hill = std::min(1.0, std::exp(-3.5 * std::abs(Climb + .05)) / std::exp(-3.5 * .05)), Backward = In.Along < -.1 ? .7 : 1, Pace = (In.bRun && Low < .4 && In.Along > .1 ? 5.4 : In.bSlow ? 1.1 : 2.1) * Mix(1, .45, Low) * Backward * Mix(1, Hill, .85) * (On.bPaved ? 1 : .92);
		const Vec Want = bUp ? Unit * (Pace * Ask) : Vec{}; if (!bAir)
		{
			const double Hold = (Ask > .01 ? 9 : 12) * (.55 + .45 * Clamp(Map.Slick(), 0, 1)) * (bUp ? 1 : .45), Dx = Want.X - Vel.X, Dz = Want.Z - Vel.Z, L = std::hypot(Dx, Dz), K = L > 0 ? std::min(1.0, Hold * Dt / L) : 0; Vel.X += Dx * K; Vel.Z += Dz * K; if (Steep > 1.05) { const double G = std::min(1.0, (Steep - 1.05) * 3) * 7 * Dt; Vel.X -= Gx / Steep * G; Vel.Z -= Gz / Steep * G; }
		}
		else { Vel.X += Want.X * Dt * .8; Vel.Z += Want.Z * Dt * .8; Vel.Y -= Gravity * Dt; }
		Vec Next = Pos + Vel * Dt; if (Steep > 1.3 && !bAir) if (const double H = Height(Next.X, Next.Z); H - Pos.Y > 1.3 * std::hypot(Next.X - Pos.X, Next.Z - Pos.Z) && H > Pos.Y + .001) { Next.X = Pos.X; Next.Z = Pos.Z; Vel.X = Vel.Z = 0; } // a wall of rock
		for (int I = 0; I < 3; I++) if (!Push(Next, All, I == 0)) break;
		if (const double Dx = Next.X - Pos.X, Dz = Next.Z - Pos.Z, L = std::hypot(Dx, Dz), Most = .02 + std::max(Speed, std::hypot(Vel.X, Vel.Z)) * Dt; L > Most) { Next.X = Pos.X + Dx * Most / L; Next.Z = Pos.Z + Dz * Most / L; } // eased out of a tight place, never thrown
		double G = Height(Next.X, Next.Z); if (G > std::max(Pos.Y, Next.Y) + .55) { Next.X = Pos.X; Next.Z = Pos.Z; Vel.X = Vel.Z = 0; G = Height(Next.X, Next.Z); } // higher than a knee: that is a wall, such as the hill over a tunnel's mouth
		if (bAir) { Top = std::max(Top, Next.Y); if (Next.Y <= G) { const double Fell = Top - G; Next.Y = G; bAir = false; DipV -= std::min(3.4, .7 + std::sqrt(std::max(0.0, Fell)) * 1.5); Heard.push_back({Beneath(), std::min(1.6, .8 + Fell * .5), bLeftNext, true}); Vel.Y = 0; if (Fell > 3 && State == Doing::Walking) { State = Doing::Fallen; Since = 0; Fallen = std::min(2.4, .5 + Fell * .25); } else { Vel.X *= .8; Vel.Z *= .8; } } }
		else if (G < Next.Y - .45) { bAir = true; Top = Next.Y; Vel.Y = 0; } // over an edge
		else { Next.Y = G; Vel.Y = 0; }
		Held = bUp && !bAir && Ask > .5 && std::hypot(Next.X - Pos.X, Next.Z - Pos.Z) < .35 * Pace * Ask * Dt ? Held + Dt : 0; if (Held > .25) { Held = 0; if (Onto(Unit)) return; } // whoever keeps walking at the edge of a pool gets out of it
		Pos = Next; if (!bAir) Rise += WasY - Pos.Y;
		Rise = Clamp(Rise, -.6, .45) * std::exp(-Dt * 14); // the eyes come after a kerb softly, up to the .55 a step may be high

		// Steps, by how far one really gets, so that feet never slide.
		Speed = std::hypot(Vel.X, Vel.Z); if (!bAir && bUp && Speed > .15)
		{
			const double Before = Phase; Phase += Speed / std::min(1.75, .4 + .245 * Speed) * Dt; if (std::floor(Phase) != std::floor(Before)) { bLeftNext = !bLeftNext; Heard.push_back({Beneath(), Clamp(.25 + Speed * .14, .2, 1) * Mix(1, .4, Low), bLeftNext, false}); }
		}
		else Phase += (std::round(Phase) - Phase) * (1 - std::exp(-Dt * 6)); // standing, both feet come down
		Gait += ((bAir || !bUp ? 0 : Speed) - Gait) * (1 - std::exp(-Dt * 8)); // the head's swing comes and goes softly, also when a wall stops one dead
		// Hips follow the way one goes, or the eyes once they have turned far enough.
		const double Turned = Near(Yaw, Body), To_ = Speed > .3 && bUp ? Near(YawOf({Vel.X * (In.Along < -.1 ? -1 : 1), 0, Vel.Z * (In.Along < -.1 ? -1 : 1)}), Yaw) : 0, Goal = Speed > .3 ? Yaw + Clamp(To_, -.9, .9) * .8 : std::abs(Turned) > .9 ? Yaw : Body; Body += Near(Goal, Body) * (1 - std::exp(-Dt * (Speed > .3 ? 9 : 4))); Body = std::remainder(Body, 2 * Pi);
		Bank += (Clamp(-In.TurnBy / Dt * Speed * .0016, -.035, .035) - Bank) * (1 - std::exp(-Dt * 6));
	}

	Gaze Walker::Eyes(double Sway) const
	{
		const double H = (Tall - Eye) * Mix(1, .6, Low), Quick = Clamp(Gait / 5.4, 0, 1), Going = Clamp(Gait / 1.2, 0, 1); const Vec Fwd = Facing(Yaw), Right{-Fwd.Z, 0, Fwd.X}; Gaze G{Pos, Yaw, Pitch, 0};
		if (State == Doing::Sitting)
		{
			if (!Seat) return G;
			const Vec Ahead = CarFwd * std::cos(Head) - CarRight * std::sin(Head), Beside = CarRight * std::cos(Head) + CarFwd * std::sin(Head), D = Ahead * std::cos(Nod) + CarUp * std::sin(Nod); G.At = SeatEye + (CarRight * Pull.X + CarUp * Pull.Y + CarFwd * Pull.Z) * Sway - CarRight * (std::sin(Clamp(Head, -1.57, 1.57)) * .05) + CarFwd * (.06 * std::abs(std::sin(Head * .5))); // turning the head moves the eyes round the neck
			G.Yaw = YawOf(D); G.Pitch = std::asin(Clamp(D.Y, -1, 1)); G.Roll = -std::asin(Clamp(Beside.Y, -1, 1)); return G;
		}
		const Vec Up{0, 1, 0}; if (State == Doing::GettingOut)
		{
			// Feet out, forward over the knees, up, and a last look at the roof line: the head goes down before it comes up, clear of the door's frame.
			const double T = std::max(0., Go), A = Ease(T / .8), B = Ease((T - .25) / 1.05), Lean = Ease(Since / .3) * (1 - Ease(T / .5)); const Vec Stand = Pos + Up * H, Out = Stand - SeatEye; G.At = {SeatEye.X + Out.X * (.42 * A + .58 * B), SeatEye.Y + Out.Y * B - .10 * std::sin(Pi * Clamp(T / .95, 0, 1)) * Sway, SeatEye.Z + Out.Z * (.42 * A + .58 * B)}; G.At += CarRight * (Side * .05 * Lean); G.Pitch = Pitch - .16 * std::sin(Pi * Clamp(T / 1.3, 0, 1)) * Sway; G.Roll = Side * (.05 * Lean + .07 * std::sin(Pi * Clamp(T / 1.2, 0, 1)) * Sway); return G;
		}
		if (State == Doing::GettingIn)
		{
			if (Go < 0) { const double K = 1 - Ease(Since / .3); G.At = Pos + Up * (H - .06 * Ease(Since / std::max(.2, Reach))) + Slip * K; G.Roll = SlipRoll * K; return G; } // out of the last step without a jerk
			// Round the back edge of the door to the doorway, down below the roof line, and across into the seat: one bow through all three.
			const double T = Go / 1.7, K = Ease(T * 1.05), D = Ease(T * 1.18); const Vec Head_ = Pos + Up * (H - .06), Way_ = Stand_ + Up * (H - .55); const double A = (1 - K) * (1 - K), B = 2 * K * (1 - K), E = K * K; G.At = {From.X * A + Way_.X * B + SeatEye.X * E, Mix(Head_.Y, SeatEye.Y, D) - .05 * std::sin(Pi * Clamp(T, 0, 1)) * Sway, From.Z * A + Way_.Z * B + SeatEye.Z * E}; G.Roll = -Side * .06 * std::sin(Pi * Clamp(T * 1.1, 0, 1)) * Sway; return G;
		}
		// The head rises over the standing leg and sinks between two steps, leans a little over that leg, and breathes when standing.
		const double Vert = Mix(.017, .036, Quick) * Going, Sideways = Mix(.012, .008, Quick) * Going, Breath = std::sin(Idle * 1.5) * .0035 * (1 - Going);
		G.At = Pos + Up * (H + Rise + (-std::cos(Phase * 2 * Pi) * Vert + Breath) * Sway + Clamp(Dip, -.5, .1)) + Right * (std::sin(Phase * Pi) * Sideways * Sway) + Fwd * (Low * .12); G.Roll = (std::sin(Phase * Pi) * -.0045 * Going + Bank) * Sway; G.Pitch = Clamp(Pitch + (std::cos(Phase * 2 * Pi) * .0035 * Going + std::sin(Idle * .9) * .0012) * Sway, -1.5, 1.5);
		if (State == Doing::Fallen) { const double Down = Ease(Since / .6) * (1 - Ease((Since - Fallen + .8) / .8)); G.At.Y -= (H + Clamp(Dip, -.5, .1)) * .78 * Down; G.Roll += .7 * Down; G.Pitch = Mix(G.Pitch, .25, Down); }
		if (State == Doing::Vaulting) { const double S = std::sin(Pi * Clamp(Since / .8, 0, 1)); G.At.Y -= .28 * S; G.Pitch -= .22 * S * Sway; G.Roll += .08 * S * Sway; }
		return G;
	}

	// ---- Over the network: 20 bytes.
	static uint16_t Small(double X, double Low, double High) { return uint16_t(std::lround(Clamp((X - Low) / (High - Low), 0, 1) * 65535)); } static float Big(uint16_t N, double Low, double High) { return float(Low + N / 65535.0 * (High - Low)); }
	AfootBytes Pack(const Afoot& A)
	{
		AfootBytes B{}; const auto Put16 = [&](size_t At, uint16_t N) { B[At] = uint8_t(N & 255); B[At + 1] = uint8_t(N >> 8); }; const auto Put24 = [&](size_t At, double X) { const uint32_t N = uint32_t(std::lround((Clamp(X, -40000, 40000) + 40000) * 200)); for (size_t I = 0; I < 3; I++) B[At + I] = uint8_t(N >> (8 * I)); }; // half a centimetre in 80 km
		Put24(0, double(A.X)); Put24(3, double(A.Y)); Put24(6, double(A.Z)); Put16(9, Small(std::remainder(double(A.Yaw), 2 * Pi), -Pi, Pi)); Put16(11, Small(std::remainder(double(A.Body), 2 * Pi), -Pi, Pi)); B[13] = uint8_t(std::lround(Clamp(double(A.Pitch) / Pi + .5, 0, 1) * 255)); Put16(14, uint16_t(std::lround(std::fmod(double(A.Phase), 2) * 32768) & 65535)); B[16] = uint8_t(std::lround(Clamp(double(A.Speed), 0, 10) * 25.5)); B[17] = uint8_t(std::lround(Clamp(double(A.Low), 0, 1) * 255)); B[18] = uint8_t(uint8_t(A.What) | (A.Hand & 15) << 4); B[19] = uint8_t((A.Ride & 31) | (A.Seat & 3) << 5); return B;
	}
	Afoot Unpack(const AfootBytes& B)
	{
		Afoot A; const auto Get16 = [&](size_t At) { return uint16_t(B[At] | B[At + 1] << 8); }; const auto Get24 = [&](size_t At) { return float((uint32_t(B[At]) | uint32_t(B[At + 1]) << 8 | uint32_t(B[At + 2]) << 16) / 200.0 - 40000); }; A.X = Get24(0); A.Y = Get24(3); A.Z = Get24(6); A.Yaw = Big(Get16(9), -Pi, Pi); A.Body = Big(Get16(11), -Pi, Pi); A.Pitch = float((B[13] / 255.0 - .5) * Pi); A.Phase = float(Get16(14) / 32768.0); A.Speed = float(B[16] / 25.5); A.Low = float(B[17] / 255.0); A.What = Doing(std::min<int>(B[18] & 15, int(Doing::AtTable))); A.Hand = uint8_t(B[18] >> 4); A.Ride = B[19] & 31; A.Seat = B[19] >> 5 & 3; return A;
	}
	Afoot Between(const Afoot& A, const Afoot& B, double T)
	{
		if (std::abs(A.X - B.X) + std::abs(A.Z - B.Z) > 12) return B; // put somewhere else
		Afoot O = T < .5 ? A : B; const auto L = [T](float X, float Y) { return float(Mix(double(X), double(Y), T)); }; const auto R = [T](float X, float Y) { return float(double(X) + Near(double(Y), double(X)) * T); }; O.X = L(A.X, B.X); O.Y = L(A.Y, B.Y); O.Z = L(A.Z, B.Z); O.Yaw = R(A.Yaw, B.Yaw); O.Body = R(A.Body, B.Body); O.Pitch = L(A.Pitch, B.Pitch); O.Speed = L(A.Speed, B.Speed); O.Low = L(A.Low, B.Low);
		O.Phase = float(std::fmod(double(A.Phase) + std::fmod(double(B.Phase) - double(A.Phase) + 2, 2) * T, 2)); return O;
	}
}
