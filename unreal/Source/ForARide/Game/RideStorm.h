#pragma once
#include "CoreMinimal.h"
#include "Sound/Storm.h"
#include "UObject/GCObject.h"

class AActor; class UDirectionalLightComponent; class UInstancedStaticMeshComponent; class UMaterialInstanceDynamic; class URideSound;

// The thunderstorm as one sees it: the sky lights up, a bolt stands between clouds and hills for a moment, and the thunder rolls in when its time has come; and the rain one hears. When and where is in Sound/Storm (plain C++). RideCar owns one.
class FRideStorm : public FGCObject
{
public:
	void Open(AActor* Owner, URideSound* Ears); void Close(); void Show(float Seconds, const FVector& Eye, double Yaw, double Speed, bool bInside, bool bLed, double Covered); // bLed: friends' host says when it strikes
	void Strike(int32 Nr) { Rules.Strike(Nr * Ride::Storm::Unit, Ride::Storm::WayOf(Nr)); } TFunction<void(int32)> Struck;                                          // by its number, which says how far and which way, so that everybody sees the same one
	virtual void AddReferencedObjects(FReferenceCollector& C) override; virtual FString GetReferencerName() const override { return TEXT("FRideStorm"); }

private:
	Ride::Storm Rules; TWeakObjectPtr<AActor> Of; TObjectPtr<UInstancedStaticMeshComponent> Bolt; TObjectPtr<UMaterialInstanceDynamic> Lit; TObjectPtr<UDirectionalLightComponent> Flash; TObjectPtr<URideSound> Ears_; double Was = 0, Thin = 1; bool bNew = false; FVector Foot = FVector::ZeroVector;
};
