#pragma once
#include "CoreMinimal.h"

// Changes sky, light, mist, wetness and the camera's settings of the level that is running to one of the moods in Config/Moods.json. The level itself is built by tools/unreal/unreal_scene.py. Gives back how much grip there is: 1 on a dry road.
namespace RideMood { double Apply(UWorld* World, const FString& Name); void Lift(UWorld* World, const FVector& Eye); float Posts(); float Rain(); float Storm(); void Flash(float How); } // Lift: the mist lies in the valleys, so it thins as the camera climbs, and round the places with a view (Air of RideForest). Posts: how bright the lamps along the road burn, 0 by day. Rain, Storm: how hard it rains, how often it strikes. Flash: the whole sky lit by a bolt, 0 to 1
