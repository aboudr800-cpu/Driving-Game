#pragma once
#include "CoreMinimal.h"
#include "Driving/CarPhysics.h"
#include "UObject/GCObject.h"

class AActor; class UStaticMeshComponent;

// The dyno under the car while the menu's page Dyno is open: a deck that comes up out of the ground, a unit with two drums for each axle, straps, a fan and the desk. During a pull the driven wheels turn on the drums as fast as the engine says in the gear nearest to 1 : 1. Its parts are made by tools/unreal/park_parts.py. RideCar owns one.
class FRideDyno : public FGCObject
{
public:
	void Close(); bool On() const { return Up > .001; } double Lift() const; double Turned(int32 Nr) const { return Turns(Nr) ? Wheel : 0; } double Speed(int32 Nr) const { return Turns(Nr) ? Omega : 0; } bool Turns(int32 Nr) const { return Nr > 1 || bFront; } double Revs() const { return Omega > 1 ? Engine : 0; } bool Pulling() const { return bPulls; } // Revs: of the engine, also while the drums run out after a pull, 0 at rest; Lift: metres the car is raised by; Turned: how far this wheel has turned on its drum, Speed: how fast it does, radians a second; only wheels the engine drives turn, so the front ones of a car with rear drive stand still
	void Step(AActor* Owner, bool bOpen, const Ride::CarSpec& Spec, double Rpm, float Seconds); // once a picture. Rpm: of the pull, 0 without one
	FTransform Body() const; void Place(const Ride::CarPhysics& Car, const FVector& Ground); // Body: how the car stands next to where it stood. Place: everything under it, in the car's own measure, cm. Ground: the road under the middle of the car there
	virtual void AddReferencedObjects(FReferenceCollector& C) override; virtual FString GetReferencerName() const override { return TEXT("FRideDyno"); }

private:
	enum EPart { Unit0, Unit1, Drum0, Drum1, Plate, Ramp0, Ramp1, Fan, Desk, Strap0, Hook0 = Strap0 + 4, Ratchet0 = Hook0 + 4, Many = Ratchet0 + 4 }; TObjectPtr<UStaticMeshComponent> Parts[Many]; bool bMade = false, bShown = false; double Up = 0, Wheel = 0, Omega = 0, Pulls = 0, Time = 0, Engine = 0; bool bPulls = false, bFront = false; void See(bool bOn);
};
