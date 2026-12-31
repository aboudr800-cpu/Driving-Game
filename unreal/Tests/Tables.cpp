//   g++ -std=c++20 -O2 -Iunreal/Source/ForARide unreal/Tests/Tables.cpp unreal/Source/ForARide/{Casino,Net,Police,Driving,Foot,People,Money}/*.cpp -o tables && ./tables
// Friends at the casino's tables, over lines that are slow and sometimes stick, every computer with its own copy: who sees which cards, money that never appears or disappears, friends who go in the middle, a host who goes in the middle, and computer players at the poker table.
#include <algorithm>
#include <cstdio>
#include "Foot/Habits.h"
#include "Net/Tables.h"
using namespace Ride; using namespace Ride::Casino;

static int Checks = 0, Wrong = 0; static void Must(bool bGood, const char* What, double Is = 0) { Checks++; if (!bGood) { Wrong++; std::printf("  WRONG %s: %g\n", What, Is); } }
static Luck Dice(uint64_t Seed) { return [S = Seed]() mutable { S += 0x9E3779B97F4A7C15ull; uint64_t Z = S; Z = (Z ^ (Z >> 30)) * 0xBF58476D1CE4E5B9ull; Z = (Z ^ (Z >> 27)) * 0x94D049BB133111EBull; return uint32_t((Z ^ (Z >> 31)) >> 32); }; }
static Luck Any = Dice(99);

struct Room;
struct Line_ : Carrier { Room& R; PeerId I; Line_(Room& Of, PeerId Me) : R(Of), I(Me) {} void Send(PeerId To, std::span<const uint8_t> B, bool bSure) override; };
struct Player { Line_ L; std::unique_ptr<Party> P; double Cash = 50000; Tables T; Player(Room& R, PeerId I, bool bFirst) : L(R, I), P(std::make_unique<Party>(I, L, 0, bFirst)), T({Game::Blackjack, Game::Roulette, Game::Poker, Game::Craps}, Dice(I * 77)) { P->Tell("Player " + std::to_string(I), "m4"); T.Cash = [this] { return Cash; }; T.Purse = [this](double D) { Cash += D; Must(Cash >= 0, "nobody owes anything", Cash); }; T.Enter(P.get()); } };
struct Room
{
	struct Letter { double At; PeerId From, To; std::vector<uint8_t> B; }; std::vector<Letter> Way; std::map<std::pair<PeerId, PeerId>, double> Order; double Now = 0; std::map<PeerId, std::unique_ptr<Player>> All; size_t Biggest = 0; int Leaks = 0;
	explicit Room(int N) { for (int K = 1; K <= N; K++) { All[PeerId(K)] = std::make_unique<Player>(*this, PeerId(K), K == 1); } for (auto& A : All) for (auto& B : All) if (A.first != B.first) A.second->P->Met(B.first); Run(3); }
	Tables& T(PeerId I) { return All[I]->T; } double& Cash(PeerId I) { return All[I]->Cash; }
	void Run(double For, const std::function<void()>& Do = {})
	{
		for (const double End = Now + For; Now < End;)
		{
			Now += 1 / 30.; std::vector<Letter> Here; std::erase_if(Way, [&](Letter& L) { if (L.At > Now) return false; Here.push_back(std::move(L)); return true; }); std::stable_sort(Here.begin(), Here.end(), [](const auto& A, const auto& B) { return A.At < B.At; });
			for (const Letter& L : Here) if (const auto I = All.find(L.To); I != All.end()) I->second->P->Heard(L.From, L.B, Now);
			for (auto& [I, P] : All) { P->T.Tick(1 / 30.); P->P->Send(Now, {}); } if (Do) Do();
		}
	}
	void Drop(PeerId I) { std::erase_if(Way, [I](const Letter& L) { return L.From == I || L.To == I; }); All.erase(I); for (auto& [K, P] : All) P->P->Lost(I); } // the plug is pulled
	double Sum() { double S = 0; for (auto& [I, P] : All) S += P->Cash + double(P->T.Mine()); return S; }
	bool Same() { const PeerId H = All.begin()->second->P->HostId(); for (auto& [I, P] : All) for (size_t K = 0; K < 4; K++) for (size_t C = 0; C < 6; C++) { const Chair &A = P->T.At(K).Seats[C], &B = T(H).At(K).Seats[C]; if (A.Who != B.Who || A.Stack != B.Stack) return false; } return true; }
};
void Line_::Send(PeerId To, std::span<const uint8_t> B, bool bSure)
{
	double At = R.Now + .04 + Any() % 100 * .0004; if (bSure) { double& L = R.Order[{I, To}]; if (Any() % 30 == 0) At += .25; At = L = std::max(L + 1e-6, At); if (B[0] == uint8_t(Mail::Casino)) R.Biggest = std::max(R.Biggest, B.size()); } else if (Any() % 20 == 0) return; R.Way.push_back({At, I, To, {B.begin(), B.end()}});
}

