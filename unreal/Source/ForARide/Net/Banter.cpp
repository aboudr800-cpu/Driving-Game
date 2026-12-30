#include "Net/Banter.h"
#include <algorithm>

namespace Ride::Casino
{
	const char* SpeakerName(Speaker S) { static const char* const N[] = {"cards1", "roulette", "poker", "cards2", "high", "craps", "bar", "cash", "valet", "guard", "waiter"}; return S < Speaker::Count ? N[size_t(S)] : ""; }
	const char* SpeakerTitle(Speaker S) { static const char* const N[] = {"Dealer", "Croupier", "Dealer", "Dealer", "Dealer", "Dealer", "Bartender", "Cashier", "Valet", "Guard", "Waiter"}; return S < Speaker::Count ? N[size_t(S)] : ""; }
	static uint32_t Stir(uint32_t H) { H ^= H >> 16; H *= 0x85EBCA6Bu; H ^= H >> 13; H *= 0xC2B2AE35u; return H ^ (H >> 16); }
	static bool Lives(const Hand& H) { return Count(H.Cards).Points <= 21 && !H.Natural(); }

	Banter::Banter(const VoicePack& Of, const Tables& T) : Pack(Of), Were(T.Count())
	{
		int Cards_ = 0; for (size_t K = 0; K < T.Count(); K++) Who.push_back(T.Kind(K) == Game::Roulette ? Speaker::Roulette : T.Kind(K) == Game::Poker ? Speaker::Poker : T.Kind(K) == Game::Craps ? Speaker::Craps : std::array{Speaker::Cards1, Speaker::Cards2, Speaker::High}[size_t(std::min(Cards_++, 2))]);
	}
	void Banter::Say(Speaker S, const std::string& What, double Within, int Where)
	{
		if (Pack.Ways(SpeakerName(S), What).empty()) return; auto& Q = Now[size_t(S)].Next; if (Q.size() > 3) Q.pop_front(); uint32_t H = State_ ? State_ : Any++ * 2654435769u; for (const char C : What) H = Stir(H + uint8_t(C) + 77); Q.push_back({What, Clock + Within, H, Where});
	}
	void Banter::Tell(size_t K, const std::string& What, double Within) { Say(Who[K], What, Within, int(K)); }
	void Banter::Meets(Speaker S, double Away, double Near, int Where, const char* What)
	{
		Met& M = Known[size_t(S)][size_t(Where) % 4]; if (Away > Near * 1.8) M.bClose = false; if (Away > Near || M.bClose) return; M.bClose = true; if (Clock < M.Again) return; M.Again = Clock + 75; if (!Busy(S)) Say(S, What, 1, Where);
	}

	void Banter::Guests(size_t K, const Table& T, Seen& S)
	{
		for (size_t I = 0; I < T.Seats.size(); I++) { const uint64_t W = T.Seats[I].Who; if (I >= S.Sits.size()) S.Sits.push_back(W); else if (W != S.Sits[I]) { const uint64_t Was = S.Sits[I]; S.Sits[I] = W; if (W && !Tables::Bot(W)) Tell(K, "hello", 5); else if (!W && Was && !Tables::Bot(Was)) Tell(K, "bye", 5); } }
	}

