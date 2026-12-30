// The page Dyno: parts for the engine, its map in the numbers a tuner uses, and pulls on the rollers. What a change brings is only known once it has been measured: the chart shows the last pull, and the one before it as a shadow. The sums are in Tune/Engine. Plain C++; painted by unreal/Tests/Hud.cpp. UI/Menu owns one.
#pragma once
#include <functional>
#include <map>
#include "Tune/Engine.h"
#include "UI/Sheet.h"

namespace Ride
{
	class DynoView
	{
	public:
		int Rows() const { return Tab == 0 ? 2 + int(Bay::Slot::Many) : Tab == 1 ? 9 : 10; } int Tab = 0; // parts, map, launch: the first row goes from one to the next, the second is a whole ready build, or the shop's own map
		bool Change(int Row, int By, const CarSpec& Stock, Bay::Build& B);           // left and right on a row, or 11, 12, 13 for one of the three; true when the car is another one now
		void Pull(const CarSpec& Stock, const Bay::Build& B, const CarSpec& Drives); bool Runs() const { return Run < 1; } double Rpm() const; bool Watching() const { return Rests < 1.4; } /* the list has gone aside, so that one sees the car */ // on the rollers; Drives: the car as it is driven, for one that has only a tune from the garage. Rpm: while it runs, for its sound
		void Draw(Sheet& S, const CarSpec& Stock, const Bay::Build& B, const std::string& Name, const std::string& Tune, bool bKm, int Row, double Since, double Dt, const std::function<void(double, double, double, double, int, int)>& Target); // Target: x, y, x, y, the row and -1, 1, or 9 for a pull

	private:
		struct Shot { bool bAny = false; Bay::Sheet_ Is; Bay::Build Of; }; std::map<std::string, std::array<Shot, 2>> Shots; std::map<std::string, Bay::Map> Kept; double Run = 1, Top = 600, Rests = 9, Aside = 0; std::string Car; // Kept: the player's map for each set of parts, so that trying another part loses nothing
	};
	const std::vector<std::pair<const char*, Bay::Build>>& ReadyBuilds();
}
