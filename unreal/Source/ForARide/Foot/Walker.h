// The player on foot: out of the car by a door that really opens and back in, along in a friend's car, walking, running, over kerbs, slopes and guard rails, round trees, cars and walls. The map is the one that is driven on, so the ground is exactly where the tyres find it.
// Everyone walks their own person on their own computer and tells the others with Pack. Plain C++, no Unreal; tested by unreal/Tests/Foot.cpp. Metres, x right, y up, -z forward; Yaw as a car's.
#pragma once
#include <array>
#include <functional>
#include <optional>
#include <vector>
#include "Driving/CarPhysics.h"
#include "Driving/RideMap.h"
#include "Foot/Doors.h"

namespace Ride
{
	struct Round { double X = 0, Z = 0, R = 0; };                                                                            // a tree's trunk, a boulder, a post
	CarShape ShapeOf(const CarPhysics& Car);
	// A car with doors one can go up to: the player's own, or a friend's as it is drawn here. Seats: how many, the driver's first, then the one beside, then behind that one and behind the driver. Taken: a bit for each one somebody else sits in or is getting into.
	int SeatsIn(const CarSpec& S); Vec SeatOf(const CarSpec& S, int Seat); // where the eyes are in it, in the car's own measure; the back seats are measured in the models (M4, Trackhawk, 400R: the others have none one could sit on)
	struct NearCar { Vec Pos, Right, Up, Fwd, Vel; double Spin = 0; const CarSpec* S = nullptr; Doors* D = nullptr; int Id = 0; bool bStands = true; uint8_t Taken = 0; int Seats() const { return SeatsIn(*S); } bool IsFree(int Seat) const { return Seat > 0 && Seat < Seats() && !(Taken >> Seat & 1); } }; NearCar NearOf(const CarPhysics& Car, Doors* D, int Id = 0); CarShape ShapeOf(const NearCar& Car);

	struct CellPlants; void TrunksOf(const CellPlants& Of, double X, double Z, double Far, std::vector<Round>& Out); // the trunks and boulders of one square of World/RidePlants

	enum class Sole : uint8_t { Asphalt, Concrete, Needles, Dirt, Gravel, Metal, Tile };                                           // what is underfoot
	struct Footfall { Sole On = Sole::Asphalt; double Loud = 1; bool bLeft = false, bLanding = false; };                      // for the ears
	enum class Doing : uint8_t { Sitting, GettingOut, Walking, Vaulting, Fallen, GettingIn, AtTable }; // AtTable: on a chair of the casino (Net/House), only told to friends

	struct WalkInput { double Along = 0, Across = 0, TurnBy = 0, LookBy = 0; bool bRun = false, bSlow = false, bCrouch = false, bJump = false, bUse = false, bDoor = false; }; // Along and Across from -1 to 1; TurnBy and LookBy in radians since the last step, right and up; bUse: get in or out, just pressed; bJump on a friend's seat: over to the next free one; bDoor: only open or shut the nearest door
	struct Gaze { Vec At; double Yaw = 0, Pitch = 0, Roll = 0; };

	class Walker
	{
	public:
		Walker(const RideMap& World) : Map(World) {}
		std::function<void(double X, double Z, double Far, std::vector<Round>& Out)> Things; std::function<Sole(double X, double Z)> Ground; // trees and stones close by, and what soft ground is made of; both may be missing
		std::function<void(double X, double Z, double Far, std::vector<Solid>& Out)> Rooms; std::function<bool(double X, double Z, double& Height)> Floors; // for buildings one can go into: Rooms puts their walls in place of the block that keeps cars out, Floors tells the height of a floor (Shop/Shop.h). Height comes in as the walker's own, for a house of several storeys

		// One step. Cars: those with doors, the player's own first. All: the shapes of every car that can be walked into, those among them. The caller moves the doors on (Doors::Step), as many times as there are steps.
		void Step(const WalkInput& In, const std::vector<NearCar>& Cars, const std::vector<CarShape>& All, double Dt = StepTime);
		Doing Now() const { return State; } bool Riding() const { return State == Doing::Sitting && Seat > 0; } bool Driving() const { return State == Doing::Sitting && Seat == 0; } bool OnFoot() const { return !Driving(); } bool HandsFree() const { return (State == Doing::Walking && !bAir) || Riding(); } // OnFoot: not at the wheel, so also as a passenger
		enum class Offer : uint8_t { None, GetIn, RideAlong, GetOut }; Offer Offers(const std::vector<NearCar>& Cars) const;                                // what bUse would do now
		int InCar() const { return State == Doing::Walking || State == Doing::Fallen || State == Doing::Vaulting ? -1 : Where; } int SeatNr() const { return Seat; } int DoorSide() const { return Side; } // which car, which seat; the door's side is -1 left, 1 right
		void Sit() { State = Doing::Sitting; Seat = 0; Where = -1; } bool Drop(const std::vector<CarShape>& All);                                            // straight to the own wheel; out on the road at once, when the car one rode in is gone
		Gaze Eyes(double Sway = 1) const;                                                                                                                  // Sway: how much the head moves with the steps, 0 to 1
		// 0 to 1: how far the hand is at the door's handle, for the arm.
		double Hand() const;
		double InSeat(bool bSeatView) const;                                                                               // 0 to 1: how much of the picture is the car's own camera while one gets out or in; a camera outside waits for the door, and glides

