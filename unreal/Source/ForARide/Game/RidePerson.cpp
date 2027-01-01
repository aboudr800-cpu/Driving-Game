#include "Game/RidePerson.h"
#include "Components/LocalLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/AssetManager.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StreamableManager.h"
#include "Engine/World.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "Game/RideBody.h"
#include "Game/RideUnits.h"
#include "GameFramework/Actor.h"
#include "GroomAsset.h"
#include "GroomBindingAsset.h"
#include "GroomComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UObject/UObjectIterator.h"

// Data/people.txt: a few words and what they stand for, one to a line, such as "hair Guy 2 = /Game/...". Read once.
static const TMap<FString, FString>& Known()
{
	static const TMap<FString, FString> All = [] { TMap<FString, FString> M; TArray<FString> Lines; if (FFileHelper::LoadFileToStringArray(Lines, *(FPaths::ProjectDir() / TEXT("Data/people.txt")))) for (const FString& L : Lines) { FString Key, Value; if (L.Split(TEXT(" = "), &Key, &Value)) M.Add(Key.TrimStartAndEnd(), Value.TrimStartAndEnd()); } return M; }(); return All;
}
template <class T> static T* Asset(const FString& Key) { const FString* Path = Known().Find(Key); return Path ? LoadObject<T>(nullptr, **Path, nullptr, LOAD_NoWarn | LOAD_Quiet) : nullptr; }

bool FRidePerson::Lacks(bool bGirl, Ride::Character::Part Part)
{
	using P = Ride::Character; const FString Kind = bGirl ? TEXT("Girl") : TEXT("Guy"); const auto Any = [](const FString& Start) { for (const auto& [Key, Value] : Known()) if (Key.StartsWith(Start)) return true; return false; }; if (!Any(TEXT("person ") + Kind)) return false; // nobody was made: then all of it is only for later
	switch (Part) { case P::Hair: case P::HairInk: return !Any(TEXT("hair ") + Kind); case P::Beard: return bGirl ? !Any(TEXT("skin Girl")) : !Any(TEXT("beard Guy")); case P::Clothes: return !Any(TEXT("clothes ") + Kind); case P::Top: return !Any(TEXT("ink top")); case P::Bottom: return !Any(TEXT("ink bottom")); case P::Shoes: return !Any(TEXT("ink shoes")); default: return false; }
}

