// Key F7: the speed test that drives by itself, some nine minutes. Where, when and what it makes of it: UI/Trial.h. What it finds is in Saved/SpeedTest.txt, and a line for every test there was in Saved/SpeedTests.txt.
#pragma once
#include "CoreMinimal.h"
#include "UI/Trial.h"

class FRideTest
{
public:
	TFunction<void(int32, double)> Put; TFunction<void(double, int32, bool)> Show; TFunction<void(bool)> Cars; TFunction<void(bool)> Over; // what the car does for it: stands at a road point and drives so fast at most; hour, weather, seen from the seat; traffic or none; everything as it was (true: the game is closing, so only the settings)
	bool bAsked = false, bQuit = false; bool On() const { return Trial.On(); } bool Drives() const { return Trial.Driving(); }
	void Begin(const Ride::RideMap& Map, const FString& What); void Step(float Seconds, int32 Point, double Kmh); void Stop(bool bGone = false); // Step: once a picture
private:
	void Do(Ride::SpeedTrial::Act What); void Set(const TCHAR* Name, float To); void Back(int32 Keep); void Finish(bool bGone = false); Ride::SpeedTrial Trial; FString Head; TArray<TPair<class IConsoleVariable*, float>> Before; int32 Always = 0; double Said = 9;
};
