//   g++ -std=c++20 -O2 -Iunreal/Source/ForARide unreal/Tests/Voices.cpp unreal/Source/ForARide/{Casino,Net,Police,Driving,Foot,People,Money}/*.cpp unreal/Source/ForARide/Sound/{Voices,Radio,Jukebox,CarMixer,CarSound,CarSpeakers}.cpp unreal/Source/ForARide/Wheels/Rating.cpp -o voices && ./voices [a.wav: what one hears between the tables for two minutes]
// The voices of the casino: is there a recording for everything they may want to say, can it be unpacked, do friends hear the same words, does nobody talk over themselves, does everybody say the right thing, and what comes out of the loudspeakers.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <set>
#include "Net/Banter.h"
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

static std::string FileOf(const char* Name) { std::ifstream F(Name, std::ios::binary); return {std::istreambuf_iterator<char>(F), {}}; }

int main(int Many, char** Args)
{
	VoicePack Pack; { const std::string B = FileOf("unreal/Voices/voices.bin"); Must(Pack.Read(FileOf("unreal/Voices/voices.txt"), {B.begin(), B.end()}), "the pack can be read"); } if (!Pack.Any()) return 1;
	{ // Everything that can be asked for is there.
		std::map<std::string, std::vector<std::string>> All; for (const char* W : {"cards1", "cards2", "high"}) { auto& L = All[W]; L = {"hello", "bye", "bets", "deal", "insure", "blackjack", "bust", "double", "split", "wait", "dealerbust", "dealerblackjack", "push", "won", "big"}; for (int N = 4; N < 22; N++) L.push_back("hard" + std::to_string(N)); for (int N = 12; N < 21; N++) L.push_back("soft" + std::to_string(N)); for (int N = 17; N < 22; N++) L.push_back("dealer" + std::to_string(N)); }
		All["roulette"] = {"hello", "bye", "bets", "last", "closed", "paid", "none", "big", "again"}; for (int N = 0; N < 37; N++) All["roulette"].push_back("number" + std::to_string(N)); All["poker"] = {"hello", "bye", "start", "flop", "turn", "river", "check", "call", "fold", "bet", "raise", "allin", "yours", "wait", "show", "folded", "split", "big"}; for (int N = 0; N < 10; N++) All["poker"].push_back("hand" + std::to_string(N));
		All["craps"] = {"hello", "bye", "bets", "out", "natural", "yo", "craps2", "craps3", "craps12", "made", "sevenout", "shooter", "big", "hard4", "hard6", "hard8", "hard10"}; for (int N : {4, 5, 6, 8, 9, 10}) All["craps"].push_back("point" + std::to_string(N)); for (int N = 2; N < 13; N++) if (N != 7) All["craps"].push_back("roll" + std::to_string(N));
		All["bar"] = {"hello", "drink", "free"}; All["cash"] = {"hello", "done", "poor"}; All["valet"] = {"hello", "moment", "coming", "blocked", "noroom", "black", "takes", "back", "no"}; All["guard"] = {"hello", "rope", "gold"}; All["waiter"] = {"hello", "ask", "bring", "here", "no"};
		size_t Known = 0; for (const auto& [W, L] : All) for (const std::string& K : L) { const auto& Ways = Pack.Ways(W, K); Known += Ways.size(); if (Ways.empty()) std::printf("  nobody says %s %s\n", W.c_str(), K.c_str()); Must(!Ways.empty(), "a line for everything"); } Must(Known == Pack.Lines.size(), "nothing in the pack that nobody ever says", double(Pack.Lines.size()) - double(Known));
	}
	{ // Every recording: as long as it says, loud enough, never clipped, and quick to unpack.
		double Low = 9, High = 0, Long = 0, Worst = 0; for (size_t K = 0; K < Pack.Lines.size(); K++) { const auto A = std::chrono::steady_clock::now(); const auto C = Pack.Take(int(K)); Worst = std::max(Worst, std::chrono::duration<double>(std::chrono::steady_clock::now() - A).count()); if (!C) { Must(false, "cannot be unpacked", double(K)); continue; } double E = 0, Top = 0; for (const float X : C->Data) { E += double(X) * double(X); Top = std::max(Top, std::abs(double(X))); } E = std::sqrt(E / double(C->Data.size())); Low = std::min(Low, E); High = std::max(High, E); Long += Pack.Lines[K].Long; const double T = double(C->Data.size()) / C->Rate; Must(std::abs(T - Pack.Lines[K].Long) < .15 && T > .25 && T < 6, Pack.Lines[K].Words.c_str(), T); Must(Top < .999 && *std::max_element(C->Open.begin(), C->Open.end()) > .9f, "loudness and mouth", Top); }
		Must(Low > .04 && High < .16, "one is as loud as the other", Low / High); std::printf("%zu recordings, %.1f minutes, unpacked in at most %.1f ms\n", Pack.Lines.size(), Long / 60, Worst * 1000); VoicePack Bad; Must(!Bad.Read("a b 5 900 1 x\nnonsense\n", std::vector<uint8_t>(20)), "nonsense is not read"); Must(!Pack.Take(-1) && !Pack.Take(1 << 20), "no such line");
	}
	// Three friends play at every table for ten minutes; what each of them hears is written down.
	struct Heard { double At; Speaker By; std::string What; int Line; }; std::map<PeerId, std::vector<Heard>> Ears; Room R(3); std::map<PeerId, std::unique_ptr<Banter>> B; for (auto& [I, P] : R.All) B[I] = std::make_unique<Banter>(Pack, P->T); std::map<Speaker, double> Until; int Same = 0, Total = 0; std::map<Speaker, int> Often;
	for (PeerId I = 1; I < 4; I++) R.T(I).Sit(size_t(I == 1 ? 1 : I == 2 ? 0 : 3), 0, 9000); R.T(1).Stakes({}, 3);
	const auto Play = [&] { for (auto& [I, P] : R.All) { Tables& T = P->T; const int K = T.Where(); if (Any() % 20 == 0) { if (K < 0) { P->Cash += 5000; T.Sit(Any() % 4, int(Any() % 6), 3000); } else if (Any() % 400 == 0) T.Rise(); else if (K == 0) { T.Bet(0, 100); T.Go(); if (T.Cards(0).Turn == T.Seat() && Any() % 3 == 0) T.Play(Count(T.Cards(0).Places[size_t(T.Seat())].Hands[size_t(T.Cards(0).Which)].Cards).Points < 16 ? Any() % 5 ? Move::Hit : Move::Split : Move::Stand); } else if (K == 1) { if (T.Wheel(1).Live(T.Seat()) < 500) T.Bet(int(Any() % 157), 50); if (Any() % 9 == 0) T.Go(); } else if (K == 3) { T.Bet(0, 50); if (Any() % 4 == 0) T.Go(); } else if (T.Holdem(2).Turn == T.Seat() && Any() % 4 == 0) { if (Any() % 5 == 0) T.To(T.Holdem(2).MinTo(T.Seat())); else T.Call(); } }
		Banter& V = *B[I]; V.Step(T, 1 / 30.); for (const auto& O : V.Out) { const auto& L = Pack.Lines[size_t(O.Line)]; Ears[I].push_back({R.Now, O.By, L.What, O.Line}); if (I == 1) { Must(R.Now >= Until[O.By], "nobody talks over themselves", R.Now); Until[O.By] = R.Now + L.Long; Often[O.By]++;
			if (O.By == Speaker::Roulette && L.What.starts_with("number")) Must(L.What == "number" + std::to_string(T.Wheel(1).Number) && T.Wheel(1).On == Roulette::Stage::Pay, "calls the number that has come"); if (O.By == Speaker::Craps && (L.What.starts_with("roll") || L.What.starts_with("hard"))) Must(L.What.substr(4) == std::to_string(T.Dice(3).Dice[0] + T.Dice(3).Dice[1]), "calls the throw"); if (O.By == Speaker::Craps && L.What == "sevenout") Must(T.Dice(3).Dice[0] + T.Dice(3).Dice[1] == 7, "a seven"); if (O.By == Speaker::Cards1 && L.What.starts_with("dealer1")) Must(L.What == "dealer" + std::to_string(Count(T.Cards(0).Dealer).Points), "the dealer's own hand"); } } V.Out.clear(); } };
	R.Run(600, Play); for (PeerId I : {PeerId(2), PeerId(3)}) for (const Heard& H : Ears[1]) { if (H.At < 8 || H.At > R.Now - 8) continue; Total++; for (const Heard& G : Ears[I]) if (G.Line == H.Line && std::abs(G.At - H.At) < 1.2) { Same++; break; } }
	std::printf("friends hear the same words %.1f of 100 times\n", 100. * Same / Total); Must(Same > Total * .9, "friends hear the same", double(Same) / Total); std::set<std::string> Kinds; for (const Heard& H : Ears[1]) Kinds.insert(std::string(SpeakerName(H.By)) + " " + H.What); std::printf("in ten minutes %zu different things are said:", Kinds.size()); for (const auto& [W, N] : Often) std::printf(" %s %d", SpeakerName(W), N); std::printf("\n"); Must(Kinds.size() > 70, "much is said", double(Kinds.size()));
	for (const auto& [W, N] : Often) Must(N > 8 && N < 420, "neither mute nor a waterfall", N); { int K = 0; for (const Heard& H : Ears[1]) if (H.By == Speaker::Cards1 && K++ < 26) std::printf("%s ", Pack.Lines[size_t(H.Line)].Words.c_str()); std::printf("\n"); }
	{ // Those who only greet.
		Room Q(1); Banter V(Pack, Q.T(1)); const auto Walks = [&](double From, double To, double For) { int N = 0; for (double T = 0; T < For; T += 1 / 60.) { V.Meets(Speaker::Bar, From + (To - From) * T / For, 2.5); V.Step(Q.T(1), 1 / 60.); N += int(V.Out.size()); V.Out.clear(); } return N; }; Must(Walks(9, 1, 4) == 1, "is greeted"); Must(Walks(1, 1, 60) == 0, "only once"); Must(Walks(1, 9, 3) + Walks(9, 1, 3) == 0, "not again so soon"); Walks(9, 9, 60); Must(Walks(9, 1, 3) == 1, "the next time"); V.Say(Speaker::Bar, "no such thing"); V.Step(Q.T(1), 9); Must(V.Out.empty(), "nothing where there is no line"); for (int K = 0; K < 9; K++) V.Say(Speaker::Bar, "drink"); int N = 0; for (int K = 0; K < 1200; K++) { V.Step(Q.T(1), 1 / 60.); N += int(V.Out.size()); V.Out.clear(); } Must(N >= 1 && N <= 3, "what is late is not said", N);
	}
	{ // Out of the loudspeakers.
		constexpr double Hz = 48000; const auto Power = [&](double Far, double Pan) { VoiceSound V(Hz); V.Place(2, Far, Pan); V.Say(2, Pack.Take(Pack.Ways("roulette", "closed")[0])); std::array<double, 3> E{}; std::vector<float> O(960); double Mouth = 0; int N = 0; for (; N < 400; N++) { std::fill(O.begin(), O.end(), 0.f); V.Add(O.data(), 480); for (size_t I = 0; I < 960; I++) { E[I & 1] += double(O[I]) * double(O[I]); E[2] = std::max(E[2], std::abs(double(O[I]))); } Mouth = std::max(Mouth, V.Mouth(2)); if (!V.Talks(2)) break; } Must(N > 60 && N < 350, "it ends by itself", N); Must(Mouth > .8 && V.Mouth(2) == 0, "the mouth moves, and is shut afterwards", Mouth); return E; };
		const auto Close = Power(1.2, 0), Mid = Power(5, 0), Off = Power(30, 0), Right = Power(2, 1); Must(Close[2] > .2 && Close[2] < 1, "loud at the table", Close[2]); Must(Mid[0] < Close[0] * .1, "quiet from further off"); Must(Off[0] < 1e-9, "not at all from outside"); Must(Right[1] > Right[0] * 2, "from the right"); std::printf("the loudest at the table %.2f, five metres off %.2f\n", Close[2], Mid[2]);
		VoiceSound V(Hz); std::vector<float> O(1024); const auto C = Pack.Take(0); for (size_t K = 0; K < VoiceSound::Most; K++) { V.Place(K, 2, 0); V.Say(K, C); } const auto A = std::chrono::steady_clock::now(); for (int K = 0; K < 90; K++) V.Add(O.data(), 512); const double Took = std::chrono::duration<double>(std::chrono::steady_clock::now() - A).count() / (90 * 512 / Hz) * 100; std::printf("twelve voices at once take %.2f of 100 of the sound card's time\n", Took); Must(Took < 10, "fast enough", Took); V.Hush(); V.Add(O.data(), 512); Must(!V.Talks(3), "quiet at once");
	}
	if (Many > 1) // two minutes between the tables, to listen to
	{
		constexpr int Hz = 48000; VoiceSound V(Hz); std::vector<float> O; std::vector<float> Part(960); size_t Next = 0; const auto& L = Ears[1]; const double From = 60; while (Next < L.size() && L[Next].At < From) Next++; for (double T = From; T < From + 120; T += .01) { for (; Next < L.size() && L[Next].At <= T; Next++) V.Say(size_t(L[Next].By), Pack.Take(L[Next].Line)); V.Place(0, 1.5, -.5); V.Place(1, 2.5, .6); V.Place(2, 5, -.8); V.Place(5, 4, .2); std::fill(Part.begin(), Part.end(), 0.f); V.Add(Part.data(), 480); O.insert(O.end(), Part.begin(), Part.end()); }
		std::ofstream F(Args[1], std::ios::binary); const auto Put = [&F](uint32_t N, int Bytes) { for (int I = 0; I < Bytes; I++) F.put(char(N >> (8 * I))); }; F << "RIFF"; Put(uint32_t(36 + O.size() * 2), 4); F << "WAVEfmt "; Put(16, 4); Put(1, 2); Put(2, 2); Put(Hz, 4); Put(Hz * 4, 4); Put(4, 2); Put(16, 2); F << "data"; Put(uint32_t(O.size() * 2), 4); for (const float X : O) Put(uint16_t(int16_t(std::clamp(double(X), -1., 1.) * 32000)), 2);
	}
	std::printf("%d checks, %d wrong\n", Checks, Wrong); return Wrong != 0;
}
