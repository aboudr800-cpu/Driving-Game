#pragma once
#include "CoreMinimal.h"
#include "Wheels/WheelShape.h"
#include "World/RideSpin.h"

class UMaterialInstanceDynamic; class UMaterialInterface; class UStaticMesh; class UStaticMeshComponent;

// The rims, brakes and tires of the workshop on a car. Their shapes are worked out on another thread (Wheels/WheelShape.cpp) and turned into meshes here; until they are ready the car keeps what it has.
class FRideWheels
{
public:
	void Order(int32 Car, const Ride::RimSet& Rims, const Ride::FitWith& With, const Ride::WheelLook& Look); // the last one ordered is the one that comes
	bool Arrived(UObject* Owner, const TArray<TObjectPtr<UStaticMeshComponent>>& Wheels, const TArray<TObjectPtr<UStaticMeshComponent>>& Calipers, const FLinearColor& Caliper, FRideSpin& Spin); // once a frame; true when new wheels have just gone on
	void Paint(const FLinearColor& Caliper); void Take(); // Take: off again, for the car's own
	bool bOn = false; Ride::Corner At[2]; // how they stand, front and rear
	// Tells a wheel how the car stands around it: the tire gives way under the car's weight and tucks in under the fender (TyreMove in RideSurface.ush).
	static void Press(UStaticMeshComponent* Wheel, const FQuat& Turn, const FVector& Hub, const FVector& Down, float Sink, const Ride::Corner& C, const FVector& Arch, double Omega = 0); // Omega, radians a second: the letters on a tire that turns fast run into rings

private:
	struct FMade { Ride::WheelMesh Mesh[4]; Ride::Corner At[2]; Ride::RimSet Rims; Ride::WheelLook Look; int32 Order = 0; bool bGood = false; }; using FBox_ = TSharedPtr<FMade, ESPMode::ThreadSafe>;
	struct FPost { FCriticalSection Lock; FBox_ Last; int32 Newest = 0, SheetsOf = 0; TSharedPtr<FRideSheet, ESPMode::ThreadSafe> Sheet[4]; }; TSharedPtr<FPost, ESPMode::ThreadSafe> Post = MakeShared<FPost, ESPMode::ThreadSafe>(); int32 Orders = 0; TArray<TWeakObjectPtr<UMaterialInstanceDynamic>> Painted;
	UStaticMesh* Turning[4] = {}; // on their components already
	static UStaticMesh* Build(UObject* Owner, const Ride::WheelMesh& M, bool bRight, int32 Which, const TArray<UMaterialInterface*>& Wear);
};
