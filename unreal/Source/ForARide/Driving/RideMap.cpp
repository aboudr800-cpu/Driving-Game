#include "RideMap.h"
#include <cstring>
#include <sstream>

namespace Ride
{
	static constexpr double Reach = 64, Square = 32, TunnelWall = 7.75, Away = 1.8, Under = .5, BigNumber = std::numeric_limits<double>::infinity();
	static int64_t Key(int64_t I, int64_t J) { return (I + 0x40000000) << 32 | (J + 0x40000000); }
	static int64_t Cell(double V, double S) { return int64_t(std::floor(V / S)); }

	bool RideMap::Read(const uint8_t* Bytes, size_t Size)
	{
		int32_t H[16]; float F[8]; if (Size < sizeof H + sizeof F) return false;
		std::memcpy(H, Bytes, sizeof H); std::memcpy(F, Bytes + sizeof H, sizeof F); if (H[0] != 0x45444952 || (H[1] != 2 && H[1] != 3) || !(F[4] >= 0 && F[4] < 5)) return false;
		for (int I = 2; I < 9; I++) if (H[I] < 0 || H[I] > 1 << 24) return false;
		static_assert(sizeof(RoadPoint) == 40, "a road point is 40 bytes in the file");
		const size_t Count = size_t(H[2]), Lines = size_t(H[3]), N = size_t(H[4]), Tn = size_t(H[5]), Sq = size_t(H[6]), Sn = size_t(H[7]), Pn = size_t(H[8]), One = (Sq + 1) * (Sq + 1);
		if (Count < 4 || !Lines || N < 4 || Sq < 1 || H[9] < 0 || H[10] < 0 || H[9] > 8192 || H[10] > 8192) return false;
		const size_t Tw = size_t(H[9]), Th = size_t(H[10]); if (Size != 96 + Lines * 32 + Count * 40 + Sn * 24 + Pn * 36 + N * N * 2 + Tn * (12 + One * 2) + (Tw && Th ? 12 + Tw * Th : 0)) return false; // the last part: where a town stands
		size_t At = 96; const auto Take = [&](void* To, size_t Much) { std::memcpy(To, Bytes + At, Much); At += Much; };
		Wide = double(F[0]); Low = double(F[1]); Rise = double(F[2]); TileSize = double(F[3]); Middle = double(F[4]); CoarseN = int(N); Squares = int(Sq); Roads.clear(); Things.clear(); Yards.clear(); Tiles.clear(); Near.clear(); Of.assign(Count, 0); Bridged.clear(); bMixed = H[1] == 3; Strip.reset(); Lap = -1; if (H[11] == 1) { if (!std::isfinite(F[5] + F[6] + F[7]) || H[12] < 0 || size_t(H[12]) >= Count) return false; Strip = Place{double(F[5]), double(F[6]), double(F[7])}; Lap = H[12]; }
		for (size_t I = 0; I < Lines; I++) { int32_t A[3]; float Gap; std::array<float, 4> Lanes; Take(A, 12); Take(&Gap, 4); Take(Lanes.data(), 16); if (A[0] < 0 || A[1] < 2 || size_t(A[0]) + size_t(A[1]) > Count) return false; const bool bSplit = bMixed ? (A[2] & 2) != 0 : F[4] > 0; if (!(Lanes[0] > (bSplit ? F[4] : 0.f) && Lanes[0] < 100) || A[2] < 0 || (bMixed && A[2] > 15) || (bSplit && !(F[4] > 0))) return false; for (size_t K = 1; K < 4; K++) if (Lanes[K] != 0 && !(Lanes[K] > Lanes[K - 1] && Lanes[K - 1] > 0 && Lanes[K] < 100)) return false;
			Roads.push_back({A[0], A[1], bMixed ? (A[2] & 1) != 0 : A[2] != 0, Gap, Lanes, bSplit, bMixed && (A[2] & 4) != 0, bMixed && (A[2] & 8) != 0}); std::fill(Of.begin() + A[0], Of.begin() + A[0] + A[1], uint16_t(I)); }
		Pts.resize(Count); Take(Pts.data(), Count * 40); for (const RoadPoint& P : Pts) if (P.Kind > RoadKind::Bridge || P.bOpen > (Middle > 0 ? 1 : 0)) return false;
		for (size_t I = 0; I < Sn; I++) { float A[6]; Take(A, 24); Things.push_back({A[0], A[1], A[2], A[3], A[4], A[5]}); }
		for (size_t I = 0; I < Pn; I++) { float A[9]; Take(A, 36); if (A[8] != 0 && A[8] != 1) return false; Yards.push_back({A[0], A[1], A[2], A[3], A[4], A[5], A[6], A[7], A[8] != 0}); }
		for (RoadPoint& P : Pts) for (const Pad& Y : Yards) if (Y.bRound && P.Kind == RoadKind::Ground) for (const int S : {-1, 1}) // no rail across the way into a yard: RailAt lets a car through there
		{
			const double Out = double(S < 0 ? P.Left : P.Right) + .1, X = P.X - P.Dz * Out * S, Z = P.Z + P.Dx * Out * S; if (Joined(Yard(Y, X, Z), Out - P.Half) < 0) (S < 0 ? P.GuardLeft : P.GuardRight) = 0;
		}
		Coarse.resize(N * N); Take(Coarse.data(), N * N * 2); TileLow.resize(Tn); for (size_t I = 0; I < Tn; I++) { int32_t A[2]; Take(A, 8); Take(&TileLow[I], 4); Tiles[Key(A[0], A[1])] = int(I); } Fine.resize(Tn * One); Take(Fine.data(), Tn * One * 2);
		Streets = {}; if (Tw && Th) { float A[3]; Take(A, 12); Streets.X = double(A[0]); Streets.Z = double(A[1]); Streets.Cell = double(A[2]); Streets.Wide = int(Tw); Streets.On.resize(Tw * Th); Take(Streets.On.data(), Tw * Th); }
		Walls.clear(); for (size_t I = 0; I < Things.size(); I++) { const Solid& S = Things[I]; const double A = std::abs(S.Ux) * S.A + std::abs(S.Uz) * S.B, B = std::abs(S.Uz) * S.A + std::abs(S.Ux) * S.B; for (int64_t U = Cell(S.X - A, 64), Ue = Cell(S.X + A, 64); U <= Ue; U++) for (int64_t V = Cell(S.Z - B, 64), Ve = Cell(S.Z + B, 64); V <= Ve; V++) Walls[Key(U, V)].push_back(int(I)); }
		const int W = int(std::ceil(Reach / Square)); for (size_t I = 0; I < Count; I++) { const int64_t A = Cell(double(Pts[I].X), Square), B = Cell(double(Pts[I].Z), Square); for (int U = -W; U <= W; U++) for (int V = -W; V <= W; V++) Near[Key(A + U, B + V)].push_back(int(I)); }
		if (bMixed) for (size_t I = 0; I < Count; I++) if (Pts[I].Kind == RoadKind::Bridge) if (const auto L = Near.find(Key(Cell(double(Pts[I].X), Square), Cell(double(Pts[I].Z), Square))); L != Near.end()) for (const int K : L->second) if (Of[size_t(K)] != Of[I] && Pts[size_t(K)].Y < Pts[I].Y - 3.5f && std::hypot(Pts[size_t(K)].X - Pts[I].X, Pts[size_t(K)].Z - Pts[I].Z) < 40) { for (int U = -1; U <= 1; U++) for (int V = -1; V <= 1; V++) Bridged[Key(Cell(double(Pts[I].X), Square) + U, Cell(double(Pts[I].Z), Square) + V)] = true; break; }
		FindCorners();
		Track.clear(); if (Lap >= 0 && Roads[Of[size_t(Lap)]].bLoop && Roads[Of[size_t(Lap)]].Count > 200)
		{
			const RoadLine& R = Roads[Of[size_t(Lap)]]; std::vector<bool> Open(size_t(R.Count), true);
			for (int I = 0; I < R.Count; I++)
			{
				const RoadPoint& P = Pts[size_t(R.From + I)]; const double Room = std::max(double(P.Left), double(P.Right)) + 2; for (const Pad& Y : Yards) if (Yard(Y, P.X, P.Z) < Room) Open[size_t(I)] = false;
				if (const auto L = Near.find(Key(Cell(P.X, Square), Cell(P.Z, Square))); L != Near.end()) for (const int K : L->second) if (Of[size_t(K)] != Of[size_t(Lap)]) { const RoadPoint& O = Pts[size_t(K)]; if (std::hypot(O.X - P.X, O.Z - P.Z) < Room + O.Half) Open[size_t(I)] = false; }
			}
			Track = TrackOf(Pts, R.From, R.Count, double(R.Gap), Open);
		}
		return true;
	}

