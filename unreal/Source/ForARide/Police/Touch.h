// Two cars that are both really driven, a player's and a police car's, running into each other: both are moved, and both turn. The browser game's src/police/touch.js.
#pragma once
#include "../Driving/CarPhysics.h"

namespace Ride
{
	// A car seen from above: its outline where it stands, without asking for memory.
	struct Shape { std::array<Pair, 64> P; int N = 0; double X = 0, Z = 0, Reach = 0; void Put(const std::vector<Pair>& Hull, double AtX, double AtZ, double Yaw, double Hw, double Hl); void Put(const CarPhysics& Car); void Move(double Dx, double Dz); };
	struct Overlapping { bool bHit = false; double Depth = 0, Nx = 0, Nz = 0, X = 0, Z = 0; }; // which way: from A to B
	Overlapping Overlap(const Shape& A, const Shape& B);
	double Collide(CarPhysics& A, CarPhysics& B); // how hard they met, in metres per second, or 0
}
