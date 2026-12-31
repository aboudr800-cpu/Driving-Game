#include "Game/RideTrack.h"
#include <algorithm>
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/TextureRenderTarget2D.h"
#include "EngineUtils.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"
#include "Game/RideCar.h"
#include "Game/RideMood.h"
#include "Game/RidePaint.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/DateTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Net/Party.h"
#include "Sound/RideSound.h"

void FRideTrack::AddReferencedObjects(FReferenceCollector& C) { C.AddReferencedObject(Lamps); C.AddReferencedObject(Reds); for (FOther& O : Others) C.AddReferencedObject(O.Car); for (FBoard& B : Boards) { C.AddReferencedObject(B.Skin); C.AddReferencedObject(B.Onto); } }
void FRideTrack::Open(AActor* Owner, const Ride::RideMap& Map)
{
	Mine = Owner; File = FPaths::ProjectSavedDir() / TEXT("Times.txt"); if (FString Was; FFileHelper::LoadFileToString(Was, *File)) Board.Read(TCHAR_TO_UTF8(*Was)); Saved = Board.Changes; Today = int32(FDateTime::UtcNow().ToUnixTimestamp() / 86400); if (!Map.DragLine()) return;
	Stands.Open(Owner, Map.Mixed() ? Ride::Vec{12992, 20, -960} : Ride::Vec()); /* on the big map the park lies elsewhere: tools/world/ride.py */ Day = MakeUnique<Ride::TrackDay>(Map); Races = MakeUnique<Ride::Meet>(Map, *Day, uint32(FMath::Rand()) * 32768u + uint32(FMath::Rand())); Day->Tell = [this](Ride::Records::Of What, const Ride::Best& B) { News.emplace_back(What, B); };
	// What stands in the level and is alive: the boards, whose screens are painted here, and the tree. tools/unreal/unreal_park.py has given each its tag.
	for (TActorIterator<AActor> It(Owner->GetWorld()); It; ++It) if (It->ActorHasTag(TEXT("RideNight"))) Masts.Add(*It);
	for (TActorIterator<AStaticMeshActor> It(Owner->GetWorld()); It; ++It)
	{
		const bool bAll = It->ActorHasTag(TEXT("ParkHoarding")), bLeft = It->ActorHasTag(TEXT("ParkBoard0")), bRight = It->ActorHasTag(TEXT("ParkBoard1")); UStaticMeshComponent* const C = It->GetStaticMeshComponent(); if (!C) continue;
		if (bAll || bLeft || bRight) { const int32 Slot = C->GetMaterialIndex(TEXT("Screen")); if (Slot == INDEX_NONE) continue; FBoard B; B.Lane = bAll ? -1 : bRight; B.Onto = NewObject<UTextureRenderTarget2D>(); B.Onto->ClearColor = FLinearColor::Black; B.Onto->InitCustomFormat(bAll ? 1920 : 768, bAll ? 1080 : 384, PF_B8G8R8A8, false); B.Skin = C->CreateDynamicMaterialInstance(Slot); if (B.Skin) B.Skin->SetTextureParameterValue(TEXT("Picture"), B.Onto); Boards.Add(B); }
		const bool bGantry = It->ActorHasTag(TEXT("ParkGantry")); if (!(bGantry ? !Reds : It->ActorHasTag(TEXT("ParkTree")) && !Lamps)) continue; UStaticMesh* const M = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/World/Park/SM_Lens.SM_Lens"), nullptr, LOAD_NoWarn | LOAD_Quiet); if (!M) continue;
		UInstancedStaticMeshComponent* const L = NewObject<UInstancedStaticMeshComponent>(Owner); L->SetupAttachment(Owner->GetRootComponent()); L->SetMobility(EComponentMobility::Movable); L->SetUsingAbsoluteLocation(true); L->SetUsingAbsoluteRotation(true); L->SetUsingAbsoluteScale(true); L->SetStaticMesh(M); L->SetCollisionEnabled(ECollisionEnabled::NoCollision); L->SetCastShadow(false); L->SetNumCustomDataFloats(3); L->RegisterComponent();
		const FTransform At = It->GetActorTransform(); TArray<FTransform> All; if (bGantry) for (int32 K = 0; K < 10; K++) All.Add(FTransform(FQuat(FVector::UpVector, -UE_DOUBLE_PI / 2), FVector((K / 2 - 2) * .75, .21, 6.15 + (K % 2 ? .3 : -.3)) * 100, FVector(.138)) * At); /* as in park_parts.py, gantry */ else for (int32 K = 0; K < Ride::TreeLamps; K++) { const Ride::TreeLamp Q = Ride::LampOf(K); All.Add(FTransform(FQuat::Identity, FVector(-Ride::TreeFace, Q.Y, Q.Z) * 100, FVector(Q.R)) * At); } L->AddInstances(All, false, true); (bGantry ? Reds : Lamps) = L;
	}
}
void FRideTrack::Close() { Stands.Close(); News_ = 1e9; if (Board.Changes != Saved) FFileHelper::SaveStringToFile(FString(UTF8_TO_TCHAR(Board.Text().c_str())), *File, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM); Saved = Board.Changes; if (Lamps) Lamps->DestroyComponent(); Lamps = nullptr; if (Reds) Reds->DestroyComponent(); Reds = nullptr; RedsLit = -1; for (FOther& O : Others) Drop(O); Others.Reset(); Races.Reset(); Boards.Reset(); Masts.Reset(); bNight = true; Day.Reset(); Room_ = nullptr; Told.clear(); Mine = nullptr; }

