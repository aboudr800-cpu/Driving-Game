// The last step before a force reaches a real steering wheel, in newton metres: friction, damping, the ends of the steering, and everything that keeps a strong motor calm and safe.
// Works from the rim's own angle and speed, in degrees, a thousand times a second (Force/Loop.h). The browser game's src/rim.js and the Guard of src/wheel.js, sum for sum: tools/unreal/match_force.mjs compares them.
// Plain C++, no Unreal. Positive pushes to the right.
#pragma once
#include <array>
#include <functional>
#include <vector>

namespace Ride
{
	// What the rim has to know to do its part. Limit: the most that may ever be felt. Damp and Rub: sliders, 0 to 1. Lock: degrees to the end of the steering, 0 if the wheel stops there itself. End: the largest angle the wheel can report.
	// V: the car's speed. Stiff: how much the pull changes as the rim turns, newton metres for each radian. Late: seconds the pull is behind the rim, where that is more than Lag. Jank: seconds everything is late now and then.
	struct RimWants { double Limit = 8, Damp = .15, Rub = .1, Smooth = .05, Low = 0, Spring = 0, Lock = 450, End = 450, V = 0, Stiff = 0, Late = 0, Jank = 0; };

	class Rim
	{
	public:
		double Lag = .05, Clipped = 0, Trust = 1; // Lag: seconds until a force arrives. Clipped: how much of the time the motor is at its limit, 0 to 1. Trust: 0 after something went wrong, then slowly back to 1
		void Fresh(); void Calm(); void Hitch();  // all new; a car put somewhere else: the force comes back gently; the game stood still for a moment
		double Update(double Dt, double Pull, double Angle, double Speed, const RimWants& O);
		double Out() const { return Sent; }

	private:
		double Calmed(double Dt, double Speed);
		double Soft = 0, Rise = .6, Sent = 0, Ease = 1, Swing = 0, Peak = 0, Steady = 9, Wild = 0, Stuck = 0, Fast = 0, To = 0; int Shakes = 0;
	};

	// How fast the rim turns, from single readings of its angle as they come in. Now is in seconds.
	class RimTrack
	{
	public:
		double Angle = 0, Speed = 0;
		void See(double NewAngle, double Now); void Rest(double Now, double Dt); // Rest: a rim at rest sends nothing new

	private:
		double At = -1;
	};

	// Makes sure forces push the wheel the way the game means. Before the first real force, and again if the rim ever runs away, a few faint pulses go out, and how the rim answers decides; hands on it do not matter.
	// They also tell how late a force arrives, which sets how firmly the rim can be steadied without shaking it.
	class WheelGuard
	{
	public:
		double Lag = .05, Shortest = .02; bool bKnown = false, bSure = false; int Left = 4; // Shortest: the least delay to count on
		void Fresh(); void Trust(double KnownLag) { Fresh(); Left = 0; bKnown = bSure = true; Lag = KnownLag; } // Trust: this wheel was checked before
		// The part of Most to send instead of the real force, or none once all is well. Turned is called when forces have to go the other way from now on. Gap: how long it really was since the last call. Force: what was sent last. End: the largest angle the wheel can report.
		bool Update(double Dt, double Speed, double Most, const std::function<void()>& Turned, double Gap, double Force, double Angle, double End, double& Send);

	private:
		struct Moment { double T, Speed, X, Push; }; struct Verdict { double Mean, Lag; bool bSure, bSeen; };
		Verdict Judge(); static constexpr int Delays = 29; using Sums = std::array<std::array<double, 4>, 4>;
		double Doubt = 0, Stuck = 0, T = 0, Spent = 0, Wild = 0, Push = 1, Fast = 0; std::vector<Moment> Log; std::array<Sums, Delays> All{}; bool bAny = false;
	};
}
