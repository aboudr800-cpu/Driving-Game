// Playing together: who is in the room and which of them is the host, friends' cars, doors and feet, one shared road, one shared police. There is no game server: every computer talks to every other, drives its own car and works out its own forces; the host's also runs traffic and police and says which map, weather and how much of everything. When the host leaves, the one who has been here longest goes on with the same cars on the road.
// Plain C++, no Unreal; tested by unreal/Tests/Party.cpp over lines that are slow, lose things and mix them up. How the bytes travel is somebody else's job (Carrier): Steam or plain UDP, see Game/RideParty. The browser game's src/net.js and src/party.js.
#pragma once
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include "Driving/Puppet.h"
#include "Net/StoodStill.h"
#include "Net/Wire.h"
#include "Police/Patrol.h"

namespace Ride
{
	struct Carrier { virtual ~Carrier() = default; virtual void Send(PeerId To, std::span<const uint8_t> What, bool bSure) = 0; }; // bSure: it has to arrive, and in order; the rest is worthless when late and never sent again
	struct WorldNow { std::string Map; int Mood = 0, Police = 3; double Amount = 1; bool bBumps = true; uint16_t Trip = 0; bool operator==(const WorldNow&) const = default; }; // what the host decides for everybody. Trip counts the maps they have been to together
	enum class Said : uint8_t { Theft = 1, Wave, Strike }; // Theft: the clerk has called the police. Strike: lightning, by its number, only from the host

	struct Friend
	{
		PeerId Id = 0; int Nr = 1; std::string Name = "Driver", Wears, Film; double FilmAt = 0, FilmT = 0, FilmLoud = 0; bool bFilm = false, bHouse = false; /* bHouse: their music, video or not, plays in the casino and not in their car */ uint8_t How = 3; /* Film: the video on their screen, FilmAt: how far it was at FilmT of this clock; How: the way of their last word */ uint32_t Rank = 0; bool bKnown = false, bAsleep = false; double Seen = 0, Lag = .05, Skew = 0, Best = 1e9; bool bSkew = false; // Nr: 1 to 4, their number on this computer. Rank: the lower, the longer they have been here
		std::unique_ptr<CarPhysics> Car; Puppet Pull; Doors Door; CarNow Last; bool bHere = false, bApart = false; uint32_t Dressed = 0; // bHere: on the same map, and heard of. Dressed goes up whenever they changed something about their car
		Afoot Feet, FeetWas; double FeetT = 0, FeetWasT = 0; bool bWalks = false; PeerId Rides = 0; Afoot Shown(double Now) const; // bWalks: not at their own wheel. Rides: in whose car they are
		uint8_t DoorKnown = 0; double DoorHold = 0; std::vector<uint8_t> Hands; uint32_t HandsNr = 0; double Loud = 0; /* their music, 0 to 1.5 */ // Hands: what they hold and do with it, for Habits::Follow; its number goes up with every message
		 Vec Pushed, Moved; double Spun = 0, Hit = 0, SaidT = -1e18, CopsT = -1e18; // Pushed to Hit: what the host's police did to them since they were last told; CopsT: when the last news of the police was sent, SaidT: the last piece of voice, both by their clock
		bool Visible() const { return bKnown && bHere && Car && Pull.Quiet < 6; }
	};

	class Party
	{
	public:
		static constexpr int Most = MostPlayers; // players in a room, oneself among them
		Party(PeerId Mine, Carrier& Through, double Now, bool bMade); ~Party(); std::function<void()> OnEnd, OnOver; /* the room is about to be gone: for Net/Race, and for Race/Meet */ // bMade: this room is ours; otherwise somebody should be here already
		struct Stage { const RideMap* Map = nullptr; CarPhysics* Car = nullptr; Traffic* Road = nullptr; Patrol* Police = nullptr; Doors* Door = nullptr; }; // what is on this computer. Everything may be missing while a map is loading
		void Enter(const Stage& What); void Leave(); void SetCar(CarPhysics& Mine) { On.Car = &Mine; }                          // onto a map that has been loaded, and off it; another car
		std::function<CarSpec(const std::string& Wears)> SpecFor; std::function<void(const WorldNow&, bool bMap)> OnWorld; std::function<void(const std::string&)> Tip; std::function<void(Friend&, Said, int)> OnSay; std::function<void(Friend&, std::span<const uint8_t>)> OnVoice, OnMusic, OnRace, OnTimes, OnMeet, OnCasino, OnFloor, OnHome, OnShow; std::function<void()> OnShut, OnShutFloor, OnShutHome, OnShutShow; /* the same as OnEnd, for the casino */ std::function<void(Friend&)> OnMet, OnGone; std::map<PeerId, int> Wins; bool bRaces = false; std::optional<Vec> Booth; /* where this player's music plays instead of in their car: at their party */ const std::string& Called() const { return Name; } void SayRace(const std::vector<uint8_t>& B, PeerId To = 0) { for (const auto& F : Crew) if (F->bKnown && (!To || F->Id == To)) Post(F->Id, B, true); } void Drop(const std::vector<uint8_t>& B, PeerId To) { Post(To, B, false); } /* Drop: may get lost, for what is old a moment later anyway */ /* for Net/Race, and for the board of lap times (Race/Laps): what it hears and says, to one or to all; who has come and who goes; races won since the room was opened; whether the player is in one */ std::function<std::vector<uint8_t>()> SkyOf; std::function<void(std::span<const uint8_t>)> OnSky; void TellSky() { if (bHost) for (const auto& F : Crew) Worlds(F->Id); } // SkyOf: the host's clock and weather, sent along with the world every few seconds; OnSky: that of the host has come; TellSky: at once, after a change

