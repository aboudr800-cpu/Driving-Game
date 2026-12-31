#include "Casino/Blackjack.h"
#include <algorithm>

namespace Ride::Casino
{
	Total Count(const std::vector<Card>& C) { Total T; int Aces = 0; for (const Card& K : C) { T.Points += K.Points(); Aces += K.Rank() == 14; } while (T.Points > 21 && Aces) { T.Points -= 10; Aces--; } T.bSoft = Aces > 0; return T; }

	bool Blackjack::Bet(int S, Chips Sum)
	{
		if (On != Stage::Bets || !Taken(S)) return false;
		Place& P = Places[size_t(S)]; Chair& C = Seats[size_t(S)]; if (Sum && (!Is.Fits(Sum) || Sum > C.Stack + P.Bet)) return false;
		C.Stack += P.Bet - Sum; P.Bet = Sum; P.bReady = false; Check_(); return true;
	}
	bool Blackjack::Ready(int S) { if (On != Stage::Bets || !Taken(S) || !Places[size_t(S)].Bet) return false; Places[size_t(S)].bReady = true; Check_(); return true; }
	// The clock runs as soon as one bet lies there; when everybody at the table is ready nobody waits for it.
	void Blackjack::Check_() { bool bAny = false, bAll = true; for (size_t K = 0; K < Seats.size(); K++) if (Taken(int(K))) { bAny |= Places[K].Bet > 0; bAll &= Places[K].bReady; } if (!bAny) Left = -1; else if (bAll) Left = std::min(Left < 0 ? .5 : Left, .5); else if (Left < 0) Left = ForBets; }

