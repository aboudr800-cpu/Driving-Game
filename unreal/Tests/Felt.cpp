//   g++ -std=c++20 -O2 -Iunreal/Source/ForARide unreal/Tests/Felt.cpp unreal/Source/ForARide/{Casino,Net,Police,Driving,Foot,People,Money}/*.cpp ... -o felt && ./felt [folder: writes what lies on the tables at one moment, for casino_parts.py to paint]
// The tables in the room: whole evenings played only by looking at things and clicking; everything lies on the table, the chips are worth what the rules say, nobody's cards can be read off the things, and everything one can do is offered somewhere.
#include <cstdio>
#include <fstream>
#include "Net/Felt.h"
using namespace Ride; using namespace Ride::Casino;

static int Checks = 0, Wrong = 0; static void Must(bool bGood, const std::string& What, double Is = 0) { Checks++; if (!bGood && Wrong++ < 14) std::printf("  WRONG %s: %g\n", What.c_str(), Is); }
static Luck Dice(uint32_t Seed) { return [S = Seed]() mutable { S += 0x6D2B79F5u; uint32_t N = S; N = (N ^ (N >> 15)) * (1 | N); N = (N + (N ^ (N >> 7)) * (61 | N)) ^ N; return N ^ (N >> 14); }; }
struct Quiet : Carrier { void Send(PeerId, std::span<const uint8_t>, bool) override {} };
struct Evening
{
	Quiet Q; Party P; double Cash = 200000; Tables T; Felt F; Vec Eyes; std::map<std::string, int> Did; size_t Most = 0;
	Evening(Game G, uint32_t Seed) : P(1, Q, 0, true), T({G}, Dice(Seed)), F(G, 0) { P.Tell("Cole", "m4"); PeerId I = 2; for (const char* N : {"Marcus", "Aboud", "Jay"}) { P.Met(I); Packer O(Mail::Hello); O.Whole(1, 2); O.Whole(I, 4); O.Whole(I, 4); O.Text(N, 80); O.Text("m4"); P.Heard(I, O.B, 0); I++; } T.Cash = [this] { return Cash; }; T.Purse = [this](double D) { Cash += D; }; T.Enter(&P); }
	void Frame(double Dt) { T.Tick(Dt); F.Step(T, Dt); Most = std::max(Most, F.Things.size()); } void At(const Vec& P_) { Eyes = Felt::ChairAt(F.Kind, T.Seat()).Eyes; F.Look(T, Eyes, (P_ - Eyes).Unit()); }
	bool Click(Felt::Hand_ H = Felt::Hand_::Main) { const std::string W = H == Felt::Hand_::Main ? F.Now().Main : H == Felt::Hand_::Other ? F.Now().Other : F.Now().Scroll; if (!W.empty()) Did[W.substr(0, W.find_first_of(" ,$"))]++; const Felt::Wants R = F.Do(T, H); return !W.empty() && R == Felt::Wants::Nothing; }
	void Friends(const Luck& L) // three others who do something or other
	{
		Table& B = T.Real(0); for (int I = 1; I < 4; I++) { if (B.Find(PeerId(I + 1)) < 0) { B.Sit(I + 1, PeerId(I + 1), 20000); continue; } const int S = B.Find(PeerId(I + 1)); if (F.Kind == Game::Blackjack) { auto& J = static_cast<Blackjack&>(B); if (!J.Places[size_t(S)].Bet) J.Bet(S, 25 * (1 + L() % 30)); J.Ready(S); if (J.Turn == S && L() % 20 == 0) J.Do(S, Move(L() % 4)); } else if (F.Kind == Game::Roulette) { auto& R = static_cast<Roulette&>(B); if (R.Places[size_t(S)].Bets.size() < 6 && L() % 30 == 0) R.Bet(S, int(L() % 157), 25 * (1 + L() % 8)); if (R.Places[size_t(S)].Bets.size() > 3) R.Ready(S); } else { auto& H = static_cast<Poker&>(B); if (H.Turn == S && L() % 30 == 0) { if (L() % 4 == 0) H.To(S, H.MinTo(S)); else H.Call(S); } } }
	}
};
static Vec Any(const Luck& L, Game G) { if (L() % 4) { const Chair_ C = Felt::ChairAt(G, 2); const Vec F{-std::sin(C.Yaw), 0, -std::cos(C.Yaw)}, R{-F.Z, 0, F.X}; if (G == Game::Roulette && L() % 2) return Felt::SpotOn(L() % 5, 1); Vec P = C.At + F * (.42 + .6 * (L() % 100) / 100.) + R * ((L() % 100) / 250. - .2); P.Y = Felt::Top; return P; } for (;;) { const Vec P{(L() % 3000) / 1000. - 1.5, Felt::Top, (L() % 1500) / 1000. - .75}; if (Felt::OnTop(G, P.X, P.Z)) return P; } }

