#include "Roads.h"

namespace Ride
{
	static constexpr double Before = 14, SlipBefore = 45, Endless = std::numeric_limits<double>::infinity(); // metres before and after a meeting of two strips where the turn starts and ends
	static constexpr double HighwayLanes[] = {3.2, 6.8, 10.4};
	static int Round(double X) { return int(std::floor(X + .5)); }

	bool Route::Add(double Px, double Pz, double Ax, double Az, double Low, double High, double Best, double Mid, int Point, int Going, double Lean)
	{
		if (N >= Most) return false;
		const size_t Q = size_t(N); if (N) { const double Far = std::hypot(Px - X[Q - 1], Pz - Z[Q - 1]); if (Far < .8) return true; S[Q] = S[Q - 1] + Far; } else S[0] = 0;
		X[Q] = Px; Z[Q] = Pz; Dx[Q] = Ax; Dz[Q] = Az; Lo[Q] = Low; Hi[Q] = High; Line[Q] = Best; Lane[Q] = Mid; I[Q] = Point; Way[Q] = Going; Bank[Q] = Lean; N++; return true;
	}
	void Route::Bend()
	{
		for (int J = 0; J < N; J++) { const size_t A = size_t(std::max(0, J - Span)), B = size_t(std::min(N - 1, J + Span)); K[size_t(J)] = B > A ? std::atan2(Dx[A] * Dz[B] - Dz[A] * Dx[B], Dx[A] * Dx[B] + Dz[A] * Dz[B]) / (S[B] - S[A]) : 0; }
	}
	void Route::Find(double Px, double Pz, OnRoute& Out, int From, int To) const
	{
		if (To < 0) To = N - 1;
		double Best = 1e18; int B = From; for (int J = From; J <= To; J++) { const double A = X[size_t(J)] - Px, C = Z[size_t(J)] - Pz, Far = A * A + C * C; if (Far < Best) { Best = Far; B = J; } }
		const double On = (Px - X[size_t(B)]) * Dx[size_t(B)] + (Pz - Z[size_t(B)]) * Dz[size_t(B)]; int J = On >= 0 || B == 0 ? B : B - 1; if (J > N - 2) J = std::max(0, N - 2);
		const size_t A = size_t(J), C = A + 1; const double Ex = X[C] - X[A], Ez = Z[C] - Z[A]; double L = std::hypot(Ex, Ez); if (L == 0) L = 1; const double T = ((Px - X[A]) * Ex + (Pz - Z[A]) * Ez) / (L * L), U = Clamp(T, 0, 1);
		double Ax = Mix(Dx[A], Dx[C], U), Az = Mix(Dz[A], Dz[C], U), M = std::hypot(Ax, Az); if (M == 0) M = 1; Ax /= M; Az /= M;
		Out.I = J; Out.T = U; Out.S = S[A] + T * L; Out.Dx = Ax; Out.Dz = Az; Out.R = (Px - X[A] - Ex * U) * -Az + (Pz - Z[A] - Ez * U) * Ax; Out.Off = std::sqrt(Best);
	}
	double Route::At(const Row& List, double Along, int Hint) const
	{
		int J = Hint; while (J < N - 2 && S[size_t(J + 1)] < Along) J++; while (J > 0 && S[size_t(J)] > Along) J--; const size_t A = size_t(J); double L = S[A + 1] - S[A]; if (L == 0) L = 1; return Mix(List[A], List[A + 1], Clamp((Along - S[A]) / L, 0, 1));
	}
	int Route::Index(double Along) const { int A = 0, B = N - 1; while (B - A > 1) { const int M = (A + B) >> 1; if (S[size_t(M)] > Along) B = M; else A = M; } return A; }

