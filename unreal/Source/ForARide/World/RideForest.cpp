#include "World/RideForest.h"
#include "Game/RideSpeed.h"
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
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "RenderUtils.h"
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

// The players' houses on this map: Data/homes.txt says where each stands (map, kind, lot, x, y, z, yaw), Data/home_<kind>.txt how large it is.
static std::vector<Ride::Plot> Plots(const FString& Map)
{
	const auto Lines = [](const FString& Name) { TArray<FString> L; FFileHelper::LoadFileToStringArray(L, *(FPaths::ProjectDir() / TEXT("Data") / Name)); return L; }; TMap<FString, Ride::Plot> Kinds; std::vector<Ride::Plot> Out;
	for (const FString& Line : Lines(TEXT("homes.txt")))
	{
		TArray<FString> W; Line.ParseIntoArrayWS(W);
		if (W.Num() > 7 && W[0].Equals(Map, ESearchCase::IgnoreCase) && W[1] == TEXT("street")) // a street in front of them: x, z, its way, half as long and half as wide as it is
		{
			const double Dx = FCString::Atod(*W[4]), Dz = FCString::Atod(*W[5]), Long = FCString::Atod(*W[6]) + 1, Wide = FCString::Atod(*W[7]) + 1; Ride::Plot P; P.X = FCString::Atod(*W[2]); P.Z = FCString::Atod(*W[3]); P.Yaw = std::atan2(Dx, Dz); P.Lot = {-Wide, Wide, -Long, Long}; P.Built.push_back(P.Lot); P.Round = std::hypot(Wide, Long) + 1; Out.push_back(P); continue;
		}
		if (W.Num() != 7 || !W[0].Equals(Map, ESearchCase::IgnoreCase) || !W[2].IsNumeric()) continue; Ride::Plot* Is = Kinds.Find(W[1]);
		if (!Is)
		{
			Is = &Kinds.Add(W[1]); for (const FString& Part : Lines(TEXT("home_") + W[1] + TEXT(".txt")))
			{
				TArray<FString> V; Part.ParseIntoArrayWS(V); if (V.Num() < 5) continue; const int32 At = V[0] == TEXT("room") ? 2 : 1; if (V.Num() < At + 4 || (At == 1 && V[0] != TEXT("keep") && V[0] != TEXT("drive") && V[0] != TEXT("floor"))) continue; std::array<double, 4> B; for (int32 K = 0; K < 4; K++) B[size_t(K)] = FCString::Atod(*V[At + K]);
				if (V[0] == TEXT("keep")) { Is->Lot = B; Is->Round = std::hypot(std::max(-B[0], B[1]), std::max(-B[2], B[3])) + 1; } else Is->Built.push_back(B);
			}
		}
		Ride::Plot P = *Is; P.X = FCString::Atod(*W[3]); P.Z = FCString::Atod(*W[5]); P.Yaw = FCString::Atod(*W[6]); if (P.Round > 0) Out.push_back(P);
	}
	UE_LOG(LogTemp, Display, TEXT("The forest keeps off %d houses"), int32(Out.size())); return Out;
}

