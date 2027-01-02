#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "Customs/Customs.h"
#include "Driving/AutoDrive.h"
#include "Game/RideTest.h"
#include "Force/WheelRig.h"
#include "Game/RideCrew.h"
#include "Game/RideEffects.h"
#include "Game/RideFetch.h"
#include "Game/RideFall.h"
#include "Game/RideFoot.h"
#include "Game/RideInside.h"
#include "Game/RideRace.h"
#include "Game/RideChute.h"
#include "Game/RideDyno.h"
#include "Game/RidePads.h"
#include "Game/RideRig.h"
#include "Game/RideTrack.h"
#include "Game/RideScreen.h"
#include "Game/RideStorm.h"
#include "Game/RideWheels.h"
#include "Money/Skills.h"
#include "UI/ChaseView.h"
#include "UI/MoneyView.h"
#include "People/AtWheel.h"
#include "UI/Binds.h"
#include "World/Weather.h"
#include "RideCar.generated.h"

class ARideLamps; class URideParty; class ARidePolice; class ARideTraffic; class UCameraComponent; class URideSound; class USpotLightComponent; class URectLightComponent; class UStaticMeshComponent;

// A car to drive. The driving model steps 240 times a second whatever the frame rate, and what is drawn lies between its last two steps, so it is smooth on any screen.
// It takes its meshes from /Game/Cars/<CarId>, where tools/unreal/unreal_cars.py puts them. F gets out and in again, see Game/RideFoot.h. Keys: as in UI/Binds, which the player can change; besides them P for the photo view, Esc or M for the menu, 0 for a police chase, F9 for a test lap of a minute that drives itself and measures the frame rate.
UCLASS()
class FORARIDE_API ARideCar : public APawn
{
	GENERATED_BODY()

public:
	ARideCar();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float Seconds) override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ride") FString CarId = TEXT("gt2rs");
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ride") FString MapName = TEXT("forest");
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ride") int32 StartPoint = 40;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ride") TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ride") TArray<TObjectPtr<UStaticMeshComponent>> WheelMeshes;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ride") TArray<TObjectPtr<UStaticMeshComponent>> Calipers;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ride") TObjectPtr<UStaticMeshComponent> Glass;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ride") TObjectPtr<UStaticMeshComponent> SteeringWheel;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ride") TArray<TObjectPtr<UStaticMeshComponent>> DoorMeshes; // left and then right: the door, its glass, the handle outside, the one inside, the strap that holds it; empty for a car without doors
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ride") TObjectPtr<UStaticMeshComponent> Plate; // the number plate. Not one more of PartMeshes: the cars saved in the maps have a list of five
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ride") TArray<TObjectPtr<UStaticMeshComponent>> PartMeshes; // what the garage bolts on: wing, wide body, splitter, skirts, a carbon roof over a glass one
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ride") TArray<TObjectPtr<USpotLightComponent>> Lamps; // left, right
	UPROPERTY() TObjectPtr<URectLightComponent> Softbox; // a photographer's, for whoever stands beside the car on the menu's page You
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ride") TObjectPtr<UCameraComponent> Camera;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ride") TObjectPtr<URideSound> Sound;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ride") bool bLights = true;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ride") float Traffic = 1; // how many other people are on the road: 0 none, 1 as usual

	UFUNCTION(BlueprintPure, Category = "Ride") float SpeedMph() const { return Physics ? float(Physics->Speed() * 2.23694) : 0; }
	UFUNCTION(BlueprintPure, Category = "Ride") float EngineRpm() const { return Physics ? float(Physics->EngineRpm) : 0; }
	UFUNCTION(BlueprintPure, Category = "Ride") int32 Gear() const { return Physics ? Physics->Gear : 0; }
	UFUNCTION(BlueprintPure, Category = "Ride") float TyreSlide() const { return Physics ? float(Physics->SlideSound) : 0; }

	// The same car as a friend's: spawned by Game/RideCrew with bGhost set, it does nothing by itself. Follow_ puts it where the friend's is in this picture, dresses it and makes it heard; nothing for a car that is not to be seen. LetGo before it goes away. Stand_: it only stands there to be looked at, as on the casino's stage, its wheels on the ground at At and its nose along At's own; false while there is no model of it.
	bool bGhost = false; void Follow_(Ride::CarPhysics* Theirs, const Ride::Friend& F, bool bNew, double Between, float Seconds, const FVector& Ear, const FVector& Right, URideSound* Ears); void Hush(); void LetGo(); bool Stand_(int32 Car, const FTransform& At, float Seconds, bool bNear, const FString* Wears = nullptr, bool bNew = false); const Ride::CarSpec* Spec() const { return Physics ? &Physics->S : nullptr; } FRideEffectCar Effect(uint64 Id) const; void AtWheel(FRidePerson& Who, Ride::AtWheel& How, float Seconds, bool bEyes) const; // Effect: what smoke, marks and fire have to know of it. AtWheel: puts somebody on the driver's seat, hands on the wheel; bEyes: this picture is what they see

