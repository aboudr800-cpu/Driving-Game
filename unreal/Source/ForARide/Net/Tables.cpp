#include "Net/Tables.h"
#include <algorithm>

namespace Ride::Casino
{
	const char* GameName(Game G) { return G == Game::Blackjack ? "Blackjack" : G == Game::Roulette ? "Roulette" : "Texas Hold'em"; }
	static std::unique_ptr<Table> MakeTable(Game G, const Limits& L, const Luck& Dice) { if (G == Game::Blackjack) return std::make_unique<Blackjack>(L, Dice); if (G == Game::Roulette) return std::make_unique<Roulette>(L, Dice); return std::make_unique<Poker>(L, Dice); }

	// The same words for writing and reading: small numbers take one byte.
	struct TableOut
	{
		static constexpr bool bReads = false; Packer& P; bool bGood = true; void Whole(uint64_t V) { while (V > 127) { P.Whole(V | 128, 1); V >>= 7; } P.Whole(V, 1); }
		template <class T> void N(const T& V) { const int64_t I = int64_t(V); Whole(uint64_t(I) << 1 ^ uint64_t(I >> 63)); } void Id(const uint64_t& V) { P.Whole(V, 8); } void Is(const Card& C, bool bSeen = true) { P.Whole(bSeen ? C.Is : 255, 1); } template <class T> void Size(const std::vector<T>& L, size_t) { N(L.size()); }
	};
	struct TableIn
	{
		static constexpr bool bReads = true; Reader& R; bool bGood = true; uint64_t Whole() { uint64_t V = 0; for (int S = 0; S < 64; S += 7) { const uint64_t B = R.Whole(1); V |= (B & 127) << S; if (B < 128) return V; } bGood = false; return 0; }
		template <class T> void N(T& V) { const uint64_t U = Whole(); V = T(int64_t(U >> 1) ^ -int64_t(U & 1)); } void Id(uint64_t& V) { V = R.Whole(8); } void Is(Card& C, bool = true) { C.Is = uint8_t(R.Whole(1)); } template <class T> void Size(std::vector<T>& L, size_t Most) { size_t S = 0; N(S); if (S > Most || !R.bGood) { bGood = false; S = 0; } L.resize(S); }
	};