void ARideForest::BeginPlay()
{
	Super::BeginPlay(); SetActorLocation(FVector::ZeroVector); URideMapSubsystem* Maps = GetWorld()->GetSubsystem<URideMapSubsystem>(); const Ride::RideMap* Map = Maps->Open(MapName); if (!Map) return;
	std::vector<Ride::Clearing> Free; for (const FVector& C : Clearings) Free.push_back({C.X, C.Y, C.Z}); for (const FVector& C : Views) Free.push_back({C.X, C.Y, C.Z, true});
	Maker = MakeShared<FMaker>(*Map, Ride::CountryOf(TCHAR_TO_UTF8(*MapName.ToLower())), std::move(Free)); Maker->Plants.Keep(Plots(MapName));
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
	const FRideSpeed::FPart Takes(FRideSpeed::EPart::Forest); Super::Tick(Seconds); const APlayerController* Player = GetWorld()->GetFirstPlayerController(); if (!Maker || !Player || !Player->PlayerCameraManager) return;
	const Ride::Vec Eye = Ride::FromUnreal(Player->PlayerCameraManager->GetCameraLocation()); FMaker::FDone Done; while (Maker->Done.Dequeue(Done)) if (FSquare* S = Squares.Find(Done.At)) { S->Plants = Done.Plants; S->bSmall = Done.bSmall; S->bAsked = false; for (size_t K = 0; K < Ride::PlantKinds; K++) if (!S->Stand[K].Num()) S->Share[K] = -1; }
	const auto Away = [&](const FIntPoint& P) { return FMath::Max(0.0, FMath::Sqrt(FMath::Square((P.X + .5) * 64 - Eye.X) + FMath::Square((P.Y + .5) * 64 - Eye.Z)) - 45); };
	const bool bJump = FMath::Square(Eye.X - Was.X) + FMath::Square(Eye.Z - Was.Z) > 150 * 150 || bFilling; Was = Eye; for (size_t G = 0; G < 3; G++) Tightness[G] = bJump ? Goal[G] : FMath::FInterpConstantTo(Tightness[G], Goal[G], double(Seconds), Tightness[G] * .04); // eased, or a whole forest would change at once
	// What is close every time, the rest in turns: up to 600 m within eight pictures, farther off when its turn comes. Every touch has all plants of its kind in a square handed to the renderer again, so looking at all of them every time cost 4 ms and more. Only so much that is new at a time, and only so long, unless all of it is new.
	int32 Room = 3000; const double Began = FPlatformTime::Seconds(); const auto Time = [&] { return bJump || FPlatformTime::Seconds() - Began < .0012; }; const int32 Close = FMath::Min(NearOnes, Order.Num());
	int32 First = 0; for (; First < Close && Room > 0; First++) { const double D = Away(Order[First]); if (D > 100 && !bJump) break; if (FSquare* S = Squares.Find(Order[First])) Room -= Grow(Order[First], *S, D); }
	for (int32 N = 0, Most = FMath::DivideAndRoundUp(Close - First, 8); N < Most && Room > 0 && Time(); N++) { if (NearTurn < First || NearTurn >= Close) NearTurn = First; const FIntPoint P = Order[NearTurn++]; if (FSquare* S = Squares.Find(P)) Room -= Grow(P, *S, Away(P)); }
	for (int32 N = 0; N < (bJump ? 700 : 200) && Room > 0 && Order.Num() > NearOnes && Time(); N++) { if (Turn < NearOnes || Turn >= Order.Num()) Turn = NearOnes; const FIntPoint P = Order[Turn++]; if (FSquare* S = Squares.Find(P)) Room -= Grow(P, *S, Away(P)); }
	Pause -= double(Seconds); if (Pause > 0) return; Pause = bFilling ? .1 : .4;

	// Which squares are wanted, the closest first, and how much of each is drawn from here.
	const double Far = Ride::RidePlants::Reach(Ride::Plant::Tree), Small = Ride::RidePlants::Reach(Ride::Plant::Young); const int32 I0 = FMath::FloorToInt32(Eye.X / 64), J0 = FMath::FloorToInt32(Eye.Z / 64), R = FMath::CeilToInt32(Far / 64);
	TArray<TPair<double, FIntPoint>> Missing; for (int32 I = I0 - R; I <= I0 + R; I++) for (int32 J = J0 - R; J <= J0 + R; J++) { const FIntPoint P(I, J); const double D = Away(P); if (D > Far) continue; const FSquare& S = Squares.FindOrAdd(P); if (!S.bAsked && (!S.Plants || (D < Small && !S.bSmall))) Missing.Add({D, P}); }
	Missing.Sort([](const auto& A, const auto& B) { return A.Key < B.Key; });
	for (const auto& [D, P] : Missing)
	{
		if (Maker->Busy >= 64) break;
		Maker->Busy++; Squares[P].bAsked = true; const bool bSmall = D < Small + 100;
		Async(EAsyncExecution::ThreadPool, [M = Maker, P, bSmall] { auto Made = MakeShared<Ride::CellPlants>(); M->Plants.Build(P.X, P.Y, bSmall, *Made); M->Done.Enqueue({P, bSmall, Made}); M->Busy--; });
	}
	bFilling = Missing.Num() > 500;
	std::vector<Ride::RidePlants::Near> Near; TArray<TPair<double, FIntPoint>> All; for (auto It = Squares.CreateIterator(); It; ++It)
	{
		const double D = Away(It.Key()); if (D > Far + 300 && !It.Value().bAsked) { Grow(It.Key(), It.Value(), 1e9); It.RemoveCurrent(); continue; }
		if (It.Value().Plants) { Ride::RidePlants::Near N{D, {}}; for (size_t K = 0; K < Ride::PlantKinds; K++) N.Count[K] = uint32_t(It.Value().Plants->Of[K].size()) - It.Value().Plants->Kept[K]; Near.push_back(N); All.Add({D, It.Key()}); }
	}
	Goal = Ride::RidePlants::Tight(Near, Goal, Maker->Plants.Room()); All.Sort([](const auto& A, const auto& B) { return A.Key < B.Key; }); Order.Reset(); NearOnes = 0; for (const auto& [D, P] : All) { Order.Add(P); NearOnes += D < 600; }
	for (auto It = Shown.CreateIterator(); It; ++It) // blocks far behind: their squares forget what stood there
	{
		const size_t K = size_t(It.Key().Z); const int32 B = BlockOf(K); if (Away(FIntPoint(It.Key().X * B + B / 2, It.Key().Y * B + B / 2)) <= Ride::RidePlants::Reach(Ride::Plant(K)) + 700) continue;
		for (int32 A = 0; A < B * B; A++) if (FSquare* S = Squares.Find(FIntPoint(It.Key().X * B + A % B, It.Key().Y * B + A / B))) { S->Stand[K].Empty(); S->Share[K] = S->Stays[K] = 0; }
		for (UInstancedStaticMeshComponent* C : It.Value()) if (C) C->DestroyComponent(); It.RemoveCurrent();
	}
}

