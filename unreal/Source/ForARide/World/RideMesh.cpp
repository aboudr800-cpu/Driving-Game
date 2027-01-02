#include "World/RideMesh.h"
#include <algorithm>
#include <cstring>

namespace Ride
{
	static constexpr double Under = .035, Tuck = -.35, Verge = 1.2, Bin = 16, Far = 200;
	static int64_t Key(int64_t I, int64_t J) { return (I + 0x40000000) << 32 | (J + 0x40000000); }
	static int64_t Floor(double V, double S) { return int64_t(std::floor(V / S)); }
	enum { Bare, SteelRail, StoneWall, Rock, BoreWall, Parapet, Open, Join }; // what stands beside the road, as in canyon.js

	static double Hash(int64_t X, int64_t Z) { uint64_t H = uint64_t(X) * 0x9E3779B97F4A7C15ull ^ uint64_t(Z) * 0xC2B2AE3D27D4EB4Full; H ^= H >> 29; H *= 0xBF58476D1CE4E5B9ull; H ^= H >> 32; return double(H >> 11) / 9007199254740992.0; }
	static double Grain(double X, double Z) { const double I = std::floor(X), J = std::floor(Z); double A = X - I, B = Z - J; A = A * A * (3 - 2 * A); B = B * B * (3 - 2 * B); const int64_t P = int64_t(I), Q = int64_t(J); return Mix(Mix(Hash(P, Q), Hash(P + 1, Q), A), Mix(Hash(P, Q + 1), Hash(P + 1, Q + 1), A), B); }

	double RideMesh::Paved(int I, double Side) const
	{
		const RoadPoint& P = Map.Points()[size_t(I)];
		return Map.DivideAt(I) > 0 ? double(Side < 0 ? P.Left : P.Right) + .5 : P.Kind == RoadKind::Tunnel ? 7.75 : double(P.Half) + (P.Kind == RoadKind::Bridge ? .6 : 0);
	}

	RideMesh::RideMesh(const RideMap& M) : Map(M)
	{
		if (M.DragLine()) for (size_t L = 0; L < M.Lines().size(); L++) { const RoadPoint &A = M.Points()[size_t(M.Lines()[L].From + M.Lines()[L].Count / 2)], &B = M.Points()[size_t(M.LapLine())]; const double Dx = A.X - M.DragLine()->X, Dz = A.Z - M.DragLine()->Z, Yaw = M.DragLine()->Yaw; if (std::abs(Dx * std::cos(Yaw) - Dz * std::sin(Yaw)) < 1) StripLine = int(L); else if (!M.Lines()[L].bLoop && std::hypot(A.X - B.X, A.Z - B.Z) < 90) PitLine = int(L); }
		const auto& P = M.Points(); LineOf.assign(P.size(), 0);
		for (size_t L = 0; L < M.Lines().size(); L++) { const RoadLine& R = M.Lines()[L]; for (int I = R.From; I < R.From + R.Count; I++) { LineOf[size_t(I)] = int(L); if (R.bLoop || I < R.From + R.Count - 1) Segments.push_back(I); Broad = std::max(Broad, std::max(Paved(I, -1), Paved(I, 1))); } }
		for (int S : Segments)
		{
			const RoadPoint &A = P[size_t(S)], &B = P[size_t(M.StepAlong(S, 1))]; const double R = Broad + (M.DivideAt(S) > 0 ? 14 : 3);
			for (int64_t I = Floor(double(std::min(A.X, B.X)) - R, Bin); I <= Floor(double(std::max(A.X, B.X)) + R, Bin); I++) for (int64_t J = Floor(double(std::min(A.Z, B.Z)) - R, Bin); J <= Floor(double(std::max(A.Z, B.Z)) + R, Bin); J++) Close[Key(I, J)].push_back(S);
			Starts[Key(Floor(A.X, Cell), Floor(A.Z, Cell))].push_back(S);
		}
		for (int S : Segments) if (P[size_t(S)].Kind == RoadKind::Tunnel) for (int By : {-1, 1})
		{
			const int N = M.StepAlong(S, By), At = By < 0 ? S : N; if (N == S || P[size_t(N)].Kind == RoadKind::Tunnel) continue; // the road runs on from here outside, By steps at a time
			const RoadPoint& A = P[size_t(At)]; const Mouth Mo{double(A.X), double(A.Z), double(A.Dx) * By, double(A.Dz) * By, double(A.Y), double(std::max(A.Left, A.Right))}; for (int64_t I = -1; I <= 1; I++) for (int64_t J = -1; J <= 1; J++) Mouths[Key(Floor(A.X, Bin) + I, Floor(A.Z, Bin) + J)].push_back(Mo);
		}
		const int64_t W = int64_t(std::ceil((Far + Broad + 8) / Cell)); for (size_t I = 0; I < P.size(); I++) for (int64_t U = -W; U <= W; U++) for (int64_t V = -W; V <= W; V++) Wide[Key(Floor(P[I].X, Cell) + U, Floor(P[I].Z, Cell) + V)].push_back(int(I));
	}

	bool RideMesh::HasRoad(int I, int J) const { return Starts.count(Key(I, J)) != 0; }
	void RideMesh::Range(int& From, int& To) const { To = int(std::ceil(Map.Size() / 2 / Cell)); From = -To; }

	Beside RideMesh::One(int S, double X, double Z) const
	{
		const auto& P = Map.Points(); const int N = Map.StepAlong(S, 1); const RoadPoint &A = P[size_t(S)], &B = P[size_t(N)]; const RoadLine& R = Map.Lines()[size_t(LineOf[size_t(S)])];
		const double Ex = double(B.X) - A.X, Ez = double(B.Z) - A.Z, L = Ex * Ex + Ez * Ez, F = ((X - A.X) * Ex + (Z - A.Z) * Ez) / L, T = Clamp(F, 0, 1);
		double Dx = Mix(A.Dx, B.Dx, T), Dz = Mix(A.Dz, B.Dz, T); const double D = std::hypot(Dx, Dz); Dx /= D; Dz /= D; Beside Q; const double Qx = X - A.X - Ex * T, Qz = Z - A.Z - Ez * T;
		Q.Segment = S; Q.Line = LineOf[size_t(S)]; Q.Kind = A.Kind; Q.Lat = -Qx * Dz + Qz * Dx; Q.Flat = Mix(A.Y, B.Y, T) + Q.Lat * Mix(A.Bank, B.Bank, T); Q.Outside = std::abs(Q.Lat) - Paved(S, Q.Lat);
		if (!R.bLoop && ((F < 0 && S == R.From) || (F > 1 && N == R.From + R.Count - 1))) Q.Outside = std::max(Q.Outside, std::abs(F - T) * std::sqrt(L) - 1); // the asphalt runs on for a metre past its last point
		return Q;
	}

	Beside RideMesh::At(double X, double Z, int NotLine, Which Want, double Level) const
	{
		Beside Best; const auto L = Close.find(Key(Floor(X, Bin), Floor(Z, Bin))); if (L == Close.end()) return Best;
		const auto& P = Map.Points(); int Line = -1, Seg = -1; double Least = 1e18; // of each road the closest piece, of those the one whose asphalt is closest
		const auto Take = [&] { if (Seg < 0) return; const Beside Q = One(Seg, X, Z); if (Q.Outside < Best.Outside && (Want == Which::Any || (Q.Kind == RoadKind::Bridge) == (Want == Which::Bridges)) && !(std::abs(Q.Flat - Level) > 2.5)) Best = Q; };
		for (int S : L->second)
		{
			if (LineOf[size_t(S)] == NotLine) continue;
			if (LineOf[size_t(S)] != Line) { Take(); Line = LineOf[size_t(S)]; Seg = -1; Least = 1e18; }
			const RoadPoint &A = P[size_t(S)], &B = P[size_t(Map.StepAlong(S, 1))]; const double Ex = double(B.X) - A.X, Ez = double(B.Z) - A.Z, T = Clamp(((X - A.X) * Ex + (Z - A.Z) * Ez) / (Ex * Ex + Ez * Ez), 0, 1), Dx = X - A.X - Ex * T, Dz = Z - A.Z - Ez * T, D = Dx * Dx + Dz * Dz; if (D < Least) { Least = D; Seg = S; }
		}
		Take(); return Best;
	}

	double RideMesh::Rim(const Pad& P, double X, double Z) const
	{
		return Map.Yard(P, X, Z);
	}
	double RideMesh::ToYard(double X, double Z) const { double Best = 1e9; for (const Pad& P : Map.Pads()) if (P.bRound) Best = std::min(Best, Rim(P, X, Z)); return Best; }

