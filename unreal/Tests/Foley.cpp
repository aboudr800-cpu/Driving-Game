//   g++ -std=c++20 -O2 -Iunreal/Source/ForARide unreal/Tests/Foley.cpp unreal/Source/ForARide/Foot/Steps.cpp unreal/Source/ForARide/Sound/{Voices,Radio,Jukebox,CarMixer,CarSound,CarSpeakers}.cpp -o foley && ./foley [a.wav: all of them one after another]
// The recordings of small things: does the pack open, is every name one the game knows, does a sound come at once, as loud as its neighbours and never the same take twice, and does a crash sound harder the harder it is.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <set>
#include "Sound/Foley.h"
using namespace Ride;

static int Checks = 0, Wrong = 0; static void Must(bool bGood, const std::string& What, double Is = 0) { Checks++; if (!bGood) { Wrong++; std::printf("  WRONG %s: %g\n", What.c_str(), Is); } }
static std::string FileOf(const char* Name) { std::ifstream F(Name, std::ios::binary); return {std::istreambuf_iterator<char>(F), {}}; }
struct Ear { double Top = 0, Loud = 0, First = 9, Last = 0; std::vector<float> O; }; // Loud: its loudest 40 ms; First, Last: seconds
static Ear Hear(StepSound& S, double For)
{
	Ear E; E.O.resize(size_t(For * 48000) * 2); for (size_t I = 0; I < E.O.size(); I += 512) S.Add(&E.O[I], int(std::min<size_t>(512, E.O.size() - I) / 2)); for (size_t I = 0; I < E.O.size(); I++) { const double X = std::abs(double(E.O[I])); E.Top = std::max(E.Top, X); if (X > .002) { E.First = std::min(E.First, double(I) / 96000); E.Last = double(I) / 96000; } }
	for (size_t I = 0; I + 3840 <= E.O.size(); I += 480) { double Q = 0; for (size_t K = I; K < I + 3840; K++) Q += double(E.O[K]) * double(E.O[K]); E.Loud = std::max(E.Loud, std::sqrt(Q / 3840)); } return E;
}

