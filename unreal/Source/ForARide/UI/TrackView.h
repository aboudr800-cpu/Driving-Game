// The race park over the picture: the lap one is on, the start lights and the time slip of the strip, and the board of the fastest, which also hangs at the circuit and is the menu's page Times. Plain C++, drawn on a Sheet; painted by unreal/Tests/Hud.cpp. The clocks are in Race/Laps.
#pragma once
#include "UI/Sheet.h"
#include "Race/Laps.h"

namespace Ride
{
	class TrackView
	{
	public:
		void Draw(Sheet& S, const TrackDay& Day, const Records& Board, const std::string& Who, bool bKm, double Dt, bool bRace = false); // bRace: a race has its own words where the lap and the start lights would stand. Who: the player's own lines stand out
		static void Fastest(Sheet& S, const Records& Board, Records::Of What, const std::string& Who, double X, double Y, double W, double H, double U, bool bKm, int Rows); // a list of the fastest; U: how large everything is, as a hundredth of the picture's height is on a screen
		static void Hoarding(Sheet& S, const Records& Board, bool bKm); // the big board at the circuit, both lists side by side
		static void Timing(Sheet& S, const TimeSlip* Slip, bool bKm); // the board over a lane's end: its time and speed, or whose strip it is
		void Page(Sheet& S, const Records& Board, const std::string& Who, bool bKm, double Since);
	private:
		void Lap(Sheet& S, const LapClock& L, double In); void Strip(Sheet& S, const TrackDay& D, bool bKm, double In); double LapIn = 0, RunIn = 0, NewsIn = 0, ListIn = 0;
	};
}
