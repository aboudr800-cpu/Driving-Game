#include "Game/RideStore.h"
#include "Camera/CameraComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/RectLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/ObjectLibrary.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Game/RideBody.h"
#include "Game/RidePerson.h"
#include "Game/RideUnits.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

static const TCHAR* const Creased[15] = {TEXT("Bill0"), TEXT("Bill1"), TEXT("Bill2"), TEXT("Lap0"), TEXT("Lap1"), TEXT("Lap2"), TEXT("Bill0"), TEXT("Bill1"), TEXT("Bill2"), TEXT("LapBack0"), TEXT("LapBack1"), TEXT("LapBack2"), TEXT("Twenty0"), TEXT("Twenty1"), TEXT("Twenty2")};
// The things' meshes: X is their front (Out), Y the opposite of their right, Z up.
static FTransform Placed(const Ride::Frame3& F, const FVector& Size = FVector::OneVector) { return FTransform(FMatrix(Ride::WayToUnreal(F.Out), -Ride::WayToUnreal(F.Right), Ride::WayToUnreal(F.Up), FVector::ZeroVector).ToQuat(), Ride::ToUnreal(F.At), Size); }
static const TCHAR* const ShopFolk[] = {TEXT("/Game/MetaHumans/Clerk/BP_Clerk.BP_Clerk_C"), TEXT("/Game/MetaHumans/Dealer/BP_Dealer.BP_Dealer_C")};
// Everything one of them wears: shoes, trousers, top, each a mesh of its own beside the body.
static TArray<USkeletalMesh*> Wardrobe(int32 K)
{
	const FString Name = K ? TEXT("Dealer") : TEXT("Clerk"); TArray<USkeletalMesh*> All; for (int32 N = 1; N < 9; N++) { const FString Is = Name + TEXT("_Outfits") + (N > 1 ? FString::Printf(TEXT("_%d"), N) : FString()); USkeletalMesh* const M = LoadObject<USkeletalMesh>(nullptr, *FString::Printf(TEXT("/Game/MetaHumans/%s/%s/Clothing/%s.%s"), *Name, *Name, *Is, *Is), nullptr, LOAD_NoWarn | LOAD_Quiet); if (!M) break; All.Add(M); }
	return All;
}
static UStaticMesh* Mesh(const FString& Name) { return LoadObject<UStaticMesh>(nullptr, *(Name.StartsWith(TEXT("/")) ? Name : TEXT("/Game/Store/SM_") + Name + TEXT(".SM_") + Name), nullptr, LOAD_NoWarn | LOAD_Quiet); }

FRideStore::Piece FRideStore::Make(const TCHAR* Name, const TCHAR* Alive)
{
	Piece P; UStaticMesh* M = Mesh(Name); if (!M || !Mine.IsValid()) return P; AActor* O = Mine.Get(); P.C = NewObject<UStaticMeshComponent>(O); P.C->SetupAttachment(O->GetRootComponent()); P.C->SetUsingAbsoluteLocation(true); P.C->SetUsingAbsoluteRotation(true); P.C->SetUsingAbsoluteScale(true); P.C->SetStaticMesh(M); P.C->SetCollisionEnabled(ECollisionEnabled::NoCollision); P.C->SetVisibility(false); P.C->RegisterComponent();
	if (Alive) if (const int32 Slot = P.C->GetMaterialIndex(Alive); Slot != INDEX_NONE) P.M = P.C->CreateDynamicMaterialInstance(Slot); return P;
}
void FRideStore::Put(const Piece& P, bool bOn, const Ride::Frame3& F, const Ride::Vec& Off, const FVector& Size, double Tilt)
{
	if (!P.C) return; P.C->SetVisibility(bOn); if (!bOn) return; Ride::Frame3 G = F; G.At = F.Of(Off); if (Tilt != 0) { const double Cs = FMath::Cos(Tilt), Sn = FMath::Sin(Tilt); G.Right = F.Right * Cs + F.Up * Sn; G.Up = F.Up * Cs - F.Right * Sn; } P.C->SetWorldTransform(Placed(G, Size));
}
UInstancedStaticMeshComponent* FRideStore::Many(const FString& Name, int32 Numbers)
{
	UStaticMesh* M = Mesh(Name); if (!M || !Mine.IsValid()) return nullptr; AActor* O = Mine.Get(); UInstancedStaticMeshComponent* C = NewObject<UInstancedStaticMeshComponent>(O); C->SetupAttachment(O->GetRootComponent()); C->SetMobility(EComponentMobility::Movable); C->SetUsingAbsoluteLocation(true); C->SetUsingAbsoluteRotation(true); C->SetUsingAbsoluteScale(true); C->SetStaticMesh(M); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->NumCustomDataFloats = Numbers; C->RegisterComponent(); C->SetWorldTransform(FTransform::Identity); return C;
}

