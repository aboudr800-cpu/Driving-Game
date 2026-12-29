#pragma once
#include "CoreMinimal.h"
#include "Game/RideLine.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "UI/Menu.h"
#include "RideParty.generated.h"

// The room one plays in. It outlives maps, so that everybody can go to another one together. What it does is in Net/Party (plain C++); RideCar tells it what happens here, Game/RideCrew shows who is there.
UCLASS()
class FORARIDE_API URideParty : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Deinitialize() override;
	void Host(); void Join(const FString& Code); void Quit(const FString& Why = FString()); void Invite() { if (Line) Line->Invite(); }
	void Poll(); // once a picture, before anything moves
	double Now() const; Ride::Party* Room() { return Party.Get(); } void Fill(Ride::RoomView& V, const Ride::Choices& C, const Ride::CarPhysics& Mine) const; FString TakeTip() { const FString T = Tip; Tip.Reset(); return T; }
	FString Name() const { return Line ? Line->Name() : FString(TEXT("Driver")); } void Mike(bool bOn, uint8 How = 3); bool Speaks() const { return bMike; } struct FSaid { Ride::PeerId Who; TArray<int16> Sound; }; TArray<FSaid> Voices; struct FTune { Ride::PeerId Who; TArray<uint8> Piece; }; TArray<FTune> Tunes; /* the same for the music in their cars */ static constexpr int32 VoiceRate = 24000; // one's own microphone; and what friends have said since this was last emptied
	bool bNews = false, bMap = false, bFresh = false; double Since = 0; // bNews, bMap: the host has changed something, or gone to another map; bFresh: one has only just come, since when

private:
	void Begin(const FString& Code, bool bMine); TUniquePtr<FRideLine> Line; TUniquePtr<Ride::Party> Party; FString Code_, Tip, Note, Next; bool bMike = false; uint8 How_ = 3; double Spoke = -9; TMap<Ride::PeerId, double> Talked;
};
