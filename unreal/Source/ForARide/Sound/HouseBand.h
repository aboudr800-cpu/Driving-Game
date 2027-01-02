// The player's own music in the casino. Whoever pressed play last inside is the one everybody in the house hears; the car's music outside stays in the car until its owner presses play in here. The house's own band steps back while somebody's music is on. Plain C++, no Unreal; tested by unreal/Tests/Dash.cpp.
#pragma once
#include <algorithm>
#include <cmath>

namespace Ride
{
	class HouseBand
	{
	public:
		bool Mine() const { return bMine; } double House() const { return Level; } // House: how much is left of the house's own music, 0 to 1
		void Starts() { if (bIn) { bMine = true; Since = 0; } } // a song was chosen in here
		bool Brings(bool bPlays) { if (!bIn || bMine) return false; Starts(); return bPlays; } // the key for play. True: what plays in the car outside comes in and goes on, so it is not to be stopped
		// Once a picture. Theirs: a friend's music is on in here; bFirst: should both have begun at once, it is theirs that stays. True: one's own has to stop now.
		bool Step(bool bInside, bool bPlays, bool bTheirs, bool bFirst, double Dt)
		{
			const bool bNew = bTheirs && !bHeard, bLeft = bIn && !bInside; bHeard = bTheirs; bIn = bInside; Since += Dt; bool bStop = false;
			if (bMine && (bLeft || (bNew && (Since > Tie || bFirst)))) { bStop = bPlays; bMine = false; }
			const double To = bInside && ((bMine && bPlays) || bTheirs) ? Aside : 1; Level += (To - Level) * (1 - std::exp(-Dt * 2.5)); return bStop;
		}
		static constexpr double Aside = .22, Tie = 1.5; // Tie: seconds within which two count as having begun at once
	private:
		bool bIn = false, bMine = false, bHeard = false; double Level = 1, Since = 99;
	};
}
