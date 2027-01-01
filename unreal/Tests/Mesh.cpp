// Checks the triangles made of a map: the road is where the wheels feel it, no land comes through it, squares meet without gaps.  mesh <map.ride> [how many squares] [seed] [all: count the whole map too]
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <map>
#include <random>
#include "../Source/ForARide/World/RideMesh.h"
using namespace Ride;

static int64_t K2(double X, double Z) { return int64_t(std::floor(X)) * 1000003 + int64_t(std::floor(Z)); }

int main(int Count, char** Names)
{
	if (Count < 2) return 2;
	std::ifstream F(Names[1], std::ios::binary); const std::vector<char> Raw((std::istreambuf_iterator<char>(F)), {}); RideMap M; if (!M.Read(reinterpret_cast<const uint8_t*>(Raw.data()), Raw.size())) { std::puts("the map file cannot be read"); return 1; }
	const auto Now = [] { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); };
	const RideMesh W(M); std::mt19937 Rnd(Count > 3 ? uint32_t(std::atoi(Names[3])) : 7); const int Many = Count > 2 ? std::atoi(Names[2]) : 30; const auto Part01 = [&] { return double(Rnd()) / 4294967296.0; };
	std::vector<double> OnRoad, Beside_; int Asked = 0, Missing = 0, Through = 0, Gaps = 0, Holes = 0, Shown = 0, Down = 0, Blocked = 0, Rays = 0; size_t Tris = 0, Most = 0, Built = 0; double Time = 0; const auto Tell = [&](const char* What, double X, double Z, double D) { if (Shown++ < 40) std::printf("  %s at %.2f %.2f: %.3f (road %.2f, kind %d)\n", What, X, Z, D, W.At(X, Z).Outside, int(W.At(X, Z).Kind)); };
	for (int N = 0; N < Many; N++)
	{
		const size_t Start = Rnd() % M.Points().size(); const RoadPoint& P0 = M.Points()[Start]; const int I = int(std::floor(P0.X / 64)), J = int(std::floor(P0.Z / 64)); std::array<CellMesh, 9> C; double T = Now();
		for (int K = 0; K < 9; K++) W.Build(I + K % 3 - 1, J + K / 3 - 1, C[size_t(K)]);
		Time += Now() - T; Built += 9; for (const CellMesh& E : C) { Tris += E.Triangles(); Most = std::max(Most, E.Triangles()); }
		// Every triangle that can be driven or walked on, by the metre it covers.
		std::unordered_map<int64_t, std::vector<std::array<const MeshPoint*, 3>>> At[3]; const double X0 = I * 64., Z0 = J * 64.;
		for (const CellMesh& E : C) for (Skin S : {Skin::Asphalt, Skin::White, Skin::Yellow, Skin::Land, Skin::Paving, Skin::Concrete, Skin::Steel, Skin::Stone, Skin::Lining, Skin::Kerb, Skin::Gravel})
		{
			const MeshPart& P = E.Parts[size_t(S)]; for (size_t K = 0; K < P.Corners.size(); K += 3)
			{
				const std::array<const MeshPoint*, 3> A{&P.Points[P.Corners[K]], &P.Points[P.Corners[K + 1]], &P.Points[P.Corners[K + 2]]}; const auto [Lx, Hx] = std::minmax({A[0]->X, A[1]->X, A[2]->X}); const auto [Lz, Hz] = std::minmax({A[0]->Z, A[1]->Z, A[2]->Z}); const double Area = (double(A[1]->Z) - A[0]->Z) * (double(A[2]->X) - A[0]->X) - (double(A[1]->X) - A[0]->X) * (double(A[2]->Z) - A[0]->Z); if (S <= Skin::Paving && Area < -1e-3) Down++;
				if (Hx < X0 || Lx > X0 + 64 || Hz < Z0 || Lz > Z0 + 64) continue;
				for (int A_ = int(std::floor(Lx)); A_ <= int(std::floor(Hx)); A_++) for (int B = int(std::floor(Lz)); B <= int(std::floor(Hz)); B++) At[S > Skin::Paving ? 2 : S == Skin::Land][K2(A_, B)].push_back(A);
			}
		}
		const auto Top = [&](bool bLand, double X, double Z, double Below) { double Best = -1e9; const auto L = At[bLand].find(K2(X, Z)); if (L == At[bLand].end()) return Best; for (const auto& A : L->second) { const double Ax = A[0]->X, Az = A[0]->Z, Bx = A[1]->X - Ax, Bz = A[1]->Z - Az, Cx = A[2]->X - Ax, Cz = A[2]->Z - Az, D = Bx * Cz - Bz * Cx; if (std::abs(D) < 1e-12) continue; const double U = ((X - Ax) * Cz - (Z - Az) * Cx) / D, V = (Bx * (Z - Az) - Bz * (X - Ax)) / D; if (U < -1e-4 || V < -1e-4 || U + V > 1.0001) continue; const double Y = A[0]->Y + U * (double(A[1]->Y) - A[0]->Y) + V * (double(A[2]->Y) - A[0]->Y); if (Y < Below) Best = std::max(Best, Y); } return Best; };
		for (size_t K = 0; K < M.Points().size(); K++)
		{
			const RoadPoint& P = M.Points()[K]; if (std::abs(P.X - X0 - 32) > 60 || std::abs(P.Z - Z0 - 32) > 60) continue;
			for (int R = 0; R < 40; R++) { const double Half = P.Half - .25, L = (Part01() * 2 - 1) * Half, Q = Part01() * 4, X = P.X - P.Dz * L + P.Dx * Q, Z = P.Z + P.Dx * L + P.Dz * Q; if (X < X0 || X > X0 + 64 || Z < Z0 || Z > Z0 + 64) continue; const RoadSpot Is = M.Road(X, Z); const Surface S = M.Sample(X, Z); if (!S.bPaved || std::abs(Is.Lat) > Half || Is.Past > .9) continue;
				Asked++; const double Y = Top(false, X, Z, S.Height + 2); if (Y < S.Height - 1) { Missing++; Tell("no road", X, Z, Y); continue; } OnRoad.push_back(std::abs(Y - S.Height)); if (std::abs(Y - S.Height) > .03) Tell("height", X, Z, Y - S.Height); const double G = Top(true, X, Z, S.Height + 5.5); if (G > Y) { Through++; Tell("land over road", X, Z, G - Y); } }
		}
		// Nothing stands in the way: a line along the road, on both sides and at three heights, meets no triangle.
		for (size_t K = 0; K < M.Points().size(); K++)
		{
			const RoadPoint &P = M.Points()[K], &Q = M.Points()[size_t(M.StepAlong(int(K), 1))]; if (P.X < X0 || P.X > X0 + 64 || P.Z < Z0 || P.Z > Z0 + 64) continue;
			for (double L : {-1., -.6, -.12, .12, .6, 1.}) for (double Up : {.5, 2., 4.})
			{
				const double H = L * (P.Half - .3); const Vec A{P.X - P.Dz * H, P.Y + H * P.Bank + Up, P.Z + P.Dx * H}, B{Q.X - Q.Dz * H, Q.Y + H * Q.Bank + Up, Q.Z + Q.Dx * H}, D = B - A; bool bHit = false; Rays++;
				for (int G = 0; G < 3; G++) for (int T_ = 0; T_ <= 4; T_++) { const auto Ls = At[G].find(K2(A.X + D.X * T_ / 4, A.Z + D.Z * T_ / 4)); if (Ls == At[G].end()) continue;
					for (const auto& T3 : Ls->second) { const Vec O{T3[0]->X, T3[0]->Y, T3[0]->Z}, U = Vec{T3[1]->X, T3[1]->Y, T3[1]->Z} - O, V = Vec{T3[2]->X, T3[2]->Y, T3[2]->Z} - O, C1 = D.Cross(V); const double De = U.Dot(C1); if (std::abs(De) < 1e-9) continue; const Vec W1 = A - O, W2 = W1.Cross(U); const double u = W1.Dot(C1) / De, v = D.Dot(W2) / De, t = V.Dot(W2) / De; bHit |= u >= 0 && v >= 0 && u + v <= 1 && t >= 0 && t <= 1; } }
				if (bHit) { Blocked++; Tell("something in the way", A.X, A.Z, Up); }
			}
		}
		for (int R = 0; R < 3000; R++) { const double X = X0 + Part01() * 64, Z = Z0 + Part01() * 64; const Beside B = W.At(X, Z); if (B.Outside < .1 || W.ToRoad(X, Z, 60) > 20 || (B.Kind != RoadKind::Ground && B.Outside < 4) || W.PavedAt(X, Z) < 1) continue; const double H = M.Sample(X, Z).Height, Y = Top(true, X, Z, 1e9); if (Y < -1e8) { Holes++; Tell("no land", X, Z, 0); continue; } Beside_.push_back(std::abs(Y - H)); }
		// Borders: the same points on both sides. Inside: every edge of the land has a neighbour, but for the hole the road lies in.
		using Edge = std::array<float, 6>; std::map<Edge, int> Edges; for (const CellMesh& E : C) for (Skin S : {Skin::Land, Skin::Paving, Skin::Asphalt, Skin::White}) { const MeshPart& P = E.Parts[size_t(S)]; for (size_t K = 0; K < P.Corners.size(); K++) { if (S < Skin::Land && K >= E.Filled[S == Skin::White] * 3) break; /* the paved corners where roads meet are part of the land */ const MeshPoint &A = P.Points[P.Corners[K]], &B = P.Points[P.Corners[K % 3 == 2 ? K - 2 : K + 1]]; if (std::tie(A.X, A.Y, A.Z) < std::tie(B.X, B.Y, B.Z)) Edges[{A.X, A.Y, A.Z, B.X, B.Y, B.Z}]++; else Edges[{B.X, B.Y, B.Z, A.X, A.Y, A.Z}]--; } }
		for (const auto& [E, S] : Edges) if (S) { const double X = (double(E[0]) + E[3]) / 2, Z = (double(E[2]) + E[5]) / 2; if (std::min({X - X0, X0 + 64 - X, Z - Z0, Z0 + 64 - Z}) < -60) continue; const auto Rim = [&](double A, double B) { const Beside Q = W.At(A, B); return Q.Outside < -.2 || Q.Kind == RoadKind::Tunnel || W.At(A + .75, B + .75).Kind != Q.Kind || W.At(A - .75, B - .75).Kind != Q.Kind || W.At(A + .75, B - .75).Kind != Q.Kind || W.At(A - .75, B + .75).Kind != Q.Kind; }; if (!Rim(E[0], E[2]) || !Rim(E[3], E[5])) { Gaps++; Tell("gap", X, Z, std::hypot(E[0] - E[3], E[2] - E[5])); } }
	}
	const auto Pct = [](std::vector<double>& A, double P) { std::sort(A.begin(), A.end()); return A.empty() ? 0 : A[std::min(A.size() - 1, size_t(double(A.size()) * P))]; };
	std::printf("%d squares and those around them: road off by %.1f mm (middle) %.1f mm (99 of 100) %.1f mm (999 of 1000) at %d places, land beside it by %.0f and %.0f mm; road missing %d, land through it %d, land missing %d, gaps %d, upside down %d, in the way %d of %d; %zu triangles a square, %zu at most, %.0f ms\n", Many, Pct(OnRoad, .5) * 1e3, Pct(OnRoad, .99) * 1e3, Pct(OnRoad, .999) * 1e3, Asked, Pct(Beside_, .5) * 1e3, Pct(Beside_, .99) * 1e3, Missing, Through, Holes, Gaps, Down, Blocked, Rays, Tris / Built, Most, Time / double(Built) * 1e3);
	if (Count > 4) { int A, B; W.Range(A, B); CellMesh C; size_t Road = 0, Land = 0, Rn = 0, Ln = 0; for (int J = A; J < B; J++) for (int I = A; I < B; I++) { const bool R = W.HasRoad(I, J); if (!R && Rnd() % 40) continue; W.Build(I, J, C); (R ? Road : Land) += C.Triangles(); (R ? Rn : Ln)++; } std::printf("whole map: %zu squares with road, %.1f million triangles; the rest about %.1f million\n", Rn, double(Road) / 1e6, double(Land) * (double(B - A) * (B - A) - double(Rn)) / double(Ln) / 1e6); }
	// In the canyon's sharpest bends the map itself has steps of a few cm, which the asphalt is drawn smoothly across.
	return Missing || Through || Holes || Gaps || Down || Blocked || Pct(OnRoad, .999) > .025 ? 1 : 0;
}
