// What walking, doors and the phone sound like, made from noise and little rings instead of recordings, so no two steps are the same. Plain C++. Tell from the game, Add from the sound card's thread, on top of the car.
#pragma once
#include <array>
#include <cstdint>
#include <mutex>
#include <vector>
#include "Foot/Walker.h"

namespace Ride
{
	enum class Little : uint8_t { DoorOpens, DoorShuts, Shutter, Tick, PhoneOut, Handle, HandleBack, DoorSwings, DoorStops,
		Cap, Hiss, Gulp, Ahh, Glass, Smash, Lid, LidShut, Spark, Flame, Draw, Blow, Cough, Paper, Tap, Drop, Stub, Burp, Fan,                                   // as HabitSound counts them (Foot/Habits.h)
		Slide, Chime, Suction, Clunk, BottleOut, Beep, Drawer, Keys, Bills, Coins, Rustle,
		Deal, Flip, Clack, Push, Knock, Roll, BallIn,
		Reel, ReelRuns, Win, WinBig, Pin, Clap };                                                                         // a table of the casino, as Net/Felt counts them
	class StepSound
	{
	public:
		explicit StepSound(double Rate) : Hz(Rate) {}
		void Tell(const Footfall& F, double Wet = 0); void Tell(Little What, double Loud = 1, double Pan = 0); // Loud, Pan: for what happens a few steps away, -1 left to 1 right. Wet: 0 a dry road, 1 standing rain
		void Add(float* Out, int Frames);                                     // left and right in turn; adds to what is there
	private:
		// One short burst: noise through a band, or a ring that dies away.
		struct Burst { double Wait = 0, Left = 0, Rise = 0, Dies = 0, Gain = 0, F = 0, Q = 0, Pan = 0, A1 = 0, A2 = 0, B0 = 0, Z1 = 0, Z2 = 0, Env = 0, Turn = 0; bool bRing = false, bOn = false; };
		void Put(double Wait, double Lasts, double Rise, double Freq, double Q, double Gain, double Pan = 0, bool bRing = false); double Luck() { Seed ^= Seed << 13; Seed ^= Seed >> 17; Seed ^= Seed << 5; return double(Seed) / 4294967296.0; } double Noise() { Hiss ^= Hiss << 13; Hiss ^= Hiss >> 17; Hiss ^= Hiss << 5; return double(Hiss) / 2147483648.0 - 1; }
		double Hz; uint32_t Seed = 77, Hiss = 12345; std::mutex Door; std::vector<Burst> New; std::array<Burst, 96> On{};
	};
}
