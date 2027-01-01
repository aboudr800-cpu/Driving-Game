// The tires as the game makes them, as plain text, for tools/unreal/match_tires.sh to hold against tools/unreal/tires.py.
#include "Wheels/WheelShape.h"
#include <cstdio>
#include <fstream>
#include <iterator>
#include <vector>
int main(int N, char** A)
{
	using namespace Ride; if (N < 2) return 2; std::ifstream F(A[1], std::ios::binary); const std::vector<char> Raw((std::istreambuf_iterator<char>(F)), {}); RimFace Face; if (!Face.Read(reinterpret_cast<const uint8_t*>(Raw.data()), Raw.size())) { std::puts("no rim"); return 1; }
	for (int Car : {0, 7}) for (int E = 0; E < 2; E++) for (int K = 0; K < 6; K++)
	{
		const Corner C = CornerOf(Car, nullptr, E); RimEnd End = StockEnds(Car)[size_t(E)]; End.Kind = Tire(K); WheelMesh M; BuildWheel(Face, nullptr, 0, C, End, {}, E == 1, false, M); std::printf("T %d %.17g %.17g %.17g %.17g\n", K, C.R, C.RimR, C.TireWidth, C.RimWidth);
		for (const WheelPart P : {WheelPart::Side, WheelPart::Tread, WheelPart::Back}) { double S[8]{}, T = 0; for (const WheelPoint& V : M[P].Points) { const float Q[] = {V.X, V.Y, V.Z, V.Nx, V.Ny, V.Nz, V.U, V.V}; for (int I = 0; I < 8; I++) S[I] += double(Q[I]) * double(Q[I]); } for (size_t I = 0; I < M[P].Corners.size(); I++) T += double(M[P].Corners[I]) * double(I % 7); std::printf("P %zu %zu %.0f", M[P].Points.size(), M[P].Corners.size(), T); for (const double V : S) std::printf(" %.9g", V); std::puts(""); }
	}
}
