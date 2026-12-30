#pragma once
#include "CoreMinimal.h"
#include "Race/Laps.h"
#include "UI/TrackView.h"
#include "UObject/GCObject.h"

namespace Ride { class Party; }
class AActor; class UInstancedStaticMeshComponent; class UMaterialInstanceDynamic; class UTextureRenderTarget2D;

// The race park for one player: the lap and strip clocks (Race/Laps), what they show on the screen, the start tree's lamps, the boards that stand there, the file the fastest times are kept in, and friends' times. On other maps it only keeps the board, for the menu's page Times. RideCar owns one.
class FRideTrack : public FGCObject
{
public:
	void Open(AActor* Owner, const Ride::RideMap& Map); void Close(); Ride::Records Board; TUniquePtr<Ride::TrackDay> Day; std::string Who = "You"; // Day: only at the park
	void Step(double Dt, const Ride::CarPhysics& Car) { if (Day) Day->Step(Dt, Car, Board, Who, Today); } void Changed() { if (Day) Day->Changed(); } // Step: after every step of the car; Changed: another car, or this one built otherwise
	void Show(Ride::Party* Room, bool bKm); void Draw(Ride::Sheet& S, bool bKm, double Seconds); // Show: once a picture, lamps, boards, friends and the file
	virtual void AddReferencedObjects(FReferenceCollector& C) override; virtual FString GetReferencerName() const override { return TEXT("FRideTrack"); }

private:
	struct FBoard { TObjectPtr<UMaterialInstanceDynamic> Skin; TObjectPtr<UTextureRenderTarget2D> Onto; int32 Lane = -1; uint32 Of = 0xFFFFFFFF; }; TArray<FBoard> Boards; TObjectPtr<UInstancedStaticMeshComponent> Lamps; TArray<TWeakObjectPtr<AActor>> Masts; bool bNight = true; /* the lights of the masts, which are only on when it is dark */ TWeakObjectPtr<AActor> Mine; Ride::TrackView View; Ride::Sheet Sheet; std::array<std::array<float, 3>, Ride::TreeLamps> Lit{}; bool bLit = false;
	Ride::Party* Room_ = nullptr; std::vector<uint64> Told; std::vector<std::pair<Ride::Records::Of, Ride::Best>> News; uint32 Saved = 0; int32 Today = 0; FString File;
};
