#include "Game/RideEffects.h"
#include "Cabin/CabinState.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/RectLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Game/RideUnits.h"
#include "Game/RideSlot.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "StaticMeshAttributes.h"

// A mesh of a few corners, made on the spot. Its corners go round clockwise as Unreal has them, seen from where the normals point.
struct FRideCorner { FVector3f At, Normal, Along; FVector2f Uv; float Part = 0, Side = 1; };
static UStaticMesh* Shape(UObject* Owner, const TArray<FRideCorner>& Corners, const TArray<int32>& Threes)
{
	FMeshDescription D; FStaticMeshAttributes A(D); A.Register(); auto At = A.GetVertexPositions(); auto Normals = A.GetVertexInstanceNormals(); auto Tangents = A.GetVertexInstanceTangents(); auto Signs = A.GetVertexInstanceBinormalSigns(); auto Uvs = A.GetVertexInstanceUVs(); Uvs.SetNumChannels(2); auto Slots = A.GetPolygonGroupMaterialSlotNames(); UStaticMesh* Mesh = NewObject<UStaticMesh>(Owner);
	const FName Slot(TEXT("All")); const FPolygonGroupID Group = D.CreatePolygonGroup(); Slots[Group] = Slot; Mesh->GetStaticMaterials().Add(Ride::SlotOf(nullptr, Slot)); TArray<FVertexInstanceID> Made;
	for (const FRideCorner& C : Corners) { const FVertexID Id = D.CreateVertex(); At[Id] = C.At; const FVertexInstanceID I = D.CreateVertexInstance(Id); Made.Add(I); Normals[I] = C.Normal; Tangents[I] = C.Along; Signs[I] = C.Side; Uvs.Set(I, 0, C.Uv); Uvs.Set(I, 1, FVector2f(C.Part, 0)); }
	for (int32 I = 0; I + 2 < Threes.Num(); I += 3) { const FVertexInstanceID Three[] = {Made[Threes[I]], Made[Threes[I + 1]], Made[Threes[I + 2]]}; D.CreateTriangle(Group, Three); }
	UStaticMesh::FBuildMeshDescriptionsParams How; How.bBuildSimpleCollision = false; How.bFastBuild = true; How.bUseHashAsGuid = false; How.bMarkPackageDirty = false; How.bCommitMeshDescription = false; TArray<const FMeshDescription*> All; All.Add(&D); Mesh->NeverStream = true; Mesh->BuildFromMeshDescriptions(All, How); return Mesh;
}
// A square of a metre that looks along Z. Its picture lies upright for somebody who looks at it (bFloor false), or runs from +Y to -Y (bFloor), as the pieces of a skid mark do.
static UStaticMesh* Square(UObject* Owner, bool bFloor)
{
	TArray<FRideCorner> C; for (const auto& [X, Y] : {std::array<float, 2>{-50, -50}, std::array<float, 2>{-50, 50}, std::array<float, 2>{50, -50}, std::array<float, 2>{50, 50}}) { FRideCorner& K = C.AddDefaulted_GetRef(); K.At = FVector3f(X, Y, 0); K.Normal = FVector3f(0, 0, 1); K.Along = FVector3f(1, 0, 0); K.Uv = FVector2f(X / 100 + .5f, bFloor ? .5f - Y / 100 : .5f + Y / 100); K.Side = bFloor ? -1.f : 1.f; } return Shape(Owner, C, {0, 1, 2, 2, 1, 3});
}
static UStaticMesh* ConeOf(UObject* Owner)
{
	const Ride::ConeMesh M = Ride::MakeCone(); TArray<FRideCorner> C; TArray<int32> T; for (const Ride::ConePoint& P : M.Points) { FRideCorner& K = C.AddDefaulted_GetRef(); K.At = FVector3f(Ride::ToUnreal(P.At)); K.Normal = FVector3f(Ride::WayToUnreal(P.Normal)); K.Along = FMath::Abs(P.Normal.Y) > .9 ? FVector3f(1, 0, 0) : FVector3f(FVector(-P.Normal.Z, P.Normal.X, 0).GetSafeNormal()); K.Uv = FVector2f(float(P.U), float(P.V)); K.Part = float(P.Part); } for (const int I : M.Corners) T.Add(I); return Shape(Owner, C, T);
}

