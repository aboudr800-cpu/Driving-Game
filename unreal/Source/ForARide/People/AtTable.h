// People at a table of the casino: whoever sits there, and the dealer who stands behind it and reaches for the cards. In the body's own measure, as People/Rig: x right, y up, z back, feet at 0. Plain C++, no Unreal; tested by unreal/Tests/House.cpp.
#pragma once
#include <vector>
#include "People/Rig.h"

namespace Ride
{
	void SitAt(Poser& P, double Time, double Down = 1);                     // on a chair .70 m high, its middle under them, feet on its rail, the forearms on the edge of a table .92 m high. Down: 0 standing in front of it, 1 seated
	class Croupier // one hand goes where the cards and chips go, the other stays by the table
	{
	public:
		void Go(const Vec& There) { if (Todo.size() < 5) Todo.push_back(There); } void Step(double Dt); void Pose(Poser& P, double Time, const Vec& Look) const; double Out() const { return On; } // There: in the body's own measure
	private:
		std::vector<Vec> Todo; Vec At{.16, .96, -.38}, From = At, To = At; double T = 1, On = 0, Rests = 9;
	};
}
