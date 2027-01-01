#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RideWorld.generated.h"

// Place one in an empty level, choose a map and press Bake: it makes the Nanite meshes of the road and the land and puts them in the level.
// Start with a small Reach around one road point; 0 bakes the whole map. Make the materials first, with tools/unreal/unreal_materials.py.
UCLASS()
class FORARIDE_API ARideWorld : public AActor
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Category = "Ride") FString MapName = TEXT("forest");
	UPROPERTY(EditAnywhere, Category = "Ride") int32 AroundPoint = 0; // a road point, as in RideCar's StartPoint
	UPROPERTY(EditAnywhere, Category = "Ride", meta = (ClampMin = 0)) double Reach = 400; // metres
	UPROPERTY(EditAnywhere, Category = "Ride") bool bPatch = false; // only make the squares within Reach again and keep all others
	UPROPERTY(EditAnywhere, Category = "Ride") bool bTownOnly = false; // of those, only the squares a town stands on
	UPROPERTY(EditAnywhere, Category = "Ride") bool bMeetingsOnly = false; // of those, only the squares where roads meet whose lengths are more than 256 m apart

#if WITH_EDITOR
	UFUNCTION(CallInEditor, BlueprintCallable, Category = "Ride") void Bake();
#endif
};
