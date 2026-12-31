//   g++ -std=c++20 -O2 -Iunreal/Source/ForARide unreal/Tests/Casino.cpp unreal/Source/ForARide/Casino/*.cpp -o casino && ./casino [millions of hands]
// The casino's rules: what hands are worth, what every bet pays and what the house keeps in the long run, split and double, side pots, people who get up in the middle, and that no dollar appears or disappears.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include "../Source/ForARide/Casino/Blackjack.h"
#include "../Source/ForARide/Casino/Craps.h"
#include "../Source/ForARide/Casino/Poker.h"
#include "../Source/ForARide/Casino/Roulette.h"
using namespace Ride::Casino;

static int Checks = 0, Wrong = 0; static void Must(bool bGood, const char* What, double Is = 0) { Checks++; if (!bGood) { Wrong++; if (Wrong < 40) std::printf("  WRONG %s: %g\n", What, Is); } }
static Luck Dice(uint64_t Seed) { return [S = Seed]() mutable { S += 0x9E3779B97F4A7C15ull; uint64_t Z = S; Z = (Z ^ (Z >> 30)) * 0xBF58476D1CE4E5B9ull; Z = (Z ^ (Z >> 27)) * 0x94D049BB133111EBull; return uint32_t((Z ^ (Z >> 31)) >> 32); }; }
static std::vector<Card> Deal(const std::string& T) { std::vector<Card> C; for (size_t A = 0; A < T.size();) { const size_t B = std::min(T.find(' ', A), T.size()); C.push_back(Card::Of(T.substr(A, B - A).c_str())); A = B + 1; } for (const Card& K : C) Must(K.Known(), "a card in this test"); return C; }
static Chips PaidTo(const Table& T, uint64_t Who) { Chips Sum = 0; for (const Payout& P : T.Paid) if (P.Who == Who) Sum += P.Sum; return Sum; }

using BJ = Blackjack::Stage; using PS = Poker::Stage;
static void Run(Blackjack& T, BJ To) { for (int K = 0; K < 99 && T.On != To && T.Left >= 0; K++) T.Step(99); } static void Turns(Blackjack& T) { for (int K = 0; K < 99 && T.On != BJ::Play && T.On != BJ::Insure && T.On != BJ::Pay; K++) T.Step(99); }
static Move Basic(const Blackjack& T, int S) // the usual table for six packs
{
	const Hand& H = T.Places[size_t(S)].Hands[size_t(T.Which)]; const Total C = Count(H.Cards); const int D = T.Dealer[0].Points(), P = C.Points; const auto In = [&](int A, int B) { return D >= A && D <= B; }; const bool bTwo = T.Can(S, Move::Double);
	if (T.Can(S, Move::Split)) { const int V = H.Cards[0].Points(); if (V == 11 || V == 8 || (V == 9 && D != 7 && D < 10) || (V == 7 && In(2, 7)) || (V == 6 && In(2, 6)) || (V == 4 && In(5, 6)) || ((V == 2 || V == 3) && In(2, 7))) return Move::Split; }
	if (C.bSoft) { if (bTwo && ((P == 18 && In(3, 6)) || (P == 17 && In(3, 6)) || ((P == 15 || P == 16) && In(4, 6)) || ((P == 13 || P == 14) && In(5, 6)))) return Move::Double; return P > 18 || (P == 18 && D < 9) ? Move::Stand : Move::Hit; }
	if (bTwo && ((P == 11 && D < 11) || (P == 10 && D < 10) || (P == 9 && In(3, 6)))) return Move::Double;
	return P > 16 || (P > 12 && D < 7) || (P == 12 && In(4, 6)) ? Move::Stand : Move::Hit;
}

