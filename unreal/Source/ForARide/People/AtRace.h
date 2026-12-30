// People who watch a race: in the stands, at the fence, at the pit wall. In the body's own measure, as People/Rig. A few held poses each, for models of them that do not move (World/RideCrowd bakes those), and the same ones alive for the nearest. Plain C++, no Unreal; tested by unreal/Tests/Stands.cpp.
#pragma once
#include "Foot/Habits.h"
#include "People/Rig.h"

namespace Ride
{
	enum class Watching : uint8_t { Sits, ClapsShut, ClapsOpen, Stands, ArmsUp, ArmsDown, Films, Works, Count };           // Sits to ClapsOpen: seated, on something .43 m high; the others on their feet. Clapping and waving are two poses each, which take turns
	inline bool Seated(Watching W) { return W <= Watching::ClapsOpen; } constexpr int Watchers = 16;                       // so many different people there are; tools/unreal/race_park.py, WHO, is the same number
	Frame3 PoseWatching(Poser& P, Watching How, double Time, bool bAlive, const Vec& Look);                              // Alive: hands beat and wave by themselves; otherwise the pose as it is held. Returns where the phone is while filming
}
