#include "World/RideForest.h"
#include "Async/Async.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Containers/Queue.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Game/RideMapSubsystem.h"
#include "Game/RideUnits.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformProcess.h"
#include <atomic>
#if WITH_EDITOR
#include "Materials/MaterialInterface.h"
#include "World/RideEditor.h"
#include "World/RideLitter.h"
#endif

// Trees are kept in blocks of 4 by 4 squares, everything else in single ones, so that there are never too many components.
static int32 BlockOf(size_t Kind) { return Kind < size_t(Ride::Plant::Young) ? 4 : 1; }

struct ARideForest::FMaker
{
	struct FDone { FIntPoint At; bool bSmall; TSharedPtr<Ride::CellPlants> Plants; };
	Ride::RideMesh Shapes; Ride::RidePlants Plants; TQueue<FDone, EQueueMode::Mpsc> Done; std::atomic<int32> Busy{0};
	FMaker(const Ride::RideMap& Map, Ride::Country Land, std::vector<Ride::Clearing> Free) : Shapes(Map), Plants(Map, Shapes, Land, std::move(Free)) {}
};

ARideForest::ARideForest() { PrimaryActorTick.bCanEverTick = true; RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root")); }
const FRideModels& ARideForest::Models(size_t Kind) const { const FRideModels* const All[] = {&Old, &Tree, &Young, &Fern, &Rock, &Log, &Stump, &Grass, &Shrub, &Needles, &Twig, &Pebbles}; return *All[Kind]; }

void ARideForest::BeginPlay()
{
	Super::BeginPlay(); SetActorLocation(FVector::ZeroVector); URideMapSubsystem* Maps = GetWorld()->GetSubsystem<URideMapSubsystem>(); const Ride::RideMap* Map = Maps->Open(MapName); if (!Map) return;
	std::vector<Ride::Clearing> Free; for (const FVector& C : Clearings) Free.push_back({C.X, C.Y, C.Z}); for (const FVector& C : Views) Free.push_back({C.X, C.Y, C.Z, true});
	Maker = MakeShared<FMaker>(*Map, MapName == TEXT("forest") ? Ride::Country::Forest : MapName == TEXT("canyon") ? Ride::Country::Canyon : Ride::Country::Highway, std::move(Free));
}

void ARideForest::EndPlay(const EEndPlayReason::Type Reason)
{
	while (Maker && Maker->Busy > 0) FPlatformProcess::Sleep(.001f); // the threads still read the map, which goes away with the world
	Maker.Reset(); Super::EndPlay(Reason);
}

void ARideForest::Trunks(double X, double Z, double Far, std::vector<Ride::Round>& Out) const
{
	for (int32 I = FMath::FloorToInt32((X - Far) / 64); I <= FMath::FloorToInt32((X + Far) / 64); I++) for (int32 J = FMath::FloorToInt32((Z - Far) / 64); J <= FMath::FloorToInt32((Z + Far) / 64); J++) if (const FSquare* S = Squares.Find(FIntPoint(I, J)); S && S->Plants) Ride::TrunksOf(*S->Plants, X, Z, Far, Out);
}

void ARideForest::Tick(float Seconds)
{
	Super::Tick(Seconds); const APlayerController* Player = GetWorld()->GetFirstPlayerController(); if (!Maker || !Player || !Player->PlayerCameraManager) return;
	const Ride::Vec Eye = Ride::FromUnreal(Player->PlayerCameraManager->GetCameraLocation()); FMaker::FDone Done; while (Maker->Done.Dequeue(Done)) if (FSquare* S = Squares.Find(Done.At)) { S->Plants = Done.Plants; S->bSmall = Done.bSmall; S->bAsked = false; }
	for (int32 K = 0; K < 6 && Waiting.Num(); K++) { const FIntVector W = Waiting.Pop(); Show({W.X, W.Y}, size_t(W.Z), Tightness, Eye); }
	Pause -= double(Seconds); if (Pause > 0) return; Pause = .4;

	// Which squares are wanted, the closest first, and how much of each is drawn from here.
	const double Far = Ride::RidePlants::Reach(Ride::Plant::Tree), Small = Ride::RidePlants::Reach(Ride::Plant::Young); const int32 I0 = FMath::FloorToInt32(Eye.X / 64), J0 = FMath::FloorToInt32(Eye.Z / 64), R = FMath::CeilToInt32(Far / 64);
	const auto Away = [&](const FIntPoint& P) { return FMath::Max(0.0, FMath::Sqrt(FMath::Square((P.X + .5) * 64 - Eye.X) + FMath::Square((P.Y + .5) * 64 - Eye.Z)) - 45); };
	TArray<TPair<double, FIntPoint>> Missing; for (int32 I = I0 - R; I <= I0 + R; I++) for (int32 J = J0 - R; J <= J0 + R; J++) { const FIntPoint P(I, J); const double D = Away(P); if (D > Far) continue; const FSquare& S = Squares.FindOrAdd(P); if (!S.bAsked && (!S.Plants || (D < Small && !S.bSmall))) Missing.Add({D, P}); }
	Missing.Sort([](const auto& A, const auto& B) { return A.Key < B.Key; });
	for (const auto& [D, P] : Missing)
	{
		if (Maker->Busy >= 64) break;
		Maker->Busy++; Squares[P].bAsked = true; const bool bSmall = D < Small + 100;
		Async(EAsyncExecution::ThreadPool, [M = Maker, P, bSmall] { auto Made = MakeShared<Ride::CellPlants>(); M->Plants.Build(P.X, P.Y, bSmall, *Made); M->Done.Enqueue({P, bSmall, Made}); M->Busy--; });
	}
	std::vector<Ride::RidePlants::Near> Near; TArray<FIntPoint> Which; for (auto It = Squares.CreateIterator(); It; ++It)
	{
		const double D = Away(It.Key()); if (It.Value().Plants) { Ride::RidePlants::Near N{D, {}}; for (size_t K = 0; K < Ride::PlantKinds; K++) N.Count[K] = uint32_t(It.Value().Plants->Of[K].size()); Near.push_back(N); Which.Add(It.Key()); }
		if (D > Far + 300 && !It.Value().bAsked) It.RemoveCurrent();
	}
	Tightness = Ride::RidePlants::Choose(Near); TSet<FIntVector> Changed;
	for (int32 N = 0; N < Which.Num(); N++) if (FSquare* S = Squares.Find(Which[N])) for (size_t K = 0; K < Ride::PlantKinds; K++)
	{
		const uint32_t Want = Near[size_t(N)].Count[K], Has = S->Shown[K]; if (Want == Has || (Want && Has && FMath::Abs(double(Want) - Has) < FMath::Max(2.0, Has * .12))) continue; // small changes wait, so nothing flickers
		S->Shown[K] = Want; const int32 B = BlockOf(K); Changed.Add(FIntVector(FMath::FloorToInt32(double(Which[N].X) / B), FMath::FloorToInt32(double(Which[N].Y) / B), int32(K)));
	}
	for (auto It = Shown.CreateIterator(); It; ++It) { const int32 B = BlockOf(size_t(It.Key().Z)); if (Away(FIntPoint(It.Key().X * B + B / 2, It.Key().Y * B + B / 2)) > Ride::RidePlants::Reach(Ride::Plant(It.Key().Z)) + 700) { for (UInstancedStaticMeshComponent* C : It.Value()) if (C) C->DestroyComponent(); Waiting.Remove(It.Key()); It.RemoveCurrent(); } }
	for (const FIntVector& C : Changed) Waiting.AddUnique(C);
	Waiting.Sort([&](const FIntVector& A, const FIntVector& B) { const auto D = [&](const FIntVector& V) { const int32 S = BlockOf(size_t(V.Z)); return Away(FIntPoint(V.X * S + S / 2, V.Y * S + S / 2)); }; return D(A) > D(B); }); // the closest are taken from the end
}

void ARideForest::Show(const FIntPoint& Block, size_t Kind, double Tight, const Ride::Vec& Eye)
{
	const TArray<TObjectPtr<UStaticMesh>>& Meshes = Models(Kind).Meshes; if (!Meshes.Num()) return; const int32 B = BlockOf(Kind); const bool bLitter = Kind >= size_t(Ride::Plant::Needles), bTall = Kind <= size_t(Ride::Plant::Young); // ferns are measured across: they are wide and low; what grows higher than wide counts by its height, or a thin weed is as high as a man
	TArray<TArray<FTransform>> Places; Places.SetNum(Meshes.Num());
	for (int32 A = 0; A < B * B; A++)
	{
		const FIntPoint P(Block.X * B + A % B, Block.Y * B + A / B); const FSquare* S = Squares.Find(P); if (!S || !S->Plants) continue; const auto& List = S->Plants->Of[Kind];
		const double D = FMath::Sqrt(FMath::Square((P.X + .5) * 64 - Eye.X) + FMath::Square((P.Y + .5) * 64 - Eye.Z)) - 45, Grow = Ride::RidePlants::Grow(Ride::Plant(Kind), FMath::Max(0.0, D) * Tight);
		for (size_t N = 0; N < FMath::Min(size_t(S->Shown[Kind]), List.size()); N++)
		{
			const Ride::Standing& T = List[N]; const int32 M = FMath::Min(int32(T.Pick * Meshes.Num()), Meshes.Num() - 1); if (!Meshes[M]) continue; const FVector Is = Meshes[M]->GetBoundingBox().GetSize(); const double Scale = T.Size * 100 * Grow / FMath::Max(1.0, bTall ? Is.Z : FMath::Max3(Is.X, Is.Y, Is.Z * .8));
			Places[M].Add(FTransform(FRotationMatrix::MakeFromZX(Ride::WayToUnreal({T.Nx, 1, T.Nz}), Ride::WayToUnreal({FMath::Cos(T.Turn), 0, FMath::Sin(T.Turn)})).ToQuat(), Ride::ToUnreal({T.X, T.Y, T.Z}), FVector(Scale)));
		}
	}
	TArray<UInstancedStaticMeshComponent*>& Mine = Shown.FindOrAdd(FIntVector(Block.X, Block.Y, int32(Kind))); Mine.SetNumZeroed(Meshes.Num());
	for (int32 M = 0; M < Meshes.Num(); M++)
	{
		if (!Mine[M])
		{
			if (!Places[M].Num()) continue;
			UInstancedStaticMeshComponent* C = NewObject<UInstancedStaticMeshComponent>(this); C->SetMobility(EComponentMobility::Movable); C->SetStaticMesh(Meshes[M]); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetCastShadow(!bLitter); C->SetupAttachment(RootComponent); C->RegisterComponent(); Mine[M] = C;
		}
		Mine[M]->ClearInstances(); if (Places[M].Num()) Mine[M]->AddInstances(Places[M], false, true);
	}
}

#if WITH_EDITOR
static UStaticMesh* LitterMesh(const FString& Name, const Ride::LitterMesh& From, UMaterialInterface* Material)
{
	// Every piece carries its own colour in its second and third UV pair (red and green, blue and nothing), which stay exact, unlike vertex colours. M_Litter reads them there.
	FRideShape S; S.Uvs.SetNum(3); for (const Ride::LitterPoint& P : From.Points) { S.At.Add(FVector3f(Ride::ToUnreal({P.X, P.Y, P.Z}))); S.Normal.Add(FVector3f(Ride::WayToUnreal({P.Nx, P.Ny, P.Nz}))); S.Uvs[0].Add(FVector2f(P.U, P.V)); S.Uvs[1].Add(FVector2f(P.R, P.G)); S.Uvs[2].Add(FVector2f(P.B, 0)); }
	FRideShape::FPart Part{FName(TEXT("Litter")), Material}; for (uint32 K : From.Corners) Part.Corners.Add(int32(K)); S.Parts.Add(MoveTemp(Part)); return URideEditor::Save(TEXT("/Game/World/Litter/") + Name, S, 6, true); // a sixty-fourth of a centimetre: needles are under 2 mm wide
}

void ARideForest::MakeLitter()
{
	Modify(); UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/World/Materials/M_Litter.M_Litter")); if (!Material) { UE_LOG(LogTemp, Error, TEXT("Run tools/unreal/unreal_materials.py first")); return; }
	const auto Fill = [&](FRideModels& Into, const TCHAR* Name, int32 Count, Ride::LitterMesh (*Make)(int)) { Into.Meshes.Reset(); for (int32 N = 0; N < Count; N++) Into.Meshes.Add(LitterMesh(FString::Printf(TEXT("SM_%s_%02d"), Name, N), Make(N), Material)); };
	Fill(Needles, TEXT("Needles"), Ride::NeedlePatches, Ride::MakeNeedles); Fill(Twig, TEXT("Twig"), Ride::TwigShapes, Ride::MakeTwig); Fill(Pebbles, TEXT("Pebbles"), Ride::PebbleShapes, Ride::MakePebbles); // the order of the needle patches matters: thick ones first
}
#endif
