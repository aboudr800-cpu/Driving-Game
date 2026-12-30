//   g++ -std=c++20 -O2 -Iunreal/Source/ForARide unreal/Tests/CasinoLook.cpp unreal/Source/ForARide/{Casino,Net,Police,Driving,Foot,People,Money,UI}/*.cpp ... -o look && ./look [folder: writes pictures there]
// The casino's screens, on every shape of screen and through whole evenings at every table: nothing outside the picture, everything within reach by keys and by mouse, and pictures of it to look at without Unreal.
#include "Foot/Habits.h"
#include <cstdio>
#include <fstream>
#include "UI/CasinoView.h"
#include "UI/FeltView.h"
using namespace Ride; using namespace Ride::Casino;

static int Checks = 0, Wrong = 0; static void Must(bool bGood, const std::string& What, double Is = 0) { Checks++; if (!bGood) { if (Wrong++ < 14) std::printf("  WRONG %s: %g\n", What.c_str(), Is); } }
static Luck Dice(uint32_t Seed) { return [S = Seed]() mutable { S += 0x6D2B79F5u; uint32_t N = S; N = (N ^ (N >> 15)) * (1 | N); N = (N + (N ^ (N >> 7)) * (61 | N)) ^ N; return N ^ (N >> 14); }; }
static void Paint(const Sheet& S, const std::string& Name) // the triangles one after the other, over a dim room
{
	const int W = int(S.Wide), H = int(S.High); std::vector<double> P(size_t(W * H * 3)); for (int Y = 0; Y < H; Y++) for (int X = 0; X < W; X++) { const double G = .5 + .5 * std::sin(X * .004) * std::cos(Y * .006); double* O = &P[size_t((Y * W + X) * 3)]; O[0] = .16 + .16 * G; O[1] = .12 + .09 * G; O[2] = .09 + .05 * G; }
	for (size_t K = 0; K + 2 < S.Index.size(); K += 3)
	{
		const Sheet::Corner &A = S.Corners[S.Index[K]], &B = S.Corners[S.Index[K + 1]], &C = S.Corners[S.Index[K + 2]]; const double Bx = B.X - A.X, By = B.Y - A.Y, Cx = C.X - A.X, Cy = C.Y - A.Y, D = Bx * Cy - By * Cx; if (std::abs(D) < 1e-9) continue; const auto Lo = [](float a, float b, float c) { return std::max(0, int(std::floor(std::min({a, b, c})))); }; const auto Hi = [](float a, float b, float c, int M) { return std::min(M - 1, int(std::ceil(std::max({a, b, c})))); };
		for (int Y = Lo(A.Y, B.Y, C.Y); Y <= Hi(A.Y, B.Y, C.Y, H); Y++) for (int X = Lo(A.X, B.X, C.X); X <= Hi(A.X, B.X, C.X, W); X++) { const double Px = X + .5 - A.X, Py = Y + .5 - A.Y, U = (Px * Cy - Py * Cx) / D, V = (Bx * Py - By * Px) / D, T = 1 - U - V; if (U < 0 || V < 0 || T <= 0) continue; const auto M = [&](uint8_t a, uint8_t b, uint8_t c) { return (a * T + b * U + c * V) / 255; }; const double F = M(A.A, B.A, C.A); double* O = &P[size_t((Y * W + X) * 3)]; O[0] += (M(A.R, B.R, C.R) - O[0]) * F; O[1] += (M(A.G, B.G, C.G) - O[1]) * F; O[2] += (M(A.B, B.B, C.B) - O[2]) * F; }
	}
	std::ofstream F(Name + ".ppm", std::ios::binary); F << "P6\n" << W << " " << H << "\n255\n"; for (const double V : P) F.put(char(uint8_t(std::lround(std::clamp(V, 0., 1.) * 255))));
}

struct Quiet : Carrier { void Send(PeerId, std::span<const uint8_t>, bool) override {} };
struct Evening // one player here, and three friends who are only names the host knows
{
	Quiet Q; Party P; double Cash = 48250; Tables T; CasinoView V; Sheet S; double W, H; uint32_t Tris = 0; Luck Any;
	Evening(double Wide, double High, uint32_t Seed) : P(1, Q, 0, true), T({Game::Blackjack, Game::Roulette, Game::Poker}, Dice(Seed)), W(Wide), H(High), Any(Dice(Seed + 1)) { P.Tell("Cole", "m4"); PeerId I = 2; for (const char* N : {"Marcus", "Aboud", "Wwwwwwwwwwwwwwwwww"}) { P.Met(I); Packer O(Mail::Hello); O.Whole(1, 2); O.Whole(I, 4); O.Whole(I, 4); O.Text(N, 80); O.Text("m4"); P.Heard(I, O.B, 0); I++; } T.Cash = [this] { return Cash; }; T.Purse = [this](double D) { Cash += D; Must(Cash >= 0, "money", Cash); }; T.Enter(&P); }
	Table& At(size_t K) { return T.Real(K); } // the friends' chairs, moved by hand
	void Frame(double Dt) { S.Clear(W, H, 1); V.Draw(S, T, Dt); Tris = std::max(Tris, uint32_t(S.Index.size() / 3)); for (const auto& C : S.Corners) if (C.A && !(C.X > -2 && C.Y > -2 && C.X < W + 2 && C.Y < H + 2)) { Must(false, "outside the screen at " + std::to_string(int(W)) + " by " + std::to_string(int(H)), C.X); break; } Checks++; }
};

