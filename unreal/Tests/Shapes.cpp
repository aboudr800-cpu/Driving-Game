// Writes out the wheels that match_shapes.mjs asks for: places, slopes and light of every part.
#include "Wheels/WheelShape.h"
#include <cstdio>
#include <fstream>
#include <iostream>
#include <iterator>
using namespace Ride;
static std::vector<uint8_t> Load(const std::string& P) { std::ifstream F(P, std::ios::binary); return {(std::istreambuf_iterator<char>(F)), {}}; }
int main(int Count, char** Args) // <folder of the rims> <folder to write to>
{
	if (Count < 3) return 2;
	const std::string From = Args[1], To = Args[2]; Caliper Brakes[2]; for (int E = 0; E < 2; E++) { const auto D = Load(From + (E ? "/caliper_rear.rim" : "/caliper_front.rim")); if (!Brakes[E].Read(D.data(), D.size())) { std::puts("no calipers"); return 1; } }
	int N = 0, Car, Style, Rear, Right; RimEnd E; int Kind; while (std::cin >> Car >> Style >> Rear >> Right >> E.Size >> E.Width >> E.Concave >> E.Spacing >> E.Camber >> E.Stretch >> Kind)
	{
		E.Kind = Tire(Kind); RimSet R; R.Style = Style; R.End = {E, E}; R = CleanRims(Car, R); const Corner C = CornerOf(Car, &R, Rear); RimFace F; const auto D = Load(From + "/" + RimStyles()[size_t(Style)].Id + ".rim"); if (!F.Read(D.data(), D.size())) { std::puts("cannot read a rim"); return 1; }
		WheelMesh M; BuildWheel(F, &Brakes[Rear], Style, C, R.End[size_t(Rear)], {}, Rear != 0, Right != 0, M); std::ofstream O(To + "/" + std::to_string(N++) + ".bin", std::ios::binary);
		for (const WheelPiece& P : M.Of) { const int32_t H[2] = {int32_t(P.Points.size()), int32_t(P.Corners.size())}; O.write(reinterpret_cast<const char*>(H), 8); for (const WheelPoint& V : P.Points) { const float Q[9] = {V.X, V.Y, V.Z, V.Nx, V.Ny, V.Nz, V.Light, V.U, V.V}; O.write(reinterpret_cast<const char*>(Q), sizeof Q); } O.write(reinterpret_cast<const char*>(P.Corners.data()), std::streamsize(P.Corners.size() * 4)); }
		std::printf("%s|%zu\n", TireSize(E.Kind, C.R, C.RimR, C.TireWidth).c_str(), M.Triangles());
	}
}
