// What walking, doors, drinks, cards, chips and crashes sound like. Real recordings (unreal/Sounds, made by tools/unreal/sounds.py), several takes of each: never the same one twice in a row, and each time a little higher or lower, louder or softer.
// What has no recording yet is made from noise and little rings instead. Plain C++. Tell from the game, Add from the sound card's thread, on top of the car.
#pragma once
#include <array>
#include <atomic>
#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>
#include "Foot/Walker.h"

namespace Ride
{
	enum class Little : uint8_t { DoorOpens, DoorShuts, Shutter, Tick, PhoneOut, Handle, HandleBack, DoorSwings, DoorStops,
		Cap, Hiss, Gulp, Ahh, Glass, Smash, Lid, LidShut, Spark, Flame, Draw, Blow, Cough, Paper, Tap, Drop, Stub, Burp, Fan,                                   // as HabitSound counts them (Foot/Habits.h)
		Slide, Chime, Suction, Clunk, BottleOut, Beep, Drawer, Keys, Bills, Coins, Rustle,
		Deal, Flip, Clack, Push, Knock, Roll, BallIn,
		Reel, ReelRuns, Win, WinBig, Pin, Clap };                                                                         // a table of the casino, as Net/Felt counts them
	const char* NameOf(Little What); const char* NameOf(Sole On); // as the pack of recordings calls them
	class StepSound
	{
	public:
		explicit StepSound(double Rate) : Hz(Rate) {}
		bool Fill(const std::string& Name, std::vector<float> Data, double Rate, double Loud = 1); size_t Takes(const std::string& Name) const { const auto I = Shelves.find(Name); return I == Shelves.end() ? 0 : I->second.All.size(); } // Fill: one more take of it, before anything is told; the quiet before and after it goes
		void Bang(double Speed, double Pan = 0, bool bInside = false); void Cone(double Speed, double Pan = 0); // Bang: the car hits something, so many metres a second into it; may be told every picture, a long scrape is not a hundred crashes. Cone: one is knocked over
		void Tell(const Footfall& F, double Wet = 0); void Tell(Little What, double Loud = 1, double Pan = 0); // Loud, Pan: for what happens a few steps away, -1 left to 1 right. Wet: 0 a dry road, 1 standing rain
		void Add(float* Out, int Frames);                                     // left and right in turn; adds to what is there
	private:
		// One short burst: noise through a band, or a ring that dies away.
		struct Burst { double Wait = 0, Left = 0, Rise = 0, Dies = 0, Gain = 0, F = 0, Q = 0, Pan = 0, A1 = 0, A2 = 0, B0 = 0, Z1 = 0, Z2 = 0, Env = 0, Turn = 0; bool bRing = false, bOn = false; };
		void Put(double Wait, double Lasts, double Rise, double Freq, double Q, double Gain, double Pan = 0, bool bRing = false); double Luck() { Seed ^= Seed << 13; Seed ^= Seed >> 17; Seed ^= Seed << 5; return double(Seed) / 4294967296.0; } double Noise() { Hiss ^= Hiss << 13; Hiss ^= Hiss >> 17; Hiss ^= Hiss << 5; return double(Hiss) / 2147483648.0 - 1; }
		// One take of a recording that is being played.
		struct Take { std::vector<float> Data; double Rate = 48000, Loud = 1; }; struct Shelf { std::vector<std::shared_ptr<const Take>> All; size_t Last = ~size_t(0); }; std::map<std::string, Shelf> Shelves;
		struct Spin { std::shared_ptr<const Take> Is; double Wait = 0, At = 0, Step = 1, L = 0, R = 0, Dull = 1, Was = 0; }; std::vector<Spin> Next; std::array<Spin, 40> Play{};
		bool Pick(const std::string& Name, double Loud, double Pan = 0, double Pitch = 1, double Top = 20000, double Wait = 0); std::atomic<int64_t> Now{0}; int64_t BangAt = -1000000; double BangWas = 0; // Top: how high it still goes, Hz; Now: frames played so far
		double Hz; uint32_t Seed = 77, Hiss = 12345; std::mutex Door; std::vector<Burst> New; std::array<Burst, 96> On{};
	};
}
