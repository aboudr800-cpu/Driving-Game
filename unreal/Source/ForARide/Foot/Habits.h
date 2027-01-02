// A beer and a smoke, as one sees them through one's own eyes: a bottle that is opened, lifted and emptied, with the liquid in it level whichever way it is held; a cigarette out of its pack, a lighter that does not always catch, ash that grows and
// falls, smoke from the tip and from the mouth; what it does to the head; and what is left lying about. Plain C++, no Unreal; tested by unreal/Tests/Habits.cpp.
// Places are the eyes' own, metres: x right, y up, z back (so what one looks at is at -z). A thing's frame: Up along it, Out its front.
#pragma once
#include <algorithm>
#include <functional>
#include <span>
#include <string>
#include <vector>
#include "Foot/Walker.h"
#include "People/Rig.h"

namespace Ride
{
	struct Beer { const char *Name, *Kind; double Strong, Price; }; const std::array<Beer, 6>& Beers(); inline bool InTumbler(int Brand) { return Brand >= 3; } // three beers, then what the casino's bar pours over ice. Strong: alcohol by volume, for a tumbler as much as a beer with that has
	struct Bottle { int Brand = 0; double Left = 1; bool bOpen = false, bPaid = true; };
	// What somebody carries.
	struct Pockets
	{
		double Cash = 60, Bank = 12000; int Hundreds() const { return int(std::min(Cash / 100, 1e6)); } std::vector<Bottle> Beer_; int Cigarettes = 0, Joints = 0, Owed = 0; bool bLighter = true; int WheelDay = 0, Misses = 0; double Pot = 0, Played = 0; std::string Wins, Tally; std::vector<std::string> Cars; bool Owns(const std::string& Car) const { return std::find(Cars.begin(), Cars.end(), Car) != Cars.end(); } // Cars: those won on the big wheel, by their ids. Played: put on the line in the casino in all; Tally: what became of it, game by game, as Casino/Club writes it; Wins: the board of the biggest wins, as Casino/Club writes it; WheelDay: the last day the casino's big wheel was turned, Misses: how often it was not the car, Pot: what was in the slot machines' pot. Owed: things taken off the shelves and not paid for yet
		static constexpr int Room = 6, Pile = 150 /* the most notes one arm carries */; std::string Text() const; void Read(const std::string& From);
	};

	struct Frame3 { Vec At, Right{1, 0, 0}, Up{0, 1, 0}, Out{0, 0, 1}; Vec Of(const Vec& L) const { return At + Right * L.X + Up * L.Y + Out * L.Z; } }; Frame3 Between(const Frame3& A, const Frame3& B, double T);
	struct HandGoal { bool bOn = false; Vec Wrist; HandFrame F; Vec Pole; Curl Fingers; };                                  // in the eyes' own measure, as everything here
	HandGoal HandOn(const Frame3& Thing, Holds What, bool bRight);                                                         // where the hand is that holds this thing there
	HandGoal SelfieArm(); // in a picture of oneself: the arm that holds the phone reaches past its lens, the hand is outside the picture as in every real one
	void HandsOnPhone(const Frame3& Phone, double Sideways, HandGoal& Left, HandGoal& Right); extern std::array<double, 32> Trial;                       // upright in the right hand; sideways, 0 to 1, between both, thumbs in front and fingers behind, the way one holds it for a picture
	double ArmsOf(Poser& P, const HandGoal& Left, const HandGoal& Right, double Pitch);                                     // the player's own arms to both hands; P stands in the body's measure, whose eyes are EyesOf. Pitch: of the view. Returns how much too short they are
	Vec EyesOf(const Body& B); Frame3 ToBody(const Body& B, double Pitch); Frame3 BodyIn(const Frame3& Eyes, const Body& B, double Pitch); Frame3 InWorld(const Gaze& G, const Frame3& F);                                                  // how the eyes' measure lies in the body's; where the body's own measure lies in the world, when the eyes' lies there; a thing before the eyes, in the world