	RoadNet::RoadNet(const RideMap& W) : World(W), bHighway(!W.Mixed() && W.Divide() > 0), bMixed(W.Mixed()), Gap(3)
	{
		const auto& P = W.Points(); const auto& R = W.Lines(); const int N = R[0].Count;
		if (bHighway)
		{
			double Long = 0; for (int I = 0; I < N; I++) { const RoadPoint &A = P[size_t(I)], &B = P[size_t((I + 1) % N)]; Long += std::hypot(double(B.X) - A.X, double(B.Y) - A.Y, double(B.Z) - A.Z); } Gap = Long / N; // as the traffic measures it; the file gives only about how far apart the points are
			Strips = {{0, N, true, 1}, {0, N, true, -1}};
			for (int I = 0; I < N; I++) if (P[size_t(I)].bOpen && !P[size_t(W.StepAlong(I, -1))].bOpen) { int Long_ = 0; while (Long_ < N && P[size_t(W.StepAlong(I, Long_))].bOpen) Long_++; const int C = W.StepAlong(I, Long_ / 2); Meets.push_back({{0, C, 0}, {1, C, 0}, true}); } // the middle of every opening in the barrier
		}
		else if (bMixed) Join();
		else
		{
			Gap = std::max(1, Round(double(R[0].Gap))); for (const RoadLine& L : R) { Strips.push_back({L.From, L.Count, L.bLoop, 0}); LaneMid.push_back(std::round(double(L.Lanes[0]) * 1000) / 1000); }
			for (int K = 0; K < int(R.size()); K++) if (!R[size_t(K)].bLoop) for (const int End : {0, 1}) // where a road ends against another one, they meet
			{
				const RoadLine& L = R[size_t(K)]; const int Tip = End ? L.From + L.Count - 1 : L.From; const RoadPoint& T = P[size_t(Tip)]; double Least = 9 * 9; int At = -1;
				for (int I = 0; I < int(P.size()); I++) { if (I >= L.From && I < L.From + L.Count) continue; const double A = double(P[size_t(I)].X) - T.X, B = double(P[size_t(I)].Z) - T.Z; if (A * A + B * B < Least) { Least = A * A + B * B; At = I; } }
				if (At >= 0) Meets.push_back({{StripOf(At), At, 0}, {K, Tip, End ? -1 : 1}, false});
			}
		}
		Most = bHighway ? 150 : std::min(MostPoints, Round(450 / Gap)); Span_ = bHighway ? 2 : std::max(2, Round(6 / Gap)); // the same metres on every map
		for (int K = 0; K < int(Strips.size()); K++) Lines.push_back(Best(K));
		Ends.resize(Strips.size()); for (int K = 0; K < int(Meets.size()); K++) { Ends[size_t(Meets[size_t(K)].A.Strip)].push_back(K * 2); Ends[size_t(Meets[size_t(K)].B.Strip)].push_back(K * 2 + 1); }
		const size_t Places = Meets.size() * 2; Stand.resize(Places); First.resize(Places); Head.resize(Places); Done.resize(Places);
	}

	// The big map: the two halves of its highway, every other road, and where they come together.
	void RoadNet::Join()
	{
		const RideMap& W = World; const auto& P = W.Points(); const auto& R = W.Lines(); Gap = 3; int Big_ = -1;
		for (int K = 0; K < int(R.size()); K++)
		{
			const RoadLine& L = R[size_t(K)]; FirstOf.push_back(int(Strips.size())); const double G = double(L.Gap); LaneMid.push_back(double(L.Lanes[0]));
			if (!L.bDivided) { Strips.push_back({L.From, L.Count, L.bLoop, L.bOneWay ? 1 : 0, false, G, 0, L.bQuiet}); continue; }
			Big_ = K; LaneMid.push_back(LaneMid.back()); const double M = W.DivideAt(L.From); const int S = int(Strips.size()); Strips.push_back({L.From, L.Count, L.bLoop, 1, true, G, M}); Strips.push_back({L.From, L.Count, L.bLoop, -1, true, G, M});
			for (int I = L.From; I < L.From + L.Count; I++) if (P[size_t(I)].bOpen && !P[size_t(W.StepAlong(I, -1))].bOpen) { int Long_ = 0; while (Long_ < L.Count && P[size_t(W.StepAlong(I, Long_))].bOpen) Long_++; const int C = W.StepAlong(I, Long_ / 2); Meets.push_back({{S, C, 0}, {S + 1, C, 0}, true}); }
		}
		for (int K = 0; K < int(R.size()); K++) if (!R[size_t(K)].bLoop) for (const int End : {0, 1})
		{
			const RoadLine& L = R[size_t(K)]; const int Tip = End ? L.From + L.Count - 1 : L.From; const RoadPoint& T = P[size_t(Tip)]; double Least = 9 * 9, Beside = 900; int At = -1, Hw = -1;
			for (int Q = 0; Q < int(R.size()); Q++)
			{
				const RoadLine& O = R[size_t(Q)]; if (Q == K || O.bOneWay || (O.bDivided && !L.bOneWay)) continue;
				for (int I = O.From; I < O.From + O.Count; I++) { const double A = double(P[size_t(I)].X) - T.X, B = double(P[size_t(I)].Z) - T.Z, D = A * A + B * B; if (O.bDivided) { if (D < Beside) { Beside = D; Hw = I; } } else if (D < Least) { Least = D; At = I; } }
			}
			const int Out = L.bOneWay ? End ? 0 : 1 : End ? -1 : 1; if (At >= 0) { Meets.push_back({{StripOf(At), At, 0}, {FirstOf[size_t(K)], Tip, L.bOneWay && End ? -1 : Out}, false}); continue; }
			if (Hw < 0) continue; const int Way = double(T.Dx) * P[size_t(Hw)].Dx + double(T.Dz) * P[size_t(Hw)].Dz > 0 ? 1 : -1; Meets.push_back({{FirstOf[size_t(Big_)] + (Way < 0), Hw, Way}, {FirstOf[size_t(K)], Tip, End ? -1 : 1}, false, true});
		}
	}

