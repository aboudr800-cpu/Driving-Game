#include "Casino/Roulette.h"
#include <algorithm>
#include <cmath>

namespace Ride::Casino
{
	const std::array<uint8_t, 37> Wheel{0, 32, 15, 19, 4, 21, 2, 25, 17, 34, 6, 27, 13, 36, 11, 30, 8, 23, 10, 5, 24, 16, 33, 1, 20, 14, 31, 9, 22, 18, 29, 7, 28, 12, 35, 3, 26};
	bool Red(int N) { return N > 0 && Pocket(N) % 2 == 1; } int Pocket(int N) { return int(std::find(Wheel.begin(), Wheel.end(), N) - Wheel.begin()); } // red and black take turns round the wheel, red after the zero
	bool Spot::Has(int N) const { return std::find(On.begin(), On.end(), N) != On.end(); }
	std::string Spot::Name() const
	{
		static const char* const Names[] = {"", "Split", "Street", "Corner", "Six line", "", "", "Red", "Black", "Odd", "Even", "1 to 18", "19 to 36"}; if (Is == Kind::Dozen) return On[0] == 1 ? "1st dozen" : On[0] == 13 ? "2nd dozen" : "3rd dozen"; if (Is == Kind::Column) return "Column " + std::to_string(On[0]);
		std::string T = Names[size_t(Is)]; if (Inside()) for (const int N : On) T += (T.empty() ? "" : T.back() >= '0' && T.back() <= '9' ? "/" : " ") + std::to_string(N); return T;
	}
	const std::vector<Spot>& Spots()
	{
		static const std::vector<Spot> All = []
		{
			std::vector<Spot> A; const auto At = [](int C, int R) { return C * 3 + R + 1; }; const auto Put = [&](Kind K, std::vector<int> N, double X, double Y) { A.push_back({K, std::move(N), X, Y}); };
			Put(Kind::Straight, {0}, -1, 1); for (int C = 0; C < 12; C++) for (int R = 0; R < 3; R++) Put(Kind::Straight, {At(C, R)}, C, R);
			for (int R = 0; R < 3; R++) Put(Kind::Split, {0, R + 1}, -.5, R);
			for (int C = 0; C < 12; C++) for (int R = 0; R < 3; R++) { if (R < 2) Put(Kind::Split, {At(C, R), At(C, R + 1)}, C, R + .5); if (C < 11) Put(Kind::Split, {At(C, R), At(C + 1, R)}, C + .5, R); }
			for (int R = 0; R < 2; R++) Put(Kind::Street, {0, R + 1, R + 2}, -.5, R + .5);
			for (int C = 0; C < 12; C++) Put(Kind::Street, {At(C, 0), At(C, 1), At(C, 2)}, C, -.5);
			Put(Kind::Corner, {0, 1, 2, 3}, -.5, -.5); for (int C = 0; C < 11; C++) for (int R = 0; R < 2; R++) Put(Kind::Corner, {At(C, R), At(C, R + 1), At(C + 1, R), At(C + 1, R + 1)}, C + .5, R + .5);
			for (int C = 0; C < 11; C++) { std::vector<int> N; for (int K = 0; K < 6; K++) N.push_back(At(C, K)); Put(Kind::Line, N, C + .5, -.5); }
			const auto Those = [&](Kind K, double X, double Y, const auto& Which) { std::vector<int> N; for (int I = 1; I < 37; I++) if (Which(I)) N.push_back(I); Put(K, N, X, Y); };
			for (int D = 0; D < 3; D++) Those(Kind::Dozen, 1.5 + 4 * D, -1.1, [=](int I) { return (I - 1) / 12 == D; });
			for (int R = 0; R < 3; R++) Those(Kind::Column, 12, R, [=](int I) { return (I - 1) % 3 == R; });
			Those(Kind::Low, .5, -2.1, [](int I) { return I < 19; }); Those(Kind::Even, 2.5, -2.1, [](int I) { return I % 2 == 0; }); Those(Kind::Red, 4.5, -2.1, [](int I) { return Red(I); }); Those(Kind::Black, 6.5, -2.1, [](int I) { return !Red(I); }); Those(Kind::Odd, 8.5, -2.1, [](int I) { return I % 2 == 1; }); Those(Kind::High, 10.5, -2.1, [](int I) { return I > 18; });
			return A;
		}(); return All;
	}
	int SpotAt(double X, double Y)
	{
		int Best = -1; if (Y < -.75) { if (X < -.5 || X >= 11.5 || Y < -2.6) return -1; const Kind Low[6] = {Kind::Low, Kind::Even, Kind::Red, Kind::Black, Kind::Odd, Kind::High}; for (size_t K = 0; K < Spots().size(); K++) if (const Spot& S = Spots()[K]; Y > -1.6 ? S.Is == Kind::Dozen && std::abs(S.X - X) <= 2 : S.Is == Low[size_t((X + .5) / 2)]) return int(K); return -1; }
		if (X < -1.5 || X > 12.5 || Y > 2.5) return -1;
		if (X < -.75) return 0;
		double Near = 1e9; for (size_t K = 0; K < Spots().size(); K++) { const Spot& S = Spots()[K]; if (S.Y < -.75) continue; const double D = std::hypot(S.X - X, S.Y - Y); if (D < Near) { Near = D; Best = int(K); } } return Best;
	}