// The colours of PersonRows as hair and as eyebrows have them, given outright as the material's dye with no pigment under it. Mixed from the two pigments, as until 31 December 2026, every colour but black turns orange: they swallow blue three times as much as red, thin eyebrows show it most, and under a blue or pink dye they win. Dark: the nearest that pigment alone gets to, for a material that knows no dye. Eyebrows are darker and duller than the hair, gray later, and are never blue.
static void Dye(UMeshComponent* C, int32 Slot, UMaterialInterface* M, UMaterialInstanceDynamic* I, int Which)
{
	struct Tint { FLinearColor Hair, Brow; float Dark, BrowDark, White; }; static const Tint All[] = {
		{{.010f, .0085f, .0075f}, {.012f, .010f, .009f}, .75f, .70f, 0}, {{.028f, .018f, .012f}, {.022f, .015f, .011f}, .48f, .52f, 0}, {{.062f, .038f, .024f}, {.040f, .026f, .018f}, .30f, .38f, 0}, {{.130f, .082f, .050f}, {.068f, .045f, .031f}, .18f, .28f, 0},
		{{.220f, .150f, .092f}, {.095f, .066f, .046f}, .12f, .22f, 0}, {{.400f, .290f, .180f}, {.130f, .094f, .066f}, .06f, .18f, 0}, {{.200f, .066f, .028f}, {.090f, .042f, .026f}, .18f, .25f, 0}, {{.085f, .080f, .076f}, {.060f, .056f, .053f}, .20f, .28f, .4f},
		{{.600f, .580f, .540f}, {.280f, .268f, .250f}, .02f, .08f, .5f}, {{.025f, .090f, .360f}, {.030f, .023f, .019f}, .18f, .45f, 0}, {{.520f, .075f, .260f}, {.045f, .031f, .024f}, .04f, .36f, 0}};
	const FString N = C->GetName(); if (N.StartsWith(TEXT("Eyelashes")) || N.StartsWith(TEXT("Fuzz")) || N.StartsWith(TEXT("Peachfuzz"))) return; const bool bBrow = N.StartsWith(TEXT("Eyebrows")); const Tint& T = All[FMath::Clamp(Which, 0, int(UE_ARRAY_COUNT(All)) - 1)];
	if (!I) { I = UMaterialInstanceDynamic::Create(M, C); C->SetMaterial(Slot, I); } TArray<FMaterialParameterInfo> Named; TArray<FGuid> Ids; M->GetAllVectorParameterInfo(Named, Ids); bool bDyed = false;
	for (const FMaterialParameterInfo& P : Named) { const FString Is = P.Name.ToString(); if (!Is.Contains(TEXT("dye")) || Is.Contains(TEXT("ombre")) || Is.Contains(TEXT("highlight")) || Is.Contains(TEXT("region"))) continue; I->SetVectorParameterValue(P.Name, bBrow ? T.Brow : T.Hair); bDyed = true; }
	I->SetScalarParameterValue(TEXT("hairMelanin"), bDyed ? 0.f : bBrow ? T.BrowDark : T.Dark); I->SetScalarParameterValue(TEXT("hairRedness"), !bDyed && Which == 6 ? .7f : 0.f); I->SetScalarParameterValue(TEXT("WhiteAmount"), bBrow ? T.White * .35f : T.White);
	static bool bTold = false; if (!bTold) { bTold = true; FString All_; for (const FMaterialParameterInfo& P : Named) All_ += P.Name.ToString() + TEXT(" "); Named.Reset(); Ids.Reset(); M->GetAllScalarParameterInfo(Named, Ids); All_ += TEXT("| "); for (const FMaterialParameterInfo& P : Named) All_ += P.Name.ToString() + TEXT(" "); UE_LOG(LogTemp, Display, TEXT("Ride hair: dye %s; %s knows %s"), bDyed ? TEXT("found") : TEXT("NOT FOUND, pigment only"), *M->GetName(), *All_); }
}

// Everything Bring and Wear are about to ask for, read from the disk in the background. Somebody else's body, face and clothes take a second or two, and the game stood still for as long.
bool FRidePerson::Waits(const FString& Name, const Ride::Self& As)
{
	using P = Ride::Character; const FString Kind = As.bGirl ? TEXT("Girl") : TEXT("Guy"); const auto& Of = As.Is().Of; const auto Nr = [&Of](P::Part Part) { return FString::FromInt(Of[size_t(Part)]); }; FString Set = Name + TEXT(" ") + Nr(P::Clothes) + TEXT(" "); if (!Known().Contains(TEXT("clothes ") + Set + TEXT("0"))) Set = Name + TEXT(" 0 ");
	TArray<FString> Keys = {TEXT("person ") + Name, TEXT("body ") + Set.TrimEnd()}; for (int32 K = 0; K < 8; K++) Keys.Add(TEXT("clothes ") + Set + FString::FromInt(K)); for (const auto& [Part, Word] : {TPair<P::Part, const TCHAR*>{P::Hair, TEXT("hair")}, TPair<P::Part, const TCHAR*>{P::Beard, TEXT("beard")}, TPair<P::Part, const TCHAR*>{P::Beard, TEXT("mustache")}}) { Keys.Add(FString(Word) + TEXT(" ") + Kind + TEXT(" ") + Nr(Part)); Keys.Add(FString(Word) + TEXT(" on ") + Name + TEXT(" ") + Nr(Part)); }
	TArray<FSoftObjectPath> Paths; FString All; for (const FString& Key : Keys) if (const FString* Path = Known().Find(Key)) { Paths.Emplace(*Path); All += *Path; } if (Paths.IsEmpty()) return false;
	if (All != ComingAre) { ComingAre = All; Coming = UAssetManager::GetStreamableManager().RequestAsyncLoad(MoveTemp(Paths), FStreamableDelegate(), FStreamableManager::AsyncLoadHighPriority); } return Coming.IsValid() && Coming->IsLoadingInProgress();
}

