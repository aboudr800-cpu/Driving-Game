// What each update brought, for the pop-up a player sees once after it: everything they have not read yet. Config/News.txt holds it, newest first; whoever publishes an update puts a new part on top. Plain C++, no Unreal; tested by unreal/Tests/Hud.cpp. The browser game's src/changes.js and fresh.js.
#pragma once
#include <string>
#include <utility>
#include <vector>
#include "UI/Sheet.h"

namespace Ride
{
	struct Update { std::string Id; std::vector<std::pair<std::string, std::string>> Items; }; std::vector<Update> ReadNews(const std::string& File); // Items: a heading and what it says
	class NewsView
	{
	public:
		void Open(const std::vector<Update>& All, const std::string& Read, bool bPlayed); bool bOpen = false; double Shown = 0; void Page(int By); void Draw(Sheet& S, bool bPad, double Dt); // Read: the last update they read about; bPlayed: they have played before. Somebody new is told nothing
	private:
		std::vector<std::pair<std::string, std::string>> Items; int From = 0, Fits = 4;
	};
}
