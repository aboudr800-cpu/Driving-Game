#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RideWorld.generated.h"

// Place one in an empty level, choose a map and press Bake: it makes the Nanite meshes of the road and the land and puts them in the level.
// Start with a small Reach around one road point; 0 bakes the whole map. The materials are looked for in /Game/World/Materials: M_Asphalt, M_White, M_Yellow, M_Land, M_Paving, M_Concrete, M_Steel, M_Stone, M_Lining.
UCLASS()
class FORARIDE_API ARideWorld : public AActor
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Category = "Ride") FString MapName = TEXT("forest");
	UPROPERTY(EditAnywhere, Category = "Ride") int32 AroundPoint = 0; // a road point, as in RideCar's StartPoint
	UPROPERTY(EditAnywhere, Category = "Ride", meta = (ClampMin = 0)) double Reach = 400; // metres

#if WITH_EDITOR
	UFUNCTION(CallInEditor, Category = "Ride") void Bake();
#endif
};
