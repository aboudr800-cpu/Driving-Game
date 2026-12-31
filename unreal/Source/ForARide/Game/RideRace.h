#pragma once
#include "CoreMinimal.h"
#include "Net/Race.h"
#include "Net/Show.h"
#include "UI/RaceView.h"
#include "UObject/GCObject.h"

class AActor; class UInstancedStaticMeshComponent; class URideSound;

// Races with friends as one sees and hears them: the words and the count over the picture, the beeps, and the finish line on the road. The rules are in Net/Race (plain C++). RideCar owns one and gives the rules its car.
class FRideRace : public FGCObject
{
public:
	void Open(AActor* Owner, const Ride::RideMap& Map); void Close(); TUniquePtr<Ride::Race> Rules; Ride::CarShow Meets; // Meets: car shows, wherever a few have parked together
	bool Busy() const { return Rules && Rules->Busy(); } bool Held() const { return Rules && Rules->Held(); } bool Lists() const { return Meets.Now() != Ride::CarShow::Stage::Idle || (Rules && Rules->Now() != Ride::Race::Stage::Idle && Rules->Now() != Ride::Race::Stage::Asking); } // Held: the cars roll to the start by themselves; Lists: names stand at the upper left
	void Show(); void Draw(Ride::Sheet& S, const std::string& Key, bool bMiles, bool bWords, double Seconds, URideSound* Ears); // Show: once a picture, the line and its banner; bWords: false behind the menu
	std::string Tip; // a word for the player, once
	virtual void AddReferencedObjects(FReferenceCollector& C) override; virtual FString GetReferencerName() const override { return TEXT("FRideRace"); }

private:
	TWeakObjectPtr<AActor> Of; const Ride::RideMap* Road = nullptr; TObjectPtr<UInstancedStaticMeshComponent> Tiles, Posts; TArray<bool> White; Ride::RaceView View, ShowView; bool bShown = false; double X = 0, Z = 0; float Bright = -1; void Paint(float To);
};