static void TestBlackjack(double Millions)
{
	const auto New = [](const char* Next, Chips Bet = 100) { Blackjack T({}, Dice(5), 2); T.Sit(0, 7, 1000); T.Bet(0, Bet); T.Pack.Shuffle(T.Roll); T.Pack.Top(Deal(Next)); T.Ready(0); Turns(T); return T; }; // cards: player, dealer, player, dealer's hole, the rest
	const auto End = [](Blackjack& T, Chips Has, const char* What) { Run(T, BJ::Pay); Must(T.Seats[0].Stack == Has, What, double(T.Seats[0].Stack)); Must(T.Even(), "every dollar is there"); };
	Must(Count(Deal("Ah Ad 9s")).Points == 21 && Count(Deal("Ah Kd 5s")).Points == 16 && Count(Deal("Ah 6d")).bSoft, "counting");
	{ auto T = New("Ah 9s Kd 9d"); End(T, 1150, "a blackjack pays 3 to 2"); } { auto T = New("Ah 9s Kd 9d", 25); End(T, 1038, "half a dollar is the player's"); }
	{ auto T = New("10h Ks 9d As"); Must(T.On == BJ::Pay && !T.bHole, "the dealer looks first"); End(T, 900, "a dealer's blackjack"); } { auto T = New("Ah Ks Kd As"); End(T, 1000, "both have one"); }
	{ auto T = New("10h As 9d Kd"); Must(T.On == BJ::Insure, "insurance"); Must(T.Insure(0, true) && T.Seats[0].Stack == 850 && !T.Insure(0, true), "costs half"); End(T, 1000, "insured"); } { auto T = New("10h As 10d 8d"); T.Insure(0, true); Run(T, BJ::Play); T.Do(0, Move::Stand); End(T, 1050, "insured for nothing"); }
	{ auto T = New("5h 6s 6d 10d 10s 10c"); Must(T.Can(0, Move::Double) && !T.Can(0, Move::Split) && !T.Can(1, Move::Hit), "who may do what"); T.Do(0, Move::Double); End(T, 1200, "doubled"); }
	{ auto T = New("8h 6s 8d 10d 3c 10h 9c 10s"); Must(T.Do(0, Move::Split) && T.Seats[0].Stack == 800, "split"); Must(T.Do(0, Move::Double), "double after it"); Must(T.Which == 1 && T.Places[0].Hands[1].Cards.size() == 2, "the second hand"); T.Do(0, Move::Stand); End(T, 1300, "both win"); }
	{ auto T = New("Ah 6s Ad 10d Kc 5h 5c"); T.Do(0, Move::Split); Must(T.On == BJ::Dealer, "aces get one card each"); Run(T, BJ::Pay); Must(T.Places[0].Hands[0].Is == Fate::Push && T.Places[0].Hands[1].Is == Fate::Lost, "21 after a split is no blackjack"); End(T, 900, "aces"); }
	{ auto T = New("8h 6s 8d 10d 8c 8s 8h 10s 10s 10s 10s"); int N = 0; while (T.Do(0, Move::Split)) N++; Must(N == 3 && T.Places[0].Hands.size() == 4, "four hands at most", N); Must(T.Even(), "money"); }
	{ auto T = New("10h 6s 5d Ad 10s"); T.Do(0, Move::Hit); Must(T.On == BJ::Dealer, "bust"); T.Step(99); T.Step(99); Must(T.On == BJ::Pay && T.Dealer.size() == 2, "against nobody the dealer draws nothing"); End(T, 900, "bust"); }
	{ auto T = New("10h 6s 9d Ad"); T.Do(0, Move::Stand); T.Step(99); T.Step(99); Must(T.Dealer.size() == 2 && Count(T.Dealer).Points == 17, "stands on a soft 17"); End(T, 1100, "19 beats 17"); }
	{ auto T = New("10h 6s 9d 10d 10s"); T.Leave(0); Must(PaidTo(T, 7) == 900 && T.Even(), "got up in the middle"); Run(T, BJ::Pay); Must(PaidTo(T, 7) == 1100 && !T.Seats[0].Who && T.Even(), "and still won", double(PaidTo(T, 7))); }
	{ auto T = New("10h 6s 9d 10d 10s"); T.Leave(0, true); Must(PaidTo(T, 7) == 1000 && T.Even() && T.On == BJ::Bets, "the line is gone"); } { auto T = New("5h 6s 6d 10d 9s"); T.Do(0, Move::Double); T.Close(); Must(PaidTo(T, 7) == 1000 && T.House() == 0 && T.Even(), "the host closes"); }
	// What is played for.
	{ Blackjack T({}, Dice(1), 2); Must(!T.Sit(0, 1, 5) && T.Sit(0, 1, 900000) && !T.Sit(1, 1, 500), "sitting down"); Must(!T.Bet(0, 24) && !T.Bet(0, 900001) && T.Bet(0, 900000) && T.Bet(0, 0), "no limit but one's own chips"); T.Bet(0, 700000); Limits L; L.Most = 500; Must(T.Ask(0, L) && T.Is.Most == 0, "not in the middle"); T.Ready(0); Run(T, BJ::Pay); T.Step(99); Must(T.Is.Most == 500 && !T.Bet(0, 501) && T.Bet(0, 500), "the dealer sets a limit"); T.Bet(0, 0); Must(T.Ask(0, {}) && T.Is.Most == 0 && !T.Ask(0, {0, 0, 50}) && !T.Ask(1, {}), "and takes it away"); }

	const int64_t N = int64_t(Millions * 1e6); Blackjack T({}, Dice(77), 1); T.Sit(0, 1, 1LL << 40); double Bets = 0, Sq = 0; int Naturals = 0; for (int64_t K = 0; K < N; K++)
	{
		const Chips Had = T.Seats[0].Stack; T.Bet(0, 100); T.Ready(0); while (T.On != BJ::Pay) if (T.On == BJ::Play) T.Do(0, Basic(T, 0)); else T.Step(99); const double D = double(T.Seats[0].Stack - Had) / 100; Bets += D; Sq += D * D; Naturals += T.Places[0].Hands[0].Natural(); T.Step(99);
	}
	const double Edge = -Bets / double(N) * 100, Sure = std::sqrt(Sq) / double(N) * 100; std::printf("blackjack played well: the house keeps %.2f%% (+- %.2f), a blackjack every %.1f hands\n", Edge, Sure, double(N) / Naturals); Must(std::abs(Edge - .41) < .1 + 3 * Sure, "the usual edge for these rules", Edge); Must(std::abs(double(N) / Naturals - 21.05) < .5, "blackjacks"); Must(T.Even(), "every dollar is there");
}

