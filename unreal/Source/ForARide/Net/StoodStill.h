#pragma once
#include <string>

namespace Ride
{
	// Something a player turns and turns, like the color of a car. Friends are told once it has stood still for a moment, or now and then while it goes on and on: every word of it has each of their computers dress a car anew.
	struct StoodStill
	{
		static constexpr double Calm = .6, Most = 4; // seconds
		std::string Said, Next; double Since = 0, First = 0; bool bAny = false, bWaits = false;
		bool Take(const std::string& Is, double Now) // true when Said has just become something new
		{
			if (bAny && Is == Said) { bWaits = false; return false; }
			if (bAny) { if (!bWaits) { bWaits = true; First = Since = Now; Next = Is; } else if (Is != Next) { Next = Is; Since = Now; } if (Now - Since < Calm && Now - First < Most) return false; }
			Said = Is; bAny = true; bWaits = false; return true;
		}
	};
}
