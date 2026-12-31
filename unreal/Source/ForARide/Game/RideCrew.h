#pragma once
#include "CoreMinimal.h"
#include "Components/SynthComponent.h"
#include "Game/RideEffects.h"
#include "Game/RidePerson.h"
#include "Game/RideStore.h"
#include "Net/Party.h"
#include "People/AtWheel.h"
#include "Sound/VoiceAir.h"
#include "UI/CrewView.h"
#include "UObject/GCObject.h"
#include <atomic>
#include "RideCrew.generated.h"

class APlayerController; class ARideCar; class URideAnim; class URideParty; class URideSound; class USkeletalMeshComponent; class UStaticMeshComponent;

// A friend's voice, as it comes over the line: over the headset radio, or through the air when they are close.
UCLASS()
class FORARIDE_API URideVoice : public USynthComponent
{
	GENERATED_BODY()

public:
	URideVoice(const FObjectInitializer& Init); void Add(const TArray<int16>& Sound); void Set(const Ride::VoiceAt& To) { if (Way) Way->Set(To); }

protected:
	virtual bool Init(int32& SampleRate) override; virtual int32 OnGenerateAudio(float* OutAudio, int32 NumSamples) override;

private:
	FCriticalSection Door; TArray<float> Kept; int32 At = 0; bool bRuns = false; double Step = 1, Part = 0; TUniquePtr<Ride::VoiceAir> Way; TArray<float> Mono;
};

// Friends as one sees and hears them: their cars, which are the same ARideCar as the player's, moved by what their computers say; themselves when they walk or ride along; their voices. RideCar owns one.
class FRideCrew : public FGCObject
{
public:
	void Open(AActor* Owner, const FString& Map); void Close(); void Show(URideParty& P, double Between, float Seconds, const FVector& Eye, const FVector& Right, URideSound* Ears, const FTransform& Mine); TFunction<bool(Ride::PeerId, Ride::Vec&, bool&, const FVector&)> Booth; /* FRideHomes::Booth */ double Shut = 0, Window = 1; int32 Along = 0, Channel = 0; // Window: how open the player's own car is, 1 on foot; Channel: that of their radio. Shut: how much the player's own closed car keeps out of what is heard; Along: in whose car they sit. Mine: the player's own car as it is drawn, for whoever sits in it
	void Cars(TArray<FRideEffectCar>& Out) const; ARideCar* Led(URideParty& P, Ride::Vec& At) const; // Led: a friend's car that rolls while its owner walks, as when the casino's valet has it
	 void Tags(URideParty& P, const APlayerController& C, const Ride::CarPhysics& Mine, Ride::CrewState& Out) const;
	virtual void AddReferencedObjects(FReferenceCollector& C) override; virtual FString GetReferencerName() const override { return TEXT("FRideCrew"); }

private:
	struct FMate { Ride::PeerId Id = 0; uint32 Dressed = 0; TObjectPtr<ARideCar> Car; TUniquePtr<FRidePerson> Person; Ride::AtWheel Holds; double Sits = 0; uint32 Looks = 0xFFFFFFFF; TObjectPtr<URideVoice> Voice; TUniquePtr<FRideStore> Hands; uint32 Heard = 0; TObjectPtr<UStaticMeshComponent> Phone; }; TArray<FMate> Mates; void Drop(FMate& M); void Walk(FMate& M, const Ride::Friend& F, URideParty& P, double Between, float Seconds, const FVector& Eye, URideSound* Ears, const FTransform& Mine); void Hold(FMate& M, const Ride::Friend& F, Ride::Poser& Pose, const Ride::Frame3& Body, const Ride::Afoot& A, float Seconds, const FVector& Eye, URideSound* Ears);
	TWeakObjectPtr<AActor> Of; FString Map_; double Time = 0; bool bMissed = false;
};