	double RideMesh::YardAt(double X, double Z, const Pad** Found) const
	{
		double Best = 1e9; for (const Pad& P : Map.Pads())
		{
			double D = Rim(P, X, Z); if (P.bRound && std::abs(D) < 2 * Flare) if (const Beside Q = At(X, Z, -1, Which::NoBridge); Q.Kind == RoadKind::Ground) D = Joined(D, Q.Outside);
			if (D < Best) { Best = D; if (Found) *Found = &P; }
		}
		return Best;
	}

	static double Apex(const RideMap& M) { return M.Divide() > 0 ? 8.6 : 7.2; } // how high a tunnel's lining is inside
	static constexpr double Shell = .7;                                        // and how much there is above it before the hill may begin

	// The highway's land breaks off in steps where bridges and tunnels begin. Out of the wheels' reach it is drawn smoother.
	double RideMesh::Natural(double X, double Z, double Outside) const
	{
		const double H = Map.Land(X, Z); if (!(Map.Divide() > 0) || Outside < 1.5) return H;
		const double From = Mouths.count(Key(Floor(X, Bin), Floor(Z, Bin))) ? 7 : 1.5; // a tunnel's front needs the hill close behind it
		double Sum = H; for (int K = 0; K < 12; K++) { const double R = K % 2 ? 5 : 2.5, A = K * Pi / 6; Sum += Map.Land(X + std::cos(A) * R, Z + std::sin(A) * R); } return Mix(H, Sum / 13, Smooth(From, From + 5, Outside));
	}

	double RideMesh::Ground(double X, double Z) const
	{
		const Pad* P = nullptr; double Yard = YardAt(X, Z, &P); const Beside Q = At(X, Z, -1, Which::NoBridge), Up = At(X, Z, -1, Which::Bridges); double H = Natural(X, Z, std::min(Q.Outside, Up.Outside)); double Flat = !P ? 0 : P->bRound && Q.Kind == RoadKind::Ground && Q.Outside < 2 * Flare ? YardLevel(Rim(*P, X, Z), Q.Outside, P->Height, Q.Flat) : P->Height;
		double On; if (const Mouth* M = MouthAt(X, Z, On); M && On > -.1) H = std::min(H, M->Y + .05); // the hill does not stand in a tunnel's opening
		 if (Up.Outside < 1) H = std::min(H, Up.Flat - .6 - 1.2 * Smooth(1, 0, Up.Outside));
		if (Q.Outside > 8 && Map.Town().At(X, Z)) H -= .4 * Smooth(8, 10, Q.Outside);
		const CornerSpot C = Map.CornerAt(X, Z); if (C.Out < Yard) { Yard = C.Out; Flat = C.Flat; } // the paving between two roads that meet
		if (Yard <= 0) H = Q.Kind == RoadKind::Ground && Q.Outside < .3 ? Mix(Q.Flat, Flat, Smooth(0, .3, Q.Outside)) : Flat; else if (Yard < .6) H = Mix(Flat, H, Smooth(0, .6, Yard));
		if (Q.Kind == RoadKind::Ground && Q.Outside < Verge) { const double Low = Q.Flat - Under * (Yard <= 0 ? Smooth(0, -.3, Q.Outside) : Smooth(.5, 0, Q.Outside)); if (Q.Outside > 0 && Q.Outside < KerbWide - .08 && Map.TrackAt(Q.Segment) && Map.Lay(Map.Road(X, Z)).Kerb > .05) return std::min(Low - .05, H); return Q.Outside <= 0 ? Low : Yard <= 0 ? H : Mix(Low, H, Smooth(0, Verge, Q.Outside)); }
		return H;
	}

	// The tunnel's end this place is right in front of (On above 0) or just inside of.
	const RideMesh::Mouth* RideMesh::MouthAt(double X, double Z, double& On) const
	{
		if (const auto L = Mouths.find(Key(Floor(X, Bin), Floor(Z, Bin))); L != Mouths.end()) for (const Mouth& M : L->second) { const double Dx = X - M.X, Dz = Z - M.Z; On = Dx * M.Dx + Dz * M.Dz; if (On > -1.5 && On < 3 && std::abs(Dx * M.Dz - Dz * M.Dx) < M.Half + 1.5) return &M; }
		return nullptr;
	}

	bool RideMesh::Hole(double X, double Z) const
	{
		double On; if (MouthAt(X, Z, On) && On <= 0) return true;
		const Beside Q = At(X, Z, -1, Which::NoBridge); if (Q.Kind == RoadKind::Ground) return Q.Outside < Tuck;
		return Q.Outside < .3 && Map.Land(X, Z) < Q.Flat + Apex(Map) + Shell;
	}

	double RideMesh::ToRoad(double X, double Z, double Most) const
	{
		double D = Most + Broad; D *= D; const auto L = Wide.find(Key(Floor(X, Cell), Floor(Z, Cell))); if (L != Wide.end()) for (int I : L->second) { const RoadPoint& P = Map.Points()[size_t(I)]; const double Dx = X - P.X, Dz = Z - P.Z; D = std::min(D, Dx * Dx + Dz * Dz); }
		return std::min({std::max(0.0, std::sqrt(D) - Broad), std::abs(PavedAt(X, Z)), Most});
	}

	// The land is cut finer the closer it is to the road. This depends on the place alone, never on the cell, so cells always meet.
	bool RideMesh::Split(int64_t X, int64_t Z, int64_t S) const
	{
		if (S > 32) return true;
		if (S <= 2) return false;
		const double M = double(S) / 4, D = ToRoad((double(X) + double(S) / 2) / 4, (double(Z) + double(S) / 2) / 4, Far) - M * .71; return D < (S > 16 ? 190.0 : S > 8 ? 64.0 : S > 4 ? 20.0 : 3.5);
	}

	// The corners along one side of a square, where the land on its other side is cut finer.
	void RideMesh::Side(std::vector<V2>& P, int64_t X, int64_t Z, int64_t Dx, int64_t Dz, int64_t Nx, int64_t Nz, int64_t S) const
	{
		if (S > 2 && Split(std::min({X, X + Dx * S, X + Nx * S, X + (Dx + Nx) * S}), std::min({Z, Z + Dz * S, Z + Nz * S, Z + (Dz + Nz) * S}), S)) { const int64_t H = S / 2; Side(P, X, Z, Dx, Dz, Nx, Nz, H); Side(P, X + Dx * H, Z + Dz * H, Dx, Dz, Nx, Nz, H); return; }
		P.push_back({double(X) / 4, double(Z) / 4});
	}
	std::vector<RideMesh::V2> RideMesh::Around(int64_t X, int64_t Z, int64_t S) const { std::vector<V2> P; Side(P, X, Z, 1, 0, 0, -1, S); Side(P, X + S, Z, 0, 1, 1, 0, S); Side(P, X + S, Z + S, -1, 0, 0, 1, S); Side(P, X, Z + S, 0, -1, -1, 0, S); return P; }

	double RideMesh::Drawn(double X, double Z) const
	{
		if (const double Edge = At(X, Z, -1, Which::NoBridge).Outside; Edge < 1 || std::abs(PavedAt(X, Z)) < 1) return Ground(X, Z); // so fine here that it makes no difference
		int64_t S = 32, I = Floor(X * 4, 32) * 32, J = Floor(Z * 4, 32) * 32; while (Split(I, J, S)) { S /= 2; if (X * 4 >= double(I + S)) I += S; if (Z * 4 >= double(J + S)) J += S; }
		const std::vector<V2> P = Around(I, J, S); const V2 C{double(2 * I + S) / 8, double(2 * J + S) / 8}; const auto Try = [&](const V2& A, const V2& B, const V2& D, double& H) { const double Bx = B.X - A.X, Bz = B.Z - A.Z, Dx = D.X - A.X, Dz = D.Z - A.Z, Q = Bx * Dz - Bz * Dx, U = ((X - A.X) * Dz - (Z - A.Z) * Dx) / Q, V = (Bx * (Z - A.Z) - Bz * (X - A.X)) / Q; if (U < -1e-9 || V < -1e-9 || U + V > 1 + 1e-9) return false; H = Ground(A.X, A.Z) * (1 - U - V) + Ground(B.X, B.Z) * U + Ground(D.X, D.Z) * V; return true; };
		double H = 0; if (P.size() == 4) { if (Try(P[0], P[1], P[2], H) || Try(P[0], P[2], P[3], H)) return H; } else for (size_t K = 0; K < P.size(); K++) if (Try(C, P[K], P[(K + 1) % P.size()], H)) return H;
		return Ground(X, Z);
	}

