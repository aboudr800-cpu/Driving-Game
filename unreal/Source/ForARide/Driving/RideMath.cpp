#include "RideMath.h"
#include <cstdint>

namespace Ride
{
	double Smooth(double From, double To, double X) { const double T = std::min(1.0, std::max(0.0, (X - From) / (To - From))); return T * T * (3 - 2 * T); }

	static double Slope(int32_t I, int32_t J, double U, double V)
	{
		uint32_t H = uint32_t(I) * 374761393u ^ uint32_t(J) * 668265263u; H = (H ^ H >> 13) * 1274126177u; H = (H ^ H >> 16) & 7;
		const double D = H & 1 ? .7071 : 1;
		if (H < 4) return H & 1 ? (H & 2 ? -U : U) * D + (H & 2 ? V : -V) * D : H & 2 ? -U : U;
		return H & 1 ? (H & 2 ? U + V : -U - V) * D : H & 2 ? V : -V;
	}

	double Noise(double PX, double PZ)
	{
		const double X = PX * .8 + PZ * .6, Z = PZ * .8 - PX * .6, Fi = std::floor(X), Fj = std::floor(Z), U = X - Fi, V = Z - Fj;
		const int32_t I = int32_t(Fi), J = int32_t(Fj); const double A = U * U * U * (U * (U * 6 - 15) + 10), B = V * V * V * (V * (V * 6 - 15) + 10);
		return .5 + .72 * Mix(Mix(Slope(I, J, U, V), Slope(I + 1, J, U - 1, V), A), Mix(Slope(I, J + 1, U, V - 1), Slope(I + 1, J + 1, U - 1, V - 1), A), B);
	}
}
