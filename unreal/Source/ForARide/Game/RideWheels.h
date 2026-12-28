#pragma once
#include "CoreMinimal.h"
#include "Wheels/WheelShape.h"

class UMaterialInstanceDynamic; class UMaterialInterface; class UStaticMesh; class UStaticMeshComponent;

// The rims, brakes and tires of the workshop on a car. Their shapes are worked out on another thread (Wheels/WheelShape.cpp) and turned into meshes here; until they are ready the car keeps what it has.
class FRideWheels
{
public:
	void Order(int32 Car, const Ride::RimSet& Rims, const Ride::FitWith& With, const Ride::WheelLook& Look); // the last one ordered is the one that comes
	bool Arrived(UObject* Owner, const TArray<TObjectPtr<UStaticMeshComponent>>& Wheels, const TArray<TObjectPtr<UStaticMeshComponent>>& Calipers, const FLinearColor& Caliper); // once a frame; true when new wheels have just gone on
	void Paint(const FLinearColor& Caliper); void Take(); // Take: off again, for the car's own
	bool bOn = false; Ride::Corner At[2]; // how they stand, front and rear
	// Tells a wheel how the car stands around it: the tire gives way under the car's weight and tucks in under the fender (TyreMove in RideSurface.ush).
	static void Press(UStaticMeshComponent* Wheel, const FQuat& Turn, const FVector& Hub, const FVector& Down, float Sink, const Ride::Corner& C, const FVector& Arch);

private:
	struct FMade { Ride::WheelMesh Mesh[4]; Ride::Corner At[2]; Ride::RimSet Rims; Ride::WheelLook Look; int32 Order = 0; bool bGood = false; }; using FBox_ = TSharedPtr<FMade, ESPMode::ThreadSafe>;
	struct FPost { FCriticalSection Lock; FBox_ Last; }; TSharedPtr<FPost, ESPMode::ThreadSafe> Post = MakeShared<FPost, ESPMode::ThreadSafe>(); int32 Orders = 0; TArray<TWeakObjectPtr<UMaterialInstanceDynamic>> Painted;
	static UStaticMesh* Build(UObject* Owner, const Ride::WheelMesh& M, bool bRight, bool bCaliper, const TArray<UMaterialInterface*>& Wear);
};
