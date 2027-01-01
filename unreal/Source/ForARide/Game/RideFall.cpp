#include "Game/RideFall.h"
#include "Components/StaticMeshComponent.h"
#include "Driving/RideMap.h"
#include "Engine/StaticMesh.h"
#include "Game/RideUnits.h"
#include "Game/RideSlot.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "StaticMeshAttributes.h"
#include "World/Weather.h"

static constexpr int32 FallMany = 26000; static const FVector FallBox(24, 24, 15); static constexpr double FallWide = 3; // metres; a third of it falls in a box three times as large, in clumps: what one sees of rain further off

// The cards: each knows which corner is which, and four numbers of its own. They lie about in the box only so that the mesh is as large as what it will show.
static UStaticMesh* FallCards(UObject* Owner)
{
	FMeshDescription D; FStaticMeshAttributes A(D); A.Register(); auto At = A.GetVertexPositions(); auto Normals = A.GetVertexInstanceNormals(); auto Tangents = A.GetVertexInstanceTangents(); auto Signs = A.GetVertexInstanceBinormalSigns(); auto Uvs = A.GetVertexInstanceUVs(); Uvs.SetNumChannels(3); auto Slots = A.GetPolygonGroupMaterialSlotNames(); UStaticMesh* Mesh = NewObject<UStaticMesh>(Owner);
	const FName Slot(TEXT("All")); const FPolygonGroupID Group = D.CreatePolygonGroup(); Slots[Group] = Slot; Mesh->GetStaticMaterials().Add(Ride::SlotOf(nullptr, Slot)); uint32 Seed = 7; const auto Any = [&Seed] { Seed += 0x9E3779B9u; uint32 N = Seed; N = (N ^ (N >> 16)) * 0x21F0AAADu; N = (N ^ (N >> 15)) * 0x735A2D97u; return float((N ^ (N >> 15)) >> 8) / 16777216.f; };
	for (int32 I = 0; I < FallMany; I++)
	{
		const FVector2f Ra(Any(), Any()), Rb(Any(), Any()); const FVector3f Mid((Ra.X - .5f) * 7200, (Ra.Y - .5f) * 7200, (Rb.X - .5f) * 4500); FVertexInstanceID C[4];
		for (int32 K = 0; K < 4; K++) { const FVector2f Q(float(K & 1), float(K >> 1)); const FVertexID V = D.CreateVertex(); At[V] = Mid + FVector3f((Q.X - .5f) * 10, 0, (Q.Y - .5f) * 10); C[K] = D.CreateVertexInstance(V); Normals[C[K]] = FVector3f(0, 0, 1); Tangents[C[K]] = FVector3f(1, 0, 0); Signs[C[K]] = 1; Uvs.Set(C[K], 0, Q); Uvs.Set(C[K], 1, Ra); Uvs.Set(C[K], 2, Rb); }
		const FVertexInstanceID One[] = {C[0], C[2], C[1]}, Two[] = {C[1], C[2], C[3]}; D.CreateTriangle(Group, One); D.CreateTriangle(Group, Two);
	}
	UStaticMesh::FBuildMeshDescriptionsParams How; How.bBuildSimpleCollision = false; How.bFastBuild = true; How.bUseHashAsGuid = false; How.bMarkPackageDirty = false; How.bCommitMeshDescription = false; TArray<const FMeshDescription*> All; All.Add(&D); Mesh->NeverStream = true; Mesh->BuildFromMeshDescriptions(All, How); return Mesh;
}

void FRideFall::Open(AActor* Owner)
{
	Close(); if (!Owner) return; Of = Owner; Cards = FallCards(Owner); bNew = true; const TCHAR* const Names[Kinds] = {TEXT("M_RainFall"), TEXT("M_SnowFall"), TEXT("M_Splash")};
	for (int32 K = 0; K < Kinds; K++)
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(Owner); C->SetupAttachment(Owner->GetRootComponent()); C->SetMobility(EComponentMobility::Movable); C->SetUsingAbsoluteLocation(true); C->SetUsingAbsoluteRotation(true); C->SetUsingAbsoluteScale(true); C->SetStaticMesh(Cards); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetCastShadow(false); C->SetTranslucentSortPriority(5); C->bVisibleInRayTracing = false; C->SetVisibility(false);
		const FString Path = FString::Printf(TEXT("/Game/World/Materials/%s.%s"), Names[K], Names[K]); if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet)) { Looks[K] = UMaterialInstanceDynamic::Create(M, Owner); C->SetMaterial(0, Looks[K]); } else UE_LOG(LogTemp, Warning, TEXT("%s is missing: run tools/unreal/unreal_weather.py in the editor"), Names[K]); C->RegisterComponent(); Parts[K] = C;
	}
}
void FRideFall::Close() { for (int32 K = 0; K < Kinds; K++) { if (Parts[K]) Parts[K]->DestroyComponent(); Parts[K] = nullptr; Looks[K] = nullptr; } Cards = nullptr; Of = nullptr; }
void FRideFall::AddReferencedObjects(FReferenceCollector& C) { C.AddReferencedObject(Cards); for (int32 K = 0; K < Kinds; K++) { C.AddReferencedObject(Parts[K]); C.AddReferencedObject(Looks[K]); } }

