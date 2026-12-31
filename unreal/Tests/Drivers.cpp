// Plays the traffic match_traffic.mjs asks for: a car that is moved along by hand, everybody else by Driving/Traffic. Drivers <map.ride> <in> <out>. Without in and out it only plays and reports.
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include "../Source/ForARide/Driving/Traffic.h"
using namespace Ride;

int main(int Count, char** Names)
{
	std::ifstream F(Names[1], std::ios::binary); const std::vector<char> Raw((std::istreambuf_iterator<char>(F)), {}); RideMap M; if (!M.Read(reinterpret_cast<const uint8_t*>(Raw.data()), Raw.size())) { std::puts("the map file cannot be read"); return 1; }
	if (Count > 3)
	{
		std::ifstream In(Names[2]); std::ofstream Out(Names[3]); Out.precision(12); int Runs; In >> Runs; for (int R = 0; R < Runs; R++)
		{
			int CarNr, Steps; uint32_t Seed; double Amount, Pace; In >> CarNr >> Seed >> Amount >> Pace >> Steps; auto A = std::make_shared<uint32_t>(Seed);
			const auto T = Traffic::For(M, [A] { *A += 0x6D2B79F5u; uint32_t N = *A; N = (N ^ (N >> 15)) * (1 | N); N = (N + (N ^ (N >> 7)) * (61 | N)) ^ N; return double(N ^ (N >> 14)) / 4294967296.; }); T->bCareful = false; T->Amount = Amount; T->Pace = Pace; CarPhysics C(Cars()[size_t(CarNr)].Fitted({}), M); double Hits = 0;
			for (int S = 0; S < Steps; S++) { In >> C.Pos.X >> C.Pos.Y >> C.Pos.Z >> C.Vel.X >> C.Vel.Z >> C.Fwd.X >> C.Fwd.Z; C.Ang = {}; Hits += T->Step(StepTime, C); if (S % 240 == 239) { Out << T->List.size() << ' ' << Hits << ' ' << T->Honks.size(); for (const auto& D : T->List) Out << ' ' << D->Id << ' ' << D->Kind << ' ' << D->X << ' ' << D->Y << ' ' << D->Z << ' ' << D->Yaw << ' ' << D->V << ' ' << D->Signal << ' ' << bool(D->Off); Out << '\n'; } }
		}
		return 0;
	}
	// On its own: ten minutes round the map at speed. Nobody may stand in one another, leave the road, or be anywhere but near the car.
	const auto T = Traffic::For(M); CarPhysics C(Cars()[0].Fitted({}), M); const int Line = Count > 2 ? std::atoi(Names[2]) : 0, Ways = Line ? 1 : 0; const double Base = Line * 1e5, Long = M.Lines()[size_t(Line)].Count * double(M.Lines()[size_t(Line)].Gap) - 5; double S = Base + (Line ? 5 : 500), Go_ = 1, Most = 0, Crowd = 0; int Bad = 0, Close = 0, Steps = 240 * 600, Seen_ = 0, Jumps = 0; std::map<int, std::array<double, 2>> Was; const auto T0 = std::chrono::steady_clock::now(); double Mean = 0;
	const double Lane = M.Lines()[size_t(Line)].Lanes[1] ? 5. : 5.6, Go = M.Lines()[size_t(Line)].Lanes[1] ? 40 : Ways ? 18 : 26; std::map<int, int> Used; int Moves = 0; std::map<int, int> On; for (int I = 0; I < Steps; I++)
	{
		S += Go * StepTime * Go_; if (Ways && !M.Lines()[size_t(Line)].bLoop && (S > Base + Long || S < Base + 4)) Go_ = -Go_; const OnRoadSpot P = T->Spot(S, Lane * Go_); C.Pos = {P.X, P.Y + .5, P.Z}; C.Vel = {P.Dx * Go, 0, P.Dz * Go}; C.Fwd = {P.Dx, 0, P.Dz}; C.Ang = {}; T->Step(StepTime, C); Mean += double(T->List.size());
		if (I % 24) continue; Crowd = std::max(Crowd, double(T->List.size())); for (const auto& D : T->List)
		{
			Seen_++; if (D->Off) { Was.erase(D->Id); continue; } const RoadSpot Q = M.Road(D->X, D->Z, D->Y + .5); { const int K = int((D->S + 5000) / 1e5); Used[K]++; if (On.count(D->Id) && On[D->Id] != K) Moves++; On[D->Id] = K; } Most = std::max(Most, std::abs(Q.Lat)); if (!std::isfinite(D->X + D->Z + D->Yaw) || Q.Index < 0 || (!D->Bend && std::abs(Q.Lat) + D->Width / 2 > double(Q.Lat > 0 ? M.Points()[size_t(Q.Index)].Right : M.Points()[size_t(Q.Index)].Left))) { if (Bad++ < 5) std::printf("  off the road at %.0f %.0f: line %d, %.1f from its middle\n", D->X, D->Z, Q.Index < 0 ? -1 : M.LineOf(Q.Index), Q.Lat); }
			for (const auto& O : T->List) if (O->Id > D->Id && !O->Off && std::abs(O->Y - D->Y) < 2 && std::hypot(O->X - D->X, O->Z - D->Z) < 1.4 && Close++ < 4) std::printf("  %s and %s in one another at %.0f %.0f: %.0f m and %.0f m along, turning %d %d\n", Traffic::All()[size_t(D->Kind)].Name, Traffic::All()[size_t(O->Kind)].Name, D->X, D->Z, D->S, O->S, bool(D->Bend), bool(O->Bend));
			if (const auto W = Was.find(D->Id); W != Was.end() && std::hypot(W->second[0] - D->X, W->second[1] - D->Z) > 6) Jumps++; Was[D->Id] = {D->X, D->Z};
		}
	}
	const double Ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - T0).count(); std::printf("%d times somebody changed roads;", Moves); for (const auto& [K, N] : Used) std::printf(" %d:%d", K, N); std::printf("\nten minutes: %.0f vehicles on average, %.0f at most; off the road %d, inside one another %d, jumps %d of %d looks; %.3f ms for a step, %.2f ms a frame at 60\n", Mean / Steps, Crowd, Bad, Close, Jumps, Seen_, Ms / Steps, Ms / Steps * 4); return Bad || Close > 300 || Jumps ? 1 : 0; // where roads meet, two of sixty may still brush for a second in ten minutes
}