UInstancedStaticMeshComponent* FRideEffects::Many(UStaticMesh* Mesh, const TCHAR* Material, int32 Numbers, int32 Order)
{
	AActor* O = Of.Get(); UInstancedStaticMeshComponent* C = NewObject<UInstancedStaticMeshComponent>(O); C->SetupAttachment(O->GetRootComponent()); C->SetMobility(EComponentMobility::Movable); C->SetUsingAbsoluteLocation(true); C->SetUsingAbsoluteRotation(true); C->SetUsingAbsoluteScale(true); C->SetStaticMesh(Mesh); C->SetNumCustomDataFloats(Numbers); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetCastShadow(false); C->SetTranslucentSortPriority(Order); C->bVisibleInRayTracing = false;
	const FString Path = FString::Printf(TEXT("/Game/World/Materials/%s.%s"), Material, Material); if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet)) C->SetMaterial(0, M); else { C->SetVisibility(false); UE_LOG(LogTemp, Warning, TEXT("%s is missing: run tools/unreal/unreal_effects.py in the editor"), Material); } C->RegisterComponent(); return C;
}
void FRideEffects::Open(AActor* Owner)
{
	Close(); if (!Owner) return; Of = Owner; Quad = Square(Owner, false); Flat = Square(Owner, true); Puffs = Many(Quad, TEXT("M_TyreSmoke"), 6, 1); Haze = Many(Quad, TEXT("M_PipeHaze"), 3, 2); Fires = Many(Quad, TEXT("M_PipeFire"), 4, 3); Lamps = Many(Quad, TEXT("M_HazardLamp"), 1, 4);
	for (int32 I = 0; I < Ride::Skids::Chunks; I++) { UInstancedStaticMeshComponent* C = Many(Flat, TEXT("M_TyreMark"), 22, 0); Rubber.Add(C); UMaterialInterface* M = C->GetMaterial(0); UMaterialInstanceDynamic* L = M ? UMaterialInstanceDynamic::Create(M, Owner) : nullptr; if (L) C->SetMaterial(0, L); RubberLook.Add(L); RubberShown.Add(1); }
	const auto Lamp = [Owner](auto* L, float Reach) { L->SetupAttachment(Owner->GetRootComponent()); L->SetMobility(EComponentMobility::Movable); L->SetUsingAbsoluteLocation(true); L->SetUsingAbsoluteRotation(true); L->SetIntensity(0); L->SetAttenuationRadius(Reach); L->SetCastShadows(false); L->SetVisibility(false); L->RegisterComponent(); }; // none of them throws shadows: they are small, short or under a car
	for (int32 I = 0; I < Lights; I++) { UPointLightComponent* L = NewObject<UPointLightComponent>(Owner); L->SetIntensityUnits(ELightUnits::Candelas); L->SetSourceRadius(9); L->SetVolumetricScatteringIntensity(0); Lamp(L, 90); Flashes.Add(L); USpotLightComponent* T = NewObject<USpotLightComponent>(Owner); T->SetIntensityUnits(ELightUnits::Candelas); T->SetSourceRadius(9); T->SetInnerConeAngle(55); T->SetOuterConeAngle(80); T->SetVolumetricScatteringIntensity(1.5f); Lamp(T, 750); Throws.Add(T); } // light without shadows goes through sheet metal: in one piece, shining all round, every flame lit up the whole cabin
	for (int32 I = 0; I < Tubed * 4; I++) { URectLightComponent* L = NewObject<URectLightComponent>(Owner); L->SetIntensityUnits(ELightUnits::Lumens); L->SetSourceHeight(3); L->SetVolumetricScatteringIntensity(0); Lamp(L, 300); Strips.Add(L); }
}
void FRideEffects::Close()
{
	const auto Gone = [](auto& C) { if (C) C->DestroyComponent(); C = nullptr; }; Gone(Puffs); Gone(Fires); Gone(Haze); Gone(Lamps); Gone(Stand); for (auto& C : Rubber) Gone(C); for (auto& L : Flashes) Gone(L); for (auto& L : Throws) Gone(L); for (auto& L : Strips) Gone(L); Rubber.Reset(); RubberLook.Reset(); RubberShown.Reset(); Flashes.Reset(); Throws.Reset(); Strips.Reset(); Quad = Flat = ConeShape = nullptr; Clear(); Cones.All.clear(); Of = nullptr;
}
void FRideEffects::Clear() { Tracks.Reset(); Skids.Clear(); Air.Clear(); Burning.clear(); Cards.clear(); if (Of.IsValid()) Marks(); }
void FRideEffects::AddReferencedObjects(FReferenceCollector& C) { C.AddReferencedObject(Quad); C.AddReferencedObject(Flat); C.AddReferencedObject(ConeShape); C.AddReferencedObject(Puffs); C.AddReferencedObject(Fires); C.AddReferencedObject(Haze); C.AddReferencedObject(Lamps); C.AddReferencedObject(Stand); C.AddReferencedObjects(Rubber); C.AddReferencedObjects(RubberLook); C.AddReferencedObjects(Flashes); C.AddReferencedObjects(Throws); C.AddReferencedObjects(Strips); }
void FRideEffects::Yard(const FVector& Middle)
{
	if (!Of.IsValid()) return; Cones.Open(Ride::FromUnreal(Middle)); if (!ConeShape) ConeShape = ConeOf(Of.Get()); if (!Stand) { Stand = Many(ConeShape, TEXT("M_YardCone"), 0, 0); Stand->SetCastShadow(true); Stand->bVisibleInRayTracing = true; }
	Stand->ClearInstances(); TArray<FTransform> At; for (const Ride::YardCones::One& C : Cones.All) At.Emplace(Ride::TurnToUnreal(C.Turn), Ride::ToUnreal(C.At)); Stand->AddInstances(At, false, true);
}

