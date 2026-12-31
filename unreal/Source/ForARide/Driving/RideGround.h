// What the driving model asks of the world. The forest road, the canyon and the highway each answer it in their own way.
#pragma once
#include <limits>
#include <optional>
#include <vector>
#include "RideMath.h"

namespace Ride
{
	constexpr double Rail = 15.6, Median = .36; // the highway's barriers, metres from the centre line

	struct Surface { double Height = 0; bool bPaved = true; double Loose = 0; }; // Loose: 1 in a bed of gravel, which holds a car back
	struct RoadSpot { double Lat = std::numeric_limits<double>::infinity(); int Index = -1; double T = 0, Dx = 0, Dz = 0, Height = 0, Bank = 0, Past = 0; };
	struct Barrier { double Depth = 0, Nx = 0, Nz = 0; };      // how deep a point is in it, and the way out
	struct Post { double X = 0, Z = 0, Radius = 0; };           // the end of a barrier
	struct Solid { double X = 0, Z = 0, Ux = 1, Uz = 0, A = 0, B = 0; }; // a pillar, a pump or a wall: its middle, its long axis, half its length and half its depth
	struct Place { double X = 0, Z = 0, Yaw = 0; };

	constexpr double Anywhere = std::numeric_limits<double>::infinity(); // the height of someone who may be on the uppermost of two roads

	// Y is the height of whoever asks: under a bridge it is the road below that counts.
	class Ground
	{
	public:
		virtual ~Ground() = default;
		virtual Surface Sample(double X, double Z, double Y = Anywhere) const = 0;
		virtual Vec Normal(double X, double Z, double Y = Anywhere) const = 0;
		virtual double Slick() const { return 1; }              // 1 dry, less in the wet
		virtual double Sticky(double, double) const { return 0; } // rubber and glue on a drag strip: 0 none, 1 as at a big race
		virtual RoadSpot Road(double, double, double = Anywhere) const { return {}; }
		virtual std::optional<int> Side(double, double, double = Anywhere) const { return std::nullopt; }
		// True when a car this long, this far from the middle of the road, cannot be touching a barrier.
		virtual bool Clear(const RoadSpot&, double Out, double Reach) const { return Out > Median + Reach && Out < Rail - Reach; }
		virtual Barrier RailAt(double, double, std::optional<int>, double = Anywhere) const { return {}; }
		virtual std::optional<Post> Stub(double, double, double = Anywhere) const { return std::nullopt; }
		virtual bool Solids(double, double, double, std::vector<Solid>&, double = Anywhere) const { return false; } // false when this world has none at all
		virtual Place Spawn() const { return {}; }
		virtual Place Spawn(const RoadSpot&) const { return Spawn(); }
	};
}
