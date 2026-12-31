#include "Game/RideChute.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Foot/Steps.h"
#include "Game/RideUnits.h"
#include "GameFramework/Actor.h"

void FRideChute::Close() { for (TObjectPtr<UStaticMeshComponent>* C : {&Cloth, &Line}) { if (*C) (*C)->DestroyComponent(); *C = nullptr; } bShown = false; Flies = Ride::Parachute(); }
void FRideChute::Show(AActor* O, const Ride::CarPhysics& Car, const FVector& Drawn, Ride::StepSound* Ears)
{
	const int32 Now = Flies.Heard; Flies.Heard = 0; if (Now && Ears) { Ears->Tell(Now == 1 ? Ride::Little::Clunk : Ride::Little::Suction); Ears->Tell(Ride::Little::Rustle); }
	const bool bOut = Flies.Out() && Flies.Far > .02; if (!bOut) { if (bShown) for (UStaticMeshComponent* C : {Cloth.Get(), Line.Get()}) if (C) C->SetVisibility(false); bShown = false; return; }
	if (!Cloth) for (const auto& [To, Name] : {std::pair{&Cloth, TEXT("ChuteOpen")}, std::pair{&Line, TEXT("ChuteLine")}})
	{
		UStaticMesh* const M = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/World/Park/SM_%s.SM_%s"), Name, Name), nullptr, LOAD_NoWarn | LOAD_Quiet); if (!M) return; UStaticMeshComponent* const C = NewObject<UStaticMeshComponent>(O); C->SetupAttachment(O->GetRootComponent()); C->SetUsingAbsoluteLocation(true); C->SetUsingAbsoluteRotation(true); C->SetUsingAbsoluteScale(true); C->SetStaticMesh(M); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->RegisterComponent(); *To = C;
	}
	if (!Line) return; if (!bShown) { bShown = true; Cloth->SetVisibility(true); Line->SetVisibility(true); }
	// The cloth's mesh runs back along -X from where the cords meet; the narrower it is, the further it reaches back. Falling, it lies flat and to one side.
	const FVector Hook = Drawn + (Ride::ToUnreal(Flies.Hook) - Ride::ToUnreal(Car.Pos)), Way = Ride::WayToUnreal(Flies.Way).GetSafeNormal(); const double Long = Ride::Parachute::Line * Flies.Far, Wide = FMath::Max(.05, Flies.Breath), Flat = 1 - .75 * Flies.Low; const FQuat Turn = FRotationMatrix::MakeFromXZ(-Way, FVector::UpVector).ToQuat();
	Cloth->SetWorldLocationAndRotation(Hook + Way * Long * 100, Turn); Cloth->SetWorldScale3D(FVector(FMath::Max(.05, Flies.Far) * (1.08 - .08 * FMath::Min(1.0, Wide)), Wide, Wide * Flat)); Line->SetWorldLocationAndRotation(Hook, FRotationMatrix::MakeFromXZ(Way, FVector::UpVector).ToQuat()); Line->SetWorldScale3D(FVector(FMath::Max(.01, Long), 1, 1));
}