// The list as it is now. The ones that are not needed shrink to nothing instead of going, for the list would otherwise be made anew in every picture.
void FRideEffects::Fill(UInstancedStaticMeshComponent* C, const TArray<FTransform>& At, const TArray<float>& Data, int32 Numbers)
{
	if (!C) return; const int32 Used = At.Num(), Have = C->GetInstanceCount(); if (!Used) { if (Have) C->ClearInstances(); return; } static const FTransform None(FQuat::Identity, FVector::ZeroVector, FVector(.0001)); const int32 Want = FMath::Max(Have, (Used + 63) / 64 * 64); TArray<FTransform> All = At; while (All.Num() < Want) All.Add(None);
	if (Have < Want) { C->ClearInstances(); C->AddInstances(All, false, false); } else C->BatchUpdateInstancesTransforms(0, All, false, false, true); for (int32 I = 0; I < Used; I++) C->SetCustomData(I, MakeArrayView(Data.GetData() + I * Numbers, Numbers), false); C->MarkRenderStateDirty();
}

// Skid marks lie in chunks of 256 pieces, each with a place of its own close by, since far from the middle of the world small numbers get coarse. Only a chunk that has changed is sent on.
void FRideEffects::Marks()
{
	for (int32 N = 0; N < Rubber.Num(); N++)
	{
		const std::vector<Ride::SkidPiece>& All = Skids.Of(N); if (Skids.Changed(N))
		{
			TArray<FTransform> At; TArray<float> Data; if (!All.empty()) { const FVector Base = Ride::ToUnreal(All[0].A.Middle()); Rubber[N]->SetWorldLocation(Base); At.Reserve(int32(All.size())); Data.Reserve(int32(All.size()) * 22);
				for (const Ride::SkidPiece& P : All)
				{
					const FVector C[4] = {Ride::ToUnreal(P.A.L) - Base, Ride::ToUnreal(P.A.R) - Base, Ride::ToUnreal(P.B.L) - Base, Ride::ToUnreal(P.B.R) - Base}, Mid = (C[0] + C[1] + C[2] + C[3]) / 4, Across = (C[1] - C[0] + C[3] - C[2]) / 2, Run = (C[2] + C[3] - C[0] - C[1]) / 2; FVector Up = FVector::CrossProduct(Run, Across).GetSafeNormal(); if (Up.Z < 0) Up = -Up; const FVector Right = (Across - Up * FVector::DotProduct(Across, Up)).GetSafeNormal();
					const FTransform T(FRotationMatrix::MakeFromZX(Up, Right).ToQuat(), Mid, FVector(FMath::Max(.01, Across.Size() / 100), FMath::Max(.01, Run.Size() / 100), 1)); At.Add(T); for (int32 K = 0; K < 4; K++) { const FVector Off = C[K] - T.TransformPosition(FVector(K & 1 ? 50 : -50, K & 2 ? -50 : 50, 0)); Data.Add(float(Off.X)); Data.Add(float(Off.Y)); Data.Add(float(Off.Z)); } // from a straight piece to the true one
					for (const double V : {P.A.Along, P.B.Along, P.A.Half, P.B.Half, P.A.Dark, P.B.Dark, P.A.Aside, P.B.Aside, P.A.Lean, P.B.Lean}) Data.Add(float(V));
				} } Fill(Rubber[N], At, Data, 22);
		}
		const float Shown = float(Skids.Shows(N)); if (RubberLook[N] && FMath::Abs(Shown - RubberShown[N]) > .004f) { RubberShown[N] = Shown; RubberLook[N]->SetScalarParameterValue(TEXT("Shown"), Shown); }
	}
}

