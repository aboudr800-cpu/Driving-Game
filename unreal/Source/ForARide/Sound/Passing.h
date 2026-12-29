// Other cars on the road as one hears them: tyres, the rush under them, engine, a lorry's diesel, and their horns. Every car is one place in the world. It is heard as late as its sound needs to get here, so its pitch bends by itself as it goes by; each ear has it a little sooner or later and brighter or duller than the other, as a head does it; the road throws it back once more. So it passes beside the listener and not inside their headphones.
// Plain C++, no Unreal; tested by unreal/Tests/Ambient.cpp. The browser game's src/audio.js, traffic(), with ears added. Set once a picture from the game, Add from the sound card's thread.
#pragma once
#include <array>
#include <atomic>
#include <cstdint>
#include "Air.h"

namespace Ride
{
	struct PassingCar { uint64_t Id = 0; double Right = 0, Up = 0, Ahead = 5, Speed = 0, Acc = 0, Length = 4.6, Loud = 1; bool bHeavy = false, bSlow = false; }; // Right, Up, Ahead: metres from the listener, the way the head is turned; Speed: metres a second; Acc: -1 to 1; bHeavy: a lorry or a bus; bSlow: a van; Loud: the player's choice
	class PassingSound
	{
	public:
		static constexpr int Most = 9; static constexpr double Reach = 190; PassingSound(double Rate, const WavLoader& Load); int Missing = 0; // the closest nine within so many metres
		void Set(const std::vector<PassingCar>& Cars, const Shell& Car); void Horn(double Right, double Ahead, bool bHeavy, double Dice); void Add(float* Out, int Frames); int Heard() const { return Now; } // Dice: 0 to 1, no two horns alike
	private:
		struct HeadNow { double Late = 0, High[2]{1, 1}, Gain[2]{1, 1}; }; static HeadNow HeadFor(double Right, double Ahead);
		struct One { uint64_t Id = 0; bool bUsed = false, bNew = false; PassingCar At; double Far = 100, Late = 0, LateSoft = 0, Vol = 0, Tyres = 0, Low = 0, Motor = 0, Diesel = 0, Lag = 0, High[2]{}, Ear[2]{}, Lp[2]{}, TyreAt = 0, DieselAt = 0, Phase = 0, Up = 0, Up2 = 0, Deep = 0, Deep2 = 0, Saw = 0, Saw2 = 0; std::vector<float> Line; size_t Head = 0; };
		struct Toot { double At = -1, Long = 0, Loud = 0, Pitch[3]{}, Phase[3]{}, Low = 0, Lag = 0, Gain[2]{}; int Tones = 0; size_t Head = 0; double Cut = 2600; std::array<float, 64> Line{}; };
		double Hz; std::mutex Door; EndlessClip TyreClip, Truck; std::array<One, size_t(Most)> All; std::array<Toot, 3> Toots; int NextToot = 0; std::atomic<int> Now{0}; Shell Around; Biquad Shut[2]; double Top = 18000, Gain = 1; uint32_t Seed = 41; std::vector<float> Bus;
	};
}