	// Only on the big map: the single ones keep to the centimetre what the browser game has.
	void RideMap::FindCorners()
	{
		std::vector<int> Open;
		Corners.clear(); CornersIn.clear(); Halts.assign(Roads.size(), {0, 0}); if (!bMixed) return;
		const auto Window = [&](int Line, int Mid, double Long, int& From, int& Many) { const RoadLine& R = Roads[size_t(Line)]; const int N = int(std::ceil(Long / double(R.Gap))); if (R.bLoop) { From = StepAlong(Mid, -N); Many = std::min(2 * N + 1, R.Count); } else { From = std::max(Mid - N, R.From); Many = std::min(Mid + N, R.From + R.Count - 1) - From + 1; } };
		for (int K = 0; K < int(Roads.size()); K++) if (const RoadLine& R = Roads[size_t(K)]; !R.bLoop && !R.bQuiet) for (const bool bEnd : {false, true})
		{
			const int Tip = bEnd ? R.From + R.Count - 1 : R.From; const RoadPoint& T = Pts[size_t(Tip)]; std::unordered_map<int, std::pair<double, int>> By; const auto L = Near.find(Key(Cell(double(T.X), Square), Cell(double(T.Z), Square))); if (L == Near.end()) continue;
			for (const int I : L->second) if (const int O = Of[size_t(I)]; O != K && !Roads[size_t(O)].bQuiet) { const RoadPoint& P = Pts[size_t(I)]; const double D = std::hypot(double(P.X) - T.X, double(P.Z) - T.Z); auto [It, bNew] = By.try_emplace(O, D, I); if (!bNew && D < It->second.first) It->second = {D, I}; }
			for (const auto& [O, Is] : By)
			{
				const RoadPoint& P = Pts[size_t(Is.second)]; const RoadLine& M = Roads[size_t(O)]; const double Same = std::abs(double(P.Dx) * T.Dx + double(P.Dz) * T.Dz); const bool bRamp = R.bOneWay && M.bDivided; if (Is.first > (bRamp ? 24. : double(P.Half) + 1.5) || std::abs(P.Y - T.Y) > 3 || P.Kind != RoadKind::Ground || T.Kind != RoadKind::Ground || (!bRamp && Same > .9)) continue;
				Fillet C; C.Main = O; C.Side = K; C.bRamp = bRamp; C.Most = bRamp ? 9 : 12; Window(O, Is.second, bRamp ? 210 : 42, C.MainFrom, C.MainMany); Window(K, Tip, bRamp ? 190 : 36, C.SideFrom, C.SideMany); if (!bRamp && !M.bOneWay && !(R.bOneWay && !bEnd)) Halts[size_t(K)][bEnd] = float(double(P.Half) / std::max(.5, std::sqrt(1 - Same * Same)) + 1.6);
				if (!bRamp) { const RoadPoint& Q = Pts[size_t(StepAlong(Tip, (bEnd ? -1 : 1) * int(12 / double(R.Gap))))]; C.Hand = (double(Q.Z) - P.Z) * P.Dx - (double(Q.X) - P.X) * P.Dz < 0 ? -1 : 1; }
				const int Nr = int(Corners.size()); Corners.push_back(C); /* and no rail stands on that paving: */ for (const bool bMain : {true, false}) for (int I = 0; I < (bMain ? C.MainMany : C.SideMany); I++) Open.push_back(bMain ? StepAlong(C.MainFrom, I) : C.SideFrom + I); for (int I = 0; I < C.SideMany; I++) { const RoadPoint& Q = Pts[size_t(C.SideFrom + I)]; for (int U = -1; U <= 1; U++) for (int V = -1; V <= 1; V++) { auto& In = CornersIn[Key(Cell(double(Q.X) + U * 24, Square), Cell(double(Q.Z) + V * 24, Square))]; if (In.empty() || In.back() != Nr) In.push_back(Nr); } }
			}
		}
		for (const int I : Open) { RoadPoint& P = Pts[size_t(I)]; for (const int S : {-1, 1}) if (uint8_t& G = S < 0 ? P.GuardLeft : P.GuardRight; Stands(G)) { const double Out = double(S < 0 ? P.Left : P.Right) + .1; if (CornerAt(P.X - P.Dz * Out * S, P.Z + P.Dx * Out * S).Out < 0) G = 0; } }
	}

