#pragma once
#include "RideUnits.h"
#include "CoreMinimal.h"
#include "UObject/GCObject.h"

class AActor; class UMaterialInstanceDynamic; class UStaticMesh; class UStaticMeshComponent; namespace Ride { class RideMap; struct SkyNow; }

// Rain and snow as one sees them from where the camera is: thousands of drops or flakes in a box that travels along, lit by sky and lamps, drawn out by how fast one goes through them, none of them inside the car or a tunnel; and the small crowns where drops hit the road.
// Everything is one mesh whose cards the graphics card itself puts in place (tools/unreal/unreal_weather.py), so it costs this computer next to nothing. How hard it falls comes from World/Weather, the same for everybody. RideCar owns one, as it does an FRideStorm.
struct FRideRoof { FTransform At; FVector Mid = FVector::ZeroVector, Half = FVector::ZeroVector; double Deaf = 0; template <class F> static FRideRoof Of(const F& ToWorld, const Ride::Vec& Low, const Ride::Vec& High, double Deaf) { const Ride::Vec M = (Low + High) * .5; const FVector C = Ride::ToUnreal(ToWorld(M)), X = Ride::ToUnreal(ToWorld(M + Ride::Vec{1, 0, 0})) - C, Y = Ride::ToUnreal(ToWorld(M + Ride::Vec{0, 0, 1})) - C, Z = Ride::ToUnreal(ToWorld(M + Ride::Vec{0, 1, 0})) - C; const FVector Up(0, 0, 1); FRideRoof R; const Ride::Vec H = (High - Low) * .5; const bool bFlat = FMath::Abs(Z.Z) > 50; R.At = FTransform(FRotationMatrix::MakeFromXZ(X, Up).ToQuat(), C); R.Half = bFlat ? FVector(H.X, H.Z, H.Y) * 100 : FVector(H.X, H.Y, H.Z) * 100; (void)Y; R.Deaf = Deaf; return R; } }; // the building the eye is in: no rain falls in there, and it is heard less (Deaf, 0 to 1). Low and High in the building's own measure, whose height may be Y or Z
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
