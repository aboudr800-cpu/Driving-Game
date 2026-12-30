#include "Casino/Poker.h"
#include <algorithm>

namespace Ride::Casino
{
	// The kind of hand in the bits from 20 up, below it five ranks of four bits each, the most important first.
	uint32_t Worth(const std::vector<Card>& C)
	{
		std::array<int, 15> Of{}; std::array<uint32_t, 4> Suits{}; std::array<int, 4> Many{}; uint32_t Any = 0; for (const Card& K : C) { Of[size_t(K.Rank())]++; Any |= 1u << K.Rank(); Suits[size_t(K.Suit())] |= 1u << K.Rank(); Many[size_t(K.Suit())]++; }
		const auto Run = [](uint32_t B) { if (B & 1u << 14) B |= 2; for (int H = 14; H > 4; H--) if ((B >> (H - 4) & 31u) == 31u) return H; return 0; }; // the ace also counts one
		const auto Make = [](Rank R, const std::array<int, 5>& T) { uint32_t W = uint32_t(R); for (const int K : T) W = W << 4 | uint32_t(K); return W; };
		const auto Tops = [](uint32_t B, int N, std::array<int, 5>& T, int From) { for (int R = 14; R > 1 && N; R--) if (B & 1u << R) { T[size_t(From++)] = R; N--; } };
		uint32_t Flush = 0; for (size_t S = 0; S < 4; S++) if (Many[S] > 4) Flush = Suits[S]; std::array<int, 5> T{};
		if (Flush) if (const int H = Run(Flush)) { T[0] = H; return Make(Rank::StraightFlush, T); }
		int Four = 0, Three = 0, Two = 0, Next = 0; for (int R = 14; R > 1; R--) { const int N = Of[size_t(R)]; if (N == 4 && !Four) Four = R; else if (N == 3 && !Three) Three = R; else if (N >= 2) { if (!Two) Two = R; else if (!Next) Next = R; } }
		if (Four) { T[0] = Four; Tops(Any & ~(1u << Four), 1, T, 1); return Make(Rank::Four, T); } if (Three && Two) { T[0] = Three; T[1] = Two; return Make(Rank::Full, T); }
		if (Flush) { Tops(Flush, 5, T, 0); return Make(Rank::Flush, T); } if (const int H = Run(Any)) { T[0] = H; return Make(Rank::Straight, T); }
		if (Three) { T[0] = Three; Tops(Any & ~(1u << Three), 2, T, 1); return Make(Rank::Three, T); } if (Next) { T[0] = Two; T[1] = Next; Tops(Any & ~(1u << Two | 1u << Next), 1, T, 2); return Make(Rank::TwoPair, T); }
		if (Two) { T[0] = Two; Tops(Any & ~(1u << Two), 3, T, 1); return Make(Rank::Pair, T); } Tops(Any, 5, T, 0); return Make(Rank::High, T);
	}
	std::string WorthName(uint32_t W)
	{
		static const char* const Ones[] = {"", "", "two", "three", "four", "five", "six", "seven", "eight", "nine", "ten", "jack", "queen", "king", "ace"}; const std::string A = Ones[std::min(14u, W >> 16 & 15u)], B = Ones[std::min(14u, W >> 12 & 15u)]; const auto Many = [](const std::string& S) { return S + (S == "six" ? "es" : "s"); };
		switch (RankOf(W))
		{
			case Rank::StraightFlush: return A == "ace" ? "Royal flush" : "Straight flush, " + A + " high"; case Rank::Four: return "Four " + Many(A); case Rank::Full: return "Full house, " + Many(A) + " over " + Many(B); case Rank::Flush: return "Flush, " + A + " high";
			case Rank::Straight: return "Straight, " + A + " high"; case Rank::Three: return "Three " + Many(A); case Rank::TwoPair: return "Two pair, " + Many(A) + " and " + Many(B); case Rank::Pair: return "Pair of " + Many(A); default: { std::string T = A + " high"; T[0] = char(T[0] - 32); return T; }
		}
	}