	CornerSpot RideMap::CornerAt(double X, double Z) const
	{
		CornerSpot Best; if (CornersIn.empty()) return Best; const auto L = CornersIn.find(Key(Cell(X, Square), Cell(Z, Square))); if (L == CornersIn.end()) return Best;
		const auto On = [&](int From, int Many, RoadSpot& Q) { const RoadLine& R = Roads[Of[size_t(From)]]; double Least = 1e18; int Bi = From; for (int K = 0; K < Many; K++) { int I = From + K; if (R.bLoop && I >= R.From + R.Count) I -= R.Count; const double Dx = Pts[size_t(I)].X - X, Dz = Pts[size_t(I)].Z - Z, D = Dx * Dx + Dz * Dz; if (D < Least) { Least = D; Bi = I; } } Fit(X, Z, Bi, Q); const RoadPoint& P = Pts[size_t(Q.Index)]; const bool bOver = Q.Past > 0 && (Q.T > 0 ? Q.Index + 2 >= R.From + R.Count : Q.Index == R.From); /* between two pieces of a bend one is past both by a hair */ return P.Kind != RoadKind::Ground || bOver ? 1e9 : std::abs(Q.Lat) - (R.bDivided ? double(Q.Lat < 0 ? P.Left : P.Right) + Under : double(P.Half)); };
		int Last = -1; for (const int Nr : L->second)
		{
			if (Nr == Last) continue;
			Last = Nr; const Fillet& C = Corners[size_t(Nr)]; RoadSpot P, Q; const double B = On(C.SideFrom, C.SideMany, Q); if (B > C.Most) continue;
			const double A = On(C.MainFrom, C.MainMany, P); if (A > C.Most || P.Lat * C.Hand < 0) continue;
			const double Fa = P.Height + P.Lat * P.Bank, Fb = Q.Height + Q.Lat * Q.Bank, R = C.Most * Smooth(1.1, .5, std::abs(Fa - Fb)), H = R - std::abs(A - B); if (H <= 0) continue; const double Fill = H * H / (4 * R), Out = std::min(A, B) - Fill; if (Out >= Best.Out) continue;
			const double Pa = std::max(A, 0.) * std::max(A, 0.) + 1e-6, Pb = std::max(B, 0.) * std::max(B, 0.) + 1e-6; Best = {Out, (Fa * Pb + Fb * Pa) / (Pa + Pb), Fill, C.Main, P.Lat, (P.Index - Roads[size_t(C.Main)].From + P.T) * double(Roads[size_t(C.Main)].Gap), C.bRamp};
		}
		return Best;
	}