int main()
{
	{ Pockets A, B; A.Cash = 7654321.5; A.Bank = 98765432; B.Read(A.Text()); Must(B.Cash == A.Cash && B.Bank == A.Bank && B.Hundreds() == 76543, "a fortune is kept", B.Cash); }
	{ // Blackjack for three.
		Room R(3); Must(R.T(2).Ready() && R.T(3).Ready(), "the host has told"); Must(!R.T(2).Sit(0, 0, 60000), "more than one has"); Must(R.T(1).Sit(0, 0, 1000) && R.T(2).Sit(0, 1, 2000) && R.T(3).Sit(0, 1, 3000), "sit down"); Must(R.Cash(2) == 48000 && R.Cash(3) == 47000, "paid for the chips"); R.Run(1);
		const bool bTwo = R.T(2).Seat() == 1; Must(bTwo != (R.T(3).Seat() == 1) && R.Cash(bTwo ? 3 : 2) == 50000 && R.Same(), "two want one chair: one gets the money back"); Must(R.T(bTwo ? 3 : 2).Sit(0, 2, 3000), "the next chair"); R.Run(1); for (PeerId I = 1; I < 4; I++) { R.T(I).Bet(0, 100); R.T(I).Go(); } 
		bool bHidden = true, bSaw = false; R.Run(8, [&] { for (PeerId I = 1; I < 3; I++) if (const Blackjack& C = R.T(I).Cards(0); C.bHole && C.Dealer.size() == 2) { bSaw = true; bHidden &= !C.Dealer[1].Known(); } }); Must(bSaw && bHidden, "the dealer's hidden card is not told"); Must(R.T(2).Cards(0).Places[0].Hands == R.T(1).Cards(0).Places[0].Hands || !R.Same(), "the same cards");
		Limits L; L.Most = 500; R.T(2).Stakes(L, 5); R.Run(70, [&] { const int I = R.T(1).Cards(0).Turn; if (I >= 0) for (PeerId P = 1; P < 4; P++) if (R.T(P).Seat() == I) R.T(P).Play(Move::Stand); }); Must(R.T(3).At(0).Is.Most == 500, "the dealer has been asked"); Must(R.Same() && R.Sum() + double(R.T(1).Real(0).House()) == 150000, "every dollar is there", R.Sum()); for (PeerId I = 1; I < 4; I++) R.T(I).Rise(); R.Run(2); Must(R.T(2).Mine() == 0 && R.Cash(1) + R.Cash(2) + R.Cash(3) + double(R.T(1).Real(0).House()) == 150000, "and back in the pockets");
	}
	{ // Poker: only one's own cards. Then the host goes in the middle of a hand.
		Room R(4); for (PeerId I = 1; I < 5; I++) { Must(!R.T(I).Sit(2, int(I), 900), "too little to sit down with"); Must(R.T(I).Sit(2, int(I), 5000), "sit down"); } R.T(1).Stakes({}, 0); bool bOwn = true, bSaw = false; R.Run(12, [&] { for (PeerId I = 1; I < 5; I++) { const Poker& P = R.T(I).Holdem(2); if (P.On == Poker::Stage::Bets) for (size_t K = 1; K < 5; K++) if (P.Places[K].bIn && !P.Places[K].bOpen) { bSaw = true; bOwn &= P.Places[K].Cards[0].Known() == (K == I); } } const int S = R.T(1).Holdem(2).Turn; if (S > 0 && R.Now < 9) R.T(PeerId(S)).To(300); });
		Must(bSaw && bOwn, "one sees one's own cards and no others"); Must(R.T(1).Holdem(2).All() > 0, "in the middle of a hand"); R.Drop(1); Must(R.All.size() == 3, "the host is gone"); R.Run(6); Must(R.Cash(2) == 50000 && R.Cash(3) == 50000 && R.Cash(4) == 50000, "everybody has their money back", R.Cash(2)); Must(R.T(4).Ready() && R.T(4).Where() < 0 && R.T(4).Sit(2, 0, 2000), "and may sit down with the next host"); R.Run(2); Must(R.T(2).At(2).Seats[0].Who == 4 && R.T(4).Seat() == 0, "who sees it");
	}
	{ // A friend goes in the middle; the host leaves the casino politely.
		Room R(3); for (PeerId I = 1; I < 4; I++) R.T(I).Sit(1, int(I), 4000); R.Run(1); R.T(2).Bet(5, 200); R.T(3).Bet(149, 500); R.Run(1); Must(R.T(2).At(1).Live(2) == 200 && R.T(1).At(1).Live(3) == 500 && R.T(2).At(1).Live(3) == 500, "chips everybody sees"); R.Drop(3); R.Run(1); Must(!R.T(1).At(1).Seats[3].Who, "their chair is free"); R.T(1).Enter(nullptr); R.Run(1); Must(R.Cash(1) == 50000 && R.Cash(2) == 50000, "nothing was decided yet: everything back", R.Cash(2));
		R.T(1).Enter(R.All[1]->P.get()); R.Run(4); Must(R.T(2).Ready() && R.T(2).Sit(1, 0, 100), "open again"); R.T(2).Enter(nullptr); R.Run(1); Must(R.Cash(2) == 50000 && !R.T(1).At(1).Seats[0].Who, "somebody drives off with chips");
	}
	{ // Alone, with computer players; a friend comes and one of them makes room.
		Room R(2); Must(R.T(1).Sit(2, 0, 5000), "sit down alone"); int Hands = 0; R.Run(400, [&] { const Poker& P = R.T(1).Holdem(2); static int Was = -1; Hands += P.Button != Was; Was = P.Button; if (P.Turn == 0) R.T(1).Call(); if (R.T(1).Where() < 0) R.T(1).Sit(2, 0, 5000); }); int Bots = 0; for (const Chair& C : R.T(2).At(2).Seats) Bots += Tables::Bot(C.Who); Must(Bots == 4, "four of them", Bots); Must(Hands > 5, "they play", Hands); std::printf("%d hands in 400 seconds with four computer players, one of them %s\n", Hands, R.T(2).NameOf(R.T(1).At(2).Seats[1].Who).c_str());
		for (int K = 1; K < 6; K++) if (!R.T(2).At(2).Seats[size_t(K)].Who) R.T(2).Sit(2, K, 3000);
		R.Run(100, [&] { for (PeerId I = 1; I < 3; I++) R.T(I).Fold(); }); Bots = 0; for (const Chair& C : R.T(2).At(2).Seats) Bots += Tables::Bot(C.Who); Must(Bots == 3 && R.T(2).Where() == 2, "one makes room", Bots); R.T(2).Stakes({}, 0); R.Run(100, [&] { for (PeerId I = 1; I < 3; I++) R.T(I).Fold(); }); Bots = 0; for (const Chair& C : R.T(2).At(2).Seats) Bots += Tables::Bot(C.Who); Must(Bots == 0, "sent away", Bots);
	}
	{ // Five friends do anything at all for a quarter of an hour, and some of them lose their line.
		Room R(5); for (PeerId I = 1; I < 6; I++) R.T(I).Stakes({}, 0); double In = 250000; R.Run(900, [&]
		{
			for (PeerId I = 1; I < 6; I++) if (R.All.count(I) && Any() % 8 == 0)
			{
				Tables& T = R.T(I); const int K = T.Where(); const auto Some = [&](uint32_t N) { return Chips(Any() % N); }; if (K < 0) { const size_t W = Any() % 4; T.Sit(W, int(Any() % 6), W == 2 ? 1000 + Some(2000) : 100 + Some(2000)); continue; }
				if (K == 2 && T.Bots(2)) T.Stakes({}, 0);
				switch (Any() % 60) { case 0: T.Rise(); break; case 1: T.Buy(1 + Some(500)); break; case 2: T.Away(false); break; default: if (K == 0) { T.Bet(0, 25 + Some(300)); T.Go(); T.Play(Move(Any() % 4)); T.Insure(Any() % 2); } else if (K == 1) { T.Bet(int(Any() % 157), 25 + Some(100)); if (Any() % 4 == 0) T.Go(); if (Any() % 20 == 0) T.Again(); } else if (K == 3) { T.Bet(int(Any() % 16), 25 + Some(100)); if (Any() % 6 == 0) T.Go(); if (Any() % 9 == 0) T.Take(int(Any() % 16)); if (Any() % 30 == 0) T.Clear(); } else if (T.Holdem(2).Turn == T.Seat()) { if (Any() % 4 == 0) T.To(T.Holdem(2).MinTo(T.Seat())); else if (Any() % 5) T.Call(); else T.Fold(); } }
			}
		});
		for (auto& [I, P] : R.All) P->T.Rise();
		R.Run(60); double House = 0; for (size_t K = 0; K < 4; K++) House += double(R.T(1).Real(K).House()); double Bots = 0; for (size_t K = 0; K < 6; K++) if (Tables::Bot(R.T(1).At(2).Seats[K].Who)) Bots++; Must(R.Same(), "everybody sees the same"); std::printf("after a wild quarter of an hour: players $%.0f, house $%.0f; the longest message %d bytes\n", R.Sum(), House, int(R.Biggest)); Must(Bots == 0 && R.Sum() + House == In, "every dollar is there", R.Sum() + House - In);
	}
	{ // How well the computer plays, against somebody who calls everything, and against somebody who does anything.
		for (const bool bCalls : {true, false}) { Poker P({}, Dice(5), 2); const Luck L = Dice(6); double Won = 0; int N = 0; for (; N < 3000; N++) { P.Sit(0, 7, 5000); P.Sit(1, 8, 5000); while (P.On != Poker::Stage::Pay) if (P.Turn == 0) Think(P, 0, L); else if (P.Turn == 1) { if (bCalls || Any() % 3) P.Call(1); else if (Any() % 2) P.Fold(1); else if (!P.To(1, P.MinTo(1))) P.Call(1); } else P.Step(99); P.Step(99); Won += double(P.Seats[0].Stack - 5000); P.Leave(0); P.Leave(1); } Won /= N * 50.; std::printf("a computer player wins %.2f big blinds a hand against somebody who %s\n", Won, bCalls ? "calls everything" : "does anything"); Must(Won > .1, "it can play", Won); }
	}
	{ // What one hears of one's own bets: all that was on the line once it is decided, and nothing for a bet that was taken back.
		for (const PeerId I : {PeerId(1), PeerId(2)}) { Room R(2); Tables& T = R.T(I); Chips Played = 0, Won = 0; double Sum = 0; int Ends = 0; const double Had = R.Cash(I); T.Ends = [&](size_t K, Chips C) { Sum += double(C); Ends++; Must(K == 1 && C != 0 && C >= -400 && C % 100 == 0, "one spin at a time", double(C)); }; T.Played = [&](size_t, Chips C) { Played += C; }; T.Won = [&](size_t, Chips C) { Won += C; }; T.Sit(1, 0, 40000); R.Run(1); Chips Bets = 0; for (int K = 0; K < 12; K++) { T.Bet(5, 100); R.Run(.5); T.Clear(); R.Run(.5); T.Bet(150, 200); T.Bet(151, 200); R.Run(.5); T.Go(); Bets += 400; while (T.Wheel(1).On != Roulette::Stage::Pay) R.Run(.2); while (T.Wheel(1).On != Roulette::Stage::Bets) R.Run(.2); } Must(Played == Bets, "what was on the line", double(Played - Bets)); Must(Won >= 0 && Won % 100 == 0, "what came of it"); T.Bet(5, 300); R.Run(.5); T.Go(); while (T.Wheel(1).On == Roulette::Stage::Bets) R.Run(.2); T.Rise(); R.Run(30); Must(T.Where() < 0 && R.Cash(I) == Had + Sum && Ends > 6, "won and lost is what is in the pocket, also for the bet one has walked away from", R.Cash(I) - Had - Sum); }
	}
	std::printf("%d checks, %d wrong\n", Checks, Wrong); return Wrong ? 1 : 0;
}
