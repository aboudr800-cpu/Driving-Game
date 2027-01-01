// Wheels that turn fast, as the eye sees them: their spokes run into a sheet one can see the brakes through (Wheels/WheelBlur.h, M_RimSpin of tools/unreal/unreal_wheels.py). Only the wheels: nothing else in the picture is smeared.
#pragma once
#include "CoreMinimal.h"
#include "Wheels/WheelBlur.h"

class UMaterialInstanceDynamic; class UStaticMesh; class UStaticMeshComponent;

// The sheet of one kind of wheel. Its strip is read and smeared on another thread; the mesh is made when somebody first asks for it after that.
class FRideSheet
{
public:
	static TSharedPtr<FRideSheet, ESPMode::ThreadSafe> Of(const FString& Name, bool bRight, bool bBoth = false, const FVector& Hub = FVector::ZeroVector); // of a wheel a car comes with, from unreal/Data/Spins; one for everybody who has it. bBoth: an axle, left and right. Empty when there is no such file
	static TSharedPtr<FRideSheet, ESPMode::ThreadSafe> Of(Ride::WheelBlur&& Blur, bool bRight); // of a wheel from the workshop; on any thread
	UStaticMesh* Mesh(); // empty while it is not ready
	Ride::WheelBlur Is; std::vector<uint8> Colors, Kinds; bool bRight = false, bBoth = false, bFailed = false; FVector Hub = FVector::ZeroVector; std::atomic<bool> bReady{false};
private:
	TWeakObjectPtr<UStaticMesh> Made;
};

// The four wheels of one car. What looks the same however far it has turned stays on the wheel's own component; the spokes hang on that one, and so does the sheet that takes their place.
class FRideSpin
{
public:
	void Hang(AActor* Owner, const TArray<UStaticMeshComponent*>& Wheels); // once
	bool Wear(const FString& Car, int32 I); // the wheel the car comes with, in its two halves. False when tools/unreal/wheel_spins.py has not made them: then it stays as it is, sharp at any speed
	void Wear(int32 I, UStaticMesh* Spokes, TSharedPtr<FRideSheet, ESPMode::ThreadSafe> Sheet); // from the workshop; Sheet may follow later
	void Paint(bool bOn, const FLinearColor& Color = FLinearColor::White, double Metal = 1, double Rough = .2); // rims in a colour of the player's
	void Show(int32 I, double Omega); // every picture; radians a second. 0 for a car one looks at in the menu, however fast it was
	TArray<TObjectPtr<UStaticMeshComponent>> Spokes, Sheets, Fast; // Fast: what of a car's own wheel only looks different, like a disc whose slots are painted on. Kept alive by the car they hang on
private:
	TArray<TObjectPtr<UStaticMeshComponent>> Of; TSharedPtr<FRideSheet, ESPMode::ThreadSafe> Has[4]; bool bPainted = false; FLinearColor Color = FLinearColor::White; double Metal = 1, Rough = .2;
	void Dye(int32 I);
};