int main(int N, char** Names)
{
	uint32_t Most = 0; for (const auto& [W, H] : {std::pair{1280., 720.}, {1920., 1080.}, {3440., 1440.}, {1280., 1024.}}) for (size_t K = 0; K < 3; K++) // anything pressed at any time, for half an hour
	{
		Evening E(W, H, uint32_t(K + 5)); for (int I = 0; I < 3; I++) E.At(K).Sit(I + 1, PeerId(I + 2), 9000); int Sat = 0; std::array<int, 6> Seen{}; for (int F = 0; F < 1500; F++)
		{
			if (E.T.Where() < 0 && !E.V.Open()) { int Free = 0; while (Free < 5 && E.At(K).Seats[size_t(Free)].Who) Free++; E.V.Sit(int(K), Free); } E.T.Tick(.4); E.Frame(.4); Sat += E.T.Where() >= 0; for (int I = 0; I < 2; I++) if (E.Any() % 4) E.V.Take(Press(E.Any() % 5 + (E.Any() % 40 == 0))); else E.V.Point(E.Any() % uint32_t(W), H - E.Any() % uint32_t(H * .5), E.Any() % 3 == 0);
			for (int I = 1; I < 4; I++) { const PeerId Who = PeerId(I + 1); if (E.At(K).Find(Who) < 0) { E.At(K).Sit(I, Who, 9000); continue; } if (K == 0) { auto& B = static_cast<Blackjack&>(E.At(K)); B.Bet(I, 50 * I); B.Do(I, Move(E.Any() % 4)); Seen[size_t(B.On)]++; } else if (K == 1) { auto& R = static_cast<Roulette&>(E.At(K)); if (E.Any() % 9 == 0) R.Bet(I, int(E.Any() % 157), 25); Seen[size_t(R.On)]++; } else { auto& P = static_cast<Poker&>(E.At(K)); if (E.Any() % 3 == 0) P.To(I, P.MinTo(I)); else P.Call(I); Seen[size_t(P.On)]++; } }
		}
		Must(Sat > 150, "sits at the table by keys and mouse", Sat); for (size_t I = 0; I < (K == 1 ? 3u : 6u); I++) Must(Seen[I] > 0 || (K == 0 && I == 2), "every part of a hand was on the screen", double(I)); E.T.Enter(nullptr); Most = std::max(Most, E.Tris);
	}
	if (N > 1)
	{
		const std::string To = Names[1]; const auto Shot = [&](const char* Name, uint32_t Seed, const auto& Do, double Wide = 1920, double High = 1080) { Evening E(Wide, High, Seed); Do(E); E.Frame(.016); E.Frame(.016); E.S.Finish(); Paint(E.S, To + "/" + Name); }; const auto Play = [](Evening& E, double For) { for (double T = 0; T < For; T += .1) E.T.Tick(.1); };
		const auto Friends = [](Evening& E, size_t K, int Many) { for (int I = 0; I < Many; I++) E.At(K).Sit(I + 1 + (I > 0), PeerId(I + 2), 4000 + 2350 * I); };
		Shot("buy", 3, [&](Evening& E) { E.V.Sit(0, 0); }); Shot("dealer", 3, [&](Evening& E) { E.T.Sit(0, 0, 5000); E.Frame(.1); E.V.Take(Press::Down); E.V.Take(Press::Down); for (int K = 0; K < 9; K++) E.V.Take(Press::Left); E.V.Take(Press::Accept); E.Frame(.1); });
		Shot("bj_bets", 3, [&](Evening& E) { E.T.Sit(0, 0, 5000); Friends(E, 0, 2); E.T.Bet(0, 350); auto& B = static_cast<Blackjack&>(E.At(0)); B.Bet(1, 500); B.Ready(1); });
		const auto Deal = [&](Evening& E, int Many) { E.T.Sit(0, 2, 5000); for (int I = 0; I < Many; I++) E.At(0).Sit(I > 1 ? I + 1 : I, PeerId(I + 2), 4000); auto& B = static_cast<Blackjack&>(E.At(0)); E.T.Bet(0, 300); for (int I = 0; I < 4; I++) { B.Bet(I, 200 * (I + 1)); B.Ready(I); } E.T.Bet(0, 300); E.T.Go(); while (B.On == Blackjack::Stage::Bets || B.On == Blackjack::Stage::Deal) E.T.Tick(.1); B.Insure(0, false); while (B.On == Blackjack::Stage::Insure) E.T.Tick(.1); };
		Shot("bj_play", 12, [&](Evening& E) { Deal(E, 3); auto& B = static_cast<Blackjack&>(E.At(0)); while (B.Turn >= 0 && B.Turn < 2) if (Count(B.Places[size_t(B.Turn)].Hands[size_t(B.Which)].Cards).Points > 13) B.Do(B.Turn, Move::Stand); else B.Do(B.Turn, Move::Hit); }); Shot("bj_end", 9, [&](Evening& E) { Deal(E, 2); auto& B = static_cast<Blackjack&>(E.At(0)); while (B.On != Blackjack::Stage::Pay) { if (B.Turn >= 0) B.Do(B.Turn, Move::Stand); E.T.Tick(.1); } });
		const auto Bets = [&](Evening& E) { E.T.Sit(1, 0, 5000); Friends(E, 1, 2); auto& R = static_cast<Roulette&>(E.At(1)); for (const int K : {5, 60, 149, 120}) E.T.Bet(K, 100); for (const int K : {17, 40, 150, 88}) R.Bet(1, K, 500); for (const int K : {5, 143}) R.Bet(3, K, 1000); R.Before = {17, 0, 32, 5, 8, 26, 14}; }; Shot("ro_bets", 3, [&](Evening& E) { Bets(E); E.T.Tick(.1); E.Frame(.1); E.V.Point(1150, 640, false); }); Shot("ro_end", 4, [&](Evening& E) { Bets(E); Play(E, 36); });
		Shot("po_play", 3, [&](Evening& E) { E.T.Sit(2, 0, 5000); Friends(E, 2, 2); auto& P = static_cast<Poker&>(E.At(2)); for (int K = 0; K < 3000 && !(P.Board.size() == 4 && P.Turn == 0); K++) { E.T.Tick(.1); if (P.Turn >= 0 && P.Turn != 0 && !Tables::Bot(P.Seats[size_t(P.Turn)].Who)) P.Call(P.Turn); else if (P.Turn == 0 && P.Board.size() < 4) P.Call(0); } });
		Shot("po_end", 8, [&](Evening& E) { E.T.Sit(2, 0, 5000); Friends(E, 2, 3); auto& P = static_cast<Poker&>(E.At(2)); for (int K = 0; K < 3000 && !(P.Board.size() == 5 && P.On == Poker::Stage::Pay); K++) { E.T.Tick(.1); if (P.Turn >= 0 && !Tables::Bot(P.Seats[size_t(P.Turn)].Who)) P.Call(P.Turn); } }, 1280, 1024);
		// The words over the table itself, on a grey that stands for the room.
		const auto Room = [&](const char* Name, FeltState F, double Wide = 1920, double High = 1080) { Sheet S; S.Clear(Wide, High, 1); S.Box(0, 0, Wide, High, {.20, .09, .09, 1}); FeltView V; for (int K = 0; K < 30; K++) { S.Clear(Wide, High, 1); S.Box(0, 0, Wide, High, {.20, .09, .09, 1}); V.Draw(S, F, .03); } S.Finish(); Paint(S, To + "/" + Name); };
		{ FeltState F; F.bSits = true; F.Speaker = "Croupier"; F.Says = "No more bets, please."; F.SaidAt = .5; F.SaidFor = 2; F.Words = {{.30, .30, 1.9, "Marcus"}, {.62, .28, 2.3, "Aboud"}, {.46, .50, 1.2, "Pot $1,250"}, {.33, .46, 1.5, "$300"}, {.55, .74, .6, "Two pairs", true}, {.68, .42, 1.8, "+$2,400  Flush", false, true}}; F.X = .52; F.Y = .58; F.Main = "Call $200"; F.Other = "Fold"; F.Scroll = "Raise"; F.Stack = "$4,850"; F.Chip = "Raise"; F.Up = "Get up"; F.Left = "12 s"; Room("felt_play", F); F.bPad = true; Room("felt_pad", F, 1280, 1024); }
		{ FeltState F; F.Prompt = "Sit down at blackjack"; Room("felt_sit", F); F.Prompt = "Take it"; F.Choices = {{"Take out $500", ""}, {"Take out $5,000", ""}, {"Take out everything", "$182,400"}, {"Put all your cash in the bank", "$2,150"}}; F.Chosen = 1; Room("felt_cage", F); }
		{ FeltState F; F.Shout = "Cole hit the jackpot, $142,000"; F.ShoutAt = 1; F.Prompt = "Order, on the house"; F.Speaker = "Bartender"; F.Says = "Welcome to the bar. What'll it be?"; F.SaidAt = .5; F.SaidFor = 2; for (const Beer& B : Beers()) F.Choices.push_back({std::string(B.Name) + " " + B.Kind, "$9"}); F.Chosen = 3; Room("felt_bar", F); Room("felt_bar_narrow", F, 1280, 1024); F.Choices.clear(); F.Prompt = "High-roller room: gold card, $45,000 more in bets"; F.bTells = true; Room("felt_gate", F); F.Prompt = "Cash machine"; F.bTells = false; F.Shout.clear(); F.Card = "Silver card, $45,000 more in bets to Gold"; F.Choices = {{"Take out $500", ""}, {"Take out $5,000", ""}, {"Take out everything", "$182,400"}, {"Put all your cash in the bank", "$2,310"}}; Room("felt_card", F); }
	}
	std::printf("at most %u triangles; %d checks, %d wrong\n", Most, Checks, Wrong); return Wrong ? 1 : 0;
}
