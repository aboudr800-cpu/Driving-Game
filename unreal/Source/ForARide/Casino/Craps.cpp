#include "Casino/Craps.h"
#include <algorithm>

namespace Ride::Casino
{
	int DiceNumber(DiceBet B) { static constexpr int N[] = {0, 0, 0, 0, 4, 5, 6, 8, 9, 10, 4, 6, 8, 10, 0, 0}; return B < DiceBet::Count ? N[size_t(B)] : 0; }
	std::string DiceName(DiceBet B) { switch (B) { case DiceBet::Pass: return "the pass line"; case DiceBet::Dont: return "don't pass"; case DiceBet::Odds: return "the odds"; case DiceBet::Field: return "the field"; case DiceBet::Seven: return "any seven"; case DiceBet::Any: return "any craps"; default: return (B >= DiceBet::Hard4 ? "a hard " : "the ") + std::to_string(DiceNumber(B)); } }
	std::string DicePays(DiceBet B, int Point) { switch (B) { case DiceBet::Odds: return Point == 4 || Point == 10 ? "2 to 1" : Point == 5 || Point == 9 ? "3 to 2" : "6 to 5"; case DiceBet::Place4: case DiceBet::Place10: return "9 to 5"; case DiceBet::Place5: case DiceBet::Place9: return "7 to 5"; case DiceBet::Place6: case DiceBet::Place8: return "7 to 6"; case DiceBet::Hard4: case DiceBet::Hard10: case DiceBet::Any: return "7 to 1"; case DiceBet::Hard6: case DiceBet::Hard8: return "9 to 1"; case DiceBet::Seven: return "4 to 1"; default: return "1 to 1"; } }
	Chips Craps::Live(int S) const { Chips Sum = 0; for (const Chips C : Places[size_t(S)].On) Sum += C; return Sum; }
	bool Craps::May(int S, DiceBet B, Chips Sum) const
	{
		if (On != Stage::Bets || !Taken(S) || B >= DiceBet::Count || Sum < 1 || Sum > Seats[size_t(S)].Stack || !Is.Fits(Places[size_t(S)].On[size_t(B)] + Sum)) return false;
		if (B == DiceBet::Pass || B == DiceBet::Dont) return !Point; return B != DiceBet::Odds || (Point && Places[size_t(S)].On[0] > 0);
	}
	void Craps::Next() { const int N = int(Seats.size()); for (int K = 1; K <= N; K++) if (const int S = (std::max(Shooter, -1) + K + N) % N; Taken(S)) { Shooter = S; return; } Shooter = -1; }
	void Craps::Check_() { if (On != Stage::Bets) return; if (Shooter < 0 || !Taken(Shooter)) Next(); bool bAny = false; for (size_t K = 0; K < Seats.size(); K++) bAny |= Live(int(K)) > 0; if (!bAny) { Left = -1; bThrow = false; } else if (Left < 0) Left = ForBets; if (bAny && bThrow) Left = std::min(Left, .3); }
	bool Craps::Bet(int S, int B, Chips Sum) { if (B < 0 || !May(S, DiceBet(B), Sum)) return false; Seats[size_t(S)].Stack -= Sum; Places[size_t(S)].On[size_t(B)] += Sum; Check_(); return true; }
	bool Craps::Take(int S, int B) { if (On != Stage::Bets || !Taken(S) || B < 0 || B >= DiceBets || (B == 0 && Point)) return false; Chips& C = Places[size_t(S)].On[size_t(B)]; if (!C) return false; const Chips Back = C; C = 0; Pay(S, Back); Check_(); return true; }
	bool Craps::Clear(int S) { bool bAny = false; for (int B = 0; B < DiceBets; B++) bAny |= Take(S, B); return bAny; }
	bool Craps::Throw(int S) { if (On != Stage::Bets || S != Shooter || !Taken(S) || !Live(S)) return false; bThrow = true; Check_(); return true; }