	// Rubber and glue: most in the first hundred metres, all the way to the finish, some of it in the burnout box.
	double RideMap::Sticky(double X, double Z) const
	{
		if (!Strip) return 0;
		const double Dx = X - Strip->X, Dz = Z - Strip->Z, On = Dx * -std::sin(Strip->Yaw) + Dz * -std::cos(Strip->Yaw), Out = std::abs(Dx * std::cos(Strip->Yaw) - Dz * std::sin(Strip->Yaw)); if (Out > 9 || On < -34 || On > 460) return 0; return On < -12 ? .55 : On < 100 ? 1 : On < 405 ? Mix(1, .72, (On - 100) / 305) : .72 * (1 - (On - 405) / 55);
	}

	int RideMap::StepAlong(int Point, int By) const { const RoadLine& R = Roads[Of[size_t(Point)]]; if (R.bLoop) return R.From + ((Point - R.From + By) % R.Count + R.Count) % R.Count; return std::clamp(Point + By, R.From, R.From + R.Count - 1); }

	double RideMap::Land(double X, double Z) const
	{
		const auto Blend = [](const uint16_t* H, size_t Row, double U, double V) { const size_t I = size_t(U), J = size_t(V), K = J * Row + I; const double A = U - double(I), B = V - double(J); return (H[K] * (1 - A) + H[K + 1] * A) * (1 - B) + (H[K + Row] * (1 - A) + H[K + Row + 1] * A) * B; };
		const int64_t I = Cell(X, TileSize), J = Cell(Z, TileSize); const auto T = Tiles.find(Key(I, J));
		if (T != Tiles.end()) { const double S = Squares / TileSize; const size_t Row = size_t(Squares) + 1; return double(TileLow[size_t(T->second)]) + .01 * Blend(&Fine[size_t(T->second) * Row * Row], Row, std::min((X - double(I) * TileSize) * S, Squares - 1e-9), std::min((Z - double(J) * TileSize) * S, Squares - 1e-9)); }
		const double C = Wide / CoarseN, Most = CoarseN - 1.001; return Low + Rise * Blend(Coarse.data(), size_t(CoarseN), Clamp((X + Wide / 2) / C - .5, 0, Most), Clamp((Z + Wide / 2) / C - .5, 0, Most));
	}

