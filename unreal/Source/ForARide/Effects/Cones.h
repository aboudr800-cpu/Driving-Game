// The traffic cones of the practice yard: they stand in a slalom and a circle, and fly and roll when a car hits them. The browser game's src/effects.js. Plain C++, no Unreal; tested by unreal/Tests/Effects.cpp.
#pragma once
#include <cstdint>
#include <functional>
#include <vector>
#include "Driving/CarPhysics.h"

namespace Ride
{
	struct ConePoint { Vec At, Normal; double U = 0, V = 0; int Part = 0; }; struct ConeMesh { std::vector<ConePoint> Points; std::vector<int> Corners; }; // Part: 0 orange, 1 the white band, 2 the foot of black rubber. Corners: counter-clockwise from outside, in the game's right-handed world
	ConeMesh MakeCone(int Round = 40);
	class YardCones
	{
	public:
		struct One { Vec Home, At, Vel, Spin; Quat Turn; bool bLoose = false, bHit = false; }; std::vector<One> All; void Open(const Vec& Yard); void Reset();
		double Step(double Dt, const std::vector<const CarPhysics*>& Cars, const std::function<double(double X, double Z)>& Height); // how fast the car was that has just hit one, 0 for none: the thump one hears
	private:
		double Random() { Seed = Seed * 1664525u + 1013904223u; return Seed / 4294967296.; } uint32_t Seed = 3;
	};
}
