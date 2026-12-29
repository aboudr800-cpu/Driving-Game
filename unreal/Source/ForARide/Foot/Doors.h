// The doors of a car: how they are hung, how they move, and their handles. The motion is the browser game's src/doorMotion.js, number for number (tools/unreal/match_doors.mjs compares); the handles are new here.
// Everybody's computer moves the doors of every car it shows: only what is wanted of them (Pack, one byte) goes to the others. Plain C++, no Unreal. Places are in the car's own metres: x right, y up from the ground, z back from the middle between the axles.
#pragma once
#include <array>
#include <cstdint>
#include <string_view>
#include <utility>
#include <vector>
#include "Driving/RideMath.h"

namespace Ride
{
	struct Grip { bool bHas = false; Vec At, Axis; double Turn = 0; };                                                      // a handle that is a mesh of its own, and how far it gives
	struct DoorLeaf { Vec Hinge, Axis; double Open; Vec Slide; double Rear; Vec Hand, Lever; Grip Out, In; bool bStrap; Vec Pin, StrapAxis, Hole; bool Lifts() const { return std::abs(Axis.Y) < .7; } }; // Hand and Lever: where fingers go outside and inside. Rear: how far back it reaches, shut
	struct CarDoors { const char* Id; double Time; std::array<DoorLeaf, 2> Leaf; };                                         // left, right
	const CarDoors* DoorsOf(std::string_view Car);                                                                           // null for a car without doors, such as a stock car; one with a body kit has those of its car

	enum class DoorSound : uint8_t { Handle, Latch, Swing, Stop, Thud, Spring };                                            // the hand on the handle; the lock lets go; it starts to turn; the strap catches it; it falls into the lock; the handle snaps back
	struct DoorState { double At = 0, V = 0, T = 9; bool bWant = false; };
	DoorState Moved(DoorState S, double Dt, double Time, std::vector<DoorSound>* Heard = nullptr);
	Vec Carried(const DoorLeaf& L, double At, const Vec& P, bool bWay = false); double StrapAngle(const DoorLeaf& L, double At); // where a spot of the shut door has gone; how far the check strap has turned

	class Doors
	{
	public:
		static constexpr double Slow = .6, Away = 1.2;                                                                       // m/s: up to here a door opens at all, and from here on an open one shuts by itself
		const CarDoors* Of = nullptr; Doors() = default; explicit Doors(const CarDoors* What) : Of(What) {}
		// Someone's hand goes to the handle; the door follows once that is pulled. Most: how far there is room, 0 to 1.
		void Open(int Side, bool bInside, double Most = 1); void Shut(int Side); void Step(double Dt, double Speed);
		double At(int Side) const { return Is[size_t(Side)].S.At * Is[size_t(Side)].Most; } bool Wanted(int Side) const { return Is[size_t(Side)].S.bWant || Is[size_t(Side)].bAsked; } double Pulled(int Side, bool bInside) const; double Room(int Side) const { return Is[size_t(Side)].Most; }
		// 0 shut, 1 as wide as it goes now.
		double Share(int Side) const { return Is[size_t(Side)].S.At; }
		std::vector<std::pair<DoorSound, int>> Heard;                                                                        // with its side, since they were last taken away
		uint8_t Pack() const; void Unpack(uint8_t N);                                                                        // for friends: what is wanted, by which handle, and how far there is room
	private:
		struct One { DoorState S; double Pull = 0, Most = 1; bool bAsked = false, bInside = true, bLetGo = true; }; std::array<One, 2> Is;
	};
}
