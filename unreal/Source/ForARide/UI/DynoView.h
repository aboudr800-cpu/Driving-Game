// The page Dyno, the one place where an engine is tuned: whole builds ready to put in, and the player's own; parts for the engine, its air and the rest of the car; its map in the numbers a tuner uses, and pulls on the rollers. What a change brings is only known once it has been measured: the chart shows the last pull, and the one before it as a shadow. The sums are in Tune/Engine. Plain C++; painted by unreal/Tests/Hud.cpp. UI/Menu owns one.
#pragma once
#include <functional>
#include <map>
#include "Tune/Builds.h"
#include "UI/Sheet.h"

namespace Ride
{
	class DynoView
	{
	public:
		enum Page_ { Builds, Motor_, Boost_, Drive_, Map_, Launch_, Pages_ }; int Tab = Builds, Group = 0; using Shelf = std::array<Bay::Build, 5>; /* the player's own builds of a car, kept by UI/Menu */ double Kit = 1; // the first row goes from page to page; Group: which sort of ready builds lies open, the last one is the player's own. Kit: how much a body kit with turbos adds to what the engine gives
		int Rows() const; bool Change(int Row, int By, const CarSpec& Stock, Bay::Build& B, Shelf& Own); // left and right on a row, or 11 and up for one of the pages; on one of the player's own builds left keeps what is in the car now; true when the car is another one now
		bool Picks(int Row, const CarSpec& Stock, const Bay::Build& B, const Shelf& Own) const; // Enter on this row puts a build in, rather than starting a pull
		void Pull(const CarSpec& Stock, const Bay::Build& B, const CarSpec& Drives); bool Runs() const { return Run < 1; } double Rpm() const; bool Watching() const { return Rests < 1.4; } /* the list has gone aside, so that one sees the car */ // on the rollers; Drives: the car as it is driven, with what the garage bolted on. Rpm: while it runs, for its sound
		void Draw(Sheet& S, const CarSpec& Stock, const Bay::Build& B, const Shelf& Own, const std::string& Name, bool bKm, int Row, double Since, double Dt, const std::function<void(double, double, double, double, int, int)>& Target); // Target: x, y, x, y, the row and -1, 1, or 9 for a pull

	private:
		enum class Is : uint8_t { Tabs, Group, Ready, Own, Part, Gearing, Care, Spark, Boost, Taper, Mix, Limit, Pops, Launch }; struct Line { Is What; int N = 0; }; Line At(int Row) const; std::map<std::string, double> Powers; std::map<std::string, int> Careful; /* what a ready build would give this car, worked out one a frame; which of the shop's maps is in, for each set of parts, as long as nobody touched it */ double PowerOf(const CarSpec& Stock, const std::string& Key, const std::function<Bay::Build()>& Of, bool& bBusy);
		struct Shot { bool bAny = false; Bay::Sheet_ Is; Bay::Build Of; }; std::map<std::string, std::array<Shot, 2>> Shots; std::map<std::string, Bay::Map> Kept; double Run = 1, Top = 600, Rests = 9, Aside = 0; std::string Car; // Kept: the player's map for each set of parts, so that trying another part loses nothing
	};
}