	void RoadNet::Spot(double X, double Z, Stop& Out, double Y) const
	{
		const RoadSpot Q = World.Road(X, Z, Y); if (Q.Index < 0 || !(Q.Lat < Endless)) { Out.bOn = false; Out.Strip = -1; Out.I = -1; Out.Lat = Endless; return; }
		Out.I = Q.Index; Out.T = Q.T; Out.Lat = Q.Lat; Out.Dx = Q.Dx; Out.Dz = Q.Dz;
		if (bHighway || (bMixed && World.DivideAt(Q.Index) > 0)) { Out.Strip = (bMixed ? StripOf(Q.Index) : 0) + (Q.Lat < 0 ? 1 : 0); Out.bOn = std::abs(Q.Lat) < Rail + .6; } else { Out.Strip = StripOf(Q.Index); Out.bOn = std::abs(Q.Lat) < double(World.Points()[size_t(Q.Index)].Half) + 2.4 && !(Q.Past > 3); }
	}
	double RoadNet::Left(int Strip, int I) const { if (Big(Strip)) return SideOf(Strip) > 0 ? Median : -Rail; const RoadPoint& P = World.Points()[size_t(I)]; return -std::min(double(P.Left), double(P.Half) + .5); }
	double RoadNet::Right(int Strip, int I) const { if (Big(Strip)) return SideOf(Strip) > 0 ? Rail : -Median; const RoadPoint& P = World.Points()[size_t(I)]; return std::min(double(P.Right), double(P.Half) + .5); }
	double RoadNet::Lane(int Strip, int, int Way, double Near) const
	{
		if (!Big(Strip)) return LaneMid[size_t(Strip)];
		if (Strips[size_t(Strip)].Side != Way) return -13.4;
		double B = HighwayLanes[1]; if (Near < NoLane) for (const double L : HighwayLanes) if (std::abs(L - Near) < std::abs(B - Near)) B = L; return B;
	}

