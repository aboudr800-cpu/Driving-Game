// The casino: cards, the shoe they come out of, and what every table has in common, its seats and the money on it.
// All money at a table is chips in whole dollars. Chips are bought when somebody sits down and paid out when they get up; nobody can bet more than the chips in front of them, and Even() says whether every dollar is still accounted for.
// The host's tables do the shuffling, spinning and paying, those of the others only show what the host says. Plain C++, no Unreal; tested by unreal/Tests/Casino.cpp.
#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace Ride::Casino
{
	using Chips = int64_t; using Luck = std::function<uint32_t()>; // Luck: 32 random bits, from the computer's own source in the game, from a seed in the tests
	uint32_t Below(const Luck& L, uint32_t N); // 0 to N - 1, each as likely as the others

	struct Card { uint8_t Is = 255; bool Known() const { return Is < 52; } int Rank() const { return Is % 13 + 2; } int Suit() const { return Is / 13; } int Points() const { const int R = Rank(); return R == 14 ? 11 : R > 10 ? 10 : R; } std::string Text() const; static Card Of(const char* T); bool operator==(const Card&) const = default; }; // Rank: 2 to 14, the ace; Suit: spades, hearts, diamonds, clubs; 255: face down. Text: "Ah", "10s"
	class Shoe
	{
	public:
		explicit Shoe(int Packs) : Decks(Packs) {} void Shuffle(const Luck& L); Card Draw(const Luck& L); void Top(const std::vector<Card>& Next); // Top: for tests, these come next
		size_t Left() const { return Cards.size(); } bool Low() const { return Cards.size() * 4 < size_t(Decks) * 52; } // Low: past the cut card, time to shuffle
	private:
		std::vector<Card> Cards; int Decks;
	};

	// What is played for. Nothing is limited upwards unless somebody at the table asks the dealer for it; what they ask for holds from the next hand on.
	struct Limits { Chips Least = 25, Most = 0, Big = 50; bool Fits(Chips Bet) const { return Bet >= Least && (!Most || Bet <= Most); } bool Good() const { return Least > 0 && Most >= 0 && (!Most || Most >= Least) && Big > 1 && Big % 2 == 0; } bool operator==(const Limits&) const = default; }; // the smallest bet, in poker the least to sit down with; the largest, 0: none; the big blind in poker
	constexpr std::array<Chips, 5> Leasts{10, 25, 100, 500, 1000}; constexpr std::array<Chips, 6> Mosts{0, 500, 1000, 5000, 25000, 100000}; constexpr std::array<Chips, 6> Blinds{10, 50, 100, 200, 1000, 5000}; // what the dealer offers
	struct Payout { uint64_t Who = 0; Chips Sum = 0; };           // to be given back into somebody's pocket
	struct Chair { uint64_t Who = 0; Chips Stack = 0; bool bGoing = false; }; // Who: 0 is an empty one; bGoing: has got up, but still has a bet out there

	class Table
	{
	public:
		Table(int Chairs, const Limits& L, Luck Dice) : Is(L), Asked(L), Roll(std::move(Dice)), Seats(size_t(Chairs)) {} virtual ~Table() = default;
		Limits Is, Asked; Luck Roll; std::vector<Chair> Seats; std::vector<Payout> Paid; double Left = -1; // Paid: whoever runs the table empties it; Left: seconds until the table goes on by itself, less than 0 when it waits for somebody
		bool Sit(int S, uint64_t Who, Chips Buys); bool More(int S, Chips Buys); int Find(uint64_t Who) const; bool Ask(int S, const Limits& To); // Ask: tell the dealer what to play for; Asked is what they have been told. More: buy more chips. Both take the money only when they say true
		void Leave(int S, bool bLost = false); void Close(); // bLost: their line is gone, and their own computer has given them back stack and bets, so the same is taken off the table here. Close: the table ends here and now, every bet of an unfinished hand goes back to whoever made it
		virtual void Step(double Dt) = 0; virtual Chips Live(int S) const = 0; // Live: what of this seat's is on the felt and not decided yet
		bool Even() const; Chips House() const { return Kept; } Chips Owed(int S) const { return Seats[size_t(S)].Stack + Live(S); } // Owed: what somebody gets back when the host is suddenly gone
	protected:
		virtual void Rise(int S, bool bLost) = 0; virtual void Void(int S) = 0; virtual bool MayBuy(int) const { return true; } // Rise: they have got up, their stack is already paid; Void: take back what is live, the money goes with it
		void Between(); void Pay(int S, Chips Sum); void Free(int S); bool Taken(int S) const { return S >= 0 && size_t(S) < Seats.size() && Seats[size_t(S)].Who && !Seats[size_t(S)].bGoing; } // Pay: into the stack, or the pocket of somebody who has gone
		Chips Kept = 0, In = 0, Out = 0; virtual void Emptied(int) {}
	};
}