// What the crowd gets to see: every car that races or goes by, the end of a run or a lap, and whoever wins.
void FRideTrack::Watch()
{
	UWorld* const World = Mine.IsValid() ? Mine->GetWorld() : nullptr; const APlayerController* const P = World ? World->GetFirstPlayerController() : nullptr; if (!P || !P->PlayerCameraManager || !Races) return; std::vector<Ride::Stands::Car> Cars; if (Races->Car) Cars.push_back({Races->Car->Pos, Races->Car->Vel.Length()}); for (const auto* R : Races->Shown()) if (R->Car) Cars.push_back({R->Car->Pos, R->Car->Vel.Length()});
	if (Races->Car) { const auto& L = Day->Latest; if (L.Age < News_ && L.Age < 2) Stands.Crowd.Cheer(Races->Car->Pos, 260, L.Place == 1 ? 1 : L.bOwn ? .75 : .4, .4); News_ = L.Age; const auto Now = Races->Now(); if (Now != Stage_ && (Now == Ride::Meet::Stage::Result || Now == Ride::Meet::Stage::Board)) Stands.Crowd.Cheer(Races->Car->Pos, 320, 1, .3); Stage_ = Now; }
	Stands.Show(double(World->GetDeltaSeconds()), P->PlayerCameraManager->GetCameraLocation(), Cars);
}

void FRideTrack::Show(Ride::Party* Room, bool bKm)
{
	// Friends: whoever is new in the room is sent the whole board and asked for theirs; after that only what is new.
	if (Room && (Room != Room_ || !Room->OnTimes)) { Told.clear(); Room->OnTimes = [this, Room](Ride::Friend& F, std::span<const uint8_t> What) { if (const auto H = Board.Hear(What); H && H->bAsks) for (const auto& Piece : Board.Pack(false)) Room->SayRace(Piece, F.Id); }; } Room_ = Room;
	if (Room) for (const auto& F : Room->All()) if (F->bKnown && std::find(Told.begin(), Told.end(), F->Id) == Told.end()) { Told.push_back(F->Id); for (const auto& Piece : Board.Pack(true)) Room->SayRace(Piece, F->Id); }
	for (const auto& [What, B] : News) if (Room) Room->SayRace(Ride::Records::Pack(What, B)); News.clear();
	if (Board.Changes != Saved) { Saved = Board.Changes; FFileHelper::SaveStringToFile(FString(UTF8_TO_TCHAR(Board.Text().c_str())), *File, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM); }
	if (Races) Races->Enter(Room); if (!Day) return; Watch(); const float Dark = FMath::Clamp(float(RideMood::Dark()), 0.f, 1.f);
	if (const bool bDark = Dark > (bNight ? .30f : .36f); bDark != bNight) { bNight = bDark; for (const TWeakObjectPtr<AActor>& M : Masts) if (AActor* A = M.Get()) A->SetActorHiddenInGame(!bDark); }
	if (Lamps) if (const auto Now = Ride::TreeLit(Day->Run.get(), Day->Lane, Day->Run && Day->Run->Lanes[1].bIn); !bLit || Now != Lit) { bLit = true; Lit = Now; for (int32 K = 0; K < Ride::TreeLamps; K++) for (int32 I = 0; I < 3; I++) Lamps->SetCustomDataValue(K, I, Lit[size_t(K)][size_t(I)], false); Lamps->MarkRenderStateDirty(); }
	if (const int32 Now = Races ? Races->Lights : 0; Reds && Now != RedsLit) { RedsLit = Now; for (int32 K = 0; K < 10; K++) for (int32 I = 0; I < 3; I++) Reds->SetCustomDataValue(K, I, K / 2 < Now && I == 0 ? 1.f : 0.f, false); Reds->MarkRenderStateDirty(); }
	for (FBoard& B : Boards)
	{
		if (!B.Skin || !B.Onto) continue; const Ride::DragRace::Lane* const Run = B.Lane >= 0 && Day->Run ? &Day->Run->Lanes[Day->Lane == B.Lane ? 0 : 1] : nullptr; const bool bRuns = Run && Run->bIn && Run->Slip.bDone; /* each lane its own board */ const uint32 Of = (B.Lane < 0 ? Board.Changes * 2 : bRuns ? 2u + uint32(Run->Slip.Time * 1000) * 2 : 0u) + (bKm ? 1u : 0u); B.Skin->SetScalarParameterValue(TEXT("Bright"), FMath::Lerp(1.f, .12f, Dark)); if (Of == B.Of) continue; B.Of = Of;
		Sheet.Clear(B.Onto->SizeX, B.Onto->SizeY, 1); if (B.Lane < 0) Ride::TrackView::Hoarding(Sheet, Board, bKm); else Ride::TrackView::Timing(Sheet, bRuns ? &Run->Slip : nullptr, bKm); Sheet.Finish(); RidePaint(Mine.Get(), B.Onto, Sheet, [](int32) -> UTexture* { return nullptr; });
	}
}
void FRideTrack::Draw(Ride::Sheet& S, bool bKm, double Seconds, URideSound* Ears)
{
	if (!Day) return; const Ride::RaceWords W = Races ? Races->Says(Yes, Else, !bKm) : Ride::RaceWords(); View.Draw(S, *Day, Board, Who, bKm, Seconds, W.Any()); if (!Races) return; Words.Draw(S, W, Races->Dark, Seconds); const int Now = FMath::Max(Words.Beep, Races->Beep); Words.Beep = Races->Beep = 0; if (Now && Ears) if (const TSharedPtr<Ride::StepSound> Steps = Ears->Steps()) for (int K = 0; K < Now; K++) Steps->Tell(Ride::Little::Beep);
}

