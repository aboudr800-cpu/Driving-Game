#include "Game/RideCar.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/RectLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "UObject/UObjectIterator.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Game/RideMapSubsystem.h"
#include "Game/RideMood.h"
#include "Game/RideParty.h"
#include "Game/RideSpeed.h"
#include "Game/RideUnits.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformProcess.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "PipelineStateCache.h"
#include "Camera/PlayerCameraManager.h"
#if WITH_EDITOR
#include "ShaderCompiler.h"
#endif
#include "Sound/RideSound.h"
#include "World/RideLamps.h"
#include "World/RidePolice.h"
#include "World/RideTraffic.h"

// A beam on or off. Seen from behind it lights the mist; to who stands before the car the little cloud right at the lamp would hide the car's face.
static void Shine(USpotLightComponent* L, bool bOn, const FVector& Eye)
{
	L->SetVisibility(bOn); if (!bOn) return; const float Mist = ((Eye - L->GetComponentLocation()).GetSafeNormal() | L->GetForwardVector()) > (L->VolumetricScatteringIntensity < .05f ? .05 : .15) ? .012f : .13f; if (Mist != L->VolumetricScatteringIntensity) L->SetVolumetricScatteringIntensity(Mist);
}
ARideCar::ARideCar()
{
	PrimaryActorTick.bCanEverTick = true; AutoPossessPlayer = EAutoReceiveInput::Player0;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root")); const auto Part = [this](const FString& Name) { UStaticMeshComponent* C = CreateDefaultSubobject<UStaticMeshComponent>(*Name); C->SetupAttachment(RootComponent); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); return C; };
	Body = Part(TEXT("Body")); Glass = Part(TEXT("Glass")); Glass->SetCastShadow(false); SteeringWheel = Part(TEXT("SteeringWheel")); for (const TCHAR* Name : {TEXT("FrontLeft"), TEXT("FrontRight"), TEXT("RearLeft"), TEXT("RearRight")}) { WheelMeshes.Add(Part(Name)); Calipers.Add(Part(FString(Name) + TEXT("Caliper"))); }
	for (const TCHAR* Which : {TEXT("Left"), TEXT("Right")}) for (int32 K = 0; K < 5; K++) { static const TCHAR* const Kinds[] = {TEXT("Door"), TEXT("DoorGlass"), TEXT("Grip"), TEXT("Lever"), TEXT("Strap")}; UStaticMeshComponent* C = Part(FString(Kinds[K]) + Which); if (K && K < 4) C->SetupAttachment(DoorMeshes.Last(K - 1)); if (K == 1) C->SetCastShadow(false); DoorMeshes.Add(C); } // glass and handles hang on their door
	for (const TCHAR* Name : {TEXT("ModWing"), TEXT("ModWide"), TEXT("ModSplitter"), TEXT("ModSkirts"), TEXT("ModRoof")}) { UStaticMeshComponent* C = Part(Name); C->SetupAttachment(Body); PartMeshes.Add(C); } Plate = Part(TEXT("ModPlate")); Plate->SetupAttachment(Body);
	for (const TCHAR* Name : {TEXT("LampLeft"), TEXT("LampRight")}) { USpotLightComponent* L = CreateDefaultSubobject<USpotLightComponent>(Name); L->SetupAttachment(Body); L->SetMobility(EComponentMobility::Movable); L->SetIntensityUnits(ELightUnits::Candelas); L->SetIntensity(9000); L->SetAttenuationRadius(12000); L->SetInnerConeAngle(9); L->SetOuterConeAngle(33); L->SetUseTemperature(true); L->SetTemperature(5800); L->SetVolumetricScatteringIntensity(.13f); /* more, and the mist before the lamps is one white cloud */ L->SetSourceRadius(4); Lamps.Add(L); }
	Sound = CreateDefaultSubobject<URideSound>(TEXT("Sound")); Sound->SetupAttachment(RootComponent);
	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera")); Camera->SetupAttachment(RootComponent); Camera->SetUsingAbsoluteLocation(true); Camera->SetUsingAbsoluteRotation(true); Camera->SetFieldOfView(70);
}

void ARideCar::BeginPlay()
{
	GAreScreenMessagesEnabled = false; // the engine's red warnings are for the log, not for the player's screen
	Super::BeginPlay(); if (!bGhost) RideMood::Clean(GetWorld()); Road = GetWorld()->GetSubsystem<URideMapSubsystem>()->Open(MapName); if (bGhost) { SetActorTickEnabled(false); Camera->Deactivate(); Inside.Cabin.Open(this, Body, Glass, SteeringWheel, DoorMeshes[0], DoorMeshes[5]); return; } if (!Road) return;
	const auto& All = Ride::CarCards(); int32 Mine = 4; for (size_t K = 0; K < All.size(); K++) if (All[K].Id == TCHAR_TO_UTF8(*CarId)) Mine = int32(K);
	{ FString Old; FFileHelper::LoadFileToString(Old, *(FPaths::ProjectSavedDir() / TEXT("Wheel.txt"))); Rig.Open(TCHAR_TO_UTF8(*Old)); Pads.Open(); } // the steering wheel as it was set up last time
	Screen.Menu.Shut = [this](int Car) { const Ride::CarSpec& S = Ride::Cars()[size_t(Car)]; return S.bPrize && !Foot.Store.Habits.Has.Owns(S.Id); }; if (!Screen.Open(GetWorld(), *Road)) Screen.Kept.Car = Mine; // the car set in the editor, until the player chooses one
	for (size_t K = 0; K < Screen.Menu.Places.size(); K++) if (FString(UTF8_TO_TCHAR(Screen.Menu.Places[K].c_str())).Equals(MapName, ESearchCase::IgnoreCase)) Screen.Kept.Place = int(K); for (int32 G = 0; G < 2; G++) for (int32 K = 0; K < 9; K++) Screen.Menu.Without[size_t(G)][size_t(K)] = FRidePerson::Lacks(G == 1, Ride::Character::Part(K));
	Posts = GetWorld()->SpawnActor<ARideLamps>(); Posts->Open(); Others = GetWorld()->SpawnActor<ARideTraffic>(); Others->Open(*Road, Crowd()); // the forest's roads are for driving fast
	Foot.Open(this, *Road, Sound); Screen.Over = [this](Ride::Sheet& S, bool bPad) { if (Police && !Screen.bPhoto && !Screen.Menu.bOpen) Chased.Draw(S, Police->Says(), double(GetWorld()->GetDeltaSeconds())); if (Physics) Foot.Draw(S, *Physics, Screen.bPhoto, bPad, GetWorld()->GetDeltaSeconds());
		if (URideParty* R = Room_(); R && Physics && !Screen.Menu.bOpen) if (const APlayerController* C = Cast<APlayerController>(GetController())) { Ride::CrewState N; Crew.Tags(*R, *C, *Physics, N); N.bTags = Screen.Kept.bTags; N.bMiles = Screen.Kept.Measure == Ride::Units::Miles; N.bTalking = R->Speaks(); N.bQuiet = Screen.bPhoto; N.bList = !Racing.Lists(); N.Tip = TCHAR_TO_UTF8(*R->TakeTip()); if (N.Tip.empty()) std::swap(N.Tip, Racing.Tip); Names.Draw(S, N, double(GetWorld()->GetDeltaSeconds())); } if (!Screen.bPhoto && !Screen.Menu.bOpen) { Inside.Draw(S, GetWorld()->GetDeltaSeconds()); Purse.Draw(S, Earns, Foot.Store.Habits.Has.Cash, double(GetWorld()->GetDeltaSeconds())); { const Ride::Binds& Hands = Screen.Kept.Hands; const auto Key = [&](Ride::Job J) { return Hands.Says(J, bPad && !Hands.Pad[size_t(J)].empty()); }; Track.Yes = Key(Ride::Job::Race); Track.Else = Key(Ride::Job::RaceType); } if (!Racing.Lists()) Track.Draw(S, Screen.Kept.Measure == Ride::Units::Kilometres, double(GetWorld()->GetDeltaSeconds()), Sound); } };
	Track.Open(this, *Road); if (Track.Races) { Track.Races->Clock = [this] { const URideParty* U = Room_(); return U ? U->Now() : 0.0; }; Track.Races->Pay = [this](double Sum) { Foot.Store.Earn(Sum); }; Track.Races->Tip = [this](const std::string& T) { Racing.Tip = T; }; Track.Races->Put = [this](const Ride::Place& At) { if (!Physics) return; Foot.Back(); Physics->PutAt(At); Rig.Calm(); Earns.Drop(); Steer = 0; bFreshView = true; }; } Screen.Menu.Board = &Track.Board; Racing.Open(this, *Road); Racing.Rules->Clock = [this] { const URideParty* R = Room_(); return R ? R->Now() : 0.0; }; Racing.Rules->Card = [this] { const Ride::Rated& Is = Screen.Menu.RatedNow(Screen.Kept, Screen.Kept.Car); return Ride::RaceCard{Ride::CarCards()[size_t(Screen.Kept.Car)].Name, Is.Class, FMath::RoundToInt32(Is.Power)}; }; Racing.Rules->Clear = [this](double X, double Z, double Metres) { if (Others) Others->Clear({X, 0, Z}, Metres); }; Racing.Rules->Placed = [this] { Foot.Back(); Rig.Calm(); Earns.Drop(); Steer = 0; bFreshView = true; if (Others) Others->Clear(Physics->Pos); };
	Screen.Race = [this](Ride::Sheet& S, bool bPad) { const Ride::Binds& Hands = Screen.Kept.Hands; const bool bHas = !Hands.Pad[size_t(Ride::Job::Race)].empty(); Racing.Draw(S, Hands.Says(Ride::Job::Race, bPad && bHas), Screen.Kept.Measure == Ride::Units::Miles, !Screen.Menu.bOpen && !Screen.Maps(), double(GetWorld()->GetDeltaSeconds()), Sound); };
	Live();
	Inside.Open(this, Body, Glass, SteeringWheel, DoorMeshes[0], DoorMeshes[5], Screen.Kept, Sound); Inside.Click = [this](uint8 What) { if (const TSharedPtr<Ride::StepSound> S = Sound->Steps()) S->Tell(Ride::Little(What)); }; Effects.Open(this); Fall.Open(this); Screen.Travel = [this](const Ride::MapView::Aim& To) { if (!Physics || Racing.Held()) return; Foot.Back(); double Speed = 0; Ride::Place At = To.At; URideParty* const R = Room_(); if (To.Friend && R && R->Room()) if (const Ride::Friend* F = R->Room()->Nr(To.Friend)) if (const auto Free = R->Room()->Beside(*F, Speed)) At = *Free; if (Speed > 0) Physics->Launch(At, Speed); else Physics->PutAt(At); bFreshView = true; if (Others) Others->Clear(Physics->Pos); }; if (MapName.Equals(TEXT("highway"), ESearchCase::IgnoreCase) && !Road->Pads().empty()) { const Ride::Pad& Q = Road->Pads()[0]; Effects.Yard(Ride::ToUnreal({Q.X, Q.Height, Q.Z})); } // cones to practise between, on the big car park
	Inside.Do = [this](const std::string& What) { Ride::Choices& K = Screen.Kept; if (What == "gearbox") { K.bManual = !K.bManual; if (Physics) Physics->bManual = K.bManual; } else if (What == "wipers") { K.Wiping = (K.Wiping + 1) % 4; Racing.Tip = std::string("Wipers: ") + Ride::WiperName(Ride::WiperMode(K.Wiping)); } else if (What == "headlights") K.Headlights = (K.Headlights + 1) % 3; else if (What == "reset") { if (Racing.Held()) return; Physics->Reset(); bFreshView = true; } Screen.Save(); };
	if (Screen.Menu.IsShut(Screen.Kept.Car)) Screen.Kept.Car = Screen.Menu.IsShut(Mine) ? 4 : Mine; Enter(Screen.Kept.Car); if (Physics) { Police = GetWorld()->SpawnActor<ARidePolice>(); Police->Open(*Road, Others, *Physics, bRaces() ? 0 : Screen.Kept.Police); if (Police->Rules) Police->Rules->Ended = [this](bool bCaught, const std::string& Level, double Long) { if (!bCaught) { Earns.Escaped(Level, Long); Deed(Ride::Homes::Feat::Police, 1); } else { double Cash = Foot.Store.Habits.Has.Cash; Earns.Arrested(Cash); Foot.Store.Earn(Cash - Foot.Store.Habits.Has.Cash); } }; } Answer(Ride::Menu::Asks::Mood); Answer(Ride::Menu::Asks::Setting); Storm.Open(this, Sound); Storm.Struck = [this](int32 Nr) { if (URideParty* R = Room_(); R && R->Room()) R->Room()->Say(Ride::Said::Strike, Nr); }; Enter_();
}
void ARideCar::EndPlay(const EEndPlayReason::Type Reason) { Drogue.Close(); Test.Stop(true); if (!bGhost) FRideSpeed::Get().Back(); if (bGhost) { Inside.Cabin.Close(); LetGo(); Super::EndPlay(Reason); return; } Pads.Close(); Racing.Close(); Track.Close(); Rolls.Close(); Screen.Menu.Board = nullptr; Screen.Race = nullptr; if (URideParty* R = Room_(); R && R->Room()) { R->Room()->Leave(); R->Room()->OnSay = nullptr; R->Room()->OnTimes = nullptr; R->Room()->SkyOf = nullptr; R->Room()->OnSky = nullptr; } if (bLives) { Screen.Kept.Hour = Heaven.Hour(); Screen.Kept.Sky = Heaven.Keep(); } Screen.Save(); Fall.Close(); Storm.Close(); Crew.Close(); Effects.Close(); Inside.Close(); Me.Drop(); Under.Close(); Rig.Close(); GetWorld()->GetSubsystem<URideMapSubsystem>()->SetBuilt(nullptr); Screen.GiveBack(); Foot.Close(); Screen.Over = nullptr; Screen.Close(GetWorld()); Super::EndPlay(Reason); }

// Another car, where the last one stood, or at the start.
void ARideCar::Enter(int32 Car)
{
	bComing = false; if (!Counter->bStays) Foot.Back(); if (!bBorrows) Screen.GiveBack(); const auto& All = Ride::CarCards(); CarId = UTF8_TO_TCHAR(All[size_t(FMath::Clamp(Car, 0, int32(All.size()) - 1))].Id.c_str()); const Ride::CarSpec* Spec = Ride::FindCar(TCHAR_TO_UTF8(*CarId)); if (!Spec) return;
	Ride::Place At = Road->OnRoad(FMath::Clamp(StartPoint, 0, int32(Road->Points().size()) - 1), 1); if (Physics) At = {Physics->Pos.X, Physics->Pos.Z, FMath::Atan2(-Physics->Fwd.X, -Physics->Fwd.Z)};
	const TUniquePtr<Ride::CarPhysics> Old = MoveTemp(Physics); Physics = MakeUnique<Ride::CarPhysics>(Ride::SpecOf(Screen.Kept, Screen.Kept.Car), *Road); /* Old: the police still know it until they are told */ Physics->PutAt(At); Physics->bManual = Screen.Kept.bManual; Track.Changed(); Drogue.Flies = Ride::Parachute(); if (Racing.Rules) Racing.Rules->Car = Physics.Get(); if (URideParty* R = Room_(); R && R->Room()) R->Room()->SetCar(*Physics); if (Police) Police->SetCar(*Physics); Left = 0; Driver.Reset(); Rims.Take(); Dress(); Wear(); Shoe(); Draw(1, 0); Sound->Play(Physics->S); if (Ride::Homes::Neighbors* const N = Foot.Homes.Rules(); N && !bBorrows) N->Driving(TCHAR_TO_UTF8(*CarId), 0);
}

// The rims and tires of the workshop, or the car's own again.
void ARideCar::Shoe()
{
	const int32 Car = Screen.Kept.Car; const auto R = Ride::ShoesOf(Screen.Kept, Car); ShodWith = Screen.Kept.Bays[size_t(Car)].Has(Ride::Bay::Slot::Tires); Strap(); if (R) { Rims.Order(Car, *R, Ride::WithOf(Screen.Kept, Car), Ride::MetalOf(Screen.Kept, Car)); return; }
	if (Rims.bOn) { Rims.Take(); Dress(); Wear(); } else Rims.Take();
}