	// Somebody else's body, seen from outside: where the eyes' measure lies in the body's as it stands or sits in P; the hands that hold something go where they should and the others go on as they were; and what InWorld needs for that measure in the world, with Body the body's own there.
	Frame3 EyesIn(const Poser& P, double Pitch); void ArmsUp(Poser& P, const HandGoal& Left, const HandGoal& Right, const Frame3& Eyes); Gaze GazeOf(const Frame3& Body, const Frame3& Eyes, double Tall = 1); // Tall: how large this body is drawn, 1 as its bones are
	Frame3 FaceIn(const Poser& P, const Vec& Mouth, double Pitch, double Tall = 1);                                                      // the same, but laid so that what goes to the lips meets this very face's: Mouth, where they are on the standing body

	// Beer in a bottle: 355 ml, 228 mm. The level is a plane, square to what is up, so far along it from the middle of the bottom.
	namespace Glass { constexpr double Tall = .228, Lip = .0105, Low = .092, Wide = .0350; double Inside(double Height, bool bTumbler = false); double Plane(double Left, double Tilt, bool bTumbler = false); double Pours(double Left, bool bTumbler = false); } // Low, Wide: the same of a tumbler. // Inside: radius at this height. Tilt: radians from upright. Pours: how far to tilt until it reaches the lips

	struct Puff { Vec At, Vel; double Age = 0, Life = 1, Size = .01, Grow = .05, Thick = 1, Turn = 0; };                     // of smoke, in the world
	class Smoke
	{
	public:
		static constexpr size_t Most = 220; std::vector<Puff> Puffs;
		void Add(const Vec& At, const Vec& Vel, double Life, double Size, double Grow, double Thick); void Step(double Dt, const Vec& Wind); static double Shows(const Puff& P); // 0 to 1
	private:
		uint32_t Seed = 5; double Rnd() { Seed = Seed * 1664525u + 1013904223u; return Seed / 4294967296.; } double Time = 0;
	};

	struct Dropped { enum Kinds : uint8_t { Bottle_, Butt, Roach, Cap } Kind = Bottle_; int Brand = 0; Vec At, Vel, Spin; Quat Turn; double Age = 0; bool bLies = false, bGlows = false; }; // lies about in the world, the last thirty of them

	enum class HabitSound : uint8_t { Cap, Hiss, Gulp, Ahh, Glass, Smash, Lid, LidShut, Spark, Flame, Draw, Blow, Cough, Paper, Tap, Drop, Stub, Burp, Fan, Count };
	struct HabitInput { bool bBeer = false, bSmoke = false, bJoint = false, bUse = false, bThrow = false, bAside = false, bMoney = false, bDrink = false, bPuff = false; }; // bDrink, bPuff: at a table, held down: the glass or the cigarette is picked up, and put back once it is let go
 // the first three, bMoney and bThrow: just pressed; bUse: held down; bAside: the hands are needed for something else, such as the phone

	// At a table there is somewhere to put things: the glass beside the chips, the cigarette on the edge of the ashtray. Both may stand there at once while the hands play.
	struct Ledge { bool bOn = false; Vec Glass, Ash; double Yaw = 0; static constexpr double TrayR = .056, TrayH = .026; Frame3 Stands() const, Rests() const; }; // in the world: the middle of the glass's and of the tray's bottom; Yaw: which way the chair looks
	struct Laid { bool bGlass = false, bSmokes = false, bJoint = false; int Brand = 0, Butts = 0; double Left = 1, Tobacco = 0, Ash = 0; }; // what stands and lies there now

	struct Note { Frame3 F; uint8_t Bend = 0; bool bBack = false; int Worth = 100; };                                                           // one banknote: its middle, its front; Bend: which of three ways it is creased, or, from 3 on, how it hangs over an arm; bBack: its back is what shows
	class Habits
	{
	public:
		Pockets Has; Smoke Air; std::vector<Dropped> Lying; std::vector<HabitSound> Heard;
		// One step. Eyes: where they are and look in the world. Moving: how fast the body goes. Ground: the height there. Wind: m/s.
		void Step(const HabitInput& In, const Gaze& Eyes, const Vec& Moving, const std::function<double(double X, double Z)>& Ground, const Vec& Wind, double Dt = StepTime);
		enum class Doing_ : uint8_t { Nothing, Takes, Uncaps, Holds, Lifts, Drinks, Lowers, Packs, Lights, Smokes, Draws, Drops, Fans, Fetches, Sets }; Ledge Table; const Laid& There() const { return On; } void Clears(); void Served(int Brand); /* a fresh one from the waiter, who takes the old one along */ /* somebody takes the empty glass away */ Doing_ Now() const { return Is; } bool Busy() const { return Is != Doing_::Nothing; } bool Free() const { return Is == Doing_::Nothing; }
		bool bBeer() const { return Item == 1; } bool bSmoke() const { return Item == 2 || Item == 3; } bool bMoney() const { return Item == 4; }

