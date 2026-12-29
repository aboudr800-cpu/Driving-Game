// The player on foot: out of the car and back in, walking, running, over kerbs, slopes and guard rails, round trees, cars and walls. The map is the one that is driven on, so the ground is exactly where the tyres find it.
// Everyone walks their own person on their own computer and tells the others with Pack. Plain C++, no Unreal; tested by unreal/Tests/Foot.cpp. Metres, x right, y up, -z forward; Yaw as a car's.
#pragma once
#include <array>
#include <functional>
#include <optional>
#include <vector>
#include "Driving/CarPhysics.h"
#include "Driving/RideMap.h"

namespace Ride
{
	struct Round { double X = 0, Z = 0, R = 0; };                                                                            // a tree's trunk, a boulder, a post
	struct CarShape { Vec Pos, Right, Fwd, Vel; double Spin = 0, Low = -.6, Top = .9; std::vector<Pair> Hull; };              // any car, seen from above: x to its right, z back, from Pos. Low and Top from Pos
	CarShape ShapeOf(const CarPhysics& Car);

	struct CellPlants; void TrunksOf(const CellPlants& Of, double X, double Z, double Far, std::vector<Round>& Out); // the trunks and boulders of one square of World/RidePlants

	enum class Sole : uint8_t { Asphalt, Concrete, Needles, Dirt, Gravel, Metal };                                           // what is underfoot
	struct Footfall { Sole On = Sole::Asphalt; double Loud = 1; bool bLeft = false, bLanding = false; };                      // for the ears
	enum class Doing : uint8_t { Sitting, GettingOut, Walking, Vaulting, Fallen, GettingIn };

	struct WalkInput { double Along = 0, Across = 0, TurnBy = 0, LookBy = 0; bool bRun = false, bSlow = false, bCrouch = false, bJump = false, bUse = false; }; // Along and Across from -1 to 1; TurnBy and LookBy in radians since the last step, right and up; bUse: the button for doors, just pressed
	struct Gaze { Vec At; double Yaw = 0, Pitch = 0, Roll = 0; };

	class Walker
	{
	public:
		Walker(const RideMap& World) : Map(World) {}
		std::function<void(double X, double Z, double Far, std::vector<Round>& Out)> Things; std::function<Sole(double X, double Z)> Ground; // trees and stones close by, and what soft ground is made of; both may be missing

		// One step. Car is the player's own, All every car that can be walked into, the own one first.
		void Step(const WalkInput& In, const CarPhysics& Car, const std::vector<CarShape>& All, double Dt = StepTime);
		Doing Now() const { return State; } bool OnFoot() const { return State != Doing::Sitting; } bool HandsFree() const { return State == Doing::Walking && !bAir; }
		bool CanLeave(const CarPhysics& Car) const; bool AtDoor(const CarPhysics& Car) const; void Sit() { State = Doing::Sitting; }                       // whether the button would do something now
		Gaze Eyes(double Sway = 1) const; double Door() const; int DoorSide() const { return Side; }                                                       // Sway: how much the head moves with the steps, 0 to 1. Door: how far it stands open, 0 to 1; its side is -1 left, 1 right

		Vec Pos, Vel; double Yaw = 0, Pitch = 0, Body = 0, Phase = 0, Speed = 0, Tall = 1.68, Low = 0; bool bAir = false; // Pos: between the feet. Body: which way hips and shoulders face, behind the eyes. Phase counts steps. Low: how far crouched, 0 to 1
		std::vector<Footfall> Heard; std::optional<bool> DoorHeard;                                                        // since they were last taken away; DoorHeard: true for opening, false for falling shut

		static constexpr double Wide = .27, Eye = .11;                                                                     // half as wide as shoulders let one pass; eyes below the crown
	private:
		struct Spot { Vec At; int Side; }; std::optional<Spot> FindSpot(const CarPhysics& Car, const std::vector<CarShape>& All) const; Vec DoorAt(const CarPhysics& Car, int Which) const; Vec Seat(const CarPhysics& Car) const;
		bool Free(const Vec& P, const std::vector<CarShape>& All, double Slack) const; bool Push(Vec& P, const std::vector<CarShape>& All, bool bFeel); double Height(double X, double Z) const { return Map.Sample(X, Z).Height; } bool Over(const Vec& Way);
		struct Fence { double Off, Nx, Nz, Thick; bool bLow; }; void Fences(double X, double Z, std::vector<Fence>& Out) const; // Off: metres beyond it, below 0 on the road's side; N points away from the road
		const RideMap& Map; Doing State = Doing::Sitting; double Since = 0, Dip = 0, DipV = 0, Fallen = 0, Idle = 0, Gait = 0, Top = 0, Bank = 0, Rise = 0; int Side = -1; bool bLeftNext = false; Vec From, To, Hip, SeatEye; double FromYaw = 0, FromPitch = 0, SeatYaw = 0; mutable std::vector<Round> Rounds; mutable std::vector<Solid> Walls; mutable std::vector<Fence> Rails;
	};

	// Someone else's person, sent some ten to twenty times a second and drawn between two such moments.
	struct Afoot { float X = 0, Y = 0, Z = 0, Yaw = 0, Pitch = 0, Body = 0, Speed = 0, Phase = 0, Low = 0; Doing What = Doing::Walking; uint8_t Hand = 0; bool operator==(const Afoot&) const = default; }; // Hand: 0 nothing, 1 the phone, 2 the phone for a picture of themselves
	using AfootBytes = std::array<uint8_t, 20>; AfootBytes Pack(const Afoot& A); Afoot Unpack(const AfootBytes& B); Afoot Between(const Afoot& A, const Afoot& B, double T);
}
