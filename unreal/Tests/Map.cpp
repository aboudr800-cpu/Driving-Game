// Answers match_map.mjs: what the C++ map says about each point it asks for, then where cars end up that drive on it.
#include <cstdio>
#include <cstring>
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
	// Copies with one thing wrong: an older version, no sensible middle, a road without a lane, a mark that is neither open nor shut.
	int32_t Lines; std::memcpy(&Lines, Raw.data() + 12, 4); const float No = -1; const int32_t Old = 1; const char Odd = 2; const auto Fools = [&](size_t At, const void* With, size_t Long) { std::vector<char> Bad = Raw; std::memcpy(Bad.data() + At, With, Long); return M.Read(reinterpret_cast<const uint8_t*>(Bad.data()), Bad.size()); };
	if (Fools(4, &Old, 4) || Fools(80, &No, 4) || Fools(112, &No, 4) || Fools(96 + size_t(Lines) * 32 + 39, &Odd, 1)) { std::puts("a wrong map file was taken for a good one"); return 1; }
	if (!M.Read(reinterpret_cast<const uint8_t*>(Raw.data()), Raw.size())) return 1;
	std::ifstream In(Names[2]); std::ofstream Out(Names[3]); Out.precision(12); int N; In >> N;
	for (int I = 0; I < N; I++) { double X, Z; In >> X >> Z; const Surface S = M.Sample(X, Z); const Vec V = M.Normal(X, Z); const RoadSpot R = M.Road(X, Z); const std::optional<Post> E = M.Stub(X, Z); Out << S.Height << ' ' << S.bPaved << ' ' << V.X << ' ' << V.Y << ' ' << V.Z << ' ' << (R.Index < 0 ? 1e9 : R.Lat) << ' ' << R.Index << ' ' << M.Side(X, Z).value_or(9) << ' ' << (E ? E->X : 1e9) << ' ' << (E ? E->Z : 1e9); for (const std::optional<int> Way : {std::optional<int>(1), std::optional<int>(-1), std::optional<int>()}) { const Barrier B = M.RailAt(X, Z, Way); Out << ' ' << B.Depth << ' ' << B.Nx << ' ' << B.Nz; } Out << '\n'; }
	In >> N; for (int I = 0; I < N; I++)
	{
		int Car, Steps; Place P; double Speed; In >> Car >> P.X >> P.Z >> P.Yaw >> Speed >> Steps; CarPhysics C(Cars()[size_t(Car)].Fitted({}), M); C.Launch(P, Speed); Input D; int Left = 0;
		for (int S = 0; S < Steps; S++) { if (!Left) { int H; In >> Left >> D.Steer >> D.Throttle >> D.Brake >> H; D.bHandbrake = H; } Left--; C.Step(D); if (S % 240 == 239) Out << C.Pos.X << ' ' << C.Pos.Y << ' ' << C.Pos.Z << ' ' << C.Speed() << '\n'; }
	}
}
