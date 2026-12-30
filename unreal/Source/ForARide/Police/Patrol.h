// The police of one game: when a patrol comes, what the player is told about a chase, how long and how far it went, and the arrest at the end of it. The browser game's src/police/patrol.js without its drawing.
// Plain C++, no Unreal; tested by unreal/Tests/Patrol.cpp.
#pragma once
#include <functional>
#include <memory>
#include <unordered_map>
#include "Chase.h"
#include "Lights.h"

namespace Ride
{
	struct ChaseWords { std::string Head, Line; double Bar = 0; enum { Seen, Search, Lost, Caught } How = Seen; }; // Bar: 0 none; how close to being caught while they see one, how well hidden while they do not
	class Patrol
	{
	public:
		static constexpr double Scene = 5.5; static constexpr int Me = 0;                                                    // seconds under arrest; the player's own number
		Patrol(const RideMap& World, Traffic& Others, CarPhysics& Mine, const std::string& Level); void SetCar(CarPhysics& Mine); // the car has to be told of when it is another one
		void SetLevel(const std::string& Id); bool bOff = false;                                                            // easy, medium, hard, or off
		// One step, after the player's car and the traffic. Returns true once when somebody who was arrested is let go: the car belongs back at the start then.
		// Several players. The host's computer runs the police for everybody: Join and Leave friends, whose Id is 1 or more, and Begin for one of them. Guests are led: they Hear what the host says, know their own Id in it, and Step as ever.
		void Join(int Id, CarPhysics& Car_) { H->Join(Id, Car_); } void Leave(int Id) { H->Leave(Id); Arrests.erase(Id); } void Begin(int Id) { if (!bOff && !Arrests.count(Id)) H->Begin(Id); } void Again(int Id); void Lead(bool bOn); bool Led() const { return bLed; } void Hear(const PoliceNews& News, int Mine, double Age);
		bool Step(double Dt); void Begin() { if (!bOff && !Held() && !bLed) H->Begin(Me); } void Stop(); void Spare(bool bOn); // Spare: during a race they leave the player alone
		bool Held() const { return Arrest > 0; } double Since() const { return Arrest; } double Dark = 0, Turned = 0;        // Dark: how far the picture has faded, 0 to 1; Turned: where the camera begins to go round the car
		ChaseWords Says() const; std::function<void(bool bCaught, const std::string& Level, double Seconds)> Ended; /* a chase of the player's own is over: caught or got away, and how long it was */ std::vector<std::string> Tips; bool Active() const { return H->Active(Me); } bool Near(double Metres) const; // Tips: short words for once
		std::unique_ptr<Chase> H; std::unordered_map<int, LightBar> Bars; double Reach = 1;                                  // Reach: how far they see, less at night and in fog
	private:
		void Over(); bool Alone() const; bool bLed = false, bSpared = false; std::unordered_map<int, double> Arrests;
		void Told(News What, int Id); CarPhysics* Car; double Arrest = 0, Wait = 6, Time = 0, EndFor = 0; bool bRun = false; struct { double Time = 0, Way = 0, Top = 0; } Run; ChaseWords End; Vec Was; bool bWas = false;
	};
}
