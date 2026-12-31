// What lies over the picture for someone who is out of the car: a few words at a door, the phone with its live screen, and the dials of the big camera. Plain C++, drawn on a Sheet; looked at by unreal/Tests/Hud.cpp.
#pragma once
#include "Foot/Camera.h"
#include "UI/Sheet.h"

namespace Ride
{
	constexpr int LivePicture = 100000; // the number of what the phone's camera sees right now, for Sheet::Picture
	struct CasinoPage { std::string Card, Next, Gives, Net, Won, Lost, Best, BestAt, Favorite, Times; double Share = 0; int Level = 0; bool bPlayed = false, bUp = true; struct Row { std::string Game, Net, Times; bool bUp; }; std::vector<Row> Rows; }; // Share: how far from the last card to the next; bUp: more won than lost
	CasinoPage PageOf(double Played, const std::string& Tally); // from Foot/Habits' Pockets
	struct FootState
	{
		std::string Also, AlsoKey; /* a second thing one could do here, under the first */ std::string Key, Prompt;                                             // "F", "Get in"; empty for nothing
		const Phone* Held = nullptr; bool bLive = false; std::string Clock, Place; double Sharp = 0; // bLive: there is a live picture to show
		std::vector<std::pair<std::string, std::string>> Choices; int Chosen = 0;   // what can be bought, and for how much
		std::vector<std::pair<std::string, std::string>> Spoken; std::string Cash;   // who says what, the newest last; what is in the wallet, while that matters
		const PhotoCamera* Big = nullptr; bool bPanel = true, bPad = false; CasinoPage Casino; bool bCasino = false; // bCasino: the phone offers that page
		std::string Saved; double SinceSaved = 9;                             // the name of the last picture, and for how long it has been there
	};
	class FootView
	{
	public:
		void Draw(Sheet& S, const FootState& F, double Dt);
		static void Face(Sheet& S, const FootState& F, double Bump, bool bSideways); // what the phone's own screen shows, over the whole sheet; sideways the sheet is as wide as the phone is long. The game lays it on the 3D phone
		double Bumped() const { return Bump; } bool bSolid = false; // bSolid: there is a phone of glass and metal in the hand, so none is drawn over the picture
		static double LiveShape(double Across) { return Across > .5 ? 4 / 3. : .75; } // of the picture on the phone, width for height
	private:
		void Words(Sheet& S, const FootState& F, double Dt); void Talk(Sheet& S, const FootState& F, double Dt); void Slab(Sheet& S, const FootState& F); static void Page(Sheet& S, const FootState& F, double X, double Y, double W, double H, double U); void Finder(Sheet& S, const FootState& F); void Dials(Sheet& S, const FootState& F, double Dt); void Note(Sheet& S, const FootState& F);
		double Shown = 0, Listed = 0, Mark = 0, Slid = 0, Bump = 0; std::array<std::pair<std::string, std::string>, 2> Last; std::vector<std::pair<std::string, std::string>> Were; int WasTaken = 0;
	};
}
