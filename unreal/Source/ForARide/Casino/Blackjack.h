// Blackjack as in a good casino: six packs, the dealer stands on every 17 and looks for a blackjack first, a blackjack pays 3 to 2, insurance 2 to 1; double on any two cards, also after a split; split up to four hands, aces once and with one card each.
#pragma once
#include "Casino/Cards.h"

namespace Ride::Casino
{
	struct Total { int Points = 0; bool bSoft = false; }; Total Count(const std::vector<Card>& C); // bSoft: an ace counts 11
	enum class Move : uint8_t { Hit, Stand, Double, Split }; enum class Fate : uint8_t { None, Lost, Push, Won, Natural };
	struct Hand { std::vector<Card> Cards; Chips Bet = 0, Got = 0; bool bDone = false, bDouble = false, bSplit = false; Fate Is = Fate::None; bool operator==(const Hand&) const = default; bool Natural() const { return !bSplit && Cards.size() == 2 && Count(Cards).Points == 21; } }; // Got: everything paid back, the bet among it

	class Blackjack : public Table
	{
	public:
		enum class Stage : uint8_t { Bets, Deal, Insure, Play, Dealer, Pay }; struct Place { Chips Bet = 0, Last = 0, Sure = 0; bool bReady = false, bAsked = false; std::vector<Hand> Hands; }; // Bet: before the cards come; Last: that of the hand before; Sure: the insurance; bAsked: has answered about it
		explicit Blackjack(const Limits& L, Luck Dice, int Chairs = 6) : Table(Chairs, L, std::move(Dice)), Places(size_t(Chairs)) {}
		std::vector<Place> Places; std::vector<Card> Dealer; Stage On = Stage::Bets; int Turn = -1, Which = 0; bool bHole = false; Shoe Pack{6}; // whose turn it is, and which of their hands; bHole: the dealer's second card is still face down
		bool Bet(int S, Chips Sum); bool Ready(int S); bool Insure(int S, bool bYes); bool Can(int S, Move M) const; bool Do(int S, Move M); // Bet: how much in all, 0 takes it back
		void Step(double Dt) override; Chips Live(int S) const override;
		static constexpr double ForBets = 20, ForTurn = 20, ForSure = 10, ForCard = .55, ForPay = 5; // seconds
	private:
		void Rise(int S, bool bLost) override; void Void(int S) override; void Emptied(int S) override { Places[size_t(S)] = {}; }
		void Begin(); void Look(); void Next(); void Reach(); void Settle(); Card Draw() { return Pack.Draw(Roll); } bool In_(int S) const { return !Places[size_t(S)].Hands.empty(); } void Check_(); int Dealt = 0;
	};
}