	void Roulette::Check_() { bool bAny = false, bAll = true; for (size_t K = 0; K < Seats.size(); K++) if (Taken(int(K))) { bAny |= !Places[K].Bets.empty(); bAll &= Places[K].bReady; } if (!bAny) Left = -1; else if (bAll) Left = std::min(Left < 0 ? .5 : Left, .5); else if (Left < 0) Left = ForBets; }
	bool Roulette::Bet(int S, int On_, Chips Sum)
	{
		if (On != Stage::Bets || !Taken(S) || On_ < 0 || size_t(On_) >= Spots().size() || Sum < 1 || Sum > Seats[size_t(S)].Stack) return false;
		Place& P = Places[size_t(S)]; Stake* Has = nullptr; for (Stake& B : P.Bets) if (B.Spot == On_) Has = &B;
		const Chips All = Sum + (Has ? Has->Sum : 0); if (!Is.Fits(All)) return false; Seats[size_t(S)].Stack -= Sum; if (Has) Has->Sum = All; else P.Bets.push_back({uint8_t(On_), Sum}); P.bReady = false; Check_(); return true;
	}
	bool Roulette::Take(int S, int On_)
	{
		if (On != Stage::Bets || !Taken(S)) return false;
		auto& L = Places[size_t(S)].Bets; for (size_t K = 0; K < L.size(); K++) if (L[K].Spot == On_) { const Chips Back = L[K].Sum; L.erase(L.begin() + ptrdiff_t(K)); Places[size_t(S)].bReady = false; Pay(S, Back); Check_(); return true; }
		return false;
	}
	bool Roulette::Clear(int S) { if (On != Stage::Bets || !Taken(S)) return false; const Chips Back = Live(S); Places[size_t(S)].Bets.clear(); Places[size_t(S)].bReady = false; Pay(S, Back); Check_(); return true; }
	bool Roulette::Again(int S) { if (On != Stage::Bets || !Taken(S)) return false; Place& P = Places[size_t(S)]; Chips Sum = 0; for (const Stake& B : P.Last) { if (!Is.Fits(B.Sum)) return false; Sum += B.Sum; } if (!P.Bets.empty() || !Sum || Sum > Seats[size_t(S)].Stack) return false; P.Bets = P.Last; Seats[size_t(S)].Stack -= Sum; P.bReady = false; Check_(); return true; }
	bool Roulette::Ready(int S) { if (On != Stage::Bets || !Taken(S) || Places[size_t(S)].Bets.empty()) return false; Places[size_t(S)].bReady = true; Check_(); return true; }
	void Roulette::Step(double Dt)
	{
		if (Left < 0 || (Left -= Dt) > 0) return;
		Left = -1;
		if (On == Stage::Bets) { bool bAny = false; for (Place& P : Places) { bAny |= !P.Bets.empty(); P.bReady = false; P.Won = 0; } if (!bAny) return; Number = int(Below(Roll, 37)); Spun++; On = Stage::Spin; Left = ForSpin; }
		else if (On == Stage::Spin)
		{
			On = Stage::Pay; Left = ForPay; Before.insert(Before.begin(), uint8_t(Number)); if (Before.size() > 12) Before.pop_back();
			for (size_t K = 0; K < Places.size(); K++) { Place& P = Places[K]; if (P.Bets.empty()) continue; Chips Bets = 0; for (const Stake& B : P.Bets) { const Spot& W = Spots()[B.Spot]; Bets += B.Sum; if (W.Has(Number)) P.Won += B.Sum * (W.Pays() + 1); } P.Last.swap(P.Bets); P.Bets.clear(); Kept += Bets - P.Won; Pay(int(K), P.Won); if (Seats[K].bGoing) Free(int(K)); }
		}
		else { On = Stage::Bets; Between(); Check_(); }
	}
	Chips Roulette::Live(int S) const { Chips Sum = 0; for (const Stake& B : Places[size_t(S)].Bets) Sum += B.Sum; return Sum; }
	void Roulette::Rise(int S, bool bLost) { if (bLost || On == Stage::Bets) { const Chips Back = Live(S); Void(S); Pay(S, Back); if (On == Stage::Bets) Check_(); } } // once the ball rolls, a bet stays where it is
}
