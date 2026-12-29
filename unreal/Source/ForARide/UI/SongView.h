// The card that comes up when a song starts, stops or gets louder: what is playing, small and low on the left, gone again after a few seconds. Plain C++; painted by unreal/Tests/Hud.cpp.
#pragma once
#include "UI/Sheet.h"

namespace Ride
{
	class SongView
	{
	public:
		void Song(const std::string& Title, const std::string& Artist, bool bPlays) { Name = Title; By = Artist; bOn = bPlays; Left = 5; bLoud = false; } void Loud(double Volume) { Level = Volume; bLoud = true; Left = Left > 2.2 ? Left : 2.2; } // Volume: 0 to 1.5
		void Draw(Sheet& S, double Dt);
	private:
		std::string Name, By; bool bOn = false, bLoud = false; double Left = 0, In = 0, Time = 0, Level = .6, Shown = .6;
	};
}
