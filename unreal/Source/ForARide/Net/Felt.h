// A table of the casino as it stands in the room: where every card, chip and the ball lie, how they get there, where people sit, and what somebody who sits there can do by looking at something and clicking. This is how one plays; UI/CasinoView is the plain screen for whoever prefers it.
// As at a real table: tap beside your cards for another one, wave them off to stand, put chips beside your bet to double; put a chip on the felt; look down at your cards and only you see them; push chips to the middle, throw your cards away.
// The table's own measure: metres, x to the right, y up from the floor, z towards the players, the dealer on the far side; seen from the middle chair. Plain C++, no Unreal; tested by unreal/Tests/Felt.cpp. The models are made by tools/unreal/casino_parts.py with the same numbers.
#pragma once
#include <map>
#include "Foot/Walker.h"
#include "Net/Tables.h"

namespace Ride::Casino
{
	enum class ThingIs : uint8_t { Card, Chip, Button, Ball, Die, Puck }; constexpr std::array<Chips, 10> ChipSorts{1, 5, 10, 25, 100, 500, 1000, 5000, 25000, 100000};
	struct Thing { ThingIs Is = ThingIs::Card; int Face = 255; Vec At; double Yaw = 0, Over = 0, Tilt = 0; }; // Face: which card, 255 one that nobody may see, or which of ChipSorts, what a die shows, or whether the puck is on; At: the middle of its underside; Yaw: its top looks that way, as a car's; Over: 0 lies face up, 1 face down; Tilt: how far its near edge is lifted, radians; how far a die still has to roll
	struct Heard_ { enum What_ : uint8_t { Deal, Flip, Clack, Slide, Tap, Roll, Drop } What = Deal; Vec At; };
	struct Chair_ { Vec At; double Yaw = 0; Vec Eyes; }; // on the floor under its middle; where somebody's eyes are who sits on it

	class Felt
	{
	public:
		Felt(Game G, size_t Nr) : Kind(G), K(Nr) {} const Game Kind; const size_t K;
		static constexpr double Top = .92, ChipR = .0195, ChipH = .0033, CardW = .0635, CardH = .0889, Fx = .104, Fy = .098, WheelX = -1.02, WheelR = .41; static Chair_ ChairAt(Game G, int Seat); static bool LedgeAt(Game G, int Seat, Vec& Glass, Vec& Ash); /* where a glass stands beside one's chips and an ashtray on their other side; none at the dice, whose felt lies between walls */ static Vec DealerAt(Game G); static Vec SpotOn(double X, double Y); struct Field_ { double X, Z, A, B; }; static const Field_& DiceField(int Bet); static int DiceBetAt(double X, double Z); static constexpr double DieA = .019, PitX = 1.36, PitZ = .62; /* the fields of the craps table: middle and half as wide and deep; the edge of a die; the pit inside its walls */ // DealerAt: between their feet; SpotOn: a place of Roulette's felt on this table
		static bool OnTop(Game G, double X, double Z);                       // over the table's top, its rail among it

		void Step(const Tables& T, double Dt); std::vector<Thing> Things; double Rotor = 0; std::vector<Heard_> Heard; // once a picture. Rotor: how far the wheel has turned; Heard: for the ears, whoever plays them empties it
		// Where they look, in the table's measure; then what the mouse would do. An empty one does nothing.
		struct Offer { std::string Main, Other, Scroll, Use; int Spot = -1; Vec At; bool bCards = false; }; const Offer& Look(const Tables& T, const Vec& Eyes, const Vec& Way); const Offer& Now() const { return Is; } // Main: the left button, Other: the right one, Scroll: what the wheel changes, Use: the F key. At: where on the table it is written
		enum class Hand_ : uint8_t { Main, Other, Use, More, Less }; enum class Wants : uint8_t { Nothing, Dealer, Buy }; Wants Do(Tables& T, Hand_ H); // Dealer and Buy: open that page of CasinoView
		Chips Chip = 25, Raise = 0; double Peek = 0;                         // the chip in the fingers; what the wheel has chosen; how far one's own cards are lifted
		struct Label { Vec At; std::string Text; bool bMine = false, bGood = false; }; std::vector<Label> Labels(const Tables& T) const; // sums and bets, small, over what they belong to

	private:
		struct Way_ { Vec From, To; double YawA = 0, YawB = 0, OverA = 0, OverB = 0, T = 1, For = .3, Wait = 0, Arc = 0; bool bGoes = false; Thing Now; }; std::map<uint32_t, Way_> All;
		enum class Zone : uint8_t { None, Cards, Bet, Mine, Pot, Felt_, Bowl, Dealer, Sure }; Zone ZoneAt(const Tables& T, const Vec& P, const Vec& Eyes, const Vec& Way) const; Vec From_(int Seat, double Out, double Side) const; double YawOf(int Seat) const;
		void Want(uint32_t Key, ThingIs What, int Face, const Vec& At, double Yaw, double Over, const Vec& Comes, double For, double Wait, double Arc); void Pile(int Place, int Seat, Chips Sum, const Vec& At, double Yaw, const Vec& Comes, bool bRack); void Cards(const Tables& T); void Ball(const Tables& T, double Dt); void Throw(const Tables& T); Vec DiceHome(int Seat) const;
		Offer Is; Zone On = Zone::None; std::map<uint32_t, bool> Seen; bool bFresh = true, bRolls = false; int Hits = 0; int Split = 0; double Time = 0; uint32_t LastTurn = 0; Vec Bin, Tray;
	};
}
