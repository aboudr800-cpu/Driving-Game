#include "Casino/Slots.h"
#include <algorithm>
#include <cmath>

namespace Ride::Casino
{
	static constexpr uint8_t Strip[3][11] = {{1, 5, 7, 4, 6, 2, 5, 8, 3, 6, 7}, {6, 1, 5, 7, 3, 8, 5, 2, 6, 4, 7}, {5, 6, 7, 2, 5, 8, 4, 1, 7, 3, 6}};
	Sign SignAt(int R, int S) { return S % 2 || R < 0 || R > 2 || S < 0 || S >= Stops ? Sign::None : Sign(Strip[R][S / 2]); }
	bool Diamonds(const Stop3& S) { for (int R = 0; R < 3; R++) if (SignAt(R, S[size_t(R)]) != Sign::Diamond) return false; return true; }
	int Pays(Sign A, Sign B, Sign C)
	{
		int Wild = 0, Cherries = 0, Bars = 0, None = 0; Sign One = Sign::None; bool bSame = true; for (const Sign S : {A, B, C}) { if (S == Sign::Diamond) { Wild++; continue; } if (S == Sign::None) None++; if (S == Sign::Cherry) Cherries++; if (S == Sign::Bar1 || S == Sign::Bar2 || S == Sign::Bar3) Bars++; if (One == Sign::None) One = S; else if (One != S) bSame = false; }
		if (Wild == 3) return 400; const int Twice = 1 << Wild; if (!None && bSame) { switch (One) { case Sign::Seven: return 100 * Twice; case Sign::Bar3: return 40 * Twice; case Sign::Bar2: return 25 * Twice; case Sign::Cherry: return 20 * Twice; case Sign::Bar1: case Sign::Bell: return 12 * Twice; case Sign::Plum: return 10 * Twice; default: break; } }
		if (!None && Bars + Wild == 3) return 5 * Twice; if (Cherries) return Cherries + Wild >= 2 ? 5 : 2; return 0;
	}
	Spun Spin(Chips Bet, double& Pot, const Luck& L)
	{
		Spun S; S.Bet = Bet; for (uint8_t& P : S.Stop) P = uint8_t(Below(L, uint32_t(Stops))); S.Won = Bet * Pays(S.Stop); if (Bet < PotFrom) return S;
		Pot += double(Bet) / 100; if (Diamonds(S.Stop) || Below(L, PotOne) == 0) { S.Pot = Chips(Pot); Pot = double(PotStart); } return S;
	}
	Chips BetBy(Chips Bet, int N)
	{
		constexpr Chips In[] = {10, 25, 50}; int K = 0; const auto At = [&In](int I) { Chips V = In[I % 3]; for (int D = I / 3; D > 0; D--) V *= 10; return V; }; while (K < 40 && At(K + 1) <= Bet) K++; return At(std::clamp(K + N, 0, 40)); // 10, 25, 50, 100, 250, 500, 1000 ...
	}
	double ReelAt(int R, int Was, int To, double T)
	{
		const double End = StopsAt[size_t(R)]; const auto In = [](double V) { V = std::fmod(V, double(Stops)); return V < 0 ? V + Stops : V; }; if (T >= End) { const double After = T - End; return In(To - .22 * std::exp(-After * 26) * std::sin(After * 60)); } if (T <= 0) return In(Was); // it stops hard and rings a little
		const int Far = ((Was - To) % Stops + Stops) % Stops + Stops * (R + 2); constexpr double Up = .22; const double Fast = Far / (End - Up / 2), Gone = T < Up ? Fast * T * T / (2 * Up) : Fast * (T - Up / 2); return In(Was - Gone);
	}
}
