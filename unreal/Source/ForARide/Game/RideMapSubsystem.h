#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Driving/RideMap.h"
#include "RideMapSubsystem.generated.h"

// The map the cars in this world drive on. Reads Data/<name>.ride beside the project, once.
UCLASS()
class FORARIDE_API URideMapSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	// "forest" or "canyon". Null when the file is missing: tools/unreal/PORT.md says how to make it.
	const Ride::RideMap* Open(const FString& Name);
	void SetBuilt(const Ride::BuiltHere* B) { if (Map) Map->SetBuilt(B); } // the ground of the houses, nothing before they go
	void SetWetness(double Slick) { if (Map) Map->SetSlick(Slick); }

private:
	TUniquePtr<Ride::RideMap> Map; FString Opened;
};