	// The best line along a strip: the one that bends least, using the width there is. Each point is moved until the line bends there as much as halfway
	// between its neighbours, first with points far apart and then closer and closer (after R. Coulom's way of finding racing lines).
	std::vector<float> RoadNet::Best(int Strip) const
	{
		const auto& P = World.Points(); const Ribbon& Of = Strips[size_t(Strip)]; const int From = Of.From, N = Of.N; const bool bLoop = Of.bLoop, bWide = Big(Strip), bBack = bWide && Of.Side < 0; std::vector<float> Lat(size_t(N), bWide ? float((bBack ? -1 : 1) * HighwayLanes[1]) : 0.f), Out(size_t(N), 0.f);
		const auto Id = [&, F = From, C = N, bL = bLoop](int K) { return bL ? F + ((K % C) + C) % C : F + std::clamp(K, 0, C - 1); }; const double Keep = 1.6; const auto A = [&](int I) { return bWide ? bBack ? -11.2 : 2.4 : Left(Strip, I) + Keep; }; const auto B = [&](int I) { return bWide ? bBack ? -2.4 : 11.2 : Right(Strip, I) - Keep; }; // on the highway it keeps to the lanes and leaves the shoulders alone
		struct V { double X, Z; }; const auto At = [&, F = From](int K) { const int I = Id(K); const RoadPoint& Q = P[size_t(I)]; const double L = double(Lat[size_t(I - F)]); return V{double(Q.X) - double(Q.Dz) * L, double(Q.Z) + double(Q.Dx) * L}; };
		const auto Curve = [](const V& C, const V& D, const V& E) { const double Ux = D.X - C.X, Uz = D.Z - C.Z, Vx = E.X - D.X, Vz = E.Z - D.Z, Wx = E.X - C.X, Wz = E.Z - C.Z, M = std::sqrt((Ux * Ux + Uz * Uz) * (Vx * Vx + Vz * Vz) * (Wx * Wx + Wz * Wz)); return M > 1e-9 ? 2 * (Ux * Vz - Uz * Vx) / M : 0; };
		for (const int G : {32, 16, 8, 4, 2}) for (int Pass = 0, Passes = int(std::ceil(14 + 30 / std::sqrt(double(G)))); Pass < Passes; Pass++)
		{
			const int Last = bLoop ? N : N - 1 - G; for (int K = bLoop ? 0 : G; K < Last; K += G)
			{
				const int I = Id(K); const size_t J = size_t(I - From); const V La = At(K - G), Here = At(K), Lc = At(K + G); const double K0 = bLoop || K - 2 * G >= 0 ? Curve(At(K - 2 * G), La, Here) : 0, K1 = bLoop || K + 2 * G < N ? Curve(Here, Lc, At(K + 2 * G)) : 0, Want = (K0 + K1) / 2;
				// The bend at this point grows evenly with how far it is moved to the side, so two tries tell where it has to be.
				const double On = double(Lat[J]), Now = Curve(La, Here, Lc); Lat[J] = float(On + .5); const double There = Curve(La, At(K), Lc), Rate = (There - Now) / .5, To = std::abs(Rate) > 1e-9 ? On + (Want - Now) / Rate : On; Lat[J] = float(Clamp(To, A(I), B(I)));
			}
			for (int K = 0; K < Last; K += G) for (int E = 1; E < G; E++) { const double U = double(Lat[size_t(Id(K) - From)]), W = double(Lat[size_t(Id(K + G) - From)]); const int I = Id(K + E); Lat[size_t(I - From)] = float(Clamp(Mix(U, W, double(E) / G), A(I), B(I))); }
		}
		for (int K = 0; K < N; K++) { double Sum = 0; for (int E = -2; E <= 2; E++) Sum += double(Lat[size_t(Id(K + E) - From)]); Out[size_t(K)] = float(Sum / 5); } return Out;
	}

	bool RoadNet::Put(Route& Out, int Strip, int I, int Way, double Taste, double R) const
	{
		const RoadPoint& P = World.Points()[size_t(I)]; const double Mid = Lane(Strip, I, Way, R), Line = double(Lines[size_t(Strip)][size_t(I - Strips[size_t(Strip)].From)]) * Way;
		return Out.Add(P.X, P.Z, double(P.Dx) * Way, double(P.Dz) * Way, Lo(Strip, I, Way), Hi(Strip, I, Way), Mix(Mid, Line, Taste), Mid, I, Way, double(P.Bank) * Way);
	}
	double RoadNet::Span(int Strip, int I, int J, int Way) const { const auto& S = Strips[size_t(Strip)]; const int D = (J - I) * Way; return S.bLoop ? ((D % S.N) + S.N) % S.N : D >= 0 ? D : Endless; }

	double RoadNet::Path(int Strip, int I, int J, int Way) const { const double D = Span(Strip, I, J, Way) * GapOf(Strip); return bMixed && Strips[size_t(Strip)].Side == -Way ? D * 12 : D; } // against the traffic only when it saves a lot