static void TestRoulette()
{
	std::map<Kind, int> Many; Must(Spots().size() == 157, "spots", double(Spots().size())); for (size_t K = 0; K < Spots().size(); K++) { const Spot& S = Spots()[K]; Many[S.Is]++; int Sum = 0; for (int N = 0; N < 37; N++) Sum += S.Has(N) ? S.Pays() : -1; Must(Sum == -1, "every bet loses one in 37", Sum); Must(SpotAt(S.X, S.Y) == int(K), S.Name().c_str(), SpotAt(S.X, S.Y)); }
	Must(Many[Kind::Straight] == 37 && Many[Kind::Split] == 60 && Many[Kind::Street] == 14 && Many[Kind::Corner] == 23 && Many[Kind::Line] == 11, "kinds"); Must(Red(1) && Red(32) && Red(36) && Red(18) && !Red(0) && !Red(2) && !Red(10) && !Red(29) && !Red(35), "colours"); int Reds = 0; for (int N = 0; N < 37; N++) Reds += Red(N); Must(Reds == 18, "18 reds", Reds);
	Roulette T({}, Dice(3), 3); T.Sit(0, 1, 100000); T.Sit(1, 2, 100000); const int Seven = SpotAt(2, 0), R = SpotAt(4.5, -2.1); Must(Spots()[size_t(Seven)].Name() == "7" && Spots()[size_t(R)].Is == Kind::Red, "names");
	Must(T.Bet(0, Seven, 100) && !T.Bet(0, Seven, 100000) && !T.Bet(0, R, 5) && T.Bet(1, R, 500), "bets"); T.Ready(0); T.Step(99); Must(T.On == Roulette::Stage::Spin || T.Left > 0, "waits for the others"); T.Step(99); Must(T.On != Roulette::Stage::Bets && !T.Bet(0, Seven, 100) && !T.Clear(1), "no more bets"); T.Leave(1); T.Step(99);
	Must(T.Even() && !T.Seats[1].Who && PaidTo(T, 2) == 99500 + (Red(T.Number) ? 1000 : 0), "got up while the ball rolled", double(PaidTo(T, 2))); Must(T.Seats[0].Stack == 99900 + (T.Number == 7 ? 3600 : 0), "paid"); T.Step(99); Must(T.Again(0) && T.Live(0) == 100 && T.Clear(0) && T.Live(0) == 0, "the same again"); T.Bet(0, R, 300); T.Close(); Must(T.Even() && !T.Seats[0].Who, "closed");
	Roulette U({}, Dice(8), 1); U.Sit(0, 1, 1LL << 40); std::array<int, 37> Hits{}; const int N = 370000; for (int K = 0; K < N; K++) { U.Bet(0, R, 100); U.Ready(0); U.Step(99); Hits[size_t(U.Number)]++; U.Step(99); U.Step(99); } double Chi = 0; for (const int H : Hits) Chi += std::pow(H - N / 37., 2) / (N / 37.);
	std::printf("roulette: the house keeps %.2f%% of red, evenness %.0f of 36\n", double(U.House()) / N, Chi); Must(Chi < 75, "a fair wheel", Chi); Must(std::abs(double(U.House()) / N - 2.70) < .6, "one in 37"); Must(U.Even(), "every dollar is there");
}

