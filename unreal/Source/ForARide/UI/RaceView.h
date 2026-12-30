// A race, over the picture: who asks, the count, places, gaps and the result; and the dark moment while the cars line up. Plain C++, drawn on a Sheet; the words come from Net/Race.
#pragma once
#include "UI/Sheet.h"

namespace Ride
{
	struct RaceWords;
	class RaceView
	{
	public:
		void Draw(Sheet& S, const RaceWords& W, double Dark, double Dt); // Dark: 0 to 1
		int Beep = 0; // for whoever makes the sounds: 1 a number of the count has just come, 2 Go; put it back to 0
	private:
		double Shown = 0, Pop = 0; std::string Big;
	};
}
