#include "Game/RideStands.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Game/RideUnits.h"
#include "GameFramework/Actor.h"
#include "HAL/IConsoleManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

static TAutoConsoleVariable<int32> LivingWanted(TEXT("ride.CrowdAlive"), 8, TEXT("how many of the nearest spectators at the race park are living bodies"));
static TAutoConsoleVariable<int32> CrowdShadows(TEXT("ride.CrowdShadows"), 1, TEXT("whether the crowd at the race park casts shadows; read when the map opens"));
static const FTransform Nowhere(FQuat::Identity, FVector(0, 0, -100000), FVector(.001));

void FRideStands::AddReferencedObjects(FReferenceCollector& C) { for (FKind& K : Kinds) C.AddReferencedObject(K.Many); for (FLive& L : Living) C.AddReferencedObject(L.Cap); for (TObjectPtr<UStaticMesh>& M : Caps) C.AddReferencedObject(M); }
FTransform FRideStands::Stand(const Ride::Stands::Fan& F) const { return FTransform(FRotator(0, -FMath::RadiansToDegrees(F.Yaw), 0), Ride::ToUnreal(Crowd.Place(F))); }
bool FRideStands::Alive(int32 Fan) const { for (const FLive& L : Living) if (L.Fan == Fan) return L.Body && *L.Body; return false; }

void FRideStands::Open(AActor* Owner, const Ride::Vec& By)
{
	Close(); Mine = Owner; FString Text; if (!Owner || !Owner->GetRootComponent() || !FFileHelper::LoadFileToString(Text, *(FPaths::ProjectDir() / TEXT("Data/racecrowd.txt")))) return; Crowd.Read(TCHAR_TO_UTF8(*Text), By); int32 Has = 0; const int32 Poses = int32(Ride::Watching::Count); Kinds.SetNum(Ride::Watchers * Poses); Caps.SetNumZeroed(Ride::Watchers);
	for (int32 K = 0; K < Kinds.Num(); K++)
	{
		const FString Name = FString::Printf(TEXT("SM_Fan_%d_%d"), K / Poses, K % Poses); UStaticMesh* const M = LoadObject<UStaticMesh>(nullptr, *(TEXT("/Game/World/Crowd/") + Name + TEXT(".") + Name), nullptr, LOAD_NoWarn | LOAD_Quiet); if (!M) continue; Has++;
		UInstancedStaticMeshComponent* const C = NewObject<UInstancedStaticMeshComponent>(Owner); C->SetupAttachment(Owner->GetRootComponent()); C->SetMobility(EComponentMobility::Movable); C->SetUsingAbsoluteLocation(true); C->SetUsingAbsoluteRotation(true); C->SetUsingAbsoluteScale(true); C->SetStaticMesh(M); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetCastShadow(CrowdShadows.GetValueOnGameThread() != 0); C->SetCanEverAffectNavigation(false); C->RegisterComponent(); C->SetWorldTransform(FTransform::Identity); Kinds[K].Many = C;
	}
	if (!Has) { UE_LOG(LogTemp, Display, TEXT("the race park has no crowd yet: tools/unreal/unreal_crowd.py makes it")); Close(); return; }
	for (int32 K = 0; K < Ride::Watchers; K++) { const FString Name = FString::Printf(TEXT("SM_FanCap_%d"), K); Caps[K] = LoadObject<UStaticMesh>(nullptr, *(TEXT("/Game/World/Crowd/") + Name + TEXT(".") + Name), nullptr, LOAD_NoWarn | LOAD_Quiet); }
	TArray<TArray<FTransform>> All; All.SetNum(Kinds.Num()); Spots.SetNum(int32(Crowd.All.size())); for (int32 K = 0; K < Spots.Num(); K++) { const Ride::Stands::Fan& F = Crowd.All[size_t(K)]; const int32 Q = KindOf(F); if (!Kinds[Q].Many) continue; Spots[K] = {Q, All[Q].Num()}; All[Q].Add(Stand(F)); }
	for (int32 K = 0; K < Kinds.Num(); K++) if (Kinds[K].Many && All[K].Num()) Kinds[K].Many->AddInstances(All[K], false, true);
}
void FRideStands::Close() { for (FLive& L : Living) Leave(L); Living.Reset(); for (FKind& K : Kinds) if (K.Many) K.Many->DestroyComponent(); Kinds.Reset(); Spots.Reset(); Caps.Reset(); Crowd = {}; bNoBody = false; Slow = 0; }
void FRideStands::Leave(FLive& L) { if (L.Cap) L.Cap->DestroyComponent(); L.Cap = nullptr; L.Body.Reset(); L.Fan = INDEX_NONE; L.Who = -1; L.bTried = false; }

