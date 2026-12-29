#pragma once
#include "CoreMinimal.h"
#include "UI/Sheet.h"

class UTexture; class UTextureRenderTarget2D;

// Paints a UI/Sheet onto a picture inside the world: the phone's screen, the car's, its dials. Which: the picture a number on the sheet stands for, or nothing.
void RidePaint(UObject* World, UTextureRenderTarget2D* Onto, const Ride::Sheet& What, TFunctionRef<UTexture*(int32)> Which);
