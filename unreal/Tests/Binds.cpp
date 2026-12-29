// Keys and buttons, tapped, held and changed; outside Unreal.   g++ -std=c++20 -Iunreal/Source/ForARide unreal/Tests/Binds.cpp unreal/Source/ForARide/UI/Binds.cpp -o binds && ./binds
#include <cstdio>
#include <set>
#include "UI/Binds.h"
using namespace Ride;
int main()
{
	int Wrong = 0, Checks = 0; const auto Must = [&](bool B, const char* What) { Checks++; if (!B) { Wrong++; std::printf("  WRONG %s\n", What); } };
	for (int P = 0; P < 2; P++) { Binds B; B.Take(P); for (const bool bPad : {false, true}) { std::set<std::string> Seen; for (size_t I = 0; I < size_t(Job::Many); I++) for (const std::string& K : (bPad ? B.Pad : B.Keys)[I]) { const bool bNew = Seen.insert(K + (bPad && InfoOf(Job(I)).Hold > 0 ? "+" : "")).second; if (!bNew) std::printf("  %s has two jobs, one of them %s\n", K.c_str(), InfoOf(Job(I)).Name); Must(bNew, "one key, one job"); Must(bPad || Binds::Nice(K).size() > 0, "a name"); } } for (size_t I = 0; I < size_t(Job::Many); I++) Must(!B.Keys[I].empty(), "every job has a key"); }
	Binds B; KeyWatch W; std::set<std::string> Down; int Taps[size_t(Job::Many)]{}; const auto Go = [&](double S) { for (double T = 0; T < S; T += 1 / 60.) { W.Step(B, 1 / 60., [&](const std::string& K) { return Down.contains(K); }); for (size_t I = 0; I < size_t(Job::Many); I++) Taps[I] += W.Hit(Job(I)); } }; const auto N = [&](Job J) { return Taps[size_t(J)]; };
	Down = {"C"}; Go(.5); Down = {}; Go(.1); Must(N(Job::Camera) == 1, "one press, one view"); Down = {"Gamepad_DPad_Down"}; Go(.1); Must(N(Job::PlayMusic) == 0, "not before it is let go"); Down = {}; Go(.1); Must(N(Job::PlayMusic) == 1 && N(Job::Window) == 0, "tapped"); Down = {"Gamepad_DPad_Down"}; Go(.8); Down = {}; Go(.1); Must(N(Job::PlayMusic) == 1 && N(Job::Window) == 1, "held"); Down = {"W", "SpaceBar"}; Go(.1); Must(W.Down(Job::Throttle) && W.Down(Job::Handbrake), "steady"); W.Clear(); Go(.05); Must(N(Job::Camera) == 1, "nothing left over"); Down = {}; Go(.05); Down = {"C"}; W.Clear(); Go(.2); Must(N(Job::Camera) == 1, "a key that was down before does not count"); Down = {};
	B.Bind(Job::Camera, "K", false); Must(B.Says(Job::PlayMusic, false) == "–" && B.Says(Job::Camera, false) == "K" && B.Preset == Binds::Own, "changed"); Binds C; C.Read(B.Text()); Must(C == B, "kept"); C.Read("preset 2\nkey camera K\n"); Must(C.Says(Job::Camera, false) == "K" && C.Says(Job::Throttle, false) == "W or Arrow up", "an older file"); C.Read("preset 1\n"); Must(C.Says(Job::ShiftUp, true) == "B / Circle", "Forza"); C.Read("rubbish\nkey\npreset 77\nkey nothing A B C"); Must(!C.Keys[0].empty(), "a broken file");
	std::printf("%d checks, %d wrong\n", Checks, Wrong); return Wrong ? 1 : 0;
}
