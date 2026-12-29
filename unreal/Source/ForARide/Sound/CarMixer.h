// Turns what CarSound wants to hear into sound: plays all recordings in step, filters and mixes them, and adds tyres and wind. Plain C++, tested by unreal/Tests/Mixer.cpp; RideSound gives the result to Unreal.
#pragma once
#include <functional>
#include <memory>
#include <mutex>
#include "../Driving/RideMath.h"
#include "CarSound.h"

namespace Ride
{
	struct Recording { std::vector<float> Data; double Rate = 32000; bool Read(const uint8_t* Bytes, size_t Size); }; // a 16-bit WAV with one channel

	struct Biquad
	{
		double B0 = 1, B1 = 0, B2 = 0, A1 = 0, A2 = 0, X1 = 0, X2 = 0, Y1 = 0, Y2 = 0;
		void LowPass(double Hz, double Rate); void BandPass(double Hz, double Sharp, double Rate); void Set(const Shelf& S, double Rate);
		double Next(double X) { const double Y = B0 * X + B1 * X1 + B2 * X2 - A1 * Y1 - A2 * Y2; X2 = X1; X1 = X; Y2 = Y1; Y1 = Y; return Y; }
	};

	// What the car does besides its engine: how hard the tyres slide (0 to 1 and more), its speed in m/s, how wet the road is.
	struct RoadNoise { double Slide = 0, Speed = 0, Wet = 0; bool bAir = false; };

	class CarMixer
	{
	public:
		CarMixer(const CarSpec& Spec, const std::function<bool(const std::string&, Recording&)>& Load, double Rate); // Load finds a recording by its name
		void SetTaste(const ExhaustTaste& T) { const std::lock_guard<std::mutex> L(Door); Sound.Taste = T; } void Tell(double Dt, const EngineState& Car, const RoadNoise& Road); // from the game, once a frame
		void Fill(float* Out, int Frames);                                   // from the sound card's thread: left and right in turn
		int Missing = 0;

	private:
		struct Playing { const Recording* From = nullptr; double At = 0, Gain = 0, Pitch = 1, Wait = 0, Hz = 20000; bool bOn = false; Biquad Low; };
		const Recording* Find(const std::string& Name, const std::function<bool(const std::string&, Recording&)>& Load);
		double Noise() { Seed = Seed * 1664525u + 1013904223u; return double(Seed >> 8) / 8388608 - 1; }

		std::mutex Door; CarSound Sound; const CarClips* Set = nullptr; std::vector<std::pair<std::string, std::unique_ptr<Recording>>> Held; double Rate = 48000; uint32_t Seed = 9; size_t Outside = 0; // the first Outside loops are heard from outside
		std::array<Voice, CarSound::MaxVoices> Told; std::array<Hum, 3> Calm; std::array<double, 4> Cabin{18000, 1, 18000, 1}; RoadNoise Road;
		std::array<Playing, CarSound::MaxVoices> Voices; std::vector<Biquad> Eq[2]; Biquad Softer[3]; Biquad OutsideLow, PipeLow, Squeal[2], Roar[2], Wind[2], Softly[2]; double Blown = 0, Open = 0; bool bIn = false; /* the wind's own clock; and how the listener sits: in the car, and how far a window is open */ std::array<double, 3> Beside{}; double Duck = 1, Pipe = 1, Loud = 0;
	};
}
