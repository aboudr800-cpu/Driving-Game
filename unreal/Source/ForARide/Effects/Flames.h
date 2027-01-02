// Fire from the exhaust: the unburnt fuel of a backfire. A flash for one picture, a tongue that is blue at the pipe and orange at its tips with smaller ones licking about it, sparks from the wildest cars, hot air that makes the road behind it swim, and the light all of it throws. No two are alike. The Lamborghini burns hotter: a white and blue jet with balls of fire bursting off it.
// When it bangs is worked out by CarSound, the very sums that make the sound, so fire and bang are one. Plain C++, no Unreal; tested by unreal/Tests/Effects.cpp. The browser game's src/flames.js.
#pragma once
#include <vector>
#include "Sound/CarSound.h"
#include "Spots.h"

namespace Ride
{
	struct PipeBang { double Loud = 0, Long = 0; }; // 0 to 1; seconds it holds
	// Listens to a car's engine without making a sound. Give it what CarMixer::Tell gets, and it finds the same bangs.
	class PipeEar { public: explicit PipeEar(const CarSpec& Spec) : Sound(Spec) {} void Hear(double Dt, const EngineState& Car, std::vector<PipeBang>& Out); static PipeBang Of(const Voice& V) { return {Clamp((V.Level - .2) * 1.2, 0, 1), V.Length}; } static constexpr double Least = .34; CarSound Sound; };

	enum class FireKind : uint8_t { Tongue, Flash, Jet, Ball, Spark, Haze, Rag }; /* Rag: a scrap of orange fire torn off a long flame */
	struct FireCard { Vec At, Go; double Wide = .1, Age = 0, Loud = 1, Seed = 0; FireKind Kind = FireKind::Tongue; }; // from At along Go, Wide to each side; a Flash, a Ball and the Haze face the eye instead, Wide in each direction. Age: 0 to 1
	struct FireLight { Vec At; double R = 1, G = .5, B = .16, Power = 0; }; // Power: 0 to about 1.5
	class PipeFire // of one car
	{
	public:
		static constexpr size_t MostFlames = 10, MostSparks = 40; void Bang(const CarSpots& Car, const PipeBang& B, const CarFrame& Where, const Vec& Vel);
		void Step(double Dt, const CarSpots& Car, const CarFrame& Where, const Vec& Vel, std::vector<FireCard>& Out, FireLight& Light); bool Burns() const { return !On.empty() || !Sparks.empty(); } // Out is added to
		explicit PipeFire(uint32_t Dice = 1) : Seed(Dice * 2654435761u + 7) {}
		// Everything a car's bangs do, once a picture. With turbos the first bang after the driver lets go of the gas at 6000 rpm or more lights a torch two metres long from every pipe, which burns for .9 s and half a second longer for every 1000 rpm above that. It goes by the driver's foot, so neither a gear change nor the limiter lights one. While it burns, further bangs only feed it.
		void Hear(const CarSpots& Car, bool bTurbos, double Pedal, double Rpm, const std::vector<PipeBang>& Bangs, const CarFrame& Where, const Vec& Vel, bool bNear = true); static constexpr double TorchRpm = 6000, TorchLife = .9, TorchMore = .5; bool Torches() const { for (const Flame& F : On) if (F.bLong && F.Age < F.Life) return true; return false; }
	private:
		struct Lick { double Late, Long, Wide, Bend, Rise, Seed; }; struct Flame { Vec Tip, Way; double Age = 0, Life = .1, Loud = 1, Seed = 0; std::array<Lick, 3> Licks{}; bool bHot = false, bShown = false, bLong = false; }; struct Spark { Vec At, Vel; double Age = 0, Life = .4, Seed = 0; };
		double Random() { Seed = Seed * 1664525u + 1013904223u; return Seed / 4294967296.; } std::vector<Flame> On; std::vector<Spark> Sparks; uint32_t Seed; double High = 0; // how fast the engine ran when the gas was last down, until that has been burnt
	};
}
