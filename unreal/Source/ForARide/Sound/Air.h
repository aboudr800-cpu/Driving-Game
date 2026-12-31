// What is in the air round the car: the city far off, gusts of wind, the rush and the buffeting of an open window, the window's motor, the wipers. And what the car's own shut windows leave of anything outside (Shell), which Passing and Echo use as well. The browser game's src/audio.js.
// Plain C++, no Unreal; tested by unreal/Tests/Ambient.cpp. Set once a picture from the game, Add from the sound card's thread.
#pragma once
#include <functional>
#include <mutex>
#include <vector>
#include "CarMixer.h"

namespace Ride
{
	// The car round the listener. Open: how much of the outside comes in, 0 to 1, see HeardOpen; Sealed: CarClips::Sealed, below 1 a better sealed cabin; Covered: how far in a tunnel, 0 to 1.
	struct Shell { bool bInside = false; double Open = 0, Sealed = 1, Covered = 0; double Gain() const { return bInside ? .62 + .63 * Open : 1; } double Top() const { return bInside ? 2600 * std::pow(Sealed, 1 - Open) * std::pow(5.4, Open) : 18000; } static double HeardOpen(double Airy, double Window, double Ajar = 0) { return Clamp(std::max(Airy + (1 - Airy) * Window, Ajar * 1.6), 0, 1); } }; // Airy: CarClips::Airy; Window: how far it is down; Ajar: how far a door stands open
	using WavLoader = std::function<bool(const std::string&, Recording&)>; // finds a recording by its name

	// A recording that goes on for ever: a quarter of a second at its end is the same as at its beginning. Whole: seconds until it repeats.
	class EndlessClip { public: bool Read(const WavLoader& Load, const std::string& Name, double Whole_) { Whole = Whole_; return Load(Name, R) && double(R.Data.size()) > (Whole + .2) * R.Rate; } bool Ready() const { return !R.Data.empty(); } double Rate() const { return R.Rate; } double Start(double Dice) const { return (.15 + Dice * Whole) * R.Rate; } float Next(double& At, double Step) const { const auto K = size_t(At); const float F = float(At - double(K)), V = R.Data[K] + (R.Data[K + 1] - R.Data[K]) * F; At += Step; if (At >= (.15 + Whole) * R.Rate) At -= Whole * R.Rate; return V; } private: Recording R; double Whole = 1; };

	struct AirNow { Shell Car; double Town = 0, Gust = 0, Speed = 0, Window = 0, Side = -1; bool bWinding = false; }; // Town: how close to a city, 0 to 1; Gust: metres a second; Speed: of the car; Window: the driver's, 0 shut to 1 down, on this Side (-1 left); bWinding: it is on its way
	class AirSound
	{
	public:
		AirSound(double Rate, const WavLoader& Load); int Missing = 0; void Set(const AirNow& To); void Wipe(double Water, double Seconds); // Wipe: one stroke of the wipers, there and back in so many seconds; Water: 0 dry glass, 1 streaming
		void Hall(double Loud) { const std::lock_guard<std::mutex> L(Door); Club = Clamp(Loud, 0, 1); } // Hall: the casino's own air, people and music, 0 to 1
		void Add(float* Out, int Frames);
	private:
		double Noise() { Seed = Seed * 1664525u + 1013904223u; return double(Seed >> 8) / 8388608 - 1; } double Hz; std::mutex Door; AirNow Now; EndlessClip City, Folk; double Club = 0, FolkIs = 0, FolkAt[2]{}, CityAt[2]{}, Is[5]{}, T = 0, Top = 18000; uint32_t Seed = 5; Biquad Shut[2], Gusts[2], Rush[2], Buffet, Motor; struct Stroke { double At = -1, Long = 0, Loud = 0; } Rub; Biquad Rubs;
	};
}
