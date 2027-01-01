// The few words over a table of the casino for somebody who sits there and plays with their eyes and the mouse: what the click would do, right where they look; sums over what they belong to; names over heads; what somebody on foot can do here. Plain C++, drawn on a Sheet; painted by unreal/Tests/CasinoLook.cpp.
#pragma once
#include <string>
#include <vector>
#include "UI/Sheet.h"

namespace Ride
{
	struct FeltState
	{
		std::string Speaker, Says; double SaidAt = 99, SaidFor = 0; // what somebody of the house is saying: "Croupier", "No more bets."; seconds since it began and how long it takes
		struct Word { double X = 0, Y = 0, Far = 1; std::string Text; bool bMine = false, bGood = false; }; std::vector<Word> Words; // X, Y: on the picture, 0 to 1; Far: metres from the eyes
		bool bSits = false, bPad = false; double X = .5, Y = .5; std::string Main, Other, Scroll, Use, Up, Stack, Of = "in chips", Chip, Left; // X, Y: where what can be done is written; Up: the way out; Stack: one's own chips; Chip: the one in the fingers; Left: how long the table still waits
		std::vector<std::pair<std::string, std::string>> Desk; /* keys for the glass, the cigarette and the waiter */ std::string Shout, Card; double ShoutAt = 0; bool bTells = false; /* Shout: what everybody hears of, ShoutAt: seconds since; Card: the player's card, over the choices of the cash desk; bTells: the prompt is only words, no key does it */ std::string Prompt; std::vector<std::pair<std::string, std::string>> Choices; int Chosen = 0; // on foot: "Sit down"; at the cash desk
	};
	class FeltView { public: void Draw(Sheet& S, const FeltState& F, double Dt); private: double On = 0, Px = 0, Py = 0; std::string Was; };
}
