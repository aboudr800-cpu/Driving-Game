#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Foot/Walker.h"
#include "World/RidePlants.h"
#include "RideForest.generated.h"

class UInstancedStaticMeshComponent;

USTRUCT(BlueprintType)
struct FRideModels
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ride") TArray<TObjectPtr<UStaticMesh>> Meshes; // Nanite meshes, their foot at 0; each is scaled to the size a plant asks for
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ride") TArray<TObjectPtr<UStaticMesh>> Dry; // what grows in the canyon of the big map instead of them; none: the same
};

// Puts the trees, plants, rocks and needles round the camera while the game runs, a few squares at a time, and never more than an RTX 3080 can draw. Place one beside the RideWorld and give it meshes.
UCLASS()
class FORARIDE_API ARideForest : public AActor
{
	GENERATED_BODY()

public:
	ARideForest();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float Seconds) override;

#if WITH_EDITOR
	// Makes the needle patches, twigs and pebbles of RideLitter into Nanite meshes in /Game/World/Litter, with their material, and fills in Needles, Twig and Pebbles below. Once is enough.
	UFUNCTION(CallInEditor, BlueprintCallable, Category = "Ride") void MakeLitter();
#endif

	void Trunks(double X, double Z, double Far, std::vector<Ride::Round>& Out) const; // the trees and boulders close by, for whoever is on foot

	UPROPERTY(EditAnywhere, Category = "Ride") FString MapName = TEXT("forest");
	UPROPERTY(EditAnywhere, Category = "Ride") TArray<FVector> Clearings; // x, z and radius in metres: nothing grows there
	UPROPERTY(EditAnywhere, Category = "Ride") TArray<FVector> Views; // the same, but only trees keep away
	UPROPERTY(EditAnywhere, Category = "Ride") TArray<FVector4> Air; // map x, map z, how far it reaches in metres, what is left of the mist there (0 to 1): places people stop at for the view
	UPROPERTY(EditAnywhere, Category = "Ride") FRideModels Old;
	UPROPERTY(EditAnywhere, Category = "Ride") FRideModels Tree;
	UPROPERTY(EditAnywhere, Category = "Ride") FRideModels Young;
	UPROPERTY(EditAnywhere, Category = "Ride") FRideModels Fern;
	UPROPERTY(EditAnywhere, Category = "Ride") FRideModels Rock;
	UPROPERTY(EditAnywhere, Category = "Ride") FRideModels Log;
	UPROPERTY(EditAnywhere, Category = "Ride") FRideModels Stump;
	UPROPERTY(EditAnywhere, Category = "Ride") FRideModels Grass;
	UPROPERTY(EditAnywhere, Category = "Ride") FRideModels Shrub;
	UPROPERTY(EditAnywhere, Category = "Ride") FRideModels Needles;
	UPROPERTY(EditAnywhere, Category = "Ride") FRideModels Twig;
	UPROPERTY(EditAnywhere, Category = "Ride") FRideModels Pebbles;

private:
	struct FMaker; // the plain C++ parts, shared with the threads that use them
	struct FStand { FPrimitiveInstanceId Id; float Size = 0; };
	struct FSquare { TSharedPtr<Ride::CellPlants> Plants; bool bSmall = false, bAsked = false; std::array<TArray<FStand>, Ride::PlantKinds> Stand; std::array<float, Ride::PlantKinds> Share{}, Stays{}; }; // what stands now, in the order of the list, and the share that was wanted when that was last looked at
	const FRideModels& Models(size_t Kind) const;
	int32 Grow(const FIntPoint& P, FSquare& S, double Distance);

	TSharedPtr<FMaker> Maker; TMap<FIntPoint, FSquare> Squares; TMap<FIntVector, TArray<UInstancedStaticMeshComponent*>> Shown; // by block and kind; the actor owns the components
	TArray<FIntPoint> Order; int32 NearOnes = 0, Turn = 0, NearTurn = 0; std::array<double, 3> Tightness{1, 1, 1}, Goal{1, 1, 1}; Ride::Vec Was; double Pause = 0; bool bFilling = true;
};
