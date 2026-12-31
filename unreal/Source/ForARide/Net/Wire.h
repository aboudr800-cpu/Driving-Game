// What the computers of a room tell each other, packed small. Plain C++, no Unreal; tested by unreal/Tests/Party.cpp. The browser game's src/wire.js, with doors, people on foot and the police added.
#pragma once
#include <cstdint>
#include <span>
#include <string>
#include <vector>
#include "Driving/Puppet.h"
#include "Driving/Traffic.h"
#include "Foot/Walker.h"

namespace Ride
{
	using PeerId = uint64_t; // who somebody is: a Steam account, or any number of one's own
	constexpr int Rules = 2; // raise it when games of different versions can no longer play together
	enum class Mail : uint8_t { Hello = 1, Ping, Pong, Car, Foot, World, Road, Blows, Police, Shoved, Door, Say, Voice, Bye, Hands, Music, Film, Race, Times, Meet, Casino, Floor, Home, Show };

	struct Packer
	{
		std::vector<uint8_t> B; explicit Packer(Mail What) { B.push_back(uint8_t(What)); }
		void Whole(uint64_t V, int Bytes) { for (int I = 0; I < Bytes; I++) B.push_back(uint8_t(V >> (8 * I))); } void Exact(double V); void Num(double V, double Step, int Bytes); void Part(double V) { Whole(uint64_t(std::lround(Clamp(std::isfinite(V) ? V : 0, 0, 1) * 255)), 1); } void Text(const std::string& T, size_t Most = 4000);
	};
	struct Reader // never reads beyond the end: whatever is missing is 0, and bGood turns false
	{
		std::span<const uint8_t> B; size_t At = 1; bool bGood = true; explicit Reader(std::span<const uint8_t> From) : B(From) {}
		uint64_t Whole(int Bytes); double Exact(); double Num(double Step, int Bytes); double Part() { return double(Whole(1)) / 255; } std::string Text(size_t Most = 4000); bool Done() const { return bGood && At == B.size(); }
	};

	// One player's car, thirty times a second. Trip: which journey they are on, so that nobody is seen who is on another map; Jump counts the times it was put somewhere else.
	struct CarNow
	{
		double T = 0; uint8_t Trip = 0, Jump = 0, Doors = 0; Vec Pos, Vel, Ang; Quat Rot; double Steer = 0, Rpm = 0, Throttle = 0, Pedal = 0, Blip = 0, Column = 0, Window = 0; uint8_t Lamps = 0; int Gear = 1; bool bBrake = false, bLights = false, bAir = false, bOff = false, bTalks = false, bHorn = false, bRaces = false, bChute = false; /* its parachute is out */ // bRaces: the police leave them alone
		std::array<double, 4> Drop{}; std::array<double, 2> Omega{}, Slide{};
		static CarNow Of(const CarPhysics& C); std::vector<uint8_t> Pack() const; static std::optional<CarNow> Read(std::span<const uint8_t> From);
	};
	void Follow(CarPhysics& C, Puppet& P, const CarNow& N); // what the car is doing, once the puppet has taken where it is: revs, gear, wheels, sound
	// The traffic around one player, in pieces that each fit into one packet, so that a lost one costs little.
	std::vector<std::vector<uint8_t>> PackRoad(const std::vector<Told>& List, double T, uint8_t Trip); struct RoadNews { double T = 0; uint8_t Trip = 0; std::vector<Told> List; }; std::optional<RoadNews> ReadRoad(std::span<const uint8_t> From);

	// Room codes: no letters or digits that are easily mixed up when read out loud. A name: no control characters, 18 at most.
	std::string NewCode(uint32_t Luck); std::string CleanCode(const std::string& Typed); std::string CleanName(const std::string& Typed);
}
