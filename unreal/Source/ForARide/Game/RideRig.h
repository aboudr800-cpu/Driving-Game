#pragma once
#include "CoreMinimal.h"
#include "UObject/GCObject.h"
#include "Wheels/Chassis.h"

class AActor; class UMaterialInterface; class USceneComponent; class UStaticMeshComponent;

// The car on four posts, seen through: coilovers, arms and anti-roll bars at work under a body of glass, on the menu's page of the suspension. What moves it is Wheels/Chassis's ShakerRig, the same physics as on the road. RideCar owns one.
class FRideRig : public FGCObject
{
public:
	void Close(); bool On() const { return Up > .001; } double Lift() const { return Up * .42; } // metres the whole car is raised by
	// Once a picture. bOpen: the page is open. Spec: what the car is now.
	void Step(AActor* Owner, bool bOpen, const Ride::CarSpec& Spec, const TArray<UStaticMeshComponent*>& Skin, float Seconds);
	void Refit(const Ride::CarSpec& Spec) { if (Rig) Rig->Refit(Spec); }
	const Ride::CarPhysics* Car() const { return Rig ? Rig->Car.get() : nullptr; } FTransform Body() const; // how the shaken car stands next to where it stood
	void Place(const Ride::CarSpec& Spec, const FVector& Ground); // everything under it, in the car's own measure: from the centre of mass, cm. Ground: the road under the middle of the car there
	const std::vector<std::array<float, 3>>* Trace() const { return Rig ? &Rig->Trace : nullptr; } const char* Doing() const;
	virtual void AddReferencedObjects(FReferenceCollector& C) override; virtual FString GetReferencerName() const override { return TEXT("FRideRig"); }

private:
	UStaticMeshComponent* Make(AActor* Owner, const TCHAR* Mesh); void See(const TArray<UStaticMeshComponent*>& Skin, bool bThrough); static void Between(UStaticMeshComponent* C, const FVector& A, const FVector& B, double Thick);
	struct FCorner { TObjectPtr<UStaticMeshComponent> Low, Top, Ring, Main, Tender, Post, Rods[7], Joints[4]; }; FCorner Corners[4]; TObjectPtr<UStaticMeshComponent> Bars[2];
	TUniquePtr<Ride::ShakerRig> Rig; double Up = 0; FString Of; bool bMade = false, bThin = false; TArray<TWeakObjectPtr<UStaticMeshComponent>> Thin; TArray<TArray<TObjectPtr<UMaterialInterface>>> Was;
};
