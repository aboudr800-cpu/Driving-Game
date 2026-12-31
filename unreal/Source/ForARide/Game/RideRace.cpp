#include "Game/RideRace.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Game/RideMood.h"
#include "Game/RideUnits.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Sound/RideSound.h"

void FRideRace::Open(AActor* Owner, const Ride::RideMap& Map)
{
	Of = Owner; Road = &Map; Rules = MakeUnique<Ride::Race>(Map); Rules->Tip = [this](const std::string& T) { Tip = T; };
	const auto Many = [Owner](const TCHAR* Mesh, const TCHAR* Skin) { UInstancedStaticMeshComponent* C = NewObject<UInstancedStaticMeshComponent>(Owner); C->SetupAttachment(Owner->GetRootComponent()); C->SetMobility(EComponentMobility::Movable); C->SetUsingAbsoluteLocation(true); C->SetUsingAbsoluteRotation(true); C->SetUsingAbsoluteScale(true); C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, Mesh)); if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, Skin, nullptr, LOAD_NoWarn | LOAD_Quiet)) C->SetMaterial(0, M); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetNumCustomDataFloats(3); C->RegisterComponent(); return C; };
	Tiles = Many(TEXT("/Engine/BasicShapes/Plane.Plane"), TEXT("/Game/World/Materials/M_PoliceLed.M_PoliceLed")); Tiles->SetCastShadow(false); Posts = Many(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")); // the lamps of a police car's light bar: a board of lights, white ones and dark ones
}
void FRideRace::Close() { Meets.Enter(nullptr); Rules.Reset(); for (TObjectPtr<UInstancedStaticMeshComponent>* C : {&Tiles, &Posts}) { if (*C) (*C)->DestroyComponent(); *C = nullptr; } White.Reset(); bShown = false; Bright = -1; Road = nullptr; Of = nullptr; }
void FRideRace::AddReferencedObjects(FReferenceCollector& C) { C.AddReferencedObject(Tiles); C.AddReferencedObject(Posts); }

void FRideRace::Paint(float To) { Bright = To; for (int32 I = 0; I < White.Num(); I++) for (int32 K = 0; K < 3; K++) Tiles->SetCustomDataValue(I, K, White[I] ? To * (K == 2 ? .92f : 1.f) : 0.f, false); Tiles->MarkRenderStateDirty(); }
void FRideRace::Show()
{
	if (!Rules || !Road || !Tiles || !Posts) return; const std::optional<Ride::Place>& End = Rules->Finish(); const bool bWant = End.has_value(); const float Want = FMath::Lerp(.45f, .03f, FMath::Clamp(float(RideMood::Dark()), 0.f, 1.f)); // as bright as a white board in the sun, and no more than a sign at night
	if (bWant != bShown || (bWant && (End->X != X || End->Z != Z)))
	{
		bShown = bWant; Tiles->ClearInstances(); Posts->ClearInstances(); White.Reset(); if (!bWant) return; X = End->X; Z = End->Z; const Ride::RaceGate G = Ride::RaceGate::Of(*Road, *End); TArray<FTransform> At;
		for (const Ride::RaceGate::Tile& T : G.Tiles) { At.Emplace(FRotationMatrix::MakeFromZX(Ride::WayToUnreal(T.Out), Ride::WayToUnreal(T.Along)).ToQuat(), Ride::ToUnreal(T.At), FVector(T.Size, T.Size, 1)); White.Add(T.bWhite); } Tiles->AddInstances(At, false, false); // the engine's plane is a metre wide
		At.Reset(); for (const auto& P : G.Posts) { const FVector A = Ride::ToUnreal(P[0]), B = Ride::ToUnreal(P[1]); At.Emplace(FQuat::Identity, (A + B) / 2, FVector(.26, .26, FVector::Dist(A, B) / 100)); } if (At.Num()) Posts->AddInstances(At, false, false); Bright = -1;
	}
	if (bShown && FMath::Abs(Want - Bright) > .01f) Paint(Want);
}

void FRideRace::Draw(Ride::Sheet& S, const std::string& Key, bool bMiles, bool bWords, double Seconds, URideSound* Ears)
{
	if (!Rules) return; const Ride::RaceWords Its = bWords ? Rules->Says(Key, bMiles) : Ride::RaceWords(); View.Draw(S, Its, Rules->Dark, Seconds); ShowView.Draw(S, bWords && !Its.Any() ? Meets.Says() : Ride::RaceWords(), 0, Seconds); const int Now = View.Beep; View.Beep = 0; if (Now && Ears) if (const TSharedPtr<Ride::StepSound> Steps = Ears->Steps()) for (int K = 0; K < Now; K++) Steps->Tell(Ride::Little::Beep); // Go is twice as loud
}
