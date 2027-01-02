// How fast the game runs, why it is no faster, and what it gives up by itself while one drives (UI/Pace.h). What it finds is in Saved/Speed.txt: a line a minute, and one for every picture that took far too long.
#pragma once
#include "CoreMinimal.h"
#include "Force/CardHealth.h"
#include "UI/Pace.h"

class FRideSpeed
{
public:
	enum class EPart : uint8 { Steps, People, Traffic, Forest, Screen, Many }; // parts of the game's own share
	struct FPart { explicit FPart(EPart P) : Of(P), From(FPlatformTime::Seconds()) {} ~FPart() { Took[size_t(Of)] += (FPlatformTime::Seconds() - From) * 1000; } EPart Of; double From; };
	static FRideSpeed& Get(); // one for the whole game
	void Step(float Seconds, bool bRoad, const FVector& Where, double Kmh, const FString& Map); // once a picture. bRoad: out on the road, and not in a menu or a house, which save by themselves
	FString Doing; // what the player and everybody in the room are at, and how the car stands: beside every line, so that a slow picture, a dumb car or one that drives oddly can be told from the file alone
	void Choose(int32 Level); // Settings, Graphics; costs nothing while it stays the same
	void Back(); // everything as the project has it
	const Ride::Pace& Now() const { return Is; } const FString& Card() const { return CardName; } Ride::CardState Health() const; /* clock, heat and power as the card last said */ double HealthEvery = 10; /* seconds */ bool bStill = false; /* the speed test measures what things cost: nothing may give way by itself */ bool Wrong() const { return bWrong; } // Wrong: the weak chip of the processor draws instead of a graphics card
private:
	void Save(int32 Step); void Know(const char* What); int32 Chosen = 0; void Write(const FString& Line); inline static double Took[size_t(EPart::Many)] = {}; double Parts[size_t(EPart::Many)] = {};
	Ride::Pace Is; Ride::Casino::Thrift Thrift; Ride::Pool Pool; TArray<TPair<class IConsoleVariable*, float>> Before; FString CardName; bool bOpen = false, bWrong = false; double Asked = 9, Felt = 99; int32 Told = 0; struct FHealth { FCriticalSection Lock; Ride::CardState Is; bool bBusy = false; }; TSharedRef<FHealth, ESPMode::ThreadSafe> Healthy = MakeShared<FHealth, ESPMode::ThreadSafe>();
};
