// The gas stations' shops, from the inside: doors that slide open, aisles, a wall of coolers with cold beer in it, a counter with somebody behind it, a cash machine; and a man round the corner who sells what the shop does not.
// The shop's own measure: X from the middle into the building, away from the road; Y along it to the right of somebody looking in; Z up from the paving. Its floor is .16 up. The same shapes as tools/unreal/more_parts.py builds.
// Plain C++, no Unreal; tested by unreal/Tests/Shop.cpp.
#pragma once
#include <string>
#include <vector>
#include "Foot/Habits.h"

namespace Ride
{
	struct ShopPlace { std::string Name; double X = 0, Y = 0, Z = 0, Turn = 0, Half = 11; std::vector<Round> Around; std::vector<Vec> Bins; }; std::vector<ShopPlace> ReadShops(const std::string& Text); // Data/<map>.shops, written by forest_stops.py. Turn: radians. Around: what stands on the pavement

	enum class ShopSound : uint8_t { Slide, Chime, Suction, Clunk, Bottle, Beep, Drawer, Keys, Bills, Coins, Rustle, Count }; struct ShopHeard { ShopSound What; Vec At; };
	struct Line { std::string Who, Says; double For = 3; };                                                                // spoken; shown as words until there are voices
	// Somebody who stands there. What they do with their hands, for how long already, and what they look at: People/Rig turns it into a body.
	enum class Act : uint8_t { Idle, Lean, Sit, Greet, Point, Reach, Fetch, Give, Take, Till, Shrug, Shout, Phone, Nod, Glance, Hide };
	struct Folk { Vec At; double Yaw = 0; Act Does = Act::Idle; double Since = 0; Act Did = Act::Idle; double Then = 9; Vec Eyes; double Heed = 0; int Holds_ = 0; bool bLeans = false; }; // At: in the world, between the feet; Did and Then: what they did before, and how far they had got with it; Eyes: where they look, Heed: how much, 0 to 1; Holds_: 0 nothing, 1 a pack, 2 money, 3 joints, 4 a phone
	void Play(Poser& P, const Folk& F, double Time);                                                                         // F's pose, in the body's own measure

	struct Choice { std::string Says; double Price = 0; bool bCan = true; };                                                // one line of what can be bought
	class Shop
	{
	public:
		explicit Shop(const ShopPlace& Is); const ShopPlace Place;
		static constexpr double Floor = .16, DoorWide = .64, CoolWide = .92, FirstCool = -4.56, CoolX = 2.68; static constexpr int BeerDoors = 6, Shelves = 5, Across = 8, Deep = 4; int Coolers() const { return Place.Half > 10 ? 16 : 12; }
		Vec ToWorld(const Vec& L) const; Vec ToShop(const Vec& W) const; Vec Turn(const Vec& Way) const;                      // L and Way: X, Y, Z as above; W: the game's world
		// For Foot/Walker: the building is no longer one block, but walls and shelves to walk between.
		void Walls(double X, double Z, double Reach, std::vector<Solid>& Out) const; bool Under(double X, double Z, double& Height) const; bool Inside(const Vec& World) const; // Under: true and the height of floor or porch when one is there

		// One step. People: everyone near, the player first. bPolice: a police car is about. Eyes: where the player looks. Use: just pressed; Pick: -1 or 1 to go through the choices.
		void Step(const std::vector<Vec>& People, const Gaze& Eyes, Pockets& Has, bool bUse, int Pick, bool bPolice, bool bHandsFull, double Dt = StepTime);
		enum class Aims : uint8_t { None, Cooler, Beer, Counter, Bank, Dealer, Bin }; Aims At = Aims::None; std::string Prompt; std::vector<Choice> Choices; int Chosen = 0;     // what F would do, and what there is to choose from
		double Slid = 0; std::array<double, 16> Cool{}; std::array<std::array<uint8_t, size_t(Across)>, size_t(BeerDoors * Shelves)> Stock{};                                    // how far the doors stand open, 0 to 1; how many bottles stand one behind the other
		int BrandAt(int Door) const { return Door / 2; } Vec BottleAt(int Door, int Shelf, int Col, int Row) const;                          // in the shop's measure, the middle of its bottom
		Folk Clerk, Dealer; std::vector<ShopHeard> Heard; std::vector<Line> Said; int Took = -1, TookShelf = 0, TookCol = 0; double SinceTook = 9; bool bStolen = false;            // Took: the brand just taken, for the hand that goes there; bStolen: the clerk calls the police now
		Vec AimAt; uint32_t Pack() const; void Unpack(uint32_t N);                                                          // for friends: which doors stand open
	private:
		void Choose(Aims What, const Pockets& Has, bool bPolice); void Buy(Pockets& Has, bool bPolice); void Say(const char* Who, std::string What, double For = 3.2); void Ring(ShopSound S, const Vec& Local) { Heard.push_back({S, ToWorld(Local)}); } void Do(Folk& F, Act A) { if (F.Does != A) { F.Did = F.Does; F.Then = F.Since; F.Does = A; F.Since = 0; } }
		std::array<double, 16> CoolFor{}; std::array<bool, 16> CoolWant{}; std::vector<Solid> Mine; double SlideV = 0, SlideFor = 0, Quiet = 0, Time = 0, Alarm = -1, Next = 0, NextRound = 0; /* the clerk and the man round the corner keep their own time */ bool bWas = false, bMet = false, bKnows = false; int Step_ = 0, Order = 0, Chats = 0; double Cs, Sn; uint32_t Seed = 3; double Rnd() { Seed = Seed * 1664525u + 1013904223u; return Seed / 4294967296.; }
	};
}
