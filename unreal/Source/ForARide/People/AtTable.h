// People at a table of the casino: whoever sits there, and the dealer who stands behind it and reaches for the cards. In the body's own measure, as People/Rig: x right, y up, z back, feet at 0. Plain C++, no Unreal; tested by unreal/Tests/House.cpp.
#pragma once
#include <vector>
#include "Foot/Habits.h"
#include "People/Rig.h"

namespace Ride
{
	void SitAt(Poser& P, double Time, double Down = 1);                     // on a chair .70 m high, its middle under them, feet on its rail, the forearms on the edge of a table .92 m high. Down: 0 standing in front of it, 1 seated
	enum class InRoom : uint8_t { Stands, Glass, Slot, Low, Tray, Walks, Dice, Guard };        // the first six as Net/Crowd has them; Dice: at the rail of the craps table; Guard: hands folded before them
	Frame3 PoseIn(Poser& P, InRoom How, const Gait& G, double Down, double Time, double Cheer, const Vec& Look); // Down: seated, 0 to 1; Cheer: 0 to 1, clapping for somebody who has won, or the waiter's other hand held out with what he brings; Look: a place in the body's own measure. Returns where the glass stands in the hand, or the tray on it
	Frame3 Offered(const Poser& P); // where a glass stands in the waiter's right hand
	class Croupier // one hand goes where the cards and chips go, the other stays by the table
	{
	public:
		void Go(const Vec& There) { if (Todo.size() < 5) Todo.push_back(There); } void Step(double Dt); void Pose(Poser& P, double Time, const Vec& Look) const; double Out() const { return On; } bool bRail = false; /* a wall before the table, as at the dice: the hands lie on it and reach over it */ // There: in the body's own measure
	private:
		std::vector<Vec> Todo; Vec At{.16, .96, -.38}, From = At, To = At; double T = 1, On = 0, Rests = 9;
	};
}
