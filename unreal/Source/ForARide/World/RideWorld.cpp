#include "World/RideWorld.h"

#if WITH_EDITOR
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Components/StaticMeshComponent.h"
#include "EngineUtils.h"
#include "Game/RideMapSubsystem.h"
#include "Game/RideUnits.h"
#include "Async/ParallelFor.h"
#include "Materials/MaterialInterface.h"
#include "Misc/ScopedSlowTask.h"
#include "World/RideEditor.h"
#include "World/RidePlants.h"

static const TCHAR* const SkinNames[] = {TEXT("Asphalt"), TEXT("White"), TEXT("Yellow"), TEXT("Land"), TEXT("Paving"), TEXT("Concrete"), TEXT("Steel"), TEXT("Stone"), TEXT("Lining"), TEXT("Kerb"), TEXT("Gravel")};
static_assert(UE_ARRAY_COUNT(SkinNames) == size_t(Ride::Skin::Count));

static UMaterialInterface* SkinMaterial(size_t Skin, const FString& Map)
{
	for (const FString& Name : {FString::Printf(TEXT("MI_%s_%s"), SkinNames[Skin], *Map), FString::Printf(TEXT("M_%s"), SkinNames[Skin])}) if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/World/Materials/%s.%s"), *Name, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet)) return M; // the map's own, or the one for all
	return nullptr;
}

// One or more squares as one Nanite mesh, its middle at the corner of the first.
static UStaticMesh* MakeMesh(const FString& Path, const TArray<Ride::CellMesh>& Cells, const Ride::Vec& Origin, const Ride::RidePlants& Plants, const FString& Map, bool bTrack)
{
	FRideShape Shape; Shape.Uvs.SetNum(bTrack ? 3 : 2); // the third: where the rubber lies on a race track, and how much of the land is canyon
	for (size_t S = 0; S < size_t(Ride::Skin::Count); S++)
	{
		// Every piece that hangs together counts from a start of its own. Where two roads meet in one square, one is at its beginning and the other kilometres along: with one start for both, Nanite keeps the far one only to the half metre and the asphalt turns to stripes. Patterns must repeat in 64 m.
		const auto Starts = [](const Ride::MeshPart& M) { TArray<int32> Of; Of.SetNum(int32(M.Points.size())); for (int32 K = 0; K < Of.Num(); K++) Of[K] = K; const auto Root = [&Of](int32 K) { while (Of[K] != K) K = Of[K] = Of[Of[K]]; return K; };
			for (size_t K = 0; K + 2 < M.Corners.size(); K += 3) { const int32 A = Root(int32(M.Corners[K])); Of[Root(int32(M.Corners[K + 1]))] = A; Of[Root(int32(M.Corners[K + 2]))] = A; }
			TArray<double> Least; Least.Init(1e18, Of.Num()); for (int32 K = 0; K < Of.Num(); K++) { double& L = Least[Root(K)]; L = FMath::Min(L, double(M.Points[size_t(K)].V)); } TArray<double> Out; Out.SetNum(Of.Num()); for (int32 K = 0; K < Of.Num(); K++) Out[K] = FMath::FloorToDouble(Least[Root(K)] / 64) * 64; return Out; };
		const bool bLand = S == size_t(Ride::Skin::Land), bGround = bLand || S == size_t(Ride::Skin::Paving); FRideShape::FPart Part{FName(SkinNames[S])};
		for (const Ride::CellMesh& C : Cells)
		{
			const int32 First = Shape.At.Num(); const TArray<double> From = bGround ? TArray<double>() : Starts(C.Parts[S]); for (const Ride::MeshPoint& P : C.Parts[S].Points)
			{
				Shape.At.Add(FVector3f(Ride::ToUnreal(Ride::Vec{P.X, P.Y, P.Z} - Origin))); Shape.Normal.Add(FVector3f(Ride::WayToUnreal({P.Nx, P.Ny, P.Nz})));
				Shape.Uvs[0].Add(FVector2f(float(bGround ? P.U - Origin.X : P.U), float(bGround ? P.V - Origin.Z : P.V - From[int32(&P - C.Parts[S].Points.data())]))); Shape.Uvs[1].Add(FVector2f(P.Edge, bLand ? float(Plants.Woods(P.X, P.Z)) : P.Way)); if (bTrack) Shape.Uvs[2].Add(bLand ? FVector2f(float(Plants.Dry(P.X, P.Z)), 0.f) : FVector2f(P.Line, P.Dark));
			}
			for (uint32 K : C.Parts[S].Corners) Part.Corners.Add(First + int32(K));
		}
		if (Part.Corners.Num())
		{
			// On the big map every square has the ground of its country, and between two of them a costlier one that is both.
			FString Own = Map; if (bLand && Plants.Mixed()) { double Least = 1, Most = 0; for (const Ride::CellMesh& C : Cells) for (const Ride::MeshPoint& P : C.Parts[S].Points) { const double D = Plants.Dry(P.X, P.Z); Least = FMath::Min(Least, D); Most = FMath::Max(Most, D); } Own = Least > .98 ? TEXT("canyon") : Most < .02 ? TEXT("forest") : TEXT("between"); }
			else if (Plants.Mixed()) for (const Ride::CellMesh& C : Cells) for (const Ride::MeshPoint& P : C.Parts[S].Points) if (P.Line != 0) { Own = TEXT("racepark"); break; } // the drag strip and the circuit, with their rubber
			Part.Material = SkinMaterial(S, Own); Shape.Parts.Add(MoveTemp(Part)); }
	}
	return URideEditor::Save(Path, Shape, 2);
}

