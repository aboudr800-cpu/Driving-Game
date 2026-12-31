#include "Casino/Slots.h"
#include <algorithm>
#include <cmath>

namespace Ride::Casino
{
	static constexpr uint8_t Strip[3][11] = {{1, 5, 7, 4, 6, 2, 5, 8, 3, 6, 7}, {6, 1, 5, 7, 3, 8, 5, 2, 6, 4, 7}, {5, 6, 7, 2, 5, 8, 4, 1, 7, 3, 6}};
	Symbol SymbolAt(int R, int S) { return S % 2 || R < 0 || R > 2 || S < 0 || S >= Stops ? Symbol::None : Symbol(Strip[R][S / 2]); }
	bool Diamonds(const Stop3& S) { for (int R = 0; R < 3; R++) if (SymbolAt(R, S[size_t(R)]) != Symbol::Diamond) return false; return true; }
	int Pays(Symbol A, Symbol B, Symbol C)
	{
		int Wild = 0, Cherries = 0, Bars = 0, None = 0; Symbol One = Symbol::None; bool bSame = true; for (const Symbol S : {A, B, C}) { if (S == Symbol::Diamond) { Wild++; continue; } if (S == Symbol::None) None++; if (S == Symbol::Cherry) Cherries++; if (S == Symbol::Bar1 || S == Symbol::Bar2 || S == Symbol::Bar3) Bars++; if (One == Symbol::None) One = S; else if (One != S) bSame = false; }
		if (Wild == 3) return 400; const int Twice = 1 << Wild; if (!None && bSame) { switch (One) { case Symbol::Seven: return 100 * Twice; case Symbol::Bar3: return 40 * Twice; case Symbol::Bar2: return 25 * Twice; case Symbol::Cherry: return 20 * Twice; case Symbol::Bar1: case Symbol::Bell: return 12 * Twice; case Symbol::Plum: return 10 * Twice; default: break; } }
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