		Vec Pos, Vel; double Yaw = 0, Pitch = 0, Body = 0, Phase = 0, Speed = 0, Tall = 1.68, Low = 0; bool bAir = false; // Pos: between the feet. Body: which way hips and shoulders face, behind the eyes. Phase counts steps. Low: how far crouched, 0 to 1
		std::vector<Footfall> Heard;                                                                                       // since they were last taken away

		static constexpr double Wide = .27, Eye = .11;                                                                     // half as wide as shoulders let one pass; eyes below the crown
	private:
		struct Spot { Vec At; int Side; double Room; }; std::optional<Spot> FindSpot(const NearCar& Car, int Which, const std::vector<CarShape>& All) const; Vec DoorAt(const NearCar& Car, int Which) const; double Room(const NearCar& Car, int Which, const std::vector<CarShape>& All) const;
		struct Door_ { const NearCar* Car; int Side, Seat; }; std::optional<Door_> DoorBy(const std::vector<NearCar>& Cars) const; void Leave(const std::vector<NearCar>& Cars); void Sitting(const WalkInput& In, const NearCar& Car, double Dt);
		bool Onto(const Vec& Along); double Held = 0; // Held: for how long one has walked against something without getting on
		bool Free(const Vec& P, const std::vector<CarShape>& All, double Slack) const; bool Push(Vec& P, const std::vector<CarShape>& All, bool bFeel); double Height(double X, double Z) const { double H = Pos.Y; return Floors && Floors(X, Z, H) ? H : Map.Sample(X, Z).Height; } double Ahead(double X, double Z, bool bInside) const { const double H = Height(X, Z); return bInside && std::abs(H - Pos.Y) > .6 ? Pos.Y : H; } /* Ahead: for the slope, on which the edge of a floor is none */ void Blocks(double X, double Z, double Far) const { Walls.clear(); Map.OwnSolids(X, Z, Far, Walls); if (Rooms) Rooms(X, Z, Far, Walls); } Sole Beneath() const; bool Over(const Vec& Way);
		struct Fence { double Off, Nx, Nz, Thick; bool bLow; }; void Fences(double X, double Z, std::vector<Fence>& Out) const; // Off: metres beyond it, below 0 on the road's side; N points away from the road
		const RideMap& Map; Doing State = Doing::Sitting; double Since = 0, Dip = 0, DipV = 0, Fallen = 0, Idle = 0, Gait = 0, Top = 0, Bank = 0, Rise = 0; int Side = -1; bool bLeftNext = false; Vec From, To;
		// At a door. In the car's own measure where it says so, so that everything goes along if the car rolls. Go: since the body began to move through the doorway, below 0 while the hand is still at the handle.
		int Where = -1, Seat = 0; double Go = -1, Reach = 0, Open = 1; double SlipRoll = 0; Vec Slip, StandAt, Stand_, ReadyAt, SeatEye, HandAt, WasVel, Pull, Last, Moved; Vec CarRight, CarUp, CarFwd; double FromYaw = 0, FromPitch = 0, SeatYaw = 0, Head = 0, Nod = 0; int Behind = -1, BehindSide = 0;
		 mutable std::vector<Round> Rounds; mutable std::vector<Solid> Walls; mutable std::vector<Fence> Rails;
	};

	// Someone else's person, sent some ten to twenty times a second and drawn between two such moments.
	struct Afoot { float X = 0, Y = 0, Z = 0, Yaw = 0, Pitch = 0, Body = 0, Speed = 0, Phase = 0, Low = 0; Doing What = Doing::Walking; uint8_t Hand = 0, Ride = 0, Seat = 0; bool operator==(const Afoot&) const = default; }; // Hand: 0 nothing, 1 the phone, 2 the phone for a picture of themselves, from 3 on what Foot/Habits says, plus 2. Ride: 0, or 1 and the number of whose car they are in; sitting there, that car is where they are. Seat: which one, as NearCar counts them
	using AfootBytes = std::array<uint8_t, 20>; AfootBytes Pack(const Afoot& A); Afoot Unpack(const AfootBytes& B); Afoot Between(const Afoot& A, const Afoot& B, double T);
}