// Draws this one as the model that fits what they do now, or not at all while a living body is there.
void FRideStands::Put(int32 Fan)
{
	const Ride::Stands::Fan& F = Crowd.All[size_t(Fan)]; FSpot& S = Spots[Fan]; const int32 Want = Alive(Fan) ? INDEX_NONE : KindOf(F); if (S.Kind == Want) return;
	if (S.Kind != INDEX_NONE) { FKind& Q = Kinds[S.Kind]; Q.Many->UpdateInstanceTransform(S.Nr, Nowhere, true, true, true); Q.Free.Add(S.Nr); S = {}; }
	if (Want == INDEX_NONE || !Kinds[Want].Many) return; FKind& Q = Kinds[Want]; if (Q.Free.Num()) { S.Nr = Q.Free.Pop(); Q.Many->UpdateInstanceTransform(S.Nr, Stand(F), true, true, true); } else S.Nr = Q.Many->AddInstance(Stand(F), true); S.Kind = Want;
}

void FRideStands::Show(double Dt, const FVector& Eye, const std::vector<Ride::Stands::Car>& Cars)
{
	if (!Kinds.Num() || !Mine.IsValid()) return; Time += Dt; UWorld* const World = Mine->GetWorld();
	if (Dt > 0) { Passing = FMath::Max(Passing * FMath::Exp(-1.5 * Dt), FMath::Min(60., (Eye - Seen).Size() / 100 / Dt)); Seen = Eye; } if (Passing > 6) Brought = Time; // a new person takes 30 ms to come: nobody racing past waits for that, the drawn ones do
	// Too much for this computer: one living body fewer after a while below 57 pictures a second.
	if (Dt > 0 && Dt < .2) Pace += (Dt - Pace) * .03; if (Pace > 1 / 57. && Crowd.Alive.size() > 0) Slow += Dt; else Slow = FMath::Max(0., Slow - Dt); const int32 Wanted = bNoBody ? 0 : FMath::Clamp(LivingWanted.GetValueOnGameThread(), 0, 16); if (Slow > 5) { Slow = 1.5; Crowd.Living = FMath::Max(2, Crowd.Living - 1); } Crowd.Living = FMath::Min(Crowd.Living, Wanted);
	Crowd.Step(Dt, Ride::FromUnreal(Eye), Cars, [this](int K) { Put(K); });
	for (FLive& L : Living) if (L.Fan != INDEX_NONE && !Crowd.All[size_t(L.Fan)].bAlive) { const int32 Was = L.Fan; L.Fan = INDEX_NONE; if (L.Body) L.Body->Show(false); if (L.Cap) L.Cap->SetVisibility(false); Put(Was); } // their body waits for the next one who looks like them
	for (const int K : Crowd.Alive)
	{
		FLive* L = Living.FindByPredicate([K](const FLive& Q) { return Q.Fan == K; }); const Ride::Stands::Fan& F = Crowd.All[size_t(K)];
		if (!L) { L = Living.FindByPredicate([&F](const FLive& Q) { return Q.Fan == INDEX_NONE && Q.Who == F.Who; }); if (!L && Time - Brought > .4) { if (Living.Num() < Crowd.Living + 3) L = &Living.AddDefaulted_GetRef(); else { L = Living.FindByPredicate([](const FLive& Q) { return Q.Fan == INDEX_NONE; }); if (L) Leave(*L); } } if (!L) continue; L->Fan = K; L->Pose = F.Now; L->Since = 9; }
		if (!L->Body || L->Body->Soon())
		{
			if (!L->Body) { if (L->bTried || Time - Brought < .4) continue; Brought = Time; L->bTried = true; L->Who = F.Who; L->Body = MakeUnique<FRidePerson>(); } if (!L->Body->Bring(World, Ride::Watcher(L->Who), 60 + L->Who)) { bNoBody |= !L->Body->Soon(); continue; } // one after the other: a new person costs a moment
			if (UStaticMesh* M = Caps[F.Who]) { UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(Mine.Get()); C->SetupAttachment(Mine->GetRootComponent()); C->SetMobility(EComponentMobility::Movable); C->SetUsingAbsoluteLocation(true); C->SetUsingAbsoluteRotation(true); C->SetUsingAbsoluteScale(true); C->SetStaticMesh(M); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->RegisterComponent(); L->Cap = C; }
		}
		if (!*L->Body) continue; const Ride::Vec To = Ride::FromUnreal(Eye) - F.At; const double Cs = FMath::Cos(F.Yaw), Sn = FMath::Sin(F.Yaw); Ride::Vec Look{(To.X * Cs - To.Z * Sn) * .4, .5, FMath::Min(-3., To.X * Sn + To.Z * Cs)}; // they look at whoever comes by
		Ride::Poser P(*L->Body->Rest()); if (L->Pose != F.Now) { L->Pose = F.Now; L->Since = 0; } L->Since += Dt; Ride::PoseWatching(P, F.Now, F.Who * 1.7 + Time, true, Look); if (L->Since < .55) { const double T = L->Since / .55; Ride::Mingle(P, L->Was, T); } else L->Was = P.S;
		Ride::Frame3 B; B.At = Crowd.Place(F); B.Right = {Cs, 0, -Sn}; B.Up = {0, 1, 0}; B.Out = {Sn, 0, Cs}; L->Body->Show(true); L->Body->Move(P, B); if (L->Cap) { L->Cap->SetVisibility(true); L->Cap->SetWorldTransform(L->Body->HeadNow()); } Put(K);
	}
}
