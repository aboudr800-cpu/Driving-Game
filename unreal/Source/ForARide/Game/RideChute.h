#pragma once
#include "CoreMinimal.h"
#include "Race/Chute.h"
#include "UObject/GCObject.h"

class AActor; class UStaticMeshComponent; namespace Ride { class StepSound; }

// The parachute behind a car as one sees it: cloth and cords, blown up by how far it is open, and the line to the car. How it flies is in Race/Chute; its parts are made by tools/unreal/park_parts.py. Every ARideCar owns one, the player's and everybody else's.
class FRideChute : public FGCObject
{
public:
	Ride::Parachute Flies; void Close(); void Show(AActor* Owner, const Ride::CarPhysics& Car, const FVector& Drawn, Ride::StepSound* Ears); // Drawn: where the car's middle is in this picture, between two steps of the driving model
	virtual void AddReferencedObjects(FReferenceCollector& C) override { C.AddReferencedObject(Cloth); C.AddReferencedObject(Line); } virtual FString GetReferencerName() const override { return TEXT("FRideChute"); }

private:
	TObjectPtr<UStaticMeshComponent> Cloth, Line; bool bShown = false;
};
