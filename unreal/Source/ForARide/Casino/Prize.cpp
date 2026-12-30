#include "Casino/Prize.h"
#include <algorithm>
#include <cmath>

namespace Ride::Casino
{
	const char* CarOfDay(int Day)
	{
		constexpr int First = 20800; const auto Raw = [](int D) { uint32_t H = uint32_t(D) * 2654435761u; H ^= H >> 15; H *= 2246822519u; H ^= H >> 13; H *= 3266489917u; return int((H ^ H >> 16) & 1); }; int Is = 0, Same = 0; // from the first day on, as each day has to know the three before it
		for (int D = First; D <= std::clamp(Day, First, First + 40000); D++) { int Now = Raw(D); if (Now == Is && Same >= 3) Now = 1 - Now; Same = Now == Is ? Same + 1 : 1; Is = Now; } return PrizeCars[size_t(Is)];
	}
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
