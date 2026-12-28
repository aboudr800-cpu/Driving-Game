#pragma once
#include "CoreMinimal.h"

// Changes sky, light, mist, wetness and the camera's settings of the level that is running to one of the moods in Config/Moods.json. The level itself is built by tools/unreal/unreal_scene.py. Gives back how much grip there is: 1 on a dry road.
namespace RideMood { double Apply(UWorld* World, const FString& Name); }