	// Where a road crosses another on a bridge: that bridge for whoever is on it, and otherwise nothing, as the road below counts.
	std::optional<RoadSpot> RideMap::OnBridge(const std::vector<int>& List, double X, double Z, double Y) const
	{
		double Best = 1e9; int Bi = -1; for (const int I : List) { const RoadPoint& P = Pts[size_t(I)]; if (P.Kind != RoadKind::Bridge || P.Y > Y + 2.2) continue; const double Dx = P.X - X, Dz = P.Z - Z, D = Dx * Dx + Dz * Dz; if (D < Best) { Best = D; Bi = I; } }
		if (Bi < 0) return std::nullopt;
		RoadSpot Q; Fit(X, Z, Bi, Q); const double Room = double(Q.Lat < 0 ? Pts[size_t(Q.Index)].Left : Pts[size_t(Q.Index)].Right) + (Y < BigNumber && Y > Q.Height - 1.5 ? 3 : .1); if (std::abs(Q.Lat) < Room && !(Q.Past > 1) && Pts[size_t(Q.Index)].Kind == RoadKind::Bridge) return Q;
		return std::nullopt;
	}

	// Closest road point: Lat is metres to the right of the centre line, endless when far away.
	RoadSpot RideMap::Road(double X, double Z, double Y) const
	{
		const int64_t Here = Key(Cell(X, Square), Cell(Z, Square)); RoadSpot Out; const auto L = Near.find(Here); if (L == Near.end()) return Out;
		const bool bOver = !Bridged.empty() && Bridged.count(Here); if (bOver) if (const auto Q = OnBridge(L->second, X, Z, Y)) return *Q;
		double Best = 1e9, Other = 1e9; int Bi = -1, Oi = -1; // the closest point, and the closest on any other road
		for (int I : L->second)
		{
			const RoadPoint& P = Pts[size_t(I)]; if (bOver && P.Kind == RoadKind::Bridge) continue; const double Dx = P.X - X, Dz = P.Z - Z, D = Dx * Dx + Dz * Dz;
			if (Bi >= 0 && Of[size_t(I)] != Of[size_t(Bi)]) { if (D < Best) { Other = Best; Oi = Bi; Best = D; Bi = I; } else if (D < Other) { Other = D; Oi = I; } }
			else if (D < Best) { Best = D; Bi = I; }
		}
		if (Best > Reach * Reach) return Out;
		Fit(X, Z, Bi, Out);
		if (Oi >= 0 && Other < 400) // where roads meet, the one that closes runs through
		{
			RoadSpot O; Fit(X, Z, Oi, O); const double A = std::abs(Out.Lat) + Out.Past - Pts[size_t(Out.Index)].Half, B = std::abs(O.Lat) + O.Past - Pts[size_t(O.Index)].Half;
			if (Roads[Of[size_t(O.Index)]].bLoop ? B < std::max(.2, A) : B < A && A > .2) Out = O;
		}
		return Out;
	}

	void RideMap::Fit(double X, double Z, int Bi, RoadSpot& Out) const
	{
		const RoadPoint& P = Pts[size_t(Bi)]; const RoadLine& R = Roads[Of[size_t(Bi)]]; const double On = (X - P.X) * P.Dx + (Z - P.Z) * P.Dz; int I = On >= 0 ? Bi : StepAlong(Bi, -1); if (!R.bLoop && I == R.From + R.Count - 1) I--;
		const RoadPoint &A = Pts[size_t(I)], &B = Pts[size_t(StepAlong(I, 1))]; const double Ex = double(B.X) - A.X, Ez = double(B.Z) - A.Z, F = ((X - A.X) * Ex + (Z - A.Z) * Ez) / (Ex * Ex + Ez * Ez), T = Clamp(F, 0, 1);
		double Dx = Mix(A.Dx, B.Dx, T), Dz = Mix(A.Dz, B.Dz, T); const double L = std::hypot(Dx, Dz); Dx /= L; Dz /= L;
		Out.Index = I; Out.T = T; Out.Dx = Dx; Out.Dz = Dz; Out.Lat = (X - A.X - Ex * T) * -Dz + (Z - A.Z - Ez * T) * Dx; Out.Bank = Mix(A.Bank, B.Bank, T); Out.Height = Mix(A.Y, B.Y, T); Out.Past = !R.bLoop && (F < 0 || F > 1) ? std::abs(F < 0 ? F : F - 1) * std::hypot(Ex, Ez) : 0;
	}

