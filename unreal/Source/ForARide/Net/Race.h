// Races against friends: one button asks whoever is near, the same button says yes, and everybody rolls off side by side.
// Every computer only judges its own car and tells the others when it has finished or fallen out, by a clock they all share, so a race goes on whoever leaves the room.
// Plain C++, no Unreal; tested by unreal/Tests/Race.cpp. The browser game's src/race.js does exactly the same: change both.
#pragma once
#include <array>
#include <functional>
#include <optional>
#include <string>
#include <vector>
#include "Net/Party.h"

namespace Ride
{
	struct RaceKind { bool bAway = false; int Miles = 5; bool operator==(const RaceKind&) const = default; }; // a sprint of so many miles, or until somebody is 1,000 ft ahead
	constexpr std::array<RaceKind, 4> RaceKinds{{{false, 2}, {false, 5}, {false, 10}, {true, 10}}}; constexpr int FirstRace = 1; // the second one is what a new player starts with
	std::string RaceName(const RaceKind& K);
	struct RaceCard { std::string Car, Class; int Power = 0; }; // what the others see of a car before they say yes
	struct RaceWords // what to show, in words
	{
		struct Row { int Place = 0; std::string Name, Text, More; bool bMe = false; }; std::vector<Row> Rows;
		std::string Head, Line, Hint; double Bar = -1; bool bBig = false, bOver = false; bool Any() const { return !Head.empty(); } // Bar: 0 to 1, or none; bBig: the count and Go
	};

	// The road a race is on.
	class Course
	{
	public:
		explicit Course(const RideMap& On) : Map(On) {}
		struct Way { int I = 0, Side = 1; }; struct Start_ { int I = 0, Side = 1; double V = 0; }; struct Mark { int I0 = 0; double At = 0; }; // Side: which way along the road, 1 or -1
		const RoadLine& Line(int I) const; bool Two(int I) const { return Line(I).Lanes[1] == 0; }     // Two: one lane each way, used whole
		std::optional<Way> Find(double X, double Z, const Vec& F, double Y = Anywhere) const;                              // the nearest road, and which way along it somebody is going
		double Bend(int I, int Side, double Metres) const; double Left(int I, int Side) const;          // how sharply it turns, at its worst, 1 / radius; metres of road there still are
		std::optional<Start_> Start(int I, int Side) const;                                            // the first place ahead that is straight enough to roll along at 60 mph, or the best one there is, more slowly
		void Slot(int I, int Side, int N, double& Lat, double& Back) const;                            // the place of number N: as many next to each other as there are lanes, the rest a row behind
		std::optional<std::array<double, 2>> Band(int I) const;                                        // from the barrier in the middle to the line where the shoulder begins, or nothing
		Place Spot(int I, int Side, double Metres, double Lat) const; double Along(Mark& R, double X, double Z) const; // Along: metres along the road since the last time, by the road and not as the crow flies
		const RideMap& Map;
	};

	// The chequered line where a race ends, in square tiles, and over it a banner between two posts, which a tunnel has no room for. In metres.
	struct RaceGate
	{
		struct Tile { Vec At, Along, Out; double Size = 1; bool bWhite = false; }; std::vector<Tile> Tiles; std::vector<std::array<Vec, 2>> Posts; // Along: one edge of it; Out: where its face looks; Posts: from foot to top
		static RaceGate Of(const RideMap& Map, const Place& At);
	};

	// One race after another. Belongs to a map; the room it plays in may come and go.
	class Race
	{
	public:
		enum class Stage : uint8_t { Idle, Asking, Asked, Joined, Set, Run, Over }; enum class Ended : uint8_t { No, Done, Out, Quit };
		struct Racer { PeerId Id = 0; std::string Name; double Lat = 0, Back = 0, S = 0, Was = 0, Time = 0; Course::Mark At; Ended State = Ended::No; }; // S: metres from the start line

		explicit Race(const RideMap& Map) : Road(Map) {} ~Race() { Enter(nullptr); } Race(const Race&) = delete; Race& operator=(const Race&) = delete;
		// What the game gives: the room (Enter hooks itself in, nullptr goes out), the clock the room is told, the own car, whether the player is free to race now.
		void Enter(Party* In); CarPhysics* Car = nullptr; bool bFree = false; std::function<double()> Clock; std::function<RaceCard()> Card;
		// What the game has to do: the car has been put somewhere else, the road there has to be empty, a word for the player.
		std::function<void()> Placed, Wins; /* Wins: this player has just won one */ std::function<void(double X, double Z, double Radius)> Clear; std::function<void(const std::string&)> Tip;

		void Key(); void Next(); int Kind = FirstRace;                                                // the one button; another kind of race
		void Tick(); Input Hands(); int Keep(double Dt);                                               // once a picture; drives the car while Held(); after every step of the car
		void Quit(const std::string& Why = {}); RaceWords Says(const std::string& Key, bool bMiles = true) const;
		Stage Now() const { return On; } bool Busy() const { return On == Stage::Set || On == Stage::Run; } bool Held() const { return On == Stage::Set && bPlaced; } double Dark = 0; // Busy: the police leave this player alone; Dark: how far the picture has faded while the cars line up
		const std::optional<Place>& Finish() const { return End; } const std::vector<Racer>& List() const { return All; } const Racer* Mine() const; std::vector<const Racer*> Order() const; const Course& Track() const { return Road; } double Long() const { return Metres; } double Pace() const { return Is.V; }

	private:
		enum class Do : uint8_t { Ask = 1, In, Off, Set, End, Won };
		struct News { Do What = Do::Ask; int N = 0; RaceKind Kind; RaceCard Its; std::vector<PeerId> Who; int I = 0, Side = 1; double V = 0, At = 0, In = 0, Time = 0; Ended How = Ended::No; int Wins = 0; std::vector<uint8_t> Pack() const; static std::optional<News> Read(std::span<const uint8_t> From); };
		struct Guest { PeerId Id = 0; std::string Name; RaceCard Its; }; struct Sweep_ { double At = 0; int I = 0, Side = 1; };
		double T() const { return Clock ? Clock() : 0; } void Say(const News& What, PeerId To = 0) { if (Room) Room->SayRace(What.Pack(), To); } void Word(const std::string& W) { if (Tip) Tip(W); } RaceCard MyCard() const { return Card ? Card() : RaceCard(); }
		std::vector<Friend*> Others() const; Racer* Me(); Racer* Of(PeerId Id); bool Mine_(PeerId Id) const { return Room && Room->Me() == Id; } int WinsOf(PeerId Id) const;
		void Challenge(const std::vector<PeerId>* Again); std::optional<Course::Start_> Here() const; void Go(); bool Begin(const News& M, double At); void Hear(Friend& F, std::span<const uint8_t> What); void Gone(const Friend& F); void Met(const Friend& F);
		void Marks(Racer& R, Ended How, double Time); void MineEnds(Ended How, double Time); void Stop(); void Put(const Place& P, double V); void Level(double Now); void Running(double Now); void Finished(double Now);
		Course Road; Party* Room = nullptr; Stage On = Stage::Idle; int N = 0; double Until = 0, T0 = 0, Metres = 0, First = 0, Then = 0, Sure = -1e18, Edged = -1e18; bool bPlaced = false, bFresh = false, bWas = false, bThen = false; Vec Last;
		std::vector<Guest> Yes; std::vector<PeerId> Near; RaceKind Plan; Guest Asker; int AskN = 0; RaceKind AskKind; News Is; std::vector<Racer> All; std::optional<Place> End; std::optional<Sweep_> Sweep;
	};
}
