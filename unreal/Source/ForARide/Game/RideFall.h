#pragma once
#include "CoreMinimal.h"
#include "UObject/GCObject.h"

class AActor; class UMaterialInstanceDynamic; class UStaticMesh; class UStaticMeshComponent; namespace Ride { class RideMap; struct SkyNow; }

// Rain and snow as one sees them from where the camera is: thousands of drops or flakes in a box that travels along, lit by sky and lamps, drawn out by how fast one goes through them, none of them inside the car or a tunnel; and the small crowns where drops hit the road.
// Everything is one mesh whose cards the graphics card itself puts in place (tools/unreal/unreal_weather.py), so it costs this computer next to nothing. How hard it falls comes from World/Weather, the same for everybody. RideCar owns one, as it does an FRideStorm.
class FRideFall : public FGCObject
{
public:
	struct FFrom { FVector Eye = FVector::ZeroVector; float FieldOfView = 70, Dots = 1920; FTransform Car; FVector Mid = FVector(0, 0, 70), Half = FVector(210, 92, 66); bool bCar = true; }; // the camera, degrees across, and how many dots wide the screen is; the car whose inside stays dry: where it stands, and the middle and half the size of its cabin, centimetres, X ahead
	void Open(AActor* Owner); void Close(); bool IsOpen() const { return Of.IsValid(); }
	void Show(float Seconds, const FFrom& From, const Ride::SkyNow& Now, const Ride::RideMap& Map); // once a picture, after the camera has been put where it is
	double Roofed() const { return Under; }                                                       // 0 under the sky, 1 in a tunnel
	virtual void AddReferencedObjects(FReferenceCollector& C) override; virtual FString GetReferencerName() const override { return TEXT("FRideFall"); }

private:
	enum EKind { Rain_, Snow_, Splash_, Kinds }; TWeakObjectPtr<AActor> Of; TObjectPtr<UStaticMesh> Cards; TObjectPtr<UStaticMeshComponent> Parts[Kinds]; TObjectPtr<UMaterialInstanceDynamic> Looks[Kinds]; FVector Last = FVector::ZeroVector, Go = FVector::ZeroVector, Gone[2] = {FVector::ZeroVector, FVector::ZeroVector}; double Clock = 0, Under = 0; bool bNew = true;
};