void FRideFall::Show(float Seconds, const FFrom& From, const Ride::SkyNow& Now, const Ride::RideMap& Map)
{
	if (!Of.IsValid()) return; const double Dt = FMath::Clamp(double(Seconds), 0., .1); const FVector Eye = From.Eye / 100; const Ride::Vec Here = Ride::FromUnreal(From.Eye); Clock = FMath::Fmod(Clock + Dt, 3600.);
	const Ride::RoadSpot Road = Map.Road(Here.X, Here.Z, Here.Y); const bool bUnder = Road.Index >= 0 && Map.Points()[size_t(Road.Index)].Kind == Ride::RoadKind::Tunnel && FMath::Abs(Road.Lat) < double(Map.Points()[size_t(Road.Index)].Half) + 1.5 && Here.Y < Road.Height + 9; Under = bNew ? (bUnder ? 1. : 0.) : FMath::Clamp(Under + (bUnder ? Dt : -Dt) / .15, 0., 1.);
	FVector Moved = Dt > 0 && !bNew ? (Eye - Last) / Dt : FVector::ZeroVector; if (Moved.Size() > 140) Moved = FVector::ZeroVector; Last = Eye; bNew = false; Go += (Moved - Go) * .3; // how fast one goes through it; not when the camera jumps
	const auto Part = [](double X) { return float(X - FMath::FloorToDouble(X)); }; const auto Three = [](const FVector& V) { return FLinearColor(float(V.X), float(V.Y), float(V.Z)); }; const FVector Cabin = (From.Car.TransformPositionNoScale(From.Mid) - From.Eye) / 100, Ahead = From.Car.GetUnitAxis(EAxis::X), Side = From.Car.GetUnitAxis(EAxis::Y);
	for (int32 K = 0; K < Kinds; K++)
	{
		const bool bSnow = K == Snow_; const double Hard = (bSnow ? Now.Snow : Now.Rain) * (1 - Under); const FVector Falls(Now.Wind, Now.Wind * .4, bSnow ? -1.7 : -9.5); if (K < 2) for (int32 A = 0; A < 3; A++) Gone[K][A] = FMath::Fmod(Gone[K][A] + Falls[A] * Dt, FallBox[A] * FallWide);
		UMaterialInstanceDynamic* M = Looks[K]; const bool bShows = M && Hard > .02; if (Parts[K]->IsVisible() != bShows) Parts[K]->SetVisibility(bShows); if (!bShows) continue; Parts[K]->SetWorldLocation(From.Eye);
		const auto Put = [M](const TCHAR* Name, double V) { M->SetScalarParameterValue(FName(Name), float(V)); }; const auto Put3 = [M](const TCHAR* Name, const FLinearColor& V) { M->SetVectorParameterValue(FName(Name), V); }; Put(TEXT("Amount"), Hard); Put(TEXT("Seconds"), Clock); Put(TEXT("Px"), FMath::Tan(FMath::DegreesToRadians(double(From.FieldOfView)) / 2) * 1.1 / FMath::Max(400., double(From.Dots) * .7)); // the picture is worked out smaller than the screen; nothing may be thinner than one of its dots, only fainter
		Put3(TEXT("CarAt"), Three(Cabin)); Put3(TEXT("CarAhead"), Three(Ahead)); Put3(TEXT("CarSide"), Three(Side)); Put3(TEXT("CarHalf"), From.bCar ? Three(From.Half / 100) : FLinearColor(0, 0, 0));
		if (K != Splash_) { Put3(TEXT("Wide"), FLinearColor(Part((Gone[K].X - Eye.X) / FallBox.X / FallWide + .5), Part((Gone[K].Y - Eye.Y) / FallBox.Y / FallWide + .5), Part((Gone[K].Z - Eye.Z) / FallBox.Z / FallWide + .5))); Put3(TEXT("Origin"), FLinearColor(Part((Gone[K].X - Eye.X) / FallBox.X + .5), Part((Gone[K].Y - Eye.Y) / FallBox.Y + .5), Part((Gone[K].Z - Eye.Z) / FallBox.Z + .5))); Put3(TEXT("Streak"), Three((Falls - Go) * (bSnow ? .008 : .02))); continue; }
		Put3(TEXT("Origin"), FLinearColor(Part(.5 - Eye.X / 18), Part(.5 - Eye.Y / 18), 0)); const TCHAR* const Low[3] = {TEXT("Low0"), TEXT("Low1"), TEXT("Low2")}; const TCHAR* const On[3] = {TEXT("On0"), TEXT("On1"), TEXT("On2")};
		for (int32 I = 0; I < 3; I++) { float H[3], P[3]; for (int32 J = 0; J < 3; J++) { const Ride::Surface S = Map.Sample(Here.X + (I - 1) * 9, Here.Z + (J - 1) * 9); H[J] = float(S.Height - Here.Y); P[J] = S.bPaved && FMath::Abs(S.Height - Here.Y) < 14 ? 1.f : 0.f; } Put3(Low[I], FLinearColor(H[0], H[1], H[2])); Put3(On[I], FLinearColor(P[0], P[1], P[2])); }
	}
}
