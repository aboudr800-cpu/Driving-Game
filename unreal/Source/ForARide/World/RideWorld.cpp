#include "World/RideWorld.h"

#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Components/StaticMeshComponent.h"
#include "EngineUtils.h"
#include "Game/RideMapSubsystem.h"
#include "Game/RideUnits.h"
#include "Async/ParallelFor.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "Misc/ScopedSlowTask.h"
#include "StaticMeshAttributes.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#include "World/RidePlants.h"

static const TCHAR* const SkinNames[] = {TEXT("Asphalt"), TEXT("White"), TEXT("Yellow"), TEXT("Land"), TEXT("Paving"), TEXT("Concrete"), TEXT("Steel"), TEXT("Stone"), TEXT("Lining")};
static_assert(UE_ARRAY_COUNT(SkinNames) == size_t(Ride::Skin::Count));

static UMaterialInterface* SkinMaterial(size_t Skin, const FString& Map)
{
	for (const FString& Name : {FString::Printf(TEXT("MI_%s_%s"), SkinNames[Skin], *Map), FString::Printf(TEXT("M_%s"), SkinNames[Skin])}) if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/World/Materials/%s.%s"), *Name, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet)) return M; // the map's own, or the one for all
	return nullptr;
}

// One or more squares as one Nanite mesh, its middle at the corner of the first.
static UStaticMesh* MakeMesh(const FString& Path, const TArray<Ride::CellMesh>& Cells, const Ride::Vec& Origin, const Ride::RidePlants& Plants, const FString& Map)
{
	FMeshDescription D; FStaticMeshAttributes A(D); A.Register(); auto At = A.GetVertexPositions(); auto Normals = A.GetVertexInstanceNormals(); auto Uvs = A.GetVertexInstanceUVs(); Uvs.SetNumChannels(2); auto Slots = A.GetPolygonGroupMaterialSlotNames();
	UPackage* Package = CreatePackage(*Path); Package->FullyLoad(); UStaticMesh* Mesh = NewObject<UStaticMesh>(Package, *FPackageName::GetLongPackageAssetName(Path), RF_Public | RF_Standalone);
	for (size_t S = 0; S < size_t(Ride::Skin::Count); S++)
	{
		FPolygonGroupID Group; bool bGroup = false; double Start = 1e18; for (const Ride::CellMesh& C : Cells) for (const Ride::MeshPoint& P : C.Parts[S].Points) Start = FMath::Min(Start, double(P.V)); Start = FMath::FloorToDouble(Start / 64) * 64; // keeps the numbers small; patterns must repeat in 64 m
		const bool bGround = S == size_t(Ride::Skin::Land) || S == size_t(Ride::Skin::Paving);
		for (const Ride::CellMesh& C : Cells)
		{
			const Ride::MeshPart& Part = C.Parts[S]; if (Part.Corners.empty()) continue;
			if (!bGroup) { bGroup = true; Group = D.CreatePolygonGroup(); const FName Slot(SkinNames[S]); Slots[Group] = Slot; Mesh->GetStaticMaterials().Add(FStaticMaterial(SkinMaterial(S, Map), Slot, Slot)); }
			TArray<FVertexInstanceID> Corner; Corner.Reserve(int32(Part.Points.size()));
			for (const Ride::MeshPoint& P : Part.Points)
			{
				const FVertexID V = D.CreateVertex(); At[V] = FVector3f(Ride::ToUnreal(Ride::Vec{P.X, P.Y, P.Z} - Origin)); const FVertexInstanceID I = D.CreateVertexInstance(V); Corner.Add(I); Normals[I] = FVector3f(Ride::WayToUnreal({P.Nx, P.Ny, P.Nz}));
				Uvs.Set(I, 0, FVector2f(float(bGround ? P.U - Origin.X : P.U), float(bGround ? P.V - Origin.Z : P.V - Start))); Uvs.Set(I, 1, FVector2f(P.Edge, S == size_t(Ride::Skin::Land) ? float(Plants.Woods(P.X, P.Z)) : 0.f));
			}
			for (size_t K = 0; K < Part.Corners.size(); K += 3) D.CreateTriangle(Group, {Corner[int32(Part.Corners[K])], Corner[int32(Part.Corners[K + 1])], Corner[int32(Part.Corners[K + 2])]});
		}
	}
	FStaticMeshSourceModel& Source = Mesh->AddSourceModel(); Source.BuildSettings.bRecomputeNormals = false; Source.BuildSettings.bRecomputeTangents = true; Source.BuildSettings.bUseFullPrecisionUVs = true; Source.BuildSettings.bGenerateLightmapUVs = false; Source.BuildSettings.bRemoveDegenerates = false;
	*Mesh->CreateMeshDescription(0) = MoveTemp(D); Mesh->CommitMeshDescription(0);
	FMeshNaniteSettings Nanite = Mesh->GetNaniteSettings(); Nanite.bEnabled = true; Nanite.PositionPrecision = 2; Mesh->SetNaniteSettings(Nanite); // a quarter of a centimetre, the same in every square, so that borders stay closed
	Mesh->Build(true); Mesh->MarkPackageDirty(); FAssetRegistryModule::AssetCreated(Mesh);
	FSavePackageArgs Args; Args.TopLevelFlags = RF_Public | RF_Standalone; UPackage::SavePackage(Package, Mesh, *FPackageName::LongPackageNameToFilename(Path, FPackageName::GetAssetPackageExtension()), Args); return Mesh;
}

