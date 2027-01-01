// The casino to walk about in: its walls, floors and sliding doors, where its tables stand, sitting down on a chair and getting up again, the cash desk. One sits there with one's own eyes and can look round at everybody; what the hands do at a table is Net/Felt.
// The plan is tools/unreal/casino/room.json; tools/unreal/casino_lot.py writes it down for the game (Data/casino.txt) with the place it has on the map. Plain C++, no Unreal; tested by unreal/Tests/House.cpp.
// The house's own measure: metres, x to the right of somebody who looks in from the road, z towards the road, y up from the floor inside.
#pragma once
#include <optional>
#include <string>
#include "Net/Felt.h"

namespace Ride::Casino
{
	struct HousePlan
	{
		Vec At; double Yaw = 0, Door = 1.5, DoorsZ = 10.4; struct Stands { Game Is = Game::Blackjack; double X = 0, Z = 0, Turn = 0, Y = 0; int Least = 0; }; std::vector<Stands> Tables, Machines; std::vector<int> Kinds; /* Least: the smallest bet, 0: the usual one; Kinds: of the slot machines, 0 to 2 */
		struct Spot { double X = 0, Z = 0, Half = 0, Y = 0; }; Spot Bar, Fortune, Stage, Jackpot, Board; double BoardTurn = 0;  std::vector<Solid> Walls, Blocks; struct Floor { double X0, X1, Z0, Z1, Y, To = 0; int Along = 0; }; std::vector<Floor> Floors; struct Stood { double X = 0, Z = 0, Turn = 0, Y = 0; }; Stood Atm, Wins, Valet; bool bAtm = false, bWins = false, bValet = false; std::vector<Stood> Guards; struct Does { int Who = 0; std::string What; double X = 0, Z = 0, Turn = 0, For = 60; int Machine = -1; }; std::vector<Does> Guests; double GateX0 = 0, GateX1 = 0, GateZ = 0; /* Atm: the cash machine; Wins: the board of the biggest wins; Valet: outside, by the door; Guests: what each does one after the other, for Net/Crowd; Gate: the rope before the high-roller room */ double CageX = 0, CageZ = 0, CageHalf = 0, Ground = -.16; // Floor: To, Along: steps, as one smooth slope from Y where x (1) or z (2) begins to To where it ends; the last one that is under somebody counts. At: the floor inside, on the map; Blocks: what cars stop at, in the way of whoever walks in
		static std::optional<HousePlan> Read(const std::string& Text);
	};
	class House
	{
	public:
		explicit House(HousePlan P); const HousePlan Is; Vec ToWorld(const Vec& P) const; Vec ToHouse(const Vec& P) const; Vec ToWorld(size_t Table, const Vec& P) const; Vec ToTable(size_t Table, const Vec& P) const; double YawOf(size_t Table) const { return Is.Yaw + Stand_(Table).Turn; } double FloorAt(double X, double Z) const; const HousePlan::Stands& Stand_(size_t K) const { return K < Is.Tables.size() ? Is.Tables[K] : Is.Machines[K - Is.Tables.size()]; } bool Slot(int K) const { return K >= int(Is.Tables.size()); } /* a slot machine is a table with one chair, counted after the tables */ double Far(const Vec& P) const { return std::hypot(P.X - Is.At.X, P.Z - Is.At.Z); } bool Inside(const Vec& P) const; // Table: in that table's measure, as Net/Felt has it
		void Walls(double X, double Z, double Reach, std::vector<Solid>& Out) const; bool Under(double X, double Z, double& H) const; // for Walker::Rooms and Walker::Floors

		void Step(const std::vector<Vec>& Folk, double Dt); double Slid = 0; bool bSlides = false; // the doors open for whoever comes close; Slid: 0 shut, 1 open; bSlides: they have just begun to move, whoever hears it takes it away
		struct Offer { int Table = -1, Chair = -1; bool bCage = false, bBar = false, bFortune = false, bValet = false, bGate = false; bool bFeet = false; /* one may play standing */ bool bOnly = false; /* and nothing else */ bool Any() const { return Table >= 0 || bCage || bBar || bFortune || bValet; } }; bool bGate = false; /* the rope is off */ bool Behind(const Vec& P) const; /* in the room behind the rope */ void Company(const std::vector<Vec>& Standing, const Vec& Me); /* guests who stand still are in the way; one who comes to where the player stands is not, until the player has gone */ Offer Near(const Vec& Pos, double Yaw, const Tables& T, const std::vector<Vec>& Others) const; // the chair one would sit down on, or the cash desk. Others: where everybody else is

		enum class Now_ : uint8_t { Away, Down, In, Up }; Now_ Now() const { return State; } bool Seated() const { return State != Now_::Away; } int Table() const { return Where; } int Chair() const { return Which; } // Down and Up: on the way
		bool OnFeet() const { return bFeet; } bool Strayed() const { return bStrayed; } /* OnFeet: they have a place at the table and walk round it; Strayed: too far away from it to play on */ void Sit(const Walker& Who, int Table, int Chair, bool bStanding = false); void Rise(); void Keep(Walker& Who, double TurnBy, double LookBy, double Dt); Gaze Eyes() const; void Off() { bFeet = bStrayed = false; State = Now_::Away; Where = Which = -1; } // Keep: in place of Walker::Step as long as one sits; Off: at once, when they are put somewhere else

	private:
		Chair_ Seat_(int K, int C) const; 		Vec Place(int Table, int Chair, double Back, double Side) const; bool Free(const Vec& P) const; std::vector<Solid> Mine, Folk; Now_ State = Now_::Away; int Where = -1, Which = -1; double Since = 0, Yaw = 0, Pitch = 0, Lean = 0; Vec From, Stand; double Eye0 = 1.57; bool bFeet = false, bStrayed = false; Gaze Sees;
	};
}
