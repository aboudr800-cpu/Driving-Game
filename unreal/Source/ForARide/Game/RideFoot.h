#pragma once
#include "CoreMinimal.h"
#include "Foot/Camera.h"
#include "Foot/Steps.h"
#include "Game/RideCasino.h"
#include "Game/RideHomes.h"
#include "Game/RideStore.h"
#include "UI/FootView.h"
#include "UObject/GCObject.h"

class AActor; class APlayerController; class ARideForest; class ARideTraffic; class UCameraComponent; class URideSound; class USceneCaptureComponent2D; class URectLightComponent; class USpotLightComponent; class UMaterialInstanceDynamic; class UStaticMeshComponent; class UTextureRenderTarget2D; struct FPostProcessSettings;

// Everything the player does outside the car: getting out, walking, the phone, and the big camera of the photo view. The rules are in Foot/ (plain C++); this hands them keys, the ground, a lens and ears. RideCar owns one.
// On foot: W A S D and the mouse, Shift runs, Space climbs over a rail or jumps, C crouches, F gets in and out, or in beside a friend; G opens and shuts the nearest door, [ and ] those of the own car from inside. T: the phone. With it: left mouse button takes the picture, right one brings it close, wheel zooms, Q turns it round, R sideways or upright, Z timer, X light, E looks.
class FRideFoot : public FGCObject
{
public:
	void Open(AActor* Owner, const Ride::RideMap& Map, URideSound* Ears); void Close();
	bool OnFoot() const { return Who && Who->OnFoot(); } bool Walks() const { return OnFoot() && !Who->Riding(); } bool Strolls() const { return Who && Who->HandsFree() && !Who->Riding(); } /* out of the car altogether, its door behind them */ double InSeat(bool bSeatView) const { return Who ? Who->InSeat(bSeatView) : 1; } int DoorSide() const { return Who ? Who->DoorSide() : -1; } void SetCar(const FString& Id) { Doors = Ride::Doors(Ride::DoorsOf(TCHAR_TO_UTF8(*Id))); }
	void Read(const APlayerController& P, float Seconds, bool bMenu); // keys, once a picture
	void Step(const Ride::CarPhysics& Car, const ARideTraffic* Others); // with every step of the driving model
	bool Look(UCameraComponent* Camera, const Ride::CarPhysics& Car, float Seconds); // true when the view is from here and not from the car
	void Photo(const APlayerController& P, UCameraComponent* Camera, const Ride::CarPhysics& Car, const ARideTraffic* Others, float Seconds, bool bFirst); // the big camera, while everything else stands still
	void Draw(Ride::Sheet& S, const Ride::CarPhysics& Car, bool bPhoto, bool bPad, float Seconds); UTextureRenderTarget2D* Live() const { return Seen; }
	FRideStore Store; FRideHomes Homes; std::string Other, Hour, Forecast; bool bOther = false; double Looks() const { return Who ? Who->Yaw : 0; } bool Sits() const { return Casino.Seated() || Store.Habits.Busy(); } /* Other: one more thing that could be done here, for the key E; bOther: it was pressed */ void OpenHomes(AActor* Owner, const FString& Map, Ride::Homes::Estate& Has, URideSound* Ears); void StepHomes(double Clock, Ride::CarPhysics& Car, const std::vector<Ride::Homes::Neighbors::Person>& All) { if (Who) Homes.Step(Ride::StepTime, Clock, *Who, Car, All); } FRideCasino Casino; void ShowCasino(Ride::Party* Room, float Seconds, const FVector& Eye, const FVector& Right) { if (Who) Casino.Show(Room, *Who, Seconds, Eye, Right); } std::vector<Ride::Vec> Others_; bool bPolice = false, bLeave = false; // bLeave: the player wants to get out, by whatever key that is; shops, and what the hands are busy with; where friends stand; whether a police car is about
	Ride::Doors Doors; std::vector<Ride::NearCar> Friends; // the own car's doors, for RideCar to draw; and the cars of friends, once there are any (whoever draws them fills this every picture)
	void Back() { Casino.Off(); if (Who) Who->Sit(); Phone = Ride::Phone(); } // straight into the seat, for a car that is put somewhere else
	double FromCar(const Ride::CarPhysics& Car) const; // metres from the ears to the engine, 0 in the car
	void SetFriends(std::vector<Ride::NearCar> Now); bool PhoneUp() const { return Phone.Up(); } int Rides() const { return Who && Who->OnFoot() && Who->InCar() > 0 && size_t(Who->InCar()) <= Friends.size() ? Friends[size_t(Who->InCar()) - 1].Id : 0; } // friends' cars before every step, in an order that does not change while they are there; and whose car the player is in, or 0
	Ride::Vec Feet() const { return Who ? Who->Pos : Ride::Vec(); } Ride::Afoot Shared() const; // what friends have to know

	virtual void AddReferencedObjects(FReferenceCollector& C) override; virtual FString GetReferencerName() const override { return TEXT("FRideFoot"); }

private:
	void Lens(UCameraComponent* Camera, const Ride::Shot& S, const FPostProcessSettings& Base, double Screen) const; void Take(const Ride::Shot& S, const FString& Car); void Plain(UCameraComponent* Camera); void Held(const Ride::Gaze& G, bool bHide); void Screen_(); Ride::FootState Says(bool bPhoto, bool bPad, const Ride::CarPhysics* Car) const; std::vector<Ride::CarShape> Cars(const Ride::CarPhysics& Car, const ARideTraffic* Others, double Far) const; std::vector<Ride::NearCar> Near(const Ride::CarPhysics& Car) const;
	TUniquePtr<Ride::Walker> Who; Ride::Phone Phone; Ride::PhotoCamera Big; Ride::FootView View; Ride::WalkInput In; Ride::PhoneInput Hand; TSharedPtr<Ride::StepSound> Ears_;
	const Ride::RideMap* Road = nullptr; TWeakObjectPtr<AActor> Mine; TWeakObjectPtr<ARideForest> Forest; TObjectPtr<USceneCaptureComponent2D> Capture; TObjectPtr<UTextureRenderTarget2D> Seen; TObjectPtr<USpotLightComponent> Lamp; TObjectPtr<UStaticMeshComponent> Glass; TObjectPtr<UTextureRenderTarget2D> Face; TObjectPtr<UMaterialInstanceDynamic> Shows; TObjectPtr<URectLightComponent> Glow; Ride::Sheet Small; // the phone: its body, what its screen shows, the material that shows it, and the light it throws
	FString Place, Saved; double SinceSaved = 9, Since = 0, Sharp = 5, Hold = 0; int32 Nr = 0, Knocks = 0; bool bAtCar = false, bPanel = true, bAsked = false, bRound = false, bTaken = false, bLensOn = false; Ride::CarShape Own; std::vector<Ride::CarShape> By;
};