int main(int N, char** Names)
{
	for (const Game G : {Game::Blackjack, Game::Roulette, Game::Poker})
	{
		const std::string Name = GameName(G); for (int A = 0; A < 6; A++) { const Chair_ C = Felt::ChairAt(G, A); Must(!Felt::OnTop(G, C.At.X, C.At.Z), Name + ": a chair under the table", A); for (int B = 0; B < A; B++) Must((C.At - Felt::ChairAt(G, B).At).Length() > .44, Name + ": two chairs in one place", (C.At - Felt::ChairAt(G, B).At).Length()); Must((C.At - Felt::DealerAt(G)).Length() > .7, Name + ": sits on the dealer", (C.At - Felt::DealerAt(G)).Length()); }
		Evening E(G, 11); const Luck L = Dice(4); E.T.Sit(0, 2, 20000); int Read = 0, Hid = 0, Down = 0; for (int K = 0; K < 60 * 600; K++) // ten minutes at sixty pictures a second
		{
			E.Friends(L); if (E.T.Where() < 0) E.T.Sit(0, 2, 20000); E.Frame(1 / 60.); if (K % 20 == 0 && E.T.Where() == 0) { E.At(Any(L, G)); if (L() % 3 == 0) E.Click(Felt::Hand_::More); else if (L() % 4 == 0) E.Click(Felt::Hand_::Other); else if (!(E.F.Now().Main.starts_with("All in") && L() % 9)) E.Click(); }
			for (const Thing& O : E.F.Things) { if (!std::isfinite(O.At.X + O.At.Y + O.At.Z + O.Yaw)) Must(false, Name + ": a broken number"); if (!Felt::OnTop(G, O.At.X, O.At.Z) || O.At.Y < Felt::Top - .03 || O.At.Y > Felt::Top + .25) Must(false, Name + ": beside the table", O.At.X); if (O.Is == ThingIs::Card && O.Face == 255) Read++; } if (G == Game::Blackjack && E.T.Where() == 0 && E.T.Cards(0).bHole && E.T.Cards(0).Dealer.size() == 2) { Hid++; Down += Read > 0; } Read = 0;
		}
		Must(E.T.Real(0).Even(), Name + ": money"); std::printf("%s: at most %d things;", Name.c_str(), int(E.Most)); for (const auto& [W, C] : E.Did) std::printf(" %s %d", W.c_str(), C); std::puts("");
		for (const char* W : G == Game::Blackjack ? std::vector<const char*>{"Bet", "Add", "Deal", "Hit", "Stand", "Double", "Chip", "Take"} : G == Game::Roulette ? std::vector<const char*>{"Spin", "Chip", "Take"} : std::vector<const char*>{"Check", "Call", "Raise", "Fold"}) Must(E.Did.count(W), Name + ": never offered " + W);
		if (G == Game::Blackjack) Must(Hid > 100 && Down == Hid, "the hidden card has no face", Hid - Down);
	}
	for (const Game G : {Game::Blackjack, Game::Roulette, Game::Poker}) { Evening E(G, 3); E.T.Sit(0, 2, 12345); for (int K = 0; K < 90; K++) E.Frame(.02); double Sum = 0; for (const Thing& O : E.F.Things) if (O.Is == ThingIs::Chip) Sum += double(ChipSorts[size_t(O.Face)]); double Has = 0; for (int I = 0; I < 6; I++) Has += double(E.T.At(0).Owed(I)); Must(Sum == Has, "the chips are worth what the rules say", Sum - Has); }
	{ // Every spot of the roulette felt is found by looking at it; the ball ends in its number.
		Evening E(Game::Roulette, 5); E.T.Sit(0, 2, 20000); E.Frame(.1); int Found = 0; for (size_t I = 0; I < Spots().size(); I++) { E.At(Felt::SpotOn(Spots()[I].X, Spots()[I].Y)); Found += E.F.Now().Spot == int(I); } Must(Found == 157, "spots", Found);
		for (int R = 0; R < 5; R++) { E.At(Felt::SpotOn(2, 0)); Must(E.F.Now().Main == "$25 on 7, pays 35 to 1", E.F.Now().Main); E.Click(); E.Frame(.02); E.At({Felt::WheelX, Felt::Top, 0}); Must(E.F.Now().Main == "Spin", "spin"); E.Click(); while (E.T.Wheel(0).On != Roulette::Stage::Pay) E.Frame(1 / 60.); const Thing* B = nullptr; for (const Thing& O : E.F.Things) if (O.Is == ThingIs::Ball) B = &O; Must(B, "a ball"); if (B) { double A = E.F.Rotor - std::atan2(B->At.X - Felt::WheelX, B->At.Z); while (A < 0) A += 2 * Pi; A = std::fmod(A, 2 * Pi); Must(int(A / (2 * Pi / 37)) % 37 == Pocket(E.T.Wheel(0).Number), "lies in its number", A); } while (E.T.Wheel(0).On != Roulette::Stage::Bets) E.Frame(.1); } }
	{ // Poker: only a look at one's own cards lifts them, and the wheel raises.
		Evening E(Game::Poker, 5); E.T.Sit(0, 2, 20000); while (E.T.Holdem(0).Turn != 2) E.Frame(.05); E.Frame(1); E.Frame(1); for (int K = 0; K < 60; K++) { const Chair_ C = Felt::ChairAt(Game::Poker, 2); const Vec Fw{-std::sin(C.Yaw), 0, -std::cos(C.Yaw)}; Vec To = C.At + Fw * .585; To.Y = Felt::Top; E.At(To); E.Frame(1 / 60.); } Must(E.F.Peek > .9 && E.T.Holdem(0).Turn == 2, "looks at the cards", E.F.Peek); E.At({0, Felt::Top, .1}); const std::string Plain = E.F.Now().Main; E.Click(Felt::Hand_::More); E.At({0, Felt::Top, .1}); const Chips Low = E.T.Holdem(0).MinTo(2); Must(E.F.Now().Main.starts_with("Raise to $" + std::to_string(Low)), E.F.Now().Main); Must(E.F.Now().Other == Plain, "or simply call"); E.Click(); E.Frame(.001); Must(E.T.Holdem(0).High == Low, "raised", double(E.T.Holdem(0).High)); }
	if (N > 1) for (const Game G : {Game::Blackjack, Game::Roulette, Game::Poker})
	{
		Evening E(G, G == Game::Poker ? 21 : 12); const Luck L = Dice(9); E.T.Sit(0, 2, 12000); E.Friends(L); E.Friends(L); int Bets = 0; for (int K = 0; K < 60 * 200; K++)
		{
			E.Friends(L); E.Frame(1 / 60.); if (G == Game::Blackjack) { const auto& J = E.T.Cards(0); if (J.On == Blackjack::Stage::Bets && J.Places[2].Bet < 600) E.T.Bet(0, 600); else E.T.Go(); if (J.On == Blackjack::Stage::Insure) E.T.Insure(false); if (J.On == Blackjack::Stage::Play && J.Turn == 2) { for (int I = 0; I < 90; I++) E.Frame(1 / 60.); break; } } else if (G == Game::Roulette) { if (Bets < 5 && K % 20 == 0) E.T.Bet(std::array{5, 60, 149, 120, 30}[size_t(Bets++)], 100); if (E.T.Wheel(0).On == Roulette::Stage::Spin && E.T.Wheel(0).Left < 1.5) break; if (Bets == 5) E.T.Go(); } else { const auto& J = E.T.Holdem(0); if (J.Turn == 2) { if (J.Board.size() == 4) { for (int I = 0; I < 90; I++) { const Chair_ C = Felt::ChairAt(G, 2); Vec To = C.At + Vec{-std::sin(C.Yaw), 0, -std::cos(C.Yaw)} * .585; To.Y = Felt::Top; E.At(To); E.Frame(1 / 60.); } break; } E.T.Call(); } }
		}
		std::ofstream O(std::string(Names[1]) + "/" + (G == Game::Blackjack ? "blackjack" : G == Game::Roulette ? "roulette" : "poker") + ".txt"); for (const Thing& T : E.F.Things) O << int(T.Is) << ' ' << T.Face << ' ' << T.At.X << ' ' << T.At.Y << ' ' << T.At.Z << ' ' << T.Yaw << ' ' << T.Over << ' ' << T.Tilt << '\n'; O << "9 0 " << E.F.Rotor << " 0 0 0 0 0\n";
	}
	std::printf("%d checks, %d wrong\n", Checks, Wrong); return Wrong ? 1 : 0;
}
