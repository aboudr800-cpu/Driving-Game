#include "Casino/Prize.h"
#include <algorithm>
#include <cmath>

namespace Ride::Casino
{
	double CarChance(int M) { return M >= 99 ? 1 : 1. / 60 + std::max(0, M - 40) / 600.; }
	int DrawField(int Misses, const Luck& L)
	{
		if (Below(L, 1000000) < uint32_t(CarChance(Misses) * 1000000)) return 0; const auto Weight = [](Chips V) { return uint32_t(V <= 2500 ? 12 : V <= 5000 ? 6 : V <= 10000 ? 4 : V <= 25000 ? 2 : 1); }; uint32_t All = 0; for (int K = 1; K < Fields; K++) All += Weight(Prizes[size_t(K)]);
		uint32_t N = Below(L, All); for (int K = 1; K < Fields; K++) { const uint32_t W = Weight(Prizes[size_t(K)]); if (N < W) return K; N -= W; } return 1;
	}
	double WheelAt(double Was, int Field, double T)
	{
		constexpr double Round = 6.283185307179586; double To = std::fmod(-Field * Round / Fields - Was, Round); if (To < 0) To += Round; To += 5 * Round; const double S = std::clamp(T / (TurnLong - .5), 0., 1.); return Was + To * (1 - std::pow(1 - S, 3.2)); // a good push, then it runs out over the pins
	}
}
