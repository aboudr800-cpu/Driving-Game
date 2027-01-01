// Car physics: a rigid body on four sprung wheels with a slip-based tyre model, an engine and gearbox, and driving assists on top.
// The browser game's src/vehicle.js, sum for sum: tools/unreal/match_driving.mjs drives both the same way and compares them.
// Change the feel in one place only, and run that check afterwards. Car space: x right, y up, -z forward. Always step by StepTime.
#pragma once
#include <vector>
#include "CarSpec.h"
#include "RideGround.h"

namespace Ride
{
	constexpr double StepTime = 1.0 / 240;

	// The player's own settings.
	struct Tune { double Grip = 1, Drift = 1, Steering = 1, Stiffness = 1, Power = 1, Realism = .5, Snap = .4; };

	// A real steering wheel on the desk, and how much the game may still help its driver.
	struct RealWheel { double Help = 0, Catch = 0, TractionControl = 1, AntiLock = 1; bool bStrict = false, bDonuts = false; };

	struct Input
	{
		double Steer = 0, Throttle = 0, Brake = 0; bool bHandbrake = false; // steer -1 to 1, right is positive
		std::optional<double> Pull;                                        // a real handbrake can be pulled a little
		double Clutch = 0; std::optional<int> Gate;                         // clutch pedal, and the gear an H-shifter stands in (0 between gears)
		std::optional<RealWheel> Wheel;
	};

	struct WheelState
	{
		double X = 0, Z = 0; bool bFront = false; double Load = 0, Omega = 0, Spin = 0, Steer = 0, Comp = 0; std::optional<double> PrevComp = 0.0;
		double Drop = 0, PrevDrop = 0, PrevSteer = 0, Slip = 0, SlipLong = 0, Slide = 0, SideSlip = 0, Jolt = 0, Side = 0, Skid = 0, Omega0 = 0, Bump = 0;
		bool bGrounded = false, bPaved = true; Vec Contact, Normal{0, 1, 0}; TireNow Tire; double Radius = .33;
	};

	class CarPhysics
	{
	public:
		CarPhysics(const CarSpec& Spec, const Ground& World, const Tune& Settings = {}); const Ground& Land() const { return *World; }
		void SetSpec(const CarSpec& Spec);
		void Refit(const CarSpec& Spec); // other wheels, another ride height or a body kit on the car as it stands or drives: it keeps its place, its speed and its gear
		void PutAt(const Place& Where);
		void Launch(const Place& Where, double Speed); // already moving, settled on its springs
		void Reset();                                  // back upright on the nearest road
		void Step(const Input& In, double Dt = StepTime);
		void ShiftBy(int Way);
		void ShiftTo(int NewGear, bool bForced = false);

		double Speed() const { return Vel.Dot(Fwd); }
		double Slickness() const { return World->Slick(); } // 1 dry, less in the wet
		double TurningInertia() const { return Inertia.Y; } // about the upright axis, for what runs into it
		double Ratio(int G) const { return G < 0 ? -S.Reverse * S.Final : S.Gears[size_t(G - 1)] * S.Final; }
		double WheelRpm(int G) const;

		CarSpec S; Tune Set; bool bManual = false, bAssists = true;
		Vec Pos, PrevPos, Vel, Ang, Right, Up, Fwd; Quat Rot, PrevRot; WheelState Wheels[4];
		int Gear = 1, GroundedWheels = 4, Taps = 0, TapWay = 1; double EngineRpm = 0, Throttle = 0, Pedal = 0, Steer = 0, Facing = 0, WasFacing = 0, Beta = 0, Tail = 0, Drifting = 0, Donut = 0, Burnout = 0, Ring = 0;
		bool bKey = true; double Crank = 0, Flared = 0; void Start() { if (bKey) return; bKey = true; Crank = .75; Flared = .45; } void Stop() { bKey = false; Crank = Flared = 0; } // the engine: bKey: it is on; Crank: seconds the starter still turns it; Flared: seconds it then swings up before it settles at idle
		Vec Tug, TugAt; // newtons that something outside pulls with, and where: a parachute (Race/Chute). Nothing unless somebody says so
		double Draft = 1; // how much of the air is still in its way: less than 1 behind another car in a race (Race/Racecraft)
		double ShiftLeft = 0, SinceShift = 1, Blip = 0, Limiter = 0, TractionCut = 1, SlideSound = 0, Column = 0, ColumnFirm = 0, FrontLoad = 0, Hit = 0, HitAt = 0; bool bAntiLock = false, bTouching = false; double TireHeat = 25, NitrousLeft = 12, FullFor = 0; bool bNitrous = false; // of the rear tires, degrees C; seconds left in the bottle; how long the pedal has been right down on the move; whether it flows now // Column: what the front tyres twist the steering with, newton metres about their steering axes, positive to the right. ColumnFirm: how much harder they pull back for each radian the front wheels turn. FrontLoad: newtons on them

	private:
		void Apply(const Vec& F, const Vec& At) { Force += F; Torque += (At - Pos).Cross(F); }
		void AddSpin(const Vec& T, double Scale);
		void Build(const CarSpec& Spec); void BodyContact(); void RightItself(double Dt); void RailContact(const Input& In);
		double AxleOmega() const;

		const Ground* World; Vec Force, Torque, Inertia; std::vector<Pair> Outline;
		double Driven = .33, Loose = 1, Beside = .012; // the driven wheels' radius, how much slip their tyres like, and how far beside its steering axis a front tyre stands
		double WheelGoing = 0, Asking = 0; // how fast the front wheels, and the steering asked for, are moving
		double Lazy = 0, Keen = 0, Bias = .6, Travel = .2, Dive = .02, Squat = .07, Chosen = 0, Demand = 0, LastGas = 0, Sport = 0, PedalMoving = 0, Clutch = 0, DonutTo = 0, Revs = .3, Air = 1, Neutral = 0, Held = 0, Asked = 0, Owned = 0, Floored = 0, Aloft = 0, Landing = 0, Righting = 0, Tipped = 0, Flare = 0, Thrown = 0, Leant = 0, Leaned = 0, Flung = 0, Crossed = 9, Lifted = 0, WasOut = 0, Bend = 9;
		bool bPushed = false, bRose = false; std::optional<double> Room; std::optional<Vec> Moved;
	};

	struct CarShape { Vec Pos, Right, Fwd, Vel; double Spin = 0, Low = -.6, Top = .9; std::vector<Pair> Hull; std::vector<std::array<Pair, 2>> Leaves{}; }; // any car, seen from above: x to its right, z back, from Pos. Low and Top from Pos. Leaves: its doors that stand open
}
