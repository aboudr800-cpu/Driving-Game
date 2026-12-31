// The casino's tables for everybody in the room. The host's are the real ones: it shuffles, spins, pays and decides whether a bet counts. The others ask it, and see what it says; the cards of another player and the dealer's hidden one never leave the host.
// Money: buying chips takes the cash out of the player's own pocket first, and the host says yes or gives it back. Whoever loses the host, for whatever reason, takes back what was theirs on the tables, bets of an unfinished hand among it, and the host does the same with whoever it loses. So nobody has to be asked, and nothing is paid twice.
// Plain C++, no Unreal; tested by unreal/Tests/Tables.cpp.
#pragma once
#include <functional>
#include <map>
#include <memory>
#include "Casino/Blackjack.h"
#include "Casino/Bot.h"
#include "Casino/Craps.h"
#include "Casino/Poker.h"
#include "Casino/Roulette.h"
#include "Net/Party.h"

namespace Ride::Casino
{
	enum class Game : uint8_t { Blackjack, Roulette, Poker, Craps }; const char* GameName(Game G);
	class Tables
	{
	public:
		explicit Tables(std::vector<Game> Which, Luck Dice, const std::vector<Chips>& Least = {}); /* Least: of each table the smallest bet the house allows there, 0: the usual one */ ~Tables() { Enter(nullptr); } Tables(const Tables&) = delete; Tables& operator=(const Tables&) = delete;
		std::function<double()> Cash; std::function<void(double)> Purse;     // the player's own money: how much there is, and take or give
		std::function<void(size_t K, Chips Sum)> Played, Won, Ends; // of one's own: so much was on the line and is decided; so much came of it above what was put in; and how much richer one is by it, less than 0 when it is lost, whether one still sits there or not
		void Enter(Party* In); void Tick(double Dt);        // the room they are in, or none; once a picture

		size_t Count() const { return All.size(); } Game Kind(size_t K) const { return All[K].Kind; } const Table& At(size_t K) const { return All[K].Shown ? *All[K].Shown : *All[K].T; } const Blackjack& Cards(size_t K) const { return static_cast<const Blackjack&>(At(K)); } const Roulette& Wheel(size_t K) const { return static_cast<const Roulette&>(At(K)); } const Poker& Holdem(size_t K) const { return static_cast<const Poker&>(At(K)); } const Craps& Dice(size_t K) const { return static_cast<const Craps&>(At(K)); }
		Table& Real(size_t K) { return *All[K].T; }                         // what only the host has, for tests; everything above shows what this player may see, the host too
		int Bots(size_t K) const { return All[K].Fill; } int Where() const; int Seat() const; uint64_t Me() const; std::string NameOf(uint64_t Who) const; static bool Bot(uint64_t Who) { return Who >= FirstBot; } bool Ready() const { return Hosts() || bHeard; } // Where: the table one sits at, or -1; Seat: the chair; Ready: the host has told what the tables look like
		Chips Entry(size_t K) const; Chips Mine() const; uint32_t News(size_t K) const { return All[K].News; } // Entry: the least to sit down with; Mine: one's own money on the tables, to be saved with the cash; News: goes up whenever something has changed there

		bool Sit(size_t K, int Chair, Chips Buys); bool Buy(Chips More); void Rise(); // false: not enough cash, or no such chair. Whether the host agreed shows in Seat()
		void Bet(int Spot, Chips Sum) { Tell(Do::Bet, Spot, Sum); } void Take(int Spot) { Tell(Do::Take, Spot); } void Clear() { Tell(Do::Clear); } void Again() { Tell(Do::Again); } void Go() { Tell(Do::Go); } void Insure(bool bYes) { Tell(Do::Insure, bYes); } void Play(Move M) { Tell(Do::Move, int(M)); } // Bet: roulette and craps so much more on a spot, blackjack so much in all
		void Fold() { Tell(Do::Fold); } void Call() { Tell(Do::Call); } void To(Chips Sum) { Tell(Do::To, 0, Sum); } void Away(bool bYes) { Tell(Do::Away, bYes); } void Stakes(const Limits& L, int Fill); // Stakes: what one tells the dealer; Fill: with how many at the poker table computer players stop coming

	private:
		static constexpr uint64_t FirstBot = 0xB070000000000000ull; static constexpr size_t MostSpots = 30;
		enum class Do : uint8_t { Hello, Sit, More, Rise, Bet, Clear, Again, Go, Insure, Move, Fold, Call, To, Away, Stakes, Gone, Take }; enum class Says : uint8_t { Ask, Table, Closed };
		struct Wish { Do What = Do::Hello; uint32_t Nr = 0; uint8_t K = 0; int A = 0; Chips Sum = 0; Limits L; };
		struct Set { Game Kind; std::unique_ptr<Table> T, Shown; Limits House; int Fill = 5; uint32_t News = 0; std::vector<uint8_t> Was; double Thinks = -1; int Seat = -1; }; struct Guest { uint32_t Done = 0; Chips Back = 0; bool bTold = false; std::vector<std::vector<uint8_t>> Was; }; // Done: the last of their wishes that has been heard; Back: money on its way to them
		bool Hosts() const { return !Room || Room->Host(); } void Tell(Do What, int A = 0, Chips Sum = 0, const Limits& L = {}); bool Obey(uint64_t Who, const Wish& W); void Heard(Friend& F, std::span<const uint8_t> What); void Refund(); void Fresh(); void Shut(); void Lose(uint64_t Who); void Pays(); void Robots(Set& S, double Dt); void Send(); void Watch(); void Run(double Dt); int Sees = -1, Stage_ = 0, Last = -1; Chips Lay = 0; double Flow = 0, Told = 0, Seen_ = 0, Still = 0; void Pay(double Sum) { Flow += Sum; if (Purse) Purse(Sum); } void Weigh(double Dt); // Flow: all that has gone into the pocket from here and out of it; together with what lies on the tables that only changes when something is won or lost
		std::vector<uint8_t> Pack(const Set& S, uint64_t For) const; bool Read(Set& S, Reader& R); template <class A> static void Say(A& P, Set& S, uint64_t For);
		std::vector<Set> All; Luck Roll; Party* Room = nullptr; PeerId Boss = 0; bool bWasHost = true, bHeard = false; std::map<uint64_t, Guest> Guests; std::map<uint32_t, Chips> Waits; uint32_t Nr = 0, NextBot = 0; double Clock = 0, Asked = -9; // Waits: money taken out of the pocket that the host has not said anything about yet
	};
}