// Real light from four strips under the car: it falls on road, wheels, kerbs and the car beside it, and a wet road shows the strips themselves.
void FRideEffects::Tubes(const FVector& Eye, double Dark, TConstArrayView<FRideEffectCar> Cars)
{
	TArray<TPair<double, int32>> Near; for (int32 I = 0; I < Cars.Num(); I++) if (Cars[I].bGlow) { const double Far = FVector::Dist(Cars[I].Body.GetLocation(), Eye) / 100; if (Far < 200) Near.Add({Far, I}); } Near.Sort([](const TPair<double, int32>& A, const TPair<double, int32>& B) { return A.Key < B.Key; });
	for (int32 N = 0; N < Tubed; N++)
	{
		const bool bOn = N < Near.Num(); if (!bOn) { for (int32 K = 0; K < 4; K++) if (URectLightComponent* L = Strips[N * 4 + K]) L->SetVisibility(false); continue; }
		const FRideEffectCar& C = Cars[Near[N].Value]; const double Width = C.Car ? C.Car->S.Width : C.Width, Length = C.Car ? C.Car->S.Length : C.Length, Power = Ride::GlowPower(Near[N].Key, Dark); const auto Tube = Ride::GlowStrips(Width, Length); const FQuat Turn = C.Body.GetRotation(); double All = 0; for (const Ride::GlowStrip& T : Tube) All += T.Long;
		for (int32 K = 0; K < 4; K++)
		{
			URectLightComponent* L = Strips[N * 4 + K]; const Ride::GlowStrip& T = Tube[size_t(K)]; const FVector Out(-T.Out.Z, T.Out.X, 0), Down = Out * .44 - FVector::UpVector * .9, Along(-Out.Y, Out.X, 0); // down and a little outwards: nothing above the sill is in front of it
			L->SetVisibility(true); L->SetWorldLocationAndRotation(C.Body.GetLocation() + Turn.RotateVector(FVector(-T.At.Z, T.At.X, T.At.Y) * 100), Turn * FRotationMatrix::MakeFromXY(Down.GetSafeNormal(), Along).ToQuat()); L->SetSourceWidth(float(T.Long * 100)); L->SetLightColor(C.Glow); L->SetIntensity(float(950 * Power * T.Long / All));
		}
	}
}
void FRideEffects::Light(TArray<FFlare>& Flares, const FVector& Eye)
{
	for (FFlare& F : Flares) F.Far = FVector::Dist(F.At, Eye) / 100; Flares.Sort([](const FFlare& A, const FFlare& B) { return A.Power / (4 + A.Far) > B.Power / (4 + B.Far); }); // the ones that light up most of what is seen
	for (int32 I = 0; I < Flashes.Num(); I++) { const bool bOn = I < Flares.Num() && Flares[I].Power > .5 && Flares[I].Far < 160; Flashes[I]->SetVisibility(bOn); Throws[I]->SetVisibility(bOn); if (!bOn) continue; Throws[I]->SetWorldLocationAndRotation(Flares[I].At, Flares[I].Out.Rotation()); Throws[I]->SetLightColor(Flares[I].Colour); Throws[I]->SetIntensity(float(Flares[I].Power)); Flashes[I]->SetWorldLocation(Flares[I].At); Flashes[I]->SetLightColor(Flares[I].Colour); Flashes[I]->SetIntensity(float(Flares[I].Power)); }
}

