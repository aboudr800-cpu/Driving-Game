#include "Game/RideHomes.h"
#include "Money/Skills.h"
#include "People/AtTable.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/RectLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/AssetManager.h"
#include "Engine/StaticMesh.h"
#include "Engine/StreamableManager.h"
#include "Engine/World.h"
#include "Game/RideCar.h"
#include "Game/RideMood.h"
#include "Game/RideUnits.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace H_ = Ride::Homes;
static constexpr double HomeLevel = 36, HomeNear = 170, HomeLit = 110; static constexpr int32 LampsLit = 48, LampsShade = 8; // HomeLevel: as LEVEL in tools/unreal/ride_rooms.py. Within so many metres everything stands in a house, and its lamps burn
static FString HomeText(const TCHAR* Name) { FString T; FFileHelper::LoadFileToString(T, *(FPaths::ProjectDir() / TEXT("Data") / Name)); return T; }
static FString HomePath(const FString& Name) { return FString::Printf(TEXT("/Game/World/Homes/SM_Ho%s.SM_Ho%s"), *Name, *Name); }
FTransform FRideHomes::In(const H_::Pose& P) { return FTransform(FQuat(P.Qx, P.Qy, P.Qz, P.Qw), FVector(P.X, P.Y, P.Z) * 100, FVector(P.Sx, P.Sy, P.Sz)); }

void FRideHomes::Open(AActor* Owner, const FString& Map, H_::Estate& Mine, TSharedPtr<Ride::StepSound> Ears)
{
	Close(); const FString Lots = HomeText(TEXT("homes.txt")); auto Fresh = std::make_unique<H_::Places>(); if (Lots.IsEmpty() || !Fresh->Read(TCHAR_TO_UTF8(*Lots), TCHAR_TO_UTF8(*Map.ToLower()), [](const char* Kind) { return std::string(TCHAR_TO_UTF8(*HomeText(*FString::Printf(TEXT("home_%s.txt"), UTF8_TO_TCHAR(Kind))))); }) || Fresh->All.empty()) return;
	if (!Parts.Read(TCHAR_TO_UTF8(*HomeText(TEXT("home_parts.txt"))))) UE_LOG(LogTemp, Warning, TEXT("Data/home_parts.txt is missing: tools/unreal/houses/build_houses.py and unreal_homes.py make the houses; until then one walks into walls nobody sees"));
	Mine_ = Owner; MapOf = Map; Ears_ = Ears; Here = std::move(Fresh); Next = std::make_unique<H_::Neighbors>(Mine); Next->SetPlaces(Here.get()); for (const auto& S : Here->All) { FHouse H; H.Is = S.get(); Houses.Add(MoveTemp(H)); }
	TArray<FSoftObjectPath> Want; for (const std::string& M : Parts.Meshes()) Want.Add(FSoftObjectPath(HomePath(UTF8_TO_TCHAR(M.c_str())))); for (const std::string& M : Parts.Every()) Want.Add(FSoftObjectPath(FString::Printf(TEXT("/Game/World/Homes/Materials/MI_Home_%s.MI_Home_%s"), UTF8_TO_TCHAR(M.c_str()), UTF8_TO_TCHAR(M.c_str())))); if (Want.Num()) Loading = UAssetManager::GetStreamableManager().RequestAsyncLoad(Want, FStreamableDelegate(), FStreamableManager::AsyncLoadHighPriority); else bLoaded = true;
}
void FRideHomes::Close()
{
	Next.reset(); Here.reset(); At_ = Bench_ = nullptr; Mends = {}; Hides.clear(); Near = Extra = {}; Room_ = nullptr; for (FHouse& H : Houses) { for (auto& [K, C] : H.Cars) if (ARideCar* A = C.Get()) A->Destroy(); if (AActor* A = H.Root.Get()) A->Destroy(); } Houses.Reset(); if (Loading) Loading->CancelHandle(); Loading.Reset(); Models.Reset(); Glows.Reset(); bLoaded = false; Used = 0; if (UPostProcessComponent* C = Pupil.Get()) C->bEnabled = false;
}
void FRideHomes::AddReferencedObjects(FReferenceCollector& C) { C.AddReferencedObjects(Models); C.AddReferencedObjects(Glows); }
void FRideHomes::Room(Ride::Party* Now) { if (Next && Now != Room_) { Room_ = Now; Next->Enter(Now); } }
void FRideHomes::Hook(Ride::Walker& Who)
{
	if (!Here) return; const auto Rooms = Who.Rooms; const auto Floors = Who.Floors; const Ride::Walker* const W = &Who;
	Who.Rooms = [this, Rooms, W](double X, double Z, double Far, std::vector<Ride::Solid>& Out) { if (Rooms) Rooms(X, Z, Far, Out); if (Here) Here->Rooms(X, Z, Far, W->Pos.Y, Out); }; Who.Floors = [this, Floors](double X, double Z, double& H) { const double Feet = H; if (Here && Here->Under(X, Z, H)) return true; H = Feet; return Floors && Floors(X, Z, H); };
}

