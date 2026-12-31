// Which country is where on the big map: how much of a place is canyon or forest, 0 to 1, and which water lies there. Read from <map>.lands, which tools/world/regions.py writes; maps of one country have none.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace Ride
{
	class Lands
	{
	public:
		struct Shift { double X = 0, Z = 0, Up = 0; }; // where the middle of a map there was lies in this one, and how much higher
		bool Read(const uint8_t* Bytes, size_t Size)
		{
			Cells.clear(); if (Size < 44 || std::memcmp(Bytes, "LAND", 4)) return false; int32_t N[2]; float F[8]; std::memcpy(N, Bytes + 4, 8); std::memcpy(F, Bytes + 12, 32); if (N[0] < 2 || N[1] < 2 || N[0] > 4096 || N[1] > 4096 || !(F[2] > 0) || Size != 44 + size_t(N[0]) * size_t(N[1]) * 3) return false;
			W = N[0]; D = N[1]; X0 = double(F[0]); Z0 = double(F[1]); Cell = double(F[2]); Canyon = {double(F[3]), double(F[4]), 0}; Forest = {double(F[5]), double(F[6]), double(F[7])}; Cells.assign(Bytes + 44, Bytes + Size); return true;
		}
		bool Any() const { return !Cells.empty(); }
		double Dry(double X, double Z) const { return At(X, Z, 0); } double Wood(double X, double Z) const { return At(X, Z, 1); }
		// How high the water stands that would lie here, or far below everything where there is none.
		double Water(double X, double Z) const { if (!Any()) return 0; const int I = std::clamp(int(std::floor((X - X0) / Cell)), 0, W - 1), J = std::clamp(int(std::floor((Z - Z0) / Cell)), 0, D - 1); const uint8_t C = Cells[size_t(J * W + I) * 3 + 2]; return C == 0 ? 0 : C == 1 ? 20 : C == 2 ? 210 : -1e9; }
		Shift Canyon, Forest;

	private:
		double At(double X, double Z, size_t Of) const
		{
			if (!Any()) return 0;
			const double U = std::clamp((X - X0) / Cell - .5, 0., W - 1.001), V = std::clamp((Z - Z0) / Cell - .5, 0., D - 1.001); const int I = int(U), J = int(V); const double A = U - I, B = V - J;
			const auto C = [&](int P, int Q) { return double(Cells[size_t(Q * W + P) * 3 + Of]); }; return ((C(I, J) * (1 - A) + C(I + 1, J) * A) * (1 - B) + (C(I, J + 1) * (1 - A) + C(I + 1, J + 1) * A) * B) / 255;
		}
		int W = 0, D = 0; double X0 = 0, Z0 = 0, Cell = 64; std::vector<uint8_t> Cells;
	};
}
