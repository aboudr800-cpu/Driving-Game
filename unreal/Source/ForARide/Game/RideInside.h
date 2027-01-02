#pragma once
#include "CoreMinimal.h"
#include "Async/Future.h"
#include "Game/RideCabin.h"
#include "Game/RideTube.h"
#include "Sound/Echo.h"
#include "Sound/HouseBand.h"
#include "Sound/Jukebox.h"
#include "Sound/Passing.h"
#include "Sound/Radio.h"
#include "UI/Binds.h"
#include "UI/Menu.h"
#include "UI/SongView.h"

class APlayerController; class UCameraComponent; class URideSound; class URideParty;

// Whoever sits at the wheel: their hand on buttons and screen, by mouse, keys, controller or steering wheel; leaning over to the screen and looking up at the lamps; the music; window, wipers, paddles, lights; and what all of it sounds like. RideCar owns one and asks it once a picture. The rules are in Cabin/, Sound/ and UI/Binds (plain C++), what one sees is Game/RideCabin.
class FRideInside
{
public:
	struct FNow { APlayerController* P = nullptr; UCameraComponent* Camera = nullptr; float Seconds = 0; double Time = 0; const Ride::CarPhysics* Car = nullptr; const Ride::Ground* Land = nullptr; const Ride::Doors* Doors = nullptr; bool bSeat = false, bBusy = false, bHands = false, bFoot = false, bLamps = false, bPhone = false, bPeeks = false; /* the menu looks at the cabin from inside */ double Fuel = 1, Rain = 0, Snow = 0, Hour = -1; URideParty* Room = nullptr; std::vector<Ride::PassingCar> Others; bool bRocks = false; double Town = 0, Covered = 0; bool bCasino = false, bTable = false; /* on foot inside it; at one of its tables or machines */ bool bParty = false, bAtParty = false; Ride::Vec Booth; }; // bSeat: the view from the seat; bHands: they hold a bottle or a cigarette. bFoot: out of the car, or in a friend's. Hour: of the game's day, below 0 the clock on the wall
	void Open(AActor* Owner, UStaticMeshComponent* InBody, UStaticMeshComponent* Glass, UStaticMeshComponent* Wheel, UStaticMeshComponent* DoorL, UStaticMeshComponent* DoorR, Ride::Choices& Mine, URideSound* Ears); void Close();
	void Fit(const FString& Folder, const FString& CarId, const Ride::Doors& Doors); // after the car's meshes have been put on
	void Keys(const Ride::KeyWatch& K, const FNow& N); void Show(const FNow& N); // Keys: before the car is driven; Show: after everything has moved
	bool Leaning() const { return Look != 0; } bool WantsPad() const { return Look == 1; } void Lean(FVector& At, FQuat& Turn, float& Wide, double Shape) const; bool Cursor() const { return bCursor; } // WantsPad: the cross moves on the screen now. Lean: the camera at the seat, moved towards what is looked at
	void Draw(Ride::Sheet& S, float Seconds); /* Films: the video of the car, and that of the nearest friend who watches one */ double Window() const { return Pane.At; } uint8 Lamps() const { return State.Pack(); } bool Hazard() const { return State.On(Ride::Lit::Hazard); } double Relay() const { return Time_; } bool Quiet() const { return bMute; } double Yields() const { return Left; } /* how much of the game's own sounds is left beside a video */
	Ride::CabinState State; Ride::Jukebox Box; TFunction<void(const std::string&)> Do; TFunction<void(uint8)> Click; void Dance(bool bNext); std::string AddTape(const std::string& Tab); Ride::HouseBand Band; TFunction<bool(uint64, Ride::Vec&, bool&, const FVector&)> Booth; /* Booth: where a friend's music plays if not in their car, and whether one is in there too */ FRideCabin Cabin; // Do: "gearbox", "headlights", "wipers"; Click: a small sound, by its number in Ride::Little

private:
	void Touch(int32 Key); void Mouse(const FNow& N); Ride::Spot2 Rested; bool bRested = false; // where on the screen the mouse lay last
	 void Tunes(const FNow& N); void Hear(const FNow& N); void LoadTape(const FString& File); bool KeyAt(int32 Key, Ride::Vec& At, Ride::Vec& N) const; void Find(); Ride::Vec In(const FVector& World) const; Ride::Vec InWay(const FVector& Way) const;
	Ride::Choices* Kept = nullptr; TWeakObjectPtr<URideSound> Ears; TWeakObjectPtr<UStaticMeshComponent> Body, Wheel, Door[2]; Ride::CabinHand Hand; Ride::CabinGlow Glow; Ride::BeatEar Beat; Ride::Wipers Wipe; Ride::PowerWindow Pane; Ride::PaddlePair Pads; Ride::Dash Dash; Ride::DialNow Dials; Ride::SongView Playing; Ride::RockEars Ears_; FRideTube Tube, Theirs; uint64 Watches = 0; double FilmSaid = -9; std::string FilmWas, Shows; /* Shows: the friend's video that was asked for */ bool bFilmWas = false, bHouseWas = false; void Films(const FNow& N); FVector2D Mouse_ = FVector2D::ZeroVector; std::string CarId_, Tag, TagSays, CoverOf; Ride::Spot2 TagAt; TFuture<bool> Loads; struct FQueue { FCriticalSection Door; int32 Newest = 0; }; TSharedRef<FQueue> Queue = MakeShared<FQueue>(); FVector Eyes = FVector::ZeroVector; double Ajar[2]{}, Left = 1; double Time_ = 0, Still = 9, Bend = 0, Greeted = -1e6, Miles = 0, HornFor = 0, Turned = 0; int32 Look = 0, Aim = 1, Relayed = 0, Strokes = 0, Taps = 0, Dragged = -1; bool bCursor = false, bOnDash = false, bFound = false, bMute = false, bSat = false, bWindowKey = false, bPadWas[6]{}; double PadFor[6]{};
};