// ---- keys and rules
void FRideHomes::Read(const APlayerController& P, const Ride::Walker& Who, bool bBusy)
{
	bHeld = bBusy; if (!Here || bBusy || !Who.OnFoot() || Who.Riding()) { Near = Extra = {}; Mends = {}; At_ = nullptr; return; }
	At_ = Here->Nearest(Who.Pos, 90); Near = At_ ? At_->Near(Who.Pos, Who.Yaw, Next->Me() == At_->Owner) : Site::Offer(); if (Near.What != Site::Does::None && (P.WasInputKeyJustPressed(EKeys::F) || P.WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Left))) bUse = true;
	Mends = At_ && Next->Me() == At_->Owner ? At_->WorkAt(Who.Pos, Who.Yaw) : Site::Work(); if (Mends.Nr >= 0 && Work && (P.WasInputKeyJustPressed(EKeys::E) || P.WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Top))) { Bench_ = At_; BenchNr = Mends.Nr; bBenchUnder = Mends.bUnder; Work(Mends.Car, Mends.bHigh); }
	Extra = At_ && Mends.Nr < 0 ? At_->Second(Who.Pos, Next->Me() == At_->Owner) : Site::Offer(); if (Extra.What != Site::Does::None && !bHeld && (P.WasInputKeyJustPressed(EKeys::E) || P.WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Top))) Next->Do(*At_, Extra);
}
void FRideHomes::Step(double Dt, double Clock, Ride::Walker& Who, Ride::CarPhysics& Car, const std::vector<H_::Neighbors::Person>& Friends)
{
	if (!Here) return; const bool bFoot = Who.OnFoot() && !Who.Riding(); std::vector<H_::Neighbors::Person> All = Friends; if (bFoot) All.push_back({Next->Me(), Who.Pos, Who.Speed, false}); All.push_back({Next->Me(), Car.Pos, Car.Vel.Length(), true});
	Next->Tick(All, Clock, Dt); for (const auto& S : Here->All) if (S->Rose != 0) { if (bFoot && S->OnDeck(Who.Pos)) Who.Pos.Y += S->Rose; if (S->OnDeck(Car.Pos)) Car.Pos.Y += S->Rose; }
	double By = 0; for (const auto& S : Here->All) { if (Car.Vel.Length() < .35 && S->Swings(Car.Pos, By, 1.5)) Car.Rot = (Ride::Quat::About({0, 1, 0}, By) * Car.Rot).Unit(); if (bFoot && S->Swings(Who.Pos, By, 2.4)) { Who.Yaw += By; Who.Body += By; } } /* a car driven onto a turntable goes round with it, whether somebody sits in it or not; so does whoever stands there */
	if (bUse) { bUse = false; if (At_) Next->Do(*At_, Near); }
}

