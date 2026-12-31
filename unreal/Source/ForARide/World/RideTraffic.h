#pragma once
#include <memory>
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Driving/Traffic.h"
#include "World/RideSpin.h"
#include "RideTraffic.generated.h"

class UInstancedStaticMeshComponent; class USpotLightComponent;

// The other people on the road, drawn: every kind of vehicle at once, each with its own paint, turning wheels, brake lights, signals and headlights. How they drive is in Driving/Traffic. The player's car brings it along; meshes come from tools/unreal/unreal_traffic.py.
UCLASS()
class FORARIDE_API ARideTraffic : public AActor
{
	GENERATED_BODY()

public:
	ARideTraffic();
	void Open(const Ride::RideMap& Map, double Amount);
	bool Step(Ride::CarPhysics& Car, bool bTouch) { if (Drivers) Drivers->Step(Ride::StepTime, Car, bTouch); return Drivers != nullptr; } // with every step of the physics
	void Clear(const Ride::Vec& At, double Metres = 22) { if (Drivers) Drivers->Leave(At.X, At.Z, Metres); }
	void Show(double Between, double Seconds, const FVector& Eye); // Between: how far the picture is between the last two steps
	void SetAmount(double A) { if (Drivers) Drivers->Amount = A; }
	void Around(const Ride::Vec& At, double Far, std::vector<Ride::CarShape>& Out) const { if (Drivers) Drivers->Around(At.X, At.Z, Far, Out); } void SetOnFoot(const std::vector<Ride::Vec>& Who) { if (Drivers) Drivers->OnFeet = Who; } // people on the road, whom everybody brakes for
	Ride::Traffic* People() { return Drivers.get(); } void SetCompany(const std::vector<const Ride::CarPhysics*>& Who) { if (Drivers) Drivers->Company = Who; } // for the police; and whom everybody else has to look out for
	void SetPace(double P) { if (Drivers) Drivers->Pace = P; }

private:
	struct FPart { UInstancedStaticMeshComponent* Mesh = nullptr; FVector Hub = FVector::ZeroVector; double Radius = 0; TArray<FTransform> Now, Was; }; // a hub and a radius for wheels
	struct FFast { TSharedPtr<FRideSheet, ESPMode::ThreadSafe> Sheet; FVector Hub; double Radius; }; // how an axle's wheels look at speed, until it is ready to be drawn
	struct FKind { TArray<FPart> Parts; TArray<FFast> Fast; double Wheel = 0; TArray<float> Looks; double Long = 0; }; // paint, brake light, signal, a number of its own, how far its wheels turn in a moment, how much of their spokes has run together
	struct FPose { FTransform At; double Spin; float Dive; };
	FPart& Add(FKind& Kind, UStaticMesh* Mesh); void Put(FKind& Kind, int64 Id, const FTransform& At, double Way, uint32 Paint, const Ride::Driver& D, float Dive);

	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> All; UPROPERTY() TArray<TObjectPtr<USpotLightComponent>> Beams;
	std::unique_ptr<Ride::Traffic> Drivers; const Ride::RideMap* Road = nullptr; TArray<FKind> Kinds; TMap<int64, FPose> Before, After; double Time = 0;
};
