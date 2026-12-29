#include "Game/RidePerson.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "Game/RideBody.h"
#include "Game/RideUnits.h"
#include "GameFramework/Actor.h"
#include "GroomAsset.h"
#include "GroomBindingAsset.h"
#include "GroomComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

// Data/people.txt: a few words and what they stand for, one to a line, such as "hair Guy 2 = /Game/...". Read once.
static const TMap<FString, FString>& Known()
{
	static const TMap<FString, FString> All = [] { TMap<FString, FString> M; TArray<FString> Lines; if (FFileHelper::LoadFileToStringArray(Lines, *(FPaths::ProjectDir() / TEXT("Data/people.txt")))) for (const FString& L : Lines) { FString Key, Value; if (L.Split(TEXT(" = "), &Key, &Value)) M.Add(Key.TrimStartAndEnd(), Value.TrimStartAndEnd()); } return M; }(); return All;
}
template <class T> static T* Asset(const FString& Key) { const FString* Path = Known().Find(Key); return Path ? LoadObject<T>(nullptr, **Path, nullptr, LOAD_NoWarn | LOAD_Quiet) : nullptr; }

bool FRidePerson::Bring(UWorld* World, const Ride::Self& As, int32 Nr)
{
	const FString Kind = As.bGirl ? TEXT("Girl") : TEXT("Guy"), Name = Kind + FString::FromInt(As.Is().Of[Ride::Character::Face] + 1); if (Actor && (Who == Name || !bOurs)) { if (!(Worn == As)) Wear(As); return bool(*this); }
	Drop(); if (!World) return false; UClass* C = Asset<UClass>(TEXT("person ") + Name); bOurs = C != nullptr; Who = Name; if (!C) C = Asset<UClass>(TEXT("person ") + Kind + TEXT("1"));
	for (const FString& N : {FString::Printf(TEXT("Friend%d"), Nr), FString(TEXT("Friend")), FString(Nr % 2 ? TEXT("Dealer") : TEXT("Clerk"))}) if (!C) C = LoadObject<UClass>(nullptr, *FString::Printf(TEXT("/Game/MetaHumans/%s/BP_%s.BP_%s_C"), *N, *N, *N), nullptr, LOAD_NoWarn | LOAD_Quiet); if (!C) return false;
	FActorSpawnParameters S; S.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn; Actor = World->SpawnActor<AActor>(C, FTransform::Identity, S); if (!Actor) return false; Actor->SetActorEnableCollision(false); TArray<USkeletalMeshComponent*> Skins; Actor->GetComponents(Skins); for (USkeletalMeshComponent* B : Skins) if (B->GetName().Equals(TEXT("Body"))) Skin = B; if (Skin) Anim = URideAnim::TakeOver(Skin); bShown = true; Wear(As); return bool(*this);
}

