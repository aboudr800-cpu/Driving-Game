// The police of one game from beginning to end, outside Unreal: somebody who stands still is arrested, let go and left alone; somebody who runs is told how it stands; and what is said about it all. Data: a map.
//   g++ -std=c++20 -O2 -ffp-contract=off -Iunreal/Source/ForARide unreal/Tests/Patrol.cpp <Police, Driving> -o patrol && ./patrol unreal/Data/highway.ride
#include <algorithm>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <set>
#include "Driving/AutoDrive.h"
#include "Police/Patrol.h"
using namespace Ride;
static int Wrong = 0, Checks = 0; static void Must(bool B, const char* What, double V = 0) { Checks++; if (!B) { Wrong++; std::printf("  WRONG %s: %g\n", What, V); } }
int main(int C, char** V)
{
	std::ifstream F(V[1], std::ios::binary); std::vector<char> B((std::istreambuf_iterator<char>(F)), {}); RideMap Map; if (!Map.Read(reinterpret_cast<const uint8_t*>(B.data()), B.size())) return 2; uint32_t Seed = 5; const auto Luck = [&Seed] { Seed = Seed * 1664525u + 1013904223u; return Seed / 4294967296.; };
	auto Cars = Traffic::For(Map, Luck); const CarSpec& Spec = *FindCar("gt2rs"); (void)C;
	for (const char* Level : {"easy", "hard"})
	{
		CarPhysics Car(Spec, Map); const Place Start = Map.OnRoad(400, 1); Car.PutAt(Start); Patrol P(Map, *Cars, Car, Level); std::set<std::string> Heads; bool bFree = false; double Caught = 0, Fade = 0; int Lit = 0; double T = 0; const auto Go = [&](const Input& In) { std::vector<const CarPhysics*> Them; for (const auto& U : P.H->Units) Them.push_back(&U->Car); Cars->Company = Them; Car.Step(In); Cars->Step(StepTime, Car); const bool bLoose = P.Step(StepTime); if (const ChaseWords W = P.Says(); !W.Head.empty()) Heads.insert(W.Head); for (const auto& [Id, L] : P.Bars) if (L.Wash[0] > .5) Lit++; T += StepTime; return bLoose; };
		Input Still; Still.bHandbrake = true; for (int K = 0; K < 240 * 3; K++) Go(Still); P.Begin(); Must(P.Active(), "a chase"); for (int K = 0; K < 240 * 90 && !bFree; K++) { const bool Was = P.Held(); bFree = Go(Still); if (!Was && P.Held()) Caught = T; Fade = std::max(Fade, P.Dark); }
		Must(Caught > 0, "nobody was arrested"); Must(bFree && Fade >= 1, "not let go in the dark", Fade); Must(Heads.count("Busted") && Heads.count("Police chase"), "what was said"); Must(Lit > 240, "their lights", Lit); Must(!P.Held() && P.H->Units.empty(), "they are gone"); Car.PutAt(Start); for (int K = 0; K < 240 * 20; K++) Go(Still); Must(P.H->Units.empty(), "left alone for a while"); std::printf("%s: caught standing after %.0f s;", Level, Caught);
		// And now at speed, by the car that drives itself.
		P.Begin(); AutoDrive D(Map.Road(Car.Pos.X, Car.Pos.Z).Index, 1, 1); D.Fastest = 60; double Run = 0; bool bHeld = false; for (int K = 0; K < 240 * 45 && !bHeld; K++) { Go(D.Next(Car, Map, *std::find_if(Map.Lines().begin(), Map.Lines().end(), [&D](const RoadLine& L) { return D.At >= L.From && D.At < L.From + L.Count; }))); Run += Car.Vel.Length() * StepTime; bHeld = P.Held(); } std::string All; for (const std::string& H : Heads) All += " \"" + H + "\""; std::printf(" driving on: %.1f km in %d cars' company%s; said%s\n", Run / 1000, int(P.H->Units.size()), bHeld ? ", caught" : "", All.c_str());
		P.SetLevel("off"); Go(Still); Must(P.H->Units.empty(), "off is off");
	}
	std::printf("%d checks, %d wrong\n", Checks, Wrong); return Wrong ? 1 : 0;
}
