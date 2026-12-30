// Friends, over the picture: their names above their cars, a short list with how far away each is, and a word when somebody comes or goes. Plain C++, drawn on a Sheet.
#pragma once
#include "UI/Sheet.h"

namespace Ride
{
	struct CrewState
	{
		struct Tag { std::string Name; double X = 0, Y = 0, Far = 0; bool bTalks = false, bShown = false; uint32_t Paint = 0x888888; }; std::vector<Tag> Friends; // X, Y: where above their car, 0 to 1 of the picture; Far: metres; bShown: before the eyes
		bool bTags = true, bMiles = true, bTalking = false, bQuiet = false, bList = true; std::string Tip; // bTalking: one's own microphone is open; bQuiet: only the names, as in the photo view; bList: false while a race shows its own list there; Tip: something that has just happened, once
	};
	class CrewView { public: void Draw(Sheet& S, const CrewState& C, double Dt); static std::string Far(double Metres, bool bMiles); private: std::string Tip; double Left = 0, Mike = 0; };
}
