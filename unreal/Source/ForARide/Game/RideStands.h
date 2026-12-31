#pragma once
#include "CoreMinimal.h"
#include "Game/RidePerson.h"
#include "Race/Stands.h"
#include "UObject/GCObject.h"

class AActor; class UInstancedStaticMeshComponent; class UStaticMesh; class UStaticMeshComponent;

// The crowd of the race park: thousands as models (World/RideCrowd has made them), the nearest few as living bodies. Race/Stands says who does what. Nobody is there as long as no models have been made. RideTrack owns one.
class FRideStands : public FGCObject
{
public:
	virtual ~FRideStands() override { Close(); } void Open(AActor* Owner, const Ride::Vec& By); void Close(); void Show(double Dt, const FVector& Eye, const std::vector<Ride::Stands::Car>& Cars); Ride::Stands Crowd;
	virtual void AddReferencedObjects(FReferenceCollector& C) override; virtual FString GetReferencerName() const override { return TEXT("FRideStands"); }

private:
	struct FKind { TObjectPtr<UInstancedStaticMeshComponent> Many; TArray<int32> Free; }; TArray<FKind> Kinds; struct FSpot { int32 Kind = INDEX_NONE, Nr = INDEX_NONE; }; TArray<FSpot> Spots; // Kinds: one of us in one pose; Free: places in it that nobody has; Spots: where each of the crowd is drawn
	struct FLive { int32 Fan = INDEX_NONE, Who = -1; TUniquePtr<FRidePerson> Body; TObjectPtr<UStaticMeshComponent> Cap; Ride::Stance Was; Ride::Watching Pose = Ride::Watching::Sits; double Since = 9; bool bTried = false; }; TArray<FLive> Living; TArray<TObjectPtr<UStaticMesh>> Caps; TWeakObjectPtr<AActor> Mine; double Time = 0, Brought = 0, Pace = 1 / 60., Slow = 0; FVector Seen = FVector::ZeroVector; double Passing = 0; /* how fast the eye goes by, m/s */ bool bNoBody = false;
	int32 KindOf(const Ride::Stands::Fan& F) const { return F.Who * int32(Ride::Watching::Count) + int32(F.Now); } FTransform Stand(const Ride::Stands::Fan& F) const; void Put(int32 Fan); bool Alive(int32 Fan) const; void Leave(FLive& L);
};