	RideMesh::Row RideMesh::RowAt(int S, double T) const
	{
		if (T >= 1) { const int N = Map.StepAlong(S, 1); const RoadLine& R = Map.Lines()[size_t(LineOf[size_t(S)])]; if (R.bLoop || N < R.From + R.Count - 1) { Row Q = RowAt(N, 0); Q.Along = (S - R.From + 1) * double(R.Gap); return Q; } }
		const auto& P = Map.Points(); const RoadLine& R = Map.Lines()[size_t(LineOf[size_t(S)])]; const RoadPoint &A = P[size_t(S)], &B = P[size_t(Map.StepAlong(S, 1))]; double Dx = Mix(A.Dx, B.Dx, T), Dz = Mix(A.Dz, B.Dz, T); const double D = std::hypot(Dx, Dz); Dx /= D; Dz /= D;
		return {Mix(A.X, B.X, T), Mix(A.Y, B.Y, T), Mix(A.Z, B.Z, T), -Dz, Dx, Mix(A.Bank, B.Bank, T), Mix(A.Left, B.Left, T), Mix(A.Right, B.Right, T), (S - R.From + T) * double(R.Gap)};
	}

	struct RideMesh::Maker
	{
		const RideMesh& Me; CellMesh& Out; const RideMap& Map;
		struct Spot { Vec P; double U, V; };
		std::array<std::unordered_map<int64_t, uint32_t>, 4> Seen;
		Maker(const RideMesh& M, CellMesh& O) : Me(M), Out(O), Map(M.Map) {}
		MeshPart& Part(Skin S) { return Out.Parts[size_t(S)]; }
		static MeshPoint Make(const Vec& P, const Vec& N, double U, double V, double E) { return {float(P.X), float(P.Y), float(P.Z), float(N.X), float(N.Y), float(N.Z), float(U), float(V), float(E)}; }

		// ---- the land
		uint32_t Lay(Skin S, const V2& P0)
		{
			auto& Known = Seen[S == Skin::Land ? 0 : S == Skin::Paving ? 1 : S == Skin::Asphalt ? 2 : 3]; const float X = float(P0.X), Z = float(P0.Z); const V2 P{double(X), double(Z)}; int32_t A, B; static_assert(sizeof A == sizeof X); std::memcpy(&A, &X, 4); std::memcpy(&B, &Z, 4); const int64_t K = int64_t(uint64_t(uint32_t(A)) << 32 | uint32_t(B));
			MeshPart& M = Part(S); const auto [It, bNew] = Known.try_emplace(K, uint32_t(M.Points.size())); if (!bNew) return It->second;
			const double E = .4, H = Me.Ground(P.X, P.Z), Hx = Me.Ground(P.X + E, P.Z) - Me.Ground(P.X - E, P.Z), Hz = Me.Ground(P.X, P.Z + E) - Me.Ground(P.X, P.Z - E);
			M.Points.push_back(Make({P.X, H, P.Z}, Vec{-Hx / (2 * E), 1, -Hz / (2 * E)}.Unit(), P.X, P.Z, std::min({60.0, Me.At(P.X, P.Z).Outside, std::max(Me.ToRoad(P.X, P.Z, 60), 3.0)}))); if (S == Skin::Paving) M.Points.back().Edge = float(std::max(-60.0, Me.YardAt(P.X, P.Z))); if (S == Skin::Asphalt || S == Skin::White) { const CornerSpot C = Map.CornerAt(P.X, P.Z); MeshPoint& Q = M.Points.back(); const RoadPoint& At_ = Map.Points()[size_t(Map.Lines()[size_t(std::max(C.Main, 0))].From)]; Q.U = float(C.Lat); Q.V = float(C.Along); Q.Edge = S == Skin::White ? 0.f : float(C.Out); Q.Way = Map.Lines()[size_t(std::max(C.Main, 0))].bDivided ? -1.f : At_.Half * .52f; } /* a corner goes on as the road that runs through */ return It->second; // dust gathers along the rim
		}
		void Fan(Skin S, const std::vector<V2>& P) { for (size_t K = 2; K < P.size(); K++) { const uint32_t A = Lay(S, P[0]), B = Lay(S, P[K - 1]), C = Lay(S, P[K]); if (A != B && B != C && A != C) Part(S).Corners.insert(Part(S).Corners.end(), {A, C, B}); } } // P goes from x to z, which is clockwise seen from above
		// Cuts a piece in two where Is changes. Where that is on an edge depends on the edge alone, so both neighbours find the same place.
		template <class F> static void Cut(const std::vector<V2>& P, const F& Is, std::vector<V2>& In, std::vector<V2>& Rest)
		{
			In.clear(); Rest.clear(); for (size_t K = 0; K < P.size(); K++)
			{
				const V2 &A = P[K], &B = P[(K + 1) % P.size()]; const bool bA = Is(A), bB = Is(B); (bA ? In : Rest).push_back(A); if (bA == bB) continue;
				const bool bTurn = A.X != B.X ? A.X > B.X : A.Z > B.Z; V2 L = bTurn ? B : A, R = bTurn ? A : B; const V2 Lo = L, Hi = R; const bool bL = bTurn ? bB : bA; double U = 0, W = 1;
				for (int N = 0; N < 26; N++) { const double M = (U + W) / 2; if (Is({Mix(Lo.X, Hi.X, M), Mix(Lo.Z, Hi.Z, M)}) == bL) U = M; else W = M; }
				const V2 C{Mix(Lo.X, Hi.X, (U + W) / 2), Mix(Lo.Z, Hi.Z, (U + W) / 2)}; In.push_back(C); Rest.push_back(C);
			}
		}
		void Piece(const V2& A, const V2& B, const V2& C, bool bPlain)
		{
			std::vector<V2> T{A, B, C}; if (bPlain) { Fan(Me.YardAt((A.X + B.X + C.X) / 3, (A.Z + B.Z + C.Z) / 3) < 0 ? Skin::Paving : Skin::Land, T); return; } // far from every edge: all land, or the middle of a yard
			std::vector<V2> Gone, Kept, On, Off, Yard, Wild; Cut(T, [&](const V2& P) { return Me.Hole(P.X, P.Z); }, Gone, Kept); if (Kept.size() < 3) return;
			Cut(Kept, [&](const V2& P) { const Beside Q = Me.At(P.X, P.Z, -1, Which::NoBridge); return Q.Kind == RoadKind::Ground && Q.Outside < 0; }, On, Off); // the strip that goes under the asphalt ends exactly at its edge
			for (const auto& Q : {On, Off}) if (Q.size() > 2) { Cut(Q, [&](const V2& P) { return Me.YardAt(P.X, P.Z) < 0; }, Yard, Wild); if (Yard.size() > 2) Fan(Skin::Paving, Yard); if (Wild.size() > 2) { const std::vector<V2> Rest = Wild; Cut(Rest, [&](const V2& Q_) { return Me.Map.CornerAt(Q_.X, Q_.Z).Out < 0; }, Yard, Wild); if (Wild.size() > 2) Fan(Skin::Land, Wild); if (Yard.size() < 3) continue;
				const bool bLine = !Me.Map.CornerAt((A.X + B.X + C.X) / 3, (A.Z + B.Z + C.Z) / 3).bRamp; if (!bLine) { Fan(Skin::Asphalt, Yard); continue; } std::vector<V2> In, Rim, Line, Out_; // the white line along the edge goes round the corner
				Cut(Yard, [&](const V2& Q_) { return Me.Map.CornerAt(Q_.X, Q_.Z).Out < -.41; }, In, Rim); if (In.size() > 2) Fan(Skin::Asphalt, In); if (Rim.size() < 3) continue; Cut(Rim, [&](const V2& Q_) { return Me.Map.CornerAt(Q_.X, Q_.Z).Out < -.29; }, Line, Out_); if (Line.size() > 2) Fan(Skin::White, Line); if (Out_.size() > 2) Fan(Skin::Asphalt, Out_); } }
		}
		void Square(int64_t X, int64_t Z, int64_t S)
		{
			if (Me.Split(X, Z, S)) { const int64_t H = S / 2; Square(X, Z, H); Square(X + H, Z, H); Square(X, Z + H, H); Square(X + H, Z + H, H); return; }
			const std::vector<V2> P = Me.Around(X, Z, S);
			const V2 C{double(2 * X + S) / 8, double(2 * Z + S) / 8}; const bool bPlain = Me.ToRoad(C.X, C.Z, Far) > double(S) / 4 + 2; // well away from every edge of asphalt or paving
			if (P.size() == 4) { Piece(P[0], P[1], P[2], bPlain); Piece(P[0], P[2], P[3], bPlain); } else for (size_t K = 0; K < P.size(); K++) Piece(C, P[K], P[(K + 1) % P.size()], bPlain);
		}