// The wheelie bar that comes with the four-link, and the pack of the parachute that comes with big slicks. Made by tools/unreal/park_parts.py to stand at the rear axle and at the tail; every car has its own overhang.
void ARideCar::Strap()
{
	const Ride::Bay::Build& B = Screen.Kept.Bays[size_t(Screen.Kept.Car)]; if (!Physics) return; const Ride::CarSpec& S = Physics->S; double Tail = S.HalfOutline.empty() ? S.Length / 2 : 0; for (const auto& O : S.HalfOutline) Tail = FMath::Max(Tail, double(O[1])); const double Over = FMath::Max(.5, Tail - S.Wheelbase / 2);
	const auto Hang = [this](TObjectPtr<UStaticMeshComponent>& C, const TCHAR* Name, bool bOn, const FVector& At, const FVector& Size)
	{
		if (!bOn) { if (C) C->SetVisibility(false); return; } if (!C) { UStaticMesh* const M = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/World/Park/SM_%s.SM_%s"), Name, Name), nullptr, LOAD_NoWarn | LOAD_Quiet); if (!M) return; C = NewObject<UStaticMeshComponent>(this); C->SetupAttachment(Body); C->SetStaticMesh(M); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->RegisterComponent(); }
		C->SetRelativeLocation(At * 100); C->SetRelativeScale3D(Size); C->SetVisibility(true);
	};
	Hang(WheelieBar, TEXT("DragBar"), B.Has(Ride::Bay::Slot::Chassis) > 1, FVector(-S.Wheelbase / 2, 0, 0), FVector((Over + .45) / 1.45, 1, 1)); Hang(Chute, TEXT("DragChute"), B.Has(Ride::Bay::Slot::Tires) > 2, FVector(-S.Wheelbase / 2 - Over, 0, 0), FVector::OneVector);
}

// Paint, finish, rims, calipers and glass as the garage has them. unreal_cars.py puts what a material is for into its name.
void ARideCar::Wear()
{
	const Ride::Dress D = Ride::Worn(Screen.Kept, Screen.Kept.Car); const auto Linear = [](const Ride::Ink& C) { return FLinearColor::FromSRGBColor(FColor(uint8(C.R * 255), uint8(C.G * 255), uint8(C.B * 255))); }; UTexture* const Plain = LoadObject<UTexture>(nullptr, TEXT("/Game/World/Textures/T_White_C.T_White_C"));
	bGlows = D.bGlow; if (bGlows) GlowInk = Linear(D.Glow); if (Rims.bOn) Rims.Paint(D.bCaliper ? Linear(D.Caliper) : FLinearColor(.323f, .003f, .008f)); // red, as the maker has them
	TArray<UStaticMeshComponent*> Parts = {Body, Glass, SteeringWheel}; for (const TObjectPtr<UStaticMeshComponent>& C : DoorMeshes) Parts.Add(C); for (const TObjectPtr<UStaticMeshComponent>& C : PartMeshes) Parts.Add(C); Parts.Add(Plate); if (UStaticMeshComponent* W = Inside.Cabin.DriversPane()) Parts.Add(W); if (!Rims.bOn) { for (const TObjectPtr<UStaticMeshComponent>& W : WheelMeshes) Parts.Add(W); for (const TObjectPtr<UStaticMeshComponent>& W : Spin.Spokes) Parts.Add(W); for (const TObjectPtr<UStaticMeshComponent>& W : Spin.Fast) Parts.Add(W); Spin.Paint(D.bRim, Linear(D.Rim), D.Metal.Metal, D.Metal.Rough); }
	{ TArray<UStaticMeshComponent*> Lit = {Body, Glass}; for (const TObjectPtr<UStaticMeshComponent>& C : DoorMeshes) Lit.Add(C); for (const TObjectPtr<UStaticMeshComponent>& C : PartMeshes) Lit.Add(C); for (UStaticMeshComponent* C : Lit) { C->SetCustomPrimitiveDataFloat(30, float(D.HeadSmoke)); C->SetCustomPrimitiveDataFloat(31, float(D.TailSmoke)); C->SetCustomPrimitiveDataFloat(32, D.bClearTail ? 1.f : 0.f); } for (USpotLightComponent* L : Lamps) RideBeam(L, float(24000 * (1 - .4 * D.HeadSmoke))); } // smoked lamps and clear tail lights: M_CarLamp and M_CarGlass read them
	if (!Rims.bOn) for (const TObjectPtr<UStaticMeshComponent>& C : Calipers) Parts.Add(C); const Ride::Sheets& Sheet = Ride::SheetsOf(Screen.Kept.Car); const bool bGtd = CarId == TEXT("gtd");
	// Stitching and piping follow the paint, as if ordered to match, unless the player chose a colour for the cabin.
	const auto Matching = [](const FLinearColor& C) { const float Hi = FMath::Max3(C.R, C.G, C.B), Lo = FMath::Min3(C.R, C.G, C.B), L = (Hi + Lo) / 2, To = FMath::Clamp(L * .8f, .16f, .5f), K = (1 - FMath::Abs(2 * To - 1)) / FMath::Max(.001f, 1 - FMath::Abs(2 * L - 1)); return FLinearColor(FMath::Max(0.f, To + (C.R - L) * K), FMath::Max(0.f, To + (C.G - L) * K), FMath::Max(0.f, To + (C.B - L) * K)); };
	const auto Laid = [&](UMaterialInstanceDynamic* I, int32 Kind, const UStaticMeshComponent* C) // what lies on it by where it is on the car: finish, stripes, bare carbon. Doors turn, so they say where they hang while shut
	{
		Ride::Vec At = Sheet.Shell * -1.; if (Foot.Doors.Of) for (int32 S = 0; S < 2; S++) if (C == DoorMeshes[S * 5]) At += Foot.Doors.Of->Leaf[size_t(S)].Hinge; I->SetVectorParameterValue(TEXT("Rest"), FLinearColor(float(At.X), float(At.Y), float(At.Z), 0)); I->SetScalarParameterValue(TEXT("Kind"), float(Kind));
		const auto Outline = [I](const TCHAR* Name, const Ride::Panel& P, int32 Pairs, bool bOn) { const bool bIs = bOn && P.Edge.size() > 1; I->SetScalarParameterValue(*FString::Printf(TEXT("%sLow"), Name), bIs ? float(P.Low) : 0.f); if (bIs) for (int32 K = 0; K < Pairs; K++) { const auto &A = P.Edge[FMath::Min(size_t(K * 2), P.Edge.size() - 1)], &B = P.Edge[FMath::Min(size_t(K * 2 + 1), P.Edge.size() - 1)]; I->SetVectorParameterValue(*FString::Printf(TEXT("%s%d"), Name, K), FLinearColor(float(A[0]), float(A[1]), float(B[0]), float(B[1]))); } }; Outline(TEXT("Hood"), Sheet.Hood, 7, D.bHood); Outline(TEXT("Roof"), Sheet.Roof, 4, D.bRoof);
	};
	const auto Own_ = [this](UStaticMeshComponent* C, int32 K, UMaterialInterface* Built) { UMaterialInstanceDynamic* I = Cast<UMaterialInstanceDynamic>(C->GetMaterial(K)); if (I && I->Parent == Built) { I->ClearParameterValues(); return I; } I = UMaterialInstanceDynamic::Create(Built, this); C->SetMaterial(K, I); return I; }; // the one it has, wiped clean: a new one has the renderer take the whole car out and put it in again, for every step of a slider
	const Ride::Trim& Cut = Screen.Kept.Looks[size_t(Screen.Kept.Car)].Cabin; const std::string& Maker = Ride::CarCards()[size_t(Screen.Kept.Car)].Id; const bool bCut = !Cut.Plain() && Ride::HasTrim(Maker); const Ride::TrimNumbers Sewn = bCut ? Ride::NumbersOf(Maker, Cut) : Ride::TrimNumbers(); // a cabin in other colours and materials: Cabin/Trim.h
	for (UStaticMeshComponent* C : Parts) if (UStaticMesh* M = C->GetStaticMesh()) for (int32 K = 0; K < M->GetStaticMaterials().Num(); K++)
	{
		UMaterialInterface* Built = M->GetMaterial(K); if (!Built) continue; const FString Name = Built->GetName(); const auto Is = [&Name](const TCHAR* Job) { return Name.Contains(FString(TEXT("_")) + Job + TEXT("__")); }; if (Is(TEXT("screen")) || Is(TEXT("cluster")) || Is(TEXT("shift"))) continue; // the cabin looks after these
		if (Is(TEXT("badge"))) // dark letters, and silver ones where the paint is dark, as Porsche does it
		{
			const bool bSilver = D.Paint.R * .3 + D.Paint.G * .59 + D.Paint.B * .11 < .3; UMaterialInstanceDynamic* I = Own_(C, K, Built); if (bSilver) { I->SetVectorParameterValue(TEXT("Colour"), FLinearColor(.66f, .67f, .68f)); I->SetScalarParameterValue(TEXT("Metal0"), .6f); I->SetScalarParameterValue(TEXT("Rough0"), .38f); } continue;
		}
		if (Is(TEXT("plate"))) // the number plate, as typed in the garage
		{
			const Ride::Look& L = Screen.Kept.Looks[size_t(Screen.Kept.Car)]; const Ride::PlateStyle& P = Ride::PlateStyles()[size_t(L.Plate)]; const Ride::PlateSigns G = Ride::SignsOf(L); UMaterialInstanceDynamic* I = Own_(C, K, Built); C->SetVisibility(L.Plate + 1 < int32(Ride::PlateStyles().size())); const auto Tone = [](uint32 V) { return FLinearColor::FromSRGBColor(FColor(uint8(V >> 16), uint8(V >> 8), uint8(V))); };
			I->SetVectorParameterValue(TEXT("Ground"), Tone(P.Ground)); I->SetVectorParameterValue(TEXT("Ink"), Tone(P.Ink)); I->SetVectorParameterValue(TEXT("Words"), Tone(P.Words)); FLinearColor Strip = Tone(P.Strip); Strip.A = P.Strip ? 24.f : 0.f; I->SetVectorParameterValue(TEXT("Strip"), Strip); I->SetScalarParameterValue(TEXT("Pitch"), G.Pitch);
			for (size_t H = 0; H < 2; H++) { I->SetVectorParameterValue(H ? TEXT("Signs1") : TEXT("Signs0"), FLinearColor(G.Sign[H * 4], G.Sign[H * 4 + 1], G.Sign[H * 4 + 2], G.Sign[H * 4 + 3])); I->SetVectorParameterValue(H ? TEXT("Spots1") : TEXT("Spots0"), FLinearColor(G.At[H * 4], G.At[H * 4 + 1], G.At[H * 4 + 2], G.At[H * 4 + 3])); }
			const Ride::FrameSigns S = Ride::FrameOf(L); I->SetVectorParameterValue(TEXT("Frame"), FLinearColor(S.bOn ? 1.f : 0.f, float(S.Logo), S.LogoAt, 0)); I->SetVectorParameterValue(TEXT("FrameInk"), Tone(S.Ink)); static const FName Lines[] = {TEXT("Name0"), TEXT("Name1"), TEXT("Name2"), TEXT("Name3"), TEXT("Name4")}; for (size_t H = 0; H < 5; H++) I->SetVectorParameterValue(Lines[H], FLinearColor(S.Letters[H * 4], S.Letters[H * 4 + 1], S.Letters[H * 4 + 2], S.Letters[H * 4 + 3])); continue;
		}
		const bool bPaint = Is(TEXT("paint")), bSecond = Is(TEXT("second")), bTrim = Is(TEXT("trim")), bAccent = D.bInside && Is(TEXT("accent")), bRim = D.bRim && Is(TEXT("rim")), bCaliper = D.bCaliper && Is(TEXT("caliper")), bGlass = D.Tint >= 0 && Is(TEXT("glass"));
		if (bCut && !Is(TEXT("paint")) && !Is(TEXT("second")) && !Is(TEXT("rim")) && !Is(TEXT("caliper")) && !Is(TEXT("glass"))) if (UMaterialInterface* const Hide = Tailored(Built))
		{
			UMaterialInstanceDynamic* const I = Own_(C, K, Hide); const auto Tell = [I](const TCHAR* What, size_t Z, const std::array<float, 4>& V) { I->SetVectorParameterValue(*FString::Printf(TEXT("%s%d"), What, int32(Z) + 1), FLinearColor(V[0], V[1], V[2], V[3])); };
			for (size_t Z = 0; Z < Ride::TrimParts; Z++) if (Sewn.Tone[Z][3] > .5f) { Tell(TEXT("Tone"), Z, Sewn.Tone[Z]); Tell(TEXT("Feel"), Z, Sewn.Feel[Z]); Tell(TEXT("More"), Z, Sewn.More[Z]); } if (bAccent) { I->SetVectorParameterValue(TEXT("Accent"), Linear(D.Inside)); I->SetScalarParameterValue(TEXT("AccentOn"), 1); } continue;
		}
		if (!bPaint && !bSecond && !bTrim && !bAccent && !bRim && !bCaliper && !bGlass) { C->SetMaterial(K, Built); continue; }
		UTexture* Painted = nullptr; Built->GetTextureParameterValue(FName(TEXT("Map")), Painted); const bool bLivery = bPaint && Painted && Painted != Plain && Screen.Kept.Looks[size_t(Screen.Kept.Car)].Of[0] == 0; if (bLivery && !D.Stripes && !D.bHood && !D.bRoof) { C->SetMaterial(K, Built); continue; } // a race car's own livery is its first paint
		UMaterialInstanceDynamic* I = Own_(C, K, Built); if (bGlass) { I->SetScalarParameterValue(TEXT("Tint"), float(D.Tint)); Film = float(D.Tint); bFromIn = false; continue; }
		if (bAccent) { I->SetVectorParameterValue(TEXT("Accent"), Linear(D.Inside)); I->SetScalarParameterValue(TEXT("AccentOn"), 1); continue; } if (bTrim) { if (!Painted || Painted == Plain) I->SetVectorParameterValue(TEXT("Colour"), D.bInside ? Linear(D.Inside) : Matching(Linear(D.Paint))); continue; }
		if (bPaint) { Laid(I, bLivery ? 0 : D.Kind, C); I->SetScalarParameterValue(TEXT("Band"), float(D.Stripes)); I->SetVectorParameterValue(TEXT("Stripe"), Linear(D.Stripe)); if (bLivery) continue; }
		if (bSecond) { const bool bBare = bGtd && !D.bSecond && !D.SecondKind; Laid(I, bBare ? 7 : D.SecondKind ? D.SecondKind : D.bSecond ? 1 : 0, C); if (!D.bSecond) { if (bBare) I->SetVectorParameterValue(TEXT("Colour"), FLinearColor(.012f, .012f, .012f)); continue; } } // the Mustang's comes in bare weave
		I->SetVectorParameterValue(TEXT("Colour"), Linear(bPaint ? D.Paint : bSecond ? D.Second : bRim ? D.Rim : D.Caliper)); if (Painted) I->SetTextureParameterValue(TEXT("Map"), Plain);
		if (bRim) { I->SetScalarParameterValue(TEXT("Metal0"), float(D.Metal.Metal)); I->SetScalarParameterValue(TEXT("Rough0"), float(D.Metal.Rough)); I->SetScalarParameterValue(TEXT("Coat0"), float(D.Metal.Varnish)); }
	}
}

// The material that takes the colours of a trimmed cabin in the place of this one (unreal_cars.py), if this one is of the cabin. Looked for once: the disk is asked only the first time.
UMaterialInterface* ARideCar::Tailored(UMaterialInterface* Built)
{
	const FName Of = Built->GetFName(); if (const TWeakObjectPtr<UMaterialInterface>* const Has = Cloth.Find(Of); Has && (Has->IsValid() || Has->IsExplicitlyNull())) return Has->Get(); const FString Path = Built->GetOutermost()->GetName() + TEXT("_cabin"); UMaterialInterface* const Is = FPackageName::DoesPackageExist(Path) ? LoadObject<UMaterialInterface>(nullptr, *(Path + TEXT(".") + Built->GetName() + TEXT("_cabin")), nullptr, LOAD_NoWarn | LOAD_Quiet) : nullptr; Cloth.Add(Of, Is); return Is;
}

FString ARideCar::FolderOf(const Ride::Choices& C, const FString& Id) const { const int32 Kit = Ride::WithOf(C, C.Car).Kit; return Kit < 0 ? Id : Id + TEXT("_") + UTF8_TO_TCHAR(Ride::Kits()[size_t(Kit)].Id.c_str()); } // a car with a body kit is a set of meshes of its own

// Another car was chosen: the last one stays until the new one has come from the disk. Whoever goes along the cards has only the one they stop at loaded.
void ARideCar::Fetched(float Seconds)
{
	if (!bComing) return; Turns += Seconds; if (Screen.Menu.bOpen && Turns < .2f) return; const FString Id = UTF8_TO_TCHAR(Ride::CarCards()[size_t(Screen.Kept.Car)].Id.c_str()); if (!Fetch.Ready(FolderOf(Screen.Kept, Id), Id) && Turns < 15) return; Enter(Screen.Kept.Car); Fetch.Drop(); bFreshView = true;
}

void ARideCar::Answer(Ride::Menu::Asks Asked)
{
	using Asks = Ride::Menu::Asks; const Ride::Choices& K = Screen.Kept; if (Asked == Asks::Car) { if (!Physics) { Enter(K.Car); return; } bComing = true; Turns = 0; return; } if (bComing && Asked != Asks::Nothing) Enter(K.Car); /* something is to be done to a car that is still on its way */ if (Asked == Asks::Look) Wear(); else if (Asked == Asks::Bench) { WornAt = -9; const Asks Did = Screen.Menu.Did; if (const TSharedPtr<Ride::StepSound> S = Sound->Steps()) S->Tell(Did == Asks::Wheels || Did == Asks::Body ? Ride::Little::Clunk : Ride::Little::Tick); } /* the car in the garage dresses itself from what is kept */
	else if (Asked == Asks::Wheels || Asked == Asks::Body) { Physics->Refit(Ride::SpecOf(K, K.Car)); if (Asked == Asks::Body) { Dress(); Wear(); } Shoe(); } // it drives with what it wears from this moment on
	else if (Asked == Asks::Springs) { const Ride::CarSpec Was = Physics->S; Physics->Refit(Ride::SpecOf(K, K.Car)); { const Ride::CarSpec& Is = Physics->S; if (Was.Voice != Is.Voice || Was.Redline != Is.Redline || Was.Idle != Is.Idle || Was.SoundLoud != Is.SoundLoud || Was.SoundBright != Is.SoundBright || Was.SoundWhistle != Is.SoundWhistle || Was.SoundPops != Is.SoundPops) Sound->Play(Is); } /* another engine or exhaust is heard at once */ if (K.Bays[size_t(K.Car)].Has(Ride::Bay::Slot::Tires) != ShodWith) Shoe(); else Strap(); }
	else if (Asked == Asks::Mood && Screen.Menu.Moods[size_t(K.Mood()) % Screen.Menu.Moods.size()] == "Living") { if (!bLives) { bLives = true; SkyBy = -1; SetHour_ = -1; SetDay = SetSky = -1; Turned_(true); } }
	else if (Asked == Asks::Mood) { if (bLives) Screen.Kept.Sky = Heaven.Keep(); bLives = false; Foot.Hour.clear(); Foot.Forecast.clear(); Air = Ride::SkyNow(); SkyGrip = 1; const double Grip = RideMood::Apply(GetWorld(), UTF8_TO_TCHAR(Screen.Menu.Moods[size_t(K.Mood()) % Screen.Menu.Moods.size()].c_str())); Air.Rain = double(RideMood::Rain()); Air.Wind = 2 + 2 * Air.Rain; /* the card Rain had everything wet, and nothing fell */ GetWorld()->GetSubsystem<URideMapSubsystem>()->SetWetness(Grip); if (Others) Others->SetPace(Grip < .8 ? .86 : 1); }
	else if (Asked == Asks::Force) Rig.bChanged = true;
	else if (Asked == Asks::Learn) Rig.Learn();
	else if (Asked == Asks::Skip) { Rig.Skip(); Rig.bChanged = true; }
	else if (Asked == Asks::Check) Rig.Check();
	else if (Asked == Asks::Blur) RideMood::Clean(GetWorld(), K.Blur);
	else if (Asked == Asks::Setting) { RideMood::Clean(GetWorld(), K.Blur); if (Physics) Physics->bManual = K.bManual; Effects.Smoke = K.Smoke; if (bLives) Turned_(false); Sound->SetTaste(K.Crackle, K.Bangs); if (URideParty* R = Room_(); R && R->Room() && !R->Room()->Host()) { Screen.Kept.Police = R->Room()->World().Police; Screen.Kept.bBumps = R->Room()->World().bBumps; } if (Police) Police->SetLevel(bRaces() ? 0 : K.Police); } // in somebody's room their word counts
	else if (Asked == Asks::Room || Asked == Asks::Join || Asked == Asks::Leave || Asked == Asks::Invite || Asked == Asks::Visit)
	{
		URideParty* R = Room_(); if (!R) return; if (Asked == Asks::Room) R->Host(); else if (Asked == Asks::Join) R->Join(UTF8_TO_TCHAR(Screen.Menu.Typed.c_str())); else if (Asked == Asks::Invite) R->Invite(); else if (Asked == Asks::Leave) { R->Quit(); Answer(Asks::Setting); Answer(Asks::Mood); if (Others) Others->SetAmount(Crowd()); }
		else if (R->Room() && !Racing.Held()) if (const Ride::Friend* F = R->Room()->Nr(Screen.Menu.Chosen_)) { double Speed = 0; if (const auto At = R->Room()->Beside(*F, Speed)) { Foot.Back(); Physics->Launch(*At, Speed); bFreshView = true; } }
		Foot.SetFriends(R->Room() ? R->Room()->Cars() : std::vector<Ride::NearCar>()); if (Asked == Asks::Room || Asked == Asks::Join) Enter_();
	}
	else if (Asked == Asks::Go) { if (URideParty* R = Room_(); R && R->Room()) { if (!R->Room()->Host()) return; const FString To = UTF8_TO_TCHAR(Screen.Menu.Places[size_t(K.Place) % Screen.Menu.Places.size()].c_str()); if (!To.Equals(MapName, ESearchCase::IgnoreCase)) { Ride::WorldNow W = R->Room()->World(); W.Map = TCHAR_TO_UTF8(*To); W.Mood = K.Mood(); R->Room()->SetWorld(W); R->Room()->Leave(); } } /* everybody comes along */ const FString To = UTF8_TO_TCHAR(Screen.Menu.Places[size_t(K.Place) % Screen.Menu.Places.size()].c_str()); if (!To.Equals(MapName, ESearchCase::IgnoreCase)) UGameplayStatics::OpenLevel(this, FName(*(FString(TEXT("/Game/Maps/")) + To))); } // only when the player drives off, not at every card
}

void ARideCar::Dress()
{
	const FString From = FolderOf(Screen.Kept, CarId);
	const auto Wear = [this, &From](UStaticMeshComponent* C, const TCHAR* Part) { const FString Name = FString::Printf(TEXT("SM_%s_%s"), *From, Part); if (UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Cars/%s/%s.%s"), *From, *Name, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet)) C->SetStaticMesh(M); };
	Wear(Body, TEXT("body")); Wear(Glass, TEXT("glass")); Wear(SteeringWheel, TEXT("steering_wheel")); const TCHAR* const Corner[] = {TEXT("FL"), TEXT("FR"), TEXT("RL"), TEXT("RR")}; { TArray<UStaticMeshComponent*> All; for (const TObjectPtr<UStaticMeshComponent>& W : WheelMeshes) All.Add(W); Spin.Hang(this, All); } if (!Rims.bOn) for (int32 I = 0; I < 4; I++) { if (!Spin.Wear(From, I)) Wear(WheelMeshes[I], *(FString(TEXT("wheel_")) + Corner[I])); Wear(Calipers[I], *(FString(TEXT("caliper_")) + Corner[I])); }
	static const TCHAR* const OnDoor[] = {TEXT("doorL"), TEXT("doorL_glass"), TEXT("gripL"), TEXT("leverL"), TEXT("strapL"), TEXT("doorR"), TEXT("doorR_glass"), TEXT("gripR"), TEXT("leverR"), TEXT("strapR")}; for (int32 K = 0; K < 10; K++) { DoorMeshes[K]->SetStaticMesh(nullptr); DoorMeshes[K]->EmptyOverrideMaterials(); Wear(DoorMeshes[K], OnDoor[K]); } Foot.SetCar(CarId); Own = Ride::OwnCorners(int(Screen.Kept.Car));
	{ // Where each part that has a measure of its own hangs on the car, for the dirt of the road (OnCar in unreal_cars.py). A door's begins at its hinge; wheels are as dirty all round.
		const auto Says = [](UStaticMeshComponent* C, const Ride::Vec& At, double Level) { if (C) C->SetCustomPrimitiveDataVector4(24, FVector4(-At.Z * 100, At.X * 100, At.Y * 100, Level)); };
		if (const Ride::CarDoors* D = Foot.Doors.Of) for (int32 S = 0; S < 2; S++) { const Ride::DoorLeaf& L = D->Leaf[size_t(S)]; const Ride::Vec On[] = {L.Hinge, L.Hinge, L.Out.At, L.In.At, L.Pin}; for (int32 K = 0; K < 5; K++) Says(DoorMeshes[S * 5 + K], On[K], 0); }
		for (int32 I = 0; I < 4; I++) { Says(WheelMeshes[I], {}, .35); Says(Calipers[I], {}, .35); } for (const TArray<TObjectPtr<UStaticMeshComponent>>* const All : {&Spin.Spokes, &Spin.Fast}) for (const TObjectPtr<UStaticMeshComponent>& W : *All) Says(W, {}, .35); Says(SteeringWheel, {}, .9);
	}
	{ static constexpr Ride::Extra Bolted[] = {Ride::Extra::Wing, Ride::Extra::Wide, Ride::Extra::Splitter, Ride::Extra::Skirts, Ride::Extra::Roof}; for (int32 K = 0; K < 5; K++) { UStaticMesh* On = nullptr; if (Ride::Has(Screen.Kept, Screen.Kept.Car, Bolted[K])) { const FString Name = FString::Printf(TEXT("SM_%s_%s"), *CarId, UTF8_TO_TCHAR(Ride::InfoOf(Bolted[K]).Mesh)); On = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Cars/%s/%s.%s"), *CarId, *Name, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet); } PartMeshes[K]->EmptyOverrideMaterials(); PartMeshes[K]->SetStaticMesh(On); }
		const FString Name = FString::Printf(TEXT("SM_%s_mod_plate"), *CarId); Plate->EmptyOverrideMaterials(); Plate->SetStaticMesh(Ride::Plated(Screen.Kept.Car, Screen.Kept.Looks[size_t(Screen.Kept.Car)].Kit) ? LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Cars/%s/%s.%s"), *CarId, *Name, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet) : nullptr); }
	const UStaticMesh* M = Body->GetStaticMesh(); if (!M) { UE_LOG(LogTemp, Warning, TEXT("No meshes for %s: run tools/unreal/unreal_cars.py"), *CarId); return; }
	const auto Place = [M](const TCHAR* Name, FVector& Into) { if (const UStaticMeshSocket* S = M->FindSocket(Name)) Into = S->RelativeLocation; }; Place(TEXT("Steering"), SteeringAt); Place(TEXT("SteeringAxis"), SteeringAxis); SteeringAxis.Normalize();
	for (int32 I = 0; I < 2; I++) { FVector At(190, I ? 65 : -65, 65); Place(I ? TEXT("LampR") : TEXT("LampL"), At); const double Nose = Body->GetStaticMesh() ? Body->GetStaticMesh()->GetBoundingBox().Max.X : 0.; Lamps[I]->SetRelativeLocationAndRotation(FVector(FMath::Max(At.X + 12, Nose + 2), At.Y, At.Z), FRotator(0, I ? .6 : -.6, 0)); RideBeam(Lamps[I], 24000); } // before the nose, or it would lie in its own light, which a real beam passes over; a little apart
	if (bGhost) { TheirDashOf.clear(); Inside.Cabin.Fit(From, CarId, Foot.Doors, false); TheirLamps.Take(TCHAR_TO_UTF8(*CarId), Screen.Kept.Cabins[size_t(Screen.Kept.Car)]); TheirGlow.Fit(Inside.Cabin.Places()); } else Inside.Fit(From, CarId, Foot.Doors);
}

// Let go after an arrest: at the wheel again, back at the start.
void ARideCar::Home() { Foot.Back(); Ride::Place At = Road->OnRoad(FMath::Clamp(StartPoint, 0, int32(Road->Points().size()) - 1), 1); if (URideParty* R = Room_(); R && R->Room()) At = R->Room()->Slot(At); Physics->PutAt(At); bFreshView = true; if (Others) Others->Clear(Physics->Pos); }

// The doors where they are: hung at their line of hinges, the handles turned as far as somebody pulls them. The car's own measure is x right, y up, z back; Unreal's is the mirror image of it, so everything turns the other way round.
void ARideCar::Hang(const FVector& Stand)
{
	const Ride::CarDoors* D = Foot.Doors.Of; if (!D) return; const auto On = [](const Ride::Vec& V) { return FVector(-V.Z, V.X, V.Y); }; const auto Turn = [&On](const Ride::Vec& Axis, double Angle) { return FQuat(On(Axis).GetSafeNormal(), -Angle); };
	for (int32 S = 0; S < 2; S++)
	{
		const Ride::DoorLeaf& L = D->Leaf[size_t(S)]; const double At = Foot.Doors.At(S); DoorMeshes[S * 5]->SetRelativeLocationAndRotation(Stand + On(L.Hinge + L.Slide * At) * 100, Turn(L.Axis, FMath::DegreesToRadians(L.Open * At)));
		for (int32 K = 0; K < 2; K++) if (const Ride::Grip& G = K ? L.In : L.Out; G.bHas) DoorMeshes[S * 5 + 2 + K]->SetRelativeLocationAndRotation(On(G.At - L.Hinge) * 100, Turn(G.Axis, FMath::DegreesToRadians(G.Turn * Foot.Doors.Pulled(S, K == 1))));
		if (L.bStrap) DoorMeshes[S * 5 + 4]->SetRelativeLocationAndRotation(Stand + On(L.Pin) * 100, Turn(L.StrapAxis, Ride::StrapAngle(L, At)));
	}
}

// Keys and an Xbox controller, read directly so that nothing has to be set up in the editor for the first drive. Steering by keys builds up and lets go over a moment.
Ride::Input ARideCar::Read(float Seconds)
{
	using J = Ride::Job; Ride::Input In; const APlayerController* P = Cast<APlayerController>(GetController()); if (!P) return In; const auto Down = [this](J K) { return Watch.Down(K); }; const Ride::Binds& Hands = Screen.Kept.Hands;
	const auto Pull = [&](J K) { double V = 0; for (const std::string& N : Hands.Pad[size_t(K)]) if (N.ends_with("Axis")) V = FMath::Max(V, double(P->GetInputAnalogKeyState(FKey(UTF8_TO_TCHAR(N.c_str()))))); if (V > 0) return V; return Down(K) ? 1.0 : 0.0; }; const double Stick = P->GetInputAnalogKeyState(EKeys::Gamepad_LeftX), Free = .08;
	const double Keys = (Down(J::Right) ? 1 : 0) - (Down(J::Left) ? 1 : 0), Asked = FMath::Abs(Stick) > Free ? FMath::Sign(Stick) * FMath::Pow((FMath::Abs(Stick) - Free) / (1 - Free), 1.4) : Keys;
	Steer = FMath::Abs(Stick) > Free ? Asked : FMath::FInterpConstantTo(Steer, Asked, double(Seconds), Asked == 0 ? 5.0 : 3.2); In.Steer = Steer;
	In.Throttle = Pull(J::Throttle); In.Brake = Pull(J::Brake);
	In.bHandbrake = Down(J::Handbrake); if (Watch.Hit(J::Reset)) { Physics->Reset(); bFreshView = true; if (Others) Others->Clear(Physics->Pos); }
	if (Watch.Hit(J::ShiftUp)) Physics->ShiftBy(1);
	if (Watch.Hit(J::ShiftDown)) Physics->ShiftBy(-1);
	// A steering wheel, if that was used last. It stands where the hands put it; the pedals of the desk count, and the keys still do.
	const bool bOther = FMath::Abs(Stick) > Free || Keys != 0; if (Rig.Hands.bHere && Rig.bDrives && !bOther) { const Ride::Input Desk_ = Rig.Hands.Drive; const bool bHand = In.bHandbrake; const double Gas = In.Throttle, Stop = In.Brake; In = Desk_; In.Throttle = FMath::Max(In.Throttle, Gas); In.Brake = FMath::Max(In.Brake, Stop); In.bHandbrake |= bHand; if (bHand) In.Pull.reset(); Steer = In.Steer; }
	return In;
}

static FString WheelKept() { return FPaths::ProjectSavedDir() / TEXT("Wheel.txt"); }
// The steering wheel on the desk, once a picture: what its buttons say, and what the menu's page about it shows.
void ARideCar::Desk(bool bBusy)
{
	const APlayerController* P = Cast<APlayerController>(GetController()); if (!P) return;
	const auto Down = [P](const FKey& K) { return P->IsInputKeyDown(K); }; Rig.Tick(bBusy, FMath::Abs(P->GetInputAnalogKeyState(EKeys::Gamepad_LeftX)) > .15 || (!bBusy && (Down(EKeys::A) || Down(EKeys::D) || Down(EKeys::Left) || Down(EKeys::Right))));
	if (Rig.bChanged) { Rig.bChanged = false; FFileHelper::SaveStringToFile(FString(UTF8_TO_TCHAR(Rig.Text().c_str())), *WheelKept()); }
	Ride::Menu& M = Screen.Menu; M.Wheel = &Rig.Taste; M.bWheel = Rig.News.bWheel; M.WheelSays = Rig.Status(); M.WheelAsks = Rig.Prompt(); if (Rig.Learning() && (!M.bOpen || M.At != Ride::Menu::Desk)) { if (M.bOpen || Rig.Controls.Ready()) Rig.EndLearning(); else { M.bOpen = true; while (M.At != Ride::Menu::Desk) M.Take(Ride::Press::NextPage, Screen.Kept); } } // a new wheel opens its page by itself, once
	if (bBusy) return;
	for (const Ride::Knob K : Rig.Hands.Pressed) switch (K) { case Ride::Knob::Up: Physics->ShiftBy(1); break; case Ride::Knob::Down: Physics->ShiftBy(-1); break; case Ride::Knob::Camera: View = (View + 1) % Views; bFreshView = true; break; case Ride::Knob::Lights: Beams(); break; case Ride::Knob::Menu: M.bOpen = true; break; case Ride::Knob::Reset: if (Racing.Held()) break; Physics->Reset(); Rig.Calm(); bFreshView = true; if (Others) Others->Clear(Physics->Pos); break; default: break; }
}

// For checks without anyone at the keys: -RideDo="8 view 1;12 HighResShot 2560x1440;15 lap;85 quit", each with the second it is due. Besides these words, anything the console knows. While it runs, the same words, one to a line, are taken from Saved/Do.txt.
void ARideCar::Obey(float Seconds)
{
	if (Alive == 0) { FString All; if (FParse::Value(FCommandLine::Get(), TEXT("RideDo="), All, false)) { bOrders = true; TArray<FString> Each; All.ParseIntoArray(Each, TEXT(";")); for (const FString& E : Each) { FString When, What; if (E.TrimStartAndEnd().Split(TEXT(" "), &When, &What)) Orders.Add({FCString::Atod(*When), What}); } } }
	const bool bLook = bOrders && int(Alive * 4) != int((Alive + Seconds) * 4); Alive += FMath::Max(1e-6, double(Seconds)); if (const FString From = FPaths::ProjectSavedDir() / TEXT("Do.txt"); bLook && FPaths::FileExists(From)) { TArray<FString> Each; FFileHelper::LoadFileToStringArray(Each, *From); IFileManager::Get().Delete(*From); int32 At = 0; for (const FString& E : Each) if (!E.TrimStartAndEnd().IsEmpty()) Orders.Insert({0, E.TrimStartAndEnd()}, At++); }
	while (Orders.Num() && Orders[0].Key <= Alive)
	{
		const FString Do = Orders[0].Value; Orders.RemoveAt(0); FString Word, More; if (!Do.Split(TEXT(" "), &Word, &More)) Word = Do;
		if (Word == TEXT("speedtest")) { Screen.Menu.bOpen = Screen.bPhoto = Screen.Fresh.bOpen = false; if (Foot.OnFoot()) Foot.Back(); Test.bAsked = true; Test.bQuit = More == TEXT("quit"); } else if (Word == TEXT("traffic")) { if (Others) Others->SetAmount(bRaces() ? 0 : FCString::Atod(*More)); /* nobody drives home along the drag strip */ } else if (Word == TEXT("grip")) { TArray<FString> N; More.ParseIntoArrayWS(N); for (int32 K = 0; K < N.Num() && K < 32; K++) Ride::Trial[size_t(K)] = FCString::Atod(*N[K]); } else if (Word == TEXT("film")) { GIsDumpingMovie = FCString::Atoi(*More); FApp::SetFixedDeltaTime(1 / 60.); FApp::SetUseFixedTimeStep(GIsDumpingMovie > 0); /* so many pictures one after the other, a sixtieth apart however long each takes: to find what flickers. film 0 goes back to the clock */ } else if (Word == TEXT("lap")) { bLapAsked = true; if (More.IsNumeric()) StartPoint = FCString::Atoi(*More); } else if (Word == TEXT("mood")) { Screen.Kept.Mood() = FCString::Atoi(*More); Answer(Ride::Menu::Asks::Mood); } else if (Word == TEXT("at")) { Physics->PutAt(Road->OnRoad(FMath::Clamp(FCString::Atoi(*More), 0, int32(Road->Points().size()) - 1), 1)); bFreshView = true; } else if (Word == TEXT("park")) { TArray<FString> N; More.ParseIntoArrayWS(N); if (N.Num() == 3) { Physics->PutAt({FCString::Atod(*N[0]), FCString::Atod(*N[1]), FCString::Atod(*N[2])}); bFreshView = true; } } else if (Word == TEXT("eye")) { TArray<FString> N; More.ParseIntoArrayWS(N); Spot.Reset(); if (N.Num() == 6) for (const FString& V : N) Spot.Add(FCString::Atod(*V)); } else if (Word == TEXT("mouse")) { FString X, Y; if (APlayerController* P = Cast<APlayerController>(GetController()); P && More.Split(TEXT(" "), &X, &Y)) { P->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::MouseX, IE_Axis, FCString::Atof(*X), 1)); P->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::MouseY, IE_Axis, FCString::Atof(*Y), 1)); } } else if (Word == TEXT("view")) { View = FMath::Clamp(FCString::Atoi(*More), 0, Views - 1); bFreshView = true; } else if (Word == TEXT("lights")) Beams(); else if (Word == TEXT("menu")) Screen.Menu.bOpen = More.IsNumeric() ? FCString::Atoi(*More) != 0 : !Screen.Menu.bOpen; else if (Word == TEXT("mood")) Answer(Ride::Menu::Asks::Mood); else if (Word == TEXT("photo")) Screen.bPhoto = !Screen.bPhoto;
		else if (Word == TEXT("dump")) { int32 Nr = 0; for (TObjectIterator<UTextureRenderTarget2D> T; T; ++T) if (IsValid(*T) && T->GetResource()) { UE_LOG(LogTemp, Display, TEXT("painted %d: %s %dx%d"), Nr, *T->GetPathName(), T->SizeX, T->SizeY); UKismetRenderingLibrary::ExportRenderTarget(this, *T, FPaths::ProjectSavedDir() / TEXT("Painted"), FString::Printf(TEXT("%d.png"), Nr++)); } } // the pictures the game paints itself, to look at
		else if (Word == TEXT("police")) { if (Police && Police->Rules) { if (More.IsNumeric()) Police->SetLevel(FCString::Atoi(*More)); Police->Rules->Begin(); } }
		else if (Word == TEXT("sky")) { TArray<FString> N; More.ParseIntoArrayWS(N); if (N.Num()) Screen.Kept.Hour = FCString::Atod(*N[0]); if (N.Num() > 1) Screen.Kept.Weather = FCString::Atoi(*N[1]); Screen.Kept.Mood() = int(Screen.Menu.Moods.size()) - 1; Answer(Ride::Menu::Asks::Mood); Answer(Ride::Menu::Asks::Setting); }
		else if (Word == TEXT("key") || Word == TEXT("up")) { FString Name, Long; if (!More.Split(TEXT(" "), &Name, &Long)) Name = More; if (APlayerController* P = Cast<APlayerController>(GetController())) { P->InputKey(FInputKeyEventArgs::CreateSimulated(FKey(*Name), Word == TEXT("up") ? IE_Released : IE_Pressed, Word == TEXT("up") ? 0.f : 1.f)); if (Word == TEXT("key")) { const double Off = Alive + FMath::Max(.08, FCString::Atod(*Long)); int32 I = 0; while (I < Orders.Num() && Orders[I].Key <= Off) I++; Orders.Insert({Off, TEXT("up ") + Name}, I); } } } // key F 0.5: holds a key that long, as if somebody pressed it
		else if (APlayerController* P = Cast<APlayerController>(GetController())) P->ConsoleCommand(Do);
	}
}

// Key F9: a minute along the road from where the car started, always the same, so that two runs can be compared. The result goes on screen, to the log and to Saved/Laps.txt.
void ARideCar::Lap(float Seconds, Ride::Input& In)
{
	if (Tested(Seconds, In)) return;
	const APlayerController* P = Cast<APlayerController>(GetController()); if (P && (bLapAsked || P->WasInputKeyJustPressed(EKeys::F9))) { bLapAsked = false; const int32 At = FMath::Clamp(StartPoint, 0, int32(Road->Points().size()) - 1); Physics->PutAt(Road->OnRoad(At, 1)); Driver = MakeUnique<Ride::AutoDrive>(At, 1, 1); Frames.clear(); bFreshView = true; return; }
	if (!Driver) return;
	const Ride::RoadLine* Line = nullptr; for (const Ride::RoadLine& L : Road->Lines()) if (Driver->At >= L.From && Driver->At < L.From + L.Count) Line = &L;
	Frames.push_back(Seconds); float Time = 0; for (float F : Frames) Time += F; if (Line && Time < 63) { In = Driver->Next(*Physics, *Road, *Line); return; }
	Frames.erase(Frames.begin(), Frames.begin() + FMath::Min(int32(Frames.size()), 180)); const Ride::Smoothness S = Ride::Judge(Frames); const FString Says = FString::Printf(TEXT("%s, %s from point %d: %.0f frames a second, %.0f in the slowest hundredth, %.1f%% later than a sixtieth"), *CarId, *MapName, StartPoint, S.Average, S.Low, S.Late * 100); // the first frames still load things
	UE_LOG(LogTemp, Display, TEXT("%s"), *Says); if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 30, FColor::White, Says); FFileHelper::SaveStringToFile(FDateTime::Now().ToString() + TEXT("  ") + Says + LINE_TERMINATOR, *(FPaths::ProjectSavedDir() / TEXT("Laps.txt")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM, &IFileManager::Get(), FILEWRITE_Append); Driver.Reset();
}

// Key F7, or the order "speedtest" ("speedtest quit" closes the game afterwards): Game/RideTest.h. True while it has the wheel.
bool ARideCar::Tested(float Seconds, Ride::Input& In)
{
	const APlayerController* P = Cast<APlayerController>(GetController()); const bool bKey = P && P->WasInputKeyJustPressed(EKeys::F7);
	if (Test.On()) { if (bKey) { Test.Stop(); return false; } } else if (bKey || Test.bAsked)
	{
		if (Veil > 0) return false; if (URideParty* R = Room_(); R && R->Room()) { Test.bAsked = false; Racing.Tip = "The speed test drives alone: leave the room first"; return false; }
		Test.Put = [this](int32 Point, double Fast) { Physics->PutAt(Road->OnRoad(Point, 1)); Physics->Start(); Driver = MakeUnique<Ride::AutoDrive>(Point, 1, 1); Driver->Fastest = Fast; Steer = 0; bFreshView = true; if (Others) Others->Clear(Physics->Pos); };
		Test.Show = [this](double Hour, int32 Weather, bool bSeat) { Ride::Choices& K = Screen.Kept; K.Hour = Hour; K.Weather = Weather; K.Mood() = int(Screen.Menu.Moods.size()) - 1; View = bSeat ? Seat : Behind; Answer(Ride::Menu::Asks::Mood); Answer(Ride::Menu::Asks::Setting); };
		Test.Cars = [this](bool bOn) { if (Others) Others->SetAmount(bOn ? Crowd() : 0); };
		Test.Over = [this, Hour = Screen.Kept.Hour, Weather = Screen.Kept.Weather, Mood = Screen.Kept.Mood(), Was = View, Home_ = Physics->Pos, Yaw = FMath::Atan2(-Physics->Fwd.X, -Physics->Fwd.Z)](bool bGone) { Ride::Choices& K = Screen.Kept; K.Hour = Hour; K.Weather = Weather; K.Mood() = Mood; View = Was; Driver.Reset(); if (bGone) return; Answer(Ride::Menu::Asks::Mood); Answer(Ride::Menu::Asks::Setting); if (Others) Others->SetAmount(Crowd()); Physics->PutAt({Home_.X, Home_.Z, Yaw}); bFreshView = true; };
		Driver.Reset(); Frames.clear(); Test.Begin(*Road, FString::Printf(TEXT("%s, %s, graphics: %s"), *CarId, *MapName, Screen.Kept.Graphics == 0 ? TEXT("best looks") : Screen.Kept.Graphics == 1 ? TEXT("balanced") : TEXT("fast")));
	}
	if (!Test.On()) return false; Test.Step(Seconds, Driver ? Driver->At : -1, Physics->Speed() * 3.6); if (!Test.On()) return false;
	In = Ride::Input(); In.bHandbrake = true; if (Driver && Test.Drives()) for (const Ride::RoadLine& L : Road->Lines()) if (Driver->At >= L.From && Driver->At < L.From + L.Count) In = Driver->Next(*Physics, *Road, L); return true;
}

// While the card gets a map's materials ready, seconds after a start and longer after a change to them, it shows grey checkers in their place. Until then the picture stays dark, the menu apart; half a minute at most.
void ARideCar::Unveil(float Seconds)
{
	if (Veil <= 0) return; const APlayerController* P = Cast<APlayerController>(GetController()); if (!P || !P->PlayerCameraManager) return; const float Dt = FMath::Min(Seconds, .1f); Waited += Dt; bool bBusy = PipelineStateCache::NumActivePrecacheRequests() > 0;
#if WITH_EDITOR
	bBusy |= GShaderCompilingManager && GShaderCompilingManager->IsCompiling();
#endif
	Calm = bBusy ? 0 : Calm + Dt; if ((Waited > 1.5f && Calm > .6f) || Waited > 30) Veil -= Dt * 1.3f; if (Veil > 0) P->PlayerCameraManager->SetManualCameraFade(FMath::Min(Veil, 1.f), FLinearColor::Black, false); else { P->PlayerCameraManager->StopCameraFade(); UE_LOG(LogTemp, Display, TEXT("The picture opened after %.1f s"), Waited); }
}

void ARideCar::Tick(float Seconds)
{
	Super::Tick(Seconds); if (!Physics || bGhost) return; Unveil(Seconds); Obey(Seconds); Together(Seconds); URideParty* const Room = Room_(); Ride::Party* All = Room ? Room->Room() : nullptr;
	APlayerController* P = Cast<APlayerController>(GetController()); std::vector<Ride::Press> Wheel; if (Screen.Menu.bOpen && !Rig.Learning()) { using Ride::Press; for (const Ride::Knob K : Rig.Hands.Pressed) { if (K == Ride::Knob::Accept) Wheel.push_back(Press::Accept); else if (K == Ride::Knob::Cancel || K == Ride::Knob::Menu) Wheel.push_back(Press::Back); else if (K == Ride::Knob::Up) Wheel.push_back(Press::NextPage); else if (K == Ride::Knob::Down) Wheel.push_back(Press::LastPage); } const auto Now = Rig.Hands.Cross; if (Now != Crossed) { if (Now[0]) Wheel.push_back(Now[0] > 0 ? Press::Right : Press::Left); else if (Now[1]) Wheel.push_back(Now[1] > 0 ? Press::Down : Press::Up); } Crossed = Now; }
	if (P) { Answer(Screen.Keys(*P, Wheel)); Fetched(Seconds); Pointer(P); All = Room ? Room->Room() : nullptr; /* the menu may just have left one room for another */ Customers(Seconds); }
	if (Posts) Posts->Show(Seconds, Camera->GetComponentLocation(), Camera->GetForwardVector(), RideMood::Posts()); if (!bComing && Rims.Arrived(this, WheelMeshes, Calipers, FLinearColor::White, Spin)) Wear();
	const bool bBusy = Screen.Busy() || Screen.Maps(); Showing += ((bBusy && !Screen.bPhoto && Screen.Menu.Where() == Ride::Focus::Wheel ? .42 : 0) - Showing) * (1 - FMath::Exp(-double(Seconds) * 5)); if (bBusy) Watch.Clear(); /* the key that closed the menu or the map does nothing else until it has been let go */ else Watch.Step(Screen.Kept.Hands, double(Seconds), [this, P, bBusy](const std::string& N) { if (!P || bBusy) return false; const bool bPad = N.starts_with("Gamepad"); if (bPad && (Foot.OnFoot() || (Inside.WantsPad() && (N.starts_with("Gamepad_DPad") || N == "Gamepad_FaceButton_Bottom" || N == "Gamepad_FaceButton_Right")))) return false; const FKey K(UTF8_TO_TCHAR(N.c_str())); return K.IsAnalog() ? P->GetInputAnalogKeyState(K) > .5f : P->IsInputKeyDown(K); }); // on foot a controller belongs to the feet
	if ((SinceDoing += Seconds) > 1)
	{
		SinceDoing = 0; static const TCHAR* const Pages[] = {TEXT("Drive"), TEXT("Cars"), TEXT("Garage"), TEXT("House"), TEXT("Shop"), TEXT("Dyno"), TEXT("Suspension"), TEXT("Times"), TEXT("Music"), TEXT("You"), TEXT("Crew"), TEXT("Settings"), TEXT("Keys"), TEXT("Desk")}; const Ride::CarSpec& Its = Physics->S; const double Off = (Ride::FromUnreal(Camera->GetComponentLocation()) - (Foot.OnFoot() ? Foot.Feet() : Physics->Pos)).Length();
		FRideSpeed::Get().Doing = FString::Printf(TEXT("%s, %s, %d friends; %s: %.0f Nm, %.0f kg, grip %.2f, road %.2f, wheel %.2f, build [%s]; camera %.0f m away; %s"), Screen.bPhoto ? TEXT("photo") : Screen.Menu.bOpen ? Pages[FMath::Clamp(Screen.Menu.At, 0, int32(UE_ARRAY_COUNT(Pages)) - 1)] : Foot.OnFoot() ? TEXT("on foot") : TEXT("driving"), !All ? TEXT("alone") : All->Host() ? TEXT("host") : TEXT("guest"), All ? int32(All->All().size()) : 0, *CarId, Its.Torque, Its.Mass, Its.Grip, Physics->Slickness(), Physics->Set.Realism, UTF8_TO_TCHAR(Screen.Kept.Bays[size_t(Screen.Kept.Car)].Text().c_str()), Off, *Sound->Says());
	}
	{ FRideRoof Over; FRideSpeed::Get().Step(Seconds, !bBusy && Veil <= 0 && !Roof_(Over), GetActorLocation(), Physics->Vel.Length() * 3.6, MapName); } // what the last picture took
	FRideSpeed::Get().Choose(Screen.Kept.Graphics); Pads.Tick(); Screen.Menu.PadSays = Pads.Says(); Screen.PadKind = Pads.Kind(); Desk(bBusy); Jobs(bBusy);
	if (bBusy && !All) { if (Police) Police->Quiet(Sound); if (Room) Crew.Show(*Room, 1, Seconds, Camera->GetComponentLocation(), Camera->GetRightVector(), Sound, FTransform::Identity); /* there is no room, so whoever is still drawn goes: their cars went with it */ Rig.Send(*Physics, false); Idle += double(Seconds); Draw(1, Seconds); Track.Riders(1, Seconds, Camera->GetComponentLocation(), Camera->GetRightVector(), Sound); /* before anything asks for their cars: another car from the menu ends a race, and theirs go with it */ Around(Seconds, true, 1); Skies(Seconds, true); Foot.Homes.Show(GetWorld()->GetTimeSeconds(), Seconds, Camera->GetComponentLocation()); if (Others) Others->Show(1, Seconds, Camera->GetComponentLocation()); { const double Revs = Rolls.Revs(); Ride::EngineState Now{Physics->S.Idle}; if (Revs > 0) { Now.Rpm = Revs; Now.Throttle = Rolls.Pulling() ? 1 : 0; } Sound->Tell(FMath::Min(double(Seconds), .1), Now, {}); } /* idling, or on the rollers of the dyno */ Show(Seconds); return; } // the car waits while the menu or the photo view is open; with friends in the room the road goes on, and it brakes to a stop
	if (bBusy) Idle += double(Seconds); else if (Idle > 0) { Idle = 0; bFreshView = true; }
	// Out of the car the keys belong to the feet, and the car stands with its handbrake on.
	Races(All, bBusy); GetsOut(Seconds); if (P) Foot.Read(*P, Seconds, bBusy); const bool bFoot = Foot.OnFoot(); Screen.bOnFoot = bFoot; if (Test.On() && (bBusy || bFoot)) Test.Stop(); /* somebody opened the menu or got out */ Ride::Input In; if (Racing.Held()) { Steer = 0; In = Racing.Rules->Hands(); } else if (Track.Held()) { Steer = 0; In.bHandbrake = true; } else if (bFoot) { In.bHandbrake = true; Steer = 0; } else if (bBusy) { Steer = 0; (Physics->Speed() > 2 ? In.Brake : In.Throttle) = Physics->Speed() > 2 ? .45 : 0; In.bHandbrake = Physics->Speed() < 2; } else { In = Read(Seconds); In.Steer = Foot.Store.Late(In.Steer, double(Seconds)); Lap(Seconds, In); } if (Police && Police->Rules && Police->Rules->Held()) { In = Ride::Input(); In.bHandbrake = true; } // under arrest nothing the player does moves the car
	if (Foot.Casino.Valeting() && Foot.Casino.ValetDrives()) Physics->Start(); // the valet has the key
	if (Others) { std::vector<Ride::Vec> Feet = Foot.Others_; if (Foot.Walks()) Feet.push_back(Foot.Feet()); Others->SetOnFoot(Feet); } const double Away = Foot.FromCar(*Physics); Sound->SetCarLoudness(Away > 0 ? float(FMath::Clamp(1.25 / (.55 + Away / 3.2), .02, 1.0)) : 1.f); // an idling engine a few steps away
	 Physics->bManual = Screen.Kept.bManual && !Foot.Casino.Valeting(); Left += Ride::TimeThatCounts(double(Seconds), All && !All->Alone()); double Crash = 0; { const FRideSpeed::FPart Takes(FRideSpeed::EPart::Steps); while (Left >= Ride::StepTime) { Crash = FMath::Max(Crash, Physics->Hit); Physics->Hit = 0; Foot.Casino.Valets(In, *Physics); /* the casino's valet may have the car */ Trail(Ride::StepTime, In); Physics->Step(In); Track.Step(Ride::StepTime, *Physics); if (Racing.Rules) Racing.Rules->Keep(Ride::StepTime); /* the three lanes */ if (All) { All->Before(Ride::StepTime); Foot.SetFriends(All->Cars()); } if (Police && Others) { std::vector<const Ride::CarPhysics*> Them; Police->Company(Them); Others->SetCompany(Them); } if (Others) Others->Step(*Physics, !Driver); Neighborhood((Room && All ? Room->Now() : GetWorld()->GetTimeSeconds()) - Left); Foot.Step(*Physics, Others); if (Foot.Store.bTheft) { Foot.Store.bTheft = false; if (All) All->Say(Ride::Said::Theft); else if (Police && Police->Rules) Police->Rules->Begin(); } if (Police) { Foot.bPolice = Police->Rules && Police->Rules->Near(90); if (!Driver && Police->Step()) Home(); } if (All) All->After(); { const Ride::Patrol* const Cops = Police ? Police->Rules.get() : nullptr; Earns.Step(Ride::StepTime, *Physics, Others ? Others->People() : nullptr, !bFoot && !bBusy && !Driver && !(Cops && Cops->Held()), Cops && Cops->Active()); } Rig.Felt(*Physics); Left -= Ride::StepTime; } } Rig.Send(*Physics, !Driver && !bFoot && FApp::HasFocus()); // nothing pushes the wheel in menus, on a lap that drives itself, or behind another window
	if (const double Sum = Earns.Take(); Sum > 0) Foot.Store.Earn(Sum);
	Share(Seconds, In, Left / Ride::StepTime); Draw(Left / Ride::StepTime, Seconds); { Ride::Vec At; ARideCar* const Theirs = Room ? Crew.Led(*Room, At) : nullptr; if (FRidePerson* V = Foot.Casino.ValetFor(false, Physics->Pos)) AtWheel(*V, ValetHolds, Seconds, false); else if (Theirs) if (FRidePerson* Who = Foot.Casino.ValetFor(true, At)) Theirs->AtWheel(*Who, ValetHolds, Seconds, false); } Track.Riders(Left / Ride::StepTime, Seconds, Camera->GetComponentLocation(), Camera->GetRightVector(), Sound); if (Others) { const FRideSpeed::FPart Takes(FRideSpeed::EPart::Traffic); Others->Show(Left / Ride::StepTime, Seconds, Camera->GetComponentLocation()); } if (Police) Police->Show(Left / Ride::StepTime, Seconds, Camera->GetComponentLocation(), Camera->GetRightVector(), Sound); Foot.ShowCasino(All, Seconds, Camera->GetComponentLocation(), Camera->GetRightVector()); Foot.Homes.Show(All ? Room->Now() : GetWorld()->GetTimeSeconds(), Seconds, Camera->GetComponentLocation()); Around(Seconds, bBusy, Left / Ride::StepTime); // on a timed lap nobody is in the way
	const bool bPicksTail = Screen.Menu.bOpen && Screen.Menu.At == Ride::Menu::Garage && !Screen.Menu.bHub && (Screen.Menu.On() == Ride::Bench::TailTint || Screen.Menu.On() == Ride::Bench::TailGlass); /* red light through clear glass looks like red glass: the lamps are off while one chooses */
	BrakeNow = In.Brake; for (UStaticMeshComponent* L : {Body.Get(), DoorMeshes[0].Get(), DoorMeshes[5].Get()}) { L->SetCustomPrimitiveDataFloat(0, In.Brake > .03 ? RideMood::Brakes() : 0.f /* the pedal, not the handbrake, which is on whenever nobody drives: the lamps burned on a parked car, and clear ones looked red in the garage */); L->SetCustomPrimitiveDataFloat(1, bLights && !bPicksTail ? 1.f : 0.f); } for (USpotLightComponent* L : Lamps) Shine(L, bLights, Camera->GetComponentLocation()); // M_CarLamp reads both
	const Ride::CarPhysics& C = *Physics; Sound->Tell(FMath::Min(double(Seconds), .1), {C.EngineRpm, C.Throttle, C.Pedal, C.Blip, C.ShiftLeft, C.Vel.Length(), View == Seat && !Foot.OnFoot(), FMath::Clamp(FMath::Max(Inside.Window(), FMath::Max(Foot.Doors.At(0), Foot.Doors.At(1)) * 1.6), 0.0, 1.0), 1}, {C.SlideSound, C.Vel.Length(), double(RideMood::Rain()) * (1 - Covered), C.GroundedWheels == 0}); if (Crash > 0 && Counter->bDrives) Counter->Is.Bang(Crash); if (Crash > 0) Sound->Steps()->Bang(Crash, 0, View == Seat && !Foot.OnFoot()); if (Effects.Struck() > 0) Sound->Steps()->Cone(Effects.Struck());
	Skies(Seconds, bBusy); if (C.bKey) Fuel -= double(Seconds) / 1320 * (.05 + .95 * FMath::Clamp(C.Throttle, 0.0, 1.0) * FMath::Min(1.0, C.EngineRpm / C.S.Redline)); if (Fuel <= 0) Fuel = 1; // as in the browser game: a tank is 22 minutes of full power, and nobody is left stranded
	{ FRideRoof Roof; Roof_(Roof); const FVector Fw = Camera->GetForwardVector(); Storm.Show(Seconds, Camera->GetComponentLocation(), FMath::Atan2(-Ride::FromUnreal(Fw * 100).X, -Ride::FromUnreal(Fw * 100).Z), C.Vel.Length(), Foot.OnFoot() ? !Foot.Walks() : View == Seat, All && !All->Host(), FMath::Max(Roof.Deaf, Covered)); }
	Since += double(Seconds); Show(Seconds);
}

// A tap gets out and switches the engine off, held down it stays running. Whoever gets in again starts it.
void ARideCar::GetsOut(float Seconds)
{
	Foot.bLeave = false; const bool bKey = Watch.Hit(Ride::Job::GetOut) && !Racing.Held(); if (Foot.OnFoot()) { Foot.bLeave = bKey; if (OutHeld < -1.5) { OutHeld = -1; if (!bStays) Physics->Stop(); if (OutTold++ < 4) Racing.Tip = bStays ? "The engine stays on" : "Engine off. Hold the key as you get out to leave it running"; } return; }
	Physics->Start(); if (OutHeld < -1.5 && (OutHeld -= double(Seconds)) < -2.15) OutHeld = -1; if (bKey) OutHeld = 0; if (OutHeld < 0) return; OutHeld += double(Seconds); const bool bDown = Watch.Down(Ride::Job::GetOut); if (bDown && OutHeld < .4) return; bStays = bDown; OutHeld = -2; Foot.bLeave = true; // the next picture finds them outside, or still inside because the car rolls
}

// Races with friends: whether the player could join one now, and what the race itself does, like putting the car on its place.
void ARideCar::Races(Ride::Party* All, bool bBusy)
{
	if (!Racing.Rules) return; Ride::Race& R = *Racing.Rules; const bool bFoot = Foot.OnFoot(), bChased = Police && Police->Rules && (Police->Rules->Active() || Police->Rules->Held()); R.Kind = Screen.Kept.Race; R.bFree = All && !bFoot && !bBusy && !Driver && !bChased; if (bFoot && R.Now() == Ride::Race::Stage::Run) R.Quit("You left the race");
	{ Ride::CarShow& M = Racing.Meets; if (!M.Clock) { M.Clock = [this] { const URideParty* U = Room_(); return U ? U->Now() : 0.0; }; M.Pay = [this](double Sum) { Foot.Store.Earn(Sum); }; M.Tip = [this](const std::string& T) { Racing.Tip = T; }; M.Won = [this](const std::string&, const std::string&, int) { Deed(Ride::Homes::Feat::Show, 1); }; Racing.Rules->Wins = [this] { Deed(Ride::Homes::Feat::Street, 1); }; if (Track.Races) Track.Races->Wins = [this](bool bStrip) { Deed(bStrip ? Ride::Homes::Feat::Strip : Ride::Homes::Feat::Circuit, 1); }; } M.Enter(All); if (Foot.bOther) M.Key(); Foot.bOther = false; Ride::CarShow::Me_ Now; Now.bFoot = bFoot; Now.Feet = bFoot ? Foot.Feet() : Physics->Pos; Now.Look = Foot.Looks(); Now.bBusy = bBusy || bChased || R.Busy() || Foot.Sits() || Screen.Busy(); Now.Car = Physics.Get(); M.Tick(Now); Foot.Other = M.Offer(); Deeds(!bFoot && !bBusy && !Driver); }
	R.Tick(); if (All) All->bRaces = R.Busy(); Racing.Show(); if (const URideParty* U = Room_()) { Track.Who = TCHAR_TO_UTF8(*U->Name()); Screen.Menu.Who = Track.Who; } Track.Free(!bFoot && !Driver && !Racing.Busy() && !Racing.Held(), Foot.Store.Habits.Has.Cash); Track.Show(All, Screen.Kept.Measure == Ride::Units::Kilometres);
}
// The parachute's pull on the player's car. It opens by the key, or by itself when one brakes past the finish line of the strip at more than 90 mph.
void ARideCar::Trail(double Dt, const Ride::Input& In)
{
	Ride::Parachute& P = Drogue.Flies; const double V = Physics->Vel.Length(); if (Road->DragLine() && Ride::HasChute(Physics->S)) { const double Past = Ride::FrontOf(*Physics, *Road->DragLine()) - Ride::QuarterMile; if (Past < 0) bThrown = false; else if (!bThrown && Past > 5 && Past < 900 && FMath::Abs(Ride::AsideOf(*Physics, *Road->DragLine())) < 14 && V > 40 && In.Brake > .15) { bThrown = true; P.Throw(V); } }
	if (P.Out()) { P.Step(Dt, *Physics, Road->Sample(Physics->Pos.X, Physics->Pos.Z, Physics->Pos.Y).Height); Physics->Tug = P.Pull; Physics->TugAt = P.Hook; } else Physics->Tug = {};
}

void ARideCar::Draw(double Between, float Seconds)
{
	const Ride::CarPhysics& C = *Physics; const FVector At = FMath::Lerp(Ride::ToUnreal(C.PrevPos), Ride::ToUnreal(C.Pos), Between); const FQuat Turn = FQuat::Slerp(Ride::TurnToUnreal(C.PrevRot), Ride::TurnToUnreal(C.Rot), Between); SetActorLocationAndRotation(At, Turn);
	// The body's mesh stands on the ground, in the middle between its axles; the driving model counts from the centre of mass.
	const FVector Stand = FVector(-C.S.Wheelbase * (C.S.FrontWeight - .5), 0, -C.S.CgHeight - C.S.Drop) * 100; Body->SetRelativeLocation(Stand); Glass->SetRelativeLocation(Stand); SteeringWheel->SetRelativeLocationAndRotation(Stand + SteeringAt, FQuat(SteeringAxis, FMath::Lerp(C.WasFacing, C.Facing, Between) * 13)); Hang(Stand);
	// On the page of the suspension the car stands on the shaker: raised, seen through, and moved by the same physics on four posts.
	{
		const bool bUnder = Screen.Menu.bOpen && !Screen.Menu.Works() && Screen.Menu.At == Ride::Menu::Suspension; TArray<UStaticMeshComponent*> Skin = {Body, Glass, SteeringWheel}; for (const TObjectPtr<UStaticMeshComponent>& D : DoorMeshes) Skin.Add(D); const bool bWas = Under.On(); Under.Step(this, bUnder, C.S, Skin, Seconds); Screen.Menu.Trace = bUnder ? Under.Trace() : nullptr; if (bUnder) Screen.Menu.Doing = Under.Doing();
		if (bUnder && Under.Car() && !(Under.Car()->S.Springs == C.S.Springs && Under.Car()->S.CgHeight == C.S.CgHeight && Under.Car()->S.Tracks == C.S.Tracks)) Under.Refit(C.S); if (Under.On() || bWas) { const FTransform Now = Under.Body() * FTransform(Turn, At); if (Under.On()) SetActorLocationAndRotation(Now.GetLocation(), Now.GetRotation()); Under.Place(C.S, Stand); }
	}
	// On the page Dyno it stands on the rollers, which turn its wheels during a pull.
	if (!bGhost)
	{
		const bool bRolls = Screen.Menu.bOpen && !Screen.Menu.Works() && Screen.Menu.At == Ride::Menu::Dyno, bWas = Rolls.On(); Rolls.Step(this, bRolls && !Under.On(), C.S, bRolls ? Screen.Menu.Rollers.Rpm() : 0, Seconds); if (Rolls.On()) { const FTransform Now = Rolls.Body() * FTransform(Turn, At); SetActorLocationAndRotation(Now.GetLocation(), Now.GetRotation()); } if (Rolls.On() || bWas) Rolls.Place(C, Stand);
	}
	const Ride::CarPhysics& Moves = Under.On() && Under.Car() ? *Under.Car() : C; 
	const bool bStill = !bGhost && !Rolls.On() && !Screen.bPhoto && (Screen.Menu.bOpen || Screen.Maps()); // a car one looks at in the menu stands, even if it drove a moment ago: its rims are what one came to see
	for (int32 I = 0; I < 4; I++)
	{
		const double Rolling = Rolls.On() ? Rolls.Turned(I) : 0; const Ride::WheelState& W = Moves.Wheels[I]; const double Drop = FMath::Lerp(W.PrevDrop, W.Drop, Between); FQuat Way(FVector::UpVector, W.bFront ? FMath::Lerp(C.WasFacing, C.Facing, Between) + Showing : 0); FVector Hub(-W.Z, W.X, W.Radius - C.S.CgHeight + Drop); const FQuat Rolled(FVector::RightVector, W.Spin - W.Omega * Ride::StepTime * (1 - Between) + Rolling); /* between two steps of the driving model like everything else, or it turns by three steps in one picture and four in the next */ const double Fast = Rolls.On() ? Rolls.Speed(I) : bStill ? 0 : W.Omega; Spin.Show(I, Fast); 
		// Wheels know how far out they stand, and lean about the hub, with the middle of the rim at the tire's own height; the car's weight presses them a little into the road.
		const Ride::Corner& At_ = Rims.bOn ? Rims.At[I / 2] : Own[size_t(I / 2)]; const double Side = I % 2 ? 1 : -1, Lean = FMath::Abs(At_.Camber), Sink = FMath::Max(.002, .006 - Lean * .03); const double Out = Rims.bOn ? At_.Hub : 0; /* the middle of a car's own wheel is its hub */ if (Rims.bOn) Hub.Y = Side * At_.X; const FVector Middle(0, Side * Out, 0); const FQuat Turned = Way * FQuat(FVector::ForwardVector, Side * Lean); const FVector Loc = Hub + Way.RotateVector(Middle) - Turned.RotateVector(Middle) + FVector(0, 0, Out * FMath::Sin(float(Lean)) - Sink);
		WheelMeshes[I]->SetRelativeLocationAndRotation(Loc * 100, Turned * Rolled); Calipers[I]->SetRelativeLocationAndRotation(Loc * 100, Rims.bOn ? Turned : Way);
		const auto Arch = Ride::ArchOf(Screen.Kept.Car, I / 2); FRideWheels::Press(WheelMeshes[I], Turned * Rolled, Loc, -(Turn.UnrotateVector(FVector(W.Normal.X, W.Normal.Z, W.Normal.Y))), W.bGrounded ? float(Sink) : 0.f, At_, FVector(Arch[0] - C.S.CgHeight - C.S.Drop, W.Z, Arch[1]), Fast);
	}
	if (!bGhost) { Drogue.Show(this, C, At, Sound && Drogue.Flies.Heard ? Sound->Steps().Get() : nullptr); Look(At, Turn, Stand, Seconds); }
}

void ARideCar::Show(float Seconds)
{
	const Ride::CarPhysics& C = *Physics; Ride::HudState H; H.Rpm = C.EngineRpm; H.Redline = C.S.Redline; H.Speed = C.Speed(); H.Fuel = Fuel; H.X = C.Pos.X; H.Z = C.Pos.Z; H.Yaw = FMath::Atan2(-C.Fwd.X, -C.Fwd.Z); H.Time = Since; H.Gear = C.Gear; H.bManual = C.bManual; H.bInside = View == Seat; if (Screen.Kept.bPace) { const FRideSpeed& Pace = FRideSpeed::Get(); H.Pace = Pace.Now().Line(); if (Pace.Wrong()) H.Pace += std::string("   drawn by ") + TCHAR_TO_UTF8(*Pace.Card()) + ", not by a graphics card"; } if (Racing.Rules && Racing.Rules->Finish()) { H.bFinish = true; H.Fx = Racing.Rules->Finish()->X; H.Fz = Racing.Rules->Finish()->Z; } if (Racing.Lists()) Since = FMath::Max(Since, 9.0); /* the keys one starts with stand where the race's words do */ if (Police) H.Police = Police->Marks(); Mates_(H); const FRideSpeed::FPart Takes(FRideSpeed::EPart::Screen); Screen.Draw(H, Seconds);
}

// Inside the cabin, while it is trimmed: a place for each part, from which it is seen best, and one may look around from there.
static TAutoConsoleVariable<float> PeepEv(TEXT("Ride.PeepEv"), -1.3f, TEXT("while a cabin is trimmed, by day: so many stops brighter than from the seat; with 0 dark leather looks pale"));
void ARideCar::Peep(const FVector& At, const FQuat& Turn, const FVector& Stand, float Seconds)
{
	const bool bBench = Screen.Menu.Works(); const std::string& Id = Ride::CarCards()[size_t(bBench ? Screen.Menu.WorksOn() : Screen.Kept.Car)].Id; const Ride::CabinPlaces* const P = Ride::PlacesOf(Id); const Ride::Vec E = P ? P->Eye : Ride::Vec{-.37, 1.15, .1}; const double D = E.X; Ride::Vec From, To; double Wide = 78; const bool bRace = Id == "nascar";
	switch (Screen.Menu.Where())
	{
	case Ride::Focus::DashView: From = {D * .55, E.Y + .03, E.Z - .02}; To = {D * .45, E.Y - .36, E.Z - 1}; Wide = 68; break;
	case Ride::Focus::Floor: From = {-D * .7, E.Y + .02, E.Z - .42}; To = {D * .75, E.Y - .95, E.Z - .32}; break;
	case Ride::Focus::RoofView: From = {D * .02, E.Y - .22, E.Z - .4}; To = {0, E.Y + .02, E.Z + .6}; break;
	default: if (bRace) { From = {D + .3, E.Y + .14, E.Z - .62}; To = {D, E.Y - .36, E.Z + .2}; Wide = 70; } else { From = {-D * .95, E.Y + .06, E.Z - .55}; To = {D * .95, E.Y - .45, E.Z + .35}; } break;
	}
	const FPeek Want{FRideCabin::On(From) * 100, FRideCabin::On(To) * 100, Wide}; if (!bPeeks) Peek = Want; bPeeks = true; if (bBench) bWorks = true; const double K = 1 - FMath::Exp(-double(Seconds) * 4); Peek.Eye += (Want.Eye - Peek.Eye) * K; Peek.Aim += (Want.Aim - Peek.Aim) * K; Peek.Wide += (Want.Wide - Peek.Wide) * K;
	FRotator Way = (Peek.Aim - Peek.Eye).Rotation(); Way.Yaw += Screen.Turns.Yaw; Way.Pitch = FMath::Clamp(Way.Pitch + Screen.Turns.Pitch, -85., 85.); Camera->SetFieldOfView(float(Peek.Wide * Screen.Turns.Near)); Camera->SetWorldLocationAndRotation(At + Turn.RotateVector(Stand + Peek.Eye), Turn * Way.Quaternion());
	static TAutoConsoleVariable<float> Bright(TEXT("Ride.CabinLamp"), .4f, TEXT("how much light the workshop hangs under the roof while a cabin is trimmed")); // soft and even: without it, a black cabin in the shade shows nothing of its leather
	if (!Lamp_) { Lamp_ = NewObject<UPointLightComponent>(this, TEXT("CabinLamp")); Lamp_->SetupAttachment(RootComponent); Lamp_->SetUsingAbsoluteLocation(true); Lamp_->SetMobility(EComponentMobility::Movable); Lamp_->SetIntensityUnits(ELightUnits::Candelas); Lamp_->SetAttenuationRadius(210); Lamp_->SetSourceRadius(22); Lamp_->SetSoftSourceRadius(40); Lamp_->SetCastShadows(false); Lamp_->SetUseTemperature(true); Lamp_->SetTemperature(5400); Lamp_->SetSpecularScale(.35f); Lamp_->RegisterComponent(); }
	Lamp_->SetWorldLocation(At + Turn.RotateVector(Stand + FRideCabin::On({0, E.Y + .02, E.Z - .15}) * 100)); Lamp_->SetIntensity(float(RideMood::White()) * Bright.GetValueOnGameThread()); Lamp_->SetVisibility(true);
}

// The camera while the menu or the photo view is open: round the car, gliding to whatever part is being changed. Az: degrees from straight ahead, to the right; all in the car's own measure, cm.
void ARideCar::Stage(const FVector& At, const FQuat& Turn, const FVector& Stand, float Seconds, const FVector* Bench)
{
	if (Screen.Menu.bInside()) { Peep(At, Turn, Stand, Seconds); return; } FShot To;
	{
		const FVector Wheel = Bench ? *Bench : WheelMeshes[0]->GetRelativeLocation() - Stand; switch (Screen.Menu.Where()) { case Ride::Focus::Side: To = {-58, 80, 700, FVector(0, 95, 6)}; break; case Ride::Focus::Wheel: To = {-61, 66, 365, Wheel + FVector(-20, 14, -19)}; break; case Ride::Focus::Plate: To = {-168, 74, 330, FVector(-190, 0, 56)}; break; case Ride::Focus::Rear: To = {-142, 138, 620, FVector(-90, 0, 78)}; break; case Ride::Focus::Nose: To = {-32, 96, 470, FVector(120, 0, 52)}; break; case Ride::Focus::Tail: To = {-150, 108, 470, FVector(-120, 0, 58)}; break; case Ride::Focus::Glass: To = {-64, 128, 400, FVector(-15, -20, 78)}; break; case Ride::Focus::Person: To = {-52, 118, 470, FVector(150, -215, 92)}; break; case Ride::Focus::Head: To = {-52, 166, 165, FVector(150, -215, 160)}; break; case Ride::Focus::Low: To = {-81, 72, 980, FVector(0, 0, 40)}; if (Screen.Menu.At == Ride::Menu::Suspension) { const int32 End = Screen.Menu.Ends; const double Sway = 5 * FMath::Sin(Idle * .22); To = End == 1 ? FShot{-32 + Sway, 78, 620, FVector(95, 0, 62)} : End == 2 ? FShot{-150 + Sway, 78, 620, FVector(-95, 0, 62)} : FShot{-58 + Sway, 96, 1180, FVector(0, 0, 66)}; } break; default: break; }
		const bool bPull = Screen.Menu.At == Ride::Menu::Dyno && Screen.Menu.Rollers.Watching(); if (Screen.Menu.At == Ride::Menu::Dyno) To = bPull ? FShot{-46 + 9 * FMath::Sin(Idle * .5), 105, 690, FVector(10, 0, 78)} : FShot{-52, 150, 860, FVector(0, 0, 70)}; // on the rollers: the whole of it to the right of the list; during a pull closer, in the middle, and slowly round it
		const bool bKits = Screen.Menu.At == Ride::Menu::Garage && !Screen.Menu.bHub && Screen.Menu.On() == Ride::Bench::Body; if (bKits) To.Far = 900; // room for the wing beside the figures
		To.Aside = Screen.Menu.At == Ride::Menu::You ? Screen.Menu.Where() == Ride::Focus::Head ? -28 : -80 : Screen.Menu.At == Ride::Menu::Settings ? -110 : Screen.Menu.At == Ride::Menu::Dyno ? bPull ? 0 : -125 : Screen.Menu.At == Ride::Menu::Suspension ? -18 : Screen.Menu.At == Ride::Menu::Garage ? bKits ? 26 : Screen.Menu.Where() == Ride::Focus::Low ? 40 : 0 : 0; // the car clear of the figures on the right, or of the settings on the left
		if (Bench && !bWorks) { double Room[2]; for (int32 K = 0; K < 2; K++) { const double L = FMath::DegreesToRadians(K ? 58. : -58.); Room[K] = Foot.Homes.Free(At + FVector(0, 0, 70), At + Turn.RotateVector(FVector(FMath::Cos(L) * 700, FMath::Sin(L) * 700, 110))); } bOtherSide = Room[1] > Room[0] + .05; } if (Bench && bOtherSide) { To.Az *= -1; To.Aim.Y *= -1; } /* from the side where there is more room */
		if (Screen.Menu.At == Ride::Menu::Cars) { const double L = FMath::DegreesToRadians(-58.), Wide = (Physics->S.Length * FMath::Abs(FMath::Sin(L)) + Physics->S.Width * FMath::Cos(L)) * 100 / .6; To = {-58, 105, Wide / (2 * FMath::Tan(FMath::DegreesToRadians(21.))), FVector(0, 0, 22), .05 * Wide}; } // the whole car, however long: three fifths of the picture, left of its figures and above the cards
		const bool bCut = (Bench && !bWorks) || bPeeks; bPeeks = false; if (Lamp_) Lamp_->SetVisibility(false); if (Bench) bWorks = true; Sways = FMath::FInterpTo(Sways, Screen.Turns.Any() ? 0. : 1., double(Seconds), 1.5); To.Az += FMath::Sin(float(Idle) * .22f) * 7 * Sways; const double K = Idle < .1 || bCut ? 1 : 1 - FMath::Exp(-double(Seconds) * 3.4); Shot.Az += (To.Az - Shot.Az) * K; Shot.High += (To.High - Shot.High) * K; Shot.Far += (To.Far - Shot.Far) * K; Shot.Aim += (To.Aim - Shot.Aim) * K; Shot.Aside += (To.Aside - Shot.Aside) * K;
	}
	double Az = Shot.Az, Far = Shot.Far, High = Shot.High - Shot.Aim.Z, Left_ = Shot.Aside; if (const Ride::Orbit& By = Screen.Turns; By.Any()) // turned by hand: round what is looked at, the stick to the right takes the camera to the right
	{
		const double Off = FMath::Sqrt(Far * Far + High * High), Up = FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan2(High, Far)) + By.Pitch, -35., 86.); Az -= By.Yaw; const double Al = FMath::DegreesToRadians(Az), Ul = FMath::DegreesToRadians(Up); const Ride::CarSpec& Big = Ride::Cars()[size_t(Screen.Menu.Works() ? Screen.Menu.WorksOn() : Screen.Kept.Car)];
		const double From[3] = {Shot.Aim.X, Shot.Aim.Y, Shot.Aim.Z - Big.Height * 50}, Way[3] = {FMath::Cos(Al) * FMath::Cos(Ul), FMath::Sin(Al) * FMath::Cos(Ul), FMath::Sin(Ul)}, Half[3] = {Big.Length * 50 + 45, Big.Width * 50 + 45, Big.Height * 50 + 35}, Now = Ride::Orbit::Clear(From, Way, Off * By.Near, Half); Left_ *= Now / Off; Far = Now * FMath::Cos(Ul); High = Now * FMath::Sin(Ul); // never into the car
	}
	const double A = FMath::DegreesToRadians(Az); const FVector Mid = Shot.Aim + FVector(FMath::Sin(A), -FMath::Cos(A), 0) * Left_, Aim = At + Turn.RotateVector(Stand + Mid); FVector Eyes = At + Turn.RotateVector(Stand + Mid + FVector(FMath::Cos(A) * Far, FMath::Sin(A) * Far, High));
	const Ride::Vec G = Ride::FromUnreal(Eyes); Eyes.Z = FMath::Max(Eyes.Z, Road->Sample(G.X, G.Z, G.Y).Height * 100 + 18); float Wide = 42;
	if (!Bench) { const Ride::Vec C = Ride::FromUnreal(At); const Ride::RoadSpot My = Road->Road(C.X, C.Z, C.Y), Its = Road->Road(G.X, G.Z, C.Y); if (My.Index >= 0 && Its.Index >= 0 && Road->DivideAt(My.Index) > 0 && Road->DivideAt(Its.Index) > 0) { const double Off = double(Its.Lat) * (My.Lat < 0 ? -1 : 1); Eyes.Z = FMath::Max(Eyes.Z, (Its.Height + 2.05 * (1 - FMath::SmoothStep(1.2, 4.2, Off))) * 100); } } /* the wall in the middle of a highway: over it, not behind it */
	if (Bench) { Eyes.Z = FMath::Clamp(Eyes.Z, At.Z - 170, At.Z + 230); const double Free = FMath::Clamp(Foot.Homes.Free(Aim, Eyes) - .03, .3, 1.); Eyes = Aim + (Eyes - Aim) * Free; Wide = float(FMath::Min(80., FMath::RadiansToDegrees(2 * FMath::Atan(FMath::Tan(FMath::DegreesToRadians(21.)) / Free)))); } /* a wall is close: nearer, with a wider lens */ Camera->SetFieldOfView(Wide); Camera->SetWorldLocationAndRotation(Eyes, (Aim - Eyes).Rotation()); // never under the ground; a longer lens than when driving, as cars are photographed
}

void ARideCar::AtWheel(FRidePerson& Who, Ride::AtWheel& How, float Seconds, bool bEyes) const
{
	const Ride::CarPhysics& C = *Physics; const std::string Id = TCHAR_TO_UTF8(*CarId); if (!How.Of() || Id != How.Of()->Car) How.Sit(Id); const Ride::Body* const B = Who.Rest(); if (!How.Of() || !B) { Who.Show(false); return; }
	Ride::AtWheel::Now N; N.Hub = FRideCabin::Off(SteeringAt / 100); N.Axis = FRideCabin::Off(SteeringAxis); N.Turn = -C.Facing * 13; N.Gas = C.Throttle; N.Brake = C.Vel.Length() > .3 || C.S.Id == "nascar" ? BrakeNow : 0; N.bShifting = C.ShiftLeft > 0; if (C.Taps != Tapped) { Tapped = C.Taps; N.Paddle = C.TapWay; } N.Time = GetWorld()->GetTimeSeconds(); N.bEyes = bEyes; if (bEyes) N.Eye = FRideCabin::Off(Body->GetComponentTransform().InverseTransformPosition(Camera->GetComponentLocation()) / 100);
	Ride::Poser Pose(*B); if (!How.Pose(Pose, N, FMath::Min(double(Seconds), .1), Who.TallNow())) return; const FTransform T = Body->GetComponentTransform(); const auto Way = [&T](EAxis::Type A) { return Ride::FromUnreal(T.GetUnitAxis(A) * 100); }; /* the world's axes, not the car's */ Ride::Frame3 F; F.At = Ride::FromUnreal(T.GetLocation()); F.Right = Way(EAxis::Y); F.Up = Way(EAxis::Z); F.Out = Way(EAxis::X) * -1.; Who.Show(true); Who.Headless(bEyes); Who.Move(Pose, F);
}
// The player beside the car, looking into the camera, while the menu's page about them is open.
void ARideCar::Mirror(const FVector& At, const FQuat& Turn, const FVector& Stand)
{
	const bool bPosing = Screen.Menu.At == Ride::Menu::You && !Screen.bPhoto; if (Softbox) Softbox->SetVisibility(bPosing); if (!bPosing) return; Me.Headless(false); if (!Me.Bring(GetWorld(), Screen.Kept.Me, FRidePerson::Own)) return; Me.Show(true); FVector Feet = At + Turn.RotateVector(Stand + FVector(150, -215, 0)); const Ride::Vec G = Ride::FromUnreal(Feet); Feet.Z = Road->Sample(G.X, G.Z, G.Y).Height * 100; const FVector To = (Camera->GetComponentLocation() - Feet).GetSafeNormal2D(); // the ground is the map's, not the car's
	static TAutoConsoleVariable<float> Bright(TEXT("Ride.Softbox"), 1.f, TEXT("how strong the light on the person of the page You is"));
	if (!Softbox) { Softbox = NewObject<URectLightComponent>(this, TEXT("Softbox")); Softbox->SetupAttachment(RootComponent); Softbox->SetUsingAbsoluteLocation(true); Softbox->SetUsingAbsoluteRotation(true); Softbox->SetMobility(EComponentMobility::Movable); Softbox->SetIntensityUnits(ELightUnits::Candelas); Softbox->SetSourceWidth(130); Softbox->SetSourceHeight(190); Softbox->SetAttenuationRadius(420); Softbox->SetUseTemperature(true); Softbox->SetTemperature(5600); Softbox->SetSpecularScale(.6f); Softbox->RegisterComponent(); }
	{ const FVector Aside = FVector::CrossProduct(FVector::UpVector, To), From = Feet + To * 190 + Aside * 150 + FVector(0, 0, 215); Softbox->SetWorldLocationAndRotation(From, (Feet + FVector(0, 0, 135) - From).Rotation()); Softbox->SetIntensity(FMath::Lerp(260.f, 60.f, FMath::Clamp(RideMood::Dark(), 0.f, 1.f)) * Bright.GetValueOnGameThread()); } // from the side and above, large and near: the face gets a lit half and a soft one
	Ride::Poser Pose(*Me.Rest()); Ride::Stand(Pose, Idle); Ride::LookAt(Pose, {FMath::Sin(Idle * .4) * .25, 1.62, -3}, .8); const Ride::Vec Fwd = Ride::FromUnreal(To * 100); Ride::Frame3 B; B.At = Ride::FromUnreal(Feet); B.Up = {0, 1, 0}; B.Out = Fwd * -1.; B.Right = B.Up.Cross(B.Out); Me.Move(Pose, B);
}

void ARideCar::Look(const FVector& At, const FQuat& Turn, const FVector& Stand, float Seconds)
{
	RideMood::Lift(GetWorld(), Camera->GetComponentLocation()); Foot.Casino.Adapt(Camera->GetComponentLocation()); Foot.Homes.Adapt(Camera->GetComponentLocation(), Seconds); Screen.SetLive(Foot.Live());
	if (Spot.Num() == 6) { const FVector From = Ride::ToUnreal({Spot[0], Spot[2], Spot[1]}), To = Ride::ToUnreal({Spot[3], Spot[5], Spot[4]}); Camera->SetFieldOfView(65); Camera->SetWorldLocationAndRotation(From, (To - From).Rotation()); return; } // for checks only
	const Ride::CarPhysics& C = *Physics; if (Screen.bPhoto) { if (const APlayerController* P = Cast<APlayerController>(GetController())) Foot.Photo(*P, Camera, C, Others, Seconds, !bWasPhoto); bWasPhoto = true; return; }
	bWasPhoto = false; Adapt(Screen.Menu.bInside(), Screen.Busy() ? Seconds : 0.f); if (Screen.Menu.bInside()) Camera->PostProcessSettings.AutoExposureBias += FMath::Lerp(PeepEv.GetValueOnGameThread(), -.35f, FMath::Clamp(RideMood::Dark(), 0.f, 1.f)); if (const bool bPane = !Screen.Menu.bInside(); Glass && Glass->IsVisible() != bPane) Glass->SetVisibility(bPane); /* the cameras that look at the seats stand where the windshield is: it laid the sky over them */ if (Lamp_ && !Screen.Menu.bInside()) Lamp_->SetVisibility(false); if (!Screen.Busy()) bPeeks = false; if (Screen.Menu.Works()) { FTransform There; FVector Wheel = FVector(135, -80, 34); if (Foot.Homes.Bench(There, Wheel)) { const Ride::CarSpec& On = Ride::Cars()[size_t(Screen.Menu.WorksOn())]; Stage(There.GetLocation(), There.GetRotation(), Screen.Menu.bInside() ? FVector(-On.Wheelbase * (On.FrontWeight - .5), 0, -On.Drop) * 100 : FVector::ZeroVector, Seconds, &Wheel); return; } Screen.Menu.bOpen = false; /* somebody has just driven it away */ } if (bWorks) { bWorks = false; Foot.Homes.Leave(); Idle = 0; }
	if (Screen.Busy() && !(Screen.Menu.bOpen && Screen.Menu.At == Ride::Menu::Trade && Screen.Menu.Counter.bHere)) { Stage(At, Turn, Stand, Seconds); Mirror(At, Turn, Stand); return; }
	if (Police && Police->Film(Camera, At, Road->Sample(C.Pos.X, C.Pos.Z, C.Pos.Y).Height * 100)) { bFreshView = true; return; }
	// On the way out or in, the picture glides from the car's camera to the eyes and back; from behind the car one first sees the door open.
	Foot.Store.Own = Foot.OnFoot() && Me.Bring(GetWorld(), Screen.Kept.Me, FRidePerson::Own) ? &Me : nullptr; if (!Foot.OnFoot()) Foot.Store.bOwn = false; if (Foot.Look(Camera, C, Seconds))
	{
		if (!Shift.IsZero()) Camera->SetWorldLocation(Camera->GetComponentLocation() + Shift); // along in a friend's car, which is drawn between two steps as every other is
		const double Mine = Foot.InSeat(View == Seat); if (Mine <= 0) { bFreshView = true; return; }
		const FVector E = Camera->GetComponentLocation(); const FQuat R = Camera->GetComponentQuat(); const float Wide = Camera->FieldOfView; Follow(At, Turn, Stand, Seconds);
		const FVector Bow = View == Seat ? FVector::ZeroVector : Turn.GetRightVector() * (Foot.DoorSide() * 90 * FMath::Sin(UE_DOUBLE_PI * Mine)); Camera->SetFieldOfView(FMath::Lerp(Wide, Camera->FieldOfView, float(Mine))); Camera->SetWorldLocationAndRotation(FMath::Lerp(E, Camera->GetComponentLocation(), Mine) + Bow, FQuat::Slerp(R, Camera->GetComponentQuat(), Mine)); return; // beside the car, not through it
	}
	Follow(At, Turn, Stand, Seconds); Around(At, Turn, Seconds); Foot.Store.Dazed(Camera); /* whoever drives after a few beers sees it */ Adapt(View == Seat, Seconds);
}

// Film on the windows is dark to those outside; whoever sits behind it sees out well enough to drive.
void ARideCar::Panes(bool bIn)
{
	if (bIn == bFromIn || Film < 0) return; bFromIn = bIn; TArray<UStaticMeshComponent*> All_ = {Glass, Body}; for (const TObjectPtr<UStaticMeshComponent>& C : DoorMeshes) All_.Add(C); if (UStaticMeshComponent* W = Inside.Cabin.DriversPane()) All_.Add(W);
	for (UStaticMeshComponent* C : All_) for (int32 K = 0; K < C->GetNumMaterials(); K++) if (UMaterialInstanceDynamic* I = Cast<UMaterialInstanceDynamic>(C->GetMaterial(K)); I && I->Parent && I->Parent->GetName().Contains(TEXT("_glass__"))) I->SetScalarParameterValue(TEXT("Tint"), bIn ? FMath::Min(Film, .22f + Film * .1f) : Film);
}

// Eyes see a dark cabin and the bright road at once, a camera does not: from the seat the shadows are lifted, the road stays as it is.
static TAutoConsoleVariable<float> CabinShadows(TEXT("Ride.CabinShadows"), .7f, TEXT("From the seat: contrast of the shadows, 1 as everywhere else")), CabinEv(TEXT("Ride.CabinEv"), .45f, TEXT("From the seat: how much brighter, in stops")), TunnelEv(TEXT("Ride.TunnelEv"), 1.1f, TEXT("In a tunnel: how many stops the eye opens. It takes a moment to, and on the way out the day is glaring until it has closed again"));
void ARideCar::Adapt(bool bIn, float Seconds)
{
	Pupil = FMath::FInterpTo(Pupil, float(Covered), Seconds, Covered > Pupil ? 1.1f : 2.2f); if (Pupil < .004f && Covered <= 0) Pupil = 0; const bool bAny = bIn || Pupil > 0; if (!bAny && !bAdapted) return; FPostProcessSettings& P = Camera->PostProcessSettings; bAdapted = bAny; P.bOverride_LocalExposureShadowContrastScale = bIn; P.bOverride_AutoExposureBias = bAny; P.LocalExposureShadowContrastScale = CabinShadows.GetValueOnGameThread(); P.AutoExposureBias = (bIn ? CabinEv.GetValueOnGameThread() : 0.f) + Pupil * TunnelEv.GetValueOnGameThread() * FMath::SmoothStep(5.f, 10.f, FMath::Log2(FMath::Max(.01f, RideMood::White() / 1.2f))); /* at night there is nothing to get used to */ if (bAny) Camera->PostProcessBlendWeight = 1;
}

// The right stick, or a mouse button held down, looks around while driving: from behind the car the camera goes round it, from the hood and the seat the head turns. Let go, it swings back. At the wheel the left button is for the buttons of the car, so there it is the right one.
void ARideCar::Around(const FVector& At, const FQuat& Turn, float Seconds)
{
	const APlayerController* P = Cast<APlayerController>(GetController()); const bool bSeat = View == Seat, bMine = P && !Foot.OnFoot() && !Foot.PhoneUp(), bHeld = bMine && (P->IsInputKeyDown(EKeys::RightMouseButton) || (!bSeat && P->IsInputKeyDown(EKeys::LeftMouseButton)));
	float Dx = 0, Dy = 0; if (bHeld) P->GetInputMouseDelta(Dx, Dy); const Ride::Push Stick = bMine && !Inside.Leaning() ? Ride::Thumb(double(P->GetInputAnalogKeyState(EKeys::Gamepad_RightX)), double(P->GetInputAnalogKeyState(EKeys::Gamepad_RightY))) : Ride::Push();
	if (!Gaze.Step(double(Seconds), View == Behind ? Ride::Glance::From::Behind : bSeat ? Ride::Glance::From::Seat : Ride::Glance::From::Hood, Stick, bHeld, double(Dx), double(Dy), Physics->Vel.Length(), Screen.Kept.LookSpeed, Screen.Kept.bLookFlip)) return;
	const FVector E = Camera->GetComponentLocation(); const FQuat R = Camera->GetComponentQuat();
	if (View != Behind) { const FVector Up = Turn.GetUpVector(); const FQuat Head = FQuat(Up, FMath::DegreesToRadians(Gaze.Round)) * R; Camera->SetWorldRotation(FQuat(Head.GetRightVector(), -FMath::DegreesToRadians(FMath::Clamp(Gaze.Tilt, -40., 40.))) * Head); return; }
	const FVector Middle = At + FVector(0, 0, 80), Off = E - Middle; FRotator Way = Off.Rotation(); const double Up = FMath::Clamp(double(Way.Pitch) - Gaze.Tilt, 1., 78.); Way = FRotator(Gaze.Tilt == 0 ? double(Way.Pitch) : Up, double(Way.Yaw) + Gaze.Round, 0); // the mouse up looks up, so the camera sinks
	const FVector To = Middle + Way.Vector() * Off.Size(); const double Much = FMath::SmoothStep(0., 25., FMath::Abs(Gaze.Round) + FMath::Abs(Gaze.Tilt)); Camera->SetWorldLocationAndRotation(To, (FMath::Lerp(E + R.GetForwardVector() * (Off.Size() + 350), Middle, Much) - To).Rotation());
}

// The car's own cameras: behind it, over the hood, at the wheel.
void ARideCar::Follow(const FVector& At, const FQuat& Turn, const FVector& Stand, float Seconds)
{
	const Ride::CarPhysics& C = *Physics;
	Camera->SetFieldOfView(float(Screen.Kept.View) + (View == Seat ? 8 : 0));
	const bool bBack = Watch.Down(Ride::Job::LookBack) && !Foot.OnFoot(); if (bBack != bWasBack) { bWasBack = bBack; bFreshView = true; } if (View != Behind && !bBack) { const FVector Head = Inside.Cabin.Sit(SteeringAt); const FVector Eyes = Stand + (View == Seat ? Head : FVector(-C.S.Hood[2], C.S.Hood[0], C.S.Hood[1]) * 100); Camera->SetWorldLocationAndRotation(At + Turn.RotateVector(Eyes), Turn * FQuat(FRotator(View == Seat ? -5 : -3, 0, 0))); if (View == Seat && Inside.Leaning()) bFreshView = true; if (View == Seat) { FVector E = Camera->GetComponentLocation(); FQuat R = Camera->GetComponentQuat(); float Wide = Camera->FieldOfView; int32 Wx = 16, Wy = 9; if (const APlayerController* P = Cast<APlayerController>(GetController())) P->GetViewportSize(Wx, Wy); Inside.Lean(E, R, Wide, double(Wx) / FMath::Max(1, Wy)); Camera->SetWorldLocationAndRotation(E, R); } return; } // as far above and behind the wheel as in the browser game
	// Behind the car, a little late, so that it moves within the picture; further back at speed.
	const FVector Fwd = Turn.GetForwardVector().GetSafeNormal2D(), Vel = Ride::ToUnreal(C.Vel), Ahead = Vel.Size2D() > 300 && C.Speed() > 0 ? (Fwd * .55 + Vel.GetSafeNormal2D() * .45).GetSafeNormal2D() : Fwd, Along = bBack ? -Ahead : Ahead, Want = At - Along * (560 + FMath::Min(140.0, C.Speed() * 2.2)) + FVector(0, 0, 150);
	Eye = bFreshView ? Want : FMath::VInterpTo(Eye, Want, Seconds, 14.f); bFreshView = false; Camera->SetWorldLocationAndRotation(Eye, (At + Along * 350 + FVector(0, 0, 60) - Eye).Rotation());
}

// ---- playing with friends
URideParty* ARideCar::Room_() const { const UGameInstance* G = GetGameInstance(); return G ? G->GetSubsystem<URideParty>() : nullptr; }
// Onto this map with the room one is in: whoever moves out there is told of this car, this traffic and these police.
void ARideCar::Enter_()
{
	URideParty* R = Room_(); Crew.Open(this, MapName); if (!R || !R->Room() || !Physics || !Road) return; if (const std::string Its = R->Room()->World().Map; !R->Room()->Host() && !Its.empty() && !FString(UTF8_TO_TCHAR(Its.c_str())).Equals(MapName, ESearchCase::IgnoreCase)) { R->bNews = R->bMap = true; return; } // they have gone on meanwhile
	R->Room()->Enter({Road, Physics.Get(), Others ? Others->People() : nullptr, Police ? Police->Rules.get() : nullptr, &Foot.Doors}); R->bNews = true; R->Since = R->Now(); R->bFresh = true; if (Racing.Rules) Racing.Rules->Enter(R->Room()); R->Room()->OnSay = [this](Ride::Friend&, Ride::Said What, int More) { if (What == Ride::Said::Strike) Storm.Strike(More); };
}
// The houses: how the player's cars are done up, what happens when one gets into another one there, and where one's own is left.
void ARideCar::Live()
{
	Foot.OpenHomes(this, MapName, Screen.Kept.Houses, Sound); GetWorld()->GetSubsystem<URideMapSubsystem>()->SetBuilt(Foot.Homes.Ground()); OpenShop(); Ride::Homes::Neighbors* const N = Foot.Homes.Rules(); if (!N) return; const auto NrOf = [](const std::string& Id) { const auto& All = Ride::CarCards(); const std::string Is = Ride::Homes::RealCar(Id); for (size_t K = 0; K < All.size(); K++) if (All[K].Id == Is) return int32(K); return int32(-1); };
	Foot.Homes.Card = [NrOf](const std::string& Id) { const int32 Nr = NrOf(Id); return TPair<FString, int32>(Nr < 0 ? FString() : FString(UTF8_TO_TCHAR(Ride::CarCards()[size_t(Nr)].Name.c_str())), Nr); };
	N->WearsOf = [this, NrOf](const std::string& Id) { const double Now = FPlatformTime::Seconds(); if (Now - WornAt > 1) { Worn_.clear(); WornAt = Now; } if (const auto I = Worn_.find(Id); I != Worn_.end()) return I->second; const int32 Nr = NrOf(Id); if (Nr < 0) return Id; if (Ride::Homes::bJob(Id)) return Worn_[Id] = Ride::Customs::Wears(Counter->bWorks ? Ride::Customs::PieceOf(Screen.Kept, Nr) : Counter->Is.Shown()); Ride::Choices C = Screen.Mine(); C.Car = Nr; return Worn_[Id] = Ride::WornText(C); }; // asked for many times a second, worked out once
	Foot.Homes.Work = [this, NrOf](const std::string& Id, bool bHigh) { if (Ride::Homes::bJob(Id)) { if (!Screen.Busy()) if (const std::string No = LiftUp(); !No.empty()) Racing.Tip = No; return; } if (const int32 Nr = NrOf(Id); Nr >= 0 && !Screen.Busy()) { Screen.Menu.Work(Nr, bHigh); bWorks = false; } };
	Foot.Homes.Bass = [this](Ride::PeerId Of) { const TSharedPtr<Ride::Radios> All = Sound ? Sound->Music() : nullptr; const auto* const H = Foot.Homes.Rules(); return !All || !H ? 0. : Of == H->Me() ? All->Mine.Bass() : All->Of(Of)->Low.load(); }; Crew.Booth = [this](Ride::PeerId Of, Ride::Vec& At, bool& bIn, const FVector& Eye) { if (Foot.Homes.Booth(Of, At, bIn, Eye)) return true; if (URideParty* R = Room_(); R && R->Room()) for (const auto& F : R->Room()->All()) if (F->Id == Of && F->bHouse) return Foot.Casino.Booth(At, bIn, Eye); return false; }; Inside.Booth = Crew.Booth; Screen.Menu.Tapes.Box = &Inside.Box; Screen.Menu.Tapes.Add = [this](const std::string& Tab) { return Inside.AddTape(Tab); }; Screen.Menu.Tapes.Starts = [this] { Inside.Band.Starts(); }; N->OnSong = [this] { Inside.Dance(true); };
	N->Tip = [this](const std::string& T) { Racing.Tip = T; }; N->Changed = [this] { Screen.Save(); }; N->Pays = [this](double Cost, bool bReally) { auto& P = Foot.Store.Habits.Has; if (P.Cash + P.Bank < Cost) return false; if (bReally) { const double Own = FMath::Min(P.Cash, Cost); P.Bank -= Cost - Own; Foot.Store.Earn(-Own); } return true; };
	N->OnDrive = [this, NrOf](const Ride::Homes::Neighbors::Drive& D) { const int32 Nr = NrOf(D.Car); if (Nr < 0 || !Physics || Racing.Held()) return; if (Ride::Homes::bJob(D.Car)) { TestDrive(D); return; } Counter->bDrives = false; bBorrows = D.Of != 0; if (bBorrows) Screen.Borrow(Nr, D.Wears); else { Screen.GiveBack(); Screen.Kept.Car = Nr; } Enter(Nr); bBorrows = false; Physics->PutAt({D.At.X, D.At.Z, D.Yaw + Ride::Pi}); bFreshView = true; Screen.Save(); };
}
// Something for the wall of trophies: counted, kept, and said when it has brought a new one.
void ARideCar::Deed(Ride::Homes::Feat What, double Is)
{
	Ride::Homes::Estate& E = Screen.Kept.Houses; const Ride::Homes::Feats Were = E.Won; const int N = E.Add(What, Is, What == Ride::Homes::Feat::Casino ? std::string() : std::string(TCHAR_TO_UTF8(*CarId)), int32(FDateTime::UtcNow().ToUnixTimestamp() / 86400)); if (N > 0) Racing.Tip = "New trophy: " + E.Won.Plate(What, E.Won.Level(What) - 1)[0]; if (!(E.Won == Were)) Screen.Save();
}
void ARideCar::Deeds(bool bDrives)
{
	const double Mph = Physics->Vel.Length() * 2.23694; if (!bDrives || Mph < Peak - 15) { if (Peak >= 100 && std::floor(Peak) > Screen.Kept.Houses.Won.Is[size_t(Ride::Homes::Feat::Speed)].Best) Deed(Ride::Homes::Feat::Speed, std::floor(Peak)); Peak = 0; } if (bDrives && Mph < 400) Peak = FMath::Max(Peak, Mph); // once it slows down again, not at every mile more
	if (const double Now = FPlatformTime::Seconds(); Now > DeedsAt) DeedsAt = Now + 1; else return; if (Track.Day) if (const auto& L = Track.Day->Latest; L.Age < 4 && L.bCounts) { const Ride::Homes::Feat What = L.What == Ride::Records::Lap ? Ride::Homes::Feat::Lap : Ride::Homes::Feat::Quarter; const double Best = Screen.Kept.Houses.Won.Is[size_t(What)].Best; if (L.Is.Time > 0 && (Best <= 0 || L.Is.Time < Best)) Deed(What, L.Is.Time); }
	if (Tally_ != Foot.Store.Habits.Has.Tally) { Tally_ = Foot.Store.Habits.Has.Tally; class Ride::Casino::Tally T; T.Read(Tally_); if (const double Best = T.All().Best; Best >= 1000 && Best > Screen.Kept.Houses.Won.Is[size_t(Ride::Homes::Feat::Casino)].Best) Deed(Ride::Homes::Feat::Casino, Best); }
}
void ARideCar::Neighborhood(double Clock)
{
	Ride::Homes::Neighbors* const N = Foot.Homes.Rules(); if (!N) return; std::vector<Ride::Homes::Neighbors::Person> All; const URideParty* const U = Room_(); if (Ride::Party* const R = U ? const_cast<URideParty*>(U)->Room() : nullptr) for (const auto& F : R->All()) if (F->Visible()) { All.push_back({F->Id, F->Car->Pos, F->Car->Vel.Length(), true}); if (F->bWalks && !F->Rides) All.push_back({F->Id, {F->Feet.X, F->Feet.Y, F->Feet.Z}, F->Feet.Speed, false}); }
	const bool bFoot = Foot.OnFoot(); if (bFoot && !bWasFoot && Counter->bDrives) Returns(); else if (bFoot && !bWasFoot && !Screen.Lends() && N->Park(TCHAR_TO_UTF8(*CarId), Physics->Pos)) Racing.Tip = "Parked at home"; bWasFoot = bFoot; Foot.StepHomes(Clock, *Physics, All); // whoever gets out on a free place of their own leaves the car there
}
void ARideCar::Together(float Seconds)
{
	URideParty* R = Room_(); if (!R) return; R->Poll(); Ride::Party* All = R->Room(); Foot.Homes.Room(All); const APlayerController* P = Cast<APlayerController>(GetController()); if (bPlays && !All) { Foot.SetFriends({}); Foot.Others_.clear(); Answer(Ride::Menu::Asks::Setting); } if (All && !bPlays) Enter_(); bPlays = All != nullptr; Screen.Menu.Lobby.bInvites = false; if (Screen.Menu.bOpen) R->Fill(Screen.Menu.Lobby, Screen.Kept, *Physics); else Screen.Menu.Lobby.bOpen = bPlays;
	if (!All && Police && Police->Rules) Police->Rules->Spare(false); /* a race that ended with the room */ if (!All) return; Foot.SetFriends(All->Cars()); /* somebody may have left just now, and not every picture has a step of the driving model */ if (!bComing) All->Tell(TCHAR_TO_UTF8(*R->Name()), Ride::WornText(Counter->bWorks ? Screen.Mine() : Screen.Kept)); const bool bN = Watch.Down(Ride::Job::Voice) || (P && Screen.Menu.bOpen && !Screen.Menu.bTypes() && P->IsInputKeyDown(EKeys::N)); const bool bOver = Screen.Kept.Talk == 2 || (Screen.Kept.Talk == 1 && bN), bClose = Screen.Kept.Nearby == 2 || (Screen.Kept.Nearby == 1 && Watch.Down(Ride::Job::NearVoice)); R->Mike(bOver || bClose, Ride::HowOf(bClose, bOver, Screen.Kept.Channel)); Crew.Channel = Screen.Kept.Channel; Crew.Window = Foot.OnFoot() ? 1 : Inside.Window();
	const double Mine = Crowd(); if (All->Host()) { Ride::WorldNow W; W.Map = TCHAR_TO_UTF8(*MapName); W.Mood = Screen.Kept.Mood(); W.Police = Screen.Kept.Police; W.Amount = Mine; W.bBumps = Screen.Kept.bBumps; All->SetWorld(W); }
	else if (R->bNews && !All->World().Map.empty())
	{
		R->bNews = R->bMap = false; const Ride::WorldNow& W = All->World(); const FString To = UTF8_TO_TCHAR(W.Map.c_str()); int32 Nr = -1; for (size_t K = 0; K < Screen.Menu.Places.size(); K++) if (FString(UTF8_TO_TCHAR(Screen.Menu.Places[K].c_str())).Equals(To, ESearchCase::IgnoreCase)) Nr = int32(K); if (Nr < 0) { R->Quit(FString::Printf(TEXT("Your friends are in the %s, which has not been built on this PC yet."), *To)); return; }
		Screen.Kept.Place = Nr; Screen.Kept.Mood() = W.Mood; Screen.Kept.bBumps = W.bBumps; if (!To.Equals(MapName, ESearchCase::IgnoreCase)) { All->Leave(); Screen.Save(); UGameplayStatics::OpenLevel(this, FName(*(FString(TEXT("/Game/Maps/")) + UTF8_TO_TCHAR(Screen.Menu.Places[size_t(Nr)].c_str())))); return; } Answer(Ride::Menu::Asks::Mood); if (Police) Police->SetLevel(bRaces() ? 0 : W.Police); if (Others) Others->SetAmount(bRaces() ? 0 : W.Amount);
	}
	if (R->bFresh && R->Now() - R->Since > 2.5) { R->bFresh = false; for (const auto& F : All->All()) if (F->Visible() && Physics->Vel.Length() < 1 && !Foot.OnFoot() && (F->Car->Pos - Physics->Pos).Length() < 5 && F->Rank < 1000000 && F->Id < All->Me()) { Physics->PutAt(All->Slot({Physics->Pos.X, Physics->Pos.Z, FMath::Atan2(-Physics->Fwd.X, -Physics->Fwd.Z)})); bFreshView = true; break; } } // two who start in the same place do not stay inside each other: the one with the higher number moves
	Foot.Others_.clear(); for (const auto& F : All->All()) if (F->Visible() && F->bWalks && !F->Rides) Foot.Others_.push_back({F->Feet.X, F->Feet.Y, F->Feet.Z});
}
// ---- at the seat, and what is round the car
bool ARideCar::BeamsWanted() const { if (bLives) return Air.Beams > .5 || Covered > .3; return RideMood::Dark() > .3f || RideMood::Rain() > .2f || Covered > .3; }
void ARideCar::Beams() { const bool bWant = !bLights; Screen.Kept.Headlights = bWant == BeamsWanted() ? 0 : bWant ? 1 : 2; Screen.Save(); } // by key: the other way than now; when that is what they would do by themselves, they do so again
// The pointer: there in the menu and while somebody at the wheel reaches for a button, otherwise the mouse belongs to the eyes.
void ARideCar::Pointer(APlayerController* P)
{
	const int32 Want = Screen.Menu.bOpen || Screen.Maps() ? 2 : Inside.Cursor() ? 1 : 0; if (Want == Pointing) return; Pointing = Want; P->bShowMouseCursor = Want > 0; if (Want) { FInputModeGameAndUI M; M.SetHideCursorDuringCapture(false); M.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock); P->SetInputMode(M); } else P->SetInputMode(FInputModeGameOnly());
}
FRideInside::FNow ARideCar::InsideNow(float Seconds, bool bBusy)
{
	FRideInside::FNow N; N.P = Cast<APlayerController>(GetController()); N.Camera = Camera; N.Seconds = Seconds; N.Car = Physics.Get(); N.Land = Road; N.Doors = &Foot.Doors; N.bFoot = Foot.OnFoot(); N.bSeat = View == Seat && !N.bFoot && !bBusy; N.bPeeks = Screen.Menu.bInside() && !Screen.Menu.Works(); Panes((N.bSeat && !Screen.Menu.bOpen) || N.bPeeks); N.bBusy = bBusy; N.bPhone = Foot.PhoneUp(); N.bHands = Foot.Store.Habits.Busy(); N.Fuel = Fuel; N.Rain = double(RideMood::Rain()); if (bLives) { N.Rain = Air.Rain; N.Snow = Air.Snow; N.Hour = Air.Hour; } N.Room = Room_(); if (const Ride::Homes::Neighbors* const H = Foot.Homes.Rules()) { N.bParty = Foot.Homes.Booth(H->Me(), N.Booth, N.bAtParty, Camera->GetComponentLocation()); if (N.bParty && !bDanced) Inside.Dance(false); bDanced = N.bParty; } N.bCasino = N.bFoot && Foot.Casino.Indoors(); N.bTable = Foot.Casino.Seated(); Foot.Casino.Aside = Inside.Band.House(); Screen.Menu.Tapes.bHouse = N.bCasino; if (!N.bParty && N.bCasino && Inside.Band.Mine()) N.bParty = Foot.Casino.Booth(N.Booth, N.bAtParty, Camera->GetComponentLocation()); N.Covered = Covered; N.Town = bBusy ? 0 : Town; N.bRocks = MapName.Equals(TEXT("canyon"), ESearchCase::IgnoreCase); return N;
}
void ARideCar::Jobs(bool bBusy)
{
	using J = Ride::Job; const FRideInside::FNow N = InsideNow(GetWorld()->GetDeltaSeconds(), bBusy); if (!Physics) return; Inside.Keys(Watch, N); Screen.bLeans = Inside.Leaning(); const bool bAuto = BeamsWanted(); bLights = (Screen.Kept.Headlights == 0 ? bAuto : Screen.Kept.Headlights == 1) && Physics->bKey; if (bBusy) return; const APlayerController* P = N.P;
	if (P && P->WasInputKeyJustPressed(EKeys::Zero) && Police && Police->Rules) { URideParty* R = Room_(); if (R && R->Room()) R->Room()->Say(Ride::Said::Theft); else Police->Rules->Begin(); } if (N.bFoot) return;
	if (Watch.Hit(J::FullMap) && Screen.Atlas) Screen.Atlas->Toggle(Screen.Around);
	if (Watch.Hit(J::Camera)) { View = (View + 1) % Views; bFreshView = true; } if (Racing.Rules)
	{
		// Whoever is being chased cannot be raced: the police would come along.
		if (Watch.Hit(J::Race) && !(Racing.Rules->Now() == Ride::Race::Stage::Idle && Track.Races && Track.Races->Key())) { if (Racing.Rules->Now() == Ride::Race::Stage::Idle && Police && Police->Rules && (Police->Rules->Active() || Police->Rules->Held())) Racing.Tip = "Lose the police first"; else Racing.Rules->Key(); }
		if (Watch.Hit(J::RaceType) && Track.Races && Track.Races->Now() == Ride::Meet::Stage::Offer) Track.Races->Next(); else if (Watch.Hit(J::RaceType)) { Racing.Rules->Next(); Screen.Kept.Race = Racing.Rules->Kind; Screen.Save(); } if (Racing.Held() || Track.Held()) return; // nothing else moves the cars while they line up
	}
	if (Watch.Hit(J::Chute)) { Ride::Parachute& P2 = Drogue.Flies; if (P2.Out()) P2.Cut(); else if (!Ride::HasChute(Physics->S)) Racing.Tip = "Big slicks bring a parachute: Dyno, Drive, Drag tires"; else if (!P2.Throw(Physics->Vel.Length())) Racing.Tip = "Too slow for the parachute"; }
	if (Watch.Hit(J::Home)) Home(); if (Watch.Hit(J::NextCar)) { do Screen.Kept.Car = (Screen.Kept.Car + 1) % int(Ride::CarCards().size()); while (Screen.Menu.IsShut(Screen.Kept.Car)); Screen.Save(); Answer(Ride::Menu::Asks::Car); bFreshView = true; } if (Watch.Hit(J::MiniMap)) { using W = Ride::MapWhen; Screen.Kept.Map = Screen.Kept.Map == W::Never ? W::Always : W::Never; Screen.Save(); }
}
FRideEffectCar ARideCar::Effect(uint64 Id) const
{
	FRideEffectCar E; E.Id = Id; E.Body = Body->GetComponentTransform(); E.Car = Physics.Get(); E.bHazard = bGhost ? TheirLamps.On(Ride::Lit::Hazard) : Inside.Hazard(); if (Rims.bOn) for (int32 K = 0; K < 2; K++) E.Stands[K] = Rims.At[K].X; E.bGlow = bGlows; E.Glow = GlowInk; E.Taste.Long = Screen.Kept.Crackle; E.Taste.Hard = Screen.Kept.Bangs; if (Rolls.On()) { E.Rolls = Rolls.Revs(); E.bPulls = Rolls.Pulling(); } return E;
}
// Everything that is there because cars move: what they leave on the road and in the air, and how all of it sounds from here.
bool ARideCar::Roof_(FRideRoof& R) const { const Ride::Vec Head = Ride::FromUnreal(Camera->GetComponentLocation()); return Foot.Casino.Within(Head, R) || Foot.Store.Within(Head, R) || Foot.Homes.Within(Head, R); }
void ARideCar::Mates_(Ride::HudState& H) const // friends on the small map
{
	URideParty* const R = Room_(); const Ride::Party* const All = R ? R->Room() : nullptr; if (!All) return; Ride::RoomView V; R->Fill(V, Screen.Kept, *Physics);
	for (const auto& F : All->All()) if (F->Visible()) { Ride::HudMate Q; Q.X = F->Car->Pos.X; Q.Z = F->Car->Pos.Z; Q.Yaw = FMath::Atan2(-F->Car->Fwd.X, -F->Car->Fwd.Z); for (const auto& W : V.Friends) if (W.Nr == F->Nr) Q.Paint = W.Paint; H.Mates.push_back(Q); }
}
void ARideCar::Around(float Seconds, bool bBusy, double Between)
{
	const Ride::Vec& At = Physics->Pos; const Ride::RoadSpot On = Road->Road(At.X, At.Z, At.Y); const bool bIn = Foot.Casino.Indoors() || (On.Index >= 0 && Road->Points()[size_t(On.Index)].Kind == Ride::RoadKind::Tunnel && FMath::Abs(On.Lat) < 14); const double Dt = double(Seconds); Covered = FMath::FInterpConstantTo(Covered, bIn ? 1.0 : 0.0, Dt, 1.6);
	{ const Ride::TownGround& T = Road->Town(); double To = 0; if (T.Wide) for (const auto& [X, Z] : {std::pair(0., 0.), std::pair(140., 0.), std::pair(-140., 0.), std::pair(0., 140.), std::pair(0., -140.)}) To += T.Of(At.X + X, At.Z + Z) ? .16 : 0; if (MapName.Equals(TEXT("highway"), ESearchCase::IgnoreCase)) { const Ride::Place H = Road->Spawn(); To = FMath::Max(To, 1 - FMath::Clamp((FVector2D(At.X - H.X, At.Z - H.Z).Size() - 110) / 420, 0.0, 1.0)); } Town += (To - Town) * (1 - FMath::Exp(-Dt * .8)); }
	// Everybody's cars: one's own, friends', the police and the traffic.
	const FVector Here = Camera->GetComponentLocation(), Fw = Camera->GetForwardVector(); FRideInside::FNow N = InsideNow(Seconds, bBusy); TArray<FRideEffectCar> Cars; Cars.Add(Effect(1)); Crew.Cars(Cars); Track.Cars(Cars); const Ride::Vec Right = Ride::FromUnreal(Camera->GetRightVector() * 100), Ahead = Ride::FromUnreal(Fw * 100), Up = Ride::FromUnreal(Camera->GetUpVector() * 100), Ears = Ride::FromUnreal(Here);
	if (Police && Police->Rules) for (size_t K = 0; K < Police->Rules->H->Units.size(); K++) { const Ride::CarPhysics& C = Police->Rules->H->Units[K]->Car; const FTransform T(FQuat::Slerp(Ride::TurnToUnreal(C.PrevRot), Ride::TurnToUnreal(C.Rot), Between), FMath::Lerp(Ride::ToUnreal(C.PrevPos), Ride::ToUnreal(C.Pos), Between)); FRideEffectCar E; E.Id = 2000 + K; E.Body = FTransform(FVector(-C.S.Wheelbase * (C.S.FrontWeight - .5), 0, -C.S.CgHeight - C.S.Drop) * 100) * T; E.Car = &C; Cars.Add(E); }
	if (Ride::Traffic* const L = Others ? Others->People() : nullptr; L && !bBusy)
	{
		for (const auto& D : L->List)
		{
			const Ride::TrafficKind& K = Ride::Traffic::All()[size_t(D->Kind)]; const Ride::Vec To = Ride::Vec{D->X, D->Y + 1, D->Z} - Ears; const double Far = To.Length(); if (Far > 260) continue; Ride::PassingCar Q; Q.Id = uint64(D->Id) + 1; Q.Right = To.Dot(Right); Q.Up = To.Dot(Up); Q.Ahead = To.Dot(Ahead); Q.Speed = FMath::Abs(D->V); Q.Acc = FMath::Clamp(D->Acc / 4, -1.0, 1.0); Q.Length = K.Length; Q.bHeavy = K.bHeavy; Q.bSlow = K.bSlow; N.Others.push_back(Q); if (L->Honks.size() && std::find(L->Honks.begin(), L->Honks.end(), D->Id) != L->Honks.end()) Sound->Passing()->Horn(Q.Right, Q.Ahead, K.bHeavy, FMath::Frac(D->Id * .618));
			const double X = FMath::Lerp(D->Px, D->X, Between), Z = FMath::Lerp(D->Pz, D->Z, Between); FRideEffectCar E; E.Id = 10000 + uint64(D->Id); E.Body = FTransform(Ride::TurnToUnreal(Ride::Quat::About({0, 1, 0}, D->Yaw)), Ride::ToUnreal({X, D->Y, Z})); E.Kind = FName(K.Name); E.bHazard = D->bHazard || D->Signal == 2; E.Velocity = Ride::ToUnreal(Ride::Vec{-FMath::Sin(D->Yaw), 0, -FMath::Cos(D->Yaw)} * D->V); E.bHeavy = K.bHeavy; E.Width = K.Width; E.Length = K.Length; E.Height = K.Height; if (Far < 200) Cars.Add(E);
		}
		L->Honks.clear();
	}
	if (URideParty* R = Room_(); R && R->Room()) for (const auto& F : R->Room()->All()) if (F->Visible() && F->Last.bHorn && !bBusy) { const Ride::Vec To = F->Car->Pos - Ears; if (To.Length() < 250 && FMath::Fmod(GetWorld()->GetTimeSeconds(), .42) < Dt) Sound->Passing()->Horn(To.Dot(Right), To.Dot(Ahead), false, FMath::Frac(F->Nr * .37 + .2)); }
	// The player's own person: at the wheel, unless they walk about or stand beside the car on the menu's page about them.
	if (!(Screen.Menu.bOpen && Screen.Menu.At == Ride::Menu::You)) { if (Screen.Kept.bDriver && !Foot.OnFoot() && !Under.On() && !Screen.Menu.bInside() /* they would sit on what is looked at */ && !(View == Seat && !bBusy && Foot.Store.Habits.Busy()) /* then one sees the arms that hold the bottle */ && Me.Bring(GetWorld(), Screen.Kept.Me, FRidePerson::Own)) AtWheel(Me, Holds, Seconds, View == Seat && !bBusy); else if (!Foot.OnFoot() || !Foot.Store.bOwn || Screen.bPhoto) Me.Show(false); }
	Inside.Show(N); { FRideRoof Over; Roof_(Over); Sound->Given(Inside.Quiet() || !FApp::HasFocus() ? 0.f : float(Ride::Heard(Screen.Kept.Volume) * Inside.Yields()), float(Ride::Heard(Screen.Kept.Engines)), float((1 - .6 * Crew.Shut) * (1 - .7 * double(Over.Deaf)))); } Effects.bCalm = bBusy && !Screen.bPhoto && !Rolls.On(); Effects.Relay = Inside.Hazard() ? Inside.Relay() : -1; URideParty* const With = Room_(); Effects.Show(bBusy && !(With && With->Room()) ? 0.f : Seconds, Here, Fw, Camera->FieldOfView, (bLives ? Air.Wet : FMath::Clamp((1 - Road->Slick()) / .35, 0.0, 1.0)) * (1 - Covered), FMath::Max(double(RideMood::Dark()), Covered), FVector(170, 90, 0) * (1 + 2 * RideMood::Rain()), Cars, *Road);
}
// Clock and weather that go on by themselves, the same for everybody in the room: the host has the say, and everybody else goes on from what the host said last. And everything the map shows.
void ARideCar::Turned_(bool bAll)
{
	Ride::Choices& K = Screen.Kept; URideParty* const R = Room_(); if (R && R->Room() && !R->Room()->Host()) return; if (bAll && !K.Sky.empty() && Heaven.Resume(K.Sky)) { K.Hour = SetHour_ = Heaven.Hour(); SetSky = Heaven.Choice(); bAll = false; } /* it goes on where it was left, on whichever map */ if (bAll || FMath::Abs(K.Hour - SetHour_) > .01) { Heaven.SetHour(K.Hour); SetHour_ = K.Hour; } if (bAll || K.Day != SetDay) { SetDay = K.Day; Heaven.SetMinutes(Ride::DayLengths[size_t(K.Day)]); } if (bAll || K.Weather != SetSky) { SetSky = K.Weather; Heaven.Choose(K.Weather, bAll); } if (R && R->Room()) R->Room()->TellSky();
}
void ARideCar::Skies(float Seconds, bool bBusy)
{
	URideParty* const R = Room_(); Ride::Party* const All = R ? R->Room() : nullptr; if (All) { All->SkyOf = [this] { return bLives ? Heaven.Pack() : std::vector<uint8>(); }; All->OnSky = [this](std::span<const uint8> B) { if (bLives) Heaven.Unpack(B); }; }
	if (bLives)
	{
		if (!bBusy) SkyClock += double(Seconds); const int32 By = !All ? 0 : All->Host() ? 1 : 2; double Clock = SkyClock; if (All) { Clock = R->Now(); if (By == 2) if (const Ride::Friend* F = All->Find(All->HostId())) Clock += F->Skew; } if (By != SkyBy) { SkyBy = By; if (By < 2) Heaven.Begin(Clock); if (By == 1) All->TellSky(); }
		Heaven.To(Clock); Air = Heaven.Look(); { double On = 0; const Ride::Vec E = Ride::FromUnreal(Camera->GetComponentLocation()); for (int K = 0; K < 32; K++) { const double A = K * Ride::Pi / 4 + (K / 8) * .39, Out = 60 << (K / 8); On += Road->Town().At(E.X + FMath::Cos(A) * Out, E.Z + FMath::Sin(A) * Out); } InTown = FMath::FInterpTo(InTown, float(FMath::Min(1., On / 14)), Seconds, .8f); } RideMood::Sky(GetWorld(), Air, InTown, Physics && !Foot.OnFoot() ? Physics->Vel.Length() : 0); if (Screen.Menu.bOpen && Screen.Menu.At != Ride::Menu::Settings) { Screen.Kept.Hour = Heaven.Hour(); SetHour_ = Screen.Kept.Hour; Screen.Kept.Sky = Heaven.Keep(); } if (SkyClock_ != int32(Air.Hour * 60)) { SkyClock_ = int32(Air.Hour * 60); Foot.Hour = Ride::ClockText(Air.Hour); Foot.Hour.resize(Foot.Hour.size() - 3); Foot.Forecast = Heaven.Soon(); } // the row in the settings starts from the time it is
		if (FMath::Abs(Air.Grip - SkyGrip) > .01) { SkyGrip = Air.Grip; GetWorld()->GetSubsystem<URideMapSubsystem>()->SetWetness(SkyGrip); if (Others) Others->SetPace(Air.Pace); }
	}
	FRideFall::FFrom F; F.Eye = Camera->GetComponentLocation(); F.FieldOfView = Camera->FieldOfView; int32 Wx = 1920, Wy = 1080; if (const APlayerController* P = Cast<APlayerController>(GetController())) P->GetViewportSize(Wx, Wy); F.Dots = float(FMath::Max(1, Wx)); F.Car = Body->GetComponentTransform(); { FRideRoof Dry; if (Roof_(Dry)) { F.Car = Dry.At; F.Mid = FVector::ZeroVector; F.Half = Dry.Half; } } /* dry in there, and still to be seen through the windows */ Fall.Show(Seconds, F, Air, *Road);

	if (!Screen.Atlas || (!Screen.Maps() && Screen.Atlas->Shown <= 0 && !Watch.Down(Ride::Job::FullMap))) return; Ride::MapState& M = Screen.Around; const Ride::Vec At = Foot.Walks() ? Foot.Feet() : Physics->Pos; M.X = At.X; M.Z = At.Z; M.Yaw = FMath::Atan2(-Physics->Fwd.X, -Physics->Fwd.Z); M.Friends.clear(); M.Police.clear(); if (Track.Races) for (const Ride::Meet::Rider* O : Track.Races->Shown()) { Ride::MapFriend Q; Q.Name = O->Who.Name; Q.X = O->Car->Pos.X; Q.Z = O->Car->Pos.Z; Q.Yaw = FMath::Atan2(-O->Car->Fwd.X, -O->Car->Fwd.Z); Q.Nr = 0; Q.Paint = 0xB8BEC8; M.Friends.push_back(Q); } M.bFinish = Racing.Rules && Racing.Rules->Finish(); if (M.bFinish) { M.Fx = Racing.Rules->Finish()->X; M.Fz = Racing.Rules->Finish()->Z; }
	if (All) { Ride::RoomView V; R->Fill(V, Screen.Kept, *Physics); for (const auto& Pal : All->All()) if (Pal->Visible()) { Ride::MapFriend Q; Q.Name = Pal->Name; Q.X = Pal->Car->Pos.X; Q.Z = Pal->Car->Pos.Z; Q.Yaw = FMath::Atan2(-Pal->Car->Fwd.X, -Pal->Car->Fwd.Z); Q.Nr = Pal->Nr; for (const auto& W : V.Friends) if (W.Nr == Pal->Nr) { Q.Paint = W.Paint; Q.bTalks = W.bTalks; } M.Friends.push_back(Q); } }
	const bool bChased = Police && Police->Rules && Police->Rules->Active(); if (bChased) for (const auto& U : Police->Rules->H->Units) M.Police.push_back({U->Car.Pos.X, U->Car.Pos.Z, FMath::Atan2(-U->Car.Fwd.X, -U->Car.Fwd.Z)}); M.bMayGo = !bChased; M.Why = bChased ? "Not while the police are after you" : ""; M.Says = bLives ? Ride::ClockText(Air.Hour) + "   " + Ride::WeatherNames()[size_t(Heaven.Kind()) + 1] + (Foot.Forecast.empty() ? "" : "   " + Foot.Forecast) : Screen.Menu.Moods[size_t(Screen.Kept.Mood()) % Screen.Menu.Moods.size()];
}
// After everything has moved: tells the others, and shows them.
void ARideCar::Share(float Seconds, const Ride::Input& In, double Between)
{
	URideParty* R = Room_(); if (!R) return; Ride::Party* All = R->Room(); Shift = FVector::ZeroVector; if (All)
	{
		Ride::Party::Mine_ News; News.bBrake = In.Brake > .03; News.bLights = bLights; News.bChute = Drogue.Flies.Out() && Drogue.Flies.Now != Ride::Parachute::Is::Falling; News.bTalks = R->Speaks(); News.bWalks = Foot.OnFoot(); News.Feet = Foot.Shared(); News.InCar = Foot.Rides(); News.Window = Inside.Window(); News.Lamps = Inside.Lamps(); News.bHorn = Watch.Down(Ride::Job::Horn) && !News.bWalks; Crew.Along = News.InCar; Crew.Shut = !News.bWalks && View == Seat ? .85 * (1 - Inside.Window()) : News.InCar ? .85 : 0; News.Hands = Foot.Store.Habits.Share(Foot.Store.Uses()); All->Send(R->Now(), News); if (const Ride::Friend* F = News.InCar ? All->Nr(News.InCar) : nullptr; F && F->Car) Shift = FMath::Lerp(Ride::ToUnreal(F->Car->PrevPos), Ride::ToUnreal(F->Car->Pos), Between) - Ride::ToUnreal(F->Car->Pos);
	}
	const FQuat Turn = FQuat::Slerp(Ride::TurnToUnreal(Physics->PrevRot), Ride::TurnToUnreal(Physics->Rot), Between); const FRideSpeed::FPart Takes(FRideSpeed::EPart::People); Crew.Show(*R, Between, Seconds, Camera->GetComponentLocation(), Camera->GetRightVector(), Sound, FTransform(Turn, FMath::Lerp(Ride::ToUnreal(Physics->PrevPos), Ride::ToUnreal(Physics->Pos), Between)));
}

