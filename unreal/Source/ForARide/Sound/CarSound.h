// What a car's engine, backfires and turbo play from moment to moment: which recordings, how fast, how loud and how dull. It makes no sound itself.
// The browser game's src/audio.js, turbo.js and overrun.js, sum for sum: tools/unreal/match_sound.mjs plays both the same drives and compares them.
// Not in it: tyres, wind, rain, traffic, the echo of tunnels and rock, and the filters that never change (Eq), which CarMixer puts on.
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>
#include "../Driving/CarSpec.h"

namespace Ride
{
	// Names are those of the files export_sounds.mjs writes. The clips of every car are in Sounds.inc.
	struct LoopClip { std::string Name; double Rpm = 0; };
	struct BangClip { std::string Name; double Length = 0; };                                        // seconds before its tail
	enum class Tilt : uint8_t { Low, High, Peak };
	struct Shelf { Tilt Kind; double Hz = 0, Gain = 0, Sharp = .7; }; // a filter that never changes; Gain in decibels
	struct CarClips
	{
		std::string Id; bool bRecorded = true; double BangLoud = 3, Clear = 0, Turbo = 0;
		double Airy = 0, Sealed = 1, Calmer = 0; // how much of the outside a car without a roof always lets in; below 1 a better sealed cabin; decibels taken off a supercharger's whine at the seat
		std::array<double, 4> Scale{};          // the car's idle, the recording's, a speed near the top, the recording's; all 0 when they agree
		std::vector<LoopClip> Loops[2][2];      // [heard inside][off the gas], slowest first
		std::vector<BangClip> Bangs; std::vector<std::string> Booms; // booms only where the car has no backfires of its own
		std::string Spool, Flutter;
		std::vector<Shelf> Eq[2];               // [heard inside], in this order
	};
	const std::vector<CarClips>& Clips();

	// The car at this moment, straight from CarPhysics. Speed is the length of Vel; Window 0 is shut, 1 open; Bend is the change in pitch as it comes or goes.
	struct EngineState { double Rpm = 0, Throttle = 0, Pedal = 0, Blip = 0, ShiftLeft = 0, Speed = 0; bool bInside = false; double Window = 0, Bend = 1; };

	// How long the pops go on after letting go of the gas, in seconds, and how wild they are: 0 silent, 1 normal, 2 wild.
	struct ExhaustTaste { double Long = 4, Hard = 1; };

	struct Voice
	{
		const std::string* Clip = nullptr; double Pitch = 1, Gain = 0, Filter = 20000; // the filter is a low pass, in Hz
		bool bStart = false; double Delay = 0;                                          // a backfire or flutter begins, this many seconds after this update
		double Level = 0, Length = 0;                                                   // how hard a backfire is, above .34 it throws a flame, and how long
	};
	struct Hum { double Hz = 350, Gain = 0, Sharp = 1; }; // a peak filter that follows the engine; Gain in decibels

	class CarSound
	{
	public:
		static constexpr size_t MaxLoops = 56, Shots = 8, FirstShot = MaxLoops, FirstFlutter = FirstShot + Shots, SpoolVoice = FirstFlutter + 2, MaxVoices = SpoolVoice + 1;

		explicit CarSound(const CarSpec& Spec, uint32_t TurboSeed = 11);
		void Update(double Dt, const EngineState& Car); // once a frame; the first one starts everything, with Dt 0

		// Loops first, those for outside before those for the seat; start them all at the same instant and never stop them, or they drift apart and cancel each other.
		std::array<Voice, MaxVoices> Voices; size_t LoopCount = 0;
		std::array<Hum, 3> Calm;                                  // on the loops for the seat: a supercharger's whine, softer
		double OutsideFilter = 18000, PipeGain = 1, PipeFilter = 18000; // what the cabin does to the loops from outside and to the backfires
		double Duck = 1;                                          // everything but the backfires makes way for them
		double Load = 0; ExhaustTaste Taste;

	private:
		struct Goal { double Pitch = 1, Gain = 0, Filter = 350; };
		struct Turn { double At = 0, To = 1, K = 1; };

		double Random();
		void Loops(const EngineState& Car, double R);
		void Overrun(const EngineState& Car, double R);
		void Pop(double Delay, double Level);
		void Shot(const std::string& Clip, double Delay, double Pitch, double Gain, double Filter, double Level, double Length);
		void MakeWay(double From, double To, double K, double Until, double Back);
		void Turbo(double Dt, double Step, const EngineState& Car);
		void Hush(double K);

		CarSpec Spec; const CarClips* Set = nullptr; std::array<Goal, MaxLoops> Goals; std::array<Hum, 3> CalmGoals; double OutsideGoal = 18000, PipeGoal = 1, PipeFilterGoal = 18000;
		std::array<Turn, 16> Turns; size_t TurnCount = 0; Turn Way; double Clock = 0;
		int64_t Seed = 7, TurboSeed = 11; double Tick = 0, Heat = 0, Slow = 0, Wait = 0, Press = 0, Since = 0, LastV = -1, LastBlip = 0, DownWait = 0, Busy = 0; int Burst = 0, Down = 0, LastPop = -1; bool bLastShift = false; size_t NextShot = 0;
		double Spin = 0, TurboOut = 1, TurboGoal = 1, Whistle = 0, WhistleGoal = 0, SpoolGoal = 1; bool bArmed = false; int Fluttering = -1; std::array<double, 2> FlutterGain{}, FlutterK{}, FlutterLeft{};
	};
}
