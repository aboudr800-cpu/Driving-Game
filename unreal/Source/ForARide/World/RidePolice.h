#pragma once
#include <memory>
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Police/Patrol.h"
#include "Sound/Siren.h"
#include "UI/ChaseView.h"
#include "World/RideSpin.h"
#include "RidePolice.generated.h"

class ARideTraffic; class UInstancedStaticMeshComponent; class UPointLightComponent; class URideSound; class USpotLightComponent; class UStaticMeshComponent;

// The police, drawn and heard: their three cars from /Game/Cars/viper, charger and explorer (tools/unreal/export_car.cjs police), the LEDs of their bars flashing module by module, red and blue light on road, trees and mist, headlights that take turns, sirens and the engine of the nearest. Who they are and how they drive is in Police/ (plain C++).
UCLASS()
class FORARIDE_API ARidePolice : public AActor
{
	GENERATED_BODY()

public:
	ARidePolice();
	void Open(const Ride::RideMap& Map, ARideTraffic* Others, Ride::CarPhysics& Mine, int32 At); void SetCar(Ride::CarPhysics& Mine) { if (Rules) Rules->SetCar(Mine); } void SetLevel(int32 To); // 0 off, 1 easy, 2 medium, 3 hard
	bool Step() { return Rules && Rules->Step(Ride::StepTime); } // with every step of the driving model, after the car and the traffic; true when the player is let go and belongs back at the start
	void Company(std::vector<const Ride::CarPhysics*>& Out) const { if (Rules) for (const auto& U : Rules->H->Units) Out.push_back(&U->Car); } // whom the traffic has to look out for
	void Show(double Between, float Seconds, const FVector& Eye, const FVector& Right, URideSound* Ears); void Quiet(URideSound* Ears); // Quiet: while the game waits
	Ride::ChaseState Says(); std::vector<std::array<double, 2>> Marks() const; std::unique_ptr<Ride::Patrol> Rules;
	bool Film(class UCameraComponent* Camera, const FVector& At, double Ground) const; // during an arrest the camera goes round the car; false when there is none

private:
	struct FLook { int32 Id = -1; Ride::PoliceKind Kind = Ride::PoliceKind::Charger; USceneComponent* Root = nullptr; UStaticMeshComponent *Body = nullptr, *Glass = nullptr, *Wheels[4]{}, *Calipers[4]{}; UInstancedStaticMeshComponent* Leds = nullptr; USpotLightComponent* Beams[2]{}; UPointLightComponent* Sides[2]{}; double Far = 0; bool bLit = false; FRideSpin Spin; };
	FLook& LookFor(const Ride::PoliceUnit& U); void Paint(FLook& L, const Ride::LightBar& B, bool bOn);
	UPROPERTY() TArray<TObjectPtr<USceneComponent>> Kept; UPROPERTY() TObjectPtr<URideSound> Roar; TArray<FLook> Looks; int32 Roars = -1, Level = 0; double Time = 0;
};