		// ---- anything built: faces of their own, lit flat
		void Quad(Skin S, const Spot& A, const Spot& B, const Spot& C, const Spot& D) { Tri(S, A, B, C); Tri(S, A, C, D); }
		void Tri(Skin S, const Spot& A, const Spot& B, const Spot& C) { const Vec N = Cross(B.P - A.P, C.P - A.P); const double L = std::sqrt(Dot(N, N)); if (L < 1e-7) return; MeshPart& M = Part(S); const uint32_t K = uint32_t(M.Points.size()); for (const Spot* P : {&A, &B, &C}) M.Points.push_back(Make(P->P, N * (1 / L), P->U, P->V, 0)); M.Corners.insert(M.Corners.end(), {K, K + 1, K + 2}); }
		static Vec Cross(const Vec& A, const Vec& B) { return {A.Y * B.Z - A.Z * B.Y, A.Z * B.X - A.X * B.Z, A.X * B.Y - A.Y * B.X}; }
		static double Dot(const Vec& A, const Vec& B) { return A.X * B.X + A.Y * B.Y + A.Z * B.Z; }
		static Vec From(const Row& R, double Lat, double Up) { return {R.X + R.Rx * Lat, R.Y + Lat * R.Bank + Up, R.Z + R.Rz * Lat}; }
		// A profile, given as (metres to the right, metres up), drawn out from one row to the next. Its outside is on the left of the way its points go, seen looking along the road.
		void Draw(Skin S, const Row& A, const Row& B, const std::vector<std::array<double, 2>>& P, const std::vector<std::array<double, 2>>& Q)
		{
			double U = 0; for (size_t K = 0; K + 1 < P.size(); K++) { const double W = U + std::hypot(P[K + 1][0] - P[K][0], P[K + 1][1] - P[K][1]); Quad(S, {From(A, P[K][0], P[K][1]), U, A.Along}, {From(A, P[K + 1][0], P[K + 1][1]), W, A.Along}, {From(B, Q[K + 1][0], Q[K + 1][1]), W, B.Along}, {From(B, Q[K][0], Q[K][1]), U, B.Along}); U = W; }
		}
		void Cap(Skin S, const Row& R, const std::vector<std::array<double, 2>>& P, bool bFront) // closes the end of a profile that bulges outwards
		{
			for (size_t K = 2; K < P.size(); K++) { const Spot A{From(R, P[0][0], P[0][1]), P[0][0], P[0][1]}, B{From(R, P[K - 1][0], P[K - 1][1]), P[K - 1][0], P[K - 1][1]}, C{From(R, P[K][0], P[K][1]), P[K][0], P[K][1]}; if (bFront) Tri(S, A, C, B); else Tri(S, A, B, C); }
		}

		// ---- the road
		// Nanite's own rasterizer now and then leaves out a whole row of pixels where thin pieces meet, and the sky shone through the road in white lines. A second, coarse layer lies just under it, its joints between those of the first.
		void Bed(int S, bool bLast, double L, double W)
		{
			constexpr double Shift = .06, Deep = .02, In = .2; const RoadLine& R = Map.Lines()[size_t(Me.LineOf[size_t(S)])]; const Row A = Me.RowAt(S, S == R.From && !R.bLoop ? 0 : Shift), B = bLast ? Me.RowAt(S, 1) : Me.RowAt(Map.StepAlong(S, 1), Shift); const double Along = bLast ? B.Along : A.Along + (1 + (S == R.From && !R.bLoop ? Shift : 0)) * double(R.Gap);
			MeshPart& M = Part(Skin::Asphalt); const uint32_t F = uint32_t(M.Points.size()); const double Lat[] = {-L + In, (W - L) / 2, W - In}; const Vec N = Cross(Vec{A.Rx, A.Bank, A.Rz}, Vec{B.X - A.X, B.Y - A.Y, B.Z - A.Z}).Unit();
			for (const Row* Q : {&A, &B}) for (double X : Lat) M.Points.push_back(Make(From(*Q, X, -Deep), N, X, Q == &A ? A.Along : Along, std::max(X - W, -L - X)));
			for (uint32_t K = 0; K < 2; K++) M.Corners.insert(M.Corners.end(), {F + K, F + K + 1, F + K + 4, F + K, F + K + 4, F + K + 3});
		}

		// The kerbs and gravel beds of a race track, beside the piece of road from S. What the wheels feel is RideMap::Sample, which has the same shapes.
		void Trackside(int S, const std::vector<Row>& Q)
		{
			const TrackSpot &A = *Map.TrackAt(S), &B = *Map.TrackAt(Map.StepAlong(S, 1)); const RoadLine& R = Map.Lines()[size_t(Me.LineOf[size_t(S)])]; const double Half = double(Map.Points()[size_t(S)].Half);
			// One sheet: a row of corners for each row of the road, each corner a place and what the material wants to know. Columns run outwards.
			const auto Sheet = [&](Skin Sk, double Z, const std::vector<std::vector<MeshPoint>>& G)
			{
				MeshPart& M = Part(Sk); const uint32_t F = uint32_t(M.Points.size()), Cn = uint32_t(G[0].size()); const auto At = [&](size_t I, size_t K) { const MeshPoint& P = G[I][K]; return Vec{P.X, P.Y, P.Z}; };
				for (size_t I = 0; I < G.size(); I++) for (size_t K = 0; K < Cn; K++) { MeshPoint P = G[I][K]; const Vec N = Cross(At(I, std::min(K + 1, size_t(Cn) - 1)) - At(I, K ? K - 1 : 0), At(std::min(I + 1, G.size() - 1), K) - At(I ? I - 1 : 0, K)); const double L = std::sqrt(Dot(N, N)); if (L > 1e-9 && Sk != Skin::Gravel) { const Vec U = N * (Z / L); P.Nx = float(U.X); P.Ny = float(U.Y); P.Nz = float(U.Z); } M.Points.push_back(P); }
				for (uint32_t I = 0; I + 1 < G.size(); I++) for (uint32_t K = 0; K + 1 < Cn; K++) { const uint32_t P = F + I * Cn + K; if (Z > 0) M.Corners.insert(M.Corners.end(), {P, P + 1, P + Cn + 1, P, P + Cn + 1, P + Cn}); else M.Corners.insert(M.Corners.end(), {P, P + Cn + 1, P + 1, P, P + Cn, P + Cn + 1}); }
			};
			for (size_t Sd = 0; Sd < 2; Sd++)
			{
				const double Z = Sd ? 1 : -1; const auto F = [&](const Row& Rw) { return std::clamp(Rw.Along / double(R.Gap) - (S - R.From), 0.0, 1.0); };
				if (std::max(A.Kerb[Sd], B.Kerb[Sd]) > .05f)
				{
					std::vector<std::vector<MeshPoint>> G; for (const Row& Rw : Q)
					{
						const double T = F(Rw), K = Mix(A.Kerb[Sd], B.Kerb[Sd], T), Runs = Smooth(3.2, .8, Half - Z * Mix(A.Line, B.Line, T)); auto& Cs = G.emplace_back(); // Runs: how near the line comes
						for (const auto& [Off, Up] : {std::pair{-.02, -.03}, {.0, .0}, {.15, 0.}, {.30, 0.}, {.45, 0.}, {.84, 0.}, {KerbWide - .12, 0.}, {KerbWide - .02, 0.}, {KerbWide, -.25}}) { const Vec P = From(Rw, Z * (Half + Off), Up < 0 ? Up : KerbRise(Off, Rw.Along) * K + .002); MeshPoint M = Make(P, {0, 1, 0}, std::max(0.0, Off), Rw.Along, Runs); Cs.push_back(M); }
					}
					Sheet(Skin::Kerb, Z, G);
				}
				if (std::max(A.Bed[Sd], B.Bed[Sd]) > .03f)
				{
					std::vector<std::vector<MeshPoint>> G; const size_t Every = std::max<size_t>(1, (Q.size() - 1) / 2); for (size_t I = 0; I < Q.size(); I += Every)
					{
						const Row& Rw = Q[I]; const double T = F(Rw), W0 = Mix(A.Bed[Sd], B.Bed[Sd], T), To = Mix(A.Far[Sd], B.Far[Sd], T) - Half, Mid = Mix(BedFrom, To, .5), W = std::max(.02, (To - BedFrom) / 2 * W0); auto& Cs = G.emplace_back(); constexpr int Many = 16;
						for (int K = -1; K <= Many + 1; K++)
						{
							const double In = K < 0 || K > Many ? 0 : K == 0 || K == Many ? std::min(.35, W * .5) : std::min(.35, W * .5) + (W - std::min(.35, W * .5)) * (1 - std::abs(K * 2. / Many - 1)), Side = K * 2 < Many ? -1 : 1, Off = Mid + Side * (W - In); const Vec P = From(Rw, Z * (Half + Off), 0); const double E = .4;
							const auto H = [&](double X, double Z_) { return Me.Ground(X, Z_); }; const double Y = H(P.X, P.Z) + (K < 0 || K > Many ? -.06 : BedHigh); MeshPoint M = Make({P.X, Y, P.Z}, Vec{-(H(P.X + E, P.Z) - H(P.X - E, P.Z)) / (2 * E), 1, -(H(P.X, P.Z + E) - H(P.X, P.Z - E)) / (2 * E)}.Unit(), Z * (Half + Off), Rw.Along, In); Cs.push_back(M);
						}
					}
					Sheet(Skin::Gravel, Z, G);
				}
			}
		}