	Chips Craps::Decide(int S, int A, int B, bool bPays)
	{
		auto& L = Places[size_t(S)].On; const int N = A + B; const bool bHard = A == B, bCraps = N == 2 || N == 3 || N == 12; Chips Won = 0, Back = 0, Gone = 0; const auto Wins = [&](DiceBet W, Chips Of, Chips To, bool bStays = false) { Chips& C = L[size_t(W)]; Won += C / To * Of + C % To * Of / To; if (!bStays) { Back += C; C = 0; } }; const auto Lost = [&](DiceBet W) { Gone += L[size_t(W)]; L[size_t(W)] = 0; };
		if (N == 2 || N == 12) Wins(DiceBet::Field, N == 2 ? 2 : 3, 1); else if (N == 3 || N == 4 || (N > 8 && N < 12)) Wins(DiceBet::Field, 1, 1); else Lost(DiceBet::Field);
		if (N == 7) Wins(DiceBet::Seven, 4, 1); else Lost(DiceBet::Seven); if (bCraps) Wins(DiceBet::Any, 7, 1); else Lost(DiceBet::Any); // those three are for one throw
		if (!Point) { if (N == 7 || N == 11) { Wins(DiceBet::Pass, 1, 1); Lost(DiceBet::Dont); } else if (bCraps) { Lost(DiceBet::Pass); if (N == 12) Wins(DiceBet::Dont, 0, 1); else Wins(DiceBet::Dont, 1, 1); } }
		else
		{
			if (N == Point) { Wins(DiceBet::Pass, 1, 1); if (N == 4 || N == 10) Wins(DiceBet::Odds, 2, 1); else if (N == 5 || N == 9) Wins(DiceBet::Odds, 3, 2); else Wins(DiceBet::Odds, 6, 5); Lost(DiceBet::Dont); } else if (N == 7) { Lost(DiceBet::Pass); Lost(DiceBet::Odds); Wins(DiceBet::Dont, 1, 1); }
			for (int K = int(DiceBet::Place4); K <= int(DiceBet::Place10); K++) { const DiceBet W = DiceBet(K); const int On_ = DiceNumber(W); if (N == 7) Lost(W); else if (N == On_) Wins(W, On_ == 6 || On_ == 8 ? 7 : On_ == 5 || On_ == 9 ? 7 : 9, On_ == 6 || On_ == 8 ? 6 : 5, true); } // a place bet stays there and wins again
			for (int K = int(DiceBet::Hard4); K <= int(DiceBet::Hard10); K++) { const DiceBet W = DiceBet(K); const int On_ = DiceNumber(W); if (N == 7 || (N == On_ && !bHard)) Lost(W); else if (N == On_) Wins(W, On_ == 6 || On_ == 8 ? 9 : 7, 1, true); }
		}
		if (bPays) { Kept += Gone - Won; Pay(S, Won + Back); } return Won;
	}
	void Craps::Step(double Dt)
	{
		if (On == Stage::Bets && (Shooter < 0 || !Taken(Shooter))) Next(); if (Left < 0 || (Left -= Dt) > 0) return; Left = -1;
		if (On == Stage::Bets) { bThrow = false; bool bAny = false; for (size_t K = 0; K < Seats.size(); K++) { Places[K].Won = 0; bAny |= Live(int(K)) > 0; } if (!bAny) return; for (uint8_t& D : Dice) D = uint8_t(1 + Below(Roll, 6)); Thrown++; On = Stage::Roll; Left = ForRoll; }
		else if (On == Stage::Roll)
		{
			On = Stage::Pay; Left = ForPay; const int N = Dice[0] + Dice[1]; for (size_t K = 0; K < Seats.size(); K++) if (Seats[K].Who) Places[K].Won = Decide(int(K), Dice[0], Dice[1]);
			const bool bOut = Point && N == 7; if (!Point) { if (N == 4 || N == 5 || N == 6 || N == 8 || N == 9 || N == 10) Point = N; } else if (N == 7 || N == Point) Point = 0; if (bOut) Next(); // the dice go on to the next one
		}
		else { On = Stage::Bets; for (size_t K = 0; K < Seats.size(); K++) if (Seats[K].bGoing) { Rise(int(K), false); if (!Live(int(K))) Free(int(K)); } Between(); Check_(); }
	}
	void Craps::Emptied(int S) { Places[size_t(S)] = {}; if (Shooter == S) Next(); }
	void Craps::Rise(int S, bool bLost) // whoever goes takes back what may be taken; a pass bet with a point waits for its throw
	{
		if (!bLost && On == Stage::Roll) return; auto& L = Places[size_t(S)].On; Chips Back = 0; for (int B = 0; B < DiceBets; B++) if (bLost || B || !Point) { Back += L[size_t(B)]; L[size_t(B)] = 0; } Pay(S, Back); Check_();
	}
}
