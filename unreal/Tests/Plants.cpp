// Checks where everything stands: the same every time, never on the road, never in the air, thickest at the road's edge, and within what a graphics card can draw.  plants <map.ride> [squares] [seed]
#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <random>
#include "../Source/ForARide/World/RidePlants.h"
using namespace Ride;
static int64_t K2(double X, double Z) { return int64_t(std::floor(X)) * 1000003 + int64_t(std::floor(Z)); }

int main(int Count, char** Names)
{
	if (Count < 2) return 2;
	std::ifstream F(Names[1], std::ios::binary); const std::vector<char> Raw((std::istreambuf_iterator<char>(F)), {}); RideMap M; if (!M.Read(reinterpret_cast<const uint8_t*>(Raw.data()), Raw.size())) { std::puts("the map file cannot be read"); return 1; }
	const Country Land = std::strstr(Names[1], "forest") ? Country::Forest : std::strstr(Names[1], "canyon") ? Country::Canyon : std::strstr(Names[1], "world") ? Country::World : Country::Highway;
	if (Land == Country::World) { std::ifstream G("unreal/Data/world.lands", std::ios::binary); const std::vector<char> Own((std::istreambuf_iterator<char>(G)), {}); if (!M.ReadLands(reinterpret_cast<const uint8_t*>(Own.data()), Own.size())) { std::puts("the lands cannot be read"); return 1; } }
	const RideMesh W(M); const RidePlants Grown(M, W, Land), Again(M, W, Land); std::mt19937 Rnd(Count > 3 ? uint32_t(std::atoi(Names[3])) : 7); const int Many = Count > 2 ? std::atoi(Names[2]) : 30; static const char* const Name[] = {"old", "tree", "young", "fern", "rock", "log", "stump", "grass", "shrub", "needles", "twig", "pebbles"};
	const auto Now = [] { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); };
	int Other = 0, OnRoad = 0, Air = 0, Deep = 0, Close = 0, NoLand = 0, Shown = 0, Pairs = 0; double Time = 0, FarTime = 0, Worst = 0; std::array<double, PlantKinds> Sum{}, Peak{}; std::array<double, 5> Area{}; std::array<std::array<int, 5>, PlantKinds> Band{}; double Covered = 0, Carpet = 0;
	const auto Tell = [&](const char* What, size_t K, const Standing& S, double D) { if (Shown++ < 12) std::printf("  %s: %s %.2f m at %.2f %.2f, %.3f (road %.2f)\n", What, Name[K], double(S.Size), double(S.X), double(S.Z), D, W.At(S.X, S.Z).Outside); };
	for (int N = 0; N < Many; N++)
	{
		const RoadPoint& P0 = M.Points()[Rnd() % M.Points().size()]; const int I = int(std::floor(P0.X / 64)), J = int(std::floor(P0.Z / 64)); CellPlants A, B, Next; double T = Now(); Grown.Build(I, J, true, A); Time += Now() - T;
		T = Now(); Again.Build(I + 1, J, false, Next); FarTime += Now() - T; Again.Build(I, J, true, B); for (size_t K = 0; K < PlantKinds; K++) { Sum[K] += double(A.Of[K].size()); Peak[K] = std::max(Peak[K], double(A.Of[K].size())); Other += A.Of[K].size() != B.Of[K].size() || (A.Of[K].size() && std::memcmp(A.Of[K].data(), B.Of[K].data(), A.Of[K].size() * sizeof(Standing))); }
		// Against the triangles themselves, those of the squares around too.
		std::unordered_map<int64_t, std::vector<std::array<Vec, 3>>> At; for (int Q = 0; Q < 9; Q++) { CellMesh C; W.Build(I + Q % 3 - 1, J + Q / 3 - 1, C); for (Skin S : {Skin::Asphalt, Skin::White, Skin::Yellow, Skin::Land, Skin::Paving}) { const MeshPart& P = C.Parts[size_t(S)]; for (size_t K = 0; K < P.Corners.size(); K += 3) { std::array<Vec, 3> V; for (size_t E = 0; E < 3; E++) { const MeshPoint& R = P.Points[P.Corners[K + E]]; V[E] = {R.X, R.Y, R.Z}; } const auto [Lx, Hx] = std::minmax({V[0].X, V[1].X, V[2].X}); const auto [Lz, Hz] = std::minmax({V[0].Z, V[1].Z, V[2].Z}); if (Hx < I * 64. - 2 || Lx > I * 64. + 66 || Hz < J * 64. - 2 || Lz > J * 64. + 66) continue; for (int U = int(std::floor(Lx)); U <= int(std::floor(Hx)); U++) for (int R = int(std::floor(Lz)); R <= int(std::floor(Hz)); R++) At[K2(U, R)].push_back(V); } } }
		const auto Top = [&](double X, double Z) { double Best = -1e9; const auto L = At.find(K2(X, Z)); if (L != At.end()) for (const auto& V : L->second) { const Vec U = V[1] - V[0], R = V[2] - V[0]; const double D = U.X * R.Z - U.Z * R.X; if (std::abs(D) < 1e-12) continue; const double A_ = ((X - V[0].X) * R.Z - (Z - V[0].Z) * R.X) / D, B_ = (U.X * (Z - V[0].Z) - U.Z * (X - V[0].X)) / D; if (A_ > -1e-5 && B_ > -1e-5 && A_ + B_ < 1.00001) Best = std::max(Best, V[0].Y + A_ * U.Y + B_ * R.Y); } return Best; };
		for (size_t K = 0; K < PlantKinds; K++) for (const Standing& S : A.Of[K])
		{
			const Plant P = Plant(K); const bool bTree = P <= Plant::Tree, bLitter = P >= Plant::Needles; const Beside Q = W.At(S.X, S.Z); const RoadSpot R = M.Road(S.X, S.Z);
			if (Q.Outside < (P == Plant::Needles ? -.31 : bTree ? 2.4 : bLitter ? 0 : 1.1) || (!bLitter && M.Sample(S.X, S.Z).bPaved) || (R.Index >= 0 && R.Past < .5 && std::abs(R.Lat) < M.Points()[size_t(R.Index)].Half - .32)) { OnRoad++; Tell("on the road", K, S, Q.Outside); }
			const double H = Top(S.X, S.Z); if (H < -1e8) { NoLand++; Tell("no land under", K, S, 0); continue; }
			double Low = H; if (bTree) for (int C = 0; C < 4; C++) Low = std::min(Low, Top(S.X + (C == 0 ? .5 : C == 1 ? -.5 : 0), S.Z + (C == 2 ? .5 : C == 3 ? -.5 : 0))); const double Up = double(S.Y) - Low; if (Up > .06) { Air++; Tell("in the air", K, S, Up); } Worst = std::max(Worst, Up); if (double(S.Y) - H < (bTree ? -1.6 : bLitter ? -.09 : -.9)) { Deep++; Tell("buried", K, S, S.Y - H); }
			if (P <= Plant::Tree) for (size_t K3 = 0; K3 <= 1; K3++) for (const auto* L : {&A, &Next}) for (const Standing& O : L->Of[K3]) if (&O != &S) { Pairs++; if (std::hypot(O.X - S.X, O.Z - S.Z) < 2.55f) { Close++; Tell("too close", K, S, std::hypot(O.X - S.X, O.Z - S.Z)); } }
			const double D = Q.Outside < 2.5 ? Q.Outside : W.ToRoad(S.X, S.Z, 60); Band[K][D < 3 ? 0 : D < 8 ? 1 : D < 14 ? 2 : D < 30 ? 3 : 4]++;
		}
		for (const Standing& L : A.Of[size_t(Plant::Log)]) for (size_t K = 0; K <= 2; K++) for (const Standing& O : A.Of[K]) { const double Dx = -std::sin(double(L.Turn)), Dz = std::cos(double(L.Turn)), Al = std::clamp((O.X - L.X) * Dx + (O.Z - L.Z) * Dz, -.5 * L.Size, .5 * L.Size); if (std::hypot(L.X + Dx * Al - O.X, L.Z + Dz * Al - O.Z) < .6) { Close++; Tell("a trunk lies through it", K, O, L.Size); } }
		// How much of the ground right beside the asphalt lies under needles, where there is forest.
		for (int C = 0; C < 4000; C++) { const double X = (I + double(Rnd()) / 4294967296.0) * 64, Z = (J + double(Rnd()) / 4294967296.0) * 64, D0 = W.At(X, Z).Outside, D = D0 < 2.5 ? D0 : W.ToRoad(X, Z, 60); if (D > 0) Area[D < 3 ? 0 : D < 8 ? 1 : D < 14 ? 2 : D < 30 ? 3 : 4] += 4096. / 4000; if (D < .2 || D > 4 || Grown.Woods(X, Z) < .8) continue; Covered++; for (const Standing& S : A.Of[size_t(Plant::Needles)]) if (std::hypot(S.X - X, S.Z - Z) < double(S.Size) * .5) { Carpet++; break; } }
	}
	std::printf("%d squares, %.0f ms each (%.0f ms trees alone): different the second time %d, on the road %d, in the air %d (at most %.0f mm), buried %d, too close %d of %d, no land %d; needles cover %.0f%% of the first 4 m in the woods\n", Many, Time / Many * 1e3, FarTime / Many * 1e3, Other, OnRoad, Air, Worst * 1e3, Deep, Close, Pairs, NoLand, 100 * Carpet / std::max(1.0, Covered));
	std::printf("  for every 100 square metres at 0-3, 3-8, 8-14, 14-30 and 30-60 m from the asphalt, and the most in one square of 64 m\n"); for (size_t K = 0; K < PlantKinds; K++) { std::printf("  %-8s", Name[K]); for (size_t B = 0; B < 5; B++) std::printf(" %7.2f", 100 * Band[K][B] / std::max(1.0, Area[B])); std::printf("   %5.0f\n", Peak[K]); }
	// The worst that could be asked for: every square as full as the fullest.
	std::vector<RidePlants::Near> Cells; for (int A = -47; A <= 47; A++) for (int B = -47; B <= 47; B++) { RidePlants::Near C{std::max(0.0, std::hypot(A, B) * 64 - 32), {}}; for (size_t K = 0; K < PlantKinds; K++) C.Count[K] = uint32_t(K >= 2 && std::hypot(A, B) > 8 ? 0 : A == 0 && B == 0 ? Peak[K] : K >= size_t(Plant::Needles) && std::abs(A) > 1 ? 0 : (K < 2 ? Peak[K] : Sum[K] / Many)); Cells.push_back(C); }
	std::array<double, 3> Want{}, Got{}; const auto G = [](size_t K) { return size_t(K < 2 ? 0 : K < size_t(Plant::Needles) ? 1 : 2); }; for (const auto& C : Cells) for (size_t K = 0; K < PlantKinds; K++) Want[G(K)] += C.Count[K] * RidePlants::Share(Plant(K), C.Distance); const auto By = RidePlants::Tight(Cells, {1, 1, 1}); int Cell = 0, Steps = 0; for (const auto& C : Cells) { Cell++; for (size_t K = 0; K < PlantKinds; K++) for (uint32_t N = 0; N < C.Count[K]; N++) Got[G(K)] += RidePlants::Stands(N, C.Count[K], (Cell * 7919 % 1000) / 1000., RidePlants::Share(Plant(K), C.Distance * By[G(K)])) > 0; }
	{ int Kept = 0, Whole = 0, Last = 0; const double Far = Grown.Stay(); for (int N = 0; N < 200; N++) { const int I = int(Rnd() % 60) - 30, J = int(Rnd() % 60) - 30; CellPlants A; Grown.Build(I, J, false, A); for (size_t K = 0; K < 2; K++) { Kept += int(A.Kept[K]); Whole += int(A.Of[K].size()); Steps += A.Kept[K] > A.Of[K].size(); for (size_t Q = 0; Q < A.Of[K].size(); Q++) if (Q >= A.Kept[K] && (Land == Country::Canyon || W.ToRoad(A.Of[K][Q].X, A.Of[K][Q].Z, 40) < 27)) Last++; } }
		for (double D = 0; D < 3100; D += 1) Steps += RidePlants::Stays(D, Far) < RidePlants::Stays(D + 1, Far) || (D < Far - 401 && RidePlants::Stays(D, Far) < 1) || (D > Far && RidePlants::Stays(D, Far) > 0); Steps += Last; std::printf("  %d of %d trees always stand there, out to %.0f m; %d that everybody sees are left out\n", Kept, Whole, Far, Last); }
	for (int N = 0; N < 200; N++) { double Was = 1; for (double D = 0; D < 3010; D += 1) { const double Is = RidePlants::Stands(uint32_t(N), 200, .37, RidePlants::Share(Plant::Tree, D)); Steps += Is > Was + 1e-9 || Was - Is > .2 || (D < 180 && Is < 1) || (D >= 3000 && Is > 0); Was = Is; } } // a tree one drives away from: it only gets smaller, never by much in one metre, whole when close and gone in the end
	std::printf("  a tree one drives away from jumps %d times\n", Steps); std::printf("  drawn at most: %.0f trees (of %.0f wanted), %.0f small plants and rocks (%.0f), %.0f pieces of litter (%.0f)\n", Got[0], Want[0], Got[1], Want[1], Got[2], Want[2]);
	return Other || OnRoad || Air || Deep || Close || NoLand || Steps || Got[0] > RidePlants::MostTrees || Got[1] > RidePlants::MostSmall || Got[2] > RidePlants::MostLitter ? 1 : 0;
}
