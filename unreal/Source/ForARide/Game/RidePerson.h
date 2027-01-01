#pragma once
#include "CoreMinimal.h"
#include "People/Rig.h"
#include "UI/Menu.h"
#include "UObject/GCObject.h"
#include "UObject/WeakObjectPtr.h"
#include "Foot/Habits.h"

class UWorld; class AActor; class USceneComponent; class UPrimitiveComponent; class USkeletalMeshComponent; class URideAnim; class URideMouth; struct FRideBones;

// Somebody's body: a MetaHuman of the kind the menu's page You asks for, with their hair, beard, clothes and colours. tools/unreal/unreal_humans.py builds them and writes down in Data/people.txt which mesh, hair and material each choice stands for; what is not there is left as it is.
class FRidePerson : public FGCObject
{
public:
	virtual ~FRidePerson() override { Drop(); }
	static bool Lacks(bool bGirl, Ride::Character::Part Part); // nothing was made for this row of the page You
	static constexpr int32 Own = -1; bool Bring(UWorld* World, const Ride::Self& As, int32 Nr); bool Soon() const { return bSoon; } /* they are still being read from the disk: ask again */ // the right person for this look, or whoever there is: Nr only says who, as long as there are none of ours. False when there is nobody at all
	// Talk: with every picture while somebody is close enough to see it: how far the mouth is open, 0 to 1.
	// Headless: seen through their own eyes: no head and no hair in the way, but their shadow has them.
	void Move(const Ride::Poser& Pose, const Ride::Frame3& Body); void Show(bool bOn); void Headless(bool bOn); void Talk(double Open); double TallNow() const { return Tall; } void Drop(); const Ride::Body* Rest() const; const FRideBones* Bones() const; AActor* Is() const { return Actor; } FTransform HeadNow() const; void Settle(); /* HeadNow: from the head as it was made, in the mesh's own centimetres, to where it is in the world; Settle: takes the pose at once, for the editor, where nothing moves by itself */ explicit operator bool() const { return Actor != nullptr && Anim != nullptr && Skin != nullptr; }
	static void Whiskers(AActor* Of, const USkeletalMeshComponent* Body, const struct FRideBones& Bones, const Ride::Stance& Now); // beard and eyebrows do not glow when a lamp without shadows stands behind the head
	static void Crowded(bool bIs) { bCrowd = bIs; } // indoors among two dozen of them: hair by hair only for the one whose face one is close to, and no shadows from the far end of the room
	virtual void AddReferencedObjects(FReferenceCollector& C) override; virtual FString GetReferencerName() const override { return TEXT("FRidePerson"); }

private:
	void Fine(bool bOn); static int32 Fines; bool bFine = false, bSoon = false; double Looked = 0; static bool bCrowd; bool bMirrored = true, bShades = true; struct FHad { TWeakObjectPtr<UPrimitiveComponent> C; bool bRays = false, bShade = false; }; TArray<FHad> Had; void Thrift(double Far); /* what somebody far off can do without */ // hair by hair only for those one stands right in front of: it takes the graphics card longer than everything else together
	bool Waits(const FString& Name, const Ride::Self& As); TSharedPtr<struct FStreamableHandle> Coming; FString ComingAre; void Wear(const Ride::Self& As); TObjectPtr<AActor> Actor; TObjectPtr<USkeletalMeshComponent> Skin; TObjectPtr<URideAnim> Anim; TObjectPtr<URideMouth> Mouth; bool bNoMouth = false; double Opens = 0, Quiet = 0; FString Who; Ride::Self Worn; bool bOurs = false, bShown = true, bNoHead = false; double Tall = 1;
};
