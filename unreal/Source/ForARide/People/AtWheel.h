// Somebody at the wheel: both hands on the rim, turning with it, sliding along it and taking a new grip on long turns, fingers behind the paddle for a gear; the right foot on gas or brake, the left one on the clutch, on both when somebody holds the car. For the player's own person and for friends.
// The browser game's src/driver.js: Hands and Feet are the same sums (tools/unreal/match_hands.mjs), the body is moved by People/Rig. Plain C++, no Unreal; tested by unreal/Tests/AtWheel.cpp. In the car's own measure: x right, y up, z back, metres.
#pragma once
#include <array>
#include <string>
#include <vector>
#include "People/Rig.h"

namespace Ride
{
	struct GripAt { Vec Wrist, X, Y, Z; }; struct PedalAt { bool bHas = false; Vec Pad; double HingeY = 0, HingeZ = 0; };
	struct Seat { const char* Car; double Scale, Floor, Home; std::array<Vec, 7> Still; std::array<Quat, 5> Lean; std::array<GripAt, 2> Grips; std::array<std::array<double, 3>, 5> Curl; Vec Rest; PedalAt Gas, Brake, Clutch; std::array<double, 2> Knees, Legs; std::vector<double> Spokes; std::array<std::array<double, 2>, 72> Rim; }; // Still: where pelvis, spine, chest, neck, head and both collarbones are; Grips: the wrists from the middle of the wheel while it stands straight, and how the hands lie; Rim: every five degrees from the top to the left, how far out it is and how far towards the driver
	const Seat* SeatOf(const std::string& Car);

	class RimHands // where each hand is round the wheel. Angles go to the left from the top, radians
	{
	public:
		struct Hand { double Side = 1, At = 0, On = 0, Lift = 0, Hold = 1, Vel = 0, To = 0, Want = 0; bool bMoves = false, bBack = false; }; std::array<Hand, 2> Pair; double Home = 1; // left, right. At: in the car; On: on the rim; Lift: how far the fingers are open
		explicit RimHands(std::vector<double> SpokesAt = {}, double HomeAt = 61); void Update(double Wheel, double Dt);
	private:
		double Clear(double On) const, Easy(const Hand& H) const; bool Free(const Hand& H, double Want, double& Out) const; void Slide(Hand& H, double Want, bool bBack); Hand& Mate(const Hand& H) { return Pair[H.Side > 0 ? 1 : 0]; } const Hand& Mate(const Hand& H) const { return Pair[H.Side > 0 ? 1 : 0]; }
		std::vector<double> Spokes; double Wheel_ = 0, Low, High, Calm = 0;
	};
	class PedalFeet
	{
	public:
		PedalFeet(bool bClutch_ = false, bool bLefty_ = false) : bClutch(bClutch_), bLefty(bLefty_) {} double Gas = 0, Brake = 0, Clutch = 0, Right = 0, LeftClutch = 0, LeftBrake = 0; bool bClutch, bLefty; void Update(double GasNow, double BrakeNow, bool bShifting, double Dt); // Gas, Brake, Clutch: how far each is pressed; Right: 0 on the gas, 1 on the brake
	private:
		double V[3]{}, Want = 0;
	};

	class AtWheel
	{
	public:
		struct Now { Vec Hub, Axis; double Turn = 0, Gas = 0, Brake = 0; bool bShifting = false; int Paddle = 0; bool bEyes = false; Vec Eye; double Time = 0; }; // Hub, Axis: the middle of the steering wheel, and its column, up towards the driver; Turn: how far the wheel is turned to the left, radians; Paddle: a gear has just been asked for, 1 up on the right, -1 down on the left; bEyes: seen through their own eyes, which are at Eye
		void Sit(const std::string& Car); bool Pose(Poser& P, const Now& N, double Dt, double Tall = 1); const Seat* Of() const { return S; } double Short = 0; std::array<Vec, 2> Balls; // Tall: the body is drawn this much larger about the car's middle, so everything it reaches for lies that much nearer. Short: what the arms could not reach, metres; Balls: where the feet are, for the pedals' own meshes
		RimHands Hands; PedalFeet Feet;
	private:
		const Seat* S = nullptr; double Look = 0, Lean = 0; std::array<double, 2> Near{}, Since{9, 9};
	};
}