int32 FRidePerson::Fines = 0; bool FRidePerson::bCrowd = false;
// Everybody who moves is built anew with every picture for the rays that light and mirrors are made with, faces and all, which adds up with two dozen people. From nine metres on nobody sees them missing there: what is on the screen is mirrored all the same. Had: what each part of them casts and shows by itself, since lashes and down never did.
// Most lamps of the world throw no shadows. Skin is dark by itself on the side turned away from a lamp, but hair lets light through: a beard and eyebrows shone white in a dark face when the lamp was behind the head. So whoever has such a lamp behind them wears them on a light channel that only lamps with shadows reach, where the head is in the way as it should be.
void FRidePerson::Whiskers(AActor* Of, const USkeletalMeshComponent* Body, const FRideBones& Bones, const Ride::Stance& Now)
{
	const UWorld* const W = Of ? Of->GetWorld() : nullptr; if (!W || !Body || !Bones.bGood) return; const double T = W->GetRealTimeSeconds(); struct FLamp { TWeakObjectPtr<ULocalLightComponent> C; }; static TArray<FLamp> Bare; static double Listed = -99; static TMap<TWeakObjectPtr<AActor>, double> Done;
	if (T < Listed) { Listed = -99; Done.Reset(); } double& Last = Done.FindOrAdd(Of, -99); if (T - Last < .3) return; Last = T;
	if (T - Listed > 2)
	{
		Listed = T; Bare.Reset(); for (auto It = Done.CreateIterator(); It; ++It) if (!It.Key().IsValid()) It.RemoveCurrent();
		for (TObjectIterator<ULightComponent> It; It; ++It) { ULightComponent* const L = *It; if (L->GetWorld() != W || !L->IsRegistered()) continue; const bool bShades = L->CastShadows; if (bool(L->LightingChannels.bChannel1) != bShades) L->SetLightingChannels(L->LightingChannels.bChannel0, bShades, L->LightingChannels.bChannel2); if (ULocalLightComponent* const C = Cast<ULocalLightComponent>(L); C && !bShades) Bare.Add({C}); }
	}
	const size_t H = size_t(Ride::Joint::Head); const FTransform& To = Body->GetComponentTransform(); const FVector Face = To.TransformVectorNoScale(Bones.ToMesh(Now.Turn[H].Turn({0, 0, -1}))).GetSafeNormal(), At = To.TransformPosition(Bones.ToMesh(Now.At[H] + Now.Turn[H].Turn({0, .05, -.09})) * 100); double Front = 0, Behind = 0;
	for (const FLamp& B : Bare) if (const ULocalLightComponent* const C = B.C.Get(); C && C->IsVisible() && C->Intensity > 0) { const FVector D = C->GetComponentLocation() - At; const double Far = D.Size(); if (Far > C->AttenuationRadius) continue; if (const USpotLightComponent* const S = Cast<USpotLightComponent>(C); S && (S->GetForwardVector() | -D) < Far * FMath::Cos(FMath::DegreesToRadians(S->OuterConeAngle))) continue; const double Much = FMath::Square(1 - FMath::Square(FMath::Square(Far / C->AttenuationRadius))) * C->ComputeLightBrightness() / FMath::Max(900., Far * Far), Way = (D | Face) / FMath::Max(1., Far); (Way < .05 ? Behind : Front) += Much * FMath::Min(1., FMath::Abs(Way) + .3); }
	const bool bHide = Behind > .25 * Front && Behind > 0; TArray<UGroomComponent*> All; Of->GetComponents(All); for (UGroomComponent* G : All) { const FString N = G->GetName(); if (!N.StartsWith(TEXT("Beard")) && !N.StartsWith(TEXT("Mustache")) && !N.StartsWith(TEXT("Eyebrows")) && !N.StartsWith(TEXT("Fuzz")) && !N.StartsWith(TEXT("Peachfuzz")) && !N.StartsWith(TEXT("Eyelashes"))) continue; if (bool(G->LightingChannels.bChannel0) == bHide) G->SetLightingChannels(!bHide, true, false); }
}
void FRidePerson::Thrift(double Far)
{
	const bool bRays = Far < (bMirrored ? 10 : 8.5), bShade = !bCrowd || Far < (bShades ? 14 : 12); if (!Actor || (bRays == bMirrored && bShade == bShades)) return; bMirrored = bRays; bShades = bShade; if (Had.IsEmpty()) { TArray<UPrimitiveComponent*> All; Actor->GetComponents(All); for (UPrimitiveComponent* C : All) if (C->bVisibleInRayTracing || C->CastShadow) Had.Add({C, bool(C->bVisibleInRayTracing), bool(C->CastShadow)}); }
	for (const FHad& H : Had) if (UPrimitiveComponent* const C = H.C.Get()) { if (H.bRays) C->SetVisibleInRayTracing(bRays); if (H.bShade) C->SetCastShadow(bShade); }
}
void FRidePerson::Fine(bool bOn)
{
	if (bOn != bFine) Fines += bOn ? 1 : -1; bFine = bOn; if (!Actor || !IsValid(Actor)) return; TArray<UGroomComponent*> Grooms; Actor->GetComponents(Grooms); for (UGroomComponent* G : Grooms) if (G->bUseCards == bOn) G->SetUseCards(!bOn);
}

