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
		Vec At; double Yaw = 0, Door = 1.5, DoorsZ = 10.4; struct Stands { Game Is = Game::Blackjack; double X = 0, Z = 0, Turn = 0; }; std::vector<Stands> Tables; std::vector<Solid> Walls, Blocks; struct Floor { double X0, X1, Z0, Z1, Y; }; std::vector<Floor> Floors; double CageX = 0, CageZ = 0, CageHalf = 0, Ground = -.16; // At: the floor inside, on the map; Blocks: what cars stop at, in the way of whoever walks in
		static std::optional<HousePlan> Read(const std::string& Text);
	};
	class House
	{
	public:
		explicit House(HousePlan P); const HousePlan Is; Vec ToWorld(const Vec& P) const; Vec ToHouse(const Vec& P) const; Vec ToWorld(size_t Table, const Vec& P) const; Vec ToTable(size_t Table, const Vec& P) const; double YawOf(size_t Table) const { return Is.Yaw + Is.Tables[Table].Turn; } double Far(const Vec& P) const { return std::hypot(P.X - Is.At.X, P.Z - Is.At.Z); } bool Inside(const Vec& P) const; // Table: in that table's measure, as Net/Felt has it
		void Walls(double X, double Z, double Reach, std::vector<Solid>& Out) const; bool Under(double X, double Z, double& H) const; // for Walker::Rooms and Walker::Floors

		void Step(const std::vector<Vec>& Folk, double Dt); double Slid = 0; bool bSlides = false; // the doors open for whoever comes close; Slid: 0 shut, 1 open; bSlides: they have just begun to move, whoever hears it takes it away
		struct Offer { int Table = -1, Chair = -1; bool bCage = false; }; Offer Near(const Vec& Pos, double Yaw, const Tables& T, const std::vector<Vec>& Others) const; // the chair one would sit down on, or the cash desk. Others: where everybody else is

		enum class Now_ : uint8_t { Away, Down, In, Up }; Now_ Now() const { return State; } bool Seated() const { return State != Now_::Away; } int Table() const { return Where; } int Chair() const { return Which; } // Down and Up: on the way
		void Sit(const Walker& Who, int Table, int Chair); void Rise(); void Keep(Walker& Who, double TurnBy, double LookBy, double Dt); Gaze Eyes() const; void Off() { State = Now_::Away; Where = Which = -1; } // Keep: in place of Walker::Step as long as one sits; Off: at once, when they are put somewhere else

	private:
		Vec Place(int Table, int Chair, double Back, double Side) const; bool Free(const Vec& P) const; std::vector<Solid> Mine; Now_ State = Now_::Away; int Where = -1, Which = -1; double Since = 0, Yaw = 0, Pitch = 0, Lean = 0; Vec From, Stand; double Eye0 = 1.57;
	};
}
