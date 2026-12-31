// A person's joints, and what moves them: arms that reach for a place, fingers that close round what they hold, legs that walk, a head that looks. The same rules move the player's bare arms, a MetaHuman behind a counter and friends on foot.
// A body is where its joints are while it stands with its arms out; a stance is where they have gone and how each has turned since then. Plain C++, no Unreal; tested by unreal/Tests/People.cpp. x right, y up, z back, metres, feet at 0.
#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include "Driving/RideMath.h"

namespace Ride
{
	enum class Joint : uint8_t { Pelvis, Spine1, Spine2, Spine3, Neck, Head, ClavL, UarmL, FarmL, TwistL, HandL, T1L, T2L, T3L, I1L, I2L, I3L, M1L, M2L, M3L, R1L, R2L, R3L, P1L, P2L, P3L, ClavR, UarmR, FarmR, TwistR, HandR, T1R, T2R, T3R, I1R, I2R, I3R, M1R, M2R, M3R, R1R, R2R, R3R, P1R, P2R, P3R, ThighL, ShinL, FootL, ToeL, ThighR, ShinR, FootR, ToeR, Count };
	constexpr size_t Joints = size_t(Joint::Count); const std::array<int, Joints>& Parents();
	inline Joint On(Joint Left, bool bRight) { return Joint(int(Left) + (bRight ? int(Left) >= int(Joint::ThighL) ? 4 : 20 : 0)); }  // the same joint of the other side

	struct Body { std::array<Vec, Joints> At; }; const Body& Man(); const Body& Arms();                                     // a man of 1.78 m; the bare arms, with a body thought up behind them
	struct Stance { std::array<Vec, Joints> At; std::array<Quat, Joints> Turn; Vec Of(const Body& B, Joint J, const Vec& Rest) const { return Turn[size_t(J)].Turn(Rest - B.At[size_t(J)]) + At[size_t(J)]; } }; // Of: where a spot of the standing body has gone with this joint

	// What a hand is round. All in the hand's own frame: X from the wrist towards the fingers, Y out of the palm, Z towards the thumb; from the wrist, metres, for a hand of .19.
	enum class Holds : uint8_t { Nothing, Relaxed, Phone, Bottle, Cigarette, Lighter, Pack, Joint, Bill, Point, Flat, Handle, Tumbler, PhoneSide, Count };
	struct Curl { std::array<std::array<double, 3>, 5> Bend{}; std::array<double, 5> Spread{}; double Oppose = 0; };       // thumb, index, middle, ring, little finger; radians at each joint; Oppose: the thumb across the palm
	const Curl& Grasp(Holds What); Curl Between(const Curl& A, const Curl& B, double T);
	struct HandFrame { Vec X, Y, Z; }; HandFrame PalmOf(const Body& B, bool bRight);                                        // as the body stands with its arms out

	class Poser
	{
	public:
		explicit Poser(const Body& Of) : B(Of) { Rest(); }
		const Body& B; Stance S;
		void Rest();                                                                                                       // arms out, as it was made
		void Set(Joint J, const Quat& Turn);                                                                                // turned away from the resting body, whatever its parent does; then Carry puts everything below in place
		void Carry(Joint From);                                                                                            // everything that hangs on this joint goes along, keeping its own bend
		void Bend(Joint J, const Vec& Axis, double Angle);                                                                  // about an axis through the joint, taking along what hangs on it
		// The wrist to this place, the hand turned so that its frame is this one. Pole: which way the elbow points. Out of reach the arm stretches by at most `Give`, and what is left is returned, metres.
		double Reach(bool bRight, const Vec& Wrist, const HandFrame& Hand, const Vec& Pole, double Give = .03); void Fingers(bool bRight, const Curl& C);
		double Step(bool bRight, const Vec& Ankle, const Quat& Foot, const Vec& Knee);                                       // the same for a leg
		Vec Tip(bool bRight, int Finger) const; Vec InHand(bool bRight, const Vec& Local) const; HandFrame Hand(bool bRight) const;
	private:
		double Limb(Joint A, Joint J, Joint E, const Vec& To, const Vec& Pole, double Give);
	};
	Quat About(const Vec& Axis, double Angle); Quat SwingOver(const Vec& From, const Vec& To); Quat Slerp(const Quat& A, const Quat& B, double T); Quat Frame(const Vec& X, const Vec& Y); inline Quat Back(const Quat& Q) { return {-Q.X, -Q.Y, -Q.Z, Q.W}; } // Frame: the turn that lays the x axis on X and y as near Y as it can

	// Whole bodies.
	struct Gait { double Phase = 0, Speed = 0, Low = 0, Lean = 0; };                                                        // Phase counts steps, as Foot/Walker's does
	void Stand(Poser& P, double Time, double Sway = 1); void Walk(Poser& P, const Gait& G, double Time);                     // at ease with the arms down; walking and running so that the planted foot stays where it is
	void LeanOn(Poser& P, double Time); void SitLow(Poser& P, double Time); void SitIn(Poser& P, double Time);                                                  // back and one foot against a wall behind; on something low, such as a crate, .42 m high; in a car's seat, leaning back, the legs out in front and the hands on the thighs
	void Mingle(Poser& P, const Stance& Was, double T);                                                                      // from an earlier stance over to this one: T from 0 to 1
	void LookAt(Poser& P, const Vec& At, double How, double Most = 1.2);                                                     // neck and head, in the body's own measure
}
