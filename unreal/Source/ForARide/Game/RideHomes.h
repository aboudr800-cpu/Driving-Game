#pragma once
#include "RideFall.h"
#include "CoreMinimal.h"
#include <memory>
#include <vector>
#include "Foot/Steps.h"
#include "Foot/Walker.h"
#include "Game/RidePerson.h"
#include "Homes/Dress.h"
#include "Homes/Neighbors.h"
#include "UObject/GCObject.h"

class AActor; class APlayerController; class UPostProcessComponent; struct FPostProcessSettings; class ARideCar; class UInstancedStaticMeshComponent; class ULocalLightComponent; class UMaterialInstanceDynamic; class UMaterialInterface; class UStaticMesh; class UStaticMeshComponent; struct FStreamableHandle;

// The houses for one player. What stands where, who lives there and what they may do is Homes/ (plain C++); this gives it the keys, puts the models of tools/unreal/unreal_homes.py on the lots, moves doors, lifts and fish, and lets the lamps burn. RideCar owns one; on a map without lots it does nothing.
// A house far away is its bare self; close by everything is put in, a piece with every picture, so that nothing stutters. The cars in a garage are ARideCar as on the casino's stage, the nearest ones only.
class FRideHomes : public FGCObject
{
public:
	void Adapt(const FVector& Eye, float Seconds); void Shot(FPostProcessSettings& P) const; // as in Game/RideCasino: the eye gets used to the rooms; Adapt once a picture, Shot for a photograph taken in one
	void Open(AActor* Owner, const FString& Map, Ride::Homes::Estate& Mine, TSharedPtr<Ride::StepSound> Ears); void Close(); void Hook(Ride::Walker& Who); const Ride::BuiltHere* Ground() const { return Here ? Here.get() : nullptr; }
	bool Within(const Ride::Vec& Eye, FRideRoof& R) const { if (!Here) return false; for (const auto& S : Here->All) if (S->Far(Eye.X, Eye.Z) < S->Round) if (const auto* const A = S->RoomAt(Eye)) { const Ride::Homes::Site* const At = S.get(); R = FRideRoof::Of([At](const Ride::Vec& P) { return At->ToWorld(P); }, {A->X0 - .25, A->Y - .5, A->Z0 - .25}, {A->X1 + .25, A->Y + 3.4, A->Z1 + .25}, .8); return true; } return false; }
	Ride::Homes::Neighbors* Rules() { return Next.get(); } void Room(Ride::Party* Now);
	void Read(const APlayerController& P, const Ride::Walker& Who, bool bBusy); bool Takes() const { return Near.What != Ride::Homes::Site::Does::None && !bHeld; } // once a picture; Takes: F is for the house and for nothing else
	void Step(double Dt, double Clock, Ride::Walker& Who, Ride::CarPhysics& Car, const std::vector<Ride::Homes::Neighbors::Person>& Friends); // with every step of the driving model
	void Show(double Clock, float Seconds, const FVector& Eye); std::string Says() const, Also() const; // Says: what F does here; Also: what E does
	TFunction<void(const std::string& Car, bool bHigh)> Work; bool Bench(FTransform& At, FVector& Wheel) const; double Free(const FVector& From, const FVector& To); void Leave(); bool Lift(const std::string& Car, bool& bHigh); bool AtShop(const Ride::Vec& P) const; uint32 Taken(const std::vector<Ride::Vec>& Cars) const; bool Shows(const std::string& Car) const; /* Lift: the bench is where this car stands in the player's own shop; bHigh: one is under it; AtShop: in or before that shop; Taken: as Site::Taken, for it; Shows: this car can be seen in there */ // Work: the player wants to paint and tune this car; Bench: the ground it stands on and where a front wheel is, false once it is gone; Free: how much of the way to the camera is free. Cars that would stand before the picture are put out of sight until Leave
	bool Booth(Ride::PeerId Of, Ride::Vec& At, bool& bIn, const FVector& Eye) const; double Beat = 0; TFunction<double(Ride::PeerId)> Bass; // where the music of somebody's party comes from, and whether one hears it in there oneself; Beat: how deep it is just now, 0 to 1
	TFunction<TPair<FString, int32>(const std::string& Car)> Card; // a car's name, and its number among all cars
	virtual void AddReferencedObjects(FReferenceCollector& C) override; virtual FString GetReferencerName() const override { return TEXT("FRideHomes"); }

private:
	using Site = Ride::Homes::Site; static constexpr int32 PartsOf = int32(Ride::Homes::Part::Count) + 2; // every part one can choose, then the bare house, then what stands with the cars
	struct FLamp { TWeakObjectPtr<ULocalLightComponent> C; Ride::Homes::Bulb Is; }; struct FPart { FString Key; TArray<TWeakObjectPtr<UInstancedStaticMeshComponent>> Meshes; TArray<FLamp> Lamps; }; struct FShoal { TWeakObjectPtr<UInstancedStaticMeshComponent> C; std::vector<Ride::Homes::Thing> Fish; int First = 0; };
	struct FHouse { Site* Is = nullptr; TWeakObjectPtr<AActor> Root; FPart Parts[PartsOf]; TArray<TWeakObjectPtr<UStaticMeshComponent>> Moves; FString MovesKey; TArray<FShoal> Shoals; bool bNear = false, bLit = false; TMap<FString, TWeakObjectPtr<ARideCar>> Cars; TMap<FString, FString> Wears; struct FGuest { TUniquePtr<FRidePerson> Body; bool bTried = false; double Turns = 0; uint32 Seed = 0; }; TArray<FGuest> Folk; TWeakObjectPtr<UInstancedStaticMeshComponent> Drinks; bool bWash = false; }; void Folk(FHouse& H, double Clock, const FVector& Eye); void Wash(FHouse& H, double Clock); double Brought = 0; Site::Offer Extra; TArray<FHouse> Houses;
	bool Refresh(FHouse& H, int32 Part, bool bWant); void Empty(FHouse& H, int32 Part); void Burn(FHouse& H, const FVector& Eye); void Move(FHouse& H, double Clock, double Far); void Cars(FHouse& H, const FVector& Eye, float Seconds); UStaticMesh* Mesh(const std::string& Name); UMaterialInterface* Skin(const FString& Slot, const Ride::Homes::Look& L, bool bGarage); FString KeyOf(const FHouse& H, int32 Part) const; UInstancedStaticMeshComponent* Many(FHouse& H, const std::string& Name, const std::vector<Ride::Homes::Pose>& At, const Ride::Homes::Look& L, bool bGarage); static FTransform In(const Ride::Homes::Pose& P);
	TMap<FString, TObjectPtr<UStaticMesh>> Models; TMap<FString, TObjectPtr<UMaterialInstanceDynamic>> Glows; TSharedPtr<FStreamableHandle> Loading; bool bLoaded = false; TWeakObjectPtr<AActor> Mine_; TWeakObjectPtr<UPostProcessComponent> Pupil; float Used = 0; static void Limits(FPostProcessSettings& P, float Share); TSharedPtr<Ride::StepSound> Ears_; FString MapOf;
	std::unique_ptr<Ride::Homes::Places> Here; std::unique_ptr<Ride::Homes::Neighbors> Next; Ride::Homes::Parts Parts; Site::Offer Near; Site::Work Mends; Site* Bench_ = nullptr; int32 BenchNr = -1; bool bBenchUnder = false; std::vector<int> Hides; Site* At_ = nullptr; Site* Shop() const; bool bUse = false, bHeld = false; double SinceCar = 0; uint32 Picture = 0; Ride::Party* Room_ = nullptr;
};