int main(int Many, char** Args)
{
	VoicePack Pack; { const std::string B = FileOf("unreal/Sounds/sounds.bin"); Must(Pack.Read(FileOf("unreal/Sounds/sounds.txt"), {B.begin(), B.end()}), "the pack can be read"); } if (!Pack.Any()) return 1;
	StepSound S(48000); const auto T0 = std::chrono::steady_clock::now(); const int Got = Stock(S, Pack); const double Took = std::chrono::duration<double>(std::chrono::steady_clock::now() - T0).count(); Must(Got == int(Pack.Lines.size()), "every take can be unpacked", Got);
	std::set<std::string> Known{"cloth", "twig", "step_ring", "step_wet", "crash", "knock_metal", "knock_panel", "bits", "cone"}; for (int I = 0; I <= int(Little::Clap); I++) Known.insert(NameOf(Little(I))); for (int I = 0; I <= int(Sole::Tile); I++) Known.insert(NameOf(Sole(I))); for (const VoicePack::Line& L : Pack.Lines) Must(Known.count(L.What) == 1, "nobody asks for " + L.What);
	std::vector<float> All; const auto Keep = [&](const Ear& E) { All.insert(All.end(), E.O.begin(), E.O.end()); }; std::string Made; int Real = 0;
	for (int I = 0; I <= int(Little::Clap); I++)
	{
		const std::string N = NameOf(Little(I)); if (!S.Takes(N)) { Made += " " + N; continue; } Real++; double Low = 9, High = 0; std::vector<float> Was; for (int K = 0; K < 8; K++) { S.Tell(Little(I)); const Ear E = Hear(S, 3); Low = std::min(Low, E.Loud); High = std::max(High, E.Loud); Must(E.First < .012 + (N == "burp" ? .1 : 0), N + " comes late", E.First); Must(E.Top < .75, N + " too loud", E.Top); Must(E.Last < 2.95, N + " does not end", E.Last); Must(E.O != Was, N + " just the same again"); Was = E.O; if (K < 2) Keep(E); }
		Must(Low > .008 && High < .22 && High / Low < 1.9, N + " uneven", High / Low);
	}
	for (int G = 0; G <= int(Sole::Tile); G++) if (S.Takes(NameOf(Sole(G)))) { const auto Walk = [&](double Loud, double Wet) { double L = 0; for (int K = 0; K < 6; K++) { S.Tell(Footfall{Sole(G), Loud, K % 2 == 0, false}, Wet); const Ear E = Hear(S, .5); L += E.Loud / 6; Keep(E); Must(E.First < .015, "a step comes late", E.First); } return L; }; const double Soft = Walk(.3, 0), Hard = Walk(1, 0); Must(Soft > .015 && Hard > Soft * 1.35 && Hard < .2, "soft and hard steps", Hard / Soft); Walk(.6, 1); S.Tell(Footfall{Sole(G), 1, false, true}); const Ear E = Hear(S, .8); Must(E.Loud > Hard * .9, "a landing", E.Loud); Keep(E); }
	// A crash: harder is louder, a graze is quiet, and leaning on a wall is one crash, not hundreds.
	{ double Was = 0; for (const double V : {1., 3., 7., 14., 30.}) { double L = 0, Top = 0; for (int K = 0; K < 5; K++) { Hear(S, 1); S.Bang(V); const Ear E = Hear(S, 3); L += E.Loud / 5; Top = std::max(Top, E.Top); if (K < 2) Keep(E); } std::printf("into a wall at %.0f m/s: %.3f, peak %.2f\n", V, L, Top); Must(L > Was * (V > 20 ? .9 : 1.15), "harder is louder", V); Must(Top < 1.1, "a crash too loud", Top); Was = L; } }
	{ Hear(S, 2); int Loud = 0; for (int K = 0; K < 600; K++) { S.Bang(1.2 + .3 * (K % 7) / 7); const Ear E = Hear(S, 1 / 120.); Loud += E.Top > .10; } Must(Loud < 300, "a scrape rattles", Loud); Hear(S, 3); S.Bang(.2); Must(Hear(S, .5).Top < 1e-6, "a touch is not a crash"); }
	S.Cone(15); { const Ear E = Hear(S, 1); Must(E.Loud > .03 && E.Loud < .3, "a cone", E.Loud); Keep(E); }
	// The most there can be at once, and what that costs.
	{ for (int K = 0; K < 200; K++) S.Tell(Little::Clack); const auto A = std::chrono::steady_clock::now(); const Ear E = Hear(S, 1); const double Cost = std::chrono::duration<double>(std::chrono::steady_clock::now() - A).count(); Must(std::isfinite(E.Top), "a number"); Must(Cost < .1, "cheap enough", Cost); Hear(S, 4); Must(Hear(S, .3).Top < 1e-6, "silent again"); std::printf("forty at once: %.1f%% of one core\n", Cost * 100); }
	if (Many > 1) { std::ofstream W(Args[1], std::ios::binary); const auto Int = [&](uint32_t V, int N) { for (int I = 0; I < N; I++) W.put(char(V >> (8 * I))); }; const uint32_t B = uint32_t(All.size() * 2); W << "RIFF"; Int(36 + B, 4); W << "WAVEfmt "; Int(16, 4); Int(1, 2); Int(2, 2); Int(48000, 4); Int(192000, 4); Int(4, 2); Int(16, 2); W << "data"; Int(B, 4); for (const float X : All) Int(uint32_t(uint16_t(int16_t(std::lround(std::clamp(double(X), -1., 1.) * 32767)))), 2); }
	std::printf("%d takes unpacked in %.2f s; %d of %d little sounds are real, still made from noise:%s\n%d checks, %d wrong\n", Got, Took, Real, int(Little::Clap) + 1, Made.c_str(), Checks, Wrong); return Wrong ? 1 : 0;
}