bool FRidePerson::Bring(UWorld* World, const Ride::Self& As, int32 Nr)
{
	const FString Kind = As.bGirl ? TEXT("Girl") : TEXT("Guy"), Name = Kind + FString::FromInt(As.Is().Of[Ride::Character::Face] + 1); if (*this && bOurs && (Who != Name || !(Worn == As)) && Waits(Name, As)) return true; /* whoever stands there stays until the next one is ready */ bSoon = !Actor && Nr != Own /* that one comes while the map opens */ && World && World->IsGameWorld() && Known().Contains(TEXT("person ") + Name) && Waits(Name, As); if (bSoon) return false; if (Actor && (Who == Name || !bOurs)) { if (!(Worn == As)) Wear(As); return bool(*this); }
	Drop(); if (!World) return false; UClass* C = Asset<UClass>(TEXT("person ") + Name); bOurs = C != nullptr; Who = Name; if (!C) C = Asset<UClass>(TEXT("person ") + Kind + TEXT("1"));
	for (const FString& N : {FString::Printf(TEXT("Friend%d"), Nr), FString(TEXT("Friend")), FString(Nr % 2 ? TEXT("Dealer") : TEXT("Clerk"))}) if (!C) C = LoadObject<UClass>(nullptr, *FString::Printf(TEXT("/Game/MetaHumans/%s/BP_%s.BP_%s_C"), *N, *N, *N), nullptr, LOAD_NoWarn | LOAD_Quiet); if (!C) return false;
	FActorSpawnParameters S; S.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn; Actor = World->SpawnActor<AActor>(C, FTransform::Identity, S); if (!Actor) return false; Actor->SetActorEnableCollision(false); TArray<USkeletalMeshComponent*> Skins; Actor->GetComponents(Skins); for (USkeletalMeshComponent* B : Skins) if (B->GetName().Equals(TEXT("Body"))) Skin = B; if (Skin) Anim = URideAnim::TakeOver(Skin); bShown = true; Fine(false); Wear(As); return bool(*this);
}

