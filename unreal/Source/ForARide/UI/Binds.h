// Which key and which controller button does what in the car. Every one can be changed; a button can do one thing when it is tapped and another when it is held. Keys go by Unreal's names for them. Plain C++, no Unreal; tested by unreal/Tests/Binds.cpp. The browser game's src/binds.js.
#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace Ride
{
	enum class Job : uint8_t { Throttle, Brake, Left, Right, Handbrake, ShiftUp, ShiftDown, Gearbox, Camera, LookBack, Glance, LookUp, FullMap, MiniMap, Reset, Home, NextCar, Lights, Wipers, Window, Dome, MapLight, Leds, LedColor, LedBright, Stars, Hazard, Horn, PlayMusic, NextSong, LastSong, Louder, Quieter, Mute, Voice, NearVoice, GetOut, Race, RaceType, Chute, Many }; // Chute: on a controller it opens by itself, on the brakes past the finish line
	struct JobInfo { const char* Id; const char* Name; const char* Group; bool bSteady; double Hold; }; const JobInfo& InfoOf(Job J); // bSteady: it lasts as long as the key is down. Hold: seconds a controller's button has to be held for it, so that a tap of the same button can do something else
	class Binds
	{
	public:
		using Row = std::vector<std::string>; std::array<Row, size_t(Job::Many)> Keys, Pad; int Preset = 0; Binds() { Take(0); } void Take(int Nr); static constexpr int Own = 2; static const char* PresetName(int Nr); // 0 the usual one, 1 as in Forza Horizon, 2 the player's own
		void Bind(Job J, const std::string& Key, bool bPad); std::string Says(Job J, bool bPad) const; static std::string Nice(const std::string& Key); std::string Text() const; void Read(const std::string& From); // Bind: takes the key off whatever had it
		bool operator==(const Binds&) const = default;
	};
	class KeyWatch // turns what is down in this picture into what was asked for
	{
	public:
		void Step(const Binds& B, double Dt, const std::function<bool(const std::string&)>& Down); bool Hit(Job J) const { return Hits[size_t(J)]; } bool Down(Job J) const { return Held[size_t(J)]; } bool bPadLast = false; void Clear() { Hits = {}; Held = {}; Since.clear(); bFresh = true; } // Clear: keys that are still down from something else do not count until they have been let go
	private:
		struct One { std::string Key; double T = 0; bool bUsed = false; }; std::vector<One> Since; std::array<bool, size_t(Job::Many)> Hits{}, Held{}; bool bFresh = false;
	};
}