	double RideMap::Yard(const Pad& P, double X, double Z) const { const double Dx = X - P.X, Dz = Z - P.Z; if (P.bRound) return std::hypot(std::max(0.0, std::abs(Dx * P.Dx + Dz * P.Dz) - (P.Along - P.Deep)), Dz * P.Dx - Dx * P.Dz) - P.Deep; const double A = std::abs(Dx * P.Dx + Dz * P.Dz) - P.Along, B = std::abs(Dz * P.Dx - Dx * P.Dz) - P.Deep; return A > 0 && B > 0 ? std::hypot(A, B) : std::max(A, B); }
	const Pad* RideMap::PadNear(double X, double Z) const { const Pad* Best = nullptr; double Least = 40; for (const Pad& P : Yards) { if (!P.bRound) { if (std::abs(X - P.X) < 70 && std::abs(Z - P.Z) < 70) return &P; continue; } if (const double D = Yard(P, X, Z); D < Least) { Least = D; Best = &P; } } return Best; } // of two yards side by side the nearer one

	RideMap::Laid RideMap::Lay(const RoadSpot& Q) const
	{
		const TrackSpot* A = Q.Index >= 0 ? TrackAt(Q.Index) : nullptr; if (!A) return {}; const TrackSpot* B = TrackAt(StepAlong(Q.Index, 1)); const RoadLine& R = Roads[Of[size_t(Lap)]]; const size_t S = Q.Lat > 0; const double Half = Pts[size_t(Q.Index)].Half, Out = std::abs(Q.Lat) - Half; Laid L; L.Along = (Q.Index - R.From + Q.T) * double(R.Gap);
		if (Out <= 0) return L;
		if (Out < KerbWide) { L.Kerb = Mix(A->Kerb[S], B->Kerb[S], Q.T); return L; }
		const double Bed = Mix(A->Bed[S], B->Bed[S], Q.T), Far = Mix(A->Far[S], B->Far[S], Q.T) - Half, Mid = Mix(BedFrom, Far, .5), W = (Far - BedFrom) / 2 * Bed; if (Bed > .03) L.Bed = Clamp((W - std::abs(Out - Mid)) / .35, 0, 1); return L;
	}

	Surface RideMap::Sample(double X, double Z, double Y) const
	{
		const RoadSpot Q = Road(X, Z, Y); const double A = std::abs(Q.Lat); const RoadKind Kind = Q.Index >= 0 ? Pts[size_t(Q.Index)].Kind : RoadKind::Ground;
		const double On = Q.Index >= 0 && !(Q.Past > 1) ? A - (DivideAt(Q.Index) > 0 ? double(Q.Lat < 0 ? Pts[size_t(Q.Index)].Left : Pts[size_t(Q.Index)].Right) + Under : Kind == RoadKind::Tunnel ? TunnelWall : Pts[size_t(Q.Index)].Half + (Kind == RoadKind::Bridge ? .6 : 0)) : 99, Flat = Q.Index >= 0 ? Q.Height + Q.Lat * Q.Bank : 0;
		if (On < 0) return {Flat, true};
		if (double Own_; Added && Added->Level(X, Z, Own_)) { if (On < Flare && Kind == RoadKind::Ground) Own_ = Mix(Flat, Own_, Smooth(0, Flare, On)); return {Own_, true}; } // a drive leaves the road at the road's own height
		if (const CornerSpot C = CornerAt(X, Z); C.Out < 0) return {C.Flat, true};
		const Laid Own = Track.empty() ? Laid() : Lay(Q); if (Own.Kerb > .05) return {Flat + KerbRise(On, Own.Along) * Own.Kerb, true};
		for (const Pad& P : Yards) if (const double E = Yard(P, X, Z); E < 0 || (P.bRound && Kind == RoadKind::Ground && E < Flare && On < Flare && Joined(E, On) < 0)) return {P.bRound && Kind == RoadKind::Ground && On < Flare ? YardLevel(E, On, P.Height, Flat) : P.Height, true};
		if (Kind == RoadKind::Tunnel && On < 3) return {Flat, false};
		double H = Land(X, Z); if (On < 1.2 && Kind == RoadKind::Ground) H = Mix(Flat, H, Smooth(0, 1.2, On)); if (Own.Bed > 0) return {H + (BedHigh - BedSinks) * Own.Bed, false, Own.Bed}; if (On > 8 && Streets.At(X, Z)) return {H + Streets.Kerb(X, Z) * Smooth(8, 9, On), true}; return {H, false};
	}

