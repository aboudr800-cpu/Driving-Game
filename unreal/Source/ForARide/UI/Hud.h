// What lies over the picture: the gauge after the player's own drawing (src/gauge.js, shape for shape), the map and a few words of help. Plain C++, tested by unreal/Tests/Hud.cpp.
// It never covers more than it must: the map comes when a road branches off or on asking, help goes after a few seconds, and the photo view shows nothing at all.
#pragma once
#include "../Driving/RideMap.h"
#include "Menu.h"

namespace Ride
{
	struct HudMate { double X = 0, Z = 0, Yaw = 0; uint32_t Paint = 0x2f9bff; }; // a friend on the small map, in the colour of their car
	struct HudState { double Rpm = 0, Redline = 7000, Speed = 0, Fuel = 1, X = 0, Z = 0, Yaw = 0, Time = 0; int Gear = 1; bool bManual = false, bInside = false, bPad = false; std::string Id, Pace; /* Pace: the small line about the frame rate */ std::vector<std::array<double, 2>> Police; std::vector<HudMate> Mates; bool bFinish = false; double Fx = 0, Fz = 0; }; // Speed in m/s, Time seconds since the drive began

	class RoadMap // the roads as lines, and where they meet
	{
	public:
		explicit RoadMap(const RideMap& Map); double ToMeeting(double X, double Z) const; // metres to the closest place where a road joins another, or ends
		void Draw(Sheet& S, Spot2 Mid, double Radius, double Metres, const HudState& H) const;
	private:
		const RideMap& Map; std::vector<Spot2> Meetings;
	};

	class Hud
	{
	public:
		void Draw(Sheet& S, const HudState& H, const Choices& C, const RoadMap* Roads, double Dt);
		static void Gauge(Sheet& S, double X, double Y, double Scale, const HudState& H, Units U); // X, Y: its lower right corner; at Scale 1 it is 1430 by 670
		double MapShown = 0;
	private:
		double Rpm_ = -1, Speed_ = 0; Reading Says_; // what the gauge shows: the needle has a little weight, as a real one, and does not shiver with every slip of the tires
	};
}