	int Poker::After(int S, const std::function<bool(int)>& Good) const { const int N = int(Seats.size()); for (int K = 1; K <= N; K++) if (const int I = (S + K + N) % N; Good(I)) return I; return -1; }
	bool Poker::Wants(int S) const { return Taken(S) && !Places[size_t(S)].bAway && Seats[size_t(S)].Stack > 0; }
	void Poker::Look() { int N = 0; for (int K = 0; K < int(Seats.size()); K++) N += Wants(K); if (N < 2) Left = -1; else if (Left < 0) Left = ForStart; } // two are enough for a hand
	void Poker::Put(int S, Chips Sum) { Chair& C = Seats[size_t(S)]; Place& P = Places[size_t(S)]; Sum = std::min(Sum, C.Stack); C.Stack -= Sum; P.Bet += Sum; P.In += Sum; }
	void Poker::Begin()
	{
		Pack.Shuffle(Roll); Board.clear(); for (int K = 0; K < int(Seats.size()); K++) { Place& P = Places[size_t(K)]; const bool bAway = P.bAway; const int Slept = P.Slept; P = {}; P.bAway = bAway; P.Slept = Slept; P.bIn = Wants(K); }
		const auto Has = [this](int S) { return Places[size_t(S)].bIn; }; Button = After(Button, Has); int N = 0; for (const Place& P : Places) N += P.bIn; const int Small = N == 2 ? Button : After(Button, Has), Other = After(Small, Has); // with two of them the button is the small blind
		Put(Small, Big() / 2); Put(Other, Big()); Places[size_t(Small)].Did = Places[size_t(Other)].Did = Act::Blind; High = Raise = Big(); Turn = -1; On = Stage::Deal; Left = ForCard * 2;
	}
	Chips Poker::ToCall(int S) const { return std::min(High - Places[size_t(S)].Bet, Seats[size_t(S)].Stack); }
	Chips Poker::MaxTo(int S) const { return Places[size_t(S)].Bet + Seats[size_t(S)].Stack; } Chips Poker::MinTo(int S) const { return std::min(High + Raise, MaxTo(S)); }
	bool Poker::MayRaise(int S) const // somebody all in for less than a full raise does not open the betting again for those who have already acted
	{
		const Place& P = Places[size_t(S)]; if (!Mine(S) || MaxTo(S) <= High || (P.Level >= 0 && High - P.Level < Raise)) return false; for (int K = 0; K < int(Seats.size()); K++) if (K != S && Acts(K)) return true; return false;
	}
	Chips Poker::All() const { Chips Sum = 0; if (On != Stage::Pay) for (const Place& P : Places) Sum += P.In; return Sum; }
	std::vector<Pot> Poker::Pots() const
	{
		std::vector<Chips> Steps; for (int K = 0; K < int(Places.size()); K++) if (Plays(K)) Steps.push_back(Places[size_t(K)].In); std::sort(Steps.begin(), Steps.end()); Steps.erase(std::unique(Steps.begin(), Steps.end()), Steps.end()); std::vector<Pot> List; Chips Low = 0;
		for (size_t I = 0; I < Steps.size(); I++) { Pot P; const Chips Top = I + 1 < Steps.size() ? Steps[I] : INT64_MAX; /* what somebody who folded had put in on top of that belongs to the last one */ for (int K = 0; K < int(Places.size()); K++) { const Chips Has = Places[size_t(K)].In; P.Sum += std::min(Has, Top) - std::min(Has, Low); if (Plays(K) && Has >= Steps[I]) P.For.push_back(K); } Low = Steps[I]; if (P.Sum) List.push_back(P); }
		return List;
	}
	void Poker::Next(int From)
	{
		int Alive = 0, Can = 0; bool bOwes = false; for (int K = 0; K < int(Seats.size()); K++) { Alive += Plays(K); if (Acts(K)) { Can++; bOwes |= Places[size_t(K)].Bet < High; } } Turn = -1; if (Alive < 2) { Settle(); return; }
		if (Can > 1 || bOwes) Turn = After(From, [this](int S) { return Acts(S) && (Places[size_t(S)].Level < 0 || Places[size_t(S)].Bet < High); });
		if (Turn >= 0) { On = Stage::Bets; Left = ForTurn; return; }
		if (Can < 2) for (int K = 0; K < int(Seats.size()); K++) if (Plays(K)) Places[size_t(K)].bOpen = true; // nobody can bet any more: the cards are turned over
		On = Board.size() < 5 ? Stage::Street : Stage::Show; Left = ForCard * (Can < 2 ? 2.5 : 1);
	}
	void Poker::Open()
	{
		Pack.Draw(Roll); /* one is burned */ for (size_t N = Board.empty() ? 3 : 1; N; N--) Board.push_back(Pack.Draw(Roll)); for (Place& P : Places) { P.Bet = 0; P.Level = -1; if (!P.bFolded && P.Did != Act::AllIn) P.Did = Act::None; } High = 0; Raise = Big(); Next(Button);
	}
	bool Poker::Fold(int S) { if (!Mine(S)) return false; Place& P = Places[size_t(S)]; P.bFolded = true; P.Did = Act::Fold; P.Slept = 0; Next(S); return true; }
	bool Poker::Call(int S) { if (!Mine(S)) return false; Place& P = Places[size_t(S)]; const Chips Sum = ToCall(S); Put(S, Sum); P.Level = High; P.Did = !Seats[size_t(S)].Stack ? Act::AllIn : Sum ? Act::Call : Act::Check; P.Slept = 0; Next(S); return true; }
	bool Poker::To(int S, Chips Sum)
	{
		if (!MayRaise(S) || Sum < MinTo(S) || Sum > MaxTo(S)) return false;
		Place& P = Places[size_t(S)]; Put(S, Sum - P.Bet); if (Sum - High >= Raise) Raise = Sum - High; High = Sum; P.Level = High; P.Did = Seats[size_t(S)].Stack ? Act::Raise : Act::AllIn; P.Slept = 0; Next(S); return true;
	}
	void Poker::Away(int S, bool bYes) { if (!Taken(S)) return; Places[size_t(S)].bAway = bYes; Places[size_t(S)].Slept = 0; if (On == Stage::Wait) Look(); }
	void Poker::Settle()
	{
		Turn = -1; int Top = 0; Chips Second = 0; for (int K = 1; K < int(Places.size()); K++) if (Places[size_t(K)].In > Places[size_t(Top)].In) Top = K; for (int K = 0; K < int(Places.size()); K++) if (K != Top) Second = std::max(Second, Places[size_t(K)].In);
		if (const Chips Back = Places[size_t(Top)].In - Second; Back > 0) { Places[size_t(Top)].In = Second; Pay(Top, Back); } // what nobody has matched goes back
		int Alive = 0; for (int K = 0; K < int(Places.size()); K++) Alive += Plays(K); if (Alive > 1) for (int K = 0; K < int(Places.size()); K++) if (Plays(K)) { Place& P = Places[size_t(K)]; P.bOpen = true; std::vector<Card> C = Board; C.insert(C.end(), P.Cards.begin(), P.Cards.end()); P.Hand = Worth(C); }
		const std::vector<Pot> List = Pots(); On = Stage::Pay; Left = ForPay;
		for (const Pot& P : List)
		{
			uint32_t Best = 0; for (const int K : P.For) Best = std::max(Best, Places[size_t(K)].Hand); std::vector<int> Win; for (int K = 1; K <= int(Places.size()); K++) { const int I = (Button + K) % int(Places.size()); if (std::find(P.For.begin(), P.For.end(), I) != P.For.end() && Places[size_t(I)].Hand == Best) Win.push_back(I); }
			const Chips Each = P.Sum / Chips(Win.size()); Chips Odd = P.Sum % Chips(Win.size()); for (const int K : Win) { const Chips Sum = Each + (Odd-- > 0); Places[size_t(K)].Won += Sum; Pay(K, Sum); } // single dollars that cannot be shared go to the first ones after the button
		}
		for (int K = 0; K < int(Seats.size()); K++) if (Seats[size_t(K)].bGoing) Free(K);
	}
	void Poker::Step(double Dt)
	{
		if (On == Stage::Wait) Look();
		if (Left < 0 || (Left -= Dt) > 0) return;
		Left = 0;
		switch (On)
		{
			case Stage::Wait: Begin(); break; case Stage::Street: Open(); break; case Stage::Show: Settle(); break;
			case Stage::Deal: { const auto Has = [this](int S) { return Places[size_t(S)].bIn; }; int N = 0, From = After(Button, Has); for (const Place& P : Places) N += P.bIn; if (N > 2) From = After(From, Has); /* the big blind */ for (size_t C = 0; C < 2; C++) for (int K = 1; K <= int(Places.size()); K++) if (Place& P = Places[size_t((Button + K) % int(Places.size()))]; P.bIn) P.Cards[C] = Pack.Draw(Roll); Next(From); break; }
			case Stage::Bets: { const int S = Turn; Place& P = Places[size_t(S)]; const int Was = P.Slept; if (ToCall(S) > 0) Fold(S); else Call(S); P.Slept = Was + 1; if (P.Slept > 1) P.bAway = true; break; } // nothing said twice in a row: they sit out until they are back
			case Stage::Pay: for (Place& P : Places) { const bool bAway = P.bAway; const int Slept = P.Slept; P = {}; P.bAway = bAway; P.Slept = Slept; } Board.clear(); High = 0; On = Stage::Wait; Left = -1; Between(); Look(); break;
		}
	}
	void Poker::Void(int S) { Place& P = Places[size_t(S)]; P.In = P.Bet = 0; P.bIn = false; for (const Place& Q : Places) if (Q.In) return; On = Stage::Wait; Turn = -1; Board.clear(); Left = -1; }
	// Gets up in the middle: the hand is folded, unless they are all in and have nothing left to decide. When their line is gone, what they had put in goes back to them.
	void Poker::Rise(int S, bool bLost)
	{
		Place& P = Places[size_t(S)]; if (On == Stage::Wait || On == Stage::Pay) return; const bool bPlays = Plays(S); if (bLost) { const Chips Back = P.In; P.In = P.Bet = 0; Pay(S, Back); } else if (!bPlays || P.Did == Act::AllIn) return;
		P.bFolded = true; P.Did = Act::Fold; int Alive = 0; for (int K = 0; K < int(Places.size()); K++) Alive += Plays(K); if (bPlays && Alive < 2) Settle(); else if (On == Stage::Bets && Turn == S) Next(S);
	}
}
