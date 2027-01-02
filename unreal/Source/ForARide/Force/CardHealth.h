#pragma once
// What an NVIDIA card says about itself, through the library its driver brings along: does it run slower than it could, and why? Other cards: false, and all stays 0. May take a few milliseconds: not on the game's own thread. Plain C++ and Windows.
namespace Ride
{
	struct CardState { double Clock = 0, MostClock = 0, Heat = 0, Watts = 0; bool bHot = false, bPower = false; }; // megahertz now and at most, degrees, watts; held back by heat or by power. Clock 0: nobody knows
	bool CardHealth(CardState& Is);
}
