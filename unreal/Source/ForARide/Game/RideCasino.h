#pragma once
#include "RideFall.h"
#include "CoreMinimal.h"
#include "UObject/WeakObjectPtr.h"
#include <memory>
#include <vector>
#include "Casino/Burns.h"
#include "Effects/Movers.h"
#include "Foot/Steps.h"
#include "Game/RidePerson.h"
#include "Net/Banter.h"
#include "Net/Crowd.h"
#include "Net/Floor.h"
#include "Net/House.h"
#include "Net/Service.h"
#include "Net/Valet.h"
#include "People/AtTable.h"
#include "Sound/Air.h"
#include "UI/CasinoView.h"
#include "UI/FeltView.h"
#include "UObject/GCObject.h"
#include "UObject/StrongObjectPtr.h"

class AActor; class APlayerController; class ULocalLightComponent; class UPointLightComponent; class UInstancedStaticMeshComponent;
class UPostProcessComponent; class IConsoleVariable;
struct FPostProcessSettings; class UStaticMesh; class FRideStore; class ARideCar;

// The casino for one player: hands Net/House, Net/Tables and Net/Felt (plain C++) the keys, the money in the wallet and the ears, and puts cards, chips, wheel, doors and the dealers where they say. The house itself is in the level (tools/unreal/unreal_casino.py). RideFoot owns one; on a map without a casino it does nothing.
// Guests, waiter, guards and valet, what happens when somebody wins a lot, and the rope: RideCasinoFolk.cpp. ride.Guests says how many guests there may be; when the picture gets slower than 57 a second there are fewer by themselves.
// The slot machines, their pot and the big wheel are Net/Floor; what turns there, and the drinks at the bar, are here.
// In a chair: the mouse looks round, the left button does what is written where one looks, the right one the other thing, the wheel chooses the chip or the raise, F talks to the dealer or buys chips, Space gets up. On a controller the triggers, the shoulders, X and B.
class FRideCasino : public FGCObject
{
public:
	void Open(AActor* Owner, const FString& Map, FRideStore& Money, TSharedPtr<Ride::StepSound> Ears, TSharedPtr<Ride::AirSound> Air, TSharedPtr<Ride::VoicePack> Spoken, TSharedPtr<Ride::VoiceSound> Talk); void Close(); void Hook(Ride::Walker& Who); // Hook: after the shops', walls and floors to walk on
	void Read(const APlayerController& P, const Ride::Walker& Who, bool bPhone, bool bBusy); // keys, once a picture. bPhone, bBusy: the hands hold a phone, or something else
	bool Step(Ride::Walker& Who, Ride::WalkInput& In, const std::vector<Ride::Vec>& Others); // with every step of the driving model; true: they sit, so nobody walks
	bool Sits() const { return Seated() && !House->OnFeet(); } bool Menus() const { return Pages.Open(); } bool ValetDrives() const { return Valet.Drives(); } // Sits: on a chair, or held at the dice; one may have a place at the roulette and walk about all the same
	bool Seated() const { return House && House->Seated(); } bool Indoors() const { return bIn; } bool Within(const Ride::Vec& Eye, FRideRoof& R) const { if (!House || !House->Inside(Eye)) return false; R = FRideRoof::Of([this](const Ride::Vec& P) { return House->ToWorld(P); }, {-16.3, -1, -15.7}, {16.3, 7.5, 10.4}, 1); return true; } bool Offers() const { return !Seated() && Near.Any(); } Ride::Gaze Eyes() const { return House->Eyes(); } bool Dicing() const { return Seated() && House->Table() >= 0 && !House->Slot(House->Table()) && House->Is.Tables[size_t(House->Table())].Is == Ride::Casino::Game::Craps; } void Off(); // Off: out of the chair at once, when they are put somewhere else
	void Adapt(const FVector& Eye); void Room(FPostProcessSettings& P) const; // the eye gets used to the lamps in the room: Adapt once a picture, Room for a photograph taken in it
	void Show(Ride::Party* Room, const Ride::Walker& Who, float Seconds, const FVector& Eye, const FVector& Right); void Draw(Ride::Sheet& S, bool bPad, double Seconds); // once a picture
	virtual void AddReferencedObjects(FReferenceCollector& C) override; virtual FString GetReferencerName() const override { return TEXT("FRideCasino"); }