	// Which way the ground faces. A sheer drop or a wall right beside a point, such as the edge of a bridge, says nothing about the ground at the point itself.
	Vec RideMap::Normal(double X, double Z, double Y) const
	{
		const double E = .35, H = Sample(X, Z, Y).Height; const auto Lean = [H](double A, double B) { A -= H; B = H - B; const bool P = std::abs(A) > .7, Q = std::abs(B) > .7; return P && Q ? 0 : P ? B * 2 : Q ? A * 2 : A + B; };
		const double Hx = Lean(Sample(X + E, Z, Y).Height, Sample(X - E, Z, Y).Height), Hz = Lean(Sample(X, Z + E, Y).Height, Sample(X, Z - E, Y).Height); return Vec{-Hx / (2 * E), 1, -Hz / (2 * E)}.Unit();
	}

	std::optional<int> RideMap::Side(double X, double Z, double Y) const { const RoadSpot Q = Road(X, Z, Y); return Q.Index >= 0 && Pts[size_t(Q.Index)].bOpen ? 0 : Q.Lat < 0 ? -1 : 1; }

	// The end of the middle barrier, where it stops for an opening, when it is close by.
	std::optional<Post> RideMap::Stub(double X, double Z, double Y) const
	{
		if (!(Middle > 0)) return std::nullopt;
		const RoadSpot Q = Road(X, Z, Y); if (!(std::abs(Q.Lat) < 8) || !(DivideAt(Q.Index) > 0)) return std::nullopt;
		for (int K = -3; K <= 4; K++) { const int I = StepAlong(Q.Index, K); if (std::abs(K - Q.T) <= 3 && Pts[size_t(I)].bOpen != Pts[size_t(StepAlong(I, -1))].bOpen) return Post{Pts[size_t(I)].X, Pts[size_t(I)].Z, .5}; }
		return std::nullopt;
	}

	bool RideMap::Clear(const RoadSpot& On, double Out, double Long) const
	{
		if (DivideAt(On.Index) > 0) return On.Index >= 0 && Out > Middle + Long && Out < double(std::min(Pts[size_t(On.Index)].Left, Pts[size_t(On.Index)].Right)) - Long;
		return On.Index >= 0 && Out < BigNumber && !PadNear(Pts[size_t(On.Index)].X, Pts[size_t(On.Index)].Z) && Out < Pts[size_t(On.Index)].Half - Long + .5;
	}

	// Everything solid within Far metres of a place, each once and in the order of the file.
	template <class F> void RideMap::EachThing(double X, double Z, double Far, F&& Do) const
	{
		std::array<int, 96> Seen; size_t Many = 0; for (int64_t U = Cell(X - Far, 64), Ue = Cell(X + Far, 64); U <= Ue; U++) for (int64_t V = Cell(Z - Far, 64), Ve = Cell(Z + Far, 64); V <= Ve; V++) if (const auto At = Walls.find(Key(U, V)); At != Walls.end()) for (const int I : At->second) if (Many < Seen.size()) Seen[Many++] = I;
		std::sort(Seen.begin(), Seen.begin() + std::ptrdiff_t(Many)); for (size_t K = 0; K < Many; K++) if (!K || Seen[K] != Seen[K - 1]) if (!Do(Things[size_t(Seen[K])])) return;
	}

	bool RideMap::Solids(double X, double Z, double Far, std::vector<Solid>& Out, double Y) const { const bool bFree = OwnSolids(X, Z, Far, Out, Y); if (Added) Added->Walls(X, Z, Far, Out); return bFree; }
	bool RideMap::OwnSolids(double X, double Z, double Far, std::vector<Solid>& Out, double Y) const
	{
		EachThing(X, Z, Far, [&](const Solid& S) { const double Dx = X - S.X, Dz = Z - S.Z, U = Dx * S.Ux + Dz * S.Uz, V = Dz * S.Ux - Dx * S.Uz; if (std::hypot(std::max(0.0, std::abs(U) - S.A), std::max(0.0, std::abs(V) - S.B)) < Far) Out.push_back(S); return true; });
		return bMixed ? !(DivideAt(Road(X, Z, Y).Index) > 0) : !(Middle > 0); // with a barrier in the middle, every corner of a car stays on the side its own middle is on
	}