void FRidePerson::Wear(const Ride::Self& As)
{
	Worn = As; Tall = Ride::TallOf(As.Is()); if (!Actor || !bOurs) return; const FString Kind = As.bGirl ? TEXT("Girl") : TEXT("Guy"); const auto& Of = As.Is().Of; const auto Nr = [&Of](Ride::Character::Part P) { return FString::FromInt(Of[size_t(P)]); }; using P = Ride::Character;
	// Hair and beard: another groom, with the binding that fits it to this face. Nothing written down for a choice means none, as for somebody bald or shaven.
	TArray<UGroomComponent*> Grooms; Actor->GetComponents(Grooms); for (UGroomComponent* G : Grooms) for (const auto& [Part, Word] : {TPair<P::Part, const TCHAR*>{P::Hair, TEXT("hair")}, TPair<P::Part, const TCHAR*>{P::Beard, TEXT("beard")}}) { if (!G->GetName().StartsWith(Word, ESearchCase::IgnoreCase) || (As.bGirl && Part == P::Beard)) continue; UGroomAsset* A = Asset<UGroomAsset>(FString(Word) + TEXT(" ") + Kind + TEXT(" ") + Nr(Part)); UGroomBindingAsset* B = Asset<UGroomBindingAsset>(FString(Word) + TEXT(" on ") + Who + TEXT(" ") + Nr(Part)); G->SetGroomAsset(A && B ? A : nullptr, A && B ? B : nullptr); }
	// Clothes: every piece is a mesh for the part of the actor that has its name; and for a girl's make-up another skin for the face.
	TArray<USkeletalMeshComponent*> Skins; Actor->GetComponents(Skins); for (USkeletalMeshComponent* C : Skins) { if (USkeletalMesh* M = Asset<USkeletalMesh>(TEXT("clothes ") + Kind + TEXT(" ") + Nr(P::Clothes) + TEXT(" ") + C->GetName())) { C->SetSkeletalMesh(M); C->EmptyOverrideMaterials(); if (Skin && C != Skin) C->SetLeaderPoseComponent(Skin); } if (As.bGirl) for (int32 K = 0; K < C->GetNumMaterials(); K++) if (UMaterialInterface* M = Asset<UMaterialInterface>(TEXT("skin ") + Who + TEXT(" ") + Nr(P::Beard) + TEXT(" ") + C->GetName() + TEXT(" ") + FString::FromInt(K))) C->SetMaterial(K, M); }
	// Colours, under whatever names the materials have for them.
	const auto& Rows = Ride::PersonRows(As.bGirl); const auto Ink = [&](P::Part Part) { const uint32 N = Rows[size_t(Part)].Inks[size_t(Of[size_t(Part)])]; return FLinearColor::FromSRGBColor(FColor(uint8(N >> 16), uint8(N >> 8), uint8(N))); }; TArray<UMeshComponent*> All; Actor->GetComponents(All);
	for (UMeshComponent* C : All) for (int32 K = 0; K < C->GetNumMaterials(); K++)
	{
		UMaterialInterface* M = C->GetMaterial(K); if (!M) continue; UMaterialInstanceDynamic* I = Cast<UMaterialInstanceDynamic>(M); const auto Set = [&](P::Part Part, const TCHAR* Word) { const FString* Named = Known().Find(FString(TEXT("ink ")) + Word); if (!Named) return; TArray<FString> Each; Named->ParseIntoArray(Each, TEXT(",")); for (const FString& N : Each) { FLinearColor Now; if (!M->GetVectorParameterValue(FName(*N), Now)) continue; if (!I) { I = UMaterialInstanceDynamic::Create(M, C); C->SetMaterial(K, I); } I->SetVectorParameterValue(FName(*N), Ink(Part)); } };
		Set(P::HairInk, TEXT("hair")); Set(P::Top, TEXT("top")); Set(P::Bottom, TEXT("bottom")); Set(P::Shoes, TEXT("shoes"));
	}
}

const Ride::Body* FRidePerson::Rest() const { return Anim ? &Anim->Bones.Rest : nullptr; }
void FRidePerson::Move(const Ride::Poser& Pose, const Ride::Frame3& Body) { if (!*this) return; Anim->Set(Pose.S); FTransform T = Anim->Bones.InWorld(Body); T.SetScale3D(FVector(Tall)); Skin->SetWorldTransform(T); }
void FRidePerson::Show(bool bOn) { if (Actor && bOn != bShown) { bShown = bOn; Actor->SetActorHiddenInGame(!bOn); } }
void FRidePerson::Headless(bool bOn)
{
	if (!Actor || bOn == bNoHead) return; bNoHead = bOn; TArray<UPrimitiveComponent*> All; Actor->GetComponents(All); for (UPrimitiveComponent* C : All) { const FString N = C->GetName(); if (C != Skin && (N.Contains(TEXT("Face")) || N.Contains(TEXT("Hair")) || N.Contains(TEXT("Beard")) || N.Contains(TEXT("Mustache")) || N.Contains(TEXT("Eyebrows")) || N.Contains(TEXT("Eyelashes")) || N.Contains(TEXT("Fuzz")) || N.Contains(TEXT("Head")))) { C->SetCastHiddenShadow(bOn); C->SetVisibility(!bOn); } }
}
void FRidePerson::Drop() { bNoHead = false; if (Actor && IsValid(Actor)) Actor->Destroy(); Actor = nullptr; Skin = nullptr; Anim = nullptr; Who.Reset(); }
void FRidePerson::AddReferencedObjects(FReferenceCollector& C) { C.AddReferencedObject(Actor); C.AddReferencedObject(Skin); C.AddReferencedObject(Anim); }