// ---- what stands there
UStaticMesh* FRideHomes::Mesh(const std::string& Name)
{
	const FString N = UTF8_TO_TCHAR(Name.c_str()); if (const TObjectPtr<UStaticMesh>* M = Models.Find(N)) return *M; UStaticMesh* const M = LoadObject<UStaticMesh>(nullptr, *HomePath(N), nullptr, LOAD_NoWarn | LOAD_Quiet); Models.Add(N, M); return M;
}
// The material for one slot. What glows follows the light somebody has set, for the rooms and for the garage each; one material for all that look alike, so that they are drawn together.
UMaterialInterface* FRideHomes::Skin(const FString& Slot, const H_::Look& L, bool bGarage)
{
	const FString Name = UTF8_TO_TCHAR(Parts.Wears(TCHAR_TO_UTF8(*Slot), L).c_str()); UMaterialInterface* const Is = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/World/Homes/Materials/MI_Home_%s.MI_Home_%s"), *Name, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet); float Shine = 0; if (!Is || !Is->GetScalarParameterValue(FName(TEXT("Shine")), Shine) || Shine <= 0) return Is;
	const H_::Tone T = H_::ToneOf(bGarage ? L.Garage : L.House); const FString Key = FString::Printf(TEXT("%s %.2f %.2f %.2f %.3f"), *Name, T.Red, T.Green, T.Blue, T.Bright); if (const auto* I = Glows.Find(Key)) return *I;
	FLinearColor C(1, 1, 1); Is->GetVectorParameterValue(FName(TEXT("Colour")), C); UMaterialInstanceDynamic* const I = UMaterialInstanceDynamic::Create(Is, Mine_.Get()); I->SetScalarParameterValue(TEXT("Shine"), Shine * float(T.Bright)); I->SetVectorParameterValue(TEXT("Colour"), FLinearColor(C.R * float(T.Red), C.G * float(T.Green), C.B * float(T.Blue))); if (Glows.Num() > 600) Glows.Reset(); Glows.Add(Key, I); return I;
}
UInstancedStaticMeshComponent* FRideHomes::Many(FHouse& H, const std::string& Name, const std::vector<H_::Pose>& At, const H_::Look& L, bool bGarage)
{
	AActor* const A = H.Root.Get(); UStaticMesh* const M = Mesh(Name); if (!A || !M) return nullptr; UInstancedStaticMeshComponent* const C = NewObject<UInstancedStaticMeshComponent>(A); C->SetupAttachment(A->GetRootComponent()); C->SetMobility(EComponentMobility::Movable); C->SetStaticMesh(M); C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	const auto& Slots = M->GetStaticMaterials(); for (int32 K = 0; K < Slots.Num(); K++) if (UMaterialInterface* I = Skin(Slots[K].MaterialSlotName.ToString(), L, bGarage); I && I != Slots[K].MaterialInterface) C->SetMaterial(K, I);
	const double Wide = M->GetBounds().SphereRadius; const bool bBlade = Name == "_Turf" || Name.rfind("_Pebbles", 0) == 0; if (Name[0] == '_') { const double Far = bBlade ? 4500 : FMath::Clamp(Wide * 170, 2500.0, 90000.0); C->SetCullDistances(int32(Far * .8), int32(Far)); } if (bBlade || Wide < 9) C->SetCastShadow(false); if (bBlade || (Name[0] == '_' && Wide < 30)) C->bVisibleInRayTracing = false;
	/* whatever would be a few dots on the screen is not drawn: a cup from 25 m on, a tree from half a kilometre */ C->RegisterComponent(); TArray<FTransform> T; T.Reserve(int32(At.size())); for (const H_::Pose& P : At) T.Add(In(P)); C->AddInstances(T, false, false); return C;
}
void FRideHomes::Empty(FHouse& H, int32 Part)
{
	FPart& P = H.Parts[Part]; for (const auto& C : P.Meshes) if (UInstancedStaticMeshComponent* M = C.Get()) M->DestroyComponent(); for (const FLamp& L : P.Lamps) if (ULocalLightComponent* C = L.C.Get()) C->DestroyComponent(); P = FPart(); if (Part == int32(H_::Part::Feature)) H.Shoals.Reset();
}
// Whatever makes a part of a house look as it does, in a few letters: when they change, that part is built anew.
FString FRideHomes::KeyOf(const FHouse& H, int32 Part) const
{
	const H_::Look L = H.Is->Festive(); FString K = TEXT("x"); const auto Lit = [](const H_::Glow& G) { return FString::Printf(TEXT(" %.2f %.2f %d"), G.Warm, G.Bright, G.Tint); }; const auto Name = [&] { return H.Is->Has ? FString(UTF8_TO_TCHAR(H.Is->Has->Name.c_str())) : FString(UTF8_TO_TCHAR(H_::NameOf(H.Is->Of))); };
	if (Part < int32(H_::Part::Count)) { for (const H_::Part W : {H_::Part::Walls, H_::Part::Wood, H_::Part::Counter, H_::Part::Sofa, H_::Part::Front, H_::Part::GarageFloor}) K += FString::Printf(TEXT("%d "), L.Of[size_t(W)]); K += FString::Printf(TEXT("%d"), L.Of[size_t(Part)]) + Lit(H_::InGarage(H_::Part(Part)) ? L.Garage : L.House); if (H_::Part(Part) == H_::Part::Sign) { K += Name(); if (H.Is->Has) K += FString::Printf(TEXT(" %d"), H.Is->Has->Logo); } if (H_::Part(Part) == H_::Part::Lounge && H.Is->Has) K += UTF8_TO_TCHAR(H.Is->Has->Won.Text().c_str()); return K; }
	for (const uint8_t C : L.Of) K += FString::Printf(TEXT("%d "), C); K += Lit(L.House) + Lit(L.Garage); if (Part == PartsOf - 1 && H.Is->Has) for (const H_::Parked& G : H.Is->Has->Garage) K += FString::Printf(TEXT("|%s %d %d"), UTF8_TO_TCHAR(G.Car.c_str()), int32(G.On), G.bPlate ? 1 : 0); return K;
}
// True when it has built something, which is enough for one picture.
bool FRideHomes::Refresh(FHouse& H, int32 Part, bool bWant)
{
	FPart& P = H.Parts[Part]; if (!bWant) { if (P.Key.IsEmpty()) return false; Empty(H, Part); return true; } const FString Key = KeyOf(H, Part); if (P.Key == Key) return false; Empty(H, Part); P.Key = Key;
	const H_::Look L = H.Is->Festive(); H_::Set S; const bool bGarage = Part == PartsOf - 1 || (Part < int32(H_::Part::Count) && H_::InGarage(H_::Part(Part)));
	if (Part == PartsOf - 2) S = Parts.Bare(H.Is->Of); else if (Part < PartsOf - 2) S = Parts.Of(H.Is->Of, H_::Part(Part), L, H.Is->Has ? H.Is->Has->Name : H_::NameOf(H.Is->Of), H.Is->Has && H.Is->Of == H_::Kind::Shop ? H.Is->Has->Logo : 0);
	else for (size_t Nr = 0; Nr < H.Is->Is.Spots.size(); Nr++) { const H_::Parked G = H.Is->Has && Nr < H.Is->Has->Garage.size() ? H.Is->Has->Garage[Nr] : H_::Parked(); std::string Name, Under; if (!G.Car.empty() && G.bPlate && Card) { Name = TCHAR_TO_UTF8(*Card(G.Car).Key); if (const Ride::CarSpec* C = Ride::FindCar(G.Car)) Under = std::to_string(int(C->Mass * 2.20462 + .5)) + " lb"; } H_::Set One = Parts.Place(H.Is->Of, int(Nr), G, Name, Under); S.Things.insert(S.Things.end(), One.Things.begin(), One.Things.end()); }
	if (Part == int32(H_::Part::Lounge) && H.Is->Has) { const H_::Set Cups = Parts.Cups(H.Is->Of, L, H.Is->Has->Won); S.Things.insert(S.Things.end(), Cups.Things.begin(), Cups.Things.end()); }
	std::map<std::string, std::vector<H_::Pose>> By; std::map<std::string, std::vector<H_::Thing>> Fish; for (const H_::Thing& T : S.Things) { By[T.Mesh].push_back(T.At); if (H_::IsFish(T.Mesh)) Fish[T.Mesh].push_back(T); } int First = 0;
	for (const auto& [Name, At] : By) if (UInstancedStaticMeshComponent* C = Many(H, Name, At, L, bGarage)) { P.Meshes.Add(C); if (const auto F = Fish.find(Name); F != Fish.end()) { H.Shoals.Add({C, F->second, First}); First += int(F->second.size()); } }
	const H_::Tone T = H_::ToneOf(bGarage ? L.Garage : L.House); AActor* const A = H.Root.Get(); const bool bOwnLight = Part == int32(H_::Part::Pool) || Part == int32(H_::Part::Garden) || Part == int32(H_::Part::Fire) || Part == int32(H_::Part::Sign); // these keep the color they were made in
	if (A) for (const H_::Bulb& B : S.Bulbs)
	{
		ULocalLightComponent* C; const double Reach = FMath::Clamp(FMath::Sqrt(B.Power) * .75, 3.0, 16.0); if (B.bSpot) { USpotLightComponent* const Q = NewObject<USpotLightComponent>(A); Q->OuterConeAngle = float(FMath::Min(B.Angle / 2, 78.0)); Q->InnerConeAngle = float(B.Angle / 6); Q->SourceRadius = float(B.Sx * 100); C = Q; } else { URectLightComponent* const Q = NewObject<URectLightComponent>(A); Q->SourceWidth = float(B.Sx * 100); Q->SourceHeight = float(B.Sy * 100); Q->BarnDoorAngle = 88; Q->BarnDoorLength = 1; C = Q; }
		C->SetupAttachment(A->GetRootComponent()); C->SetMobility(EComponentMobility::Movable); C->IntensityUnits = ELightUnits::Candelas; C->Intensity = float(B.Power * HomeLevel / (B.bSpot ? 4 * Ride::Pi : Ride::Pi) * (bOwnLight ? 1 : T.Bright)); C->AttenuationRadius = float(Reach * 100); const FLinearColor Ink = bOwnLight ? FLinearColor(float(B.Red), float(B.Green), float(B.Blue)) : FLinearColor(float(B.Red * T.Red), float(B.Green * T.Green), float(B.Blue * T.Blue)); C->LightColor = Ink.ToFColor(true);
		C->CastShadows = false; C->MaxDrawDistance = 6500; C->MaxDistanceFadeRange = 1500; C->VolumetricScatteringIntensity = .1f; const FVector Way(B.Way.X, B.Way.Y, B.Way.Z), Up(B.Up.X, B.Up.Y, B.Up.Z); C->SetRelativeLocationAndRotation(FVector(B.At.X, B.At.Y, B.At.Z) * 100, FRotationMatrix::MakeFromXY(Way, Up).ToQuat()); C->SetVisibility(false); C->RegisterComponent(); P.Lamps.Add({C, B});
	}
	return true;
}
// Rooms have a light of their own. With the limits of the day outside, a bedroom at noon was as good as black; with those of the night, white marble under the garage's lamps burned out. In here the camera may open as far as in the evening, and close as far as large windows need it.
static TAutoConsoleVariable<float> HomeLow(TEXT("Ride.HomeEvLow"), 4.5f, TEXT("In a house: the camera's lower limit, smaller is brighter")), HomeHigh(TEXT("Ride.HomeEvHigh"), 6.6f, TEXT("In a house: its upper limit by night")), HomeDay(TEXT("Ride.HomeEvDay"), 4.5f, TEXT("In a house by day: how far its upper limit stays below the day outside"));
void FRideHomes::Limits(FPostProcessSettings& P, float Share)
{
	const float Day = FMath::Log2(FMath::Max(.01f, RideMood::White() / 1.2f)), Low = HomeLow.GetValueOnGameThread(), High = FMath::Max(HomeHigh.GetValueOnGameThread(), Day - HomeDay.GetValueOnGameThread()); P.bOverride_AutoExposureMinBrightness = P.bOverride_AutoExposureMaxBrightness = true; P.AutoExposureMinBrightness = FMath::Lerp(P.AutoExposureMinBrightness, Low, Share); P.AutoExposureMaxBrightness = FMath::Lerp(P.AutoExposureMaxBrightness, High, Share);
}
void FRideHomes::Shot(FPostProcessSettings& P) const { if (Used > 0) Limits(P, Used); }
void FRideHomes::Adapt(const FVector& Eye, float Seconds)
{
	bool bRoom = false; if (Here) { const Ride::Vec E = Ride::FromUnreal(Eye); for (const auto& S : Here->All) if (S->Far(E.X, E.Z) < S->Round) if (const auto* const R = S->RoomAt(E)) bRoom |= R->Name != "terrace"; }
	Used = FMath::FInterpConstantTo(Used, bRoom ? 1.f : 0.f, Seconds, 1.4f); UPostProcessComponent* C = Pupil.Get(); if (!C) { AActor* const A = Mine_.Get(); if (Used <= 0 || !A) return; C = NewObject<UPostProcessComponent>(A); C->bUnbound = true; C->Priority = 9; C->RegisterComponent(); Pupil = C; }
	C->bEnabled = Used > 0; C->BlendWeight = Used; if (Used > 0) Limits(C->Settings, 1);
}
// The lamps of the house one is at: the four dozen that matter most where one stands, and the strongest eight of them throw shadows.
void FRideHomes::Burn(FHouse& H, const FVector& Eye)
{
	struct FBy { double Much; ULocalLightComponent* C; }; TArray<FBy> All; for (FPart& P : H.Parts) for (FLamp& L : P.Lamps) if (ULocalLightComponent* C = L.C.Get()) { if (!H.bLit) { if (C->GetVisibleFlag()) C->SetVisibility(false); } else All.Add({L.Is.Power / (4 + FVector::DistSquared(C->GetComponentLocation(), Eye) / 1e4), C}); }
	All.Sort([](const FBy& A, const FBy& B) { return A.Much > B.Much; }); for (int32 K = 0; K < All.Num(); K++) { ULocalLightComponent* const C = All[K].C; const bool bOn = K < (C->GetVisibleFlag() ? LampsLit + 6 : LampsLit), bShade = K < (C->CastShadows ? LampsShade + 3 : LampsShade); if (bOn != C->GetVisibleFlag()) C->SetVisibility(bOn); if (bShade != bool(C->CastShadows)) C->SetCastShadows(bShade); } // one that burns or has its shadow keeps it a little longer, so that none flickers
}
void FRideHomes::Move(FHouse& H, double Clock, double Far)
{
	AActor* const A = H.Root.Get(); if (!A || (Far > 60 && (Picture + uint32(H.Is->Lot)) % 3)) return; const auto M = Parts.Moving(*H.Is, H.Is->Has); FString Key = KeyOf(H, int32(H_::Part::GarageDoor)); for (const auto& T : M) Key += T.Mesh[0]; Key += FString::FromInt(int32(M.size()));
	if (Key != H.MovesKey) { for (const auto& C : H.Moves) if (UStaticMeshComponent* Q = C.Get()) Q->DestroyComponent(); H.Moves.Reset(); H.MovesKey = Key; for (const H_::Thing& T : M) { UStaticMesh* const S = Mesh(T.Mesh); UStaticMeshComponent* C = nullptr; if (S) { C = NewObject<UStaticMeshComponent>(A); C->SetupAttachment(A->GetRootComponent()); C->SetMobility(EComponentMobility::Movable); C->SetStaticMesh(S); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); const auto& Slots = S->GetStaticMaterials(); for (int32 K = 0; K < Slots.Num(); K++) if (UMaterialInterface* I = Skin(Slots[K].MaterialSlotName.ToString(), H.Is->Wearing(), true)) C->SetMaterial(K, I); C->RegisterComponent(); } H.Moves.Add(C); } }
	for (int32 K = 0; K < H.Moves.Num(); K++) if (UStaticMeshComponent* C = H.Moves[K].Get()) if (const FTransform T = In(M[size_t(K)].At); !C->GetRelativeTransform().Equals(T, 1e-4)) C->SetRelativeTransform(T);
	if (Far < 30) for (const FShoal& S : H.Shoals) if (UInstancedStaticMeshComponent* C = S.C.Get()) { TArray<FTransform> T; T.Reserve(int32(S.Fish.size())); for (size_t K = 0; K < S.Fish.size(); K++) T.Add(In(H_::Swims(S.Fish[K], S.First + int(K), Clock))); C->BatchUpdateInstancesTransforms(0, T, false, true, true); }
}
// The cars that are at home, dressed as their owner drives them. The nearest dozen of a house, brought one after the other.
void FRideHomes::Cars(FHouse& H, const FVector& Eye, float Seconds)
{
	UWorld* const World = Mine_.IsValid() ? Mine_->GetWorld() : nullptr; if (!World || !Card) return; struct FWant { FString Id; FTransform At; double Far; int32 Spot; const H_::Caller* Of = nullptr; }; TArray<FWant> Want; const H_::Home* const Has = H.bNear ? H.Is->Has : nullptr; SinceCar += double(Seconds);
	if (Has) for (size_t Nr = 0; Nr < Has->Garage.size() && Nr < H.Is->Is.Spots.size(); Nr++) for (const bool bUnder : {false, true})
	{
		const H_::Parked& G = Has->Garage[Nr]; const std::string& Id = bUnder ? G.Under : G.Car; if (Id.empty() || std::find(H.Is->Away.begin(), H.Is->Away.end(), Id) != H.Is->Away.end()) continue; Ride::Vec P = H.Is->SpotPlace(int(Nr)); P.Y += bUnder ? 0 : G.On == H_::Stand::Lift ? H.Is->Up[Nr] + .012 : G.On == H_::Stand::Plinth ? .012 : H.Is->Is.Spots[Nr].bCanTurn ? .03 : 0;
		const double Yaw = H.Is->SpotYaw(int(Nr)); const FVector Way = Ride::WayToUnreal({FMath::Sin(Yaw), 0, FMath::Cos(Yaw)}); const FVector At = Ride::ToUnreal(P); Want.Add({UTF8_TO_TCHAR(Id.c_str()), FTransform(Way.ToOrientationQuat(), At), FVector::Dist(At, Eye) / 100 - (H.Is == Bench_ && int32(Nr) == BenchNr ? 1000 : 0), int32(Nr)}); // the one that is worked on is always there
	}
	if (Has) for (const auto& Q : H.Is->Outside()) { const FVector At = Ride::ToUnreal(Q.At); FWant W{FString::Printf(TEXT("out-%u"), Q.Is->Seed), FTransform(Ride::WayToUnreal({FMath::Sin(Q.Yaw), 0, FMath::Cos(Q.Yaw)}).ToOrientationQuat(), At), FVector::Dist(At, Eye) / 100, -1}; W.Of = Q.Is; Want.Add(W); } // the cars the shop's customers have come in
	Want.Sort([](const FWant& A, const FWant& B) { return A.Far < B.Far; }); const int32 Most = H.Is->RoomAt(Ride::FromUnreal(Eye)) ? 12 : 6; if (Want.Num() > Most) Want.SetNum(Most); while (Want.Num() && Want.Last().Far > 70) Want.Pop(); // through the garage door one sees a few of them, inside all
	for (auto I = H.Cars.CreateIterator(); I; ++I) if (!Want.ContainsByPredicate([&](const FWant& W) { return W.Id == I.Key(); })) { if (ARideCar* C = I.Value().Get()) C->Destroy(); H.Wears.Remove(I.Key()); I.RemoveCurrent(); }
	for (const FWant& W : Want)
	{
		ARideCar* C = H.Cars.FindRef(W.Id).Get(); if (!C) { if (SinceCar < .25) continue; SinceCar = 0; C = World->SpawnActorDeferred<ARideCar>(ARideCar::StaticClass(), FTransform::Identity, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn); if (!C) continue; C->bGhost = true; C->AutoPossessPlayer = EAutoReceiveInput::Disabled; C->MapName = MapOf; C->FinishSpawning(FTransform::Identity); H.Cars.Add(W.Id, C); }
		const FString Dressed = UTF8_TO_TCHAR((W.Of ? W.Of->Wears : Next->WearsAt(*H.Is, TCHAR_TO_UTF8(*W.Id))).c_str()); FString& Was = H.Wears.FindOrAdd(W.Id); const int32 Nr = Card(W.Of ? W.Of->Car : std::string(TCHAR_TO_UTF8(*W.Id))).Value; const bool bThere = Nr >= 0 && C->Stand_(Nr, W.At, Seconds, W.Far < 12, &Dressed, Was != Dressed); C->SetActorHiddenInGame(!bThere || (Bench_ == H.Is && std::find(Hides.begin(), Hides.end(), W.Spot) != Hides.end())); Was = Dressed;
	}
}
void FRideHomes::Show(double Clock, float Seconds, const FVector& Eye)
{
	if (!Here || !Mine_.IsValid()) return; if (!bLoaded) { bLoaded = !Loading || Loading->HasLoadCompleted(); if (!bLoaded) return; for (const std::string& M : Parts.Meshes()) (void)Mesh(M); } // Loading stays: it keeps the materials in memory, so that nothing has to be fetched from the disk while one looks
	UWorld* const World = Mine_->GetWorld(); const Ride::Vec Me = Ride::FromUnreal(Eye); bool bDone = false; // at most one thing is built for each picture
	Houses.Sort([&](const FHouse& A, const FHouse& B) { return A.Is->Far(Me.X, Me.Z) < B.Is->Far(Me.X, Me.Z); }); const FHouse* const Best = Houses.Num() && Houses[0].Is->Far(Me.X, Me.Z) < HomeLit ? &Houses[0] : nullptr; // the nearest first
	Beat = FMath::FInterpTo(Beat, Best && Best->Is->Want.bParty && Bass ? Bass(Best->Is->Owner) : 0., double(Seconds), 6.); Picture++; int32 Turn = Houses.Num() ? Picture % 2 ? 0 : int32(Picture / 2) % Houses.Num() : 0; // whether something has been chosen anew is asked of one house for each picture: every other time the nearest
	for (FHouse& H : Houses)
	{
		const bool bAsk = Turn-- == 0; if (!H.Root.IsValid()) { AActor* const A = World->SpawnActor<AActor>(); if (!A) continue; USceneComponent* const C = NewObject<USceneComponent>(A); A->SetRootComponent(C); C->SetMobility(EComponentMobility::Movable); C->RegisterComponent(); A->SetActorLocationAndRotation(Ride::ToUnreal(H.Is->At), FRotator(0, FMath::RadiansToDegrees(FMath::Atan2(-FMath::Cos(H.Is->Yaw), -FMath::Sin(H.Is->Yaw))), 0)); H.Root = A; }
		const double Far = H.Is->Far(Me.X, Me.Z); H.bNear = Far < HomeNear + (H.bNear ? 30 : 0); H.bLit = &H == Best; const bool bSeen = Far < (H.Is->Of == H_::Kind::Tower ? 6000 : 2500);
		if (bAsk) bDone = Refresh(H, PartsOf - 2, bSeen); if (bAsk) for (int32 K = 0; K < PartsOf && !bDone; K++) if (K != PartsOf - 2) { const H_::Part P = H_::Part(K); bDone = Refresh(H, K, H.bNear || (bSeen && Far < 900 && (P == H_::Part::GarageLights || P == H_::Part::Front))); }
		if (H.bNear) Move(H, Clock, Far); else if (H.Moves.Num()) { for (const auto& C : H.Moves) if (UStaticMeshComponent* Q = C.Get()) Q->DestroyComponent(); H.Moves.Reset(); H.MovesKey.Reset(); }
		if (bAsk || !H.bLit) Burn(H, Eye); if (H.bNear || H.Cars.Num()) Cars(H, Eye, Seconds); Folk(H, Clock, Eye); if (H.bLit) Wash(H, Clock);
		for (const Site::Noise& N : H.Is->Heard) if (Ears_ && N.What == Site::Hears::DoorSlides && (Ride::ToUnreal(N.Where) - Eye).Size() < 1200) Ears_->Tell(Ride::Little::Slide); H.Is->Heard.clear(); // garage doors and lifts are still without a sound: tools/unreal/sounds/list.txt has no good one yet
	}
}
std::string FRideHomes::Also() const { if (Extra.What == Site::Does::Song && !bHeld && At_) return "Next song"; return Mends.Nr < 0 || bHeld || !At_ ? std::string() : H_::bJob(Mends.Car) ? "Work on the customer's car" : Mends.bHigh ? "Work under this car" : "Paint and tune this car"; }
bool FRideHomes::Booth(Ride::PeerId Of, Ride::Vec& At, bool& bIn, const FVector& Eye) const
{
	const Site* const S = Next ? Next->Party_(Of) : nullptr; if (!S) return false; At = S->Speakers(); const Ride::Vec Me = Ride::FromUnreal(Eye); const Ride::Homes::Plan::Room* const R = S->RoomAt(Me - Ride::Vec{0, 1.5, 0}); bIn = R && R->Name != "terrace" && R->Name != "garage"; return true;
}
// Strangers at somebody's party: in twos and threes, some with a glass, looking at each other and now and then at whoever comes close. Brought one after the other; the same people in the same places for everybody.
static TAutoConsoleVariable<int32> PartyGuests(TEXT("ride.PartyGuests"), 9, TEXT("How many strangers may come to a party at somebody's house, 0 to 9"));
void FRideHomes::Folk(FHouse& H, double Clock, const FVector& Eye)
{
	const auto& G = H.Is->Guests; const bool bAny = !G.empty() && H.Is->Far(Eye.X / 100, Eye.Y / 100) < 90; if (!bAny) { if (H.Folk.Num()) { H.Folk.Reset(); if (UInstancedStaticMeshComponent* C = H.Drinks.Get()) C->DestroyComponent(); H.Drinks = nullptr; } return; }
	const int32 Many = FMath::Clamp(PartyGuests.GetValueOnGameThread(), 0, int32(G.size())); for (int32 K = 0; K < int32(G.size()); K++) if (const uint32 Who = G[size_t(K)].Seed; Who && (K >= H.Folk.Num() || H.Folk[K].Seed != Who)) for (int32 J = K + 1; J < H.Folk.Num(); J++) if (H.Folk[J].Seed == Who) { H.Folk.Swap(K, J); break; } /* somebody before them at the desk has gone: they stay who they are */ if (H.Folk.Num() != int32(G.size())) H.Folk.SetNum(int32(G.size())); TArray<FTransform> Glasses; const double Now = FPlatformTime::Seconds();
	for (int32 K = 0; K < H.Folk.Num(); K++)
	{
		FHouse::FGuest& S = H.Folk[K]; const Site::Guest& Q = G[size_t(K)]; if (S.Seed != Q.Seed) { S = FHouse::FGuest(); S.Seed = Q.Seed; } if ((K >= Many && !Q.Seed) || (Ride::ToUnreal(Q.At) - Eye).Size() > 4500) { if (S.Body) S.Body->Show(false); continue; }
		if (const bool bSoon = S.Body && S.Body->Soon(); !S.bTried || bSoon) { if (!bSoon) { if (Now - Brought < .35) continue; Brought = Now; S.bTried = true; S.Body = MakeUnique<FRidePerson>(); } /* still coming from the disk: asked again until they are there */ Ride::Self As; As.bGirl = Q.Seed ? Q.bGirl : K % 2 == 1; const auto Any = [&](int32 Of, int32 From) { uint32 N = Q.Seed ? Q.Seed * 7919u + uint32(Of) * 104729u + 31u : uint32((K + H.Is->Lot * 13) * 7919 + Of * 104729 + 31); if (!N) N = 31; N ^= N << 13; N ^= N >> 17; N ^= N << 5; return int(N % uint32(From)); }; static const int Tops[] = {0, 1, 3, 4, 0, 2}; As.Is().Of = {Any(0, 6), Any(1, As.bGirl ? 6 : 4), Any(2, 6), As.bGirl ? 1 + Any(3, 2) : Any(3, 4), Any(4, 3) ? 3 : 4, Tops[Any(5, 6)], Any(6, 2), As.bGirl ? 0 : Any(7, 2) * 2, 3 + Any(8, 3)}; if (!S.Body->Bring(Mine_->GetWorld(), As, 70 + K) && !S.Body->Soon()) S.Body.Reset(); }
		if (!S.Body || !*S.Body) continue; const Ride::Vec To = Ride::FromUnreal(Eye) - Q.At; const double Cs = FMath::Cos(Q.Yaw), Sn = FMath::Sin(Q.Yaw); const Ride::Vec Me{To.X * Cs - To.Z * Sn, To.Y, To.X * Sn + To.Z * Cs}; Ride::Vec Look{.7 * FMath::Sin(Clock * .23 + K * 2.1), 1.5, -1.2}; if (Me.Z < -.2 && Me.Length() < 2.6 && FMath::Sin(Clock * .4 + K) > -.2) Look = Me;
		Ride::Poser Pose(*S.Body->Rest()); const Ride::Frame3 Held = Ride::PoseIn(Pose, Q.bGlass ? Ride::InRoom::Glass : Ride::InRoom::Stands, {}, 0, Clock + K * 7.3, 0, Look); Ride::Frame3 B; B.At = Q.At; B.Right = {Cs, 0, -Sn}; B.Up = {0, 1, 0}; B.Out = {Sn, 0, Cs}; S.Body->Show(true); S.Body->Headless(false); S.Body->Move(Pose, B); if (!Q.bGlass) continue;
		const auto Out = [&](const Ride::Vec& V) { return Ride::Vec{V.X * Cs + V.Z * Sn, V.Y, V.Z * Cs - V.X * Sn}; }; Glasses.Add(FTransform(FMatrix(-Ride::WayToUnreal(Out(Held.Out)), Ride::WayToUnreal(Out(Held.Right)), Ride::WayToUnreal(Out(Held.Up)), FVector::ZeroVector).ToQuat(), Ride::ToUnreal(Q.At + Out(Held.At)), FVector(.88)));
	}
	UInstancedStaticMeshComponent* C = H.Drinks.Get(); if (!C) if (AActor* const A = H.Root.Get()) if (UStaticMesh* const M = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/World/Casino/SM_CaGlassA.SM_CaGlassA"), nullptr, LOAD_NoWarn | LOAD_Quiet)) { C = NewObject<UInstancedStaticMeshComponent>(A); C->SetupAttachment(A->GetRootComponent()); C->SetMobility(EComponentMobility::Movable); C->SetUsingAbsoluteLocation(true); C->SetUsingAbsoluteRotation(true); C->SetStaticMesh(M); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetCastShadow(false); C->RegisterComponent(); H.Drinks = C; }
	if (C) { if (C->GetInstanceCount() == Glasses.Num()) { if (Glasses.Num()) C->BatchUpdateInstancesTransforms(0, Glasses, true, true, true); } else { C->ClearInstances(); C->AddInstances(Glasses, false, true); } }
}
// The light during a party: every lamp drifts through deep colors by itself and breathes with the bass; no flashing. Afterwards they are as they were chosen.
void FRideHomes::Wash(FHouse& H, double Clock)
{
	const bool bOn = H.Is->Want.bParty; if (!bOn && !H.bWash) return; if (bOn && Picture % 3) return; H.bWash = bOn;
	for (int32 K = 0; K < PartsOf; K++) { const bool bGarage = K == PartsOf - 1 || (K < int32(H_::Part::Count) && H_::InGarage(H_::Part(K))), bOwn = K == int32(H_::Part::Pool) || K == int32(H_::Part::Garden) || K == int32(H_::Part::Fire) || K == int32(H_::Part::Sign); if (bOwn || bGarage) continue; const H_::Look Is = H.Is->Festive(); const H_::Tone T = H_::ToneOf(Is.House);
		for (int32 N = 0; N < H.Parts[K].Lamps.Num(); N++) if (const FLamp& L = H.Parts[K].Lamps[N]; ULocalLightComponent* C = L.C.Get()) if (!bOn || C->GetVisibleFlag()) { const H_::Tone W = bOn ? H_::PartyTone(Clock, K * 5 + N, Beat) : T; const double Full = L.Is.Power * HomeLevel / (L.Is.bSpot ? 4 * Ride::Pi : Ride::Pi); C->SetIntensity(float(Full * W.Bright * (bOn ? FMath::Min(T.Bright, 1.0) : 1))); C->SetLightColor(FLinearColor(float(L.Is.Red * W.Red), float(L.Is.Green * W.Green), float(L.Is.Blue * W.Blue))); } }
}
bool FRideHomes::Bench(FTransform& At, FVector& Wheel) const
{
	if (!Bench_) return false; const Site::Work W = Bench_->WorkOn(BenchNr, bBenchUnder); if (W.Nr < 0) return false; At = FTransform(Ride::WayToUnreal({FMath::Sin(W.Yaw), 0, FMath::Cos(W.Yaw)}).ToOrientationQuat(), Ride::ToUnreal(W.At));
	for (const FHouse& H : Houses) if (H.Is == Bench_) if (const TWeakObjectPtr<ARideCar>* C = H.Cars.Find(FString(UTF8_TO_TCHAR(W.Car.c_str())))) if (const ARideCar* A = C->Get()) Wheel = A->WheelAt(); return true;
}
double FRideHomes::Free(const FVector& From, const FVector& To) { if (!Bench_) return 1; const Ride::Vec A = Ride::FromUnreal(From), B = Ride::FromUnreal(To); Hides = Bench_->Between(A, B, BenchNr); return Bench_->Free(A, B); }
// The player's own shop: to the customer's car on its lift, and where it all is.
FRideHomes::Site* FRideHomes::Shop() const { if (Here && Next) for (const auto& S : Here->All) if (S->Of == H_::Kind::Shop && S->Owner == Next->Me() && S->Has) return S.get(); return nullptr; }
bool FRideHomes::AtShop(const Ride::Vec& P) const { const Site* const S = Shop(); return S && S->Far(P.X, P.Z) < S->Round + 4; }
uint32 FRideHomes::Taken(const std::vector<Ride::Vec>& Cars) const { const Site* const S = Shop(); return S ? S->Taken(Cars) : 0; }
bool FRideHomes::Shows(const std::string& Car) const { const Site* const S = Shop(); for (const FHouse& H : Houses) if (H.Is == S) if (const TWeakObjectPtr<ARideCar>* C = H.Cars.Find(FString(UTF8_TO_TCHAR(Car.c_str())))) return C->IsValid() && !C->Get()->IsHidden(); return false; }
bool FRideHomes::Lift(const std::string& Car, bool& bHigh)
{
	Site* const S = Shop(); if (!S) return false; for (int32 Nr = 0; Nr < int32(S->Has->Garage.size()); Nr++) for (const bool bUnder : {false, true}) if (const Site::Work W = S->WorkOn(Nr, bUnder); W.Nr >= 0 && W.Car == Car) { Bench_ = S; BenchNr = Nr; bBenchUnder = bUnder; bHigh = W.bHigh; return true; } return false;
}
void FRideHomes::Leave() { Bench_ = nullptr; BenchNr = -1; Hides.clear(); }
std::string FRideHomes::Says() const
{
	if (!At_ || !Takes()) return {}; using D = Site::Does; switch (Near.What) { case D::Buy: return H_::PriceOf(At_->Of) > 0 ? std::string("Open your custom shop: ") + Ride::Dollars(H_::PriceOf(At_->Of)) : std::string("Move in: ") + H_::NameOf(At_->Of); case D::Lift: return Near.bDown ? "Lower the lift" : "Raise the lift"; case D::Garage: return Near.bDown ? "Close the garage" : "Open the garage"; case D::Call: return "Call the elevator"; case D::Ride: return Near.bDown ? "Ride down" : "Ride up"; case D::Take: return At_->Has && size_t(Near.Nr) < At_->Has->Garage.size() && H_::bJob(At_->Has->Garage[size_t(Near.Nr)].Car) ? "Test drive this car" : "Drive this car"; case D::Desk: return Near.Nr ? "Talk to the customer" : "See your customers"; case D::Party: return Near.bDown ? "End the party" : "Start a party"; default: return {}; }
}