		struct Lane { double Lat; Skin Paint; }; // a strip from here to the next one
		void Asphalt(int S)
		{
			if (!Map.Mixed()) return Strips(S); // where every road is of one sort its material knows how it is driven
			static constexpr std::array Of = {Skin::Asphalt, Skin::White, Skin::Yellow}; std::array<size_t, Of.size()> From_; for (size_t K = 0; K < Of.size(); K++) From_[K] = Part(Of[K]).Points.size();
			Strips(S); const RoadLine& R = Map.Lines()[size_t(Me.LineOf[size_t(S)])]; const float Way = Map.DivideAt(S) > 0 ? -1.f : R.bOneWay ? .02f : Map.Points()[size_t(S)].Half * .52f; for (size_t K = 0; K < Of.size(); K++) for (size_t I = From_[K]; I < Part(Of[K]).Points.size(); I++) Part(Of[K]).Points[I].Way = Way;
		}
		void Strips(int S)
		{
			const RoadPoint& A = Map.Points()[size_t(S)]; const int N = Map.StepAlong(S, 1), Line = Me.LineOf[size_t(S)]; const RoadLine& R = Map.Lines()[size_t(Line)]; const bool bHighway = Map.DivideAt(S) > 0; const double L = Me.Paved(S, -1), W = Me.Paved(S, 1), Half = double(A.Half);
			const TrackSpot *Tr = Map.TrackAt(S), *Tn = Map.TrackAt(N); const bool bTrack = Tr != nullptr, bStrip = Line == Me.StripLine, bPit = Line == Me.PitLine, bKerb = bTrack && Tr->Kerb[0] + Tr->Kerb[1] + Tn->Kerb[0] + Tn->Kerb[1] > .05f;
			const auto Darkness = [&](const Row& Rw) { std::array<double, 2> Rub{}; if (bTrack) { const double F = std::clamp(Rw.Along / double(R.Gap) - (S - R.From), 0.0, 1.0); Rub = {Mix(Tr->Line, Tn->Line, F), Mix(Tr->Rubber, Tn->Rubber, F)}; } else if (bStrip) { double Sum = 0; for (int K = -6; K <= 6; K++) Sum += Map.Sticky(Rw.X + Rw.Rz * K * 1.5, Rw.Z - Rw.Rx * K * 1.5) / 13; Rub = {104.6, std::min(1.0, Sum * 1.1)}; } /* no hard line where the burnout box ends */ return Rub; };
			// Painted across the road: the start and the finish, and the places on the grid. From and To are metres along, Lat and Wide across.
			struct Bar { double From, To, Lat, Wide; }; std::vector<Bar> Bars; if (bTrack || bStrip)
			{
				const double Here = (S - R.From) * double(R.Gap), Long = R.Count * double(R.Gap); const auto Put = [&](double From, double Much, double Lat, double Wide) { if (bTrack) From -= std::floor(From / Long) * Long; if (From + Much > Here && From < Here + double(R.Gap)) Bars.push_back({From, From + Much, Lat, Wide}); };
				if (bTrack) { const double Start = (Map.LapLine() - R.From) * double(R.Gap); Put(Start, .5, 0, Half * 2 - .5); for (int K = 0; K < 12; K++) { const double At = Start - (5 + K * 4) * double(R.Gap) + 2.5, Lat = K % 2 ? 3 : -3; Put(At, .25, Lat, 2.4); for (double Z : {-1.125, 1.125}) Put(At - 1, 1, Lat + Z, .15); } }
				else { const Row Rw = Me.RowAt(S, 0); const Place P = *Map.DragLine(); const double On = (P.X - Rw.X) * Rw.Rz - (P.Z - Rw.Z) * Rw.Rx, Way = Rw.Rz * -std::sin(P.Yaw) - Rw.Rx * -std::cos(P.Yaw) > 0 ? 1 : -1; for (const double At : {0., 402.336}) Put(Here + On + Way * At, .5, 0, Half * 2 - .5); }
			}
			double HaltLow = -1e9, HaltHigh = 1e9; /* between them the road has its own lines: outside lies the way out onto another road */ if (!bHighway && !bTrack && !bStrip && !bPit) for (const bool bEnd : {false, true}) if (const double Before = Map.HaltAt(Line, bEnd); Before > 0)
			{
				const double Here = (S - R.From) * double(R.Gap), At = bEnd ? (R.Count - 1) * double(R.Gap) - Before - .5 : Before; (bEnd ? HaltHigh : HaltLow) = bEnd ? At : At + .5; if (At + .5 > Here && At < Here + double(R.Gap)) Bars.push_back({At, At + .5, R.bOneWay ? 0 : (bEnd ? 1 : -1) * (Half / 2 + .02), R.bOneWay ? Half * 2 - 1 : Half - .55});
			}
			std::vector<Lane> C; const auto Strip = [&](double Mid, double Wide, Skin P) { C.push_back({Mid - Wide / 2, P}); C.push_back({Mid + Wide / 2, Skin::Asphalt}); };
			C.push_back({-L, Skin::Asphalt}); C.push_back({-L + .24, Skin::Asphalt}); // the lines, from left to right, must not touch
			// Beside a ramp the highway has a lane more: its edge line swings out with the paving and back again, and the dashes of its outer lane go on.
			const auto RoomOf = [&](const Row& Rw, int Z) { return std::clamp((Z < 0 ? Rw.Left : Rw.Right) + .5 - 16.1, 0., 2.6); }; const auto EdgeLine = [](double Room) { return 12.25 + 1.904 * Room; }; std::array<size_t, 2> EdgeAt{~size_t(0), ~size_t(0)};
			if (bHighway)
			{
				const bool bDash = ((S - R.From) % 6) < 2; const Row Ra = Me.RowAt(S, 0), Rb = Me.RowAt(S, 1); const std::array<double, 2> Rims{EdgeLine(RoomOf(Ra, -1)), EdgeLine(RoomOf(Ra, 1))}; const std::array<bool, 2> bMore{std::min(Rims[0], EdgeLine(RoomOf(Rb, -1))) > 13, std::min(Rims[1], EdgeLine(RoomOf(Rb, 1))) > 13}; const auto Dashes = [&](double M) { Strip(M, .15, bDash ? Skin::White : Skin::Asphalt); };
				EdgeAt[0] = C.size(); Strip(-Rims[0], .2, Skin::White); if (bMore[0]) Dashes(-12.25); Dashes(-8.6); Dashes(-5); Strip(-1.35, .2, Skin::White); Strip(1.35, .2, Skin::White); Dashes(5); Dashes(8.6); if (bMore[1]) Dashes(12.25); EdgeAt[1] = C.size(); Strip(Rims[1], .2, Skin::White);
			}
			else if (R.bOneWay) { Strip(-Half + .35, .12, Skin::Yellow); C.push_back({0, Skin::Asphalt}); Strip(Half - .35, .12, Skin::White); }
			else if (bTrack || bStrip || bPit)
			{
				std::vector<double> Cuts{-Half + .06, -Half + .22, Half - .22, Half - .06}; if (bStrip) { Cuts.push_back(-.06); Cuts.push_back(.06); } for (double Q : {-.5, .5}) Cuts.push_back(Half * Q); for (const Bar& B : Bars) { Cuts.push_back(B.Lat - B.Wide / 2); Cuts.push_back(B.Lat + B.Wide / 2); }
				std::sort(Cuts.begin(), Cuts.end()); for (double Q : Cuts) if (Q > C.back().Lat + .02 && Q < W - .03) C.push_back({Q, std::abs(Q + Half - .06) < .01 || std::abs(Q - Half + .22) < .01 || (bStrip && std::abs(Q + .06) < .01) ? Skin::White : Skin::Asphalt});
			}
			else { Strip(-Half + .35, .12, Skin::White); C.push_back({-Half * .5, Skin::Asphalt}); Strip(-.13, .11, Skin::Yellow); Strip(.13, .11, Skin::Yellow); C.push_back({Half * .5, Skin::Asphalt}); Strip(Half - .35, .12, Skin::White); }
			if (!(bTrack || bStrip || bPit)) C.push_back({W - .24, Skin::Asphalt});
			C.push_back({W, Skin::Asphalt});
			const bool bRagged = !bHighway && !bTrack && !bStrip && !bPit && A.Kind == RoadKind::Ground; const int Rows = std::max(1, int(std::ceil(double(R.Gap) / (bRagged || bKerb || !Bars.empty() ? .25 : 1)))); const bool bLast = !R.bLoop && N == R.From + R.Count - 1, bFirst = !R.bLoop && S == R.From;
			std::vector<Row> Q; if (bFirst) { Row E = Me.RowAt(S, 0); E.X += E.Rz * -1; E.Z -= E.Rx * -1; E.Along = -1; Q.push_back(E); } for (int K = 0; K <= Rows; K++) Q.push_back(Me.RowAt(S, double(K) / Rows)); if (bLast) { Row E = Me.RowAt(S, 1); E.X += E.Rz; E.Z -= E.Rx; E.Along += 1; Q.push_back(E); }
			struct Node { Vec P; double Lat, Other; }; const size_t Cn = C.size(); std::vector<Node> G(Q.size() * Cn), Foot(Q.size() * 2);
			for (size_t I = 0; I < Q.size(); I++) for (size_t K = 0; K < Cn; K++)
			{
				const bool bEdge = K == 0 || K == Cn - 1; double Lat = C[K].Lat; const double Z = K == 0 ? -1 : 1; Vec P = From(Q[I], Lat, 0); const Beside O = Me.At(P.X, P.Z, Line, Which::Any, P.Y); double Down = 0; if (bHighway && std::abs(Lat) > 12.1) { const int Z_ = Lat < 0 ? -1 : 1; const double Much = K - EdgeAt[Z_ > 0] < 2 ? EdgeLine(RoomOf(Q[I], Z_)) - EdgeLine(std::clamp((Z_ < 0 ? L : W) - 16.1, 0., 2.6)) : std::abs(Lat) > 13 ? (Z_ < 0 ? Q[I].Left + .5 - L : Q[I].Right + .5 - W) : 0; Lat += Z_ * Much; P = From(Q[I], Lat, 0); }
				if (bRagged && !bEdge && std::abs(Lat) > Half - .5 && !(R.bOneWay && Lat < 0)) { const double Side = Lat < 0 ? -1 : 1, Was = std::abs(Lat), Most = Half - .01 - .01 * std::abs(Was - Half); for (int N_ = 0; N_ < 4; N_++) { const Vec T = From(Q[I], Side * (Half - .35 + (N_ ? std::abs(Lat) - Was : 0)), 0); const CornerSpot At_ = Map.CornerAt(T.X, T.Z); if (!(At_.Fill > 0) || At_.bRamp) break; Lat = Side * std::min(Most, Was + std::min(At_.Fill, .36) * Smooth(2, .5, At_.Fill)); } P = From(Q[I], Lat, 0); } /* the line along the edge leaves the road with the curve */
				if (bEdge && bRagged && O.Outside > .4 && Me.YardAt(P.X, P.Z) > .4) { const double E = Ragged(P.X, P.Z) * Smooth(.05, 0, Map.CornerAt(P.X, P.Z).Fill); Lat -= Z * E; Down = .008 + E * .09; P = From(Q[I], Lat, 0); } // bitten off and rounded down
				P.Y -= Down; if (O.Outside < 1 && Below(Line, O)) P.Y -= .014 * (Map.Mixed() ? Smooth(.02, -.2, O.Outside) : Smooth(.1, -.1, O.Outside)); G[I * Cn + K] = {P, Lat, O.Outside};
				if (bEdge) { Vec F = From(Q[I], Lat + Z * .05, 0); F.Y = P.Y - (A.Kind == RoadKind::Ground ? .3 : .1); Foot[I * 2 + (K ? 1 : 0)] = {F, Lat, O.Outside}; }
			}
			std::array<std::vector<uint32_t>, 3> Ids; for (auto& I : Ids) I.assign(G.size(), ~0u);
			const auto Id = [&](Skin P, size_t K) { uint32_t& I = Ids[size_t(P)][K]; if (I != ~0u) return I; const Row& Rw = Q[K / Cn]; const size_t U = K / Cn + 1 < Q.size() ? K + Cn : K, V = K / Cn ? K - Cn : K; const Vec Along = G[U].P - G[V].P, N_ = Cross(Vec{Rw.Rx, Rw.Bank, Rw.Rz}, Along); const double Ln = std::sqrt(Dot(N_, N_)); I = uint32_t(Part(P).Points.size()); Part(P).Points.push_back(Make(G[K].P, N_ * (1 / Ln), G[K].Lat, Rw.Along, P != Skin::Asphalt ? (C[K % Cn].Paint == P ? -1 : 1) : std::max(G[K].Lat - W, -L - G[K].Lat) - 5 * std::max(Smooth(.6, 0, Me.YardAt(G[K].P.X, G[K].P.Z)), Smooth(0, .35, Map.CornerAt(G[K].P.X, G[K].P.Z).Fill)))); if (bTrack || bStrip) { const auto Rub = Darkness(Rw); Part(P).Points.back().Line = float(Rub[0]); Part(P).Points.back().Dark = float(Rub[1]); } return I; };
			const auto Hidden = [&](const Vec& P) { const Beside O = Me.At(P.X, P.Z, Line, Which::Any, P.Y); return O.Outside < (Map.Mixed() ? -.3 : -.22) && Below(Line, O); };
			Bed(S, bLast, L, W); if (bTrack) Trackside(S, Q);
			const auto Barred = [&](double Along, double Lat) { for (const Bar& B : Bars) if (Along > B.From && Along < B.To && std::abs(Lat - B.Lat) < B.Wide / 2) return true; return false; };
			for (size_t I = 0; I + 1 < Q.size(); I++)
			{
				for (size_t K = 0; K + 1 < Cn; K++)
				{
					const size_t P = I * Cn + K; const Vec Mid = (G[P].P + G[P + Cn + 1].P) * .5; const Beside O = Me.At(Mid.X, Mid.Z, Line, Which::Any, Mid.Y); if (O.Outside < 6 && Hidden(G[P].P) && Hidden(G[P + 1].P) && Hidden(G[P + Cn].P) && Hidden(G[P + Cn + 1].P)) continue;
					Skin Pt = C[K].Paint; if (O.Outside < .35 && !(bHighway && std::abs(C[K].Lat) < 13 && Map.Lines()[size_t(O.Line)].bOneWay)) Pt = Skin::Asphalt; // lines stop where another road comes in, but the highway's lanes go on past a ramp
					if (Pt != Skin::Asphalt && !bHighway) { const double Al = (Q[I].Along + Q[I + 1].Along) / 2; if (Al < HaltLow || Al > HaltHigh) Pt = Skin::Asphalt; else if (Pt == Skin::White) if (const CornerSpot At_ = Map.CornerAt(Mid.X, Mid.Z); !At_.bRamp && At_.Fill > .4) Pt = Skin::Asphalt; } // and the line along the edge stops where the corner opens
					if (const double J = Pt == Skin::Asphalt ? 99 : Me.ToYard(Mid.X, Mid.Z); J < (Pt == Skin::White ? 5.5 : 1.5)) Pt = Skin::Asphalt; // and where the road opens into a yard
					if (!Bars.empty() && Pt == Skin::Asphalt && Barred((Q[I].Along + Q[I + 1].Along) / 2, (C[K].Lat + C[K + 1].Lat) / 2)) // painted right across: whole, not frayed at each piece's sides
					{
						MeshPart& M = Part(Skin::White); const uint32_t F = uint32_t(M.Points.size()); for (const size_t J : {P, P + 1, P + Cn + 1, P + Cn}) { const Row& Rw = Q[J / Cn]; const auto Rub = Darkness(Rw); MeshPoint O_ = Make(G[J].P, Vec{-Rw.Rx * Rw.Bank, 1, -Rw.Rz * Rw.Bank}.Unit(), G[J].Lat, Rw.Along, 0); O_.Line = float(Rub[0]); O_.Dark = float(Rub[1]); M.Points.push_back(O_); }
						M.Corners.insert(M.Corners.end(), {F, F + 1, F + 2, F, F + 2, F + 3}); continue;
					}
					const uint32_t A_ = Id(Pt, P), B_ = Id(Pt, P + 1), C_ = Id(Pt, P + Cn + 1), D_ = Id(Pt, P + Cn); Part(Pt).Corners.insert(Part(Pt).Corners.end(), {A_, B_, C_, A_, C_, D_});
				}
				for (size_t E = 0; E < 2; E++) // the side of the slab, down into the ground
				{
					const size_t K = I * Cn + (E ? Cn - 1 : 0); if (G[K].Other < -.3 && G[K + Cn].Other < -.3) continue; const Spot A_{G[K].P, 0, Q[I].Along}, B_{G[K + Cn].P, 0, Q[I + 1].Along}, C_{Foot[(I + 1) * 2 + E].P, .3, Q[I + 1].Along}, D_{Foot[I * 2 + E].P, .3, Q[I].Along};
					if (E) Quad(Skin::Asphalt, A_, D_, C_, B_); else Quad(Skin::Asphalt, A_, B_, C_, D_);
				}
			}
		}
		static double Ragged(double X, double Z) { const double A = Grain(X / 1.9, Z / 1.9), B = Grain(X / .45 + 40, Z / .45); return .17 * Clamp(A * 1.1 - .2 + (B - .5) * .7, 0, 1); }
		// Where two roads lie over each other, the one that closes runs through, or else the first in the list.
		bool Below(int Line, const Beside& O) const { if (O.Line < 0) return false; const bool A = Map.Lines()[size_t(Line)].bLoop, B = Map.Lines()[size_t(O.Line)].bLoop; return A != B ? B : O.Line < Line; }