	template <class A> void Tables::Say(A& P, Set& S, uint64_t For)
	{
		Table& T = *S.T; P.N(S.Fill); for (Limits* L : {&T.Is, &T.Asked}) { P.N(L->Least); P.N(L->Most); P.N(L->Big); } for (Chair& C : T.Seats) { P.Id(C.Who); if (C.Who) { P.N(C.Stack); P.N(C.bGoing); } else if (A::bReads) C = {}; }
		if (S.Kind == Game::Blackjack)
		{
			Blackjack& B = static_cast<Blackjack&>(T); P.N(B.On); P.N(B.Turn); P.N(B.Which); P.N(B.bHole); P.Size(B.Dealer, 22); for (size_t K = 0; K < B.Dealer.size(); K++) P.Is(B.Dealer[K], !(B.bHole && K == 1));
			for (size_t K = 0; K < B.Places.size(); K++) { Blackjack::Place& Q = B.Places[K]; if (!T.Seats[K].Who) { if (A::bReads) Q = {}; continue; } P.N(Q.Bet); P.N(Q.Last); P.N(Q.Sure); P.N(Q.bReady); P.N(Q.bAsked); P.Size(Q.Hands, 4); for (Hand& H : Q.Hands) { P.Size(H.Cards, 22); for (Card& C : H.Cards) P.Is(C); P.N(H.Bet); P.N(H.Got); P.N(H.bDone); P.N(H.bDouble); P.N(H.bSplit); P.N(H.Is); } }
			if (A::bReads && (B.Turn >= int(B.Places.size()) || (B.Turn >= 0 && (B.Which < 0 || B.Which >= int(B.Places[size_t(B.Turn)].Hands.size()))))) { B.Turn = -1; P.bGood = false; }
		}
		else if (S.Kind == Game::Roulette)
		{
			Roulette& W = static_cast<Roulette&>(T); P.N(W.On); P.N(W.Number); P.N(W.Spun); P.Size(W.Before, 12); for (uint8_t& N : W.Before) P.N(N); if (A::bReads && (W.Number < -1 || W.Number > 36)) { W.Number = 0; P.bGood = false; }
			for (size_t K = 0; K < W.Places.size(); K++) { Roulette::Place& Q = W.Places[K]; if (!T.Seats[K].Who) { if (A::bReads) Q = {}; continue; } P.N(Q.Won); P.N(Q.bReady); for (auto* L : {&Q.Bets, &Q.Last}) { P.Size(*L, MostSpots); for (Roulette::Stake& B : *L) { P.N(B.Spot); P.N(B.Sum); if (A::bReads && B.Spot >= Spots().size()) { B.Spot = 0; P.bGood = false; } } } }
		}
		else
		{
			Poker& H = static_cast<Poker&>(T); P.N(H.On); P.N(H.Button); P.N(H.Turn); P.N(H.High); P.N(H.Raise); P.Size(H.Board, 5); for (Card& C : H.Board) P.Is(C); if (A::bReads && H.Turn >= int(H.Places.size())) { H.Turn = -1; P.bGood = false; }
			for (size_t K = 0; K < H.Places.size(); K++) { Poker::Place& Q = H.Places[K]; if (!T.Seats[K].Who) { if (A::bReads) Q = {}; continue; } for (Card& C : Q.Cards) P.Is(C, Q.bOpen || T.Seats[K].Who == For); P.N(Q.Bet); P.N(Q.In); P.N(Q.Won); P.N(Q.bIn); P.N(Q.bFolded); P.N(Q.bOpen); P.N(Q.bAway); P.N(Q.Level); P.N(Q.Slept); P.N(Q.Did); if (Q.bOpen) P.N(Q.Hand); else if (A::bReads) Q.Hand = 0; }
		}
	}
	std::vector<uint8_t> Tables::Pack(const Set& S, uint64_t For) const { Packer P(Mail::Casino); TableOut O{P}; Say(O, const_cast<Set&>(S), For); return P.B; } // only reads S

	Tables::Tables(std::vector<Game> Which, Luck Dice, const std::vector<Chips>& Least) : Roll(std::move(Dice)) { for (const Game G : Which) { Set S; S.Kind = G; if (const size_t K = All.size(); K < Least.size() && Least[K] > 0) { S.House.Least = Least[K]; S.House.Big = std::max<Chips>(S.House.Big, Least[K] / 10 * 2); } S.T = MakeTable(G, S.House, Roll); All.push_back(std::move(S)); } }
	uint64_t Tables::Me() const { return Room ? Room->Me() : 1; }
	std::string Tables::NameOf(uint64_t Who) const { if (Bot(Who)) return BotName(Who - FirstBot); if (Who == Me()) return Room ? Room->Called() : "You"; const Friend* F = Room ? Room->Find(Who) : nullptr; return F ? F->Name : "Driver"; }
	int Tables::Where() const { for (size_t K = 0; K < All.size(); K++) if (All[K].T->Find(Me()) >= 0) return int(K); return -1; } int Tables::Seat() const { const int K = Where(); return K < 0 ? -1 : All[size_t(K)].T->Find(Me()); }
	Chips Tables::Entry(size_t K) const { const Limits& L = All[K].T->Is; return All[K].Kind == Game::Poker ? L.Big * 20 : L.Least; }
	Chips Tables::Mine() const { Chips Sum = 0; for (const Set& S : All) for (size_t K = 0; K < S.T->Seats.size(); K++) if (S.T->Seats[K].Who == Me()) Sum += S.T->Owed(int(K)); for (const auto& W : Waits) Sum += W.second; return Sum; }