bool ARideCar::Stand_(int32 Car, const FTransform& At, float Seconds, bool bNear, const FString* Wears, bool bNew)
{
	const Ride::CarSpec& Its = Ride::Cars()[size_t(Car)]; const FString Id = UTF8_TO_TCHAR(Its.Id.c_str()); if (!bGhost || !Road) return false; bFresh |= bNew;
	if (!bStands || CarId != Id || bFresh) { Ride::Choices Next; if (Wears) Next.Read(TCHAR_TO_UTF8(**Wears)); Next.Car = Car; if (!Fetch.Ready(FolderOf(Next, Id), Id)) { if (!bStands || CarId != Id) return false; } else { const bool bRedo = bFresh; bFresh = false; if (!bStands) (void)Physics.Release(); bStands = true; const FString Was = CarId; const int32 Kit = Screen.Kept.Looks[size_t(Car)].Kit; const unsigned Bolted = Screen.Kept.Looks[size_t(Car)].Parts; const bool bSame = bRedo && Physics && Was == Id && Body->GetStaticMesh(); Screen.Kept = Ride::Choices(); if (Wears) Screen.Kept.Read(TCHAR_TO_UTF8(**Wears)); Screen.Kept.Car = Car; if (bSame) { Physics->Refit(Ride::SpecOf(Screen.Kept, Car)); if (Kit != Screen.Kept.Looks[size_t(Car)].Kit || Bolted != Screen.Kept.Looks[size_t(Car)].Parts) { Rims.Take(); Dress(); } Wear(); Shoe(); Draw(1, 0); } else { CarId = Id; Physics = MakeUnique<Ride::CarPhysics>(Ride::SpecOf(Screen.Kept, Car), *Road); Rims.Take(); Dress(); Wear(); Shoe(); Draw(1, 0); for (USpotLightComponent* L : Lamps) L->SetVisibility(false); } Fetch.Drop(); } }
	if (Rims.Arrived(this, WheelMeshes, Calipers, FLinearColor::White, Spin)) Wear();
	const FTransform Mid = FTransform(FVector(0, 0, Physics->S.CgHeight * 100)) * At; SetActorLocationAndRotation(Mid.GetLocation(), Mid.GetRotation()); FRideCabin::FNow V; V.Seconds = Seconds; V.Time = GetWorld()->GetTimeSeconds(); V.White = double(RideMood::White()); V.bNear = bNear; V.Glow = &TheirGlow; V.Doors = &Foot.Doors; Inside.Cabin.Show(V); return Body->GetStaticMesh() != nullptr;
}
void ARideCar::LetGo() { if (!bGhost) return; if (bStands) Physics.Reset(); else (void)Physics.Release(); bStands = false; Rims.Take(); if (Sound) Sound->Stop(); bPlays = false; } // the driving model belongs to the room
void ARideCar::Hush() { if (bPlays) { Sound->Stop(); bPlays = false; } }
void ARideCar::Follow_(Ride::CarPhysics* Theirs, const Ride::Friend& F, bool bNew, double Between, float Seconds, const FVector& Ear, const FVector& Right, URideSound* Ears)
{
	(void)Physics.Release(); Physics.Reset(Theirs); SetActorHiddenInGame(!Theirs); if (!Theirs) { Hush(); for (USpotLightComponent* L : Lamps) L->SetVisibility(false); return; }
	const Ride::CarPhysics& C = *Theirs; if (bNew) { Ride::Choices Next; Next.Read(F.Wears); Wants = FolderOf(Next, UTF8_TO_TCHAR(C.S.Id.c_str())); bFresh = true; }
	if (bFresh) { const bool bThere = Fetch.Ready(Wants, UTF8_TO_TCHAR(C.S.Id.c_str())); if (!bThere && !Body->GetStaticMesh()) { SetActorHiddenInGame(true); return; } bFresh = !bThere; if (bThere) { const FString Was = CarId; const int32 Kit = Screen.Kept.Looks[size_t(Screen.Kept.Car)].Kit; const unsigned Bolted = Screen.Kept.Looks[size_t(Screen.Kept.Car)].Parts; Screen.Kept = Ride::Choices(); Screen.Kept.Read(F.Wears); CarId = UTF8_TO_TCHAR(C.S.Id.c_str()); if (Was != CarId || !Body->GetStaticMesh() || Kit != Screen.Kept.Looks[size_t(Screen.Kept.Car)].Kit || Bolted != Screen.Kept.Looks[size_t(Screen.Kept.Car)].Parts) { Rims.Take(); Dress(); Hush(); } Wear(); Shoe(); Fetch.Drop(); } }
	if (Rims.Arrived(this, WheelMeshes, Calipers, FLinearColor::White, Spin)) Wear(); Foot.Doors = F.Door; Draw(Between, Seconds); const FVector To = GetActorLocation() - Ear; const double Far = To.Size() / 100; SetActorHiddenInGame(Far > 1600); const bool bLamps = F.Last.bLights && Far < 170; for (USpotLightComponent* L : Lamps) Shine(L, bLamps, Ear);
	if (Ride::Parachute& P = Drogue.Flies; F.Last.bChute || P.Out()) { if (F.Last.bChute) { if (!P.Out()) P.Throw(99); } else P.Cut(); const Ride::RoadSpot On = Road ? Road->Road(C.Pos.X, C.Pos.Z, C.Pos.Y) : Ride::RoadSpot(); const double Low = On.Index >= 0 ? On.Height : C.Pos.Y - C.S.CgHeight; for (double Rest = FMath::Min(double(Seconds), .1); Rest > 0; Rest -= 1 / 120.) P.Step(FMath::Min(Rest, 1 / 120.), C, Low); Drogue.Show(this, C, GetActorLocation(), Ears && Far < 60 && P.Heard ? Ears->Steps().Get() : nullptr); }
	BrakeNow = F.Last.bBrake ? .6 : 0; for (UStaticMeshComponent* L : {Body.Get(), DoorMeshes[0].Get(), DoorMeshes[5].Get()}) { L->SetCustomPrimitiveDataFloat(0, F.Last.bBrake ? RideMood::Brakes() : 0.f); L->SetCustomPrimitiveDataFloat(1, F.Last.bLights ? 1.f : 0.f); }
	if (Ears && Far < 14) if (const TSharedPtr<Ride::StepSound> S = Ears->Steps()) for (const auto& [What, Side] : F.Door.Heard) { static constexpr Ride::Little Is[] = {Ride::Little::Handle, Ride::Little::DoorOpens, Ride::Little::DoorSwings, Ride::Little::DoorStops, Ride::Little::DoorShuts, Ride::Little::HandleBack}; S->Tell(Is[size_t(What)]); }
	{ TheirLamps.Lamps = Ride::CabinState::Open(F.Last.Lamps); const double Dark = double(RideMood::Dark()); TheirGlow.bOpenDoor = Dark > .4 && (F.Door.At(0) > .02 || F.Door.At(1) > .02); TheirGlow.Step(double(Seconds), TheirLamps, C.Vel.Length(), 0, Dark); FRideCabin::FNow V; V.Seconds = Seconds; V.Time = GetWorld()->GetTimeSeconds(); V.Speed = C.Vel.Length(); V.Dark = Dark; V.White = double(RideMood::White()); V.Rain = double(RideMood::Rain()); V.Window = F.Last.Window; V.bNear = Far < 45; V.Glow = &TheirGlow; V.Doors = &Foot.Doors;
		if (Far < 3.5) // whoever sits in it, or looks in at the window, sees its instruments work
		{
			const FDateTime Now_ = FDateTime::Now(); V.Clock = FString::Printf(TEXT("%d:%02d"), Now_.GetHour() % 12 ? Now_.GetHour() % 12 : 12, Now_.GetMinute()); V.Half = Now_.GetHour() < 12 ? TEXT("AM") : TEXT("PM"); TheirMiles += C.Vel.Length() * double(Seconds) / 1609.34;
			TheirDials = {C.EngineRpm, C.S.Redline, FMath::Abs(C.Speed()) * 2.23694, C.Throttle, C.SlideSound, V.Time, .8, TheirMiles, C.Gear < 0 ? "R" : C.Gear == 0 ? "N" : std::to_string(C.Gear), TCHAR_TO_UTF8(*V.Clock)}; V.Dials = &TheirDials;
			if (TheirDashOf != C.S.Id) { TheirDashOf = C.S.Id; TheirDash = Ride::Dash(); TheirDash.Lights = &TheirLamps; TheirDash.Fit(C.S.Id, C.S.Eye[0] > 0); } V.Dash = &TheirDash;
		}
		Inside.Cabin.Show(V); }
	// Their engine: near enough to be heard, and quieter with every metre.
	if (Far > 380) { Hush(); return; } if (!bPlays) { bPlays = true; Sound->Play(C.S); } if (Ears) Sound->As(*Ears); /* the player's own settings, or a friend's car is as loud as ever */ Sound->Tell(FMath::Min(double(Seconds), .1), {C.EngineRpm, C.Throttle, C.Pedal, C.Blip, C.ShiftLeft, C.Vel.Length(), false, 0, 1}, {C.SlideSound, C.Vel.Length(), 0, C.GroundedWheels == 0}); Sound->SetCarLoudness(float(FMath::Clamp(1.15 / (.65 + Far / 9), .0, 1.0)));
}
