#pragma once
#include "CoreMinimal.h"

struct FStreamableHandle;

// A whole car from the disk in the background. Loaded at the moment it is put on, everything stands still for as long as it takes, for everybody who sees it.
class FRideFetch
{
public:
	bool Ready(const FString& Folder, const FString& Id); // asked every picture until it is true. Folder: the car, or the car with its body kit; Id: the car, where its loose parts lie
	void Drop() { Comes.Reset(); Is.Reset(); } // whoever wears it holds it from now on
private:
	FString Is; TSharedPtr<FStreamableHandle> Comes;
};
