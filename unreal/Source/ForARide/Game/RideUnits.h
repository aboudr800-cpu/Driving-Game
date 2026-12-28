// From the driving model's world (metres, x right, y up, -z forward) to Unreal's (centimetres, z up) and back.
#pragma once
#include "CoreMinimal.h"
#include "Driving/RideMath.h"

namespace Ride
{
	inline FVector ToUnreal(const Vec& V) { return FVector(V.X, V.Z, V.Y) * 100.0; }     // a place or a speed
	inline FVector WayToUnreal(const Vec& V) { return FVector(V.X, V.Z, V.Y); }           // a direction
	inline Vec FromUnreal(const FVector& V) { return {V.X / 100, V.Z / 100, V.Y / 100}; }
	inline FQuat TurnToUnreal(const Quat& Q) { return FRotationMatrix::MakeFromXZ(WayToUnreal(Q.Turn({0, 0, -1})), WayToUnreal(Q.Turn({0, 1, 0}))).ToQuat(); }
}
