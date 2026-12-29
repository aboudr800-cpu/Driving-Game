// What a car's own speakers and its cabin make of the music, heard from its driver's seat: how deep they go, where the doors ring, when small ones begin to strain, what comes back off the glass, which one is nearer; and the player's bass, mids, treble, balance and how much louder it gets with speed. The browser game's src/speakers.js.
// Plain C++, no Unreal; tested by unreal/Tests/Ambient.cpp, and tools/unreal/match_ambient.mjs compares the settings of every car with the browser. Set from the game, Run in place on the music alone, from the sound card's thread.
#pragma once
#include <array>
#include <string>
#include "Air.h"

namespace Ride
{
	struct SpeakerSet { const char* Id; double Sub, Deep, Floor, BodyHz, BodyGain, BodySharp, Top, Drive, Room, Airy; bool bRight; double Trim; }; // Sub: decibels of deep bass at Deep Hz; Floor: nothing below; Body: where the doors ring; Top: how far the highs are softened; Drive: how soon they strain; Airy: how open the car is; bRight: the wheel is on the right; Trim: evens out loudness
	const SpeakerSet& SpeakersOf(const std::string& Id); // the M4's for a car nobody has measured
	struct SpeakerTune { double Floor = 10, Sub = 0, Body = 0, Top = 0, Room = 0, Drive = 0, Door = 20000, Across = 0, Near = 0, Late = 0, Level = 1; static SpeakerTune For(const SpeakerSet& S, bool bInside, double Open, double Strength); };
	struct CabinTone { double Sub = 0, Bass = 0, Mids = 0, Treble = 0, Balance = 0, SpeedLoud = 0; }; // decibels; -1 left to 1 right; how much louder at 70 metres a second
	struct SpeakersNow { std::string Id = "m4"; bool bInside = true; double Open = 0, Strength = 1, Speed = 0; CabinTone Tone; }; // Open: Shell::Open; Strength: the player's choice, 0 leaves the music as it is

	class CarSpeakers
	{
	public:
		explicit CarSpeakers(double Rate); void Set(const SpeakersNow& To); void Run(float* Stereo, int Frames);
	private:
		void Tune(bool bAtOnce); double Shape(double X) const; double Hz; std::mutex Door; SpeakersNow Now; bool bChanged = true, bFirst = true; SpeakerTune Is, Want; double DeepHz = 58, BodyHz = 170, BodySharp = .9, Deep = 58; int NearSide = 0; CabinTone Had; double Eq[4]{}, Pan = 0, Loud = 1;
		struct Ear { Biquad Floor, Sub, Body, Top, Door, Tones[4]; std::array<float, 4096> Line{}; double Low[6][2]{}; }; std::array<Ear, 2> Ears; size_t At = 0; struct Bounce { double Back, Gain, K; }; std::array<std::array<Bounce, 6>, 2> Bounces; std::vector<float> Curve; double CurveOf = -1; bool bIdle = false;
	};
}