// Distance fields light the scene only where no rays are traced. Where they are, handing every moved tree to them cost 10 ms at a stroke.
static bool Traces() { static const IConsoleVariable* const Lumen = IConsoleManager::Get().FindConsoleVariable(TEXT("r.Lumen.HardwareRayTracing")); return IsRayTracingEnabled() && Lumen && Lumen->GetInt() > 0; }
static TAutoConsoleVariable<int32> TreeFields(TEXT("Ride.TreeFields"), 0, TEXT("1: hand trees to the distance fields even where rays are traced, to compare; for what grows from then on"));
static TAutoConsoleVariable<float> TreeStep(TEXT("Ride.TreeStep"), 2, TEXT("By how many dots of the screen a plant far off has to have grown before it is touched. Each touch has its shadow drawn again: with 0 driving through the forest costs a sixth of all frames"));
// Every plant of a square as large as it is to be from this far: only what changes is touched, the rest stays as it stands. Says how many are new.
int32 ARideForest::Grow(const FIntPoint& P, FSquare& S, double Distance)
{
	static const bool bRays = Traces(); int32 Fresh = 0; if (!S.Plants) return 0;
	for (size_t K = 0; K < Ride::PlantKinds; K++)
	{
		const Ride::Plant Kind = Ride::Plant(K); const double At = Distance * Tightness[Ride::RidePlants::Group(K)], Share = Ride::RidePlants::Share(Kind, At); float& Last = S.Share[K]; TArray<FStand>& Up = S.Stand[K]; const auto& List = S.Plants->Of[K];
		const double Stays = S.Plants->Kept[K] ? Ride::RidePlants::Stays(Distance, Maker->Plants.Stay()) : 0; float& Stayed = S.Stays[K]; const bool bSame = Stays == double(Stayed) || (Stays > 0 && Stays < 1 && Stayed > 0 && FMath::Abs(Stays - Stayed) < .02);
		if (bSame && (Share == double(Last) || (Share > 0 && Share < 1 && Last > 0 && FMath::Abs(Share - Last) < Last * .006))) continue;
		const FRideModels& Mine_ = Models(K); const int32 Green = Mine_.Meshes.Num(), Dry = Mine_.Dry.Num(); const auto Meshes = [&](int32 M) -> UStaticMesh* { return M < Green ? Mine_.Meshes[M] : Mine_.Dry[M - Green]; }; const int32 Sorts = Green + Dry; Last = float(Share); Stayed = float(Stays); if (!Green || !List.size()) continue;
		const double Big = Ride::RidePlants::Grow(Kind, At); const uint32 All = uint32(List.size()), Kept = S.Plants->Kept[K], Many = All - Kept; const bool bLitter = K >= size_t(Ride::Plant::Needles), bTall = K <= size_t(Ride::Plant::Young); // ferns are measured across: they are wide and low; what grows higher than wide counts by its height, or a thin weed is as high as a man
		const int32 B = BlockOf(K); const FIntVector Block(FMath::FloorToInt32(double(P.X) / B), FMath::FloorToInt32(double(P.Y) / B), int32(K)); const double Luck = double((HashCombineFast(HashCombineFast(uint32(P.X) * 73856093u, uint32(P.Y) * 19349663u), uint32(K)) * 2654435761u) >> 8) / 16777216.;
		TArray<UInstancedStaticMeshComponent*>* Mine = Shown.Find(Block); TArray<TArray<FTransform>, TInlineAllocator<16>> Places; TArray<TArray<int32>, TInlineAllocator<16>> Who; Places.SetNum(Sorts); Who.SetNum(Sorts);
		int32 Left = 0; // how far the list is in use; in between somebody may be missing
		for (uint32 N = 0; N < All; N++)
		{
			const double Is = N < Kept ? Stays : Ride::RidePlants::Stands(N - Kept, Many, Luck, Share); const bool bNew = int32(N) >= Up.Num() || !Up[N].Id.IsValid(); if (Is <= 0 && N >= Kept && int32(N) >= Up.Num()) break;
			const Ride::Standing& T = List[N]; const bool bDry = T.Pick >= 1 && Dry > 0; const float Pick = T.Pick >= 1 ? T.Pick - 1 : T.Pick; const int32 M = bDry ? Green + FMath::Min(int32(Pick * Dry), Dry - 1) : FMath::Min(int32(Pick * Green), Green - 1); UStaticMesh* Mesh = Meshes(M); const float Size = float(N < Kept ? Is : Is * Big);
			if (Is <= 0) { if (!bNew) { if (Mine && (*Mine)[M]) (*Mine)[M]->RemoveInstanceById(Up[N].Id); Up[N] = {}; } continue; } Left = int32(N) + 1;
			const float Step = FMath::Clamp(.01f + TreeStep.GetValueOnGameThread() * float(Distance * .0008 / FMath::Max(.05, double(T.Size))), .01f, .3f); /* about a dot of the screen */ if (!bNew && FMath::Abs(Up[N].Size - Size) < Step) continue;
			if (int32(N) >= Up.Num()) Up.SetNum(int32(N) + 1); Up[N].Size = Size; if (!Mesh) continue;
			const FVector Box = Mesh->GetBoundingBox().GetSize(); const double Scale = FMath::Max(.02, double(Size)) * T.Size * 100 / FMath::Max(1.0, bTall ? Box.Z : FMath::Max3(Box.X, Box.Y, Box.Z * .8));
			const FTransform Where(FRotationMatrix::MakeFromZX(Ride::WayToUnreal({T.Nx, 1, T.Nz}), Ride::WayToUnreal({FMath::Cos(T.Turn), 0, FMath::Sin(T.Turn)})).ToQuat(), Ride::ToUnreal({T.X, T.Y, T.Z}), FVector(Scale));
			if (bNew) { Places[M].Add(Where); Who[M].Add(int32(N)); } else if (Up[N].Id.IsValid() && Mine && (*Mine)[M]) (*Mine)[M]->UpdateInstanceTransformById(Up[N].Id, Where, true, true);
		}
		Up.SetNum(Left, EAllowShrinking::No);
		for (int32 M = 0; M < Sorts; M++)
		{
			if (!Places[M].Num()) continue; if (!Mine) Mine = &Shown.Add(Block); if (Mine->Num() < Sorts) Mine->SetNumZeroed(Sorts);
			if (!(*Mine)[M]) { UInstancedStaticMeshComponent* C = NewObject<UInstancedStaticMeshComponent>(this); C->SetMobility(EComponentMobility::Movable); C->SetStaticMesh(Meshes(M)); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetCastShadow(!bLitter); if (bRays && !TreeFields.GetValueOnGameThread()) C->SetAffectDistanceFieldLighting(false); C->SetupAttachment(RootComponent); C->RegisterComponent(); (*Mine)[M] = C; }
			const TArray<FPrimitiveInstanceId> Ids = (*Mine)[M]->AddInstancesById(Places[M], true, false); Fresh += Ids.Num(); for (int32 I = 0; I < Ids.Num(); I++) Up[Who[M][I]].Id = Ids[I];
		}
	}
	return Fresh;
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