// Whatever a hand can hold.
void FRideStore::Things(AActor* Owner)
{
	static const TCHAR* const Of[] = {TEXT("Bottle0"), TEXT("Bottle1"), TEXT("Bottle2"), TEXT("Bottle3"), TEXT("Bottle4"), TEXT("Bottle5"), TEXT("Cap0"), TEXT("Cap1"), TEXT("Cap2")}; static const TCHAR* const Glass[] = {TEXT("glass_corona"), TEXT("glass_heineken"), TEXT("glass_budlight"), TEXT("glass_tumbler"), TEXT("glass_tumbler"), TEXT("glass_tumbler")}; for (int32 K = 0; K < 6; K++) Bottle[K] = Make(Of[K], Glass[K]); for (int32 K = 0; K < 3; K++) Cap[K] = Make(Of[K + 6]); Drink = Make(TEXT("DrinkFill"), TEXT("drink")); // the last three are the tumblers of the casino's bar
	Beer = Make(TEXT("BeerFill"), TEXT("beer")); Smoke[0] = Make(TEXT("Cigarette"), TEXT("cigarette")); Smoke[1] = Make(TEXT("Joint"), TEXT("joint")); Ash = Make(TEXT("CigAsh")); Glow = Make(TEXT("CigGlow"), TEXT("glow")); Pack = Make(TEXT("Pack")); PackOne = Make(TEXT("PackOne")); Flame = Make(TEXT("Flame"), TEXT("flame")); if (Flame.C) Flame.C->SetCastShadow(false);
	static const TCHAR* const Parts[] = {TEXT("LighterBody"), TEXT("LighterWheel"), TEXT("LighterHammer"), TEXT("LighterLid")}; for (int32 K = 0; K < 4; K++) Lighter[K] = Make(Parts[K]); for (int32 K = 0; K < 15; K++) if (K < 6 || K > 8) Notes[K] = Many(Creased[K]);
	const auto Lit = [&](TObjectPtr<UPointLightComponent>& L, float Reach, float Kelvin) { L = NewObject<UPointLightComponent>(Owner); L->SetupAttachment(Owner->GetRootComponent()); L->SetUsingAbsoluteLocation(true); L->SetIntensityUnits(ELightUnits::Candelas); L->SetIntensity(0); L->SetAttenuationRadius(Reach); L->SetSourceRadius(.5f); L->SetUseTemperature(true); L->SetTemperature(Kelvin); L->SetVisibility(false); L->RegisterComponent(); }; Lit(Fire, 260, 1900); Lit(Coal, 70, 1500); Coal->SetCastShadows(false);
	// Smoke: small sheets that turn to the eye, each with a thickness and a place in the noise of its own (M_Smoke).
	Puffs = Many(TEXT("/Engine/BasicShapes/Plane.Plane"), 3); if (Puffs) { if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/World/Materials/M_Smoke.M_Smoke"), nullptr, LOAD_NoWarn | LOAD_Quiet)) Puffs->SetMaterial(0, M); Puffs->SetCastShadow(false); }
}
void FRideStore::OpenHands(AActor* Owner) { Mine = Owner; Things(Owner); }
void FRideStore::Theirs(const Ride::Gaze& Eyes, const Ride::Vec& Moving, double Floor, float Seconds, Ride::StepSound* Ears, const FVector* From)
{
	Ride::HabitInput In; In.bUse = Habits.bUses; const int32 Many = FMath::Clamp(FMath::RoundToInt32(Seconds * 120), 1, 12); for (int32 K = 0; K < Many; K++) { Time += double(Seconds) / Many; Habits.Step(In, Eyes, Moving, [Floor](double, double) { return Floor; }, {.5 * FMath::Sin(Time * .11), 0, .4}, FMath::Min(double(Seconds) / Many, .02)); }
	if (Ears) for (const Ride::HabitSound H : Habits.Heard) Ears->Tell(Ride::Little(uint8(Ride::Little::Cap) + uint8(H))); Habits.Heard.clear(); Hands(Eyes, nullptr, false); { Ride::Gaze Seen = Eyes; if (From) Seen.At = Ride::FromUnreal(*From); Air(Seen); } // the puffs turn to whoever looks at them: turned to the smoker's own eyes they were flat sheets from the side
}

void FRideStore::Open(AActor* Owner, const FString& Map, TSharedPtr<Ride::StepSound> Ears)
{
	for (const TCHAR* const Path : {TEXT("/Game/Store"), TEXT("/Game/People")}) { UObjectLibrary* const L = UObjectLibrary::CreateLibrary(UObject::StaticClass(), false, false); L->LoadAssetDataFromPath(Path); L->LoadAssetsFromAssetData(); TArray<UObject*> Are; L->GetObjects(Are); for (UObject* A : Are) if (A) Ready.Add(TStrongObjectPtr<UObject>(A)); } for (const TCHAR* const P : {TEXT("/HairStrands/Emitters/StableSpringsSystem.StableSpringsSystem"), TEXT("/HairStrands/Emitters/StableRodsSystem.StableRodsSystem")}) if (UObject* A = LoadObject<UObject>(nullptr, P, nullptr, LOAD_NoWarn | LOAD_Quiet)) Ready.Add(TStrongObjectPtr<UObject>(A)); for (const TCHAR* const P : ShopFolk) if (UObject* A = LoadObject<UClass>(nullptr, P, nullptr, LOAD_NoWarn | LOAD_Quiet)) Ready.Add(TStrongObjectPtr<UObject>(A)); for (int32 K = 0; K < 2; K++) for (USkeletalMesh* M : Wardrobe(K)) Ready.Add(TStrongObjectPtr<UObject>(M)); // everything a shop needs, before the drive begins: read from disk on the way to one, it stopped the picture for most of a second
	Mine = Owner; Ears_ = Ears; const FString Data = FPaths::ProjectDir() / TEXT("Data"); FString Text; if (FFileHelper::LoadFileToString(Text, *(Data / Map.ToLower() + TEXT(".shops")))) for (const Ride::ShopPlace& P : Ride::ReadShops(TCHAR_TO_UTF8(*Text))) All.push_back(std::make_unique<Ride::Shop>(P));
	if (TArray<FString> Lines; !All.empty() && FFileHelper::LoadFileToStringArray(Lines, *(Data / TEXT("goods.txt"))))
	{
		int32 Which = -1; TArray<FTransform>* In = nullptr; TArray<FString> W; for (const FString& L : Lines) { L.ParseIntoArrayWS(W); if (W.Num() == 2 && W[0] == TEXT("shop")) Which = W[1] == TEXT("small") ? 1 : 0; else if (W.Num() == 3 && W[0] == TEXT("good") && Which >= 0) { In = &Goods[Which].Add(W[1]); In->Reserve(FCString::Atoi(*W[2])); } else if (W.Num() == 4 && In) In->Emplace(FRotator(0, FCString::Atod(*W[3]), 0), FVector(FCString::Atod(*W[0]), FCString::Atod(*W[1]), FCString::Atod(*W[2])) * 100); }
	}
	Things(Owner);
	if (USkeletalMesh* M = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/People/SK_arms.SK_arms"), nullptr, LOAD_NoWarn | LOAD_Quiet)) { Arms = NewObject<USkeletalMeshComponent>(Owner); Arms->SetupAttachment(Owner->GetRootComponent()); Arms->SetUsingAbsoluteLocation(true); Arms->SetUsingAbsoluteRotation(true); Arms->SetSkeletalMesh(M); Arms->SetCollisionEnabled(ECollisionEnabled::NoCollision); Arms->SetBoundsScale(4); Arms->SetVisibility(false); Arms->RegisterComponent(); ArmsMove = URideAnim::TakeOver(Arms); }
	Kept = FPaths::ProjectSavedDir() / TEXT("Pockets.txt"); if (FString Was; FFileHelper::LoadFileToString(Was, *Kept)) Habits.Has.Read(TCHAR_TO_UTF8(*Was));
	if (!All.empty()) for (int32 K = 0; K < 2; K++) Welcome(K);
}
TArray<FRideStore::Piece*> FRideStore::SetOf(Stands_& S) { TArray<Piece*> L = {&S.Beer, &S.Drink, &S.Smoke[0], &S.Smoke[1], &S.Ash, &S.Glow}; for (int32 K = 0; K < 6; K++) { L.Add(&S.Bottle[K]); L.Add(&S.Butt[K]); } return L; }
void FRideStore::Save() { Ride::Pockets All_ = Habits.Has; All_.Cash += Aside; FFileHelper::SaveStringToFile(FString(UTF8_TO_TCHAR(All_.Text().c_str())), *Kept); Unsaved = 0; }
void FRideStore::Close()
{
	if (Mine.IsValid() && !Kept.IsEmpty()) Save(); Leave(); for (Person& P : People) { if (P.Actor) P.Actor->Destroy(); P = Person(); } const auto Gone = [](USceneComponent* C) { if (C) C->DestroyComponent(); };
	for (Piece* P : {&Bottle[0], &Bottle[1], &Bottle[2], &Bottle[3], &Bottle[4], &Bottle[5], &Beer, &Drink, &Cap[0], &Cap[1], &Cap[2], &Smoke[0], &Smoke[1], &Ash, &Glow, &Pack, &PackOne, &Lighter[0], &Lighter[1], &Lighter[2], &Lighter[3], &Flame}) { Gone(P->C); *P = Piece(); } for (Piece& P : Lies) Gone(P.C); Lies.Reset(); for (TObjectPtr<UInstancedStaticMeshComponent>& C : Notes) { Gone(C); C = nullptr; }
	for (Piece* P : SetOf(Set)) Gone(P->C); Set = Stands_(); for (TArray<FTransform>& W : NotesWere) W.Reset(); Gone(Puffs); Gone(Fire); Gone(Coal); Gone(Arms); Puffs = nullptr; Fire = Coal = nullptr; Arms = nullptr; ArmsMove = nullptr; All.clear(); Goods[0].Reset(); Goods[1].Reset(); Kept.Reset();
}
void FRideStore::AddReferencedObjects(FReferenceCollector& C)
{
	const auto Hold = [&C](Piece& P) { C.AddReferencedObject(P.C); C.AddReferencedObject(P.M); }; for (Piece* P : {&Bottle[0], &Bottle[1], &Bottle[2], &Bottle[3], &Bottle[4], &Bottle[5], &Beer, &Drink, &Cap[0], &Cap[1], &Cap[2], &Smoke[0], &Smoke[1], &Ash, &Glow, &Pack, &PackOne, &Lighter[0], &Lighter[1], &Lighter[2], &Lighter[3], &Flame}) Hold(*P);
	for (Piece* P : SetOf(Set)) Hold(*P); for (TArray<Piece>* A : {&Leaves, &Coolers, &Lies}) for (Piece& P : *A) Hold(P); C.AddReferencedObjects(Shelves); for (TObjectPtr<UInstancedStaticMeshComponent>& M : Cold) C.AddReferencedObject(M); for (TObjectPtr<UInstancedStaticMeshComponent>& M : Notes) C.AddReferencedObject(M); C.AddReferencedObject(Puffs); C.AddReferencedObject(Fire); C.AddReferencedObject(Coal); C.AddReferencedObject(Arms); C.AddReferencedObject(ArmsMove); for (Person& P : People) { C.AddReferencedObject(P.Actor); C.AddReferencedObject(P.Move); C.AddReferencedObject(P.Body); }
}

void FRideStore::Hook(Ride::Walker& Who)
{
	if (All.empty()) return; Who.Rooms = [this](double X, double Z, double Far, std::vector<Ride::Solid>& Out) { for (const auto& S : All) S->Walls(X, Z, Far, Out); }; Who.Floors = [this](double X, double Z, double& H) { for (const auto& S : All) if (S->Under(X, Z, H)) return true; return false; };
}

// One shop at a time is furnished: the one that is near.
void FRideStore::Bring(int32 Nr)
{
	Leave(); Here = Nr; AActor* O = Mine.Get(); if (!O || Nr < 0) return; const Ride::ShopPlace& P = Shop()->Place; const FTransform At(FRotator(0, FMath::RadiansToDegrees(P.Turn), 0), Ride::ToUnreal({P.X, P.Y, P.Z}));
	for (const auto& [Name, Where] : Goods[P.Half > 10 ? 0 : 1]) if (UInstancedStaticMeshComponent* C = Many(TEXT("Good_") + Name)) { TArray<FTransform> W; W.Reserve(Where.Num()); for (const FTransform& T : Where) W.Add(T * At); C->SetCullDistances(4500, 6000); C->AddInstances(W, false, true); Shelves.Add(C); }
	// What stands about: a coffee machine, a stool and a television for the clerk, a clock, wine, bananas, a broom.
	const double H = P.Half; struct Thing { const TCHAR* Is; double X, Y, Z, Turn; }; for (const Thing& T : std::initializer_list<Thing>{{TEXT("Coffee"), 1.0, -10.4, 1.08, 90}, {TEXT("Stool"), -1.45, -(H > 10 ? 7.6 : 6.7), Ride::Shop::Floor, 20}, {TEXT("Television"), -1.0, -(H > 10 ? 8.9 : 6.5), 1.10, 200}, {TEXT("Clock"), 3.36, H > 10 ? -7.9 : -6.3, 3.0, 180}, {TEXT("Broom"), 3.0, -5.25, Ride::Shop::Floor, 100}, {TEXT("Bananas"), -2.70, -5.15, 1.12, 180}})
		if (FMath::Abs(T.Y) < H - .4) if (UInstancedStaticMeshComponent* C = Many(T.Is)) { C->AddInstance(FTransform(FRotator(0, T.Turn, 0), FVector(T.X, T.Y, T.Z) * 100) * At, true); Shelves.Add(C); }
	for (int32 K = 0; K < 2; K++) for (const TCHAR* M : {TEXT("/Game/World/Stops/SM_SlideLeaf.SM_SlideLeaf"), TEXT("/Game/World/Stops/SM_SlideLeafGlass.SM_SlideLeafGlass")}) Leaves.Add(Make(M));
	for (int32 K = 0; K < Shop()->Coolers(); K++) for (const TCHAR* M : {TEXT("/Game/World/Stops/SM_CoolerDoor.SM_CoolerDoor"), TEXT("/Game/World/Stops/SM_CoolerDoorGlass.SM_CoolerDoorGlass")}) Coolers.Add(Make(M));
	for (int32 K = 0; K < 3; K++) Cold[K] = Many(FString::Printf(TEXT("BottleFar%d"), K)); Stood = {-1, -1, -1};
	// Its light: six long panels under the lamps of the ceiling, some 500 lux on the counter; one that shines up at the ceiling, for what floor and shelves throw back there; and the cold strips beside the coolers' doors, as one wide pale light behind the glass that looks in at the bottles. None of them lights the mist, or the room fills with milk. The rooms glow a little by themselves, for whoever sees them from far off; that lights nobody.
	const auto Panel = [&](const FVector& Where, const FRotator& Way, float Candelas, float Kelvin, double Wide, double High, float Reach, bool bShadows, float Gloss)
	{
		URectLightComponent* L = NewObject<URectLightComponent>(O); L->SetupAttachment(O->GetRootComponent()); L->SetUsingAbsoluteLocation(true); L->SetUsingAbsoluteRotation(true); L->SetIntensityUnits(ELightUnits::Candelas); L->SetIntensity(Candelas); L->SetUseTemperature(true); L->SetTemperature(Kelvin); L->SetSourceWidth(float(Wide * 100)); L->SetSourceHeight(float(High * 100)); L->SetBarnDoorAngle(88); L->SetAttenuationRadius(Reach); L->SetCastShadows(bShadows); L->SetSpecularScale(Gloss); L->SetVolumetricScatteringIntensity(0);
		L->SetWorldLocationAndRotation(At.TransformPosition(Where * 100), At.GetRotation() * FQuat(Way)); L->RegisterComponent(); Tubes.Add(L);
	};
	for (int32 K = 0; K < 6; K++) Panel(FVector(K < 3 ? -3.1 : 1.2, H * (K % 3 - 1) * .66, 3.12), FRotator(-90, 0, 0), 850, 4700, H * .36, .6, 900, true, .7f);
	for (int32 K = 0; K < 4; K++) { const double Long = (2 * H - 2.4) / 4; Panel(FVector(-.95, (K - 1.5) * Long, 2.52), FRotator(90, 0, 0), float(270 * Long), 4300, Long, 4.9, 420, false, 0); } // how far a light reaches counts from its middle: so four of them
	Panel(FVector(-.9, H + .56, 2.66), FRotator(-90, 0, 0), 130, 3000, .30, .10, 900, true, 1); // the lamp outside, over the door nobody uses
	for (int32 K = 0; K < Shop()->Coolers() / 4; K++) Panel(FVector(2.72, Ride::Shop::FirstCool + Ride::Shop::CoolWide * (K * 4 + 2), 1.36), FRotator::ZeroRotator, 260, 5600, Ride::Shop::CoolWide * 4, 2, 260, false, .3f);
	for (Person& One : People) if (One.Actor) One.Actor->SetActorHiddenInGame(false);
}

// The clerk and the man round the corner are MetaHumans, made once in the editor (tools/unreal/HOME.md). Nobody stands there until then; what they say is there all the same. Both are made with the map, behind the black picture, and only shown and moved from then on: making the clerk while one drove up was a hiccup of a tenth of a second.
void FRideStore::Welcome(int32 K)
{
	AActor* O = Mine.Get(); if (!O) return;
	UClass* C = LoadObject<UClass>(nullptr, ShopFolk[K], nullptr, LOAD_NoWarn | LOAD_Quiet); if (!C) { if (!bMissed) UE_LOG(LogTemp, Warning, TEXT("%s is not there yet: see HOME.md, the people in the shops"), ShopFolk[K]); bMissed |= K == 1; return; }
	FActorSpawnParameters S; S.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn; AActor* A = O->GetWorld()->SpawnActor<AActor>(C, FTransform::Identity, S); if (!A) return; A->SetActorEnableCollision(false); A->SetActorHiddenInGame(Here < 0); TArray<USkeletalMeshComponent*> Skins; A->GetComponents(Skins); USkeletalMeshComponent* Body = nullptr; for (USkeletalMeshComponent* M : Skins) if (M->GetName().Equals(TEXT("Body"))) Body = M;
	// The blueprint keeps as many places for clothes as its first outfit had, with that one's materials: the clerk stood there without a shirt.
	if (Body) { TArray<USkeletalMeshComponent*> Places; for (USkeletalMeshComponent* M : Skins) if (M != Body && !M->GetName().Equals(TEXT("Face"))) Places.Add(M); const TArray<USkeletalMesh*> Worn = Wardrobe(K); for (int32 N = 0; N < Worn.Num(); N++) { USkeletalMeshComponent* M = Places.IsValidIndex(N) ? Places[N] : nullptr; if (!M) { M = NewObject<USkeletalMeshComponent>(A); M->SetupAttachment(Body); M->SetCollisionEnabled(ECollisionEnabled::NoCollision); M->RegisterComponent(); } M->EmptyOverrideMaterials(); M->SetSkeletalMesh(Worn[N]); } }
	People[K].Actor = A; People[K].Body = Body; People[K].Move = URideAnim::TakeOver(Body); if (!People[K].Move) UE_LOG(LogTemp, Warning, TEXT("%s has no body that can be moved"), ShopFolk[K]);
}

void FRideStore::Leave()
{
	for (TArray<Piece>* A : {&Leaves, &Coolers}) { for (Piece& P : *A) if (P.C) P.C->DestroyComponent(); A->Reset(); } for (UInstancedStaticMeshComponent* C : Shelves) if (C) C->DestroyComponent(); Shelves.Reset(); for (URectLightComponent* L : Tubes) if (L) L->DestroyComponent(); Tubes.Reset(); for (TObjectPtr<UInstancedStaticMeshComponent>& C : Cold) { if (C) C->DestroyComponent(); C = nullptr; } for (Person& P : People) if (P.Actor) P.Actor->SetActorHiddenInGame(true); Here = -1;
}

void FRideStore::Read(const APlayerController& P, bool bPhone, bool bFree)
{
	const auto Hit = [&P](const FKey& K) { return P.WasInputKeyJustPressed(K); }; Now.bUse = false; if (!bFree) return;
	if (Habits.Table.bOn) { Now.bDrink = !bPhone && (P.IsInputKeyDown(EKeys::One) || P.IsInputKeyDown(EKeys::Gamepad_DPad_Left)); Now.bPuff = !bPhone && (P.IsInputKeyDown(EKeys::Two) || P.IsInputKeyDown(EKeys::Gamepad_DPad_Right)); return; } Now.bDrink = Now.bPuff = false; // at a table the mouse plays: held, the keys drink and smoke
	Now.bBeer |= Hit(EKeys::One); Now.bSmoke |= Hit(EKeys::Two); Now.bJoint |= Hit(EKeys::Three); Now.bMoney |= Hit(EKeys::Four); if (Hit(EKeys::Gamepad_DPad_Left) && !bPhone) { const Ride::Pockets& H = Habits.Has; (Habits.Busy() ? Now.bThrow : !H.Beer_.empty() ? Now.bBeer : H.Cigarettes > 0 ? Now.bSmoke : H.Joints > 0 ? Now.bJoint : Now.bMoney) = true; }
	if (!bPhone) { Now.bUse = P.IsInputKeyDown(EKeys::LeftMouseButton) || double(P.GetInputAnalogKeyState(EKeys::Gamepad_RightTriggerAxis)) > .3; Now.bThrow |= Hit(EKeys::V) || Hit(EKeys::RightMouseButton) || Hit(EKeys::Gamepad_FaceButton_Right); if (Hit(EKeys::MouseScrollUp) || Hit(EKeys::Gamepad_LeftShoulder)) Pick = -1; if (Hit(EKeys::MouseScrollDown) || Hit(EKeys::Gamepad_RightShoulder)) Pick = 1; }
}

bool FRideStore::Step(Ride::Walker& Who, bool bUse, bool bPhone, const std::vector<Ride::Vec>& Others, bool bPolice)
{
	constexpr double Dt = Ride::StepTime; Time += Dt; const bool bOut = Who.OnFoot(); Ride::Gaze G = Chair ? *Chair : Who.Eyes(); Chair = nullptr; bool bMeant = false; const auto Tell = [this](Ride::Little What) { if (Ears_) Ears_->Tell(What); };
	// The nearest shop is furnished from fifty metres off, and stays until one is well away.
	int32 Near = -1; double Best = Here >= 0 ? 75 : 55; for (int32 K = 0; K < int32(All.size()); K++) { const Ride::ShopPlace& P = All[size_t(K)]->Place; const double D = FMath::Sqrt(FMath::Square(P.X - G.At.X) + FMath::Square(P.Z - G.At.Z)); if (D < Best) { Best = D; Near = K; } }
	if (Near != Here) { if (Near < 0) Leave(); else Bring(Near); } if (!bOut && Drawn != GFrameCounter) { Drawn = GFrameCounter; Show(0); } // on foot Look does it
	if (Ride::Shop* S = Shop())
	{
		std::vector<Ride::Vec> Folk; if (Who.Now() != Ride::Doing::Sitting) Folk.push_back(Who.Pos); const bool bThere = !Folk.empty(); Folk.insert(Folk.end(), Others.begin(), Others.end()); if (!bThere) G.At.Y += 500; // from a car nobody reaches for a bottle
		const double Before = Habits.Has.Cash; const size_t Had = Habits.Has.Beer_.size(); const bool bAims = S->At != Ride::Shop::Aims::None; S->Step(Folk, G, Habits.Has, bUse && bThere, Pick, bPolice, bPhone || Habits.Busy()); bMeant = bUse && bThere && bAims; if (!bThere) G.At.Y -= 500; if (Habits.Has.Cash != Before || Habits.Has.Beer_.size() != Had) Unsaved = FMath::Max(Unsaved, .01);
		if (bMeant && S->At == Ride::Shop::Aims::Bin) Now.bThrow = true; if (S->SinceTook < Dt * 1.5) Chill = 1; // out of the cooler it is misted over
		for (const Ride::ShopHeard& H : S->Heard) if ((H.At - G.At).Length() < 22) Tell(Ride::Little(uint8(Ride::Little::Slide) + uint8(H.What))); S->Heard.clear();
		for (const Ride::Line& L : S->Said) Talk.Add({FString(UTF8_TO_TCHAR(L.Who.c_str())), FString(UTF8_TO_TCHAR(L.Says.c_str())), L.For}); S->Said.clear(); if (S->bStolen) { S->bStolen = false; bTheft = true; }
	}
	Pick = 0; for (int32 K = Talk.Num() - 1; K >= 0; K--) if ((Talk[K].Left -= Dt) < 0) Talk.RemoveAt(K);
	Now.bAside = bPhone; if (!bOut && Habits.Busy()) Now.bThrow = true; // at the wheel both hands are needed
	const bool bBusy = Habits.Busy(); Ride::Gaze E = G; E.Pitch += Habits.S.Pitch; Habits.Step(Now, E, Who.Vel, [&Who, this](double X, double Z) { double H; for (const auto& S : All) if (S->Under(X, Z, H)) return H; return Who.Pos.Y; }, {.5 * FMath::Sin(Time * .11), 0, .4}, Dt); { const bool bD = Now.bDrink, bP = Now.bPuff; Now = Ride::HabitInput{false, false, false, Now.bUse}; Now.bDrink = bD; Now.bPuff = bP; }
	for (const Ride::HabitSound H : Habits.Heard) Tell(Ride::Little(uint8(Ride::Little::Cap) + uint8(H))); Habits.Heard.clear(); if (bBusy) Unsaved = FMath::Max(Unsaved, .01); if (Unsaved > 0 && (Unsaved += Dt) > 6) Save(); Chill = FMath::Max(0.0, Chill - Dt / 240); return bMeant;
}

// Beer in the cooler, bottle for bottle, as many as have not been taken.
void FRideStore::Bottles()
{
	const Ride::Shop* S = Shop(); if (!S) return; std::array<int, 3> N{}; for (int32 D = 0; D < Ride::Shop::BeerDoors; D++) for (int32 K = 0; K < Ride::Shop::Shelves; K++) for (const uint8 H : S->Stock[size_t(D * Ride::Shop::Shelves + K)]) N[size_t(S->BrandAt(D))] += H;
	for (int32 B = 0; B < 3; B++)
	{
		if (N[size_t(B)] == Stood[size_t(B)] || !Cold[B]) continue; Stood[size_t(B)] = N[size_t(B)]; TArray<FTransform> W; W.Reserve(N[size_t(B)]);
		for (int32 D = 0; D < Ride::Shop::BeerDoors; D++) if (S->BrandAt(D) == B) for (int32 K = 0; K < Ride::Shop::Shelves; K++) for (int32 C = 0; C < Ride::Shop::Across; C++) for (int32 R = Ride::Shop::Deep - S->Stock[size_t(D * Ride::Shop::Shelves + K)][size_t(C)]; R < Ride::Shop::Deep; R++) { const uint32 Q = uint32(D * 977 + K * 131 + C * 17 + R) * 2654435761u; W.Emplace(FRotator(0, FMath::RadiansToDegrees(S->Place.Turn) + 180 + double(Q >> 20) / 4096 * 60 - 30, 0), Ride::ToUnreal(S->ToWorld(S->BottleAt(D, K, C, R)))); } // their labels to the glass, not quite
		Cold[B]->ClearInstances(); Cold[B]->AddInstances(W, false, true);
	}
}

void FRideStore::Folks(float Seconds)
{
	const Ride::Shop* S = Shop(); if (!S) return; const Ride::Folk* Both[] = {&S->Clerk, &S->Dealer};
	for (int32 K = 0; K < 2; K++) if (Person& P = People[K]; P.Move && P.Body) { const Ride::Folk& F = *Both[K]; Ride::Poser Pose(P.Move->Bones.Rest); Ride::Play(Pose, F, Time + K * 7); P.Move->Set(Pose.S); FRidePerson::Whiskers(P.Actor, P.Body, P.Move->Bones, Pose.S); const double Cs = FMath::Cos(F.Yaw), Sn = FMath::Sin(F.Yaw); Ride::Frame3 B; B.At = F.At; B.Right = {Cs, 0, -Sn}; B.Up = {0, 1, 0}; B.Out = {Sn, 0, Cs}; P.Body->SetWorldTransform(P.Move->Bones.InWorld(B)); }
}

// The player's own body under their own eyes, posed as friends see it, the hands on whatever they hold. False when there is nobody: then the plain arms do it.
bool FRideStore::Mine_(const Ride::Gaze& Eyes, const Ride::HandGoal& Left, const Ride::HandGoal& Right, bool bHide)
{
	bFace = false; const bool bThere = Own && *Own && Own->Rest(); const bool bWalks = Gait.What == Ride::Doing::Walking; bOwn = bThere && (bWalks ? !bHide || bSelf : !bHide && (Left.bOn || Right.bOn)); if (!bOwn) return bThere;
	const Ride::Body& R = *Own->Rest(); const double K = Own->TallNow(); Ride::Poser P(R); Ride::HandGoal L_ = Left, R_ = Right; L_.Wrist = L_.Wrist * (1 / K); R_.Wrist = R_.Wrist * (1 / K); const Ride::Frame3 E = Ride::InWorld(Eyes, Ride::Frame3{}); Ride::Frame3 B;
	if (bWalks)
	{
		if (Gait.Speed > .15f || Gait.Low > .05f) Ride::Walk(P, {Gait.Phase, Gait.Speed, Gait.Low, 0}, Time); else Ride::Stand(P, Time, .4);
		const double Cs = FMath::Cos(double(Gait.Body)), Sn = FMath::Sin(double(Gait.Body)); B.Right = {Cs, 0, -Sn}; B.Up = {0, 1, 0}; B.Out = {Sn, 0, Cs}; Ride::Vec Is = Ride::EyesIn(P, 0).At * K; { const double Down = FMath::Clamp(-Eyes.Pitch, 0., 1.4); Is.Z -= .05 + .17 * FMath::Sin(Down); Is.Y += .05 * FMath::Sin(Down); } /* whoever looks down brings the head forward, over the chest instead of into the collar */ B.At = E.At - B.Right * Is.X - B.Up * Is.Y - B.Out * Is.Z; if (FMath::Abs(B.At.Y - double(Gait.Y)) < .2) B.At.Y = double(Gait.Y);
		const auto In = [&B](const Ride::Vec& V) { return Ride::Vec{B.Right.Dot(V), B.Up.Dot(V), B.Out.Dot(V)}; }; Ride::Frame3 Me; Me.At = In(E.At - B.At) * (1 / K); Me.Right = In(E.Right); Me.Up = In(E.Up); Me.Out = In(E.Out);
		Ride::LookAt(P, Me.At - Me.Out * 4., .8); if (const double Near = bSelf && Own->Bones() ? Habits.AtLips() : 0; Near > 0) { Me = Ride::Between(Me, Ride::FaceIn(P, Own->Bones()->Lips, Eyes.Pitch, K), Near); FaceNow = Ride::GazeOf(B, Me, K); bFace = true; } /* in a picture of oneself it has to be at one's lips, not where one's own eyes like to see it */ Ride::ArmsUp(P, L_, R_, Me);
	}
	else { Ride::ArmsOf(P, L_, R_, Eyes.Pitch); B = Ride::BodyIn(E, R, Eyes.Pitch); B.At = E.At + (B.At - E.At) * K; }
	Own->Show(true); Own->Headless(!(bSelf && bHide)); Own->Move(P, B); Own->Settle(); /* at once: a picture later the hands would trail behind the phone */ return true;
}

void FRideStore::Hands(const Ride::Gaze& Eyes, const Ride::Frame3* Phone, bool bHide)
{
	const auto& S = Habits.S; const auto World = [&](const Ride::Frame3& F) { return Ride::InWorld(bFace ? FaceNow : Eyes, F); }; Ride::HandGoal Left = S.Left, Right = S.Right; if (Phone && bSelf && bHide) Right = Ride::SelfieArm(); else if (Phone) Ride::HandsOnPhone(*Phone, bSelf ? 0 : Sideways, Left, Right); const bool bArms = !Mine_(Eyes, Left, Right, bHide) && !bHide && (Left.bOn || Right.bOn);
	if (Arms) { Arms->SetVisibility(bArms); if (bArms && ArmsMove) { const Ride::Body& B = ArmsMove->Bones.Rest; Ride::Poser P(B); Ride::ArmsOf(P, Left, Right, Eyes.Pitch); ArmsMove->Set(P.S); const Ride::Frame3 At = Ride::BodyIn(Ride::InWorld(Eyes, Ride::Frame3{}), B, Eyes.Pitch); Arms->SetWorldTransform(ArmsMove->Bones.InWorld(At)); } }
	const bool bOn = !bHide; const Ride::Frame3 Bt = World(S.Bottle);
	for (int32 K = 0; K < 6; K++) { Put(Bottle[K], bOn && S.bBottle && S.Brand == K, Bt); if (K < 3) Put(Cap[K], bOn && S.bCap && S.Brand == K, World(S.Cap)); if (Bottle[K].M) Bottle[K].M->SetScalarParameterValue(TEXT("Cold"), K < 3 ? float(Chill) : .12f); }
	const bool bLow = Ride::InTumbler(S.Brand); Put(Drink, bOn && S.bBottle && bLow && S.Level > .004, Bt); if (Drink.M && S.bBottle && bLow) { static const FLinearColor Body[] = {{.75f, .33f, .05f}, {.55f, .17f, .02f}, {.62f, .03f, .012f}}; Drink.M->SetVectorParameterValue(TEXT("Plane"), FLinearColor(float(Bt.Out.Y), float(-Bt.Right.Y), float(Bt.Up.Y), 0)); Drink.M->SetScalarParameterValue(TEXT("Level"), float(Ride::Glass::Plane(S.Level, S.Tilt, true) * 100)); Drink.M->SetVectorParameterValue(TEXT("Body"), Body[FMath::Clamp(S.Brand - 3, 0, 2)]); }
	Put(Beer, bOn && S.bBottle && !bLow && S.Level > .004, Bt); if (Beer.M && S.bBottle && !bLow) { Beer.M->SetVectorParameterValue(TEXT("Plane"), FLinearColor(float(Bt.Out.Y), float(-Bt.Right.Y), float(Bt.Up.Y), 0)); Beer.M->SetScalarParameterValue(TEXT("Level"), float(Ride::Glass::Plane(S.Level, S.Tilt) * 100)); Beer.M->SetScalarParameterValue(TEXT("Foam"), float(S.Foam)); } // what is up, as the bottle has it
	const Ride::Frame3 Cg = World(S.Cigarette); const double End = .022 + S.Tobacco, Whole = S.bJoint ? .100 : .083; const bool bLit = S.bCigarette && End < Whole - .0015, bCig = bOn && S.bCigarette; const FVector Thick = FVector(S.bJoint ? .62 : .97, S.bJoint ? .62 : .97, 1);
	for (int32 K = 0; K < 2; K++) { Put(Smoke[K], bCig && S.bJoint == (K == 1), Cg); if (Smoke[K].M) { Smoke[K].M->SetScalarParameterValue(TEXT("Left"), bLit ? float(End * 100) : 99.f); Smoke[K].M->SetScalarParameterValue(TEXT("Ember"), float(S.Ember)); } }
	Put(Ash, bCig && bLit, Cg, {0, End - .001, 0}, FVector(Thick.X, Thick.Y, FMath::Max(.0012, S.Ash))); Put(Glow, bCig && bLit, Cg, {0, End - .001, 0}, FVector(Thick.X * 1.01, Thick.Y * 1.01, .0016)); if (Glow.M) Glow.M->SetScalarParameterValue(TEXT("Ember"), float(S.Ember)); if (Coal) { const bool bC = bCig && S.Ember > .1; Coal->SetVisibility(bC); if (bC) { Coal->SetIntensity(float(.05 * S.Ember * S.Ember)); Coal->SetWorldLocation(Ride::ToUnreal(Cg.Of({0, End + .012, 0}))); } }
	const Ride::Frame3 Pk = World(S.Pack), Li = World(S.Lighter); Put(Pack, bOn && S.bPack, Pk); Put(PackOne, bOn && S.bPack && !S.bCigarette, Pk, {0, S.Pulled, 0});
	const bool bLighter = bOn && S.bLighter; Put(Lighter[0], bLighter, Li); Put(Lighter[1], bLighter, Li, {.01132, .01659, 0}, FVector::OneVector, S.Wheel); Put(Lighter[2], bLighter, Li, {-.01411, .01204, 0}); Put(Lighter[3], bLighter, Li, {-.01982, .00643, 0}, FVector::OneVector, S.Lid * 2.27); // each part about its own pin
	const bool bFire = bLighter && S.Flame > .02; if (bFire) { Ride::Frame3 F; const Ride::Vec Out{FMath::Sin(Eyes.Yaw), 0, FMath::Cos(Eyes.Yaw)}; F.At = Li.Of({0, .024, 0}); F.Up = {0, 1, 0}; F.Out = Out; F.Right = {FMath::Cos(Eyes.Yaw), 0, -FMath::Sin(Eyes.Yaw)}; Put(Flame, true, F, {}, FVector(1, 1, .3 + .7 * S.Flame)); if (Flame.M) Flame.M->SetScalarParameterValue(TEXT("Flame"), float(S.Flame)); } else Put(Flame, false);
	if (Fire) { Fire->SetVisibility(bFire); if (bFire) { Fire->SetIntensity(float(1.3 * S.Flame * (.88 + .08 * FMath::Sin(Time * 31) + .04 * FMath::Sin(Time * 73)))); Fire->SetWorldLocation(Ride::ToUnreal(Li.Of({0, .044, 0}))); } }
	// Money: a mesh for each way a note can be bent, and as many of them as there are.
	// The fan moves as one thing: the component goes with the hand and the notes only lie in it. Moved one by one inside a component that stands still they smear, because the graphics card is not told of it.
	TArray<FTransform> Of[15]; if (bOn && !S.Money.empty()) { const FTransform Mid = Placed(World(S.Money[S.Money.size() / 2].F)); for (const Ride::Note& N : S.Money) Of[N.Worth == 20 ? 12 + N.Bend % 3 : N.Bend + (N.bBack && N.Bend > 2 ? 6 : 0)].Add(Placed(World(N.F)).GetRelativeTransform(Mid)); for (UInstancedStaticMeshComponent* C : Notes) if (C) C->SetWorldTransform(Mid); }
	for (int32 K = 0; K < 15; K++) if (UInstancedStaticMeshComponent* C = Notes[K]) { if (C->GetInstanceCount() != Of[K].Num()) { C->ClearInstances(); if (Of[K].Num()) C->AddInstances(Of[K], false, false); } else { bool bSame = NotesWere[K].Num() == Of[K].Num(); for (int32 I = 0; bSame && I < Of[K].Num(); I++) bSame = Of[K][I].Equals(NotesWere[K][I], 2e-3); if (bSame) continue; C->BatchUpdateInstancesTransforms(0, Of[K], false, true, true); } NotesWere[K] = Of[K]; }
	Table(bOn);
	// What was thrown or put down.
	while (Lies.Num() > int32(Habits.Lying.size())) { if (Lies.Last().C) Lies.Last().C->DestroyComponent(); Lies.Pop(); }
	for (int32 K = 0; K < int32(Habits.Lying.size()); K++)
	{
		const Ride::Dropped& D = Habits.Lying[size_t(K)]; const FString Is = D.Kind == Ride::Dropped::Bottle_ ? FString::Printf(TEXT("Bottle%d"), D.Brand) : D.Kind == Ride::Dropped::Cap ? FString::Printf(TEXT("Cap%d"), D.Brand) : D.Kind == Ride::Dropped::Roach ? FString(TEXT("Joint")) : FString(TEXT("Cigarette")); const bool bStub = D.Kind == Ride::Dropped::Butt || D.Kind == Ride::Dropped::Roach;
		if (K >= Lies.Num()) Lies.Add(Make(*Is, bStub ? D.Kind == Ride::Dropped::Roach ? TEXT("joint") : TEXT("cigarette") : nullptr)); else if (UStaticMesh* M = Mesh(Is); M && Lies[K].C && Lies[K].C->GetStaticMesh() != M) { Lies[K].C->DestroyComponent(); Lies[K] = Make(*Is, bStub ? D.Kind == Ride::Dropped::Roach ? TEXT("joint") : TEXT("cigarette") : nullptr); }
		if (Lies[K].M) { Lies[K].M->SetScalarParameterValue(TEXT("Left"), 2.7f); Lies[K].M->SetScalarParameterValue(TEXT("Ember"), D.bGlows ? .35f : 0.f); } Ride::Frame3 F; F.At = D.At; F.Right = D.Turn.Turn({1, 0, 0}); F.Up = D.Turn.Turn({0, 1, 0}); F.Out = D.Turn.Turn({0, 0, 1}); Put(Lies[K], true, F);
	}
}

// The glass beside one's chips, the cigarette on the edge of the ashtray, and what is left of those before it.
void FRideStore::Table(bool bOn)
{
	const Ride::Laid& L = Habits.There(); bOn = bOn && Habits.Table.bOn && (L.bGlass || L.bSmokes || L.Butts); if (!bOn && !Set.bMade) return;
	if (!Set.bMade) { Set.bMade = true; static const TCHAR* const Glass[] = {TEXT("glass_corona"), TEXT("glass_heineken"), TEXT("glass_budlight"), TEXT("glass_tumbler"), TEXT("glass_tumbler"), TEXT("glass_tumbler")}; for (int32 K = 0; K < 6; K++) { Set.Bottle[K] = Make(*FString::Printf(TEXT("Bottle%d"), K), Glass[K]); Set.Butt[K] = Make(TEXT("Cigarette"), TEXT("cigarette")); if (Set.Butt[K].M) { Set.Butt[K].M->SetScalarParameterValue(TEXT("Left"), 2.7f); Set.Butt[K].M->SetScalarParameterValue(TEXT("Ember"), 0); } } Set.Beer = Make(TEXT("BeerFill"), TEXT("beer")); Set.Drink = Make(TEXT("DrinkFill"), TEXT("drink")); Set.Smoke[0] = Make(TEXT("Cigarette"), TEXT("cigarette")); Set.Smoke[1] = Make(TEXT("Joint"), TEXT("joint")); Set.Ash = Make(TEXT("CigAsh")); Set.Glow = Make(TEXT("CigGlow"), TEXT("glow")); }
	const Ride::Frame3 G = Habits.Table.Stands(); const bool bLow = Ride::InTumbler(L.Brand), bGlass = bOn && L.bGlass; for (int32 K = 0; K < 6; K++) { Put(Set.Bottle[K], bGlass && L.Brand == K, G); if (Set.Bottle[K].M) Set.Bottle[K].M->SetScalarParameterValue(TEXT("Cold"), K < 3 ? float(Chill) : .12f); }
	Put(Set.Drink, bGlass && bLow && L.Left > .004, G); Put(Set.Beer, bGlass && !bLow && L.Left > .004, G); if (UMaterialInstanceDynamic* M = bLow ? Set.Drink.M : Set.Beer.M; M && bGlass) { static const FLinearColor Body[] = {{.75f, .33f, .05f}, {.55f, .17f, .02f}, {.62f, .03f, .012f}}; M->SetVectorParameterValue(TEXT("Plane"), FLinearColor(float(G.Out.Y), float(-G.Right.Y), float(G.Up.Y), 0)); M->SetScalarParameterValue(TEXT("Level"), float(Ride::Glass::Plane(L.Left, 0, bLow) * 100)); if (bLow) M->SetVectorParameterValue(TEXT("Body"), Body[FMath::Clamp(L.Brand - 3, 0, 2)]); else M->SetScalarParameterValue(TEXT("Foam"), .0f); }
	const Ride::Frame3 C = Habits.Table.Rests(); const bool bLit = bOn && L.bSmokes; const double End = .022 + L.Tobacco, Ember = .32 + .06 * FMath::Sin(Time * 1.3); const FVector Thick(L.bJoint ? .62 : .97, L.bJoint ? .62 : .97, 1); for (int32 K = 0; K < 2; K++) { Put(Set.Smoke[K], bLit && L.bJoint == (K == 1), C); if (Set.Smoke[K].M && bLit) { Set.Smoke[K].M->SetScalarParameterValue(TEXT("Left"), float(End * 100)); Set.Smoke[K].M->SetScalarParameterValue(TEXT("Ember"), float(Ember)); } }
	Put(Set.Ash, bLit, C, {0, End - .001, 0}, FVector(Thick.X, Thick.Y, FMath::Max(.0012, L.Ash))); Put(Set.Glow, bLit, C, {0, End - .001, 0}, FVector(Thick.X * 1.01, Thick.Y * 1.01, .0016)); if (Set.Glow.M && bLit) Set.Glow.M->SetScalarParameterValue(TEXT("Ember"), float(Ember));
	for (int32 K = 0; K < 6; K++) { const double A = K * 2.4 + .6, R = .012 + .004 * (K % 3); Ride::Frame3 F; F.At = Habits.Table.Ash + Ride::Vec{R * FMath::Cos(A), .011 + .0035 * (K / 2), R * FMath::Sin(A)}; F.Up = Ride::Vec{FMath::Cos(A + 1.9), .12, FMath::Sin(A + 1.9)}.Unit(); F.Right = Ride::Vec{0, 1, 0}.Cross(F.Up).Unit(); F.Out = F.Right.Cross(F.Up); F.At = F.At - F.Up * .013; Put(Set.Butt[K], bOn && K < L.Butts, F); }
}

void FRideStore::Air(const Ride::Gaze& Eyes)
{
	if (!Puffs) return; const FVector E = Ride::ToUnreal(Eyes.At); TArray<FTransform> W; TArray<float> Data; for (const Ride::Puff& P : Habits.Air.Puffs) { const double How = Ride::Smoke::Shows(P); if (How < .004) continue; const FVector At = Ride::ToUnreal(P.At), To = (E - At).GetSafeNormal(); W.Emplace(FQuat(To, P.Turn) * FRotationMatrix::MakeFromZ(To).ToQuat(), At, FVector(P.Size * 2)); Data.Add(float(How)); Data.Add(float(FMath::Frac(P.Turn * 3.7))); Data.Add(float(P.Age / P.Life)); } // the engine's plane is a metre wide
	if (Puffs->GetInstanceCount() != W.Num()) { Puffs->ClearInstances(); if (W.Num()) Puffs->AddInstances(W, false, true); } else if (W.Num()) Puffs->BatchUpdateInstancesTransforms(0, W, true, false, true);
	for (int32 K = 0; K < W.Num(); K++) for (int32 N = 0; N < 3; N++) Puffs->SetCustomDataValue(K, N, Data[K * 3 + N], false); if (W.Num()) Puffs->MarkRenderStateDirty();
}

void FRideStore::Show(float Seconds)
{
	if (const Ride::Shop* S = Shop())
	{
		const FQuat Way(FRotator(0, FMath::RadiansToDegrees(S->Place.Turn), 0)); const auto At = [&](const Ride::Vec& L) { return Ride::ToUnreal(S->ToWorld(L)); };
		for (int32 K = 0; K < Leaves.Num(); K++) if (Leaves[K].C) { const double Sg = K < 2 ? -1 : 1; Leaves[K].C->SetVisibility(true); Leaves[K].C->SetWorldLocationAndRotation(At({-4.75, Sg * (.32 + .62 * S->Slid), Ride::Shop::Floor}), Way); }
		for (int32 K = 0; K < Coolers.Num(); K++) if (Coolers[K].C) { const int32 D = K / 2; Coolers[K].C->SetVisibility(true); Coolers[K].C->SetWorldLocationAndRotation(At({2.70, -4.53 + .92 * D, .17}), Way * FQuat(FRotator(0, 78 * S->Cool[size_t(D)], 0))); }
		Bottles(); Folks(Seconds);
	}
}

void FRideStore::Look(const Ride::Gaze& Eyes, const Ride::Frame3* Phone, bool bHide, float Seconds)
{
	Show(Seconds); { int Paid = 0; for (const Ride::Bottle& B : Habits.Has.Beer_) Paid += B.bPaid; if (HadPaid >= 0 && Paid > HadPaid) Reminds = 14; HadPaid = Paid; Reminds = Paid ? FMath::Max(Reminds - double(Seconds), 0.) : 0; }
	Ride::Gaze E = Eyes; Hands(E, Phone, bHide); Air(E);
}

void FRideStore::Dazed(UCameraComponent* C)
{
	const auto D = Habits.Head(); FPostProcessSettings& P = C->PostProcessSettings; const bool bAny = Habits.Drunk > .02 || Habits.High > .02; if (!bAny) { if (bDazed) { C->PostProcessSettings = FPostProcessSettings(); C->PostProcessBlendWeight = 0; bDazed = false; } return; } bDazed = true;
	const double T = Time; C->AddLocalOffset(FVector(0, D.Sway * FMath::Sin(T * .55) * 100, D.Sway * .3 * FMath::Sin(T * .83 + 1) * 100)); C->AddLocalRotation(FRotator(FMath::RadiansToDegrees(D.Pitch), FMath::RadiansToDegrees(D.Yaw), FMath::RadiansToDegrees(D.Roll))); C->SetFieldOfView(C->FieldOfView + float(D.Wide)); C->PostProcessBlendWeight = 1;
	P.bOverride_SceneFringeIntensity = true; P.SceneFringeIntensity = float(2.6 * D.Soft); P.bOverride_VignetteIntensity = true; P.VignetteIntensity = float(.35 + .5 * D.Soft); P.bOverride_ColorSaturation = true; P.ColorSaturation = FVector4(D.Colour, D.Colour, D.Colour, 1); P.bOverride_ColorGain = true; P.ColorGain = FVector4(1 + .06 * D.Warm, 1, 1 - .08 * D.Warm, 1); P.bOverride_MotionBlurAmount = true; P.MotionBlurAmount = float(.35 + .65 * D.Echo); P.bOverride_MotionBlurMax = true; P.MotionBlurMax = float(5 + 14 * D.Echo);
}
double FRideStore::Late(double Steer, double Seconds) { const double L = Habits.Head().Late; Slow += (Steer - Slow) * (L < .005 ? 1 : 1 - FMath::Exp(-Seconds / L)); return Slow; }

void FRideStore::Says(Ride::FootState& F) const
{
	const Ride::Shop* S = Shop(); const auto Money = [](double V) { char L[24]; std::snprintf(L, sizeof L, "$%.2f", V); return std::string(L); };
	if (S && S->At != Ride::Shop::Aims::None && !S->Prompt.empty()) { F.Prompt = S->Prompt; for (const Ride::Choice& C : S->Choices) F.Choices.emplace_back(C.Says, C.Price > 0 ? Money(C.Price) : std::string()); F.Chosen = S->Chosen; }
	else if (Reminds > 0 && Habits.InHand() < 2) { const bool bHeld = Habits.InHand() == 1; F.Key = bHeld ? (F.bPad ? "RT" : "Left click") : F.bPad ? "D-pad left" : "1"; F.Prompt = bHeld ? F.bPad ? "Hold to drink" : "Hold to drink   V to throw it" : "Beer in your pocket: take it out"; } // or nobody finds it
	for (const Spoken& L : Talk) F.Spoken.emplace_back(TCHAR_TO_UTF8(*L.Who), TCHAR_TO_UTF8(*L.What)); if ((S && !S->Choices.empty()) || Habits.bMoney()) F.Cash = Money(Habits.Has.Cash);
}
