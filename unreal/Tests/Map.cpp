// Answers match_map.mjs: what the C++ map says about each point it asks for, then where cars end up that drive on it.
#include <cstdio>
#include <fstream>
#include <iterator>
#include "../Source/ForARide/Driving/CarPhysics.h"
#include "../Source/ForARide/Driving/RideMap.h"
using namespace Ride;

int main(int Count, char** Names)
{
	if (Count < 4) return 2;
	std::ifstream F(Names[1], std::ios::binary); const std::vector<char> Raw((std::istreambuf_iterator<char>(F)), {}); RideMap M; if (!M.Read(reinterpret_cast<const uint8_t*>(Raw.data()), Raw.size())) { std::puts("the map file cannot be read"); return 1; }
	if (M.Read(reinterpret_cast<const uint8_t*>(Raw.data()), Raw.size() - 5)) { std::puts("a broken map file was taken for a good one"); return 1; }
	if (!M.Read(reinterpret_cast<const uint8_t*>(Raw.data()), Raw.size())) return 1;
	std::ifstream In(Names[2]); std::ofstream Out(Names[3]); Out.precision(12); int N; In >> N;
	for (int I = 0; I < N; I++) { double X, Z; In >> X >> Z; const Surface S = M.Sample(X, Z); const Vec V = M.Normal(X, Z); const RoadSpot R = M.Road(X, Z); const Barrier B = M.RailAt(X, Z, 1); Out << S.Height << ' ' << S.bPaved << ' ' << V.X << ' ' << V.Y << ' ' << V.Z << ' ' << (R.Index < 0 ? 1e9 : R.Lat) << ' ' << R.Index << ' ' << B.Depth << ' ' << B.Nx << ' ' << B.Nz << '\n'; }
	In >> N; for (int I = 0; I < N; I++)
	{
		int Car, Steps; Place P; double Speed; In >> Car >> P.X >> P.Z >> P.Yaw >> Speed >> Steps; CarPhysics C(Cars()[size_t(Car)].Fitted({}), M); C.Launch(P, Speed); Input D; int Left = 0;
		for (int S = 0; S < Steps; S++) { if (!Left) { int H; In >> Left >> D.Steer >> D.Throttle >> D.Brake >> H; D.bHandbrake = H; } Left--; C.Step(D); if (S % 240 == 239) Out << C.Pos.X << ' ' << C.Pos.Y << ' ' << C.Pos.Z << ' ' << C.Speed() << '\n'; }
	}
}