	Trip RoadNet::Find(const Stop& A, const Stop& B, int Way, double Turn)
	{
		Trip Out; Out.Way = Way; const int N = int(Meets.size()) * 2; if (A.Strip < 0 || B.Strip < 0) return Out;
		for (const int W : {1, -1}) if (A.Strip == B.Strip) { const double D = Path(A.Strip, A.I, B.I, W) + (W == Way ? 0 : Turn); if (D < Out.D) { Out.D = D; Out.Way = W; } }
		// Every meeting is two places, one on each strip, and going across costs a little. From place to place along the strips, nearest first.
		const auto Place = [&](int K) -> const Junction::End& { return K & 1 ? Meets[size_t(K >> 1)].B : Meets[size_t(K >> 1)].A; }; std::fill(Stand.begin(), Stand.end(), Endless); std::fill(Done.begin(), Done.end(), char(0));
		for (const int K : Ends[size_t(A.Strip)]) { const auto& P = Place(K); for (const int W : {1, -1}) { const double D = Path(A.Strip, A.I, P.I, W) + (W == Way ? 0 : Turn); if (D < Stand[size_t(K)]) { Stand[size_t(K)] = D; First[size_t(K)] = K >> 1; Head[size_t(K)] = W; } } }
		for (;;)
		{
			int K = -1; for (int Q = 0; Q < N; Q++) if (!Done[size_t(Q)] && Stand[size_t(Q)] < (K < 0 ? Out.D : Stand[size_t(K)])) K = Q; if (K < 0) break;
			const size_t C = size_t(K), O = C ^ 1; Done[C] = 1; const auto& P = Place(K); const double Over = Stand[C] + 25; if (Over < Stand[O]) { Stand[O] = Over; First[O] = First[C]; Head[O] = Head[C]; }
			for (const int W : {1, -1})
			{
				if (bMixed && Meets[C >> 1].bSlip && P.Out && W != P.Out) continue;
				for (const int Q : Ends[size_t(P.Strip)]) { const auto& T = Place(Q); const size_t E = size_t(Q); if (Q == K || Done[E]) continue; const double D = Stand[C] + Path(P.Strip, P.I, T.I, W); if (D < Stand[E]) { Stand[E] = D; First[E] = First[C]; Head[E] = Head[C]; } }
				if (P.Strip == B.Strip && B.Strip != A.Strip) { const double D = Stand[C] + Path(P.Strip, P.I, B.I, W); if (D < Out.D) { Out.D = D; Out.Way = Head[C]; Out.Meet = &Meets[size_t(First[C])]; } }
			}
		}
		return Out;
	}

	void RoadNet::Lay(Route& Out, const Stop& A, int Way, const Stop* B, int BWay, double Far, double Taste, const Chooser& Choose)
	{
		Out.Clear(); Out.Most = Most; Out.Span = Span_; int Strip = A.Strip, I = Way > 0 ? A.I : Next(A.I, 1); const double T0 = A.Lat; double R = T0 * Way; Trip Go; bool bPast = false; const auto On = [](int S, int J) { Stop P; P.Strip = S; P.I = J; return P; };
		if (B) { Go = Find(A, *B, Way); if (Go.Way != Way) I = Go.Way > 0 ? A.I : Next(A.I, 1); Way = Go.Way; R = T0 * Way; Out.D = Go.D; } else Out.D = Endless;
		I = Next(I, -Way); // one point behind the car, so that it is always between two
		for (int Guard = 0; Guard < 400 && !Out.Full() && Out.Length() < Far; Guard++)
		{
			const Junction* Meet = B && !bPast ? Go.Meet : nullptr; bool bTurned = false; const Junction::End* P = Meet ? Meet->A.Strip == Strip ? &Meet->A : &Meet->B : nullptr; const double Each = GapOf(Strip), Left_ = P ? Span(Strip, I, P->I, Way) * Each : Endless; const auto Ahead = [](const Junction& M) { return M.bSlip ? SlipBefore : Before; };
			if (!Meet && Choose) for (const int Nr : Ends[size_t(Strip)])
			{
				const Junction& M = Meets[size_t(Nr >> 1)]; const Junction::End* E = Nr & 1 ? &M.B : &M.A; if (E->Strip != Strip) continue; /* it has just turned off */
				const double D = Span(Strip, I, E->I, Way) * Each; if (D < Ahead(M) + Each && D >= Ahead(M)) if (const int Turn = Choose(M, *E, Strip, Way)) { const Going To = Across(Out, M, Strip, Way, Turn); Strip = To.Strip; I = To.I; Way = To.Way; bTurned = true; }
			}
			if (bTurned) continue;
			if (P && Left_ <= Ahead(*Meet) + Each)
			{
				const Junction::End& O = Meet->A.Strip == Strip ? Meet->B : Meet->A; const int Then = O.Out ? O.Out : B->Strip == O.Strip ? Find(On(O.Strip, O.I), *B, BWay ? BWay : 1, 30).Way : Find(On(O.Strip, O.I), *B, 1, 0).Way;
				const Going To = Across(Out, *Meet, Strip, Way, Then); Strip = To.Strip; I = To.I; Way = To.Way; Go = Find(On(Strip, I), *B, Way, 1e5); continue;
			}
			if (!Put(Out, Strip, I, Way, Taste, R)) break;
			if (B && Strip == B->Strip && Span(Strip, I, B->I, Way) == 0) bPast = true;
			const int N = Next(I, Way); if (N == I)
			{
				const Junction* Tip = nullptr; for (const Junction& M : Meets) if (!M.bBoth && M.B.Strip == Strip && M.B.I == I) { Tip = &M; break; } if (!Tip) { Out.bEnd = true; break; }
				int Turn = Choose ? Choose(*Tip, Tip->B, Strip, Way) : 0; if (!Turn) Turn = Tip->A.Out ? Tip->A.Out : 1; const Going To = Across(Out, *Tip, Strip, Way, Turn); Strip = To.Strip; I = To.I; Way = To.Way; if (B && !bPast) Go = Find(On(Strip, I), *B, Way, 1e5); continue;
			}
			I = N;
		}
		Out.Bend();
	}

