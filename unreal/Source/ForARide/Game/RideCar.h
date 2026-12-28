#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "Driving/CarPhysics.h"
#include "RideCar.generated.h"

class UCameraComponent; class USpotLightComponent; class UStaticMeshComponent;

// A car to drive. The driving model steps 240 times a second whatever the frame rate, and what is drawn lies between its last two steps, so it is smooth on any screen.
// It takes its meshes from /Game/Cars/<CarId>, where tools/unreal/unreal_cars.py puts them. Keys: W A S D or the arrows, space for the handbrake, L for the lights.
UCLASS()
class FORARIDE_API ARideCar : public APawn
{
	GENERATED_BODY()

public:
	ARideCar();
	virtual void BeginPlay() override;
	virtual void Tick(float Seconds) override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ride") FString CarId = TEXT("gt2rs");
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ride") FString MapName = TEXT("forest");
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ride") int32 StartPoint = 40;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ride") TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ride") TArray<TObjectPtr<UStaticMeshComponent>> WheelMeshes;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ride") TArray<TObjectPtr<UStaticMeshComponent>> Calipers;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ride") TObjectPtr<UStaticMeshComponent> Glass;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ride") TObjectPtr<UStaticMeshComponent> SteeringWheel;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ride") TArray<TObjectPtr<USpotLightComponent>> Lamps; // left, right
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ride") TObjectPtr<UCameraComponent> Camera;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ride") bool bLights = true;

	UFUNCTION(BlueprintPure, Category = "Ride") float SpeedMph() const { return Physics ? float(Physics->Speed() * 2.23694) : 0; }
	UFUNCTION(BlueprintPure, Category = "Ride") float EngineRpm() const { return Physics ? float(Physics->EngineRpm) : 0; }
	UFUNCTION(BlueprintPure, Category = "Ride") int32 Gear() const { return Physics ? Physics->Gear : 0; }
	UFUNCTION(BlueprintPure, Category = "Ride") float TyreSlide() const { return Physics ? float(Physics->SlideSound) : 0; }

private:
	void Dress(); Ride::Input Read(float Seconds); void Draw(double Between, float Seconds);
	TUniquePtr<Ride::CarPhysics> Physics; double Left = 0, Steer = 0; FVector Eye = FVector::ZeroVector, SteeringAt = FVector::ZeroVector, SteeringAxis = FVector::BackwardVector; bool bFreshView = true;
};