	void Blackjack::Begin()
	{
		if (Pack.Left() < 60 || Pack.Low()) Pack.Shuffle(Roll);
		Dealer.clear(); bHole = true; Dealt = 0; Turn = -1; Which = 0;
		for (Place& P : Places) { P.Hands.clear(); P.Sure = 0; P.bAsked = P.bReady = false; if (P.Bet) { P.Last = P.Bet; P.Hands.push_back({}); P.Hands[0].Bet = P.Bet; P.Bet = 0; } } On = Stage::Deal; Left = ForCard;
	}
	void Blackjack::Look() // everybody has two cards
	{
		if (Count(Dealer).Points == 21) { Settle(); return; } for (Place& P : Places) for (Hand& H : P.Hands) H.bDone = H.Natural(); On = Stage::Play; Turn = -1; Next();
	}
	void Blackjack::Next()
	{
		if (Turn >= 0) for (Which++; Which < int(Places[size_t(Turn)].Hands.size()); Which++) if (Reach(); !Places[size_t(Turn)].Hands[size_t(Which)].bDone) return;
		for (Turn++; Turn < int(Places.size()); Turn++) for (Which = 0; Which < int(Places[size_t(Turn)].Hands.size()); Which++) if (Reach(); !Places[size_t(Turn)].Hands[size_t(Which)].bDone) return;
		Turn = -1; On = Stage::Dealer; Left = ForCard * 1.5;
	}
	void Blackjack::Reach() // the hand whose turn it is now: the second half of a pair gets its card here
	{
		Hand& H = Places[size_t(Turn)].Hands[size_t(Which)]; Left = ForTurn; if (Seats[size_t(Turn)].bGoing) { if (H.Cards.size() < 2) H.Cards.push_back(Draw()); H.bDone = true; return; }
		if (H.Cards.size() < 2) { const bool bAce = H.Cards[0].Rank() == 14; H.Cards.push_back(Draw()); if (bAce) H.bDone = true; } if (Count(H.Cards).Points >= 21) H.bDone = true;
	}
	bool Blackjack::Insure(int S, bool bYes)
	{
		if (On != Stage::Insure || !Taken(S) || !In_(S) || Places[size_t(S)].bAsked) return false;
		Place& P = Places[size_t(S)]; const Chips Half = P.Hands[0].Bet / 2; if (bYes && (Half < 1 || Half > Seats[size_t(S)].Stack)) return false;
		if (bYes) { P.Sure = Half; Seats[size_t(S)].Stack -= Half; } P.bAsked = true; bool bAll = true; for (size_t K = 0; K < Seats.size(); K++) bAll &= !Taken(int(K)) || !In_(int(K)) || Places[K].bAsked; if (bAll) Left = std::min(Left, .5); return true;
	}
	bool Blackjack::Can(int S, Move M) const
	{
		if (On != Stage::Play || S != Turn || !Taken(S)) return false;
		const Place& P = Places[size_t(S)]; const Hand& H = P.Hands[size_t(Which)]; if (H.bDone) return false; if (M == Move::Hit || M == Move::Stand) return true;
		return H.Cards.size() == 2 && H.Bet <= Seats[size_t(S)].Stack && (M == Move::Double || (P.Hands.size() < 4 && H.Cards[0].Points() == H.Cards[1].Points())); // split aces are done at once and never come here
	}
	bool Blackjack::Do(int S, Move M)
	{
		if (!Can(S, M)) return false;
		Place& P = Places[size_t(S)]; Hand& H = P.Hands[size_t(Which)]; Left = ForTurn;
		if (M == Move::Stand) H.bDone = true;
		else if (M == Move::Split) { Seats[size_t(S)].Stack -= H.Bet; Hand Two; Two.Cards = {H.Cards[1]}; Two.Bet = H.Bet; Two.bSplit = H.bSplit = true; H.Cards.pop_back(); P.Hands.insert(P.Hands.begin() + Which + 1, Two); Reach(); }
		else { if (M == Move::Double) { Seats[size_t(S)].Stack -= H.Bet; H.Bet *= 2; H.bDouble = true; } H.Cards.push_back(Draw()); H.bDone = H.bDouble || Count(H.Cards).Points >= 21; }
		if (P.Hands[size_t(Which)].bDone) Next();
		return true;
	}
	void Blackjack::Settle()
	{
		bHole = false; Turn = -1; const int D = Count(Dealer).Points; const bool bTheirs = Dealer.size() == 2 && D == 21; On = Stage::Pay; Left = ForPay;
		for (size_t K = 0; K < Places.size(); K++)
		{
			Place& P = Places[K]; if (P.Hands.empty()) continue; Chips Back = bTheirs ? P.Sure * 3 : 0, Bets = P.Sure; P.Sure = 0;
			for (Hand& H : P.Hands)
			{
				const int M = Count(H.Cards).Points; const bool bMine = H.Natural(); H.bDone = true; H.Is = bMine && !bTheirs ? Fate::Natural : M > 21 || (bTheirs && !bMine) || (D <= 21 && M < D) ? Fate::Lost : D > 21 || M > D ? Fate::Won : Fate::Push;
				H.Got = H.Is == Fate::Natural ? H.Bet + (H.Bet * 3 + 1) / 2 : H.Is == Fate::Won ? H.Bet * 2 : H.Is == Fate::Push ? H.Bet : 0; Bets += H.Bet; Back += H.Got; // half a dollar goes to the player
			}
			Kept += Bets - Back; Pay(int(K), Back); if (Seats[K].bGoing) Free(int(K));
		}
	}
	void Blackjack::Step(double Dt)
	{
		if (Left < 0 || (Left -= Dt) > 0) return;
		Left = 0;
		switch (On)
		{
			case Stage::Bets: { bool bAny = false; for (const Place& P : Places) bAny |= P.Bet > 0; if (bAny) Begin(); else Left = -1; break; }
			case Stage::Deal: // one card at a time, twice round the table, the dealer last
			{
				const int All = int(Places.size()) + 1; while (Dealt < All * 2 && Dealt % All < All - 1 && !In_(Dealt % All)) Dealt++; Left = ForCard;
				if (Dealt < All * 2) { if (Dealt % All == All - 1) Dealer.push_back(Draw()); else Places[size_t(Dealt % All)].Hands[0].Cards.push_back(Draw()); Dealt++; break; }
				if (Dealer[0].Rank() != 14) { Look(); break; } On = Stage::Insure; Left = ForSure; bool bAsks = false; for (size_t K = 0; K < Seats.size(); K++) bAsks |= Taken(int(K)) && In_(int(K)); if (!bAsks) Left = .5; break;
			}
			case Stage::Insure: Look(); break;
			case Stage::Play: if (Turn >= 0 && In_(Turn)) Places[size_t(Turn)].Hands[size_t(Which)].bDone = true; Next(); break;
			case Stage::Dealer:
			{
				Left = ForCard * 1.5; if (bHole) { bHole = false; break; } bool bAny = false; for (const Place& P : Places) for (const Hand& H : P.Hands) bAny |= Count(H.Cards).Points <= 21 && !H.Natural(); // against nobody the dealer draws nothing
				if (bAny && Count(Dealer).Points < 17) Dealer.push_back(Draw()); else Settle(); break;
			}
			case Stage::Pay: for (Place& P : Places) P.Hands.clear(); Dealer.clear(); On = Stage::Bets; Left = -1; Between(); break;
		}
	}
	Chips Blackjack::Live(int S) const { const Place& P = Places[size_t(S)]; Chips Sum = P.Bet + P.Sure; if (On != Stage::Pay) for (const Hand& H : P.Hands) Sum += H.Bet; return Sum; }
	void Blackjack::Void(int S) { Places[size_t(S)] = {}; bool bAny = false; for (const Place& P : Places) bAny |= !P.Hands.empty() || P.Bet; if (!bAny) { On = Stage::Bets; Turn = -1; Dealer.clear(); Left = -1; } }
	void Blackjack::Rise(int S, bool bLost)
	{
		if (bLost || On == Stage::Bets) { const Chips Back = Live(S); const bool bTurn = On == Stage::Play && Turn == S; Void(S); Pay(S, Back); if (bTurn && On == Stage::Play) { Which = 0; Next(); } if (On == Stage::Bets) Check_(); return; }
		if (On == Stage::Play && Turn == S) { Places[size_t(S)].Hands[size_t(Which)].bDone = true; Next(); } // whoever gets up in the middle stands on what they have
	}
}
