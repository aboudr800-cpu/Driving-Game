// The big map: every road driven from end to end both ways, off the highway and onto it by every ramp, under every bridge and over it.
//    World world.ride [part of parts]
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include "../Source/ForARide/Driving/CarPhysics.h"
#include "../Source/ForARide/Driving/RideMap.h"
using namespace Ride;
static int Checks = 0, Wrong = 0; static void Check(bool b, const char* What, double A = 0, double B = 0, double C = 0) { Checks++; if (!b && ++Wrong < 40) std::printf("WRONG %s (%.1f %.1f %.2f)\n", What, A, B, C); }
struct Mark { double X, Y, Z, V; };
static std::vector<Mark> Way(const RideMap& M, int Line, int From, int To, double Lat) // points From to To (either way round) of a line, Lat metres right of the way driven
{
	std::vector<Mark> W; const RoadLine& L = M.Lines()[size_t(Line)]; const int D = To >= From ? 1 : -1; for (int I = From; I != To + D; I += D) { const int N = L.bLoop ? ((I % L.Count) + L.Count) % L.Count : I; if (!L.bLoop && (I < 0 || I >= L.Count)) continue; const RoadPoint& P = M.Points()[size_t(L.From + N)]; const double O = Lat * D; W.push_back({P.X - P.Dz * O, P.Y + O * P.Bank, P.Z + P.Dx * O, 0}); } return W;
}
static void Drive(const RideMap& M, std::vector<Mark> W, double Fastest, const char* Name)
{
	const int N = int(W.size()); if (N < 12) return; std::vector<double> S(size_t(N), 0.); for (int I = 1; I < N; I++) S[size_t(I)] = S[size_t(I - 1)] + std::hypot(W[size_t(I)].X - W[size_t(I - 1)].X, W[size_t(I)].Z - W[size_t(I - 1)].Z);
	const auto At = [&](int I) { return W[size_t(std::clamp(I, 0, N - 1))]; }; for (int I = 0; I < N; I++) { const int K = 4; const Mark A = At(I - K), B = At(I), C = At(I + K); const double T = std::abs(std::remainder(std::atan2(C.Z - B.Z, C.X - B.X) - std::atan2(B.Z - A.Z, B.X - A.X), 2 * Pi)), L = (std::hypot(B.X - A.X, B.Z - A.Z) + std::hypot(C.X - B.X, C.Z - B.Z)) / 2; W[size_t(I)].V = I < K || I >= N - K ? Fastest : std::min(Fastest, std::sqrt(2.6 / std::max(T / std::max(L, .1), 1e-4))); }
	for (int I = N - 2; I >= 0; I--) W[size_t(I)].V = std::min(W[size_t(I)].V, std::sqrt(std::pow(W[size_t(I + 1)].V, 2) + 2 * 2.2 * (S[size_t(I + 1)] - S[size_t(I)])));
	CarPhysics C(Cars()[0].Fitted({}), M); C.Launch({W[0].X, W[0].Z, std::atan2(-(W[2].X - W[0].X), -(W[2].Z - W[0].Z))}, W[0].V * .9); C.Pos.Y = W[0].Y + C.S.CgHeight + .03; int I = 0; double Air = 0, Hit = 0, Off = 0, Up = 0, Slow = 0; Vec OffAt, UpAt, HitAt, AirAt; double AirMost = 0; Input D;
	for (int Step = 0; Step < 240 * 4000 && I < N - 4; Step++)
	{
		while (I < N - 2 && std::pow(W[size_t(I + 1)].X - C.Pos.X, 2) + std::pow(W[size_t(I + 1)].Z - C.Pos.Z, 2) <= std::pow(W[size_t(I)].X - C.Pos.X, 2) + std::pow(W[size_t(I)].Z - C.Pos.Z, 2)) I++;
		if (Step % 4 == 0)
		{
			const double V = C.Speed(); int J = I; while (J < N - 1 && S[size_t(J)] - S[size_t(I)] < 5 + V * .42) J++; const Vec To{W[size_t(J)].X - C.Pos.X, 0, W[size_t(J)].Z - C.Pos.Z}; const double A = To.X * C.Right.X + To.Z * C.Right.Z, B = To.X * C.Fwd.X + To.Z * C.Fwd.Z, Bend = 2 * A / std::max(1., A * A + B * B); D.Steer = Clamp(std::atan(Bend * C.S.Wheelbase) * (1 + V * V / 1100) / .5, -1, 1); const double E = W[size_t(I)].V - V; D.Throttle = Clamp(E * .5 + .15, 0, 1); D.Brake = E < -.6 ? Clamp(-E * .22, 0, 1) : 0;
			const Mark &P = W[size_t(I)], &Q = W[size_t(std::min(N - 1, I + 1))]; const double Gx = Q.X - P.X, Gz = Q.Z - P.Z, L = std::max(1e-6, std::hypot(Gx, Gz)), O = std::abs((C.Pos.X - P.X) * Gz - (C.Pos.Z - P.Z) * Gx) / L; if (O > Off) { Off = O; OffAt = C.Pos; }
			const double T = Clamp(((C.Pos.X - P.X) * Gx + (C.Pos.Z - P.Z) * Gz) / L / L, 0, 1), Hd = std::abs(C.Pos.Y - C.S.CgHeight - Mix(P.Y, Q.Y, T)); if (S[size_t(I)] > 10 && Hd > Up) { Up = Hd; UpAt = C.Pos; }
		}
		C.Step(D); if (C.Hit > Hit) { Hit = C.Hit; HitAt = C.Pos; } Air = C.GroundedWheels == 0 ? Air + 1 / 240. : 0; if (Air > AirMost) { AirMost = Air; AirAt = C.Pos; } Slow = C.Speed() < 1 ? Slow + 1 / 240. : 0; if (Slow > 8) break;
	}
	char T[200]; const auto Say = [&](const char* What) { std::snprintf(T, sizeof T, "%s: %s", Name, What); return T; };
	Check(I >= N - 4, Say("never gets there"), C.Pos.X, C.Pos.Z, double(I) / N); Check(Hit < .5, Say("runs into something"), HitAt.X, HitAt.Z, Hit); Check(Off < 2.6, Say("leaves its lane"), OffAt.X, OffAt.Z, Off); Check(Up < .8, Say("not at the road's height"), UpAt.X, UpAt.Z, Up); Check(AirMost < .3, Say("in the air"), AirAt.X, AirAt.Z, AirMost);
}
int main(int Count, char** Names)
{
	if (Count < 2) return 2; std::ifstream F(Names[1], std::ios::binary); const std::vector<char> Raw((std::istreambuf_iterator<char>(F)), {}); RideMap M; if (!M.Read(reinterpret_cast<const uint8_t*>(Raw.data()), Raw.size())) { std::puts("the map file cannot be read"); return 1; }
	const int Part = Count > 3 ? std::atoi(Names[2]) : 0, Parts = Count > 3 ? std::atoi(Names[3]) : 1; const auto& L = M.Lines(); const auto& P = M.Points(); Check(M.Mixed() && L[0].bDivided && L[0].bLoop && M.Divide() == 0 && M.DivideAt(0) > 0 && M.DivideAt(L[1].From) == 0, "a mixed map"); int Nr = 0; const auto Mine = [&] { return Nr++ % Parts == Part; };
	// Where one road runs over another: each at its own height, whatever the other is.
	if (!Part) { int Over = 0; for (size_t K = 1; K < L.size(); K++) for (int I = L[K].From; I < L[K].From + L[K].Count; I++) { const RoadPoint& Q = P[size_t(I)]; if (Q.Kind != RoadKind::Bridge) continue; const RoadSpot Low = M.Road(Q.X, Q.Z, Q.Y - 5), High = M.Road(Q.X, Q.Z, Q.Y + .5); if (Low.Index < 0 || M.LineOf(Low.Index) != 0 || std::abs(Low.Lat) > 15) continue; Over++; Check(M.LineOf(High.Index) == int(K), "on the bridge", Q.X, Q.Z); Check(std::abs(M.Sample(Q.X, Q.Z, Q.Y + .5).Height - Q.Y) < .1, "the bridge's height", Q.X, Q.Z); const double Under = Q.Y - M.Sample(Q.X, Q.Z, Q.Y - 5).Height; Check(Under > 5.6 && Under < 9, "room under it", Q.X, Q.Z, Under); } std::printf("%d places on bridges over the highway\n", Over); Check(Over > 100, "bridges over the highway", Over); }
	for (int K = 0; K < int(L.size()); K++)
	{
		const RoadLine& R = L[size_t(K)]; char Name[60];
		if (R.bDivided) { for (int Side : {1, -1}) for (int A = 0; A < 4; A++) if (Mine()) { const int From = R.Count * A / 4, To = R.Count * (A + 1) / 4; std::snprintf(Name, sizeof Name, "highway %d %d", Side, A); Drive(M, Side > 0 ? Way(M, K, From, To, 6.8) : Way(M, K, To, From, 6.8), 45, Name); } continue; }
		if (!R.bOneWay) { for (int Side : {1, -1}) for (int A = 0; A * 2500 < R.Count; A++) if (Mine()) { const int From = A * 2500 + (K == 15 ? 14 : 0) /* the race park's own road ends among the parked cars */, To = std::min(R.Count - 1, From + 2500); std::snprintf(Name, sizeof Name, "road %d %+d from %d", K, Side, From); Drive(M, Side > 0 ? Way(M, K, From, To, double(R.Lanes[0])) : Way(M, K, To, From, double(R.Lanes[0])), 27, Name); } continue; }
		if (!Mine()) continue; std::vector<Mark> W = Way(M, K, 0, R.Count - 1, 0); const auto Join = [&](bool bStart) { const RoadPoint& T = P[size_t(bStart ? R.From : R.From + R.Count - 1)]; int B = 0; double Best = 1e18; for (int I = 0; I < L[0].Count; I++) { const RoadPoint& Q = P[size_t(I)]; const double D = std::pow(Q.X - T.X, 2) + std::pow(Q.Z - T.Z, 2); if (D < Best) { Best = D; B = I; } } return std::pair{B, std::sqrt(Best)}; };
		const auto [A, Da] = Join(true); const auto [B, Db] = Join(false); const bool bOff = Da < Db; const int At = bOff ? A : B; const RoadPoint &Q = P[size_t(At)], &T = P[size_t(bOff ? R.From : R.From + R.Count - 1)]; Check(std::min(Da, Db) < 16, "a ramp starts or ends beside the highway", T.X, T.Z, std::min(Da, Db)); const int Dir = T.Dx * Q.Dx + T.Dz * Q.Dz > 0 ? 1 : -1; const double Lat = std::min(Da, Db);
		if (bOff) { std::vector<Mark> E = Way(M, 0, At - 45 * Dir, At - Dir, 10.4); for (size_t I = 0; I < E.size(); I++) { const double U = Clamp((double(I) - 18) / 24, 0, 1), O = (Lat - 10.4) * U * U * (3 - 2 * U) * Dir; const RoadPoint& G = P[size_t(M.StepAlong(At, (int(I) - 45) * Dir))]; E[I].X -= G.Dz * O; E[I].Z += G.Dx * O; E[I].Y += O * G.Bank; } W.insert(W.begin(), E.begin(), E.end()); }
		else { std::vector<Mark> E = Way(M, 0, At + Dir, At + 45 * Dir, 10.4); for (size_t I = 0; I < E.size(); I++) { const double U = 1 - Clamp((double(I) - 4) / 26, 0, 1), O = (Lat - 10.4) * U * U * (3 - 2 * U) * Dir; const RoadPoint& G = P[size_t(M.StepAlong(At, (int(I) + 1) * Dir))]; E[I].X -= G.Dz * O; E[I].Z += G.Dx * O; E[I].Y += O * G.Bank; } W.insert(W.end(), E.begin(), E.end()); }
		std::snprintf(Name, sizeof Name, "ramp %d", K); Drive(M, W, 24, Name);
	}
	std::printf("%d checks, %d wrong\n", Checks, Wrong); return Wrong != 0;
}
