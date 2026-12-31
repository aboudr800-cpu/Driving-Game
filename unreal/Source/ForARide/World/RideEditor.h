#pragma once
#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "RideEditor.generated.h"

class UMaterial; class UMaterialExpression; class UMaterialInterface; class UStaticMesh;

// A mesh on its way to becoming an asset: centimetres, Unreal's axes, corners in the order Unreal wants.
struct FRideShape
{
	struct FPart { FName Slot; UMaterialInterface* Material = nullptr; TArray<int32> Corners; };
	TArray<FVector3f> At, Normal; TArray<TArray<FVector2f>> Uvs; TArray<FPart> Parts;
};

// Editor work that Unreal's own scripts cannot do. Used by RideWorld, RideForest and tools/unreal/unreal_cars.py.
UCLASS()
class FORARIDE_API URideEditor : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
#if WITH_EDITOR
	// Makes the mesh or replaces the one that is there. NaniteBits: places are kept to 1 / 2^bits cm, the same in every mesh, so that neighbours meet; below 0 for a mesh without Nanite. bKeepArea: for needles, which must not wear thin far off.
	static UStaticMesh* Save(const FString& Path, const FRideShape& Shape, int32 NaniteBits, bool bKeepArea = false);
	static void Keep(UObject* Asset);

	// A .rmesh of car_parts.py or plant_parts.py. bPlant: as Nanite, and its leaves keep their area far off.
	UFUNCTION(BlueprintCallable, Category = "Ride") static UStaticMesh* ImportParts(const FString& File, const FString& Path, bool bPlant, bool bBuilt = false); // built: a building or a thing, which Nanite draws as it is
	// Puts many copies of a few models into the level as one actor: place K gets model Which[K]. An actor of the same name goes first.
	UFUNCTION(BlueprintCallable, Category = "Ride") static AActor* PutMany(const FString& Label, const TArray<UStaticMesh*>& Meshes, const TArray<int32>& Which, const TArray<FTransform>& Places);
	// Joins two outputs of a block of sums to a material's clear coat, which scripts cannot reach.
	UFUNCTION(BlueprintCallable, Category = "Ride") static void Varnish(UMaterial* Material, UMaterialExpression* From, const FString& Coat, const FString& Rough);
	// The race park's crowd: every one of its people in every pose as a mesh of their own, /Game/World/Crowd/SM_Fan_<who>_<pose>. Only: one of them, below 0 all. Gives back how many meshes there are. In World/RideCrowd.cpp.
	UFUNCTION(BlueprintCallable, Category = "Ride") static int32 BakeCrowd(UStaticMesh* Cap, UStaticMesh* Phone, int32 Only = -1);
#endif
};
