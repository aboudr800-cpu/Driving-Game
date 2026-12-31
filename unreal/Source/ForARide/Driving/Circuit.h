// What a race track has that a road has not: kerbs where the cars run to the edge, gravel on the outside of the bends, and rubber where everybody drives and brakes. All of it worked out from the road itself, so the wheels, the picture and the plants agree about it.
#pragma once
#include <array>
#include <vector>

namespace Ride
{
	struct RoadPoint;
	struct TrackSpot
	{
		float Line = 0, Pace = 0, Brakes = 0, Rubber = 0; // at this road point: the racing line, metres right of the middle, its speed in metres a second, how hard one brakes there, 0 to 1, how dark the road is
		std::array<float, 2> Kerb{}, Bed{}, Far{}; // left and right: 1 where there is a whole kerb, 1 where the gravel is at its widest, and how far from the middle the gravel ends
	};
	constexpr double KerbWide = 1.35, KerbHigh = .045, BedFrom = 3.4, BedHigh = .05, BedSinks = .03; // metres; the kerb begins where the asphalt ends, the gravel BedFrom outside of that
	double KerbRise(double Out, double Along); // how high a kerb is so many metres outside the asphalt
	// Open: false where another road or a yard is too near for kerbs and gravel.
	std::vector<TrackSpot> TrackOf(const std::vector<RoadPoint>& Points, int From, int Count, double Gap, const std::vector<bool>& Open);
}
