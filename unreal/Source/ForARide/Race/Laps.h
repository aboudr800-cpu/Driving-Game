// The race park's clocks: laps of the circuit in three parts, runs down the strip with its tree, and the board of the fastest, which friends share. A time only counts when it was driven from line to line, on the road, without being put anywhere.
// Plain C++, no Unreal; tested by unreal/Tests/Laps.cpp. The rules of a run are in Race/DragStrip.
#pragma once
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include "Driving/RideMap.h"
#include "Race/DragStrip.h"

namespace Ride
{
	struct Best { std::string Who, Car; double Time = 0, Mph = 0; std::array<double, 3> Parts{}; int Day = 0; bool operator==(const Best&) const = default; }; // Car: its Id; Mph: on average over a lap, at the line on the strip; Day: since 1970
	// The board: each driver with each car once, the fastest first.
	class Records
	{
	public:
		enum Of : uint8_t { Lap, Quarter, Many }; const std::vector<Best>& List(Of What) const { return Lists[What]; } const Best* Mine(Of What, const std::string& Who, const std::string& Car) const;
		int Add(Of What, const Best& B);                    // its new place, from 1; 0 when that driver was already as fast in that car, or it makes no sense
		std::string Text() const; void Read(const std::string& From); static constexpr size_t Most = 60; uint32_t Changes = 0; // Changes goes up with every new time
		std::vector<std::vector<uint8_t>> Pack(bool bAsks) const; static std::vector<uint8_t> Pack(Of What, const Best& B); struct Heard { bool bAsks = false; std::vector<std::pair<Of, Best>> New; }; std::optional<Heard> Hear(std::span<const uint8_t> From); // for friends: everything in letters that each fit into a packet, or one time. bAsks: and please send yours
	private:
		std::array<std::vector<Best>, Many> Lists;
	};
	std::string LapText(double Seconds); std::string GapText(double Seconds); // 2:17.704, +0.318

	class LapClock
	{
	public:
		explicit LapClock(const RideMap& Map); bool Any() const { return Count > 0; } double Length() const { return Long; }
		enum class Why : uint8_t { Fine, Off, Pits, Moved }; struct Lap_ { double Time = 0; std::array<double, 3> Parts{}; Why Is = Why::Fine; double Mph = 0; };
		std::optional<Lap_> Step(double Dt, const CarPhysics& C); // after every step of the car; a lap at the moment it ends, also one that does not count
		void Forget() { bLap = false; On = false; Ghost.clear(); Fastest = 0; Last.reset(); Laps = 0; BestParts = {}; } // another car
		bool bRace = false; /* in a race a lap goes on whatever happens to the car: put back on the road, turned round, through the pits */ bool bLap = false, On = false; double Time = 0; Why Is = Why::Fine; std::array<double, 3> Parts{}, BestParts{}; int Part = 0, Laps = 0; std::optional<Lap_> Last; double Fastest = 0; // On: on the circuit; bLap: a lap is being timed; Fastest: with this car, today
		double Metres() const { return bLap ? std::max(0., Gone) : 0; } std::optional<double> Ahead() const;                 // seconds behind the fastest lap so far, below 0 in front of it
	private:
		const RideMap& Road; int From = 0, Count = 0; double Long = 0, Was = 0, Gone = 0, Away = 0; int First = 0; std::vector<double> Run; std::vector<float> Ghost, Trace; static constexpr double Spacing = 5; // First: the line, counted from the ring's first point; Run: metres from the line to each point; Trace, Ghost: the time at every fifth metre, of this lap and of the fastest
	};

	// The start tree as it stands there (tools/unreal/park_parts.py, tree, has the same numbers): metres to the right of its post as the drivers see it, over the ground, and the size of the lens. For each lane two bulbs each for pre-stage and stage, three ambers, green, red.
	struct TreeLamp { double Y, Z, R; }; constexpr int TreeLamps = 18; TreeLamp LampOf(int Nr); constexpr double TreeFace = .092, TreeAhead = 6.1; // how far the lenses stand out from the post towards the drivers, and how far behind the start line the post is
	std::array<std::array<float, 3>, TreeLamps> TreeLit(const DragRace* Run, int Lane, bool bBoth = false); // red, green and blue of each, 0 to 1. Lane: of the race's first car; bBoth: its second one is in the other

	// Everything for one player at the park. The game gives it the car after every step and shows what stands in it.
	class TrackDay
	{
	public:
		explicit TrackDay(const RideMap& Map) : Laps(Map), Road(Map) {} LapClock Laps; std::unique_ptr<DragRace> Run; int Lane = 0; const CarPhysics* Other = nullptr; std::function<void(const DragRace&)> Over; /* Other: who is in the other lane; Over: a run has just ended, for one or for both */ // Run: while the car is at the start of the strip or on its way down; Lane: 0 left, 1 right
		void Step(double Dt, const CarPhysics& C, Records& Board, const std::string& Who, int Day); void Changed() { Laps.Forget(); Run.reset(); }
		struct News { Records::Of What = Records::Lap; int Place = 0; Best Is; bool bCounts = true, bOwn = false; double Age = 1e9, Gap = 0; }; News Latest; // the last lap or run that ended: its place on the board, 0 when it is no better; bOwn: faster than ever with this car; Gap: to the player's best before it
		std::function<void(Records::Of, const Best&)> Tell;  // a new time for the board, for friends to hear about
		double Still = 0; bool bPro = false;                 // Still: how long the car has stood
	private:
		const RideMap& Road; double Rolls = 0;
	};
}