		// Everything there is to draw.
		struct Seen
		{
			HandGoal Left, Right; double Pitch = 0;                                                                         // Pitch: how far the head goes back, radians
			bool bBottle = false, bCap = false, bCigarette = false, bPack = false, bLighter = false, bJoint = false; Frame3 Bottle, Cap, Cigarette, Pack, Lighter; int Brand = 0;
			std::vector<Note> Money;                                                                                         // a fan in the left hand, or a pile up the whole forearm
			double Level = 1, Tilt = 0, Foam = 0;                                                                            // of the beer: Tilt in the world, from upright; Foam 0 to 1
			double Tobacco = .06, Ash = 0, Ember = 0, Lid = 0, Wheel = 0, Flame = 0, Pulled = 0;                              // metres of tobacco left and of ash on it; the lighter's lid 0 to 1, its wheel in radians, its flame 0 to 1; how far a cigarette stands out of the pack, metres
		} S;
		// What it does. Drunk and High from 0 to 1.
		double Drunk = 0, High = 0; struct Daze { double Sway = 0, Roll = 0, Pitch = 0, Yaw = 0, Wide = 0, Soft = 0, Colour = 1, Warm = 0, Echo = 0, Late = 0; }; Daze Head() const; // Sway: metres the eyes wander; Wide: degrees the view breathes; Soft: how much its edges blur; Colour: how strong colours are; Echo: how much the picture drags after itself; Late: seconds the hands on a wheel come too late
		int Sips = 0, Drags = 0, Empties = 0;
		std::vector<uint8_t> Share(bool bUse) const; bool Follow(std::span<const uint8_t> From); bool bUses = false;       // for friends: everything needed to go on with the same movement. A friend's computer has Habits of its own for this player, follows, and steps them with bUses as its only input
		uint8_t InHand() const { return Item; } double Raised() const { return Up_; } double AtLips() const; /* 0 to 1: how near their own lips it is now, for a body seen from outside */                                        // for friends: 0 nothing, 1 a beer, 2 a cigarette, 3 a joint, 4 a lot of money; and how near the mouth it is
	private:
		Laid On; Gaze Sees; double ToRest = 0; /* Sees: the eyes in this step */ bool Wants(const HabitInput& In) const { return In.bUse || (Item == 1 ? In.bDrink : In.bPuff); } void AtTable(double Dt, const Gaze& Eyes);
		Doing_ Is = Doing_::Nothing; int Item = 0; double T = 0, Up_ = 0, Was = 0, Aside = 0, Hold = 0, Gulp = 0, Drag = 0, Lungs = 0, BlowFor = 0, Blown = 0, ToSmoke = 0, Lit = 0, Time = 0, Catch = 0, Tilted = .1, Burps = 0, Belly = 0; bool bLit = false, bDrinks = false, bFailed = false, bStub = false, bPutAway = false; int Tries = 0, Style = 0; uint32_t Seed = 9; uint8_t Threw = 0; bool bMirror = false; Dropped Flung;
		double Rnd() { Seed = Seed * 1664525u + 1013904223u; return Seed / 4294967296.; } void To(Doing_ N) { Is = N; T = 0; } void Leave(Dropped::Kinds K, const Gaze& G, const Frame3& F, const Vec& Vel, const Vec& Spin); void Fall(double Dt, const std::function<double(double, double)>& Ground); void Pose(double Dt, double Pitch); void Spread();
	};
}
