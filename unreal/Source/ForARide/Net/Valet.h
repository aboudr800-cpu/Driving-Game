// The valet in front of the casino: takes the car from under the roof to a free place on the forecourt, and brings it back. He drives the real car with its real wheel and pedals, so friends see it go like any other.
// Whoever has the black card has a place right beside the door. Plain C++, no Unreal; tested by unreal/Tests/House.cpp.
#pragma once
#include <cstdint>
#include "Driving/CarPhysics.h"
#include "Net/House.h"

namespace Ride::Casino
{
	class Valet
	{
	public:
		enum class Now_ : uint8_t { Free, Walks, Takes, Parked, Fetches, Back }; Now_ Now() const { return Is; } bool Drives() const { return Is == Now_::Takes || Is == Now_::Fetches; } bool Has() const { return Is != Now_::Free; } // Walks: to the car, or from it; Back: it stands under the roof again
		static constexpr double RoofZ = 15.5; static const char* May(const House& H, const CarPhysics& Car); // empty when he can take it from where it is, otherwise what is in the way of that
		bool Take(const House& H, const CarPhysics& Car, bool bBlack, const std::vector<Vec>& Others); bool Fetch(const House& H, const CarPhysics& Car, const std::vector<Vec>& Others); void Off() { Is = Now_::Free; Line.clear(); } // Others: where friends' cars are
		Input Step(const House& H, const CarPhysics& Car, const std::vector<Vec>& Others, double Dt); double Since = 0; std::vector<Vec> Line; // every step of the driving model while he Has it. Line: his way, on the map
	private:
		Now_ Is = Now_::Free, Then = Now_::Free; size_t At = 0; double Stuck = 0; std::vector<uint8_t> Full; void Look(const House& H, const CarPhysics& Car, const std::vector<Vec>& Others); /* Full: where the middle line of a car cannot go on the forecourt, in squares of a quarter metre */ bool Plan(const House& H, const Place& From, const Place& To, double Way, double Along);
	};
	std::vector<std::vector<Vec>> Dubins(const Place& From, const Place& To, double Round); // the ways a car can drive forward from one place to another
}