static void TestPoker()
{
	{ std::array<int, 9> Of{}; std::vector<Card> C(5); int Royal = 0; for (uint8_t A = 0; A < 52; A++) for (uint8_t B = 0; B < A; B++) for (uint8_t D = 0; D < B; D++) for (uint8_t E = 0; E < D; E++) for (uint8_t F = 0; F < E; F++) { C[0].Is = A; C[1].Is = B; C[2].Is = D; C[3].Is = E; C[4].Is = F; const uint32_t W = Worth(C); Of[size_t(RankOf(W))]++; Royal += WorthName(W) == "Royal flush"; }
		const std::array<int, 9> Real{1302540, 1098240, 123552, 54912, 10200, 5108, 3744, 624, 40}; Must(Of == Real && Royal == 4, "all 2,598,960 hands"); }
	{ const Luck L = Dice(4); int Bad = 0; Shoe S(1); for (int K = 0; K < 20000; K++) { S.Shuffle(L); std::vector<Card> C; for (int I = 0; I < 7; I++) C.push_back(S.Draw(L)); uint32_t Best = 0; for (size_t A = 0; A < 7; A++) for (size_t B = 0; B < A; B++) { std::vector<Card> F; for (size_t I = 0; I < 7; I++) if (I != A && I != B) F.push_back(C[I]); Best = std::max(Best, Worth(F)); } Bad += Best != Worth(C); } Must(!Bad, "seven cards are the best five of them", Bad); }
	Must(WorthName(Worth(Deal("Kh Kd Ks 4h 4d 2c 9h"))) == "Full house, kings over fours" && WorthName(Worth(Deal("Ah 2d 3s 4h 5d Kc Kh"))) == "Straight, five high" && WorthName(Worth(Deal("6h 6d 9s")) ) == "Pair of sixes", "names"); Must(Worth(Deal("Ah Kd 9s 9h 4d")) > Worth(Deal("Ah Qd 9c 9d 4s")), "the kicker"); Must(Worth(Deal("Ah Kd 9s 9h 4d")) == Worth(Deal("As Kc 9c 9d 4h")), "a tie");

	const Limits L{100, 0, 100}; const auto New = [&](std::vector<Chips> Has) { Poker T(L, Dice(6), int(Has.size())); for (size_t K = 0; K < Has.size(); K++) T.Sit(int(K), K + 1, Has[K]); T.Step(.1); T.Step(99); return T; }; // the button is at 0; the cards lie ready for the test to change
	const auto Give = [](Poker& T, const std::vector<const char*>& C, const char* Board) { for (size_t K = 0; K < C.size(); K++) { const auto D = Deal(C[K]); T.Places[K].Cards = {D[0], D[1]}; } auto B = Deal(Board); B.insert(B.begin() + 4, Card{0}); B.insert(B.begin() + 3, Card{0}); B.insert(B.begin(), Card{0}); T.Pack.Top(B); }; const auto Finish = [](Poker& T) { for (int K = 0; K < 99 && T.On != PS::Pay; K++) { if (T.Turn >= 0) T.Call(T.Turn); else T.Step(99); Must(T.Even(), "every dollar is there"); } };
	{ auto T = New({1000, 1000, 1000, 1000}); T.Step(99); Must(T.On == PS::Bets && T.Turn == 3 && T.Places[1].Bet == 50 && T.Places[2].Bet == 100 && T.All() == 150, "blinds"); Must(T.MinTo(3) == 200 && !T.To(3, 150) && !T.To(3, 1001) && !T.Call(0), "a raise is a big blind at least"); T.To(3, 350); Must(T.MinTo(0) == 600, "and as much as the last one", double(T.MinTo(0))); T.Fold(0); T.Fold(1); Must(T.On == PS::Bets, "still two"); T.Fold(2); Must(T.On == PS::Pay && T.Seats[3].Stack == 1150 && !T.Places[3].bOpen && T.Even(), "everybody folds", double(T.Seats[3].Stack)); T.Step(99); T.Step(99); Must(T.Button == 1, "the button goes on"); }
	{ auto T = New({1000, 1000}); T.Step(99); Must(T.Turn == 0 && T.Places[0].Bet == 50, "two: the button is the small blind"); T.Call(0); Must(T.On == PS::Bets && T.Turn == 1 && T.MayRaise(1), "the big blind may still raise"); T.Call(1); T.Step(99); Must(T.Board.size() == 3 && T.Turn == 1, "and speaks first after that"); }
	{ auto T = New({100, 300, 1000, 1000}); T.Step(99); Give(T, {"Ah Ad", "Kh Kd", "Qh Qd", "2c 7d"}, "3s 5c 9h Jd 8s"); T.To(3, 1000); T.Call(0); T.Call(1); T.Call(2); Must(T.Places[0].bOpen, "all in: cards on the table"); const auto P = T.Pots(); Must(P.size() == 3 && P[0].Sum == 400 && P[1].Sum == 600 && P[2].Sum == 1400 && P[0].For.size() == 4 && P[2].For.size() == 2, "side pots"); Finish(T); Must(T.Seats[0].Stack == 400 && T.Seats[1].Stack == 600 && T.Seats[2].Stack == 1400 && T.Seats[3].Stack == 0, "each wins what they could match"); }
	{ auto T = New({500, 1000, 1000}); T.Step(99); Give(T, {"Ah Ad", "Kh Kd", "Qh Qd"}, "3s 5c 9h Jd 8s"); T.Call(0); T.Call(1); T.To(2, 1000); T.Call(0); T.Fold(1); Finish(T); Must(T.Seats[2].Stack == 500 && T.Seats[0].Stack == 1100, "what nobody matched goes back", double(T.Seats[2].Stack)); }
	{ auto T = New({1000, 1000, 1000}); T.Step(99); Give(T, {"Ah 2d", "Ad 2c", "Kc Qc"}, "3s 5h 9h Jd 8s"); T.To(0, 301); T.Call(1); T.Call(2); Finish(T); Must(T.Places[0].Won + T.Places[1].Won == 903 && T.Places[1].Won == 452, "the odd dollar goes to the first after the button", double(T.Places[1].Won)); }
	{ auto T = New({1000, 1000, 450}); T.Step(99); T.To(0, 300); T.Call(1); Must(T.To(2, 450) && T.Turn == 0 && !T.MayRaise(0) && T.Call(0) && !T.MayRaise(1), "a short all in does not open the betting again"); }
	{ auto T = New({1000, 1000, 1000}); T.Step(99); T.To(0, 300); T.Leave(0); Must(PaidTo(T, 1) == 700 && T.All() == 450 && T.Even() && T.Turn == 1, "got up: the stack is theirs, the bet is not"); T.Leave(1); Must(T.On == PS::Pay && T.Seats[2].Stack == 1150 && PaidTo(T, 1) == 900 && T.Even(), "the last one wins, what nobody matched goes back", double(T.Seats[2].Stack)); T.Step(99); Must(T.On == PS::Wait && T.Left < 0 && T.Find(1) < 0, "alone"); }
	{ auto T = New({1000, 1000, 1000}); T.Step(99); T.To(0, 1000); T.Call(1); T.Fold(2); Give(T, {"Ah Ad", "Kh Kd"}, "3s 5c 9h Jd 8s"); T.Leave(0); Finish(T); Must(PaidTo(T, 1) == 2100 && T.Even(), "all in and got up still wins", double(PaidTo(T, 1))); }
	{ auto T = New({1000, 1000, 1000}); T.Step(99); T.To(0, 300); T.Call(1); T.Leave(0, true); Must(PaidTo(T, 1) == 1000 && T.All() == 400 && T.Even() && T.On == PS::Bets, "the line is gone: the bet goes back too", double(PaidTo(T, 1))); T.Leave(1); Must(T.On == PS::Pay && T.Even(), "over"); }
	{ auto T = New({1000, 1000, 1000}); T.Step(99); T.To(0, 300); T.Leave(0); T.Close(); Must(PaidTo(T, 1) == 1000 && PaidTo(T, 2) == 1000 && PaidTo(T, 3) == 1000 && T.Even(), "the host closes: everything goes back"); }
	{ auto T = New({1000, 1000}); T.Step(99); Must(T.Turn == 0 && !T.More(0, 500), "no new chips in a hand"); T.Step(99); Must(T.On == PS::Pay && T.Places[0].Slept == 1, "asleep"); Must(T.More(0, 500), "but after it"); for (int K = 0; K < 30; K++) T.Step(99); Must(T.On == PS::Wait && T.Left < 0 && (T.Places[0].bAway || T.Places[1].bAway), "asleep twice: sits out"); }
}

