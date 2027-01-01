// A thunderstorm: when it flashes, where, how a bolt looks, and what is heard of it - thunder that comes later the further away it struck, rain on the road and drumming on the roof. The browser game's src/weather.js and src/audio.js, with bolts one can see added.
// Plain C++, no Unreal; tested by unreal/Tests/Storm.cpp. Step from the game; Set and Clap from the game, Add from the sound card's thread.
#pragma once
#include <array>
#include <functional>
#include <mutex>
#include <vector>
#include "Driving/RideMath.h"
#include "Sound/CarMixer.h"

namespace Ride
{
	struct Bolt { double Away = 1000, Way = 0; std::vector<std::array<Vec, 2>> Parts; std::vector<double> Thick; }; // Way: which way from the player, as a car's yaw; Parts: from the cloud down to the ground, metres, its foot in the middle; Thick: metres
	class Storm
	{
	public:
		std::function<double()> Random; bool bLed = false; double Strength = 0;                                               // Strength: 0 no storm, 1 one overhead every ten seconds or so. bLed: another computer says when it strikes
		void Step(double Dt); void Strike(double Away, double Way); double Flash() const { return Light; }                       // Flash: 0 to 1, flickering
		std::function<void(const Bolt&)> OnStrike; std::vector<std::array<double, 2>> Due;                                     // Due: thunder that arrives now, how far off and which way, until taken away
		static constexpr double Unit = 12; static double WayOf(int Nr) { return std::remainder(Nr * 2.399963, 2 * Pi); } // a strike has a number: so many times twelve metres away, and a direction that follows from it
		static Bolt Draw(double Away, double Way, const std::function<double()>& Random); const Bolt& Now() const { return Last; } double Seen() const { return Shown; } // Seen: how bright the bolt itself still is
	private:
		struct Roll { double Wait, Away, Way; }; std::vector<Roll> Rolls; std::vector<double> Again; double Light = 0, Shown = 0, Next = 4; Bolt Last;
	};

	class StormSound
	{
	public:
		using Loader = std::function<bool(const std::string&, Recording&)>; StormSound(double Rate, const Loader& Load); int Missing = 0; // near-0.wav and so on
		void Set(double Rain, double Speed, bool bInside, double Covered); void Clap(double Away, double Pan, double Dice, double Covered = 0);    // Covered: in a tunnel, 0 to 1
		void Add(float* Out, int Frames); struct Take { int Clip; double Loud, Top; }; static Take For(double Away, double Dice, int Before); // left and right in turn, adds to what is there. For: which recording, how loud, and how much of its height the air has left
	private:
		struct One { int Clip = -1; double At = 0, Step = 1, Loud = 0, Pan = 0; Biquad Low; }; double Hz; std::array<Recording, 5> Clips; std::mutex Door; std::array<One, 4> On; int Turn = 0, Before = -1; double Want[3]{}, Is[3]{}; uint32_t Seed = 77; Biquad Hiss[2], Roof[2], Tyre[2];
	};
}
