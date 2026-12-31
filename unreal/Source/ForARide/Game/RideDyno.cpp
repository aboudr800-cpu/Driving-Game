#include "Game/RideDyno.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"

namespace { constexpr double Deck = .36, Proud = .012, Drum = .235, HalfUnit = .55, Below = .52, Ring = .45, RingOut = 1.29, RingHigh = .046; } // as in park_parts.py: the deck's top, how far the drums stand out of it, their radius; half a unit's length; how deep the whole thing waits under the ground; where the rings for the straps are

void FRideDyno::AddReferencedObjects(FReferenceCollector& C) { for (TObjectPtr<UStaticMeshComponent>& P : Parts) C.AddReferencedObject(P); }
void FRideDyno::Close() { for (TObjectPtr<UStaticMeshComponent>& P : Parts) { if (P) P->DestroyComponent(); P = nullptr; } bMade = bShown = false; Up = Omega = Pulls = 0; }
void FRideDyno::See(bool bOn) { if (bOn == bShown) return; bShown = bOn; for (TObjectPtr<UStaticMeshComponent>& P : Parts) if (P) P->SetVisibility(bOn); }
double FRideDyno::Lift() const { return !Parts[Unit0] ? 0 : FMath::Max(0.0, Deck + Proud - Below * (1 - FMath::SmoothStep(0.0, 1.0, Up))); }

void FRideDyno::Step(AActor* O, bool bOpen, const Ride::CarSpec& S, double Rpm, float Seconds)
{
	if (!bOpen && Up <= 0) return; const double Dt = FMath::Min(double(Seconds), .1); Up = FMath::Clamp(Up + (bOpen ? 1 : -1.7) * Dt / 1.1, 0.0, 1.0); Time += Dt; bFront = S.FrontDrive > .01;
	if (bOpen && !bMade)
	{
		static const TCHAR* const Of[] = {TEXT("DynoUnit"), TEXT("DynoUnit"), TEXT("DynoDrum"), TEXT("DynoDrum"), TEXT("DynoPlate"), TEXT("DynoRamp"), TEXT("DynoRamp"), TEXT("DynoFan"), TEXT("DynoDesk")}; bMade = true;
		for (int32 K = 0; K < Many; K++)
		{
			const TCHAR* const Name = K < Strap0 ? Of[K] : K < Hook0 ? TEXT("DynoStrap") : K < Ratchet0 ? TEXT("DynoHook") : TEXT("DynoRatchet"); UStaticMesh* const M = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/World/Park/SM_%s.SM_%s"), Name, Name), nullptr, LOAD_NoWarn | LOAD_Quiet); if (!M) continue;
			UStaticMeshComponent* const C = NewObject<UStaticMeshComponent>(O); C->SetupAttachment(O->GetRootComponent()); C->SetStaticMesh(M); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetVisibility(false); C->RegisterComponent(); Parts[K] = C;
		}
		if (!Parts[Unit0]) UE_LOG(LogTemp, Warning, TEXT("No dyno under the car: run tools/unreal/unreal_park.py"));
	}
	See(Up > 0 && Parts[Unit0]); double Ratio = 1, Near = 1e9; for (const double G : S.Gears) if (FMath::Abs(FMath::Loge(FMath::Max(G, .01))) < Near) { Near = FMath::Abs(FMath::Loge(FMath::Max(G, .01))); Ratio = G; }
	const double Want = Rpm > 0 ? Rpm * UE_DOUBLE_TWO_PI / 60 / FMath::Max(.1, Ratio * S.Final) : 0; Omega = Rpm > 0 ? FMath::FInterpTo(Omega, Want, Dt, 9.0) : FMath::Max(0.0, Omega - (18 + Omega * .9) * Dt); /* the brake takes hold when the pull is over */ Wheel = FMath::Fmod(Wheel + Omega * Dt, UE_DOUBLE_TWO_PI * 1000); bPulls = Rpm > 0; Engine = bPulls ? Rpm : FMath::Max(S.Idle, Omega * Ratio * S.Final * 60 / UE_DOUBLE_TWO_PI); /* foot off: the drums drive the engine now, and it pops */ Pulls = FMath::FInterpTo(Pulls, Rpm > 0 ? 1.0 : 0.0, Dt, 5.0);
}
// It leans back against its straps under full throttle, and trembles with the drums.
FTransform FRideDyno::Body() const { const double Hard = FMath::Min(1.0, Omega / 120); return FTransform(FQuat(FVector::RightVector, -Pulls * .011 - .0009 * Hard * FMath::Sin(Time * 71)) * FQuat(FVector::ForwardVector, .0012 * Hard * FMath::Sin(Time * 57 + 1)), FVector(0, 0, Lift() * 100 + .14 * Hard * FMath::Sin(Time * 83))); }

void FRideDyno::Place(const Ride::CarPhysics& C, const FVector& G)
{
	if (!On() || !Parts[Unit0]) return; const FTransform Back = Body().Inverse(); const double Low = G.Z - Below * 100 * (1 - FMath::SmoothStep(0.0, 1.0, Up)), Front = -C.Wheels[0].Z * 100, Rear = -C.Wheels[2].Z * 100, Half = HalfUnit * 100;
	const auto Put = [&](int32 K, const FVector& At, double Yaw = 0, const FVector& Size = FVector::OneVector) { if (Parts[K]) Parts[K]->SetRelativeTransform(FTransform(FQuat(FVector::UpVector, FMath::DegreesToRadians(Yaw)), At, Size) * Back); }; // the dyno stands still, the car on it moves
	for (int32 E = 0; E < 2; E++) { const double X = E ? Rear : Front; const Ride::WheelState& W = C.Wheels[size_t(E * 2)]; Put(Unit0 + E, FVector(X, 0, Low)); if (Parts[Drum0 + E]) Parts[Drum0 + E]->SetRelativeTransform(FTransform(FQuat(FVector::RightVector, -FMath::Fmod(Turned(E * 2) * W.Radius / Drum, UE_DOUBLE_TWO_PI)), FVector(X, 0, Low + (Deck + Proud - Drum) * 100)) * Back); }
	Put(Plate, FVector((Front + Rear) / 2, 0, Low), 0, FVector(FMath::Max(.05, (Front - Rear - 2 * Half) / 100), 1, 1)); Put(Ramp0, FVector(Front + Half, 0, Low)); Put(Ramp1, FVector(Rear - Half, 0, Low), 180); Put(Fan, FVector(Front + 330, 0, Low)); Put(Desk, FVector((Front + Rear) / 2 + 30, 285, Low), 90);
	// Four straps, from under the body to the rings in the deck. They go with the car at one end and stand still at the other.
	for (int32 K = 0; K < 4; K++)
	{
		const double Side = K % 2 ? 1 : -1, X = K < 2 ? Front + Ring * 100 : Rear - Ring * 100; const FVector A(X, Side * RingOut * 100, Low + (Deck + RingHigh) * 100), B = Body().TransformPosition(FVector(X, Side * 46, G.Z + 27)), D = B - A; const double Long = D.Size(); const FQuat Way = FRotationMatrix::MakeFromXZ(D / Long, FVector::UpVector).ToQuat();
		const auto Hang = [&](int32 N, const FVector& At, double Size) { if (Parts[N]) Parts[N]->SetRelativeTransform(FTransform(Way, At, FVector(Size, 1, 1)) * Back); }; Hang(Hook0 + K, A, 1); Hang(Strap0 + K, A + D / Long * 5, FMath::Max(.01, (Long - 5) / 100)); Hang(Ratchet0 + K, A + D * .42, 1);
	}
}