void FRidePerson::Wear(const Ride::Self& As)
{
	Worn = As; Tall = Ride::TallOf(As.Is()); if (!Actor || !bOurs) return; Thrift(0); Had.Reset(); /* other clothes are other parts */ const FString Kind = As.bGirl ? TEXT("Girl") : TEXT("Guy"); const auto& Of = As.Is().Of; const auto Nr = [&Of](Ride::Character::Part P) { return FString::FromInt(Of[size_t(P)]); }; using P = Ride::Character;
	// Hair and beard: another groom, with the binding that fits it to this face. Nothing written down for a choice means none, as for somebody bald or shaven.
	TArray<UGroomComponent*> Grooms; Actor->GetComponents(Grooms); for (UGroomComponent* G : Grooms) for (const auto& [Part, Word] : {TPair<P::Part, const TCHAR*>{P::Hair, TEXT("hair")}, TPair<P::Part, const TCHAR*>{P::Beard, TEXT("beard")}, TPair<P::Part, const TCHAR*>{P::Beard, TEXT("mustache")}})
	{
		if (!G->GetName().StartsWith(Word, ESearchCase::IgnoreCase) || (As.bGirl && Part == P::Beard)) continue; UGroomAsset* A = Asset<UGroomAsset>(FString(Word) + TEXT(" ") + Kind + TEXT(" ") + Nr(Part)); UGroomBindingAsset* B = Asset<UGroomBindingAsset>(FString(Word) + TEXT(" on ") + Who + TEXT(" ") + Nr(Part));
		if (G->GroomAsset == (A && B ? A : nullptr)) continue; G->EmptyOverrideMaterials(); G->SetGroomAsset(A && B ? A : nullptr, A && B ? B : nullptr); // those were the last one's
	}
	// Clothes: a mesh for each piece, cut to this person's body, and the body without the skin that is under them. An outfit nobody made for this person: the first one, or whatever they were built with.
	TArray<USkeletalMeshComponent*> Skins; Actor->GetComponents(Skins); FString Set_ = Who + TEXT(" ") + Nr(P::Clothes) + TEXT(" "); if (!Known().Contains(TEXT("clothes ") + Set_ + TEXT("0"))) Set_ = Who + TEXT(" 0 ");
	if (Skin && Known().Contains(TEXT("clothes ") + Set_ + TEXT("0")))
	{
		TArray<USkeletalMeshComponent*> Pieces; for (USkeletalMeshComponent* C : Skins) if (C->GetName().StartsWith(TEXT("SkeletalMesh"))) Pieces.Add(C); // so Unreal calls them, however many somebody was built with
		if (USkeletalMesh* M = Asset<USkeletalMesh>(TEXT("body ") + Set_.TrimEnd()); M && Skin->GetSkeletalMeshAsset() != M) { Skin->EmptyOverrideMaterials(); Skin->SetSkeletalMesh(M); Anim = URideAnim::TakeOver(Skin); }
		for (int32 K = 0; K < FMath::Max(Pieces.Num(), 4); K++)
		{
			USkeletalMesh* M = Asset<USkeletalMesh>(TEXT("clothes ") + Set_ + FString::FromInt(K)); USkeletalMeshComponent* C = Pieces.IsValidIndex(K) ? Pieces[K] : nullptr; if (!C && !M) continue;
			if (!C) { C = NewObject<USkeletalMeshComponent>(Actor, *FString::Printf(TEXT("SkeletalMeshMore%d"), K)); C->SetupAttachment(Skin); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->RegisterComponent(); Actor->AddInstanceComponent(C); }
			C->EmptyOverrideMaterials(); C->SetSkeletalMesh(M); if (M) C->SetLeaderPoseComponent(Skin);
		}
		Actor->GetComponents(Skins); // the new ones too
	}
	if (As.bGirl) for (USkeletalMeshComponent* C : Skins) for (int32 K = 0; K < C->GetNumMaterials(); K++) if (UMaterialInterface* M = Asset<UMaterialInterface>(TEXT("skin ") + Who + TEXT(" ") + Nr(P::Beard) + TEXT(" ") + C->GetName() + TEXT(" ") + FString::FromInt(K))) C->SetMaterial(K, M); // make-up: another skin for the face
	if (Anim) for (const USkeletalMeshComponent* C : Skins) if (C->GetName().Equals(TEXT("Face"))) Anim->Bones.Kiss(C->GetSkeletalMeshAsset()); // where a bottle or a cigarette has to go
	// Colours, under whatever names the materials have for them.
	const auto& Rows = Ride::PersonRows(As.bGirl); const auto Ink = [&](P::Part Part) { const uint32 N = Rows[size_t(Part)].Inks[size_t(Of[size_t(Part)])]; return FLinearColor::FromSRGBColor(FColor(uint8(N >> 16), uint8(N >> 8), uint8(N))); }; TArray<UMeshComponent*> All; Actor->GetComponents(All);
	for (UMeshComponent* C : All) for (int32 K = 0; K < C->GetNumMaterials(); K++)
	{
		UMaterialInterface* M = C->GetMaterial(K); if (!M) continue; UMaterialInstanceDynamic* I = Cast<UMaterialInstanceDynamic>(M); const FString Named_ = I && I->Parent ? I->Parent->GetName() : M->GetName(); /* "diffuse_color_1@Shirt": only of a material with that in its name */ const auto Set = [&](P::Part Part, const TCHAR* Word) { const FString* Named = Known().Find(FString(TEXT("ink ")) + Word); if (!Named) return; TArray<FString> Each; Named->ParseIntoArray(Each, TEXT(",")); for (FString N : Each) { FString Of_; if (N.Split(TEXT("@"), &N, &Of_) && !Named_.Contains(Of_)) continue; FLinearColor Now; if (!M->GetVectorParameterValue(FName(*N), Now)) continue; if (!I) { I = UMaterialInstanceDynamic::Create(M, C); C->SetMaterial(K, I); } I->SetVectorParameterValue(FName(*N), Ink(Part)); } };
		if (Cast<UGroomComponent>(C)) Dye(C, K, M, I, Of[P::HairInk]); Set(P::Top, TEXT("top")); Set(P::Bottom, TEXT("bottom")); Set(P::Shoes, TEXT("shoes"));
		// The picture of a pair of jeans is blue, worn to yellow, and that shows through any other colour: grey, tan, olive and white ones are made from a copy without its dye, whose light is the brightest of the three colours.
		UTexture* Denim = nullptr; FLinearColor By; const UMaterialInterface* const Sewn = I ? I->Parent.Get() : nullptr; if (!Sewn || !Named_.Contains(TEXT("Jeans_")) || !Sewn->GetTextureParameterValue(TEXT("Diffuse"), Denim) || !Denim || !Sewn->GetVectorParameterValue(TEXT("div_fabric"), By)) continue;
		const FLinearColor Now = Ink(P::Bottom); UTexture* const Plain = Now.B > Now.R * 1.35f && Now.B > Now.G * 1.1f ? nullptr : Asset<UTexture>(TEXT("undyed ") + Denim->GetPathName()); const float Top = FMath::Max3(By.R, By.G, By.B); I->SetTextureParameterValue(TEXT("Diffuse"), Plain ? Plain : Denim); I->SetVectorParameterValue(TEXT("div_fabric"), Plain ? FLinearColor(Top, Top, Top, By.A) : By);
	}
}

