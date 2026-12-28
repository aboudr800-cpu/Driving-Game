// A careful driver that keeps to its lane: for the check of all roads (unreal/Tests/Tour.cpp) and for the test lap that measures the frame rate (key B in the game). And how smooth a run of frames was.
#pragma once
#include "CarPhysics.h"
#include "RideMap.h"

namespace Ride
{
	class AutoDrive
	{
	public:
		int At = 0, Way = 1, Lane = 1, Done = 0; double Fastest = 27; // the road point it is at, which way it goes, its lane counted from the middle, points covered, and m/s at most
		AutoDrive(int Point, int Direction, int Nr) : At(Point), Way(Direction), Lane(Nr) {}

		// What to do for the next twentieth of a second or less.
		Input Next(const CarPhysics& C, const RideMap& M, const RoadLine& Rd)
		{
			const auto& P = M.Points(); double Best = 1e9; int Close = At; for (int K = 0; K < 12; K++) { const int J = M.StepAlong(At, K * Way); const double D = std::hypot(P[size_t(J)].X - C.Pos.X, P[size_t(J)].Z - C.Pos.Z); if (D < Best) { Best = D; Close = J; } } // the nearest point of this road, a little further on than the last one
			int Moved = (Close - At) * Way; if (Rd.bLoop) Moved = (Moved % Rd.Count + Rd.Count) % Rd.Count; Done += Moved; At = Close;
			const double V = std::max(3.0, C.Speed()); const RoadPoint& T = P[size_t(M.StepAlong(At, Way * int((4 + V * .5) / double(Rd.Gap))))]; const double Out = double(Rd.Lanes[size_t(Lane - 1)]) * Way, Dx = T.X - T.Dz * Out - C.Pos.X, Dz = T.Z + T.Dx * Out - C.Pos.Z, Right = Dx * C.Right.X + Dz * C.Right.Z, Ahead = Dx * C.Fwd.X + Dz * C.Fwd.Z;
			double Turn = 0; for (int K = 0; K < int(60 / Rd.Gap); K += 2) { const RoadPoint &U = P[size_t(M.StepAlong(At, Way * K))], &W = P[size_t(M.StepAlong(At, Way * (K + 2)))]; const double Bend = std::abs(U.Dx * W.Dz - U.Dz * W.Dx) / (2 * Rd.Gap), Near = std::max(0.0, K * double(Rd.Gap) - 6), Fast = std::sqrt(4.2 / std::max(Bend, 1e-4)), May = std::sqrt(Fast * Fast + 2 * 4 * Near); Turn = K ? std::min(Turn, May) : May; }
			const double Want = std::min(Turn, Fastest); Input I; I.Steer = Clamp(std::atan2(Right, std::max(Ahead, .1)) * 2.6, -1, 1); I.Throttle = V < Want ? Clamp((Want - V) * .4, .2, 1) : 0; I.Brake = V > Want + .7 ? Clamp((V - Want) * .3, 0, 1) : 0; return I;
		}
	};

	// Frames a second: on average, in the slowest hundredth of all frames, and how many took longer than a sixtieth of a second.
	struct Smoothness { double Average = 0, Low = 0, Late = 0; };
	inline Smoothness Judge(std::vector<float> Seconds)
	{
		if (Seconds.empty()) return {};
		double Sum = 0, Slow = 0; size_t Late = 0; for (float S : Seconds) { Sum += double(S); Late += double(S) > 1 / 59.0; } std::sort(Seconds.begin(), Seconds.end(), [](float A, float B) { return A > B; });
		const size_t Few = std::max<size_t>(1, Seconds.size() / 100); for (size_t K = 0; K < Few; K++) Slow += double(Seconds[K]); return {double(Seconds.size()) / Sum, double(Few) / Slow, double(Late) / double(Seconds.size())};
	}
}