	void Tables::Fresh() { for (Set& S : All) { S.T = MakeTable(S.Kind, S.House, Roll); S.Shown.reset(); S.Fill = 5; S.News++; S.Was.clear(); S.Thinks = -1; } Guests.clear(); Waits.clear(); bHeard = false; Asked = -9; }
	void Tables::Refund() { const Chips Sum = Mine(); Fresh(); if (Sum > 0 && Purse) Purse(double(Sum)); } // everybody by themselves, see above
	void Tables::Shut() { if (Room && bWasHost) { Packer P(Mail::Casino); P.Whole(uint64_t(Says::Closed), 1); Room->SayRace(P.B); } else if (Room && bHeard) Tell(Do::Gone); Refund(); }
	void Tables::Enter(Party* In)
	{
		if (Room == In) return;
		Shut(); if (Room) { Room->OnCasino = nullptr; Room->OnShut = nullptr; } Room = In; bWasHost = Hosts(); Boss = Room ? Room->HostId() : 0; if (!Room) return;
		Room->OnCasino = [this](Friend& F, std::span<const uint8_t> What) { Heard(F, What); }; Room->OnShut = [this] { Enter(nullptr); };
	}

	// What the player does. The host's own wishes are heard at once, those of the others travel.
	void Tables::Tell(Do What, int A, Chips Sum, const Limits& L)
	{
		Wish W; W.What = What; W.A = A; W.Sum = Sum; W.L = L; const int K = Where(); W.K = uint8_t(std::max(0, K)); if (K < 0 && What != Do::Gone && What != Do::Hello) return; W.Nr = ++Nr; if (Hosts()) { Obey(Me(), W); return; }
		Packer P(Mail::Casino); P.Whole(uint64_t(Says::Ask), 1); TableOut O{P}; O.N(W.What); O.N(W.Nr); O.N(W.K); O.N(W.A); O.N(W.Sum); O.N(W.L.Least); O.N(W.L.Most); O.N(W.L.Big); Room->SayRace(P.B, Boss);
	}
	bool Tables::Sit(size_t K, int Chair, Chips Buys)
	{
		if (K >= All.size() || !Ready() || Where() >= 0 || !Waits.empty() || Buys < Entry(K) || !Cash || !Purse || Cash() < double(Buys)) return false;
		Wish W; W.What = Do::Sit; W.K = uint8_t(K); W.A = Chair; W.Sum = Buys; W.Nr = ++Nr;
		if (Hosts()) { if (!Obey(Me(), W)) return false; Purse(-double(Buys)); return true; } if (Chair < 0 || Chair >= int(All[K].T->Seats.size()) || All[K].T->Seats[size_t(Chair)].Who) return false; Purse(-double(Buys)); Waits[W.Nr] = Buys;
		Packer P(Mail::Casino); P.Whole(uint64_t(Says::Ask), 1); TableOut O{P}; O.N(W.What); O.N(W.Nr); O.N(W.K); O.N(W.A); O.N(W.Sum); O.N(W.L.Least); O.N(W.L.Most); O.N(W.L.Big); Room->SayRace(P.B, Boss); return true;
	}
	bool Tables::Buy(Chips Sum)
	{
		const int K = Where(); if (K < 0 || Sum < 1 || !Waits.empty() || !Cash || !Purse || Cash() < double(Sum)) return false; if (Hosts()) { Wish W; W.What = Do::More; W.K = uint8_t(K); W.Sum = Sum; W.Nr = ++Nr; if (!Obey(Me(), W)) return false; Purse(-double(Sum)); return true; }
		Purse(-double(Sum)); Waits[Nr + 1] = Sum; Tell(Do::More, 0, Sum); return true;
	}
	void Tables::Rise() { Tell(Do::Rise); } void Tables::Stakes(const Limits& L, int Fill) { Tell(Do::Stakes, Fill, 0, L); }

