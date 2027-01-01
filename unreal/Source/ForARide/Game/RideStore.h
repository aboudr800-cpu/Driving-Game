#pragma once
#include "RideFall.h"
#include "CoreMinimal.h"
#include "Foot/Habits.h"
#include "Foot/Steps.h"
#include "Shop/Shop.h"
#include "UI/FootView.h"
#include "UObject/GCObject.h"
#include "UObject/StrongObjectPtr.h"
#include <cstdio>
#include <memory>

class AActor; class APlayerController; class UCameraComponent; class UInstancedStaticMeshComponent; class UMaterialInstanceDynamic; class UPointLightComponent; class USkeletalMeshComponent; class UStaticMeshComponent; class URideAnim;

// The gas stations' insides and whatever the player's hands are busy with: beer, a cigarette, a joint, money, the phone. The rules are in Shop/ and Foot/Habits (plain C++); this draws them with the things of tools/unreal/unreal_store.py. RideFoot owns one.
// 1 a beer, 2 a cigarette, 3 a joint, 4 money (again: up the whole arm; again: away). Hold the left mouse button to drink or draw, V throws it away, the wheel goes through what can be bought, F takes or buys.
class FRideStore : public FGCObject
{
public:
	void Open(AActor* Owner, const FString& Map, TSharedPtr<Ride::StepSound> Ears); void Close();
	void Read(const APlayerController& P, bool bPhone, bool bFree); // keys, once a picture. bFree: on foot, or beside somebody
	bool Step(Ride::Walker& Who, bool bUse, bool bPhone, const std::vector<Ride::Vec>& Others, bool bPolice); // with every step of the driving model; true when F was meant for something in here
	void Reach() { if (Habits.Free()) Now.bBeer = true; } // for the beer one has just been given
	void Earn(double Sum) { Habits.Has.Cash = FMath::Max(Habits.Has.Cash + Sum, 0.); Unsaved = FMath::Max(Unsaved, .01); } // money for driving well; kept a few seconds later
	void OpenHands(AActor* Owner); void Theirs(const Ride::Gaze& Eyes, const Ride::Vec& Moving, double Floor, float Seconds, Ride::StepSound* Ears, const FVector* From = nullptr); // From: where it is looked at from. For a friend: only the things in their hands, no shop and no arms; and one picture of it, with Habits following what their computer says
	void Hook(Ride::Walker& Who); // walls and floors to walk on
	// Everything in its place for this picture. Phone: how it lies in the hand, in the eyes' measure, or nothing.
	void Look(const Ride::Gaze& Eyes, const Ride::Frame3* Phone, bool bHide, float Seconds);
	// The player's own person, seen through their own eyes on foot: with their skin, sleeves and shadow. Without one the plain arms of SK_arms do it. Gait: as friends see them; Sideways: how far the phone is turned; bSelf: they take a picture of themselves, so they are in it, head and all. bOwn: they are to be seen now.
	class FRidePerson* Own = nullptr; Ride::Afoot Gait; double Sideways = 0; bool bSelf = false, bOwn = false, bFace = false; Ride::Gaze FaceNow; /* their own face, while something is at its lips and a camera looks at it */
	void Dazed(UCameraComponent* Camera); double Late(double Steer, double Seconds); // what beer and smoke do to the picture, and to hands on a steering wheel
	void Says(Ride::FootState& F) const; const Ride::Gaze* Chair = nullptr; /* where the eyes are on a chair of the casino, for the next step */ Ride::Habits Habits; double Aside = 0; /* cash that lies on a table of the casino: kept with the rest, so that nothing is lost if the game stops there */ bool bTheft = false; // bTheft: the clerk has just called the police; whoever runs them takes it away
	bool Uses() const { return Now.bUse || Now.bDrink || Now.bPuff; } uint8 InHand() const { return Habits.InHand(); }

	virtual void AddReferencedObjects(FReferenceCollector& C) override; virtual FString GetReferencerName() const override { return TEXT("FRideStore"); }

private:
	struct Piece { TObjectPtr<UStaticMeshComponent> C; TObjectPtr<UMaterialInstanceDynamic> M; };
	void Things(AActor* Owner); Piece Make(const TCHAR* Mesh, const TCHAR* Alive = nullptr); static void Put(const Piece& P, bool bOn, const Ride::Frame3& F = {}, const Ride::Vec& Off = {}, const FVector& Size = FVector::OneVector, double Tilt = 0); // Off: along the thing's Right, Up and Out; Tilt: about its Out
	UInstancedStaticMeshComponent* Many(const FString& Mesh, int32 Numbers = 0); void Bring(int32 Nr); void Welcome(int32 K); void Show(float Seconds); void Leave(); void Bottles(); void Folks(float Seconds); void Hands(const Ride::Gaze& Eyes, const Ride::Frame3* Phone, bool bHide); bool Mine_(const Ride::Gaze& Eyes, const Ride::HandGoal& Left, const Ride::HandGoal& Right, bool bHide); void Air(const Ride::Gaze& Eyes); void Save();
	TWeakObjectPtr<AActor> Mine; TSharedPtr<Ride::StepSound> Ears_; std::vector<std::unique_ptr<Ride::Shop>> All; int32 Here = -1; Ride::Shop* Shop() const { return Here >= 0 ? All[size_t(Here)].get() : nullptr; }
public: bool Within(const Ride::Vec& Eye, FRideRoof& R) const { const Ride::Shop* const S = Shop(); if (!S || !S->Inside(Eye)) return false; const double H = S->Place.Half; R = FRideRoof::Of([S](const Ride::Vec& P) { return S->ToWorld(P); }, {-4.9, -H, -.5}, {4.1, H, 3.7}, .75); return true; } private:

	TArray<TStrongObjectPtr<UObject>> Ready; // what the shops are made of, kept in memory
	TArray<TObjectPtr<class URectLightComponent>> Tubes; // the light under the ceiling of the shop that is near
	TMap<FString, TArray<FTransform>> Goods[2]; // by product, in the shop's own measure: the whole shop, the small one
	Piece Bottle[6], Beer, Drink, Cap[3], Smoke[2], Ash, Glow, Pack, PackOne, Lighter[4], Flame; TObjectPtr<UPointLightComponent> Fire, Coal; TObjectPtr<USkeletalMeshComponent> Arms; TObjectPtr<URideAnim> ArmsMove;
	TArray<Piece> Leaves, Coolers; TArray<TObjectPtr<UInstancedStaticMeshComponent>> Shelves; TObjectPtr<UInstancedStaticMeshComponent> Cold[3], Notes[15], Puffs; TArray<FTransform> NotesWere[15]; struct Stands_ { Piece Bottle[6], Beer, Drink, Smoke[2], Ash, Glow, Butt[6]; bool bMade = false; } Set; /* what stands before one on a table */ void Table(bool bOn); static TArray<Piece*> SetOf(Stands_& S); TArray<Piece> Lies; std::array<int, 3> Stood{-1, -1, -1};
	struct Person { TObjectPtr<AActor> Actor; TObjectPtr<URideAnim> Move; TObjectPtr<USkeletalMeshComponent> Body; }; Person People[2]; bool bMissed = false; uint64 Drawn = 0;
	Ride::HabitInput Now; int Pick = 0; bool bDazed = false; double Time = 0, Unsaved = 0, Slow = 0, Chill = 0, Reminds = 0; int HadPaid = -1; FString Kept; struct Spoken { FString Who, What; double Left; }; TArray<Spoken> Talk;
};
