#pragma once
#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "Foot/Habits.h"
#include "RideBody.generated.h"

class USkeletalMesh; class USkeletalMeshComponent;

// A skeleton of Unreal's moved by People/Rig: the bare arms of tools/unreal/make_people.py, or a MetaHuman. Their bones are found by name; where they are at rest says how long this body's arms and legs are and which way it faces, so that hands end up where the rules want them.
struct FRideBones
{
	TArray<int32> Of; Ride::Body Rest; FVector Right = FVector::RightVector, Up = FVector::UpVector, Fwd = FVector::ForwardVector; bool bGood = false; // Of: which of their bones each of our joints is; the three ways as the mesh has them
	void Learn(const USkeletalMesh* Mesh);
	Ride::Vec Lips; void Kiss(const USkeletalMesh* Face); // where the lips are on the standing body: of this very face, or about there as long as nobody asked
	FVector ToMesh(const Ride::Vec& V) const { return Right * V.X + Up * V.Y - Fwd * V.Z; } FQuat ToMesh(const Ride::Quat& Q) const { const FVector A = ToMesh(Ride::Vec{Q.X, Q.Y, Q.Z}); return FQuat(-A.X, -A.Y, -A.Z, Q.W); } // mirrored, so turns go the other way round
	FTransform InWorld(const Ride::Frame3& Body) const; // where the mesh belongs when the body's own measure lies there
};

struct FRideAnimProxy : public FAnimInstanceProxy
{
	FRideAnimProxy() = default; explicit FRideAnimProxy(UAnimInstance* Of) : FAnimInstanceProxy(Of) {}
	virtual void PreUpdate(UAnimInstance* Of, float Seconds) override; virtual bool Evaluate(FPoseContext& Out) override; Ride::Stance Now; FRideBones Bones; bool bOn = false;
};

UCLASS(Transient)
class FORARIDE_API URideAnim : public UAnimInstance
{
	GENERATED_BODY()

public:
	Ride::Stance Want; FRideBones Bones; bool bOn = false; void Set(const Ride::Stance& S) { Want = S; bOn = true; }
	virtual void NativeInitializeAnimation() override;
	// Takes the component over and gives back its anim instance, or nothing when the skeleton is not one of ours. A MetaHuman's face and clothes follow its body.
	static URideAnim* TakeOver(USkeletalMeshComponent* Body);

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override { return new FRideAnimProxy(this); } virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* Proxy) override { delete Proxy; }
};

// A MetaHuman's face while somebody speaks: it goes with the body as always, and the lower jaw, with teeth, tongue and lower lip, turns about its hinge. Only for as long as they talk; a face that is quiet just follows the body, which costs nothing.
struct FRideMouthProxy : public FAnimInstanceProxy
{
	FRideMouthProxy() = default; explicit FRideMouthProxy(UAnimInstance* Of) : FAnimInstanceProxy(Of) {}
	virtual void PreUpdate(UAnimInstance* Of, float Seconds) override; virtual bool Evaluate(FPoseContext& Out) override; TMap<int32, FTransform> Lead; TArray<int32> Chin; int32 Jaw = INDEX_NONE, Head = INDEX_NONE; FVector Right, Up, Fwd; double Open = 0;
};

UCLASS(Transient)
class FORARIDE_API URideMouth : public UAnimInstance
{
	GENERATED_BODY()

public:
	double Open = 0; TArray<TPair<int32, int32>> Shared; TArray<int32> Chin; int32 Jaw = INDEX_NONE, Head = INDEX_NONE; FVector Right = FVector::RightVector, Up = FVector::UpVector, Fwd = FVector::ForwardVector; TWeakObjectPtr<USkeletalMeshComponent> Body; // Shared: bones the face has in common with the body, by their numbers here and there
	static URideMouth* TakeOver(USkeletalMeshComponent* Face, USkeletalMeshComponent* Body, const FRideBones& Bones); void GiveBack(); // nothing, when this face has no jaw that can be moved

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override { return new FRideMouthProxy(this); } virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* Proxy) override { delete Proxy; }
};
