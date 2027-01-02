// The frame rate: what is said to hold the game up, what it gives up by itself; and what the rules of the road cost: each part of one step (120 a second) on the big map, driving along it. Arguments: a map, and how much traffic.
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iterator>
#include "Driving/AutoDrive.h"
#include "Driving/CarPhysics.h"
#include "Driving/RideMap.h"
#include "Driving/Traffic.h"
#include "UI/Pace.h"
using namespace Ride; using Clock_ = std::chrono::steady_clock;

static int Checks = 0, Wrong = 0; static void Must(bool bGood, const char* What) { Checks++; if (!bGood) { Wrong++; std::printf("  WRONG %s\n", What); } }
static Pace After(double Ms, double Card, double Game, double Draw, double Used = 0, double Budget = 0) { Pace P; P.Used = Used; P.Budget = Budget; for (int K = 0; K < 300; K++) P.Step(Ms / 1000, Card, Game, Draw); return P; }
static void Says()
{
	using W = Pace::Slow; Must(After(14, 12, 6, 5).Why() == W::Nothing, "a fast game"); Must(After(30, 29, 6, 5).Why() == W::Card, "the card"); Must(After(30, 9, 28, 5).Why() == W::Game, "the game"); Must(After(30, 9, 8, 29).Why() == W::Drawing, "the drawing"); Must(After(60, 9, 8, 7).Why() == W::Waits, "waiting"); Must(After(60, 9, 8, 7, 9.1, 9.2).Why() == W::Memory, "the memory"); Must(After(12, 9, 8, 7, 9.1, 9.2).Why() == W::Nothing, "full, but fast"); std::printf("%s\n", After(41, 9, 8, 7, 9.1, 9.2).Line().c_str());
	Must(Heard(0) == 0 && Heard(1) == 1 && Heard(.5) == .25 && Heard(3) == 1, "how loud"); Must(MirrorEvery(12, 45) == 2 && MirrorEvery(16, 45) == 2 && MirrorEvery(20, 45) == 4 && MirrorEvery(40, 45) == 8 && MirrorEvery(12, 0) == 0 && MirrorEvery(7, 45) == 4, "mirrors");
	{ Pool Q; Q.Full = Q.Is = 2800; const Pace Soon = After(12, 9, 9, 9, 8.1, 8.79), Fine = After(12, 9, 9, 9, 7.6, 8.79); for (double At = 0; At < 30; At += .02) Q.Step(Fine, .02); Must(Q.Is == 2800, "room enough: nothing gives way"); for (double At = 0; At < 5; At += .02) Q.Step(Soon, .02); Must(Q.Is == 2500 && !Q.bNoRays, "almost full: a little, before it drops"); for (double At = 0; At < 60; At += .02) Q.Step(Soon, .02); Must(Q.Is == Pool::Plain && !Q.bNoRays, "and never more than that while it runs well"); }
	Pool T; T.Full = T.Is = 4000; Pace Full = After(30, 9, 9, 9, 9.1, 9.2); double Time = 0; for (; Time < 30; Time += .02) T.Step(Full, .02); Must(T.Is == Pool::Least, "textures give way"); { Pool Q; Q.Full = Q.Is = 2800; const Pace Far = After(55, 15, 56, 55, 9.82, 8.79); const auto Wait = [&](double For) { for (double At = 0; At < For; At += .02) Q.Step(Far, .02); }; Wait(2.2); Must(Q.Is == 2000 && !Q.bNoRays, "far too full: textures first, at once"); Wait(2.2); Must(Q.Is == 2000 && Q.bNoRays, "then ray tracing"); Wait(3); Must(Q.Is == 2000, "which takes a moment to show"); Wait(4); Must(Q.Is == 1500, "and only then the last of the textures"); } Full.Used = 5; for (Time = 0; Time < 50; Time += .02) T.Step(Full, .02); Must(T.Is == Pool::Least, "not back at once"); for (Time = 0; Time < 400; Time += .02) T.Step(Full, .02); Must(T.Is == 4000, "back in the end"); Pace None = After(30, 9, 9, 9); Must(!T.Step(None, 5) && T.Is == 4000, "nobody knows the memory");
	for (const Level& L : CardLevels) { const double Base = std::string(L.What).find("ScreenPercentage") != std::string::npos ? 60 : L.What == std::string("r.Streaming.PoolSize") ? 4000 : 1.3; Must(Asked(L.What, Base, 0, 0) == Base, "best looks is the project's own"); for (int C = 0; C < 2; C++) for (int T = 0; T <= Casino::Thrift::Most; T++) { const double A = Asked(L.What, Base, C, T), B = Asked(L.What, Base, C + 1, T); Must(MoreIsCheaper(L.What) ? B >= A : B <= A, "the next choice is no dearer"); if (T) { const double Z = Asked(L.What, Base, C, T - 1); Must(MoreIsCheaper(L.What) ? A >= Z : A <= Z, "saving is never dearer"); } } }
	Must(Asked("r.Lumen.HardwareRayTracing", 1, 2, 0) == 0 && Asked("r.Lumen.HardwareRayTracing", 1, 1, 4) == 1, "ray tracing");
	for (const Spares& S : RoadSpares) Must(S.At[0] < 0, "step 0 is as the project has it");
}

