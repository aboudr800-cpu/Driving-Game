#include "Game/RideStorm.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Game/RideMood.h"
#include "Game/RideUnits.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/RideSound.h"

void FRideStorm::Open(AActor* Owner, URideSound* Ears)
{
	Of = Owner; Ears_ = Ears; Rules = Ride::Storm(); Rules.Random = [] { return double(FMath::FRand()); }; Rules.OnStrike = [this](const Ride::Bolt& B) { bNew = true; if (!Rules.bLed && Struck) Struck(FMath::RoundToInt32(B.Away / Ride::Storm::Unit)); };
	Bolt = NewObject<UInstancedStaticMeshComponent>(Owner); Bolt->SetupAttachment(Owner->GetRootComponent()); Bolt->SetMobility(EComponentMobility::Movable); Bolt->SetUsingAbsoluteLocation(true); Bolt->SetUsingAbsoluteRotation(true); Bolt->SetUsingAbsoluteScale(true); Bolt->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"))); Bolt->SetCollisionEnabled(ECollisionEnabled::NoCollision); Bolt->SetCastShadow(false); Bolt->SetVisibility(false); Bolt->RegisterComponent();
	if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/World/Materials/M_Bolt.M_Bolt"), nullptr, LOAD_NoWarn | LOAD_Quiet)) { Lit = UMaterialInstanceDynamic::Create(M, Owner); Bolt->SetMaterial(0, Lit); }
	// Its light on the land, without shadows: those of a whole forest for a tenth of a second would make the picture stumble.
	Flash = NewObject<UDirectionalLightComponent>(Owner); Flash->SetupAttachment(Owner->GetRootComponent()); Flash->SetMobility(EComponentMobility::Movable); Flash->SetUsingAbsoluteRotation(true); Flash->SetCastShadows(false); Flash->SetAtmosphereSunLight(false); Flash->SetIntensity(0); Flash->SetUseTemperature(true); Flash->SetTemperature(9500); Flash->SetVisibility(false); Flash->RegisterComponent();
}
void FRideStorm::Close() { if (Of.IsValid()) RideMood::Flash(0); if (Bolt) Bolt->DestroyComponent(); if (Flash) Flash->DestroyComponent(); Bolt = nullptr; Flash = nullptr; Lit = nullptr; Ears_ = nullptr; Struck = nullptr; Of = nullptr; }
void FRideStorm::AddReferencedObjects(FReferenceCollector& C) { C.AddReferencedObject(Bolt); C.AddReferencedObject(Lit); C.AddReferencedObject(Flash); C.AddReferencedObject(Ears_); }

void FRideStorm::Show(float Seconds, const FVector& Eye, double Yaw, double Speed, bool bInside, bool bLed, double Covered)
{
	if (!Of.IsValid() || !Bolt || !Flash) return; Rules.bLed = bLed; Rules.Strength = double(RideMood::Storm()); Rules.Step(FMath::Min(double(Seconds), .1)); const double F = Rules.Flash(), Seen = Rules.Seen();
	if (Ears_) { const TSharedPtr<Ride::StormSound> S = Ears_->Storm(); S->Set(double(RideMood::Rain()), Speed, bInside, Covered); for (const std::array<double, 2>& D : Rules.Due) S->Clap(D[0], FMath::Sin(Yaw - D[1]) * .7, double(FMath::FRand()), Covered); } Rules.Due.clear();
	if (bNew)
	{
		bNew = false; const Ride::Bolt& B = Rules.Now(); Foot = FVector(Eye.X, Eye.Y, Eye.Z - 4000) + Ride::WayToUnreal({-FMath::Sin(B.Way), 0, -FMath::Cos(B.Way)}) * (B.Away * 100); Thin = FMath::Exp(-B.Away / 2200); const double Wide = FMath::Max(1.0, B.Away / 500); TArray<FTransform> At; At.Reserve(int32(B.Parts.size())); // never thinner than the screen can draw
		for (size_t I = 0; I < B.Parts.size(); I++) { const FVector A = Ride::WayToUnreal(B.Parts[I][0]) * 100, C = Ride::WayToUnreal(B.Parts[I][1]) * 100, D = C - A; const double Long = D.Size(); if (Long < 1) continue; const double T = B.Thick[I] * Wide; At.Emplace(FRotationMatrix::MakeFromZ(D / Long).ToQuat(), Foot + (A + C) / 2, FVector(T, T, Long / 100 + T * .5)); }
		Bolt->ClearInstances(); Bolt->AddInstances(At, false, true); Flash->SetWorldRotation((FVector(Eye.X, Eye.Y, Eye.Z) - (Foot + FVector(0, 0, FMath::Max(45000.0, B.Away * 60)))).Rotation());
	}
	Bolt->SetVisibility(Seen > .02 && Lit != nullptr); if (Lit && Seen > .02) Lit->SetScalarParameterValue(TEXT("Lit"), float(Seen * Seen * Thin)); if (F < .004 && Was < .004) return; Was = F; Flash->SetVisibility(F > .01); Flash->SetIntensity(float(F * F * 26 * Thin)); RideMood::Flash(float(F * Thin));
}
