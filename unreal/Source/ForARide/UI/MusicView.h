// The page Music: the radio, the player's own MP3s and their YouTube links with what is in each playlist. For picking a song without sitting in the car: on foot, at home, in the casino. Plain C++; painted and worked by unreal/Tests/Hud.cpp. UI/Menu owns one; the music itself is Sound/Jukebox.
#pragma once
#include <functional>
#include "Sound/Jukebox.h"
#include "UI/Sheet.h"

namespace Ride
{
	class MusicView
	{
	public:
		Jukebox* Box = nullptr; std::function<std::string(const std::string& Tab)> Add; std::function<void()> Starts; bool bHouse = false; // Add: a link that was copied, or the folder for MP3s; what it says is shown. Starts: a song was chosen here. bHouse: in the casino, where everybody hears it
		static constexpr int Enter = 9, Drop = 8, Tabs = 100; // what a click means besides -1 and 1: Enter, take a link away, a tab by its number
		int Rows() const; void Take(int& Row, int By); void Draw(Sheet& S, int Row, double Dt, const std::function<void(double, double, double, double, int, int)>& Target);
	private:
		enum class Job : uint8_t { Tabs, Play, Volume, Shuffle, Add, Back, Song }; struct Line { Job Is; int Nr = 0; }; std::vector<Line> Lines() const; const Track* Opened() const; From Tab = From::Radio; int In = -1; double Slid = 0, Said = 0; std::string Says; bool bCame = false; // In: the playlist whose songs are shown
	};
}
