// The people in the casino who are not friends: guests who play the slot machines, stand about with a glass, sit in the lounge and walk from one to the other, and the waiter with his tray.
// Where everybody is follows from the time of day alone, so every friend sees the same and nothing goes over the line. What each does is in tools/unreal/casino/room.json. Plain C++, no Unreal; tested by unreal/Tests/House.cpp.
#pragma once
#include "Casino/Slots.h"
#include "Net/House.h"

namespace Ride::Casino
{
	enum class Doing_ : uint8_t { Stands, Glass, Slot, Low, Tray, Walks }; // Glass: standing with a drink; Low: in an armchair; Tray: the waiter, wherever he is
	struct Guest { Vec At; double Yaw = 0; Doing_ Is = Doing_::Stands; double Speed = 0, Phase = 0, Down = 0; int Machine = -1; bool bWaiter = false; double For = 0; }; // At: on the floor, in the house's measure. Phase: steps, as Foot/Walker's; Down: 0 standing, 1 seated; For: seconds at this place
	class Crowd
	{
	public:
		explicit Crowd(const House& Of); size_t Count() const { return All.size(); } bool Good() const { return !bLost; } Guest At(size_t K, double Time) const { Guest G = Flat(K, Time); G.At.Y = In->FloorAt(G.At.X, G.At.Z); return G; } double Round(size_t K) const { return All[K].Long; } // Time: seconds, the same for everybody; Good: every way was found
		static double Reels(int Machine, double For, Stop3& Was, Stop3& Stop); // what a guest's machine shows: a new spin every few seconds. Returns seconds since its button
	private:
		const House* In; Guest Flat(size_t K, double Time) const; /* as if there were no steps; the house stays as long as its guests */
		struct Way { std::vector<Vec> P; std::vector<double> S, Side; double Long = 0; /* Side: every 20 cm, how far to the right there is room */ double Keep(double D) const; Vec Of(double D) const; }; struct Stop_ { HousePlan::Does Is; Vec Seat, Stand; double From = 0, Till = 0; Way Next; }; struct One { std::vector<Stop_> Stops; double Long = 0, Off = 0, Pace = 1.15; bool bWaiter = false; }; std::vector<One> All; bool bLost = false;
	};
}