	void Banter::Cards(size_t K, const Blackjack& B, Seen& S)
	{
		using St = Blackjack::Stage; const bool bNew = int(B.On) != S.On; const auto Total = [&](const Hand& H) { const auto C = Count(H.Cards); Tell(K, (C.bSoft && C.Points < 21 ? "soft" : "hard") + std::to_string(C.Points), 2); };
		if (bNew && B.On == St::Bets && std::any_of(B.Seats.begin(), B.Seats.end(), [](const Chair& C) { return C.Who; })) Tell(K, "bets", 4); if (bNew && B.On == St::Deal) { Clear(K); Tell(K, "deal"); } if (bNew && B.On == St::Insure) Tell(K, "insure");
		if (bNew && B.On > St::Insure && S.On >= 0 && S.On <= int(St::Insure)) for (const auto& P : B.Places) if (!P.Hands.empty() && P.Hands[0].Natural()) { if (!(B.On == St::Pay && Count(B.Dealer).Points == 21)) Tell(K, "blackjack", 5); break; }
		bool bSaid = false; if (B.On >= St::Play && S.On >= int(St::Insure) - 1) for (size_t P = 0; P < B.Places.size() && P < S.Hands.size(); P++)
		{
			const auto &Is = B.Places[P].Hands, &Was = S.Hands[P]; if (Was.empty()) continue; if (Is.size() > Was.size()) { Tell(K, "split"); bSaid = true; continue; }
			for (size_t H = 0; H < Is.size() && H < Was.size(); H++) if (Is[H].Cards.size() > Was[H].Cards.size() && Was[H].Cards.size() > 1) { if (Is[H].bDouble && !Was[H].bDouble) Tell(K, "double"); if (Count(Is[H].Cards).Points > 21) Tell(K, "bust"); else Total(Is[H]); bSaid = true; }
		}
		const bool bTurn = B.On == St::Play && B.Turn >= 0 && size_t(B.Turn) < B.Places.size() && size_t(B.Which) < B.Places[size_t(B.Turn)].Hands.size(); if (bTurn && (bNew || B.Turn != S.Turn || B.Which != S.Which)) { S.bTold = false; if (!bSaid || B.Turn != S.Turn || B.Which != S.Which) Total(B.Places[size_t(B.Turn)].Hands[size_t(B.Which)]); }
		if (bTurn && B.Left >= 0 && B.Left < 9 && !S.bTold) { S.bTold = true; Tell(K, "wait"); }
		if (bNew && B.On == St::Pay && S.On >= 0 && !B.Dealer.empty())
		{
			const int D = Count(B.Dealer).Points; bool bAny = false; int Won = 0, Push = 0, Lost = 0; for (const auto& P : B.Places) for (const Hand& H : P.Hands) { bAny |= Lives(H); Won += H.Is == Fate::Won; Push += H.Is == Fate::Push; Lost += H.Is == Fate::Lost; }
			if (D == 21 && B.Dealer.size() == 2) Tell(K, "dealerblackjack", 5); else if (bAny && D > 21) Tell(K, "dealerbust", 5); else if (bAny && D >= 17) Tell(K, "dealer" + std::to_string(D), 5); if (Push && !Won && !Lost) Tell(K, "push", 5); else if (Won && !Push && !Lost) Tell(K, "won", 5);
		}
		S.On = int(B.On); S.Turn = B.Turn; S.Which = B.Which; S.Hands.clear(); for (const auto& P : B.Places) S.Hands.push_back(P.Hands);
	}

	void Banter::Wheel(size_t K, const Roulette& R, Seen& S)
	{
		using St = Roulette::Stage; const bool bNew = int(R.On) != S.On, bAny = std::any_of(R.Seats.begin(), R.Seats.end(), [](const Chair& C) { return C.Who; }); if (R.On != St::Pay) { S.Hit = {}; for (const auto& P : R.Places) for (const auto& B : P.Bets) if (const auto& At = Spots()[B.Spot]; At.On.size() == 1) S.Hit[size_t(At.On[0])] = true; }
		if (bNew && R.On == St::Bets && bAny) { Tell(K, "bets", 4); S.bTold = false; } if (R.On == St::Bets && !bNew && R.Left > 3.5 && R.Left < 6.5 && !S.bTold && S.Left > R.Left && S.Left < 8) { S.bTold = true; Tell(K, "last", 1.5); } if (bNew && R.On == St::Spin) { Clear(K); Tell(K, "closed", 4); }
		if (bNew && R.On == St::Pay && S.On >= 0 && R.Number >= 0 && R.Number < 37)
		{
			Clear(K); Tell(K, "number" + std::to_string(R.Number), 4); bool bWon = false; for (const auto& P : R.Places) bWon |= P.Won > 0; if (S.Last == R.Number) Tell(K, "again", 5); if (S.Hit[size_t(R.Number)]) Tell(K, "big", 5); else Tell(K, bWon ? "paid" : "none", 5);
		}
		if (R.On == St::Pay) S.Last = R.Number; S.Left = R.Left; S.On = int(R.On);
	}