// Everybody does anything at any time, for a long while.
template <class T_> static void Wild(T_ T, uint64_t Seed, const char* Name, const std::function<void(T_&, int, const Luck&)>& Do)
{
	const Luck L = Dice(Seed); Chips Pockets = 0, Gave = 0; int Hands = 0, Lost = 0; uint64_t Who = 1; double Was = -1; for (int K = 0; K < 200000; K++)
	{
		const int S = int(Below(L, uint32_t(T.Seats.size()))); const uint32_t W = Below(L, 400); if (W < 12) { const Chips B = Chips(100 + Below(L, 5000)); if (T.Sit(S, Who, B)) { Gave += B; Who++; } } else if (W < 14) { const Chips B = 1 + Below(L, 900); if (T.More(S, B)) Gave += B; } else if (W < 17) { Lost += W == 16; T.Leave(S, W == 16); } else if (W == 17 && Below(L, 60) == 0) { T.Close(); } else if (W == 18) T.Ask(S, {Leasts[Below(L, 2)], Mosts[Below(L, 4)], Blinds[Below(L, 3)]}); else if (W < 180) T.Step(Below(L, 12)); else Do(T, S, L);
		Hands += T.Left > Was; Was = T.Left; if (!T.Even()) { Must(false, Name, K); return; } for (const Payout& P : T.Paid) Pockets += P.Sum; T.Paid.clear();
	}
	T.Close(); for (const Payout& P : T.Paid) Pockets += P.Sum; Must(Pockets + T.House() == Gave, Name, double(Pockets + T.House() - Gave)); std::printf("%s: %llu people, %d lines lost, $%lld bought, the house has $%lld\n", Name, static_cast<unsigned long long>(Who), Lost, static_cast<long long>(Gave), static_cast<long long>(T.House()));
}

