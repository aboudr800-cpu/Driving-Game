// The lights inside a car: which there are, what is switched on, and how they come up, go out, breathe and follow the music. Worked alike by the car's own buttons, its screen, the keys, the steering wheel and the Garage. Plain C++, no Unreal; held against the browser game's src/cabinState.js and src/cabinMotion.js by tools/unreal/match_cabin.mjs.
#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>
#include "Driving/RideMath.h"

namespace Ride
{
	enum class Lit : uint8_t { Dome, MapL, MapR, Hazard, Ambient, Color, Bright, Mode, Stars, StarBright, Twinkle, Many }; enum class LedMode : uint8_t { Steady, Breathe, Flow, Music };
	struct NamedColor { uint32_t Rgb; const char* Name; }; extern const std::array<NamedColor, 9> LedColors; extern const std::array<const char*, 4> LedModes;
	struct CabinLook // what a player chooses for good; kept for each car and sent to friends
	{
		bool bLeds = true, bStars = true, bTwinkle = true; uint32_t Led = 0xb026ff; double Bright = .5, StarBright = .5; LedMode Mode = LedMode::Steady; bool operator==(const CabinLook&) const = default;
	};
	CabinLook CabinOf(const std::string& Car); // as it stands until the player changes something
	bool CabinHas(const std::string& Car, Lit K); // whether this car has such a light at all; colour, brightness and mode go with the strips

	class CabinState
	{
	public:
		std::string Car; CabinLook* Look = nullptr; uint32_t Version = 0; std::function<void(Lit)> Changed; std::array<bool, 4> Lamps{}; // Lamps: dome, both map lights and hazard lights: only on for a while, off again in the next car
		void Take(const std::string& Id, CabinLook& L) { if (Car != Id) Lamps = {}; Car = Id; Look = &L; Version++; }
		bool Has(Lit K) const { return CabinHas(Car, K); } double Get(Lit K) const; bool On(Lit K) const { return Get(K) > 0; } bool Set(Lit K, double V); bool Next(Lit K); std::string Say(Lit K) const; // Next: what one press does. Say: how it reads, "On", "50%", "Violet"
		uint8_t Pack() const { return uint8_t(int(Lamps[0]) | Lamps[1] << 1 | Lamps[2] << 2 | Lamps[3] << 3); } static std::array<bool, 4> Open(uint8_t N) { return {(N & 1) > 0, (N & 2) > 0, (N & 4) > 0, (N & 8) > 0}; }
	};
	const char* LitName(Lit K);

	// ---- how it moves: plain numbers
	enum class Fades : uint8_t { Dome, MapL, MapR, Ambient, Stars, Key }; double FadeTo(Fades K, double Now, double Want, double Dt);
	struct Glow { double Level = 1, Hue = 0; }; Glow ModeNow(LedMode M, double T, double N = 0, double Beat = 0); // N: the strip's number from the feet up; Hue: how far round the circle of colours
	struct BeatEar { double Most = 0, Mean = -1, Since = 9, Beat = 0, Aim = 0; double Follow(double Bass, double Dt); double Rest(double Dt); }; double CalmBeat(double T); // Follow: from how strong the bass is now. CalmBeat: for what cannot be listened to
	double HazardFlash(double T); int HazardRelay(double T); double HushTo(double Now, double Speed, double Dt); struct Hello { double Low = 1, High = 1, Dome = 0; }; std::optional<Hello> Welcome(double T); // the greeting on getting in after dark
	double PushNow(double T, double Up); double BackLight(double Dark); // Up: seconds since it was let go, below 0 while it is held
	std::array<double, 3> Turned(std::array<double, 3> Rgb, double By, bool bFull = false); std::array<double, 3> Linear(uint32_t Rgb); // moved round the circle of colours
	struct HueSat { double Hue = 0, Sat = 0; }; uint32_t ToRgb(HueSat C); HueSat FromRgb(uint32_t Rgb);

	// The driver's window. A tap runs it all the way, holding the switch stops it where one lets go.
	class PowerWindow { public: double At = 0; bool bMoves = false; void Press(); void Set(double To); void Step(double Dt, bool bDown); private: int Way = -1; double Held = 0, Goal = -1; };
	// The windscreen wipers, and how wet the glass is.
	enum class WiperMode : uint8_t { Auto, Off, Slow, Fast }; const char* WiperName(WiperMode M);
	class Wipers
	{
	public:
		WiperMode Mode = WiperMode::Auto; double Water = 0, Snow = 0, Drops = 100, At = 0, Length = 1.25, Began = -1e6, Last = -1e6, Ended = -1e6; bool bMoves = false; int Strokes = 0; // Drops: a clock that only runs while something falls, so that drops can be dated
		void Step(double Dt, double Falling, bool bSnows, double Speed); double Reach() const { return bMoves ? (1 - std::cos(At / Length * Pi * 2)) / 2 : 0; } double Wiped(double A) const; // Wiped: the clock when the blade last passed a place this far along its sweep
	private:
		double Wait = 0, Need = 0;
	};
}
