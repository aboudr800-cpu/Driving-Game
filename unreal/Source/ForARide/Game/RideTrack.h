#pragma once
#include "CoreMinimal.h"
#include "Game/RidePerson.h"
#include "Game/RideStands.h"
#include "Net/Party.h"
#include "People/AtWheel.h"
#include "Race/Meet.h"
#include "UI/RaceView.h"
#include "UI/TrackView.h"
#include "UObject/GCObject.h"

class AActor; class ARideCar; class URideSound; struct FRideEffectCar; class UInstancedStaticMeshComponent; class UMaterialInstanceDynamic; class UTextureRenderTarget2D;

// The race park for one player: the lap and strip clocks (Race/Laps), what they show on the screen, the start tree's lamps, the boards that stand there, the file the fastest times are kept in, and friends' times. On other maps it only keeps the board, for the menu's page Times. RideCar owns one.
class FRideTrack : public FGCObject
{
public:
	void Open(AActor* Owner, const Ride::RideMap& Map); void Close(); Ride::Records Board; TUniquePtr<Ride::TrackDay> Day; std::string Who = "You"; // Day: only at the park
	void Step(double Dt, const Ride::CarPhysics& Car) { if (Races) { Races->Car = const_cast<Ride::CarPhysics*>(&Car); Races->Before(); } if (Day) Day->Step(Dt, Car, Board, Who, Today); if (Races) Races->Step(Dt); } void Changed() { if (Races) { Races->Quit("Another car: that race is off"); Races->Car = nullptr; } if (Day) Day->Changed(); } // Step: after every step of the car; Changed: another car, or this one built otherwise
	// Races against whoever is there (Race/Meet). Free: whether the player could race now, and what is in their pockets; Riders: puts the others' cars where they are in this picture, with their sound; Cars: for what they leave on the road and in the air.
	TUniquePtr<Ride::Meet> Races; void Free(bool bFree, double Cash) { if (Races) { Races->bFree = bFree; Races->Cash = Cash; } } bool Held() const { return Races && Races->Held(); } void Riders(double Between, float Seconds, const FVector& Eye, const FVector& Right, URideSound* Ears); void Cars(TArray<FRideEffectCar>& Out) const; std::string Yes, Else; // the names of the two keys
	void Show(Ride::Party* Room, bool bKm); void Draw(Ride::Sheet& S, bool bKm, double Seconds, URideSound* Ears); // Show: once a picture, lamps, boards, friends and the file
	virtual void AddReferencedObjects(FReferenceCollector& C) override; virtual FString GetReferencerName() const override { return TEXT("FRideTrack"); }

private:
	FRideStands Stands; double News_ = 1e9; Ride::Meet::Stage Stage_ = Ride::Meet::Stage::Idle; void Watch(); // the crowd, and what it has cheered for already
	struct FOther { uint32 Nr = 0; TObjectPtr<ARideCar> Car; TUniquePtr<Ride::Friend> As; bool bNew = true, bPerson = false; TUniquePtr<FRidePerson> Person; Ride::AtWheel Holds; }; TArray<FOther> Others; void Drop(FOther& O); Ride::RaceView Words; TObjectPtr<UInstancedStaticMeshComponent> Reds; int32 RedsLit = -1; // the cars of a race, drawn as friends' are; the five lights over the circuit's start
	struct FBoard { TObjectPtr<UMaterialInstanceDynamic> Skin; TObjectPtr<UTextureRenderTarget2D> Onto; int32 Lane = -1; uint32 Of = 0xFFFFFFFF; }; TArray<FBoard> Boards; TObjectPtr<UInstancedStaticMeshComponent> Lamps; TArray<TWeakObjectPtr<AActor>> Masts; bool bNight = true; /* the lights of the masts, which are only on when it is dark */ TWeakObjectPtr<AActor> Mine; Ride::TrackView View; Ride::Sheet Sheet; std::array<std::array<float, 3>, Ride::TreeLamps> Lit{}; bool bLit = false;
	Ride::Party* Room_ = nullptr; std::vector<uint64> Told; std::vector<std::pair<Ride::Records::Of, Ride::Best>> News; uint32 Saved = 0; int32 Today = 0; FString File;
};
