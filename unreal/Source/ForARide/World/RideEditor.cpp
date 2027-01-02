#include "World/RideEditor.h"

#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Editor.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Engine/StaticMeshSocket.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpression.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "StaticMeshAttributes.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#include "UObject/UnrealType.h"

void URideEditor::Keep(UObject* Asset)
{
	UPackage* Package = Asset->GetOutermost(); Package->MarkPackageDirty(); FSavePackageArgs Args; Args.TopLevelFlags = RF_Public | RF_Standalone;
	UPackage::SavePackage(Package, Asset, *FPackageName::LongPackageNameToFilename(Package->GetName(), FPackageName::GetAssetPackageExtension()), Args);
}

AActor* URideEditor::PutMany(const FString& Label, const TArray<UStaticMesh*>& Meshes, const TArray<int32>& Which, const TArray<FTransform>& Places)
{
	UWorld* World = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr; if (!World || Which.Num() != Places.Num()) return nullptr;
	TArray<AActor*> Old; for (TActorIterator<AActor> A(World); A; ++A) if (A->GetActorLabel() == Label) Old.Add(*A); for (AActor* A : Old) World->EditorDestroyActor(A, true);
	AActor* Out = World->SpawnActor<AActor>(); Out->SetActorLabel(Label); USceneComponent* Root = NewObject<USceneComponent>(Out, TEXT("Root")); Root->SetMobility(EComponentMobility::Static); Out->SetRootComponent(Root); Out->AddInstanceComponent(Root); Root->RegisterComponent();
	if (Places.Num()) { FBox Round(ForceInit); for (const FTransform& P : Places) Round += P.GetLocation(); Root->SetWorldLocation(Round.GetCenter()); } // each copy is kept as its way from here, in small numbers: far from the middle of a big map they would jitter
	for (int32 M = 0; M < Meshes.Num(); M++)
	{
		TArray<FTransform> Mine; for (int32 K = 0; K < Which.Num(); K++) if (Which[K] == M) Mine.Add(Places[K]); if (!Mine.Num() || !Meshes[M]) continue;
		UInstancedStaticMeshComponent* C = NewObject<UInstancedStaticMeshComponent>(Out, *FString::Printf(TEXT("Many_%d_%s"), M, *Meshes[M]->GetName())); C->SetMobility(EComponentMobility::Static); C->SetStaticMesh(Meshes[M]); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->InstancingRandomSeed = 17 + M; C->SetupAttachment(Root); Out->AddInstanceComponent(C); C->RegisterComponent(); C->AddInstances(Mine, false, true);
	}
	Out->MarkPackageDirty(); return Out;
}

UStaticMesh* URideEditor::Save(const FString& Path, const FRideShape& Shape, int32 NaniteBits, bool bKeepArea)
{
	const FString Name = FPackageName::GetLongPackageAssetName(Path); UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *(Path + TEXT(".") + Name), nullptr, LOAD_NoWarn | LOAD_Quiet); const bool bNew = !Mesh;
	if (bNew) { UPackage* Package = CreatePackage(*Path); Package->FullyLoad(); Mesh = NewObject<UStaticMesh>(Package, *Name, RF_Public | RF_Standalone); } else { Mesh->PreEditChange(nullptr); Mesh->GetStaticMaterials().Empty(); Mesh->SetNumSourceModels(0); Mesh->GetSectionInfoMap().Clear(); Mesh->Sockets.Empty(); }
	FMeshDescription D; FStaticMeshAttributes A(D); A.Register(); auto At = A.GetVertexPositions(); auto Normals = A.GetVertexInstanceNormals(); auto Uvs = A.GetVertexInstanceUVs(); Uvs.SetNumChannels(Shape.Uvs.Num()); auto Slots = A.GetPolygonGroupMaterialSlotNames(); const int32 Count = Shape.At.Num();
	D.ReserveNewVertices(Count); D.ReserveNewVertexInstances(Count); TArray<FVertexInstanceID> Corner; Corner.Reserve(Count);
	for (int32 K = 0; K < Count; K++) { const FVertexID V = D.CreateVertex(); At[V] = Shape.At[K]; const FVertexInstanceID I = D.CreateVertexInstance(V); Corner.Add(I); Normals[I] = Shape.Normal[K]; for (int32 U = 0; U < Shape.Uvs.Num(); U++) Uvs.Set(I, U, Shape.Uvs[U][K]); }
	for (const FRideShape::FPart& P : Shape.Parts)
	{
		const FPolygonGroupID Group = D.CreatePolygonGroup(); Slots[Group] = P.Slot; Mesh->GetStaticMaterials().Add(FStaticMaterial(P.Material, P.Slot, P.Slot));
		for (int32 K = 0; K + 2 < P.Corners.Num(); K += 3) { const FVertexInstanceID Three[] = {Corner[P.Corners[K]], Corner[P.Corners[K + 1]], Corner[P.Corners[K + 2]]}; D.CreateTriangle(Group, Three); }
	}
	FStaticMeshSourceModel& Source = Mesh->AddSourceModel(); Source.BuildSettings.bRecomputeNormals = false; Source.BuildSettings.bRecomputeTangents = true; Source.BuildSettings.bUseFullPrecisionUVs = true; Source.BuildSettings.bGenerateLightmapUVs = false; Source.BuildSettings.bRemoveDegenerates = false;
	*Mesh->CreateMeshDescription(0) = MoveTemp(D); Mesh->CommitMeshDescription(0); FMeshNaniteSettings Nanite = Mesh->GetNaniteSettings(); Nanite.bEnabled = NaniteBits >= 0; if (NaniteBits >= 0) Nanite.PositionPrecision = NaniteBits;
	static const IConsoleVariable* Voxels = IConsoleManager::Get().FindConsoleVariable(TEXT("r.Nanite.AllowVoxels")); // far away, thin things become tiny voxels; kept by area alone, a thousand needles turn into a few hundred chips
	if (bKeepArea) // the setting has had two names
	{
		if (const FEnumProperty* Kept = FindFProperty<FEnumProperty>(FMeshNaniteSettings::StaticStruct(), TEXT("ShapePreservation"))) { const int64 Value = Kept->GetEnum()->GetValueByNameString(Voxels && Voxels->GetInt() ? TEXT("Voxelize") : TEXT("PreserveArea")); if (Value != INDEX_NONE) Kept->GetUnderlyingProperty()->SetIntPropertyValue(Kept->ContainerPtrToValuePtr<void>(&Nanite), Value); }
		else if (const FBoolProperty* Area = FindFProperty<FBoolProperty>(FMeshNaniteSettings::StaticStruct(), TEXT("bPreserveArea"))) Area->SetPropertyValue_InContainer(&Nanite, true);
	}
	Mesh->SetNaniteSettings(Nanite); Mesh->Build(true); if (bNew) FAssetRegistryModule::AssetCreated(Mesh); else Mesh->PostEditChange(); Keep(Mesh); return Mesh;
}

