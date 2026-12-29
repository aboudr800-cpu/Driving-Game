// The world answering back: rock faces that return the sound of one's own car from where they stand, as late as they are far; the thin tail as it wanders on between the hills; and a tunnel, whose walls hand everything back, first in hard slaps and then in a long dull roar. The browser game's src/echo.js and the tunnel of src/audio.js.
// Plain C++, no Unreal; tested by unreal/Tests/Ambient.cpp, and tools/unreal/match_ambient.mjs compares where the walls are found, and how they answer, with the browser. Look and Set once a picture from the game, Run from the sound card's thread.
#pragma once
#include <array>
#include <atomic>
#include "Air.h"

namespace Ride
{
	struct RockFace { double Angle = 0, Far = 420, Back = 0; }; // which way, 0 to -z and round to the right; metres; how well it reflects, 0 to 1
	struct RockAnswer { double Delay = 0, Level = 0, Tone = 9500; }; // seconds, loudness, how much of the brightness is left, in Hz
	class RockEars // keeps looking round the car, a few directions each picture
	{
	public:
		static constexpr int Rays = 12, Voices = 3; static constexpr double Reach = 420, Gap = .06; using Heights = std::function<double(double X, double Z)>; RockEars(); std::array<RockFace, size_t(Rays)> Walls;
		void Look(const Heights& Land, const Vec& At, int Count = 2); static RockFace Find(const Heights& Land, const Vec& At, double Angle); static RockAnswer Answer(const RockFace& W); static std::vector<int> Pick(const std::array<RockFace, size_t(Rays)>& All); // Pick: the few that are heard, the loudest first
	private:
		int Next = 0;
	};

	// A room without an end to its walls: eight paths of different lengths that feed each other. It fades by so many nepers a second, sooner in the highs.
	class EchoTail { public: void Open(double Rate, double Fade, double Dull, double Energy, double Wait); void Next(double In, double& L, double& R); bool Quiet() const { return Left <= 0; } private: struct Path { std::vector<float> Line; size_t At = 0; double Low = 0; float Gain = 0; }; std::array<Path, 8> P; std::vector<float> Before; size_t Head = 0; double K = 1, Size = 1; int Left = 0; double Hold = 0; };

	struct EchoNow { std::array<RockFace, size_t(RockEars::Rays)> Walls; double RightX = 1, RightZ = 0, Rock = 1; Shell Car; }; // RightX, RightZ: the listener's right in the world; Rock: the player's choice of how loud the rocks answer, 0 on a map without any
	class EchoSound
	{
	public:
		explicit EchoSound(double Rate); void Set(const EchoNow& To); void Run(float* Stereo, int Frames); // Run: in place, on the sound of one's own car and nothing else: music does not come back from rocks
	private:
		struct One { double Delay = 0, Level = 0, Tone = 8000, Pan = 0, WantLevel = 0, WantDelay = 0, WantTone = 8000, WantPan = 0, Low[4]{}, Lost = 0; bool bMoves = false; }; void Tune(double Dt);
		double Hz; std::mutex Door; EchoNow Now; std::vector<float> Line, Slap; size_t At = 0; std::array<One, size_t(RockEars::Rays)> On; std::vector<int> Heard; double PickIn = 0, Out = 0, Wander = 0, Tunnel = 0, Boom = 0, Lift = 1, Hp = 0, Hp2 = 0; EchoTail Hills, Hall; Biquad Room[2]; struct Tap { size_t Late[2]; float Gain; }; std::vector<Tap> Taps;
	};
}