int main(int N, char** V)
{
	TestBlackjack(N > 1 ? std::atof(V[1]) : 2); TestRoulette(); TestPoker();
	Wild<Blackjack>(Blackjack({}, Dice(21), 5), 31, "blackjack, wild", [](Blackjack& T, int S, const Luck& L) { switch (Below(L, 5)) { case 0: T.Bet(S, Chips(Below(L, 600))); break; case 1: T.Ready(S); break; case 2: T.Insure(S, Below(L, 2)); break; default: T.Do(T.Turn, Move(Below(L, 4))); } });
	Wild<Roulette>(Roulette({}, Dice(22), 5), 32, "roulette, wild", [](Roulette& T, int S, const Luck& L) { switch (Below(L, 6)) { case 0: T.Clear(S); break; case 1: T.Again(S); break; case 2: T.Ready(S); break; default: T.Bet(S, int(Below(L, 160)), Chips(Below(L, 300))); } });
	Wild<Poker>(Poker({100, 0, 50}, Dice(23), 6), 33, "poker, wild", [](Poker& T, int S, const Luck& L) { const int M = T.Turn; switch (Below(L, 8)) { case 0: T.Fold(M); break; case 1: case 2: if (M >= 0) T.To(M, T.MinTo(M) + Below(L, 300)); break; case 3: if (M >= 0 && !Below(L, 4)) T.To(M, T.MaxTo(M)); break; case 4: T.Away(S, !Below(L, 5)); break; default: T.Call(M); } });
	{ // Craps: what the house keeps, counted over all throws, and a long evening in which every dollar is accounted for.
		const auto Edge = [](int B, bool bPoint) { double Sum = 0; Craps T({}, Dice(1)); (void)T.Sit(0, 7, 1000000000); int Ways = 0; for (int P : {4, 5, 6, 8, 9, 10}) { if (!bPoint) P = 0; for (int A = 1; A < 7; A++) for (int C = 1; C < 7; C++) { T.Places[0].On = {}; T.Point = P; T.Places[0].On[size_t(B)] = 420; const Chips Won = T.Decide(0, A, C, false); Sum += double(Won) - (T.Places[0].On[size_t(B)] == 0 && Won == 0 ? 420 : 0); Ways++; } if (!bPoint) break; } return Sum / 420 / Ways; };
		Must(std::abs(Edge(int(DiceBet::Field), false) + 1 / 36.) < 1e-9, "the field keeps 2.8 %"); Must(std::abs(Edge(int(DiceBet::Seven), false) + 6 / 36.) < 1e-9, "any seven"); Must(std::abs(Edge(int(DiceBet::Any), false) + 4 / 36.) < 1e-9, "any craps");
		Craps T({}, Dice(33)); Must(T.Sit(0, 1, 2000000) && T.Sit(3, 2, 2000000), "two at the dice"); int Rolls = 0, Outs = 0; uint32_t Was = 0; bool bEven = true; const Luck R = Dice(5);
		for (int K = 0; K < 600000; K++) { if (T.On == Craps::Stage::Bets) { for (const int S : {0, 3}) { if (!T.Places[size_t(S)].On[0] && !T.Point) T.Bet(S, S ? 1 : 0, 100); if (T.Point && !S && !T.Places[0].On[2]) { T.Bet(0, 2, 300); } if (Below(R, 6) == 0) T.Bet(S, 3 + int(Below(R, 13)), 30); if (Below(R, 40) == 0) T.Clear(S); } if (T.Shooter >= 0) T.Throw(T.Shooter); } const int P = T.Point; T.Step(.5); bEven &= T.Even(); if (T.Thrown != Was) { Was = T.Thrown; Rolls++; } if (T.On == Craps::Stage::Pay && P && !T.Point && T.Dice[0] + T.Dice[1] == 7) Outs++; if (T.Seats[0].Stack < 1000) T.More(0, 100000); if (T.Seats[3].Stack < 1000) T.More(3, 100000); }
		Must(bEven, "every dollar"); Must(Rolls > 20000 && Outs > 1000, "they throw", Rolls);
		double Pass = 0, Dont = 0; int Lines = 0; { Craps L({}, Dice(8)); L.Sit(0, 1, 1000000000); L.Sit(1, 2, 1000000000); while (Lines < 400000) { if (!L.Point) { L.Bet(0, 0, 100); L.Bet(1, 1, 100); Lines++; } L.On = Craps::Stage::Roll; L.Dice = {uint8_t(1 + Below(R, 6)), uint8_t(1 + Below(R, 6))}; L.Left = .1; L.Step(1); L.Left = .1; L.Step(1); if (!L.Point && L.Live(0) + L.Live(1) > 0 && L.Places[1].On[1]) L.Take(1, 1); } Pass = double(L.Seats[0].Stack - 1000000000) / 100 / Lines; Dont = double(L.Seats[1].Stack - 1000000000) / 100 / Lines; } Must(std::abs(Pass + .01414) < .005, "the pass line keeps 1.4 %", Pass); Must(std::abs(Dont + .0136) < .005, "don't pass keeps 1.4 %", Dont);
		T.Leave(0); for (int K = 0; K < 100; K++) T.Step(.5); Must(!T.Seats[0].Who && T.Even() && T.Shooter == 3, "gone, once the last bet is decided"); T.Close(); Must(T.Even() && !T.Live(3), "closed");
	}
	std::printf("%d checks, %d wrong\n", Checks, Wrong); return Wrong ? 1 : 0;
}