// ---- the others' cars: each is drawn, heard and lit as a friend's is, only that nobody is behind it but Race/Meet
void FRideTrack::Drop(FOther& O) { if (O.Car) { O.Car->LetGo(); O.Car->Destroy(); } O.Car = nullptr; O.Person.Reset(); O.As.Reset(); }
void FRideTrack::Riders(double Between, float Seconds, const FVector& Eye, const FVector& Right, URideSound* Ears)
{
	UWorld* const World = Mine.IsValid() ? Mine->GetWorld() : nullptr; if (!Races || !World) return; const std::vector<Ride::Meet::Rider*> All = Races->Shown(); /* also those that a friend's computer drives */ const auto In = [&All](uint32 Nr) { return std::any_of(All.begin(), All.end(), [Nr](const Ride::Meet::Rider* R) { return R->Nr == Nr; }); };
	for (int32 K = Others.Num(); K-- > 0;) if (!In(Others[K].Nr)) { Drop(Others[K]); Others.RemoveAt(K); }
	bool bMade = false; const float Dark = FMath::Clamp(float(RideMood::Dark()), 0.f, 1.f); for (const Ride::Meet::Rider* const R : All)
	{
		int32 At = Others.IndexOfByPredicate([R](const FOther& O) { return O.Nr == R->Nr; });
		if (At == INDEX_NONE)
		{
			if (bMade) continue; bMade = true; /* one in each picture: a car is a lot to load at once */ At = Others.AddDefaulted(); FOther& N = Others[At]; N.Nr = R->Nr; N.As = MakeUnique<Ride::Friend>(); N.As->Name = R->Who.Name; N.As->Wears = Ride::WornText(R->Who.Wears); N.As->Nr = 100 + int(R->Nr % 100); N.As->bKnown = N.As->bHere = true;
			int32 Seen = 0; for (const FOther& O : Others) Seen += O.bPerson; const Ride::Vec To = R->Car->Pos - (Races->Car ? Races->Car->Pos : R->Car->Pos); N.bPerson = Seen < 3 && To.Length() < 60; // those one stands next to have somebody at the wheel
			N.Car = World->SpawnActorDeferred<ARideCar>(ARideCar::StaticClass(), FTransform::Identity, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn); if (N.Car) { N.Car->bGhost = true; N.Car->AutoPossessPlayer = EAutoReceiveInput::Disabled; { const ARideCar* const Me = Cast<ARideCar>(Mine.Get()); N.Car->MapName = Me ? Me->MapName : FString(TEXT("Racepark")); } /* the same map as everybody's: another one would be loaded in its place */ N.Car->FinishSpawning(FTransform::Identity); }
		}
		FOther& O = Others[At]; if (!O.Car) continue; O.As->Last.bBrake = R->bBrakes; O.As->Last.bChute = R->Chute.Out() && R->Chute.Now != Ride::Parachute::Is::Falling; O.As->Last.bLights = Dark > .3f; O.Car->Follow_(R->Car.get(), *O.As, O.bNew, Between, Seconds, Eye, Right, Ears);
		if (O.bPerson) { if (!O.Person || O.Person->Soon()) { if (!O.Person) O.Person = MakeUnique<FRidePerson>(); O.Person->Bring(World, R->Who.Wears.Me, O.As->Nr); } if (*O.Person) { if ((O.Car->GetActorLocation() - Eye).Size() < 6000) O.Car->AtWheel(*O.Person, O.Holds, Seconds, false); else O.Person->Show(false); } } O.bNew = false;
	}
}
void FRideTrack::Cars(TArray<FRideEffectCar>& Out) const { for (const FOther& O : Others) if (O.Car && O.Car->Spec() && !O.Car->IsHidden()) Out.Add(O.Car->Effect(500000 + O.Nr)); }
