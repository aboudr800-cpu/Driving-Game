// What a steering wheel, its pedals and any separate pedals, shifters or handbrakes do in the game. Each is a device of its own to Windows; every control remembers which device, which axis or button, and where it rests and where it ends.
// Began as Wheel in the browser game's src/wheel.js. Plain C++, no Unreal.
#pragma once
#include <array>
#include <bitset>
#include <optional>
#include <string>
#include <vector>
#include "Force/Feel.h"

namespace Ride
{
	struct GamePart { std::string Id, Name; bool bForce = false, bWheel = false; std::array<float, 8> Axes{}; std::bitset<128> Buttons; std::array<int, 2> Hat{}; }; // one device as it is now. Id: its maker's and its own number, the same whatever socket it is in. Axes from -1 to 1; Hat: its cross of buttons, right and down are 1

	enum class Knob : uint8_t { Steer, Gas, Brake, Clutch, Hand, Up, Down, First, Second, Third, Fourth, Fifth, Sixth, Seventh, Back, Camera, Reset, Lights, Menu, Accept, Cancel, Count };
	const char* NameOf(Knob K); // in the player's words
	struct Bind { std::string Id; bool bAxis = false; int I = 0; double Rest = 0, Full = 1; };

	// What the driver asks for at this moment.
	struct WheelHands { Input Drive; std::vector<Knob> Pressed; std::array<int, 2> Cross{}; bool bHere = false; double Turn = 0; }; // Pressed: buttons that were just pressed; Turn: the rim's angle, degrees

	class WheelControls
	{
	public:
		std::array<std::optional<Bind>, size_t(Knob::Count)> Map; double GasDead = .02, BrakeDead = .02, BrakeFull = 1, BrakeCurve = 1, HandDead = .05, Bite = .5; // Bite: where the clutch takes hold

		static WheelControls Usual(const GamePart& Wheel);                                       // how wheels of known makers are wired. Everything can be changed by hand
		bool Ready() const { return Map[size_t(Knob::Steer)] && Map[size_t(Knob::Gas)] && Map[size_t(Knob::Brake)]; }
		WheelHands Read(const std::vector<GamePart>& Parts, const WheelTaste& Taste, bool bMenu); // bMenu: buttons only work the menu
		std::string Write() const; bool From(const std::string& Text);                           // to keep it on disk

		// Finding a control: remembers how everything stands, then waits for one thing to move. Pedals are followed down and back up again.
		void Ask(Knob K, const std::vector<GamePart>& Parts); bool Watch(const std::vector<GamePart>& Parts); std::optional<Knob> Asking() const { return Wanted; } void Stop() { Wanted.reset(); }

	private:
		double Pressed(Knob K, const std::vector<GamePart>& Parts) const; std::array<bool, size_t(Knob::Count)> Was{}; bool bGated = false;
		std::optional<Knob> Wanted; std::vector<GamePart> Before; struct { std::string Id; int I = 0, Still = 0; double Rest = 0, Full = 0, Far = 0, Last = 9; } Best;
	};
}