		void Met(PeerId Who); void Lost(PeerId Who); void Heard(PeerId From, std::span<const uint8_t> What, double Now); // from the line
		void Tell(const std::string& Name, const std::string& Wears); void SetWorld(WorldNow To); void Say(Said What, int More = 0); void Talk(std::span<const uint8_t> Voice, double Now, uint8_t How = 3); void Film(const std::string& Id, double At, bool bPlays, double Loud, bool bHouse = false); bool Near() const; void Play(double Loud, std::span<const uint8_t> Piece); // Near: somebody could hear this car's music, and Play sends it to them; about oneself; the host about everything; a small thing that happened; a piece of voice, and How it goes (Sound/VoiceAir.h: to everyone over the radio, or only to who is close by); Film: the video on this car's screen, for those who sit in it or stand near
		void Before(double Dt); void After();                                                                              // around every step of the driving model: Before after the own car has moved and before traffic and police, After when everybody has
		struct Mine_ { bool bChute = false, bBrake = false, bLights = false, bTalks = false, bHorn = false, bWalks = false; Afoot Feet; int InCar = 0; double Window = 0; uint8_t Lamps = 0; std::vector<uint8_t> Hands; }; void Send(double Now, const Mine_& Me); // once a picture. InCar: the Nr of the friend whose car one sits in, or 0

		bool Host() const { return bHost; } PeerId HostId() const { return Boss; } const WorldNow& World() const { return Is; } PeerId Me() const { return I; } bool Alone() const; const std::vector<std::unique_ptr<Friend>>& All() const { return Crew; } Friend* Find(PeerId Who); Friend* Nr(int N); std::string Trouble;
		std::vector<NearCar> Cars(); std::optional<Place> Beside(const Friend& F, double& Speed) const; Place Slot(const Place& Start) const; // friends' cars with their doors, for Foot; a free place next to a friend, and how fast one should be going there; and where a newcomer parks
		uint8_t Jump = 0; double Sent = 0;                                                                                  // goes up by itself when the car is put somewhere else; bytes sent so far

	private:
		bool Hears(const Friend& F) const; void Post(PeerId To, const std::vector<uint8_t>& B, bool bSure) { Sent += double(B.size()); Out.Send(To, B, bSure); } void Hello(PeerId To); void Elect(); void Worlds(PeerId To); void Greeted(Friend& F, Reader& R); double Since(const Friend& F, double T) const; void Dress(Friend& F); void Gone(Friend& F); uint8_t TripNow() const { return On.Car ? uint8_t(Is.Trip) : uint8_t(OldTrip); }
		PeerId I; Carrier& Out; Stage On; std::vector<std::unique_ptr<Friend>> Crew; WorldNow Is; uint16_t OldTrip = 0xFFFF; uint32_t Rank = 0; PeerId Boss = 0; bool bHost = true, bTold = false; std::string Name = "Driver", Wears; StoodStill Look_; double Clock = 0, Ended = 0, Frame = 0, Began = 0, Beat = -9, CarAt = -9, FeetAt = -9, HandsAt = -9, HandsOn = -9, RoadAt = -9, CopsAt = -9, WorldAt = -9; int Round = 0; uint8_t WasDoing = 0; Vec Was; bool bWas = false; std::vector<const CarPhysics*> Theirs;
	};
}