UStaticMesh* URideEditor::ImportParts(const FString& File, const FString& Path, bool bPlant, bool bBuilt)
{
	TArray64<uint8> Raw; if (!FFileHelper::LoadFileToArray(Raw, *File) || Raw.Num() < 12 || FMemory::Memcmp(Raw.GetData(), "RMSH", 4)) { UE_LOG(LogTemp, Error, TEXT("%s is not a car part"), *File); return nullptr; }
	int64 At = 4; const auto Take = [&](void* To, int64 Much) { FMemory::Memcpy(To, Raw.GetData() + At, Much); At += Much; }; int32 Points, Sections; Take(&Points, 4); Take(&Sections, 4); FRideShape S; S.Uvs.SetNum(1); TArray<int32> Counts;
	for (int32 K = 0; K < Sections; K++) { ANSICHAR Name[65] = {}; Take(Name, 64); int32 N; Take(&N, 4); S.Parts.Add({FName(ANSI_TO_TCHAR(Name))}); Counts.Add(N); }
	S.At.Reserve(Points); S.Normal.Reserve(Points); S.Uvs[0].Reserve(Points); for (int32 K = 0; K < Points; K++) { float V[8]; Take(V, 32); S.At.Add(FVector3f(V[0], V[1], V[2]) * 100.f); S.Normal.Add(FVector3f(V[3], V[4], V[5])); S.Uvs[0].Add(FVector2f(V[6], V[7])); }
	for (int32 K = 0; K < Sections; K++) { S.Parts[K].Corners.SetNumUninitialized(Counts[K]); Take(S.Parts[K].Corners.GetData(), int64(Counts[K]) * 4); }
	if (Raw.Num() - At >= int64(Points) * 8) { S.Uvs.AddDefaulted(); S.Uvs[1].SetNumUninitialized(Points); Take(S.Uvs[1].GetData(), int64(Points) * 8); } // which part of the cabin it is (cabin_zones.py)
	Raw.Empty(); return Save(Path, S, bPlant || bBuilt ? 4 : -1, bPlant); // cars are few and always close: without Nanite, which cannot draw their glass
}

void URideEditor::Varnish(UMaterial* Material, UMaterialExpression* From, const FString& Coat, const FString& Rough)
{
	const auto Join = [From](FExpressionInput& Into, const FString& Name) { TArray<FExpressionOutput>& Outs = From->GetOutputs(); for (int32 K = 0; K < Outs.Num(); K++) if (Outs[K].OutputName.ToString() == Name) { Into.Connect(K, From); return; } UE_LOG(LogTemp, Error, TEXT("no output %s"), *Name); };
	Join(Material->GetEditorOnlyData()->ClearCoat, Coat); Join(Material->GetEditorOnlyData()->ClearCoatRoughness, Rough);
}
#endif
