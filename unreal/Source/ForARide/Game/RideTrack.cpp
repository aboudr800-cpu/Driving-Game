#include "Game/RideTrack.h"
#include <algorithm>
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/TextureRenderTarget2D.h"
#include "EngineUtils.h"
#include "Game/RideMood.h"
#include "Game/RidePaint.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/DateTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Net/Party.h"

void FRideTrack::AddReferencedObjects(FReferenceCollector& C) { C.AddReferencedObject(Lamps); for (FBoard& B : Boards) { C.AddReferencedObject(B.Skin); C.AddReferencedObject(B.Onto); } }
void FRideTrack::Open(AActor* Owner, const Ride::RideMap& Map)
{
	Mine = Owner; File = FPaths::ProjectSavedDir() / TEXT("Times.txt"); if (FString Was; FFileHelper::LoadFileToString(Was, *File)) Board.Read(TCHAR_TO_UTF8(*Was)); Saved = Board.Changes; Today = int32(FDateTime::UtcNow().ToUnixTimestamp() / 86400); if (!Map.DragLine()) return;
	Day = MakeUnique<Ride::TrackDay>(Map); Day->Tell = [this](Ride::Records::Of What, const Ride::Best& B) { News.emplace_back(What, B); };
	// What stands in the level and is alive: the boards, whose screens are painted here, and the tree. tools/unreal/unreal_park.py has given each its tag.
	for (TActorIterator<AActor> It(Owner->GetWorld()); It; ++It) if (It->ActorHasTag(TEXT("RideNight"))) Masts.Add(*It);
	for (TActorIterator<AStaticMeshActor> It(Owner->GetWorld()); It; ++It)
	{
		const bool bAll = It->ActorHasTag(TEXT("ParkHoarding")), bLeft = It->ActorHasTag(TEXT("ParkBoard0")), bRight = It->ActorHasTag(TEXT("ParkBoard1")); UStaticMeshComponent* const C = It->GetStaticMeshComponent(); if (!C) continue;
		if (bAll || bLeft || bRight) { const int32 Slot = C->GetMaterialIndex(TEXT("Screen")); if (Slot == INDEX_NONE) continue; FBoard B; B.Lane = bAll ? -1 : bRight; B.Onto = NewObject<UTextureRenderTarget2D>(); B.Onto->ClearColor = FLinearColor::Black; B.Onto->InitCustomFormat(bAll ? 1920 : 768, bAll ? 1080 : 384, PF_B8G8R8A8, false); B.Skin = C->CreateDynamicMaterialInstance(Slot); if (B.Skin) B.Skin->SetTextureParameterValue(TEXT("Picture"), B.Onto); Boards.Add(B); }
		if (!It->ActorHasTag(TEXT("ParkTree")) || Lamps) continue; UStaticMesh* const M = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/World/Park/SM_Lens.SM_Lens"), nullptr, LOAD_NoWarn | LOAD_Quiet); if (!M) continue;
		Lamps = NewObject<UInstancedStaticMeshComponent>(Owner); Lamps->SetupAttachment(Owner->GetRootComponent()); Lamps->SetMobility(EComponentMobility::Movable); Lamps->SetUsingAbsoluteLocation(true); Lamps->SetUsingAbsoluteRotation(true); Lamps->SetUsingAbsoluteScale(true); Lamps->SetStaticMesh(M); Lamps->SetCollisionEnabled(ECollisionEnabled::NoCollision); Lamps->SetCastShadow(false); Lamps->SetNumCustomDataFloats(3); Lamps->RegisterComponent();
		const FTransform At = It->GetActorTransform(); TArray<FTransform> All; for (int32 K = 0; K < Ride::TreeLamps; K++) { const Ride::TreeLamp L = Ride::LampOf(K); All.Add(FTransform(FQuat::Identity, FVector(-Ride::TreeFace, L.Y, L.Z) * 100, FVector(L.R)) * At); } Lamps->AddInstances(All, false, true);
	}
}
void FRideTrack::Close() { if (Board.Changes != Saved) FFileHelper::SaveStringToFile(FString(UTF8_TO_TCHAR(Board.Text().c_str())), *File, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM); Saved = Board.Changes; if (Lamps) Lamps->DestroyComponent(); Lamps = nullptr; Boards.Reset(); Masts.Reset(); bNight = true; Day.Reset(); Room_ = nullptr; Told.clear(); Mine = nullptr; }

void FRideTrack::Show(Ride::Party* Room, bool bKm)
{
	// Friends: whoever is new in the room is sent the whole board and asked for theirs; after that only what is new.
	if (Room && (Room != Room_ || !Room->OnTimes)) { Told.clear(); Room->OnTimes = [this, Room](Ride::Friend& F, std::span<const uint8_t> What) { if (const auto H = Board.Hear(What); H && H->bAsks) for (const auto& Piece : Board.Pack(false)) Room->SayRace(Piece, F.Id); }; } Room_ = Room;
	if (Room) for (const auto& F : Room->All()) if (F->bKnown && std::find(Told.begin(), Told.end(), F->Id) == Told.end()) { Told.push_back(F->Id); for (const auto& Piece : Board.Pack(true)) Room->SayRace(Piece, F->Id); }
	for (const auto& [What, B] : News) if (Room) Room->SayRace(Ride::Records::Pack(What, B)); News.clear();
	if (Board.Changes != Saved) { Saved = Board.Changes; FFileHelper::SaveStringToFile(FString(UTF8_TO_TCHAR(Board.Text().c_str())), *File, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM); }
	if (!Day) return; const float Dark = FMath::Clamp(float(RideMood::Dark()), 0.f, 1.f);
	if (const bool bDark = Dark > (bNight ? .30f : .36f); bDark != bNight) { bNight = bDark; for (const TWeakObjectPtr<AActor>& M : Masts) if (AActor* A = M.Get()) A->SetActorHiddenInGame(!bDark); }
	if (Lamps) if (const auto Now = Ride::TreeLit(Day->Run.get(), Day->Lane); !bLit || Now != Lit) { bLit = true; Lit = Now; for (int32 K = 0; K < Ride::TreeLamps; K++) for (int32 I = 0; I < 3; I++) Lamps->SetCustomDataValue(K, I, Lit[size_t(K)][size_t(I)], false); Lamps->MarkRenderStateDirty(); }
	for (FBoard& B : Boards)
	{
		if (!B.Skin || !B.Onto) continue; const bool bRuns = B.Lane >= 0 && Day->Run && Day->Lane == B.Lane && Day->Run->Lanes[0].Slip.bDone; const uint32 Of = (B.Lane < 0 ? Board.Changes * 2 : bRuns ? 2u + uint32(Day->Run->Lanes[0].Slip.Time * 1000) * 2 : 0u) + (bKm ? 1u : 0u); B.Skin->SetScalarParameterValue(TEXT("Bright"), FMath::Lerp(1.f, .12f, Dark)); if (Of == B.Of) continue; B.Of = Of;
		Sheet.Clear(B.Onto->SizeX, B.Onto->SizeY, 1); if (B.Lane < 0) Ride::TrackView::Hoarding(Sheet, Board, bKm); else Ride::TrackView::Timing(Sheet, bRuns ? &Day->Run->Lanes[0].Slip : nullptr, bKm); Sheet.Finish(); RidePaint(Mine.Get(), B.Onto, Sheet, [](int32) -> UTexture* { return nullptr; });
	}
}
void FRideTrack::Draw(Ride::Sheet& S, bool bKm, double Seconds) { if (Day) View.Draw(S, *Day, Board, Who, bKm, Seconds); }