void ARideWorld::Bake()
{
	UWorld* World = GetWorld(); URideMapSubsystem* Maps = World ? World->GetSubsystem<URideMapSubsystem>() : nullptr; const Ride::RideMap* Map = Maps ? Maps->Open(MapName) : nullptr; if (!Map) return;
	const FName Mine(TEXT("RideLand")); TArray<AActor*> Old; for (TActorIterator<AStaticMeshActor> I(World); I; ++I) if (I->Tags.Contains(Mine)) Old.Add(*I); TSet<UStaticMesh*> Kept; for (AActor* A : Old) if (bPatch) Kept.Add(CastChecked<AStaticMeshActor>(A)->GetStaticMeshComponent()->GetStaticMesh()); else World->DestroyActor(A);
	const Ride::RideMesh Shapes(*Map); const Ride::RidePlants Plants(*Map, Shapes, Ride::CountryOf(TCHAR_TO_UTF8(*MapName.ToLower()))); int From, To; Shapes.Range(From, To); const Ride::RoadPoint& Mid = Map->Points()[size_t(FMath::Clamp(AroundPoint, 0, int32(Map->Points().size()) - 1))]; const int Few = Plants.Mixed() ? 16 : 4;
	// Land without any road becomes one mesh for many squares; near a road each is its own, on the big map two by two, or there would be more of them than anybody can load.
	int32 Made = 0; const int Least = Plants.Mixed() ? 2 : 1; const TFunction<void(int, int, int)> Square = [&](int I, int J, int Size)
	{
		const double X = I * 64.0, Z = J * 64.0, Half = Size * 32.0; if (Reach > 0 && FMath::Max(FMath::Abs(X + Half - Mid.X), FMath::Abs(Z + Half - Mid.Z)) > Reach + Half) return;
		if (bTownOnly && !Map->Town().Any(X - 1, Z - 1, X + Size * 64 + 1, Z + Size * 64 + 1)) return;
		bool bRoad = false; if (Size > Least) for (int A = 0; A < Size * Size && !bRoad; A++) bRoad = Shapes.HasRoad(I + A % Size, J + A / Size); if (bRoad) { const int Step = Plants.Mixed() ? Size / 2 : 1; for (int A = 0; A < Size; A += Step) for (int B = 0; B < Size; B += Step) Square(I + A, J + B, Step); return; }
		TArray<Ride::CellMesh> Cells; Cells.SetNum(Size * Size); ParallelFor(Size * Size, [&](int32 K) { Shapes.Build(I + K % Size, J + K / Size, Cells[K]); });
		if (bMeetingsOnly) { bool bFar = false; for (size_t S = 0; S < size_t(Ride::Skin::Count) && !bFar; S++) if (S != size_t(Ride::Skin::Land) && S != size_t(Ride::Skin::Paving)) { double Low = 1e18, High = -1e18; for (const Ride::CellMesh& C : Cells) for (const Ride::MeshPoint& P : C.Parts[S].Points) Low = FMath::Min(Low, double(P.V)), High = FMath::Max(High, double(P.V)); bFar = High - Low > 256; } if (!bFar) return; Made++; }
		const Ride::Vec Origin{X, 0, Z}; UStaticMesh* Mesh = MakeMesh(FString::Printf(TEXT("/Game/World/%s/Land_%d_%d"), *MapName, I - From, J - From), Cells, Origin, Plants, MapName, Map->LapLine() >= 0);
		if (Kept.Contains(Mesh)) return; // it stands there already
		AStaticMeshActor* Actor = World->SpawnActor<AStaticMeshActor>(Ride::ToUnreal(Origin), FRotator::ZeroRotator); Actor->Tags.Add(Mine); Actor->GetStaticMeshComponent()->SetStaticMesh(Mesh); Actor->GetStaticMeshComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision); Actor->SetFolderPath(TEXT("Land"));
	};
	FScopedSlowTask Task(float((To - From) / Few), FText::FromString(TEXT("Making the road and the land"))); Task.MakeDialog(true);
	for (int J = From; J < To && !Task.ShouldCancel(); J += Few)
	{
		Task.EnterProgressFrame(); if (Plants.Mixed() && (J * 64. > 13500 || (J + Few) * 64. < -13500)) continue; // the big map is wider than it is deep: beyond its sea and its mountains there is nothing to see
		for (int I = From; I < To; I += Few) Square(I, J, Few);
	}
	if (bMeetingsOnly) UE_LOG(LogTemp, Display, TEXT("%d squares where roads meet were made again"), Made);
}
#endif