const FRideBones* FRidePerson::Bones() const { return Anim ? &Anim->Bones : nullptr; }
FTransform FRidePerson::HeadNow() const
{
	if (!*this) return FTransform::Identity; const size_t H = size_t(Ride::Joint::Head); const FRideBones& B = Anim->Bones; const FQuat Q = B.ToMesh(Anim->Want.Turn[H]).GetNormalized(); return FTransform(Q, B.ToMesh(Anim->Want.At[H]) * 100 - Q.RotateVector(B.ToMesh(B.Rest.At[H]) * 100)) * Skin->GetComponentTransform();
}
void FRidePerson::Settle() { if (!*this) return; Skin->TickAnimation(0, false); Skin->RefreshBoneTransforms(); }
const Ride::Body* FRidePerson::Rest() const { return Anim ? &Anim->Bones.Rest : nullptr; }
void FRidePerson::Move(const Ride::Poser& Pose, const Ride::Frame3& Body) { if (!*this) return; Anim->Set(Pose.S); FTransform T = Anim->Bones.InWorld(Body); T.SetScale3D(FVector(Tall)); Skin->SetWorldTransform(T); if (bShown) Whiskers(Actor, Skin, Anim->Bones, Pose.S);
	const UWorld* const W = Actor->GetWorld(); const APlayerController* const P = W && W->IsGameWorld() ? W->GetFirstPlayerController() : nullptr; if (!P || !P->PlayerCameraManager || W->GetRealTimeSeconds() - Looked < .25) return; Looked = W->GetRealTimeSeconds();
	const FVector To = T.GetLocation() + FVector(0, 0, 160 * Tall) - P->PlayerCameraManager->GetCameraLocation(); const double Far = To.Size() / 100 * FMath::Tan(FMath::DegreesToRadians(P->PlayerCameraManager->GetFOVAngle() / 2)); const bool bAhead = (To | P->PlayerCameraManager->GetCameraRotation().Vector()) > -30;
	if (const bool bWant = !bNoHead && bShown && bAhead && Far < (bCrowd ? (bFine ? 1.3 : 1) : bFine ? 2.6 : 2) && (bFine || Fines < (bCrowd ? 1 : 2)); bWant != bFine) Fine(bWant); // Far: as if through a lens of ninety degrees
	if (!bNoHead) Thrift(To.Size() / 100);
}
void FRidePerson::Show(bool bOn) { if (Actor && bOn != bShown) { bShown = bOn; Actor->SetActorHiddenInGame(!bOn); } }
void FRidePerson::Headless(bool bOn)
{
	if (!Actor || bOn == bNoHead) return; bNoHead = bOn; if (const APlayerController* P = Actor->GetWorld()->GetFirstPlayerController()) Actor->SetOwner(P->GetViewTarget()); TArray<UPrimitiveComponent*> All; Actor->GetComponents(All); for (UPrimitiveComponent* C : All) { const FString N = C->GetName(); if (C != Skin && (N.Contains(TEXT("Face")) || N.Contains(TEXT("Hair")) || N.Contains(TEXT("Beard")) || N.Contains(TEXT("Mustache")) || N.Contains(TEXT("Eyebrows")) || N.Contains(TEXT("Eyelashes")) || N.Contains(TEXT("Fuzz")) || N.Contains(TEXT("Head")))) { C->SetCastHiddenShadow(bOn); C->SetOwnerNoSee(bOn); /* not hidden: mirrors and the phone's camera do see it */ } }
}
void FRidePerson::Talk(double Open)
{
	if (!*this || (Open <= 0 && !Mouth) || bNoMouth) return; if (!Mouth) { TArray<USkeletalMeshComponent*> All; Actor->GetComponents(All); for (USkeletalMeshComponent* C : All) if (C->GetName().Equals(TEXT("Face"))) Mouth = URideMouth::TakeOver(C, Skin, Anim->Bones); if (!Mouth) { bNoMouth = true; UE_LOG(LogTemp, Warning, TEXT("%s has no jaw to speak with"), *Who); return; } }
	const double Dt = Actor->GetWorld() ? double(Actor->GetWorld()->GetDeltaSeconds()) : .016; Opens += (Open - Opens) * (1 - FMath::Exp(-Dt * 26)); Mouth->Open = Opens; Quiet = Open > .02 ? 0 : Quiet + Dt; if (Quiet > 1.5) { Mouth->GiveBack(); Mouth = nullptr; Opens = Quiet = 0; }
}
void FRidePerson::Drop() { if (bFine) Fine(false); bNoHead = false; bMirrored = bShades = true; Had.Reset(); Mouth = nullptr; bNoMouth = false; Opens = Quiet = 0; if (Actor && IsValid(Actor)) Actor->Destroy(); Actor = nullptr; Skin = nullptr; Anim = nullptr; Who.Reset(); }
void FRidePerson::AddReferencedObjects(FReferenceCollector& C) { C.AddReferencedObject(Actor); C.AddReferencedObject(Skin); C.AddReferencedObject(Anim); C.AddReferencedObject(Mouth); }