private:
	// Me: the player's own person, seen on the menu's page You.
	URideParty* Room_() const; bool Roof_(FRideRoof& R) const; void Mates_(Ride::HudState& H) const; void Enter_(); 
public:
	FVector WheelAt() const { return WheelMeshes[0]->GetRelativeLocation() - Body->GetRelativeLocation(); } // the houses' work bench asks for it
private:
	 FRideFetch Fetch; FString Wants; bool bComing = false, bFresh = false; float Turns = 0, SinceDoing = 0; FString FolderOf(const Ride::Choices& C, const FString& Id) const; void Fetched(float Seconds); /* another car, waited for while it comes from the disk */ void Together(float Seconds); void Live(); void Deed(Ride::Homes::Feat What, double Is); void Deeds(bool bDrives); double Peak = 0, DeedsAt = 0; std::string Tally_; bool bDanced = false; /* for the wall of trophies */ void Neighborhood(double Clock); double OutHeld = -1; bool bStays = false; int OutTold = 0; /* the key to get out is down so long; held, the engine keeps running */ void GetsOut(float Seconds); bool bBorrows = false, bWasFoot = false; struct FCounter { Ride::Customs::Customs_ Is; double Next = 0, Swaps = -1; bool bWorks = false, bDrives = false, bStays = false; int32 Mine = 0, Waited = 0; Ride::Place Left; std::string Job; FString Id, Folder; /* their own car, while it comes back */ }; TUniquePtr<FCounter> Counter = MakeUnique<FCounter>(); void OpenShop(); void Customers(float Seconds); void Tried(); void Traded(); uint32 Parked_() const; std::string LiftUp(); void TestDrive(const Ride::Homes::Neighbors::Drive& D); bool Returns(); /* the player's own custom shop: Game/RideCustoms.cpp */ std::map<std::string, std::string> Worn_; double WornAt = -9; bool bWorks = false, bOtherSide = false; void Share(float Seconds, const Ride::Input& In, double Between); FRideStorm Storm; FRidePerson Me; Ride::AtWheel Holds, ValetHolds; void Mirror(const FVector& At, const FQuat& Turn, const FVector& Stand); void Around(const FVector& At, const FQuat& Turn, float Seconds); Ride::Glance Gaze; /* the mouse held down: degrees round the car and up */ FRideCrew Crew; Ride::CrewView Names; FRideInside Inside; FRideEffects Effects; Ride::KeyWatch Watch; Ride::CabinState TheirLamps; Ride::CabinGlow TheirGlow; Ride::Dash TheirDash; Ride::DialNow TheirDials; std::string TheirDashOf; double TheirMiles = 0; /* a friend's instruments, for whoever rides along */ FRideInside::FNow InsideNow(float Seconds, bool bBusy); void Jobs(bool bBusy); void Around(float Seconds, bool bBusy, double Between); bool BeamsWanted() const; Ride::Weather Heaven; Ride::SkyNow Air; FRideFall Fall; bool bLives = false, bTimed = false; double SkyClock = 0; int32 SkyClock_ = -1; double SkyGrip = 1, SetHour_ = -1, HostSkew = 0; int32 SkyBy = -1, SetDay = -1, SetSky = -1; void Skies(float Seconds, bool bBusy); void Turned_(bool bAll); void Beams(); void Pointer(APlayerController* P); int32 Pointing = -1; mutable int32 Tapped = 0; double BrakeNow = 0; bool bWasBack = false, bGlows = false; FLinearColor GlowInk = FLinearColor::White; double Covered = 0, Town = 0; // Inside: everything at the seat, for friends' cars only what one sees of it. Jobs: the keys that are not for driving. Heaven, Air: the living sky and how it is now; Fall: what comes down from it; Skies: once a picture; Turned_: the player has set clock or weather. Around: smoke, marks, fire and the sounds outside. Covered: how far in a tunnel, Town: how near a city, both 0 to 1
	 bool bPlays = false, bStands = false; FVector Shift = FVector::ZeroVector; // playing with friends: onto this map with the room; before anything moves; after it has. Shift: how far a friend's car, in which one sits, is drawn from where the driving model has it
	UPROPERTY() TObjectPtr<ARideTraffic> Others; UPROPERTY() TObjectPtr<ARideLamps> Posts; UPROPERTY() TObjectPtr<ARidePolice> Police; bool bRaces() const { return Road && Road->DragLine() && !Road->Mixed(); } double Crowd() const { return bRaces() ? 0 : double(Traffic) * (MapName.Equals(TEXT("forest"), ESearchCase::IgnoreCase) ? .5 : 1); } /* at the race park there is neither traffic nor police */ Ride::ChaseView Chased; Ride::Skills Earns; Ride::MoneyView Purse; /* what driving well brings in */ FRideRace Racing; FRideTrack Track; /* laps, runs and the board of the fastest */ void Races(Ride::Party* All, bool bBusy); /* races with friends, once a picture */ void Home();
	enum EView { Behind, Hood, Seat, Views }; int32 View = Behind; void Adapt(bool bIn, float Seconds); void Panes(bool bIn); float Film = -1; bool bFromIn = false; /* the garage's film on the windows, and whether it is as seen from the seat */ float Pupil = 0, InTown = 0; bool bAdapted = false; void Look(const FVector& At, const FQuat& Turn, const FVector& Stand, float Seconds); void Follow(const FVector& At, const FQuat& Turn, const FVector& Stand, float Seconds);
	struct FShot { double Az = -35, High = 95, Far = 820; FVector Aim = FVector(0, 0, 42); double Aside = 0; /* to the left of the picture, cm, whichever way one looks */ }; FShot Shot; struct FPeek { FVector Eye, Aim; double Wide; }; FPeek Peek{}; bool bPeeks = false; double Sways = 1; UPROPERTY() TObjectPtr<UPointLightComponent> Lamp_; void Peep(const FVector& At, const FQuat& Turn, const FVector& Stand, float Seconds); /* the cameras inside the cabin, for the pages that trim it */ UMaterialInterface* Tailored(UMaterialInterface* Built); TMap<FName, TWeakObjectPtr<UMaterialInterface>> Cloth; double Idle = 0, Fuel = 1, Since = 0; TUniquePtr<FRideScreen> ScreenKept_ = MakeUnique<FRideScreen>(); FRideScreen& Screen = *ScreenKept_; /* too big to lie in the car: Unreal allows an actor 64 KB */ FRideWheels Rims; std::array<Ride::Corner, 2> Own{}; /* the wheels it came with */ FRideSpin Spin; TUniquePtr<FRideFoot> FootKept_ = MakeUnique<FRideFoot>(); FRideFoot& Foot = *FootKept_; /* too big to lie in the car: Unreal allows an actor 64 KB */ FRideRig Under; FRidePads Pads; FRideDyno Rolls; FRideChute Drogue; bool bThrown = false; void Trail(double Dt, const Ride::Input& In); /* the parachute: Trail before every step of the player's car; bThrown: it has opened by itself once on this run */ bool bWasPhoto = false; Ride::WheelRig Rig; std::array<int, 2> Crossed{}; void Desk(bool bBusy); // Rig: the steering wheel on the player's desk
	 double Showing = 0; // Showing: how far the front wheels are turned out to be looked at
	void Enter(int32 Car); void Wear(); void Shoe(); void Strap(); int32 ShodWith = -1; UPROPERTY() TObjectPtr<UStaticMeshComponent> WheelieBar; UPROPERTY() TObjectPtr<UStaticMeshComponent> Chute; /* Shoe: wheels and tires, also the drag tires from the dyno; Strap: what else a drag car carries behind */ void Answer(Ride::Menu::Asks Asked); void Stage(const FVector& At, const FQuat& Turn, const FVector& Stand, float Seconds, const FVector* Bench = nullptr); void Show(float Seconds); void Dress(); void Hang(const FVector& Stand); void Lap(float Seconds, Ride::Input& In); Ride::Input Read(float Seconds); void Draw(double Between, float Seconds);
	TUniquePtr<Ride::CarPhysics> Physics; const Ride::RideMap* Road = nullptr; TUniquePtr<Ride::AutoDrive> Driver; TUniquePtr<FRideTest> TestKept_ = MakeUnique<FRideTest>(); FRideTest& Test = *TestKept_; /* key F7: the test drive that runs by itself */ bool Tested(float Seconds, Ride::Input& In); std::vector<float> Frames; TArray<TPair<double, FString>> Orders; TArray<double> Spot; double Alive = 0; float Veil = 1, Waited = 0, Calm = 0; void Unveil(float Seconds); bool bLapAsked = false, bOrders = false; void Obey(float Seconds); double Left = 0, Steer = 0; FVector Eye = FVector::ZeroVector, SteeringAt = FVector::ZeroVector, SteeringAxis = FVector::BackwardVector; bool bFreshView = true;
};
