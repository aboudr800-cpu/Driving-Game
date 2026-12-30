#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RideLamps.generated.h"

class ULightComponent; class USpotLightComponent;

// Gives a headlight the pattern of a real low beam (unreal_beam.py): it has to point level, its own cut-off keeps it off other people's eyes. Candelas: at its brightest spot.
void RideBeam(USpotLightComponent* Lamp, float Candelas);

// The light under the lamps along roads and streets. There are thousands of posts, so a few dozen lights go from post to post with the player, and fade where they come and go. unreal_city.py puts the posts.
UCLASS()
class FORARIDE_API ARideLamps : public AActor
{
	GENERATED_BODY()

public:
	ARideLamps();
	void Open(); // finds the posts of the level
	void Show(float Seconds, const FVector& Eye, const FVector& Ahead, float Bright); // Bright: 0 by day, 1 at dusk

private:
	struct FPost { FVector At; bool bRoad; }; struct FHeld { int32 Post = -1; float On = 0; };
	UPROPERTY() TArray<TObjectPtr<USpotLightComponent>> Lights; TArray<FPost> Posts; TArray<FHeld> Held; TSet<int32> Wanted; float Since = 1;
	enum class EFixed : uint8 { Tube, Lot, Stop }; struct FFixed { TWeakObjectPtr<ULightComponent> Lamp; EFixed Kind; float Full; }; TArray<FFixed> Fixed; float EvWas = -100, LampsWas = -1; void Follow(float Bright); // tunnels, rest areas, stops: lights that stay where they are
};
