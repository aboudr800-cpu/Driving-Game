// Texas Hold'em without a limit: blinds, four rounds of betting, side pots, no share for the house.
#pragma once
#include "Casino/Cards.h"

namespace Ride::Casino
{
	enum class Rank : uint8_t { High, Pair, TwoPair, Three, Straight, Flush, Full, Four, StraightFlush };
	uint32_t Worth(const std::vector<Card>& C); inline Rank RankOf(uint32_t W) { return Rank(W >> 20); } std::string WorthName(uint32_t W); // the best five of up to seven cards as a number: the higher, the better, the same is a tie. The name: "Full house, kings over fours"
	struct Pot { Chips Sum = 0; std::vector<int> For; }; // For: the seats that can win it

	class Poker : public Table
	{
	public:
		enum class Stage : uint8_t { Wait, Deal, Bets, Street, Show, Pay }; enum class Act : uint8_t { None, Fold, Check, Call, Raise, AllIn, Blind }; // Street: a pause before the next cards
		struct Place { std::array<Card, 2> Cards; Chips Bet = 0, In = 0, Won = 0; bool bIn = false, bFolded = false, bOpen = false, bAway = false; Chips Level = -1; int Slept = 0; Act Did = Act::None; uint32_t Hand = 0; }; // Bet: in this round; In: in this hand; bIn: was dealt cards; bOpen: everybody sees them; bAway: sits out; Level: how high the bets were when they last acted; Slept: turns run out in a row
		explicit Poker(const Limits& L, Luck Dice, int Chairs = 6) : Table(Chairs, L, std::move(Dice)), Places(size_t(Chairs)) {}
		std::vector<Place> Places; std::vector<Card> Board; Stage On = Stage::Wait; int Button = -1, Turn = -1; Chips High = 0, Raise = 0; Shoe Pack{1}; // High: what everybody has to match; Raise: the smallest step up
		Chips Big() const { return Is.Big; } Chips ToCall(int S) const; Chips MinTo(int S) const, MaxTo(int S) const; bool MayRaise(int S) const; std::vector<Pot> Pots() const; Chips All() const; // MinTo, MaxTo: what one can raise to
		bool Fold(int S); bool Call(int S); bool To(int S, Chips Sum); void Away(int S, bool bYes); // Call: or check; To: bet or raise to so much in this round; Away: miss the next hands
		void Step(double Dt) override; Chips Live(int S) const override { return On == Stage::Pay ? 0 : Places[size_t(S)].In; }
		static constexpr double ForTurn = 25, ForCard = .8, ForStart = 3, ForPay = 6;
	private:
		void Rise(int S, bool bLost) override; void Void(int S) override; void Emptied(int S) override { Places[size_t(S)] = {}; } bool MayBuy(int S) const override { return On == Stage::Wait || On == Stage::Pay || !Places[size_t(S)].bIn; }
		bool Plays(int S) const { return Places[size_t(S)].bIn && !Places[size_t(S)].bFolded; } bool Acts(int S) const { return Plays(S) && Seats[size_t(S)].Stack > 0 && !Seats[size_t(S)].bGoing; } int After(int S, const std::function<bool(int)>& Good) const; bool Wants(int S) const; void Look();
		void Begin(); void Put(int S, Chips Sum); void Next(int From); void Open(); void Settle(); bool Mine(int S) const { return On == Stage::Bets && S == Turn && Taken(S); }
	};
}
