#pragma once
#include "CoreMinimal.h"
#include "Effects/Cones.h"
#include "Effects/Flames.h"
#include "Effects/Skids.h"
#include "Effects/TyreSmoke.h"
#include "UObject/GCObject.h"

class AActor; class UInstancedStaticMeshComponent; class UMaterialInstanceDynamic; class UPointLightComponent; class URectLightComponent; class UStaticMesh;

// One car in this picture, whoever drives it.
struct FRideEffectCar
{
	uint64 Id = 0; FTransform Body; const Ride::CarPhysics* Car = nullptr; FName Kind; // Id: the same in every picture, and nobody else's. Body: as its mesh is drawn, standing on the ground in the middle between the axles. Car: the driving model, for the player's, friends' and police cars; without one (traffic) Kind says which car it is
	bool bHazard = false, bGlow = false, bBangs = true; FLinearColor Glow = FLinearColor(.0284f, .1470f, 1.f); double Stands[2] = {0, 0}; Ride::ExhaustTaste Taste; // bHazard: its hazard lights are on. bGlow: it has underglow, in this colour (linear). Stands: how far from the middle its front and rear wheels are drawn, 0 where the driving model has them. Taste: the player's choice of backfires
	double Rolls = 0; bool bPulls = false; // on the dyno: the engine's revs there instead of the driving model's, 0 if not, and whether it pulls
	FVector Velocity = FVector::ZeroVector; bool bHeavy = false; double Width = 1.85, Length = 4.6, Height = 1.4; // for cars without a driving model: centimetres a second, a truck, metres
};

// What cars leave behind and throw about: skid marks, tyre smoke, dust and spray, fire from the exhaust with its light, hazard lamps, underglow; and the cones of the practice yard. The sums are in Effects/ (plain C++), the materials come from tools/unreal/unreal_effects.py. RideCar owns one for everybody.
class FRideEffects : public FGCObject
{
public:
	void Open(AActor* Owner); void Close(); bool IsOpen() const { return Of.IsValid(); }
	void Show(float Seconds, const FVector& Eye, const FVector& Ahead, float FieldOfView, double Wet, double Dark, const FVector& Wind, TConstArrayView<FRideEffectCar> Cars, const Ride::Ground& World); // once a picture, after every car has been put where it is. FieldOfView: degrees across; Wet and Dark: 0 to 1; Wind: centimetres a second
	void Clear(); double Smoke = 1, Relay = -1; bool bCalm = false; /* the menu waits beside a car that drove a moment ago: no flame hangs in the air behind it */ // Clear: for a new map. Smoke: the player's choice of how much, 1 as usual, 0 none. Relay: the time of the relay in the cabin, so that lamps and ticking agree; below 0 its own
	void Yard(const FVector& Middle); void StandUp() { Cones.Reset(); } double Struck() const { return Hit; } // Yard: puts the cones of the practice yard there; Struck: metres a second of the car that has just knocked one over, for its thump
	virtual void AddReferencedObjects(FReferenceCollector& C) override; virtual FString GetReferencerName() const override { return TEXT("FRideEffects"); }

private:
	struct FTrack { Ride::Skids::Trail Marks[4]; Ride::TyreSmoke::Heat Hot[4]; TUniquePtr<Ride::PipeEar> Ear; TUniquePtr<Ride::PipeFire> Fire; FString Spec; double Owed = 0; uint32 Seen = 0; };
	struct FFlare { double Power = 0, Far = 0; FVector At = FVector::ZeroVector, Out = FVector::ForwardVector; FLinearColor Colour = FLinearColor::White; };
	UInstancedStaticMeshComponent* Many(UStaticMesh* Mesh, const TCHAR* Material, int32 Numbers, int32 Order); void Fill(UInstancedStaticMeshComponent* C, const TArray<FTransform>& At, const TArray<float>& Data, int32 Numbers); void Marks(); void Tubes(const FVector& Eye, double Dark, TConstArrayView<FRideEffectCar> Cars); void Light(TArray<FFlare>& Flares, const FVector& Eye);
	static constexpr int32 Lights = 6, Tubed = 5; // flames and hazard lamps that throw light at one time, and cars whose underglow does: the nearest ones
	TWeakObjectPtr<AActor> Of; TObjectPtr<UStaticMesh> Quad, Flat, ConeShape; TObjectPtr<UInstancedStaticMeshComponent> Puffs, Fires, Haze, Lamps, Stand; TArray<TObjectPtr<UInstancedStaticMeshComponent>> Rubber; TArray<TObjectPtr<UMaterialInstanceDynamic>> RubberLook; TArray<float> RubberShown; TArray<TObjectPtr<UPointLightComponent>> Flashes; TArray<TObjectPtr<class USpotLightComponent>> Throws; /* Throws: what goes away from the car; Flashes: only what the bumper around it gets */ TArray<TObjectPtr<URectLightComponent>> Strips;
	Ride::Skids Skids; Ride::TyreSmoke Air; Ride::YardCones Cones; TMap<uint64, TUniquePtr<FTrack>> Tracks; std::vector<Ride::SmokeCard> Cards; std::vector<Ride::FireCard> Burning; std::vector<Ride::PipeBang> Bangs; double Hit = 0, Clock = 0; uint32 Now = 0;
};
