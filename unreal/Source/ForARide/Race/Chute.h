// The parachute of a car with big slicks: thrown from its pack, blown open in half a second, hanging behind the car on its line, swinging a little, and pulling hard while the car is fast. When there is no wind left in it, it sinks to the road and is packed again. The same sums run for the player, for strangers, and for friends' cars, where only the picture of it is wanted.
// Plain C++, no Unreal; tested by unreal/Tests/Chute.cpp. Game/RideChute draws it.
#pragma once
#include <cstdint>
#include "Driving/CarPhysics.h"

namespace Ride
{
	bool HasChute(const CarSpec& S); double TailOf(const CarSpec& S); // big slicks bring one; metres from the middle between the axles back to the end of the car

	class Parachute
	{
	public:
		static constexpr double Line = 3.4, Cords = 4.2, Area = 5.6, Radius = 1.75; // metres from the pack to where the cords meet, and on to the edge of the cloth; what it holds back when full, m2 with its drag in it; how wide it is then
		enum class Is : uint8_t { Packed, Thrown, Filling, Full, Falling }; Is Now = Is::Packed; bool Out() const { return Now != Is::Packed; } bool Throw(double Speed); void Cut(); // Throw: true if it goes; not below 25 mph. Cut: the wind goes out of it, as when the lever is let go
		void Step(double Dt, const CarPhysics& C, double Ground); // Ground: how high the road is there. Afterwards Pull is what the car feels, in newtons, at Hook
		Vec Hook, Pull, Way{0, 0, 1}; double Open = 0, Breath = 0, Age = 0, Far = 0, Low = 0; int Heard = 0; // Way: from the pack to the canopy; Open: 0 a bundle, 1 full, a little more for a moment; Breath: how it pulses; Far: how much of the line is out, 0 to 1; Low: how far it has sunk to the road, 0 to 1; Heard: 1 the pack has opened, 2 it has blown open, for whoever makes the sounds; put it back to 0
	private:
		double Calm = 0, Swing = 0; Vec Was;
	};
}