		// ---- what stands along it
		using Shape = std::vector<std::array<double, 2>>;
		static Shape Flip(Shape P, double Z, double At) { for (auto& Q : P) Q[0] = Z * (At + Q[0]); if (Z < 0) std::reverse(P.begin(), P.end()); return P; }
		int Guard(int I, double Z) const { const RoadPoint& P = Map.Points()[size_t(I)]; return Z < 0 ? P.GuardLeft : P.GuardRight; }
		void Box(Skin S, const Row& R, double Lat, double Wide, double Long, double Low, double High) // upright, its middle at Lat, from one height to another above the asphalt
		{
			const double C[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}}; const auto P = [&](int K, double H) { Vec V = From(R, Lat + C[K][0] * Wide / 2, H); V.X += R.Rz * C[K][1] * Long / 2; V.Z -= R.Rx * C[K][1] * Long / 2; return V; };
			for (int K = 0; K < 4; K++) { const int N = (K + 1) % 4; const double W = K % 2 ? Long : Wide; Quad(S, {P(K, Low), 0, Low}, {P(N, Low), W, Low}, {P(N, High), W, High}, {P(K, High), 0, High}); } Quad(S, {P(0, High), 0, 0}, {P(1, High), Wide, 0}, {P(2, High), Wide, Long}, {P(3, High), 0, Long});
		}
		void Along(int S)
		{
			const auto& Pts = Map.Points(); const int N = Map.StepAlong(S, 1), B = Map.StepAlong(S, -1), Line = Me.LineOf[size_t(S)]; const RoadPoint &A = Pts[size_t(S)], &E = Pts[size_t(N)]; const RoadLine& Rd = Map.Lines()[size_t(Line)]; const Row P = Me.RowAt(S, 0), Q = Me.RowAt(S, 1); const double Gap = double(Rd.Gap);
			for (double Z : {-1., 1.})
			{
				const int G = Guard(S, Z), Next = Guard(N, Z), Last = B == S ? Bare : Guard(B, Z); const double Ea = Z < 0 ? P.Left : P.Right, Eb = Z < 0 ? Q.Left : Q.Right;
				if (A.Kind == RoadKind::Ground && (G == SteelRail || Next == SteelRail))
				{
					// A W-beam on posts. At its ends it dives into the ground.
					const Shape W = {{.10, .50}, {.03, .52}, {.02, .58}, {.08, .64}, {.08, .68}, {.02, .74}, {.03, .80}, {.10, .82}, {.115, .82}, {.05, .80}, {.04, .74}, {.10, .68}, {.10, .64}, {.04, .58}, {.05, .52}, {.115, .50}, {.10, .50}}; const auto At = [&](int I, double Edge) { Shape V = W; if (Guard(I, Z) != SteelRail) for (auto& K : V) { K[1] -= 1.15; } return Flip(V, Z, Edge + .02); };
					const bool bMeet = (G != SteelRail && G >= Parapet) || (Next != SteelRail && Next >= Parapet && Next != Join && Next != Open); // against a bridge's wall it goes on level
					const Shape Pa = bMeet ? Flip(W, Z, Ea + .02) : At(S, Ea), Pb = bMeet ? Flip(W, Z, Eb + .02) : At(N, Eb); Draw(Skin::Steel, P, Q, Pa, Pb);
					if (G == SteelRail) for (int K = 0; K < (Gap > 3 ? 2 : 1); K++) if (Gap > 1.5 || (S - Rd.From) % 2 == 0) { const Row R = Me.RowAt(S, K * .5); const double Post = (Z < 0 ? R.Left : R.Right) + .20; const Vec F = From(R, Z * Post, 0); Box(Skin::Steel, R, Z * Post, .15, .10, std::clamp(Me.Ground(F.X, F.Z) - F.Y - .3, -14.0, 0.0), .80); }
				}
				if (A.Kind == RoadKind::Ground && G == StoneWall && Next == StoneWall) { const Vec F = From(P, Z * (Ea + .5), 0), F2 = From(Q, Z * (Eb + .5), 0); const double Da = std::clamp(Me.Ground(F.X, F.Z) - F.Y - .4, -14.0, -.3), Db = std::clamp(Me.Ground(F2.X, F2.Z) - F2.Y - .4, -14.0, -.3); const auto Wall = [&](double Edge, double D) { return Flip({{.05, D}, {.05, .62}, {.10, .68}, {.45, .68}, {.50, .62}, {.50, D}}, Z, Edge); }; Draw(Skin::Stone, P, Q, Wall(Ea, Da), Wall(Eb, Db)); if (Last != StoneWall) Cap(Skin::Stone, P, Wall(Ea, Da), true); }
				if (A.Kind == RoadKind::Ground && G == StoneWall && Next != StoneWall) { const Vec F = From(P, Z * (Ea + .5), 0); Cap(Skin::Stone, P, Flip({{.05, std::clamp(Me.Ground(F.X, F.Z) - F.Y - .4, -14.0, -.3)}, {.05, .62}, {.10, .68}, {.45, .68}, {.50, .62}, {.50, std::clamp(Me.Ground(F.X, F.Z) - F.Y - .4, -14.0, -.3)}}, Z, Ea), false); }
			}
			if (Map.DivideAt(S) > 0 && !A.bOpen)
			{
				 const double M = Map.DivideAt(S); const Shape J = {{-M, -.05}, {-M, .08}, {-M + .16, .33}, {-.08, .88}, {.08, .88}, {M - .16, .33}, {M, .08}, {M, -.05}}; Draw(Skin::Concrete, P, Q, J, J); if (Pts[size_t(B)].bOpen) Cap(Skin::Concrete, P, J, true);
				if (E.bOpen) Cap(Skin::Concrete, Q, J, false);
			}
			if (A.Kind == RoadKind::Bridge) Bridge(S, P, Q, B == S || Pts[size_t(B)].Kind != RoadKind::Bridge, E.Kind != RoadKind::Bridge || (!Rd.bLoop && N == Rd.From + Rd.Count - 1));
			if (A.Kind == RoadKind::Tunnel)
			{
				const bool bBegin = B == S || Pts[size_t(B)].Kind != RoadKind::Tunnel, bEnd = E.Kind != RoadKind::Tunnel; Tunnel(P, Q, bBegin, bEnd);
				// A second shell round it, its joints between those of the first: the sun found its way in through the hair-thin gaps, and the sky's blue under the foot of the walls.
				const Row A2 = Me.RowAt(S, bBegin ? 0 : .5), B2 = bEnd ? Q : Me.RowAt(N, .5); Shape Sa = Bore(A2, .35), Sb = Bore(B2, .35); for (Shape* K : {&Sa, &Sb}) { K->front()[1] = K->back()[1] = -1.8; std::reverse(K->begin(), K->end()); } Draw(Skin::Stone, A2, B2, Sa, Sb);
			}
		}
		void Bridge(int S, const Row& P, const Row& Q, bool bBegin, bool bEnd)
		{
			const auto Deck = [&](const Row& R) { const double L = std::max(R.Left, Me.Paved(S, -1) - .1), W = std::max(R.Right, Me.Paved(S, 1) - .1); return Shape{{-L - .05, -.12}, {-L - .05, .85}, {-L - .43, .85}, {-L - .43, -.75}, {-L + .9, -1.7}, {W - .9, -1.7}, {W + .43, -.75}, {W + .43, .85}, {W + .05, .85}, {W + .05, -.12}}; };
			Shape A = Deck(P), B = Deck(Q); std::reverse(A.begin(), A.end()); std::reverse(B.begin(), B.end()); Draw(Skin::Concrete, P, Q, A, B);
			const auto End = [&](const Row& R, const Shape& D, bool bFront) // the wall the bridge rests on, and the ends of its parapets
			{
				double Low = -2; for (double T = -1; T <= 1; T += .25) { const Vec F = From(R, T < 0 ? -T * D[9][0] : T * D[0][0], 0); for (double O : {-1., 0., 1.}) Low = std::min(Low, Me.Ground(F.X + R.Rz * O, F.Z - R.Rx * O) - F.Y - .5); } Low = std::max(Low, -9.0);
				const Shape Wall = {{D[2][0], Low}, {D[2][0], -.13}, {D[7][0], -.13}, {D[7][0], Low}}; Cap(Skin::Concrete, R, Wall, bFront); Cap(Skin::Concrete, R, Wall, !bFront); for (size_t K : {size_t(0), size_t(6)}) { const Shape Post = {D[K], D[K + 1], D[K + 2], {K ? D[9][0] : D[3][0], -.13}}; for (bool F : {false, true}) Cap(Skin::Concrete, R, Post, F); }
			};
			if (bBegin) End(P, A, true);
			if (bEnd) End(Q, B, false);
			// A pier every 30 m, where there is room under it.
			const int Every = std::max(2, int(std::lround(30 / double(Map.Lines()[size_t(Me.LineOf[size_t(S)])].Gap)))); int Run = 0; for (int I = S; Run < 4000 && Map.StepAlong(I, -1) != I && Map.Points()[size_t(Map.StepAlong(I, -1))].Kind == RoadKind::Bridge; I = Map.StepAlong(I, -1)) Run++; if (Run % Every != Every / 2) return;
			const double Land = Map.Land(P.X, P.Z) - P.Y; if (Land > -6) return; if (const Beside O = Me.At(P.X, P.Z, Me.LineOf[size_t(S)]); O.Outside < 1.5) return;
			const double W = Map.DivideAt(S) > 0 ? 9 : 0; for (double Z : {-1., 1.}) { if (!W && Z > 0) break; const Vec F = From(P, Z * W, 0); double Low = 0; for (double A_ : {-1., 1.}) for (double B_ : {-1., 1.}) Low = std::min(Low, Map.Land(F.X + A_ * 2, F.Z + B_ * 2) - F.Y); Row U = P; U.Bank = 0; U.Y = F.Y; Box(Skin::Concrete, U, Z * W, W ? 3.2 : 5.2, 1.4, Low - 1.5, -1.5); }
		}
		Shape Bore(const Row& R, double Grow) const // from the foot on the right over the top to the left, looking along the road
		{
			const double L = R.Left + .12 + Grow, W = R.Right + .12 + Grow, H = Apex(Map) + Grow, Up = 2.6; Shape P{{W, -.15}, {W, 1.3}, {W, Up}}; for (int K = 1; K < 20; K++) { const double A = Pi * K / 20, C = std::cos(A); P.push_back({C > 0 ? C * W : C * L, Up + std::sin(A) * (H - Up)}); } P.insert(P.end(), {{-L, Up}, {-L, 1.3}, {-L, -.15}}); return P;
		}
		void Tunnel(const Row& P, const Row& Q, bool bBegin, bool bEnd)
		{
			const Shape A = Bore(P, 0), B = Bore(Q, 0); // like Draw, but measured up from the nearer foot, so that both walls wear the same
			double All = 0, U = 0; for (size_t K = 0; K + 1 < A.size(); K++) All += std::hypot(A[K + 1][0] - A[K][0], A[K + 1][1] - A[K][1]);
			for (size_t K = 0; K + 1 < A.size(); K++) { const double W = U + std::hypot(A[K + 1][0] - A[K][0], A[K + 1][1] - A[K][1]), Ua = std::min(U, All - U), Wa = std::min(W, All - W); Quad(Skin::Lining, {From(P, A[K][0], A[K][1]), Ua, P.Along}, {From(P, A[K + 1][0], A[K + 1][1]), Wa, P.Along}, {From(Q, B[K + 1][0], B[K + 1][1]), Wa, Q.Along}, {From(Q, B[K][0], B[K][1]), Ua, Q.Along}); U = W; }
			const auto Front = [&](const Row& R0, bool bFront) // a stone front, standing just outside the hill
			{
				Row R = R0, Back = R0; const double Z = bFront ? -1 : 1; R.X += R.Rz * Z * .5; R.Z -= R.Rx * Z * .5; Back.X -= R.Rz * Z * 1.9; Back.Z += R.Rx * Z * 1.9; R.Bank = Back.Bank = 0; const Shape In = Bore(R0, 0); const double W = std::max(R0.Left, R0.Right) + 5.4, H = Map.Divide() > 0 ? 15 : 10.9; Shape Rim; // the same number of points round the outside
				for (const auto& K : In) { const double U = K[0] / (K[0] > 0 ? In.front()[0] : -In.back()[0]), V = K[1] / Apex(Map), M = std::max(std::abs(U), V); Rim.push_back(&K == &In.front() ? std::array{W, -2.} : &K == &In.back() ? std::array{-W, -2.} : std::array{U / M * W, std::max(0.0, V / M) * H}); }
				const bool bCast = Map.Divide() > 0; const Skin Made = bCast ? Skin::Concrete : Skin::Stone; const auto At_ = [&](const Row& F, const std::array<double, 2>& P) { return Spot{From(F, P[0], P[1]), H - P[1], P[0] + 64}; }; // measured down from its top, as the rain runs: stones lie flat, and joints in concrete stand upright
				const auto Face = [&](const Row& F, bool bTurn) { for (size_t K = 0; K + 1 < In.size(); K++) { const Spot A_ = At_(F, In[K]), B_ = At_(F, Rim[K]), C_ = At_(F, Rim[K + 1]), D_ = At_(F, In[K + 1]); if (bTurn) Quad(Made, A_, B_, C_, D_); else Quad(Made, D_, C_, B_, A_); } };
				Face(R, bFront); Face(Back, !bFront); Row F = bFront ? R : Back, G = bFront ? Back : R; F.Along = 0; G.Along = 2.4; Draw(Made, F, G, In, In); std::reverse(Rim.begin(), Rim.end()); Draw(Made, F, G, Rim, Rim);
			};
			if (bBegin) Front(P, true);
			if (bEnd) Front(Q, false);
		}
	};

	void RideMesh::Build(int I, int J, CellMesh& Out) const
	{
		for (MeshPart& P : Out.Parts) { P.Points.clear(); P.Corners.clear(); } Maker M(*this, Out);
		for (int64_t A = 0; A < 8; A++) for (int64_t B = 0; B < 8; B++) M.Square(int64_t(I) * 256 + A * 32, int64_t(J) * 256 + B * 32, 32);
		Out.Filled = {Out.Parts[size_t(Skin::Asphalt)].Corners.size() / 3, Out.Parts[size_t(Skin::White)].Corners.size() / 3}; const auto L = Starts.find(Key(I, J)); if (L != Starts.end()) for (int S : L->second) { M.Asphalt(S); M.Along(S); }
	}
}
