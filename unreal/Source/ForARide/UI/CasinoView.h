// What lies over the picture for somebody who sits at a table of the casino: everybody's cards and chips, what they can do now, the felt of the roulette table to put chips on, how many chips to buy, and what to ask the dealer for.
// Works with the mouse, with keys and with a controller: the arrows go from one thing to the nearest one in that direction. Plain C++, drawn on a Sheet; painted by unreal/Tests/CasinoLook.cpp. The rules are in Casino/, the friends in Net/Tables.
#pragma once
#include <functional>
#include "Net/Tables.h"
#include "UI/Menu.h"
#include "UI/Sheet.h"

namespace Ride
{
	class CasinoView
	{
	public:
		void Sit(int Table, int Chair) { Page = Pages::Buy; For = Table; At = Chair; Focus = -1; } void Close() { Page = Pages::Shut; } bool Open() const { return Page != Pages::Shut; } void Ask(Casino::Tables& T, bool bDealer) { const int K = T.Where(); if (K < 0) return; Page = bDealer ? Pages::Dealer : Pages::Buy; For = K; At = Focus = -1; Asks = T.At(size_t(K)).Asked; Bots = T.Bots(size_t(K)); } bool bOver = false; // Ask: only that page, for somebody who plays at the table itself (Net/Felt); bOver: they do, so everything else stays off the picture
		// Sit: asks how many chips to buy, for this chair. Everything else follows by itself
		void Draw(Sheet& S, Casino::Tables& T, double Dt); void Take(Press P); void Point(double X, double Y, bool bClick, bool bOther = false); // Take: a key; bOther: the right mouse button, which takes chips back
		static void DrawCard(Sheet& S, const Casino::Card& C, double X, double Y, double High, bool bDim = false, bool bUnder = false); static void DrawChip(Sheet& S, double X, double Y, double R, Casino::Chips Worth, const Ink* Whose = nullptr); static std::string Short(Casino::Chips Sum); static std::string Dollars(Casino::Chips Sum) { return "$" + Short(Sum); } // also for whatever else shows cards. bUnder: another one lies on it. X, Y: the upper left corner; of a chip its middle

	private:
		enum class Pages : uint8_t { Shut, Buy, Play, Dealer }; struct Tap { double X, Y, W, H; std::function<void()> Do; int Spot = -1; }; struct Button { std::string Text, More; bool bCan; std::function<void()> Do; Casino::Chips Chip = 0; bool bOn = false; };
		void Head(Sheet& S, Casino::Tables& T, int K, const std::string& Says, double Left, double Of); double Row(Sheet& S, const std::vector<Button>& B, double Y); void Buying(Sheet& S, Casino::Tables& T); void Asking(Sheet& S, Casino::Tables& T, int K); void Cards(Sheet& S, Casino::Tables& T, int K); void Wheel(Sheet& S, Casino::Tables& T, int K); void Holdem(Sheet& S, Casino::Tables& T, int K); void Bar(Sheet& S, Casino::Tables& T, int K, std::vector<Button> B);
		void Badge(Sheet& S, double Mid, double Y, const std::string& W, const Ink& Back, const Ink& Front); std::vector<Button> Money(Casino::Tables& T, int K, const std::function<void(Casino::Chips)>& Add);
		Pages Page = Pages::Shut; int For = 0, At = 0, Focus = -1; std::vector<Tap> Taps, Last; std::string What; Casino::Chips Chip = 0, Raise = 0, Want = 0; Casino::Limits Asks; int Bots = 0; double U = 10, Mx = -1, My = -1, Glow = 0, Time = 0; bool bMouse = false; std::string Was; std::function<void(int)> Back;
	};
}
