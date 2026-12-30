#pragma once
#include "CoreMinimal.h"
#include <memory>
#include <vector>
#include "Foot/Steps.h"
#include "Game/RidePerson.h"
#include "Net/Floor.h"
#include "Net/House.h"
#include "People/AtTable.h"
#include "Sound/Air.h"
#include "UI/CasinoView.h"
#include "UI/FeltView.h"
#include "UObject/GCObject.h"
#include "UObject/StrongObjectPtr.h"

class AActor; class APlayerController; class UInstancedStaticMeshComponent; class UStaticMesh; class FRideStore;

// The casino for one player: hands Net/House, Net/Tables and Net/Felt (plain C++) the keys, the money in the wallet and the ears, and puts cards, chips, wheel, doors and the dealers where they say. The house itself is in the level (tools/unreal/unreal_casino.py). RideFoot owns one; on a map without a casino it does nothing.
// The slot machines, their pot and the big wheel are Net/Floor; what turns there, and the drinks at the bar, are here.
// In a chair: the mouse looks round, the left button does what is written where one looks, the right one the other thing, the wheel chooses the chip or the raise, F talks to the dealer or buys chips, Space gets up. On a controller the triggers, the shoulders, X and B.
class FRideCasino : public FGCObject
{
public:
	void Open(AActor* Owner, const FString& Map, FRideStore& Money, TSharedPtr<Ride::StepSound> Ears, TSharedPtr<Ride::AirSound> Air); void Close(); void Hook(Ride::Walker& Who); // Hook: after the shops', walls and floors to walk on
	void Read(const APlayerController& P, const Ride::Walker& Who, bool bPhone, bool bBusy); // keys, once a picture. bPhone, bBusy: the hands hold a phone, or something else
	bool Step(Ride::Walker& Who, Ride::WalkInput& In, const std::vector<Ride::Vec>& Others); // with every step of the driving model; true: they sit, so nobody walks
	bool Seated() const { return House && House->Seated(); } bool Indoors() const { return bIn; } bool Offers() const { return !Seated() && Near.Any(); } Ride::Gaze Eyes() const { return House->Eyes(); } void Off(); // Off: out of the chair at once, when they are put somewhere else
	void Show(Ride::Party* Room, const Ride::Walker& Who, float Seconds, const FVector& Eye, const FVector& Right); void Draw(Ride::Sheet& S, bool bPad, double Seconds); // once a picture
	virtual void AddReferencedObjects(FReferenceCollector& C) override; virtual FString GetReferencerName() const override { return TEXT("FRideCasino"); }

private:
	using Game = Ride::Casino::Game; using Felt = Ride::Casino::Felt; using Thing = Ride::Casino::Thing; using ThingIs = Ride::Casino::ThingIs; using Heard_ = Ride::Casino::Heard_; // here and not in the .cpp: Unreal compiles many files as one
	struct FMany { TObjectPtr<UInstancedStaticMeshComponent> C; TArray<FTransform> At, Was; TArray<float> Which, WasWhich; }; void Lay(FMany& M); FMany Make(const TCHAR* Name, int32 Numbers); FTransform Placed(size_t Table, const Ride::Casino::Thing& T) const; FTransform Standing(const Ride::Vec& World, double Yaw) const;
	struct FStaff { TUniquePtr<FRidePerson> Body; Ride::Croupier Hands; Ride::Vec At; double Yaw = 0; int32 Table = -1; double Look = 0; }; TArray<FStaff> Staff; void People(float Seconds, const FVector& Eye); void Hear(size_t Table, const FVector& Eye, const FVector& Right); void Cage(int Which); void Drink(int Which); void Machines(double Far, const FVector& Eye, const FVector& Right); void Turning(double Far, const FVector& Eye, const FVector& Right); int Slot() const { return House && House->Seated() && House->Slot(House->Table()) ? House->Table() - int(House->Is.Tables.size()) : -1; } void Tell(Ride::Little What, const Ride::Vec& House_, const FVector& Eye, const FVector& Right, double Loud = 1); void Put(FMany& M, const Ride::Vec& House_, double Yaw, double Wide, double Which); // Slot: the machine one sits at, or -1
	std::unique_ptr<Ride::Casino::GameFloor> Hall; TSharedPtr<Ride::AirSound> Air_; Ride::Casino::Chips Bet = 25; FMany Reels, Tiles; TArray<TWeakObjectPtr<AActor>> Stage, Big; std::vector<std::array<int, 3>> Stood; std::vector<double> Ran; std::vector<uint32_t> Nrs; int Pin = 0; double Said = -99, ShownPot = 0; std::string Note; bool bNote = false; static int32 Today(); // Stood: which reels have fallen already; Note: what the big wheel or a machine has just said
	std::unique_ptr<Ride::Casino::House> House; std::unique_ptr<Ride::Casino::Tables> Tables; std::vector<std::unique_ptr<Ride::Casino::Felt>> Felts; Ride::CasinoView Pages; Ride::FeltView Words; Ride::FeltState State; Ride::Casino::House::Offer Near; std::vector<double> Rolling;
	FMany Cards, Chips, Buttons, Balls; TArray<TWeakObjectPtr<AActor>> Leaves[2], Rotors; double Slid = -1, Turned = -99; TArray<TStrongObjectPtr<UStaticMesh>> Ready;
	Ride::Party* Room_ = nullptr; FRideStore* Purse = nullptr; TWeakObjectPtr<AActor> Mine; TSharedPtr<Ride::StepSound> Ears_; bool bIn = false, bAsked = false, bUp = false, bPagesWere = false; int Pick = 0, Chosen = 0; double Time = 0, Px = .5, Py = .75; bool bClick = false, bOther = false; std::vector<Ride::Press> Presses; std::vector<Ride::Casino::Felt::Hand_> Hands;
};