void ARideWorld::Bake()
{
	UWorld* World = GetWorld(); URideMapSubsystem* Maps = World ? World->GetSubsystem<URideMapSubsystem>() : nullptr; const Ride::RideMap* Map = Maps ? Maps->Open(MapName) : nullptr; if (!Map) return;
	const FName Mine(TEXT("RideLand")); TArray<AActor*> Old; for (TActorIterator<AStaticMeshActor> I(World); I; ++I) if (I->Tags.Contains(Mine)) Old.Add(*I); for (AActor* A : Old) World->DestroyActor(A);
	const Ride::RideMesh Shapes(*Map); const Ride::RidePlants Plants(*Map, Shapes, MapName == TEXT("forest") ? Ride::Country::Forest : MapName == TEXT("canyon") ? Ride::Country::Canyon : Ride::Country::Highway); int From, To; Shapes.Range(From, To); const Ride::RoadPoint& Mid = Map->Points()[size_t(FMath::Clamp(AroundPoint, 0, int32(Map->Points().size()) - 1))]; constexpr int Few = 4;
	FScopedSlowTask Task(float((To - From) / Few), FText::FromString(TEXT("Making the road and the land"))); Task.MakeDialog(true);
	for (int J = From; J < To && !Task.ShouldCancel(); J += Few)
	{
		Task.EnterProgressFrame(); for (int I = From; I < To; I += Few)
		{
			// Sixteen squares without any road become one mesh; near a road each is its own.
			bool bRoad = false; for (int A = 0; A < Few * Few; A++) bRoad |= Shapes.HasRoad(I + A % Few, J + A / Few); const int Step = bRoad ? 1 : Few;
			for (int A = 0; A < Few; A += Step) for (int B = 0; B < Few; B += Step)
			{
				const double X = (I + A) * 64.0, Z = (J + B) * 64.0, Half = Step * 32.0; if (Reach > 0 && FMath::Max(FMath::Abs(X + Half - Mid.X), FMath::Abs(Z + Half - Mid.Z)) > Reach + Half) continue;
				TArray<Ride::CellMesh> Cells; Cells.SetNum(Step * Step); ParallelFor(Step * Step, [&](int32 K) { Shapes.Build(I + A + K % Step, J + B + K / Step, Cells[K]); });
				const Ride::Vec Origin{X, 0, Z}; UStaticMesh* Mesh = MakeMesh(FString::Printf(TEXT("/Game/World/%s/Land_%d_%d"), *MapName, I + A - From, J + B - From), Cells, Origin, Plants, MapName);
				AStaticMeshActor* Actor = World->SpawnActor<AStaticMeshActor>(Ride::ToUnreal(Origin), FRotator::ZeroRotator); Actor->Tags.Add(Mine); Actor->GetStaticMeshComponent()->SetStaticMesh(Mesh); Actor->GetStaticMeshComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision); Actor->SetFolderPath(TEXT("Land"));
			}
		}
	}
}
#endif