	// What the host makes of it. False for a wish that costs money: it is not wanted.
	bool Tables::Obey(uint64_t Who, const Wish& W)
	{
		if (W.K >= All.size()) return false;
		Set& S = All[W.K]; Table& T = *S.T; if (W.What == Do::Sit) { for (const Set& O : All) for (const Chair& C : O.T->Seats) if (C.Who == Who) return false; return W.Sum >= Entry(W.K) && T.Sit(W.A, Who, W.Sum); }
		const int I = T.Find(Who); if (I < 0) return false; Blackjack* B = S.Kind == Game::Blackjack ? static_cast<Blackjack*>(&T) : nullptr; Roulette* R = S.Kind == Game::Roulette ? static_cast<Roulette*>(&T) : nullptr; Poker* P = S.Kind == Game::Poker ? static_cast<Poker*>(&T) : nullptr;
		switch (W.What)
		{
			case Do::More: return T.More(I, W.Sum); case Do::Rise: T.Leave(I); return true; case Do::Stakes: { S.Fill = std::clamp(W.A, 0, 5); Limits L = W.L; if (S.House.Least > Limits{}.Least) { L.Least = std::max(L.Least, S.House.Least); if (L.Most && L.Most < L.Least) L.Most = L.Least; } return T.Ask(I, L); } // where one plays high the dealer goes no lower
			case Do::Bet: if (B) return B->Bet(I, W.Sum); if (R) { const auto& L = R->Places[size_t(I)].Bets; if (L.size() >= MostSpots && std::none_of(L.begin(), L.end(), [&W](const auto& O) { return O.Spot == W.A; })) return false; return R->Bet(I, W.A, W.Sum); } return false;
			case Do::Take: return R && R->Take(I, W.A); case Do::Clear: return B ? B->Bet(I, 0) : R && R->Clear(I); case Do::Again: return B ? B->Bet(I, B->Places[size_t(I)].Last) : R && R->Again(I); case Do::Go: return B ? B->Ready(I) : R && R->Ready(I);
			case Do::Insure: return B && B->Insure(I, W.A != 0); case Do::Move: return B && W.A >= 0 && W.A < 4 && B->Do(I, Move(W.A));
			case Do::Fold: return P && P->Fold(I); case Do::Call: return P && P->Call(I); case Do::To: return P && P->To(I, W.Sum); case Do::Away: if (P) P->Away(I, W.A != 0); return P != nullptr; default: return false;
		}
	}
	void Tables::Lose(uint64_t Who) { for (Set& S : All) for (size_t K = 0; K < S.T->Seats.size(); K++) if (S.T->Seats[K].Who == Who) { S.T->Leave(int(K), true); std::erase_if(S.T->Paid, [Who](const Payout& P) { return P.Who == Who; }); } Guests.erase(Who); }
	void Tables::Pays() { for (Set& S : All) { for (const Payout& P : S.T->Paid) if (P.Who == Me()) { if (Purse) Purse(double(P.Sum)); } else if (const auto G = Guests.find(P.Who); G != Guests.end()) G->second.Back += P.Sum; S.T->Paid.clear(); } }

	void Tables::Heard(Friend& F, std::span<const uint8_t> What)
	{
		Reader R(What); TableIn I{R}; const Says Kind = Says(R.Whole(1)); if (!R.bGood) return;
		if (Kind == Says::Ask)
		{
			Wish W; I.N(W.What); I.N(W.Nr); I.N(W.K); I.N(W.A); I.N(W.Sum); I.N(W.L.Least); I.N(W.L.Most); I.N(W.L.Big); if (!Hosts() || !bWasHost || !R.Done() || !I.bGood) return; if (W.What == Do::Gone) { Lose(F.Id); return; }
			if (W.What == Do::Hello) { Lose(F.Id); Guests[F.Id].Done = W.Nr; return; } const auto G = Guests.find(F.Id); if (G == Guests.end()) return; const bool bGood = Obey(F.Id, W); G->second.Done = W.Nr; if (!bGood && (W.What == Do::Sit || W.What == Do::More)) G->second.Back += std::max<Chips>(0, W.Sum); return;
		}
		if (Hosts() || F.Id != Boss || Room->HostId() != Boss) return;
		if (Kind == Says::Closed) { Refund(); return; } if (Kind != Says::Table || Asked < 0) return;
		size_t K = 0; uint32_t Done = 0; Chips Back = 0; double Left = 0; I.N(K); I.N(Done); I.N(Back); Left = R.Num(.01, 3); if (!R.bGood || !I.bGood || K >= All.size() || Back < 0) return; Set& S = All[K];
		Set New; New.Kind = S.Kind; New.T = MakeTable(S.Kind, {}, Roll); Say(I, New, 0); if (!R.Done() || !I.bGood) return; New.T->Left = Left; S.T = std::move(New.T); S.Fill = New.Fill; S.News++; if (K + 1 == All.size()) bHeard = true;
		std::erase_if(Waits, [Done](const auto& O) { return O.first <= Done; }); if (Back > 0 && Purse) Purse(double(Back));
	}
	void Tables::Send()
	{
		for (auto& [Who, G] : Guests) { G.Was.resize(All.size()); for (size_t K = 0; K < All.size(); K++) { std::vector<uint8_t> Now = Pack(All[K], Who); if (Now == G.Was[K] && !(K == 0 && (G.Back > 0 || !G.bTold))) continue; Packer P(Mail::Casino); P.Whole(uint64_t(Says::Table), 1); TableOut O{P}; O.N(K); O.N(G.Done); O.N(G.Back); P.Num(All[K].T->Left, .01, 3); G.Back = 0; G.bTold = true; P.B.insert(P.B.end(), Now.begin() + 1, Now.end()); Room->SayRace(P.B, Who); G.Was[K] = std::move(Now); } }
	}

