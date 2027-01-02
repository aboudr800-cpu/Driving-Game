// The houses as places: floors one above the other, stairs, doors, garage doors that open for whoever may drive in, lifts and turntables that move, the penthouse's car elevator. For people (Foot/Walker) and for cars (Driving/RideMap).
// The plans are written by tools/unreal/houses/plan.py (Data/home_glass.txt and so on, which says what is in them), where each house stands by tools/unreal/home_lots.py (Data/homes.txt). Plain C++, no Unreal; tested by unreal/Tests/Places.cpp.
// A house's own measure: metres, x right and z as in the plan, y up from its ground floor.
#pragma once
#include <memory>
#include "Driving/RideMap.h"
#include "Homes/Home.h"

namespace Ride::Homes
{
	struct Plan
	{
		struct Floor { double X0 = 0, X1 = 0, Z0 = 0, Z1 = 0, Y = 0, To = 0; int Along = 0; bool In(double X, double Z, double Slack = .01) const { return X > X0 - Slack && X < X1 + Slack && Z > Z0 - Slack && Z < Z1 + Slack; } double At(double X, double Z, double Ends = 0) const; }; // To, Along: steps or a ramp, from Y where x (1) or z (2) begins to To where it ends; Ends: how much of it is a soft bend at either end
		struct Wall : Solid { double Low = 0, High = 0; int Part = -1; uint32_t Only = 0; bool Stands(const Look* L, const Look& Usual) const { return Part < 0 || Only >> (L ? *L : Usual).Of[size_t(Part)] & 1; } }; struct Door : Wall { int Is = 0; }; enum { Slides, Rolls, Upper, Lower }; // Part, Only: stands there only with one of these choices, a bit for each. Door: B is how thick it is. Slides: for people; Rolls: a garage door; Upper, Lower: the car elevator's
		struct Room : Floor { std::string Name; }; struct Stood { double X = 0, Z = 0, Yaw = 0; };
		int Front = -1; std::vector<Floor> Floors, Drives; std::vector<Wall> Walls; std::vector<Door> Doors; std::optional<Floor> Platform, Pool, Garden; std::vector<Spot> Spots; std::vector<Room> Rooms; std::vector<Stood> Guests; Stood Entry; Floor Lot; // Front: which way the road is, -1 or 1 along z. Platform: from Y to To. Guests: where their cars stand
		static std::optional<Plan> Read(const std::string& Text);
	};

	// Who is about: people on foot and cars, as this computer sees them. May: what they may do there, as far as one knows.
	struct Body { Vec At; double Speed = 0; bool bCar = false; uint8_t May = 7; };

	// What the owner's computer says and the others follow, a few bytes: which garage doors shall be open, where the elevator goes.
	struct Wanted { uint16_t Doors = 0; bool bUp = false; float Level = 0; bool bParty = false; bool operator==(const Wanted&) const = default; }; // Level: where the elevator is, 0 below to 1 above; bParty: its owner has one, everybody may come in, and the music plays here

	// A garage door in Panels leaves that run up and back under the ceiling. Where the lower edge of leaf Nr is: Up from the floor, In from the door's own place, Tip: how far it has turned, 0 upright to 1 lying.
	struct Leaf { double Up = 0, In = 0, Tip = 0; }; static constexpr int Panels = 6; Leaf LeafAt(double Open, int Nr, double High);

	class Site // one house that stands
	{
	public:
		Site(const Plan& P, Kind K, int Lot, Vec At, double Yaw); const Plan& Is; const Kind Of; const int Lot; const Vec At; const double Yaw; const double Round; // Round: nothing of it is further from At
		PeerId Owner = 0; const Home* Has = nullptr; uint8_t MayDo = uint8_t(May::Visit); std::vector<std::string> Away; // Owner: 0 for a house nobody has bought: a show house, open to all. Has: how it is done up, nothing for the usual look. MayDo: for the player here. Away: the cars that are out on the road
		Vec ToWorld(const Vec& P) const; Vec ToHouse(const Vec& P) const; double Far(double X, double Z) const { return std::hypot(X - At.X, Z - At.Z); }

		bool Under(double X, double Z, double& H) const;                                         // for Walker::Floors: H comes in as how high the feet are
		void Walls(double X, double Z, double Reach, double Feet, std::vector<Solid>& Out) const; // for people, whose feet are that high
		bool Level(double X, double Z, double& H) const; void CarWalls(double X, double Z, double Reach, std::vector<Solid>& Out) const; // for cars

		// One step. bRules: this computer decides (the owner's own, or everybody's for a house without one); otherwise Want is what the owner said last. Clock: the room's, in seconds, so that turntables stand alike for everybody.
		void Step(const std::vector<Body>& About, double Clock, double Dt, bool bRules); Wanted Want;
		std::vector<double> Open, Up, Turn; std::vector<double> Spun; bool Swings(Vec& World, double& By, double Reach) const; double Deck = 0; double Rose = 0; bool OnDeck(const Vec& World) const; // Open: each door, 0 to 1; Up: each lift, metres; Turn: each turntable; Spun: how far it turned in the last step; Swings: whoever stands within Reach of the middle of one that turns goes round with it by that much, a car as well as people; Deck: how high the elevator is; Rose: how much of that in the last step, which whoever is on it goes along with
		enum class Hears : uint8_t { DoorSlides, GarageOpens, GarageShuts, LiftStarts, LiftStops, DeckStarts, DeckStops }; struct Noise { Hears What; Vec Where; }; std::vector<Noise> Heard; // since they were last taken away

