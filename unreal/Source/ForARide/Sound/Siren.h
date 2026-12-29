// The police cars' sirens, made from two tones that sweep up and down through the kind of horn a siren has: a slow wail, and a quick yelp for when they are close. The browser game's src/police/siren.js; no recording is needed.
// Plain C++. Set from the game, Add from the sound card's thread.
#pragma once
#include <array>
#include <cmath>
#include <mutex>

namespace Ride
{
	struct SirenAt { int Id = 0; bool bOn = false, bYelp = false; double Far = 1e3, Pan = 0, Covered = 0; }; // Far: metres; Pan: -1 left to 1 right; Covered: in a tunnel, 0 to 1
	double SirenPitch(double T, bool bYelp);
	class Sirens
	{
	public:
		static constexpr int Most = 4; explicit Sirens(double Rate) : Hz(Rate) {}
		void Set(const SirenAt* All, int Count, double Dt); // once a picture: the nearest few
		void Add(float* Out, int Frames);                   // left and right in turn; adds to what is there
	private:
		struct Band { double B0 = 0, B1 = 0, B2 = 0, A1 = 0, A2 = 0, Z1 = 0, Z2 = 0; double Run(double X) { const double Y = B0 * X + Z1; Z1 = B1 * X - A1 * Y + Z2; Z2 = B2 * X - A2 * Y; return Y; } };
		struct One { int Id = -1; double Far = 1e3, Pull = 0, Phase = 0, Gain = 0, Want = 0, Pitch = 700, Aim = 700, Dull = 2000, Pan = 0, WantPan = 0, Low = 0; std::array<double, 2> Turn{}; Band Horn, Body; bool bTuned = false; };
		void Tune(One& S); double Hz; std::mutex Door; std::array<One, size_t(Most)> On;
	};
}
