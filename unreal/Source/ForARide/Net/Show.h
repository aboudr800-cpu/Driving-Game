// A car show: wherever a few friends have parked together, somebody opens one, everybody walks round, votes for the best car, and the winner gets game cash from the house.
// The computer of whoever opened it counts. It says every two seconds how the show stands, so nobody misses anything, whoever comes later sees it too, and when it falls silent the show is off.
// Plain C++, no Unreal; tested by unreal/Tests/Show.cpp.
#pragma once
#include <array>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>
#include "Net/Party.h"
#include "Net/Race.h"

namespace Ride
{
	constexpr std::array<const char*, 6> ShowThemes{"Best of show", "Best paint", "Best wheels", "Best stance", "Best build", "Wildest car"};
	class CarShow
	{
	public:
		enum class Stage : uint8_t { Idle, Gather, Vote, Over }; static constexpr double Round = 60, Leave = 110, Gathers = 30, Votes_ = 90, Shows = 12, Rest = 600, Each = 250; // metres round the middle, seconds, and dollars for each car that is in it
		struct Entry { PeerId Id = 0; std::string Name, Car; int Votes = 0; bool bVoted = false, bWon = false; };
		CarShow() = default; ~CarShow() { Enter(nullptr); } CarShow(const CarShow&) = delete; CarShow& operator=(const CarShow&) = delete;
		// What the game gives and gets.
		void Enter(Party* In); std::function<double()> Clock; std::function<void(double)> Pay; std::function<void(const std::string&)> Tip; std::function<void(const std::string& Theme, const std::string& Car, int Of)> Won;
		struct Me_ { Vec Feet; double Look = 0; bool bFoot = false, bBusy = false; const CarPhysics* Car = nullptr; }; void Tick(const Me_& Now);                  // once a picture. bBusy: in a race, with the police behind one, or at a table
		std::string Offer() const; void Key(); RaceWords Says() const;                                                                                          // what the key does here, nothing for nothing; and what to show
		Stage Now() const { return On; } const std::vector<Entry>& List() const { return All; } PeerId Judge() const { return Of; } PeerId MyVote() const { return Mine; } int Theme() const { return What; } double Left() const { return Until - T(); } PeerId Before() const { return Looks; } double Prize() const { return Each * double(All.size()); }

	private:
		enum class Do : uint8_t { Stands = 1, Vote, Off }; double T() const { return Clock ? Clock() : 0; } void Word(const std::string& W) const { if (Tip) Tip(W); }
		std::string NameOf(PeerId Id) const; const CarPhysics* CarOf(PeerId Id) const; bool Parked(PeerId Id, double Within) const; std::vector<PeerId> Near(double Within) const; PeerId Facing() const; Entry* In(PeerId Id); void Count(); void Send(); void Hear(Friend& F, std::span<const uint8_t> B); void Stop(const std::string& Why); void Next(Stage To, double For); void Paid();
		Party* Room = nullptr; Me_ I; Stage On = Stage::Idle; PeerId Of = 0, Mine = 0, Looks = 0; int N = 0, What = 0; Vec Mid; double Until = 0, SentAt = -9, HeardAt = 0, AskedAt = -9, Again = -1e18; std::vector<Entry> All; std::map<PeerId, PeerId> Has; std::optional<std::pair<PeerId, int>> Done, Told; // Again: when the next one may begin; Done: the show one has been paid for; Told: the one far away one has heard of
	};
}