		// ---- what one can do where one stands
		const Look& Wearing() const { return Has ? Has->Done : Usual; }
		enum class Does : uint8_t { None, Buy, Lift, Garage, Call, Ride, Take, Party, Song, Desk, Count }; struct Offer { Does What = Does::None; int Nr = 0; bool bDown = false; }; // Lift: raise or lower (bDown) the one at place Nr; Garage: door Nr; Call: the elevator; Ride: up or down with it; Take: drive the car at place Nr; Party: begin one or end it (bDown); Song: the next one; Desk: the shop's customers, Nr: which of them one stands before, from 1, 0 for the desk itself
		Offer Second(const Vec& Feet, bool bMine) const;                                          // what else one could do there, during a party
		Offer Near(const Vec& Feet, double Look, bool bMine) const; void Do(const Offer& O);       // Do: only where this computer decides; lifts are the owner's Home (Estate::Raise)
		struct Work { int Nr = -1; bool bUnder = false, bHigh = false; std::string Car; Vec At; double Yaw = 0; }; Work WorkAt(const Vec& Feet, double Look) const; Work WorkOn(int Nr, bool bUnder) const; // the car one stands before, to paint and tune it. bUnder: the one below another on a lift; bHigh: up in the air, so that one is under it. At: the ground under its wheels
		double Free(const Vec& From, const Vec& To) const; std::vector<int> Between(const Vec& From, const Vec& To, int Not) const;                                          // for a camera: how much of the way, 0 to 1, is free of walls; the places whose cars stand in it
		int SpotAt(const Vec& Car) const; Vec SpotPlace(int Nr) const; double SpotYaw(int Nr) const; bool Stands(int Nr) const; // SpotAt: the free place a car stands on, -1 for none; Stands: a car is there now
		struct Guest { Vec At; double Yaw = 0; bool bGlass = false; uint32_t Seed = 0; bool bGirl = false; }; struct Outer { Vec At; double Yaw = 0; const Caller* Is = nullptr; }; std::vector<Outer> Outside() const; uint32_t Taken(const std::vector<Vec>& Cars) const; /* the customers' cars before the shop; Taken: a bit for each of the places there on which somebody else has parked, so that no customer does */ std::vector<Guest> Guests; std::vector<Guest> Invite(size_t Most) const; Vec Speakers() const; Look Festive() const; // Guests: strangers who stand about in twos and threes during a party, in the world's measure; Invite: where they would stand, the same for everybody; Speakers: where the music comes from; Festive: as it is done up, with the pool in colors
		static constexpr double LiftHigh = 1.95, DeckFast = 9; const Plan::Room* RoomAt(const Vec& World) const;

	private:
		bool There(const Plan::Wall& W) const { return W.Stands(Has ? &Has->Done : nullptr, Usual); } const Look Usual; Look Dressed; bool Out_(const std::string& Car) const { return std::find(Away.begin(), Away.end(), Car) != Away.end(); } void Customers(); double GarageFloor(const Spot& S) const; int Before(const Vec& Feet, double Look) const; bool Near_(const Plan::Door& D, const Vec& P, double Ahead, double Wider) const; std::vector<Plan::Wall> Parked(bool bTight) const; void Put(const Plan::Wall& W, double Hx, double Hz, double Reach, std::vector<Solid>& Out) const; Vec U, V; double Fast = 0, Waits = 0, Calls = 0; bool bFresh = false, bWas = false, bGoing = false; PeerId Had = 0; std::vector<bool> Moves; uint16_t Hand = 0; std::vector<double> Shuts;
	};

	// All houses of one map, and the ground under them.
	class Places final : public BuiltHere
	{
	public:
		bool Read(const std::string& Lots, const std::string& Map, const std::function<std::string(const char*)>& PlanText); std::vector<std::unique_ptr<Site>> All; struct Street { double X = 0, Z = 0, Dx = 1, Dz = 0, Along = 0, Wide = 0, Y0 = 0, Y1 = 0; }; std::vector<Street> Streets; std::vector<Solid> Posts; Site* Find(Kind K, int Lot); Site* Nearest(const Vec& P, double Far); // PlanText: of IdOf(Kind)
		bool Level(double X, double Z, double& H) const override; void Walls(double X, double Z, double Reach, std::vector<Solid>& Out) const override; bool Under(double X, double Z, double& H) const; void Rooms(double X, double Z, double Reach, double Feet, std::vector<Solid>& Out) const;
	private:
		std::array<std::optional<Plan>, size_t(Kind::Count)> Plans; double X0 = 1e9, X1 = -1e9, Z0 = 1e9, Z1 = -1e9;
	};
}
