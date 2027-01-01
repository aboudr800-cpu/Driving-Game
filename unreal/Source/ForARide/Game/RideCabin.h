#pragma once
#include "CoreMinimal.h"
#include "Cabin/Cabin.h"
#include "Cabin/CabinState.h"
#include "Cabin/Dash.h"
#include "Cabin/Dials.h"
#include "Foot/Doors.h"
#include "UObject/GCObject.h"

class AActor; class UMaterialInstanceDynamic; class UPointLightComponent; class USceneCaptureComponent2D; class USceneComponent; class UStaticMeshComponent; class UTexture2D; class UTextureRenderTarget2D;

// The inside of one car as it is seen: its touchscreen and dials, buttons that move and light up, lines of light and stars, lamps, mirrors that are set for the driver, shift paddles, the driver's window, wipers and rain on the glass. What all of it does is in Cabin/ (plain C++); the pieces come from tools/unreal/export_car.cjs, the materials from unreal_cars.py. RideCar owns one, friends' cars have a simple one.
class FRideCabin : public FGCObject
{
public:
	struct FNow // this picture
	{
		float Seconds = 0; double Time = 0, Speed = 0, Dark = 0, White = 40, Rain = 0, Window = 0, Mouse = 0; double Covered = 0; /* 0 to 1: under a roof */ bool bSeat = false, bNear = true, bTwelve = true; const Ride::CabinGlow* Glow = nullptr; const Ride::CabinHand* Hand = nullptr; const Ride::Wipers* Wipe = nullptr; const Ride::PaddlePair* Pads = nullptr; const Ride::Doors* Doors = nullptr; Ride::Dash* Dash = nullptr; const Ride::DialNow* Dials = nullptr; UTextureRenderTarget2D* Film = nullptr; /* the video that plays, for its place on the screen */ FString Clock, Half; // bSeat: the eyes are at the driver's place. bNear: near enough to see into it. The rest may be missing, as for friends' cars
	};
	void Open(AActor* Owner, UStaticMeshComponent* InBody, UStaticMeshComponent* InGlass, UStaticMeshComponent* InWheel, UStaticMeshComponent* DoorL, UStaticMeshComponent* DoorR); void Close();
	void Fit(const FString& Folder, const FString& CarId, const Ride::Doors& Doors, bool bWhole); void Show(const FNow& N); const Ride::CabinPlaces* Places() const { return At; } FVector Sit(const FVector& Steering); /* where the eyes are in the seat, in the car's own measure, and the mirrors are set for them */ UStaticMeshComponent* DriversPane() const { return Pane; } /* the window that rolls down is a mesh of its own */ // Fit: after the car's own meshes have been put on; Folder: with the body kit's name. bWhole: with buttons, screens and mirrors, for the player's own
	void Cover(const std::string& Title, const std::vector<uint8>* File); // what is playing: its own cover, or one painted from its name
	static FVector On(const Ride::Vec& V) { return FVector(-V.Z, V.X, V.Y); } static Ride::Vec Off(const FVector& V) { return {V.Y, V.Z, -V.X}; } // from the game's measure of the car to that of its meshes, and back
	virtual void AddReferencedObjects(FReferenceCollector& C) override; virtual FString GetReferencerName() const override { return TEXT("FRideCabin"); }

private:
	struct FPiece { TObjectPtr<UStaticMeshComponent> C; TObjectPtr<UMaterialInstanceDynamic> M; int32 Key = -1; FVector Rest = FVector::ZeroVector; }; UStaticMeshComponent* Make(const FString& Name, USceneComponent* To, const FVector& Where, bool bShadow); UMaterialInstanceDynamic* Slot(UStaticMeshComponent* C, const TCHAR* Role); void Lights(const FNow& N); void Wet(const FNow& N); void Behind(const FNow& N); void Strip(); void Pictures(const FNow& N);
	TObjectPtr<USceneCaptureComponent2D> Back[3]; TObjectPtr<UTextureRenderTarget2D> BackT[3]; double BackAt[3] = {-9, -9, -9}, BackHid = -9; int32 BackWaits = 0; /* what the mirrors show: a picture each, taken in turns */ TWeakObjectPtr<AActor> Of; TObjectPtr<UStaticMeshComponent> Body, Glass, Wheel, Door[2]; const Ride::CabinPlaces* At = nullptr; Ride::CabinPlaces Sat; /* the same with the eyes where they really are */ std::string Car; FString From; TArray<TObjectPtr<UStaticMeshComponent>> Made; TArray<FPiece> Buttons, Signs; TObjectPtr<UStaticMeshComponent> Strips, StarsC, Pane, Paddle[2], Mirror[3], Arm[2]; TObjectPtr<UMaterialInstanceDynamic> LedM[7], StarM, ScreenM, DialM, ShiftM, MirrorM[3], RainM; TArray<TObjectPtr<UPointLightComponent>> Lamps; TObjectPtr<UTextureRenderTarget2D> ScreenT, DialT, FaceT, LitT, CoverT; TObjectPtr<UTexture2D> CoverOwn; Ride::Sheet Sheet; Ride::Dials Dials_; std::string CoverOf; bool bPainted = false, bOwnCover = false, bRains = false, bWholeOne = false, bAimed = false; float Run = 0, Fast = 0; Ride::Wipers Theirs; /* how wet the glass is of a car nobody here sits in */
};