	void Banter::Holdem(size_t K, const Poker& P, Seen& S, double Dt)
	{
		using St = Poker::Stage; using Act = Poker::Act; const bool bNew = int(P.On) != S.On; if (bNew && P.On == St::Deal) { Clear(K); Tell(K, "start"); }
		for (size_t I = 0; I < P.Places.size(); I++) // what somebody has done; the small things not every time, or he would never be quiet
		{
			const auto& Q = P.Places[I]; if (I >= S.Did.size()) { S.Did.push_back(Q.Did); S.Bets.push_back(Q.Bet); continue; } const bool bDid = Q.Did != S.Did[I] || (Q.Bet > S.Bets[I] && Q.Did != Act::Blind); const Chips Before = S.Bets.empty() ? 0 : *std::max_element(S.Bets.begin(), S.Bets.end()); S.Did[I] = Q.Did; S.Bets[I] = Q.Bet; if (!bDid || P.On == St::Wait || P.On == St::Deal) continue;
			const bool bLoud = Stir(State_ + uint32_t(I)) % 3 == 0; if (Q.Did == Act::AllIn) Tell(K, "allin"); else if (Q.Did == Act::Raise) Tell(K, Before > 0 ? "raise" : "bet", 2); else if (bLoud) Tell(K, Q.Did == Act::Fold ? "fold" : Q.Did == Act::Call ? "call" : Q.Did == Act::Check ? "check" : "", 1.2);
		}
		if (P.Board.size() > S.Board) { const size_t N = P.Board.size(); Tell(K, N <= 3 ? "flop" : N == 4 ? "turn" : "river"); } S.Board = P.Board.size(); if (bNew && P.On == St::Show) Tell(K, "show", 4);
		if (P.Turn != S.Turn) { S.Waits = 0; S.bTold = false; } const bool bHuman = P.On == St::Bets && P.Turn >= 0 && size_t(P.Turn) < P.Seats.size() && P.Seats[size_t(P.Turn)].Who && !Tables::Bot(P.Seats[size_t(P.Turn)].Who); if (bHuman) { const double Was = S.Waits; S.Waits += Dt; if (Was < 3 && S.Waits >= 3) Tell(K, "yours", 1.5); if (Was < 14 && S.Waits >= 14) Tell(K, "wait", 1.5); }
		if (bNew && P.On == St::Pay && S.On >= 0)
		{
			std::vector<uint32_t> Won; int Open = 0; for (const auto& Q : P.Places) { Open += Q.bOpen; if (Q.Won > 0) Won.push_back(Q.Hand); } const uint32_t Best = Won.empty() ? 0 : *std::max_element(Won.begin(), Won.end()); if (Won.empty()) {} else if (Open < 2) Tell(K, "folded", 4); else if (std::count(Won.begin(), Won.end(), Best) > 1) Tell(K, "split", 4); else Tell(K, "hand" + std::to_string(int(RankOf(Best))), 4);
		}
		S.On = int(P.On); S.Turn = P.Turn;
	}

	void Banter::Dice(size_t K, const Craps& C, Seen& S)
	{
		using St = Craps::Stage; const bool bNew = int(C.On) != S.On; if (bNew && C.On == St::Bets && C.Shooter >= 0) { if (S.Shooter >= 0 && C.Shooter != S.Shooter) Tell(K, "shooter", 4); if (!C.Point) Tell(K, "bets", 5); } if (bNew && C.On == St::Roll) { Clear(K); Tell(K, "out"); }
		if (bNew && C.On == St::Pay && S.On >= 0)
		{
			Clear(K); const int A = C.Dice[0], B = C.Dice[1], N = A + B, P = S.Point; const std::string Nr = std::to_string(N); // P: the point there was before this throw
			if (!P) Tell(K, N == 7 ? "natural" : N == 11 ? "yo" : N == 2 || N == 3 || N == 12 ? "craps" + Nr : "point" + Nr, 4); else if (N == 7) Tell(K, "sevenout", 4); else if (N == P) Tell(K, "made", 4); else Tell(K, (A == B && (N == 4 || N == 6 || N == 8 || N == 10) ? "hard" : "roll") + Nr, 4);
		}
		if (C.On != St::Pay) S.Point = C.Point; S.On = int(C.On); if (C.On == St::Bets && C.Shooter >= 0) S.Shooter = C.Shooter;
	}

	void Banter::Step(const Tables& T, double Dt)
	{
		Clock += Dt; for (size_t K = 0; K < Who.size() && K < T.Count(); K++)
		{
			const Table& Is = T.At(K); Seen& S = Were[K]; State_ = uint32_t(K + 1) * 7919u; for (const Chair& C : Is.Seats) State_ = Stir(State_ + uint32_t(C.Stack)); State_ |= 1; // everybody at the table knows how much lies before whom
			if (!T.Ready()) { S = {}; continue; } Guests(K, Is, S); switch (T.Kind(K)) { case Game::Blackjack: Cards(K, T.Cards(K), S); break; case Game::Roulette: Wheel(K, T.Wheel(K), S); break; case Game::Poker: Holdem(K, T.Holdem(K), S, Dt); break; case Game::Craps: Dice(K, T.Dice(K), S); break; }
		}
		State_ = 0; for (size_t I = 0; I < Now.size(); I++)
		{
			Mouth& M = Now[I]; M.Left = std::max(0., M.Left - Dt); while (!M.Next.empty() && M.Next.front().Until < Clock) M.Next.pop_front(); if (M.Left > 0 || M.Next.empty()) continue;
			const Wish W = M.Next.front(); M.Next.pop_front(); const auto& Ways = Pack.Ways(SpeakerName(Speaker(I)), W.What); if (Ways.empty()) continue; const int L = Ways[W.Way % Ways.size()]; M.Left = Pack.Lines[size_t(L)].Long + .22; Out.push_back({Speaker(I), L, W.Where});
		}
	}
}
