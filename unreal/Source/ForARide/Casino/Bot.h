// A computer player at the poker table. It knows its own two cards, the ones on the table and what everybody has bet, and nothing else.
#pragma once
#include "Casino/Poker.h"

namespace Ride::Casino
{
	double Chance(const std::array<Card, 2>& Mine, const std::vector<Card>& Board, int Others, const Luck& L, int Times = 160); // how often these two cards would win against so many hands, 0 to 1
	struct Nature { double Loose = .5, Bold = .5; }; Nature NatureOf(uint64_t Who); std::string BotName(uint64_t Who); // how many hands they play, and how gladly they raise; the same person is always the same
	void Think(Poker& T, int S, const Luck& L);                 // does something, when it is their turn
}
