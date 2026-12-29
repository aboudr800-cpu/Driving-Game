// What a steering wheel tells the hands, in newton metres, positive to the right. Two halves:
//   Feel    once for every step of the driving model (240 a second): how hard the tyres twist the steering, how stiffly, and what is happening to them. It began as Feel in the browser game's src/wheel.js.
//   WheelPlayer  a thousand times a second, next to the wheel's driver: plays those steps evenly whatever the frame rate, answers the hands at once by how stiffly the tyres pull, and adds what is too quick for 240 steps:
//           the grain of the road, tyres that judder, the anti-lock brakes, the engine, blows, and the weight of a car that stands still.
// Each player's own wheel is worked out on their own computer; nothing of this goes over the network. Plain C++, no Unreal.
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>
#include "Driving/CarPhysics.h"
#include "Force/Rim.h"

namespace Ride
{
	// The player's sliders.
	struct WheelTaste
	{
		double Nm = 8, Most = 15;                                      // the strongest force to feel, and the strongest the wheel base can make
		double Align = 1, Road = 1, Slip = 1, Kick = .8, Engine = .15, Park = 1, Quick = 1; // the tyres' own force; bumps and grain; sliding and anti-lock; blows and gears; the engine; the weight standing still; how much of the answer to the hands is worked out ahead
		double Damp = .15, Rub = .1, Spring = 0, Least = .04, Smooth = .1; // Least: a push that gets gears and belts going
		double Turns = 900, Span = 900, Dead = 0, Curve = 1, Help = 0, Catch = .25, Traction = 1, AntiLock = 1; // degrees the car uses and the wheel reports, from end to end; how the rim's angle becomes steering; what the car helps with
	};
	enum class BaseKind : uint8_t { Gears, Belt, Direct };
	struct WheelBase { std::string Name; double Most; BaseKind Kind; };
	WheelBase BaseOf(const std::string& DeviceName, const std::string& Id = ""); // what a wheel is, from the name it gives itself, or its maker's USB number (vvvv:pppp) where the name says nothing
	WheelTaste TasteFor(const WheelBase& Base);               // sliders that suit it

	// One step of the car, as the wheel feels it.
	struct Beat
	{
		float Twist = 0, Bump = 0, Firm = 0;                   // the tyres' pull and a bump under one wheel, newton metres; how much the pull changes for each radian the rim turns
		float Lagged = 0, V = 0, Load = 1, Grip = 1;           // the rim's angle (radians) as the tyres had felt it by then; the car's speed; the weight on the front wheels, 1 standing still; how the road holds, 1 dry
		float Slide = 0, Slip = 0, Rev = 0, Gas = 0, Blow = 0; // how far the front slides, 0 to 1, and how fast, metres a second; turns a second of the engine; pedal; a blow in this step, newton metres
		float Loose = 0, Lean = 0;                             // how much of the front stands on soft ground, 0 to 1, and to which side
		uint8_t bAntiLock = 0, bLimiter = 0;
	};

	class Feel
	{
	public:
		Beat Step(const CarPhysics& Car, const WheelTaste& Taste, double RimAngle, double Dt = StepTime); // RimAngle in degrees
		RimWants Wants(const CarPhysics& Car, const WheelTaste& Taste) const; void Calm() { bNew = true; }

	private:
		double Lagged = 0, WasVx = 0, WasVz = 0, WasHit = 0, Aloft = 0; bool bShifting = false, bNew = true;
	};

	// A little spring that rings once it is struck: what a blow does to a steering column.
	struct Ringing { double X = 0, V = 0, Hz = 15, Dies = .22; double Update(double Dt) { const double W = Hz * 2 * Pi; V += Dt * (-W * W * X - 2 * Dies * W * V); X += Dt * V; return X; } void Strike(double By) { V += By * Hz * 2 * Pi; } };

	class WheelPlayer
	{
	public:
		Rim Hand; double Pull = 0, Fine = 0, Ahead = 0; // the parts of the last force, to look at: the tyres, the grain, and what the hands got at once
		void Fresh(); void Calm();
		void Hear(const Beat* Beats, size_t Count, const RimWants& Wants, const WheelTaste& NewTaste, double Now); // what the car did since the last picture. Now is in seconds
		double Update(double Dt, double Now, double Angle, double Speed);                                          // newton metres for the wheel; angle in degrees, speed in degrees a second
		double Wait() const { return Clamp(Gap + .001, .003, .034); } bool Silent(double Now) const { return Heard < 0 || Now - Heard > .4; }

	private:
		double Texture(double Dt, const Beat& B); double Grain(double Metres, double Speed, const std::array<double, 3>& Waves) const; double Chance();
		static constexpr size_t Many = 64; std::array<Beat, Many> Q{}; size_t Count = 0; uint64_t Got = 0, Struck = 0; double End = 0, Head = 0, Gap = .006, Heard = -1; bool bAny = false; RimWants O; WheelTaste Taste;
		double Lagged = 0, Way = 0, Phase = 0, Valve = 0, Turn = 0, Wind = 0, Stick = 0; Ringing Thud; double Shove = 0; uint32_t Seed = 1;
	};
}