	// Depth past whatever stands beside the road or in the middle of it, and the direction that pushes back. SideOf is the side of the middle barrier the car is on.
	Barrier RideMap::RailAt(double X, double Z, std::optional<int> SideOf, double Y) const
	{
		if (double H; Added && Added->Level(X, Z, H)) return {};
		const RoadSpot Q = Road(X, Z, Y); const double Middle_ = DivideAt(Q.Index); const Pad* P = PadNear(X, Z); const bool bYard = P && !P->bRound;
		if (std::optional<Barrier> Hit; (bYard || Streets.Wide) && SideOf) { EachThing(X, Z, .01, [&](const Solid& S)
		{
			const double Dx = X - S.X, Dz = Z - S.Z, U = Dx * S.Ux + Dz * S.Uz, V = Dz * S.Ux - Dx * S.Uz, Ou = S.A - std::abs(U), Ov = S.B - std::abs(V); if (Ou <= 0 || Ov <= 0) return true;
			const bool bAlong = Ou < Ov; const double E = (bAlong ? U : V) < 0 ? -1 : 1; Hit = Barrier{std::min(Ou, Ov), E * (bAlong ? S.Ux : -S.Uz), E * (bAlong ? S.Uz : S.Ux)}; return false;
		}); if (Hit) return *Hit; }
		if (bYard && (Q.Index < 0 || Q.Lat * P->Side > Pts[size_t(Q.Index)].Half + Away)) // the edge of a station's paving, except towards the road
		{
			const double Dx = X - P->X, Dz = Z - P->Z, U = Dx * P->Dx + Dz * P->Dz, V = (Dz * P->Dx - Dx * P->Dz) * P->Side, Ou = std::abs(U) - P->Along - .4, Ov = V - P->Deep - .4, Over = std::max(Ou, Ov);
			if (Over > 0 && Over < 4) { const double E = Sign(U); return Ou > Ov ? Barrier{Over, -E * P->Dx, -E * P->Dz} : Barrier{Over, P->Dz * P->Side, -P->Dx * P->Side}; }
		}
		const RoadPoint* R = Q.Index < 0 ? nullptr : &Pts[size_t(Q.Index)]; const double S = R && Middle_ > 0 && SideOf && *SideOf ? *SideOf : Q.Lat < 0 ? -1 : 1, Lat = Q.Lat * S, Edge = !R ? 0 : double(S > 0 ? R->Right : R->Left);
		if (R && Middle_ > 0 && Lat <= Middle_) { const double Deep = R->bOpen ? -double(S > 0 ? R->Left : R->Right) - Lat : Middle_ - Lat; if (Deep > 0) return {Deep, -Q.Dz * S, Q.Dx * S}; return {}; }
		if (Lat <= Edge) return {};
		if (bMixed && R) { const double In = Lat - Edge; if (!Stands(S > 0 ? R->GuardRight : R->GuardLeft) || Q.Past > 0 || In > 1.4) return {}; return In < .8 ? Barrier{In, Q.Dz * S, -Q.Dx * S} : Barrier{1.4 - In, -Q.Dz * S, Q.Dx * S}; } // the big map is open country: only what stands there stops a car, and from either side
		if (P && P->bRound) { const double Past = Yard(*P, X, Z), L = Past + P->Deep, Run = P->Along - P->Deep, On = Clamp((X - P->X) * P->Dx + (Z - P->Z) * P->Dz, -Run, Run), Hx = P->X + P->Dx * On, Hz = P->Z + P->Dz * On; if (Past < 0 || (R && Joined(Past, Lat - R->Half) < 0)) return {}; if (Past < Lat - Edge) return {Past, (Hx - X) / L, (Hz - Z) / L}; }
		if (R && (Middle > 0 || Lat < Edge + 4)) return {Lat - Edge, Q.Dz * S, -Q.Dx * S};
		return {};
	}

	void RideMap::ReadNames(const std::string& Text)
	{
		Said.clear(); std::istringstream All(Text); for (std::string Row; std::getline(All, Row);) { std::istringstream In(Row); Name N; if (!(In >> N.Kind) || !(N.Kind == "road" ? bool(In >> N.Line) : bool(In >> N.X >> N.Z))) continue; std::getline(In >> std::ws, N.Is); while (!N.Is.empty() && N.Is.back() == '\r') N.Is.pop_back(); if (!N.Is.empty() && N.Line < int(Roads.size())) Said.push_back(N); }
	}
	Place RideMap::OnRoad(int Point, int Lane) const
	{
		const RoadPoint& P = Pts[size_t(Point)]; const auto& Lanes = Roads[Of[size_t(Point)]].Lanes; size_t I = size_t(std::clamp(std::abs(Lane), 1, 4)) - 1; while (I && Lanes[I] == 0) I--;
		const double Out = double(Lanes[I]) * (Lane < 0 ? -1 : 1); return {P.X - P.Dz * Out, P.Z + P.Dx * Out, std::atan2(double(-P.Dx), double(-P.Dz)) + (Lane < 0 ? Pi : 0)};
	}
}
