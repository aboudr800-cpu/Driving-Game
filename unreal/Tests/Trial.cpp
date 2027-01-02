// The test drive that runs by itself: does the car get through every place of it on the big map, does it find the faults that are put in, and does it blame nothing where all is well? Argument: a map with its names beside it.
#include <cstring>
#include <fstream>
#include <iterator>
#include <sstream>
#include "Driving/AutoDrive.h"
#include "Driving/CarPhysics.h"
#include "UI/Trial.h"
using namespace Ride;
static int Checks = 0, Wrong = 0; static void Must(bool bGood, const std::string& What) { Checks++; if (!bGood) { Wrong++; std::printf("  WRONG %s\n", What.c_str()); } }

// A whole test with a pretended card: How says how long a picture takes.
template <class F> static SpeedTrial Whole(const RideMap& M, F How) { SpeedTrial T; SpeedTrial::Act A = T.Begin(M); int K = 0; for (double Time = 0; T.On() && Time < 2000;) { SpeedTrial::Reading R; R.Ms = 12; R.Card = 10; R.Game = R.Draw = 6; R.Used = 7; R.Budget = 9; R.State = {1900, 2100, 65, 300, false, false}; R.Point = 1000 + K++ % 50; How(T, R); Time += R.Ms / 1000; A = T.Step(R.Ms / 1000, R); } Must(A == SpeedTrial::Act::Done, "it comes to an end"); return T; }
static bool Has(const SpeedTrial& T, const char* What) { for (const std::string& S : T.Found()) if (S.find(What) != std::string::npos) return true; return false; }

int main(int Many, char** Of)
{
	if (Many < 2) return 1; const std::string Path = Of[1]; RideMap M; { std::ifstream I(Path, std::ios::binary); const std::vector<uint8_t> Raw{std::istreambuf_iterator<char>(I), {}}; if (!M.Read(Raw.data(), Raw.size())) { std::printf("no map\n"); return 1; } } { std::ifstream I(Path.substr(0, Path.rfind('.')) + ".names"); std::stringstream S; S << I.rdbuf(); M.ReadNames(S.str()); }
	for (const SpeedTrial::Leg& L : SpeedTrial::Legs)
	{
		const int At = SpeedTrial::Start(M, L); Must(At >= 0, std::string(L.Name) + ": no such road"); if (At < 0) continue; const RoadLine* Line = nullptr; for (const RoadLine& R : M.Lines()) if (At >= R.From && At < R.From + R.Count) Line = &R;
		M.SetSlick(L.Weather >= 4 ? L.Weather == 6 ? .45 : .75 : 1); for (const int Car : {1, 4, 8}) { CarPhysics C(Cars()[size_t(Car)].Fitted(Cars()[size_t(Car)].Usual), M); C.PutAt(M.OnRoad(At, 1)); AutoDrive A(At, 1, 1); A.Fastest = L.Fast; double Hit = 0, Way = 0, Off = 0, Top = 0; Vec Was = C.Pos; for (int K = 0; K < 120 * 48; K++) { C.Step(A.Next(C, M, *Line)); Hit = std::max(Hit, C.Hit); C.Hit = 0; Way += (C.Pos - Was).Length(); Was = C.Pos; Top = std::max(Top, C.Speed()); const RoadSpot On = M.Road(C.Pos.X, C.Pos.Z, C.Pos.Y); Off = std::max(Off, On.Index < 0 ? 99. : std::abs(On.Lat)); }
			const bool bEnd = !Line->bLoop && A.At >= Line->From + Line->Count - 2; if (Hit > 0 || Way < 300 || Off > 14 || bEnd) std::printf("    %s, car %d: %.0f m, top %.0f m/s, %.1f m from the middle, hit %.1f%s\n", L.Name, Car, Way, Top, Off, Hit, bEnd ? ", at the road's end" : ""); Must(Hit <= 0 && Way > 300 && Off < 14 && !bEnd, std::string(L.Name) + ": the drive"); }
	}
	const auto Good = Whole(M, [](const SpeedTrial&, SpeedTrial::Reading&) {}); Must(Good.Found().empty(), "nothing wrong, and it finds " + std::to_string(Good.Found().size())); Must(std::abs(Good.Gone() - SpeedTrial::Length()) < 2, "how long it takes");
	const auto Cold = Whole(M, [](const SpeedTrial& T, SpeedTrial::Reading& R) { if (T.Nr() == 8) { R.State.Clock = 700; R.State.Heat = 88; R.State.bHot = true; R.Ms = 48; R.Card = 47; } }); Must(Has(Cold, "itself ran slow: 700 MHz") && Has(Cold, "too hot") && Has(Cold, "slower with time"), "a hot card");
	const auto Idle = Whole(M, [](const SpeedTrial& T, SpeedTrial::Reading& R) { if (T.Nr() == 4) { R.State.Clock = 700; R.Ms = 9; R.Card = 5; } }); Must(Idle.Found().empty(), "a card with little to do may slow down");
	const auto Full = Whole(M, [](const SpeedTrial& T, SpeedTrial::Reading& R) { if (T.Nr() == 2 || T.Trying()) { R.Used = 9.7; R.Budget = 8.8; R.Ms = 54; R.Card = 30; } }); Must(Has(Full, "memory is full: 9.7"), "full memory"); Must(Full.Is().Road == std::string("Harbor Avenue") && Full.Spot() >= 1000, "it goes back to the slowest place");
	const auto Dear = Whole(M, [](const SpeedTrial& T, SpeedTrial::Reading& R) { const bool bMirrors = T.Trying() && !std::strcmp(T.Out().What, "Ride.Mirrors"); if (T.Is().bSeat) { R.Ms = bMirrors ? 20 : 30; R.Card = R.Ms - 1; } }); Must(Has(Dear, "the mirrors, 10.0 of 30.0 ms") && !Has(Dear, "shadows"), "dear mirrors"); Must(Has(Dear, "graphics card in 4 of 9"), "where the card is the brake");
	const auto Loads = Whole(M, [K = 0](const SpeedTrial&, SpeedTrial::Reading& R) mutable { if (++K % 300 == 0) R.Ms = 180; }); Must(Has(Loads, "those are the stutters"), "stutter"); { SpeedTrial T; T.Begin(M); T.Step(.01, {}); T.Stop(); Must(!T.On() && T.Report("x").find("stopped before its end") != std::string::npos, "stopped"); }
	if (Many > 2) std::printf("%s\n%s\n", Dear.Report("Example").c_str(), Dear.Short().c_str()); std::printf("%d checks, %d wrong\n", Checks, Wrong); return Wrong != 0;
}
