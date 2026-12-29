// A map's town as the car feels it: the drawn streets lie where the wheels run, and walls stop a car. Town <map>.ride <unreal/Import/City> [highway]
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <random>
#include <cstring>
#include "Driving/RideMap.h"
using namespace Ride;
int main(int N, char** V) {
	const std::string Of = N > 3 ? V[3] : "canyon", Kind = std::string(1, char(Of[0] - 32)) + Of.substr(1);
	std::ifstream F(V[1], std::ios::binary); std::vector<uint8_t> B((std::istreambuf_iterator<char>(F)), {}); RideMap M; if (!M.Read(B.data(), B.size())) { puts("cannot be read"); return 1; }
	int Sheets = 0; size_t Points = 0, Bad = 0; double Worst = 0, Sum = 0; Vec At{};
	for (int K = 0;; K++) { // every fourth corner of the drawn streets
		std::ifstream G(std::string(V[2]) + "/SM_" + Kind + "Street_" + std::to_string(K) + ".rmesh", std::ios::binary); if (!G) break; std::vector<char> C((std::istreambuf_iterator<char>(G)), {}); int32_t Nv, Ns; memcpy(&Nv, &C[4], 4); memcpy(&Ns, &C[8], 4); size_t O = 12 + size_t(Ns) * 68; Sheets++;
		double Ox = 0, Oz = 0; { std::ifstream J(std::string(V[2]) + "/" + Of + "_origins.txt"); for (int I = 0; I <= K; I++) J >> Ox >> Oz; }
		for (int I = 0; I < Nv; I += 4) { float P[8]; memcpy(P, &C[O + size_t(I) * 32], 32); if (P[5] < .7f) continue; double X = P[0] + Ox, Z = P[1] + Oz; { float Q[8]; memcpy(Q, &C[O + size_t(I + 2) * 32], 32); X = (P[0] + Q[0]) / 2 + Ox; Z = (P[1] + Q[1]) / 2 + Oz; P[2] = (P[2] + Q[2]) / 2; } const Surface S = M.Sample(X, Z); const double D = std::abs(S.Height - P[2]); Points++; Sum += D; if (D > .12) { Bad++; const RoadSpot Q = M.Road(X, Z); if (Bad % 150 == 1) printf("  %.0f %.0f off %+.2f, road %d lat %.1f\n", X, Z, P[2] - S.Height, Q.Index, Q.Lat); } if (D > Worst) { Worst = D; At = {X, P[2] - S.Height, Z}; } }
	}
	printf("%d pieces of street, %zu places: drawn against felt %.3f m on average, %.2f m at most (%.0f %.0f: %+.2f), over 0.12 m: %zu\n", Sheets, Points, Sum / double(Points), Worst, At.X, At.Z, At.Y, Bad);
	std::mt19937 R(1); std::uniform_real_distribution<double> Ux(-5300, 2200), Uz(-5500, -1500); std::vector<Solid> Out; size_t Hit = 0, In = 0; const auto T0 = std::chrono::steady_clock::now(); for (int I = 0; I < 1000000; I++) { Out.clear(); M.Solids(Ux(R), Uz(R), 3, Out); Hit += Out.size(); } const double Us = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - T0).count() / 1e6;
	for (int I = 0; I < 200000; I++) { const double X = Ux(R), Z = Uz(R); if (M.RailAt(X, Z, 0).Depth > 0) In++; } printf("walls: %zu close to a million places, %.2f microseconds each; inside something %zu of 200000\n", Hit, Us, In);
	// a car kept from every wall: from inside each it is pushed out again
	size_t Stuck = 0; for (int I = 0; I < 4000; I++) { double X = Ux(R), Z = Uz(R); for (int K = 0; K < 8; K++) { const Barrier Q = M.RailAt(X, Z, 0); if (!(Q.Depth > 0) || (!K && Q.Depth > 1)) break; X += Q.Nx * (Q.Depth + .001); Z += Q.Nz * (Q.Depth + .001); if (K == 7) Stuck++; } } printf("stuck %zu\n", Stuck); return Bad > Points / 200 || Stuck > 4 ? 1 : 0;
}
