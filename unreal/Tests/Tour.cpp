// Drives every lane of every road of a map from one end to the other, both ways, with a careful driver, and says where that goes wrong.  tour <map.ride> [car]
#include <cstdio>
#include <fstream>
#include <iterator>
#include "../Source/ForARide/Driving/CarPhysics.h"
#include "../Source/ForARide/Driving/RideMap.h"
using namespace Ride;

int main(int Count, char** Names)
{
	if (Count < 2) return 2;
	std::ifstream F(Names[1], std::ios::binary); const std::vector<char> Raw((std::istreambuf_iterator<char>(F)), {}); RideMap M; if (!M.Read(reinterpret_cast<const uint8_t*>(Raw.data()), Raw.size())) { std::puts("the map file cannot be read"); return 1; }
	const CarSpec* Car = FindCar(Count > 2 ? Names[2] : "gt2rs"); if (!Car) return 2;
	int Bad = 0, Trips = 0; const auto& P = M.Points();
	for (size_t L = 0; L < M.Lines().size(); L++) for (int Nr = 1; Nr <= 4; Nr++) if (M.Lines()[L].Lanes[size_t(Nr - 1)] > 0) for (int Way : {1, -1})
	{
		const RoadLine& Rd = M.Lines()[L]; const int First = Way > 0 ? Rd.From + 6 : Rd.From + Rd.Count - 7, Goal = Rd.Count - (Rd.bLoop ? 4 : 16); CarPhysics C(Car->Fitted({}), M); C.PutAt(M.OnRoad(First, Way * Nr)); Trips++; Input I; int At = First, Done = 0; double Time = 0, Slow = 0, Off = 0, Worst = 0, Air = 0, Most = 0, Hits = 0; bool bStuck = false;
		while (Done < Goal && !bStuck)
		{
			// The nearest point of this road, a little further on than the last one.
			double Best = 1e9; int Next = At; for (int K = 0; K < 12; K++) { const int J = M.StepAlong(At, K * Way); const double D = std::hypot(P[size_t(J)].X - C.Pos.X, P[size_t(J)].Z - C.Pos.Z); if (D < Best) { Best = D; Next = J; } }
			int Moved = (Next - At) * Way; if (Rd.bLoop) Moved = (Moved % Rd.Count + Rd.Count) % Rd.Count; Done += Moved; At = Next;
			const double V = std::max(3.0, C.Speed()); const int A = M.StepAlong(At, Way * int((4 + V * .5) / Rd.Gap)); const RoadPoint& T = P[size_t(A)]; const double Lane = double(Rd.Lanes[size_t(Nr - 1)]) * Way, Dx = T.X - T.Dz * Lane - C.Pos.X, Dz = T.Z + T.Dx * Lane - C.Pos.Z, Right = Dx * C.Right.X + Dz * C.Right.Z, Ahead = Dx * C.Fwd.X + Dz * C.Fwd.Z;
			double Turn = 0; for (int K = 0; K < int(60 / Rd.Gap); K += 2) { const RoadPoint &U = P[size_t(M.StepAlong(At, Way * K))], &W = P[size_t(M.StepAlong(At, Way * (K + 2)))]; const double Bend = std::abs(U.Dx * W.Dz - U.Dz * W.Dx) / (2 * Rd.Gap), Near = std::max(0.0, K * double(Rd.Gap) - 6); const double Fast = std::sqrt(4.2 / std::max(Bend, 1e-4)); const double May = std::sqrt(Fast * Fast + 2 * 4 * Near); Turn = K ? std::min(Turn, May) : May; }
			const double Want = std::min(Turn, 27.0); I.Steer = Clamp(std::atan2(Right, std::max(Ahead, .1)) * 2.6, -1, 1); I.Throttle = V < Want ? Clamp((Want - V) * .4, .2, 1) : 0; I.Brake = V > Want + .7 ? Clamp((V - Want) * .3, 0, 1) : 0;
			for (int K = 0; K < 12; K++) { C.Step(I); if (!C.GroundedWheels) Air += StepTime; } Time += 12 * StepTime;
			const RoadSpot R = M.Road(C.Pos.X, C.Pos.Z); const double Out = R.Index < 0 ? 99 : std::abs(R.Lat) - P[size_t(R.Index)].Half; if (Out > 0) Off += 12 * StepTime; Worst = std::max(Worst, Out); Most = std::max(Most, C.Speed()); if (C.Hit > 1) { Hits++; if (Hits < 3) std::printf("   touches the barrier at %.0f, %.0f, %.1f m/s\n", C.Pos.X, C.Pos.Z, C.Hit); } C.Hit = 0;
			Slow = C.Speed() < 1 ? Slow + 12 * StepTime : 0; if (Slow > 6 || Time > 3000) { bStuck = true; std::printf("   stuck at %.0f, %.0f, %.0f m along\n", C.Pos.X, C.Pos.Z, Done * double(Rd.Gap)); }
		}
		std::printf("road %zu lane %d %s: %.1f mi in %.1f min, top %.0f mph, off the asphalt %.1f s, wheels in the air %.2f s, barrier touches %.0f%s\n", L, Nr, Way > 0 ? "out " : "back", Done * double(Rd.Gap) / 1609.3, Time / 60, Most * 2.237, Off, Air, Hits, bStuck ? "  STUCK" : ""); if (bStuck || Hits > 0 || Off > 3) Bad++;
	}
	std::printf("%s: %d of %d trips went wrong\n", Car->Name.c_str(), Bad, Trips); return Bad ? 1 : 0;
}