int main(int Many, char** Of)
{
	Says(); if (Many < 2) { std::printf("%d checks, %d wrong\n", Checks, Wrong); return Wrong; } RideMap M; std::ifstream I(Of[1], std::ios::binary); const std::vector<uint8_t> Raw{std::istreambuf_iterator<char>(I), {}}; if (!M.Read(Raw.data(), Raw.size())) { std::printf("no map\n"); return 1; }
	uint32_t Seed = 5; const auto Rnd = [&Seed] { Seed = Seed * 1664525u + 1013904223u; return double(Seed >> 8) / 16777216.; }; double Worst = 0; const double Amount = Many > 2 ? std::atof(Of[2]) : 1;
	for (const double Share : {.05, .25, .5, .75})
	{
		CarPhysics C(Cars()[1].Fitted(Cars()[1].Usual), M); const int At = int(Share * double(M.Points().size())); C.PutAt(M.OnRoad(At, 1)); const auto T = Traffic::For(M, Rnd); T->Amount = Amount; AutoDrive A(At, 1, 1); const RoadLine* Line = nullptr; for (const RoadLine& L : M.Lines()) if (At >= L.From && At < L.From + L.Count) Line = &L;
		if (!Line) continue; double Sum[2] = {}, Most[2] = {}; size_t Cars_ = 0; constexpr int Steps = 120 * 40; std::vector<double> All;
		for (int K = 0; K < Steps; K++)
		{
			const Input In = A.Next(C, M, *Line); const auto T0 = Clock_::now(); C.Step(In); const auto T1 = Clock_::now(); T->Step(StepTime, C); const auto T2 = Clock_::now(); const double Ms[2] = {std::chrono::duration<double, std::milli>(T1 - T0).count(), std::chrono::duration<double, std::milli>(T2 - T1).count()};
			for (int Q = 0; Q < 2; Q++) { Sum[Q] += Ms[Q]; Most[Q] = std::max(Most[Q], Ms[Q]); } All.push_back(Ms[0] + Ms[1]); Cars_ = std::max(Cars_, T->List.size());
		}
		std::sort(All.begin(), All.end()); std::printf("point %d: car %.4f ms a step (most %.2f), traffic %.4f (most %.2f), slowest hundredth %.3f, %d cars; two steps a picture: %.2f ms\n", At, Sum[0] / Steps, Most[0], Sum[1] / Steps, Most[1], All[All.size() * 99 / 100], int(Cars_), 2 * (Sum[0] + Sum[1]) / Steps); Worst = std::max(Worst, (Sum[0] + Sum[1]) / Steps);
	}
	Must(Worst < .5, "the rules of the road take too long"); std::printf("%d checks, %d wrong\n", Checks, Wrong); return Wrong;
}