	// Round the corner from one strip into the other, as a smooth curve. Returns where it comes out.
	RoadNet::Going RoadNet::Across(Route& Out, const Junction& Meet, int Strip, int Way, int Then) const
	{
		const bool bA = Meet.A.Strip == Strip; const Junction::End &P = bA ? Meet.A : Meet.B, &O = bA ? Meet.B : Meet.A; const int Steps = Round((Meet.bSlip ? SlipBefore : Before) / GapOf(O.Strip)), Back = Round((Meet.bSlip ? SlipBefore : Before) / GapOf(Strip)); int J = O.I, I = P.I; for (int K = 0; K < Steps; K++) J = Next(J, Then); for (int K = 0; K < Back; K++) I = Next(I, -Way);
		struct Spot_ { double X, Z, Dx, Dz; }; const auto Place = [&](int S, int Q, int E) { const RoadPoint& T = World.Points()[size_t(Q)]; const double Mid = Lane(S, Q, E) * E; return Spot_{double(T.X) - double(T.Dz) * Mid, double(T.Z) + double(T.Dx) * Mid, double(T.Dx) * E, double(T.Dz) * E}; };
		const Spot_ A = Place(Strip, I, Way), B = Place(O.Strip, J, Then); const double L = std::max(14., std::hypot(B.X - A.X, B.Z - A.Z)) * 1.15;
		if (Out.N) while (Out.N > 1 && (A.X - Out.X[size_t(Out.N - 1)]) * A.Dx + (A.Z - Out.Z[size_t(Out.N - 1)]) * A.Dz < 1) Out.N--;
		for (int K = 0; K <= 10; K++)
		{
			const double U = K / 10., U2 = U * U, U3 = U2 * U, H0 = 2 * U3 - 3 * U2 + 1, H1 = U3 - 2 * U2 + U, H2 = 3 * U2 - 2 * U3, H3 = U3 - U2, G0 = 6 * U2 - 6 * U, G1 = 3 * U2 - 4 * U + 1, G3 = 3 * U2 - 2 * U;
			const double X = H0 * A.X + H1 * A.Dx * L + H2 * B.X + H3 * B.Dx * L, Z = H0 * A.Z + H1 * A.Dz * L + H2 * B.Z + H3 * B.Dz * L, Vx = G0 * (A.X - B.X) + G1 * A.Dx * L + G3 * B.Dx * L, Vz = G0 * (A.Z - B.Z) + G1 * A.Dz * L + G3 * B.Dz * L; double M = std::hypot(Vx, Vz); if (M == 0) M = 1;
			if (!Out.Add(X, Z, Vx / M, Vz / M, -2.4, 2.4, 0, 0)) break;
		}
		return {O.Strip, Next(J, Then), Then};
	}

	void RoadNet::Retrace(Route& Out, const std::vector<Crumb>& Trail, int K) const
	{
		Out.Clear(); Out.Most = Most; Out.Span = Span_; for (size_t Q = size_t(std::max(0, K)); Q + 1 < Trail.size() && !Out.Full(); Q++) { const Crumb &A = Trail[Q], &B = Trail[Q + 1]; const double L = std::hypot(B.X - A.X, B.Z - A.Z); if (L > .5) Out.Add(A.X, A.Z, (B.X - A.X) / L, (B.Z - A.Z) / L, -2, 2, 0, 0); }
		Out.bEnd = true; Out.D = Out.Length(); Out.Bend();
	}
}
