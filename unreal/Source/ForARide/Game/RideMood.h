#pragma once
#include "CoreMinimal.h"

namespace Ride { struct SkyNow; }

// Changes sky, light, mist, wetness and the camera's settings of the level that is running to one of the moods in Config/Moods.json. The level itself is built by tools/unreal/unreal_scene.py. Gives back how much grip there is: 1 on a dry road.
namespace RideMood { double Apply(UWorld* World, const FString& Name); void Sky(UWorld* World, const Ride::SkyNow& Now, float Town = 0); void Lift(UWorld* World, const FVector& Eye); float Posts(); float Rain(); float Storm(); void Flash(float How); float White(); float Dark(); } // Sky: Town is how much of a town stands around the camera, 0 to 1. Lift: the mist lies in the valleys, so it thins as the camera climbs, and round the places with a view (Air of RideForest). Posts: how bright the lamps along the road burn, 0 by day. Rain, Storm: how hard it rains, how often it strikes. Flash: the whole sky lit by a bolt, 0 to 1. White: how bright something has to be to be white in the picture, candela a square metre, so that screens and lamps look right in every light. Dark: 0 by day, 1 at night
// Sky: instead of a mood that stands still, the living sky of World/Weather.h: call it once a picture with Weather.Look(); everything here (Lift, Posts, Flash, White and so on) then goes by it. It brings in the sky's own air, clouds, sun, moon and stars the first time, and Apply puts them away again. The materials come from tools/unreal/unreal_weather.py.