	// People who are not there. They come as soon as somebody sits at the poker table, take a second or three over a decision, and make room for friends.
	void Tables::Robots(Set& S, double Dt)
	{
		if (S.Kind != Game::Poker) return;
		Poker& P = static_cast<Poker&>(*S.T); int People = 0, Their = 0; for (const Chair& C : P.Seats) if (C.Who) (Bot(C.Who) ? Their : People)++; const int Want = People ? std::clamp(S.Fill - People, 0, 5) : 0;
		if (P.On == Poker::Stage::Wait || P.On == Poker::Stage::Pay) for (size_t K = 0; K < P.Seats.size(); K++) if (Bot(P.Seats[K].Who) && (Their > Want || P.Seats[K].Stack < P.Big())) { P.Leave(int(K)); Their--; } 
		if (Their < Want && P.On != Poker::Stage::Pay) for (size_t K = 0; K < P.Seats.size(); K++) if (!P.Seats[K].Who) { uint64_t Who; do Who = FirstBot + NextBot++ % 12; while (P.Find(Who) >= 0); P.Sit(int(K), Who, P.Big() * Chips(60 + Below(Roll, 60))); break; }
		if (P.Turn < 0 || !Bot(P.Seats[size_t(P.Turn)].Who) || P.On != Poker::Stage::Bets) { S.Seat = -1; return; } if (S.Seat != P.Turn) { S.Seat = P.Turn; S.Thinks = 1 + double(Below(Roll, 220)) / 100; } if ((S.Thinks -= Dt) <= 0) { S.Seat = -1; Think(P, P.Turn, Roll); }
	}
	void Tables::Tick(double Dt)
	{
		Clock += Dt; if (Room && (Room->Host() != bWasHost || Room->HostId() != Boss)) { if (bWasHost) Shut(); else Refund(); bWasHost = Room->Host(); Boss = Room->HostId(); } // somebody else runs the tables now, with new ones
		if (!Hosts()) { for (Set& S : All) if (S.T->Left > 0) S.T->Left = std::max(0., S.T->Left - Dt); if (!bHeard && Boss && Clock - Asked > 2) { Asked = Clock; Tell(Do::Hello); } return; }
		std::vector<uint64_t> Gone; for (const auto& G : Guests) if (!Room || !Room->Find(G.first)) Gone.push_back(G.first); for (const uint64_t Who : Gone) Lose(Who);
		for (Set& S : All) { S.T->Step(Dt); Robots(S, Dt); } Pays(); for (Set& S : All) { std::vector<uint8_t> Now = Pack(S, Me()); if (Now != S.Was || !S.Shown) { S.Was = std::move(Now); S.News++; Set New; New.Kind = S.Kind; New.T = MakeTable(S.Kind, {}, Roll); Reader R(S.Was); TableIn I{R}; Say(I, New, 0); S.Shown = std::move(New.T); } S.Shown->Left = S.T->Left; } if (Room) Send();
	}
}
