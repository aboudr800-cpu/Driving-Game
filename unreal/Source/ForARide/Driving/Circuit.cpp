#include "Circuit.h"
#include <algorithm>
#include <cmath>
#include "RideMap.h"

namespace Ride
{
	double KerbRise(double Out, double Along)
	{
		if (Out <= 0 || Out >= KerbWide) return 0;
		const double Up = std::min(1.0, Out / .45), Down = std::min(1.0, (KerbWide - Out) / .12); return (KerbHigh * Up * Up * (3 - 2 * Up) + .006 * Up * std::sin(Along * 2 * Pi / .8)) * Down; // teeth, to be felt in the wheel
	}

	std::vector<TrackSpot> TrackOf(const std::vector<RoadPoint>& Points, int From, int Count, double Gap, const std::vector<bool>& Open)
	{
		const int N = Count; std::vector<TrackSpot> T(static_cast<size_t>(N)); const auto At = [&](int I) -> const RoadPoint& { return Points[size_t(From + (I % N + N) % N)]; }; const auto Wrap = [N](int I) { return size_t((I % N + N) % N); };
		// The line that bends least: every point is pulled to where its four neighbours want it, first a few points far apart, then more.
		std::vector<double> Lat(static_cast<size_t>(N), 0.0);
		for (const int Step : {16, 8, 4, 2})
		{
			const int M = N / Step; std::vector<double> E(static_cast<size_t>(M)); const auto Of = [&](int K) { return int((long long)((K % M + M) % M) * N / M); }; for (int K = 0; K < M; K++) E[size_t(K)] = Lat[size_t(Of(K))];
			const auto Px = [&](int K) { const RoadPoint& P = At(Of(K)); return P.X - P.Dz * E[size_t((K % M + M) % M)]; }; const auto Pz = [&](int K) { const RoadPoint& P = At(Of(K)); return P.Z + P.Dx * E[size_t((K % M + M) % M)]; };
			for (int Round = 0; Round < 500; Round++) for (int K = 0; K < M; K++)
			{
				const RoadPoint& P = At(Of(K)); const double Most = P.Half - 1.0, X = (-Px(K - 2) + 4 * Px(K - 1) + 4 * Px(K + 1) - Px(K + 2)) / 6, Z = (-Pz(K - 2) + 4 * Pz(K - 1) + 4 * Pz(K + 1) - Pz(K + 2)) / 6; E[size_t(K)] = std::clamp((X - P.X) * -P.Dz + (Z - P.Z) * P.Dx, -Most, Most);
			}
			for (int K = 0; K < M; K++) { const int A = Of(K), B = K + 1 < M ? Of(K + 1) : N; for (int I = A; I < B; I++) { const double F = double(I - A) / (B - A); Lat[size_t(I)] = E[size_t(K)] * (1 - F) + E[size_t((K + 1) % M)] * F; } }
		}
		const auto Blur = [&](std::vector<double>& V, int Wide) { for (int Pass = 0; Pass < 2; Pass++) { std::vector<double> W(V.size()); for (int I = 0; I < N; I++) { double Sum = 0; for (int K = -Wide; K <= Wide; K++) Sum += V[Wrap(I + K)]; W[size_t(I)] = Sum / (2 * Wide + 1); } V = std::move(W); } };
		Blur(Lat, 2);
		// How fast: what the bend allows, then backwards what the brakes allow, then forwards what the engine gives.
		std::vector<double> V(static_cast<size_t>(N)), Turn(static_cast<size_t>(N)), Slow(static_cast<size_t>(N)); const auto Px = [&](int I) { const RoadPoint& P = At(I); return P.X - P.Dz * Lat[Wrap(I)]; }; const auto Pz = [&](int I) { const RoadPoint& P = At(I); return P.Z + P.Dx * Lat[Wrap(I)]; };
		for (int I = 0; I < N; I++) { const double Ax = Px(I) - Px(I - 4), Az = Pz(I) - Pz(I - 4), Bx = Px(I + 4) - Px(I), Bz = Pz(I + 4) - Pz(I); Turn[size_t(I)] = (Ax * Bz - Az * Bx) / (std::hypot(Ax, Az) * std::hypot(Bx, Bz) * Gap * 4); }
		Blur(Turn, 3);
		for (int I = 0; I < N; I++) V[size_t(I)] = std::min(78.0, std::sqrt(13.5 / std::max(std::abs(Turn[size_t(I)]), 1e-5)));
		for (int I = 2 * N; I-- > 0;) V[Wrap(I)] = std::min(V[Wrap(I)], std::sqrt(V[Wrap(I + 1)] * V[Wrap(I + 1)] + 2 * 10.5 * Gap));
		for (int I = 0; I < 2 * N; I++) V[Wrap(I)] = std::min(V[Wrap(I)], std::sqrt(V[Wrap(I - 1)] * V[Wrap(I - 1)] + 2 * std::clamp(330 / V[Wrap(I - 1)], 1.5, 8.0) * Gap));
		for (int I = 0; I < N; I++) Slow[size_t(I)] = std::clamp((V[Wrap(I - 1)] * V[Wrap(I - 1)] - V[Wrap(I + 1)] * V[Wrap(I + 1)]) / (4 * Gap) / 9.0, 0.0, 1.0);
		Blur(Slow, 4);

		std::array<std::vector<double>, 2> Kerb, Bed; for (int S = 0; S < 2; S++) { Kerb[size_t(S)].assign(static_cast<size_t>(N), 0); Bed[size_t(S)].assign(static_cast<size_t>(N), 0); }
		// A kerb wherever the line touches the edge in a bend, before it or after it; gravel on the outside, from where one turns in to well past the bend.
		std::vector<double> Way(static_cast<size_t>(N)); for (int I = 0; I < N; I++) { const RoadPoint &A = At(I - 6), &B = At(I + 6); Way[size_t(I)] = (A.Dx * B.Dz - A.Dz * B.Dx) / (12 * Gap); }
		for (int I = 0; I < N; I++)
		{
			double Bends = 0; for (int K = -28; K <= 22; K++) Bends = std::max(Bends, std::abs(Way[Wrap(I + K)])); // a bend up to so many points back or ahead
			for (int S = 0; S < 2; S++) { const double Z = S ? 1 : -1; if (Bends > .0045 && Z * Lat[size_t(I)] > At(I).Half - 2.1) for (int K = -4; K <= 4; K++) Kerb[size_t(S)][Wrap(I + K)] = 1; if (-Z * Way[size_t(I)] > .0045) for (int K = -8; K <= 20; K++) Bed[size_t(S)][Wrap(I + K)] = 1; }
		}
		for (int S = 0; S < 2; S++)
		{
			for (int I = 0; I < N; I++) if (!Open[size_t(I)]) for (int K = -3; K <= 3; K++) Kerb[size_t(S)][Wrap(I + K)] = Bed[size_t(S)][Wrap(I + K)] = 0;
			std::vector<double> Room(static_cast<size_t>(N)); for (int I = 0; I < N; I++) { double Least = 99; for (int K = -3; K <= 3; K++) { const RoadPoint& P = At(I + K); Least = std::min(Least, double(S ? P.Right : P.Left)); } Room[size_t(I)] = Least - 1.9; if (Room[size_t(I)] - At(I).Half - BedFrom < 3) Bed[size_t(S)][size_t(I)] = 0; }
			Blur(Bed[size_t(S)], 6); for (int I = 0; I < N; I++) { double K = 0; for (int J = -1; J <= 1; J++) K += Kerb[size_t(S)][Wrap(I + J)] / 3; T[size_t(I)].Kerb[size_t(S)] = float(K); T[size_t(I)].Bed[size_t(S)] = float(Bed[size_t(S)][size_t(I)] < .03 ? 0 : std::min(1.0, Bed[size_t(S)][size_t(I)] * 1.25)); T[size_t(I)].Far[size_t(S)] = float(Room[size_t(I)]); }
		}
		for (int I = 0; I < N; I++)
		{
			TrackSpot& Q = T[size_t(I)]; Q.Line = float(Lat[size_t(I)]); Q.Pace = float(V[size_t(I)]); Q.Brakes = float(Slow[size_t(I)]); const double Leans = std::min(1.0, V[size_t(I)] * V[size_t(I)] * std::abs(Turn[size_t(I)]) / 13.5);
			Q.Rubber = float(std::min(1.0, .30 + .30 * Leans + .50 * Slow[size_t(I)]));
		}
		return T;
	}
}