void FRideEffects::Show(float Seconds, const FVector& Eye, const FVector& Ahead, float FieldOfView, double Wet, double Dark, const FVector& Wind, TConstArrayView<FRideEffectCar> Cars, const Ride::Ground& World)
{
	if (!Of.IsValid() || !Puffs) return; const double Dt = FMath::Clamp(double(Seconds), 0., .1); Clock += Dt; Now++; const Ride::Vec At = Ride::FromUnreal(Eye); const auto IsPaved = [&World](double X, double Z) { return World.Sample(X, Z).bPaved; }; std::vector<Ride::SmokeWake> Wakes; TArray<FFlare> Flares; TArray<FTransform> LampAt; TArray<float> LampData; Burning.clear();
	const auto Facing = [&Eye](const FVector& P, double Size, double Roll) { const FVector To = (Eye - P).GetSafeNormal(); const FVector Right = FVector::CrossProduct(To, FVector::UpVector).GetSafeNormal(); return FTransform(FQuat(To, Roll) * FRotationMatrix::MakeFromZX(To, Right).ToQuat(), P - Eye, FVector(Size)); }; // a card that looks at the eye; its place is counted from there
	for (const FRideEffectCar& C : Cars)
	{
		Ride::CarFrame F; const FQuat Q = C.Body.GetRotation(); const auto Way = [](const FVector& V) { return Ride::Vec{V.X, V.Z, V.Y}; }; F.At = Ride::FromUnreal(C.Body.GetLocation()); F.Turn = Ride::CarFrame::Turned(Way(Q.GetRightVector()), Way(Q.GetUpVector()), Way(-Q.GetForwardVector())); const double Far = (F.At - At).Length(); if (Far > 350) { Tracks.Remove(C.Id); continue; }
		TUniquePtr<FTrack>& Kept = Tracks.FindOrAdd(C.Id); if (!Kept) Kept = MakeUnique<FTrack>(); FTrack& T = *Kept; T.Seen = Now; const Ride::Vec Vel = C.Car ? C.Car->Vel : Ride::FromUnreal(C.Velocity); const std::string Id = C.Car ? C.Car->S.Id : std::string(TCHAR_TO_UTF8(*C.Kind.ToString())); const Ride::CarSpots* Spots = C.Car ? Ride::SpotsOf(C.Car->S) : Ride::FindSpots(Id);
		if (Far < 60 && Wakes.size() < 10) Wakes.push_back({F, Vel, C.Car ? C.Car->S.Width : C.Width, C.Car ? C.Car->S.Length : C.Length, C.Car ? C.Car->S.Height : C.Height});
		if (C.Car)
		{
			for (int32 I = 0; I < 4; I++) { const Ride::TyreSpot S = Ride::TyreSpot::From(*C.Car, I, C.Stands[I / 2]); if (Dt > 0) { Skids.Lay(T.Marks[I], S, Wet, IsPaved); Air.Tyre(T.Hot[I], S, Dt, Wet, Smoke); } }
			const FString Now_ = FString(UTF8_TO_TCHAR(Id.c_str())) + (C.Car->S.bTurbos ? TEXT("+") : TEXT("")); if (!T.Ear || T.Spec != Now_) { T.Spec = Now_; T.Ear = MakeUnique<Ride::PipeEar>(C.Car->S); T.Fire = MakeUnique<Ride::PipeFire>(uint32(C.Id) + 1); }
			const Ride::CarPhysics& P = *C.Car; Ride::EngineState E; E.Rpm = P.EngineRpm; E.Throttle = P.Throttle; E.Pedal = P.Pedal; E.Blip = P.Blip; E.ShiftLeft = P.ShiftLeft; E.Speed = P.Vel.Length(); if (C.Rolls > 0) { E.Rpm = C.Rolls; E.Throttle = C.bPulls ? 1 : 0; } T.Ear->Sound.Taste = C.Taste; Bangs.clear(); T.Ear->Hear(Dt, E, Bangs); // the same numbers as the engine's sound gets, so that it flares when it bangs
			if (Spots && P.EngineRpm > 300) { T.Fire->Hear(*Spots, P.S.bTurbos, P.Pedal, P.EngineRpm, Bangs, F, Vel, C.bBangs && Far < 250); if (T.Fire->Burns() && !bCalm) { Ride::FireLight L; T.Fire->Step(Dt, *Spots, F, Vel, Burning, L); if (L.Power > 0) { FFlare& X = Flares.AddDefaulted_GetRef(); X.At = Ride::ToUnreal(L.At); X.Colour = FLinearColor(float(L.R), float(L.G), float(L.B)); X.Out = -C.Body.GetRotation().GetForwardVector(); X.Power = L.Power * 900; } } }
		}
		else Air.Spray(T.Owed, F.Of({0, .1, C.Length * .46}), Vel, Dt, Wet, C.bHeavy);
		if (const double On = C.bHazard && Spots ? Ride::HazardFlash(Relay < 0 ? Clock : Relay) : 0; On > .01) for (const Ride::HazardLamp& L : Ride::HazardLamps(*Spots, F, At))
		{
			const FVector P = Ride::ToUnreal(L.At); FFlare& X = Flares.AddDefaulted_GetRef(); X.Out = Ride::WayToUnreal(L.Out); X.At = P + X.Out * 14; X.Colour = FLinearColor(1, .30f, .02f); X.Power = 38 * On; if (L.See <= 0) continue; LampAt.Add(Facing(P + (Eye - P).GetSafeNormal() * 9, .42, 0)); LampData.Add(float(On * L.See)); // a little towards the eye, out of the glass it sits behind
		}
	}
	for (auto I = Tracks.CreateIterator(); I; ++I) if (I.Value()->Seen != Now) I.RemoveCurrent();
	Skids.Step(Dt); Marks(); Air.Step(Dt, Ride::FromUnreal(Wind), Wakes); Ride::SmokeEye Look; Look.At = At; Look.Ahead = Ride::FromUnreal(Ahead * 100); Look.Tan = FMath::Tan(FMath::DegreesToRadians(double(FieldOfView)) / 2); Air.Cards(Look, Cards);
	TArray<FTransform> Where; TArray<float> Data; Where.Reserve(int32(Cards.size())); for (const Ride::SmokeCard& C : Cards) { Where.Add(Facing(Ride::ToUnreal(C.At), C.Size, C.Roll)); for (const double V : {C.Thick, C.Picture, C.Broken, (C.bWisp ? 1. : 0.) + (C.bMirror ? 2. : 0.), C.Seed, double(uint8(C.Kind))}) Data.Add(float(V)); } Puffs->SetWorldLocation(Eye); Fill(Puffs, Where, Data, 6); // far ones first, and drawn in that order
	TArray<FTransform> Hot; TArray<float> HotData; Where.Reset(); Data.Reset(); for (const Ride::FireCard& C : Burning)
	{
		const bool bHaze = C.Kind == Ride::FireKind::Haze; FTransform T; const FVector P = Ride::ToUnreal(C.At); if (C.Go.Length() > 1e-6) { const FVector Go = Ride::ToUnreal(C.Go), Mid = P + Go / 2, Y = -Go.GetSafeNormal(), To = (Eye - Mid).GetSafeNormal(); FVector X = FVector::CrossProduct(Y, To).GetSafeNormal(); if (X.IsNearlyZero()) X = FVector::RightVector; const FVector Z = FVector::CrossProduct(X, Y); T = FTransform(FMatrix(X, Y, Z, FVector::ZeroVector).ToQuat(), Mid - Eye, FVector(C.Wide * 2, Go.Size() / 100, 1)); } else T = Facing(P, C.Wide * 2, C.Seed * 6.28);
		(bHaze ? Hot : Where).Add(T); TArray<float>& D = bHaze ? HotData : Data; D.Add(float(C.Age)); D.Add(float(C.Loud)); D.Add(float(C.Seed)); if (!bHaze) D.Add(float(uint8(C.Kind)));
	}
	Fires->SetWorldLocation(Eye); Fill(Fires, Where, Data, 4); Haze->SetWorldLocation(Eye); Fill(Haze, Hot, HotData, 3); Lamps->SetWorldLocation(Eye); Fill(Lamps, LampAt, LampData, 1); Light(Flares, Eye); Tubes(Eye, Dark, Cars);
	if (Stand && !Cones.All.empty()) { std::vector<const Ride::CarPhysics*> Near; for (const FRideEffectCar& C : Cars) if (C.Car) Near.push_back(C.Car); Hit = Cones.Step(Dt, Near, [&World](double X, double Z) { return World.Sample(X, Z).Height; }); bool bMoves = false; for (const Ride::YardCones::One& C : Cones.All) bMoves = bMoves || C.bLoose; if (bMoves || Hit > 0) { TArray<FTransform> To; for (const Ride::YardCones::One& C : Cones.All) To.Emplace(Ride::TurnToUnreal(C.Turn), Ride::ToUnreal(C.At)); Stand->BatchUpdateInstancesTransforms(0, To, true, true, false); } } else Hit = 0;
}