	double Aside = 1; bool Booth(Ride::Vec& At, bool& bWith, const FVector& Eye) const { if (!House) return false; At = House->ToWorld({0, 4.6, -3}); bWith = House->Inside(Ride::FromUnreal(Eye)); return true; } // Aside: how much of the house's own music is left while somebody plays theirs (Sound/HouseBand); Booth: where theirs comes from
	void CarIs(const Ride::CarPhysics& Own, const std::vector<Ride::NearCar>& Theirs, bool bWalks); bool Valets(Ride::Input& In, const Ride::CarPhysics& Own); bool Valeting() const { return Valet.Has(); } FRidePerson* ValetFor(bool bFriend, const Ride::Vec& Car); // Valets: true while the valet drives, In is then what the valet does. The car one came in: with every step where it is, what the valet does with it; the valet himself for the seat behind its wheel, ours or a friend's, or null

private:
	using Game = Ride::Casino::Game; using Felt = Ride::Casino::Felt; using Thing = Ride::Casino::Thing; using ThingIs = Ride::Casino::ThingIs; using Heard_ = Ride::Casino::Heard_; // here and not in the .cpp: Unreal compiles many files as one
	struct FMany { TObjectPtr<UInstancedStaticMeshComponent> C; TArray<FTransform> At, Was; TArray<float> Which, WasWhich; TArray<float> Runs; /* reels: how much of it is streaks, 0 to 1 */ bool bMoves = false; Ride::Movers Moves; TArray<TObjectPtr<UInstancedStaticMeshComponent>> Own; }; /* Own: whatever moves right now, each a component of its own, or its picture smears (Effects/Movers) */ UInstancedStaticMeshComponent* Alone(const FMany& M); FMany* const* Lots(); static constexpr int32 LotsAre = 17; void Lay(FMany& M); FMany Make(const TCHAR* Name, int32 Numbers); FTransform Placed(size_t Table, const Ride::Casino::Thing& T) const; FTransform Standing(const Ride::Vec& World, double Yaw) const;
	struct FStaff { TUniquePtr<FRidePerson> Body; Ride::Croupier Hands; Ride::Vec At; double Yaw = 0; int32 Table = -1; double Look = 0; }; TArray<FStaff> Staff; void People(float Seconds, const FVector& Eye); void Hear(size_t Table, const FVector& Eye, const FVector& Right); void Cage(int Which); void Drink(int Which); void Machines(double Far, const FVector& Eye, const FVector& Right); void Turning(double Far, const FVector& Eye, const FVector& Right); int Slot() const { return House && House->Seated() && House->Slot(House->Table()) ? House->Table() - int(House->Is.Tables.size()) : -1; } void Tell(Ride::Little What, const Ride::Vec& House_, const FVector& Eye, const FVector& Right, double Loud = 1); void Put(FMany& M, const Ride::Vec& House_, double Yaw, double Wide, double Which); // Slot: the machine one sits at, or -1
	std::unique_ptr<Ride::Casino::GameFloor> Hall; TSharedPtr<Ride::AirSound> Air_; Ride::Casino::Chips Bet = 25; FMany Reels, Tiles; TArray<TWeakObjectPtr<AActor>> Stage, Covers, Big; TWeakObjectPtr<ARideCar> Prize; bool Fetch(double Far); TSharedPtr<struct FStreamableHandle> PrizeComes; FString PrizeOf; int32 PrizeNr = -1; /* read in the background while somebody is still on the way here */ /* the car on the stage today; Covers: the covered one that stands there as long as its model is missing */ std::vector<std::array<int, 3>> Stood; std::vector<double> Ran; std::vector<uint32_t> Nrs; int Pin = 0; double Said = -99, ShownPot = 0; std::string Note, Turned_; bool bNote = false, bGives = false; FString MapOf; static int32 Today(); // Stood: which reels have fallen already; Note: what the big wheel or a machine has just said
	std::unique_ptr<Ride::Casino::House> House; std::unique_ptr<Ride::Casino::Tables> Tables; std::vector<std::unique_ptr<Ride::Casino::Felt>> Felts; Ride::CasinoView Pages; Ride::FeltView Words; Ride::FeltState State; Ride::Casino::House::Offer Near; std::vector<double> Rolling;
	TWeakObjectPtr<UPostProcessComponent> Pupil; float Used = 0;
	FMany Cards, Chips, Buttons, Balls, Dice, Pucks, Trays, Glasses, Ashtrays, Served[6]; FMany* LotsOf[LotsAre] = {}; float Passed = 0; std::unique_ptr<Ride::Casino::Service> Waits; int Order = 0, OrderBy = 0; bool bOrders = false, bYes = false, bNo = false, bCalls = false, bDesk = false; void Waiting(double Dt); void Hand(int What); double Costs(int What) const; /* the waiter who comes to the table; Served: what he brings, as the hand holds it */ TArray<TWeakObjectPtr<AActor>> Leaves[2], Rotors; double Slid = -1, Turned = -99; TArray<TStrongObjectPtr<UStaticMesh>> Ready;
	struct FSoul { TUniquePtr<FRidePerson> Body; bool bTried = false; double Turns = 0; }; TArray<FSoul> Souls; std::unique_ptr<Ride::Casino::Crowd> Crowd; int32 Fewer = 0; double Pace = 1 / 90., Slow = 0, Brought = 0; std::vector<Ride::Casino::Guest> There; // There: every guest who is shown, this picture
	void Folk(float Seconds, const FVector& Eye); FRidePerson* Bring(FSoul& S, int32 Nr, bool bGirl, int32 Suit); void Place(FRidePerson& Body, const Ride::Poser& Pose, const Ride::Vec& World, double Yaw) const; void Feast(float Seconds, const FVector& Eye, const FVector& Right); void Ropes(bool bFirst); void WinRows(double Far); void Counts(double Bet_); Ride::Vec CheersAt() const; Ride::Casino::Level Card() const; bool Playing(int Machine) const; // Folk: guests, guards, valet; Feast: lights and shouts; Counts: so much more has been put on the line; Playing: a guest sits there
	Ride::Casino::Valet Valet; FSoul ValetBody, GuardBody[4]; const Ride::CarPhysics* Car_ = nullptr; Ride::Vec CarAt, CarDoor; /* Car_ only within a step of the driving model: another car may stand there with the next picture */ std::vector<Ride::Vec> Cars_; bool bWalks_ = false, bTheirs = false; double ValetSaid = -99; std::string ValetSays; TArray<TWeakObjectPtr<AActor>> Shut, Loose; struct FGlow { TWeakObjectPtr<ULocalLightComponent> Lamp; float Was = 0; Ride::Vec At; bool bNear = false; }; TArray<FGlow> Glows; bool bGlows = false; TObjectPtr<UPointLightComponent> Flash; double Shouted = -99; std::string Shout; uint8 CheerOn = 0; bool bOwn = false; double Claps = 0, Paces = 0; Ride::Vec Feet; std::vector<Ride::Vec> Feet_; std::vector<Ride::Casino::BigWin> KnownWins; static constexpr double Returns = 16; // Returns: seconds until the valet is back from the parked car; Feet: where the player stands, Feet_: where everybody does
	std::string CardText() const; void AskValet(); void OpenFolk(AActor* Owner); void ShutFolk(); void ShowFolk(float Seconds, const FVector& Eye, const FVector& Right, double Far); void Wins(Ride::Casino::Chips Sum, uint8 On, int Machine);
	// What they say (Net/Banter): from whose lips it comes, where these are now, and the words on the screen for whoever stands close.
	using Speaker = Ride::Casino::Speaker; TSharedPtr<Ride::VoicePack> Lines_; TSharedPtr<Ride::VoiceSound> Mouths; std::unique_ptr<Ride::Casino::Banter> Banter; struct FLips { Ride::Vec At; bool bHere = false; }; FLips Lips[size_t(Ride::Casino::Speaker::Count)], GuardLips[4]; int GuardTalks = 0; std::string Speaks, Words_; double Spoke = -99, SpokeFor = 0; Ride::Casino::Valet::Now_ ValetWas = Ride::Casino::Valet::Now_::Free;
	void Chat(float Seconds, const FVector& Eye, const FVector& Right); void Tells(Speaker S, const char* What, double Within = 2.5) { if (Banter) Banter->Say(S, What, Within); } double Mouth(Speaker S, const FVector& Eye) const; void Counted(int Which, double Bet_, double Ends); // Counted: into the player's own list of what they have won and lost
	// What it costs, RideCasinoLamps.cpp: Burn: five times a second, which lamps burn and which throw a shadow; Trial: Ride.CasinoTest, one thing after the other left out.
	enum class ETry : uint8 { Not, All, Guests, People, Shades, Ceiling, Lamps, Mist, Mirrors, Bounce, Mega, Again }; ETry Trying = ETry::Not; double TriedFor = 0, TrySum[3] = {}, BurntAt = -9; int32 TryPictures = 0; FString TryText; TArray<TPair<IConsoleVariable*, float>> TryBefore; void TrySet(const TCHAR* Name, float To); void Try(ETry What); void Trial(float Seconds);
	struct FLit { TWeakObjectPtr<ULocalLightComponent> Lamp; bool bCan = false; float Mist = 0; }; TArray<FLit> LampSet; std::vector<Ride::Casino::Lamp_> LampsAre; Ride::Casino::Burns_ LampsNow; void FindLamps(AActor* Owner); void Burn(const FVector& Eye, double Far); void LampsBack(); static void Cheap(FPostProcessSettings& P); Ride::Casino::Thrift Saves; void Save(float Seconds, bool bHere);
	FRideStore* Purse = nullptr; TWeakObjectPtr<AActor> Mine; TSharedPtr<Ride::StepSound> Ears_; bool bIn = false, bAsked = false, bUp = false, bPagesWere = false; int Pick = 0, Chosen = 0; double Time = 0, Px = .5, Py = .75; bool bClick = false, bOther = false; std::vector<Ride::Press> Presses; std::vector<Ride::Casino::Felt::Hand_> Hands;
};
