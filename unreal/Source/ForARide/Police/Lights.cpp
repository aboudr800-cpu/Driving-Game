#include "Lights.h"
#include <algorithm>
#include <cmath>

namespace Ride
{
#include "Leds.inc"
	const std::vector<Led>& LedsOf(PoliceKind K) { return K == PoliceKind::Explorer ? ExplorerLeds : K == PoliceKind::Viper ? ViperLeds : ChargerLeds; }

	// An LED is at full strength at once and dies away within a few hundredths of a second.
	static double Blink(double U, double At, double Long) { return U < At ? 0 : U < At + Long ? 1 : std::exp(-(U - At - Long) / .016); }
	static double Burst(double U, int N, double Gap, double Long) { double S = 0; for (int K = 0; K < N; K++) S = std::max(S, Blink(U, K * Gap, Long)); return S; }
	Flash FlashOf(double T, double X, int K, bool bFront)
	{
		Flash F; const int Which = int(std::floor(T / 3.6)) % 4, Side = X < 0 ? 0 : 1; const auto Turn = [T](double Every) { return int(std::floor(T / Every)) % 2; };
		if (Which == 0 || Which == 3) { F.Level = Turn(.42) == Side ? Burst(std::fmod(T, .42), 4, .086, .04) : 0; if (Which == 3 && bFront && std::abs(X) < .25) { F.Level = Burst(std::fmod(T + .21, .42), 2, .07, .028); F.bWhite = true; } } // four quick flashes on the left, four on the right; and with white from the middle in between
		else if (Which == 1) { const double U = std::fmod(T, .56), D = std::abs(X) * .23; F.Level = std::max(Blink(U, D, .09), Blink(U, .28 + .23 - D, .07) * .85); } // from the middle out to both ends and back
		else F.Level = (K + Side) % 2 == Turn(.3) ? Burst(std::fmod(T, .3), 2, .1, .055) : 0; // every other module, in turn
		return F;
	}

	void LightBar::Step(PoliceKind Kind, double T, double Dt, bool bOn)
	{
		const std::vector<Led>& L = LedsOf(Kind); Now.assign(L.size(), {}); std::array<double, 2> Sum{}; std::array<int, 2> N{};
		for (size_t I = 0; I < L.size(); I++) { if (bOn) Now[I] = FlashOf(T, L[I].Px, L[I].K, L[I].bFront); const size_t S = L[I].Px < 0 ? 0 : 1; Sum[S] += Now[I].bWhite ? 0 : Now[I].Level; N[S]++; }
		for (size_t S = 0; S < 2; S++) Wash[S] = std::max(N[S] ? std::min(1., Sum[S] / N[S] * 1.6) : 0., Wash[S] * std::exp(-Dt / .085)); if (!bOn && Wash[0] < .002) Wash = {};
	}
}
