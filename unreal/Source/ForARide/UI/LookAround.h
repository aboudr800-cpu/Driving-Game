// Looking around freely, by stick or by mouse: round the car on every page that changes it, turning the head when those pages sit inside the cabin, and while driving. Plain C++, no Unreal; tested by unreal/Tests/LookAround.cpp. Angles in degrees.
#pragma once

namespace Ride
{
	struct Push { double X = 0, Y = 0; }; // right and up, -1 to 1
	// What a thumb means by where the stick stands. Every make rests a little off the middle and few reach their corners: nothing inside Dead, all at Full, the direction kept (not one axis after the other, which snaps to a cross), and fine near the middle.
	Push Thumb(double X, double Y, double Dead = .17, double Full = .94, double Bend = 1.8);

	// Round a car that stands still. The menu composes every picture; this is how far the player has moved away from it.
	class Orbit
	{
	public:
		struct Hand { Push Stick; double Dx = 0, Dy = 0, /* the mouse, while it drags */ Zoom = 0, /* closer above 0: a trigger held, -1 to 1 */ Notches = 0; /* the mouse wheel */ bool bHome = false; }; // bHome: back to the composed picture
		void Step(double Dt, const Hand& H, bool bInside, int Scene, double Speed = 1, bool bFlip = false); // Scene: what is being looked at; another one begins as it was composed
		double Yaw = 0, Pitch = 0, Near = 1; /* Near: times as far away as composed; inside, times as wide */ bool Any() const { return bAny; } void Reset() { Yaw = Pitch = WantYaw = WantPitch = 0; Near = WantNear = 1; bAny = false; }
		static double Clear(const double (&From)[3], const double (&Way)[3], double Far, const double (&Half)[3]); // From inside or beside a box round the middle, this way: how far off the eye has to be at least to stand outside it, or Far
	private:
		double WantYaw = 0, WantPitch = 0, WantNear = 1; int At = -1; bool bAny = false, bWasIn = false;
	};

	// While driving. At the wheel and over the hood the head goes where the stick points and comes back with it. From behind, the stick swings the camera round the car; it stays there for a moment and glides home once the car moves on.
	class Glance
	{
	public:
		enum class From : unsigned char { Behind, Hood, Seat }; double Round = 0, Tilt = 0; // to the right, up
		bool Step(double Dt, From F, const Push& Stick, bool bMouse, double Dx, double Dy, double Pace, double Speed = 1, bool bFlip = false); // Pace: of the car, m/s; whether it looks anywhere but ahead
		void Reset() { Round = Tilt = 0; Rests = 0; }
	private:
		double Rests = 0; bool bSticks = false; From Was = From::Behind;
	};
}
