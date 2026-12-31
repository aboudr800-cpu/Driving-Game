// What is in each car's cabin and how it moves: its buttons under a finger, the lines of light and lamps, mirrors, shift paddles, wipers. Plain C++, no Unreal; tested by unreal/Tests/Inside.cpp. Game/RideCabin puts it into the car. From the browser game's src/cabinButtons.js, cabinLights.js, cabin.js and paddles.js.
// Places are the car's own, in metres: x right, y up, z back, from the ground in the middle between the axles.
#pragma once
#include "Cabin/CabinState.h"

namespace Ride
{
	struct CabinKey { const char* Do; Vec At, N; double Wide; int How; Vec Pivot, Axis; bool bMoves, bSign; int With, Door; bool bRides; }; // How: 0 it stays, 1 pressed in, 2 a knob, 3 flipped, 4 slid. bMoves, bSign: it has a mesh of its own (btn), and a symbol that lights up (sym). With: it moves together with that one. Door: 0 none, 1 left, 2 right. bRides: the symbol moves along with it
	struct LedLine { Vec A, Mid, B; double Strength; }; struct CabinLamp { Vec At, To; double Edge, Glass, Power; }; struct WiperArm { double X = 0, S = 0, Angle = 0, Sweep = 0, Miss = 0, R0 = 0, R1 = 0, Low = 0; }; struct MirrorAt { Vec At, Size; int Door; }; struct PaddleAt { Vec Hinge, Up; double Turn; }; // the paddles' hinges are counted from the middle of the wheel
	struct CabinPlaces
	{
		const char* Car; Vec Eye; bool bRight; Vec Screen, Across, Up; std::vector<CabinKey> Keys; std::array<LedLine, 7> Leds; std::array<CabinLamp, 3> Lamps; double LedPower; std::array<WiperArm, 2> Wipers; std::array<double, 2> GlassUp; std::array<double, 6> Curve; std::array<double, 2> GlassEnds; std::array<double, 4> Window; std::array<MirrorAt, 3> Mirrors; std::array<PaddleAt, 2> Paddles; // Screen: the lower left corner of its picture, Across and Up its edges. Window: how it slides (x, y), and the line of the sill below which it cannot be seen (height, and more of it with every metre back)
	};
	const CabinPlaces* PlacesOf(const std::string& Car); std::string KeyName(const std::string& Car, const std::string& Do); std::optional<Lit> LitOf(const std::string& Do);
	bool OnScreen(const CabinPlaces& P, const Vec& From, const Vec& Way, double& AtX, double& AtY); // where a look or the mouse meets the screen, 0 to 1 from its upper left corner

	// The buttons under the player's hand.
	class CabinHand
	{
	public:
		struct Key { double Hover = 0, Stay = 0, T = 9, Up = 0, Want = 0, Turned = 0, Move = 0; std::array<double, 3> Shine{}; }; std::vector<Key> Keys; int Over = -1, Held = -1; // Move: how far it has gone, 0 to 1, or how far a knob is turned; Shine: the light behind its symbol, linear
		void Fit(const CabinPlaces* Of); const CabinPlaces* Places() const { return P; }
		int Find(const Vec& Eye, const Vec& Way, double Reach, const std::function<bool(int Key, Vec& At, Vec& N)>& Moved = {}) const; // the button one points at. Reach: how far off it may be and still count, as a share of its distance; Moved: where one on an open door has gone, and false when something hides it
		void Press(int K) { if (size_t(K) < Keys.size()) { Keys[size_t(K)].T = 0; Keys[size_t(K)].Up = -1; Held = K; } } void Release() { if (Held >= 0) Keys[size_t(Held)].Up = Keys[size_t(Held)].T; Held = -1; } void Spin(int K, double By) { Keys[size_t(K)].Want += By; }
		void Step(double Dt, const CabinState& S, double Dark, double Now); struct Pose { double Angle = 0; Vec Shift; }; Pose PoseOf(int K) const; // Angle about the key's Axis through its Pivot; Shift in metres
	private:
		const CabinPlaces* P = nullptr;
	};

	// The light of strips, lamps and stars.
	class CabinGlow
	{
	public:
		struct Strip { std::array<double, 3> Tint{}; double Tube = 0, Throw = 0; }; std::array<Strip, 7> Strips; std::array<double, 3> Lamps{}; double Stars = 0, StarsUp = 0, Time = 0; bool bTwinkle = true, bOpenDoor = false; // Tint: linear colour; Tube: how bright the strip itself is, Throw: how much light it gives the cabin, both 0 to about 1; Lamps: dome, left, right; StarsUp: 0 to 1 while they come on one after another; bOpenDoor: a door stands open in the dark
		void Fit(const CabinPlaces* Of) { P = Of; bFresh = true; Wake = -1; } void Greet() { Wake = 0; } void Step(double Dt, const CabinState& S, double Speed, double Beat, double Dark);
	private:
		const CabinPlaces* P = nullptr; bool bFresh = true; double Now[5]{}, Wake = -1, Quiet = 1; std::array<double, 3> Tint_{};
	};

	// Which way a mirror's glass has to be thought to face so that it shows the road behind to an eye at this place, as if somebody had set it; and how much it is curved. For M_CarMirror.
	struct MirrorSet { Vec N; double Bend = 0; }; MirrorSet SetMirror(const CabinPlaces& P, int Nr, const Vec& Eye);
	// The picture that is taken for a mirror, looking back from it: from where, which way, and how far it reaches to the side and up (the tangent of half its angle), so that the driver can lean about and still find something in every corner of the glass. Wide, High: its pixels.
	struct MirrorShot { Vec At, Way, Right, Up; double Across = 1, Tall = .5; int Wide = 768, High = 384; }; MirrorShot ShotOf(const CabinPlaces& P, int Nr); bool MirrorShows(const CabinPlaces& P, int Nr, const Vec& Eye, const Vec& On, double& U, double& V); // where in that picture this spot of the glass looks, 0 to 1, as M_CarMirror works it out
	// The shift paddles: the left one for a higher gear, the right one for a lower one. Every change of gear is a click, whoever chose it.
	class PaddlePair { public: std::array<double, 2> Pull{}, Since{9, 9}; bool bClicked = false; void Step(double Dt, int Gear, bool bAsked, int Way); private: int Was = 99; };
}
