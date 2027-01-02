#include "Game/RideCasino.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Engine/AssetManager.h"
#include "Engine/StaticMesh.h"
#include "Engine/StreamableManager.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Game/RideCar.h"
#include "Game/RideStore.h"
#include "Game/RideUnits.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Misc/FileHelper.h"
#include "Misc/Guid.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"

// The meshes of casino_parts.py: their X is the way ahead (-z of the house), Y right, Z up.
static double YawInUnreal(double Yaw) { return FMath::RadiansToDegrees(FMath::Atan2(-FMath::Cos(Yaw), -FMath::Sin(Yaw))); }
FTransform FRideCasino::Standing(const Ride::Vec& World, double Yaw) const { return FTransform(FRotator(0, YawInUnreal(Yaw), 0), Ride::ToUnreal(World)); }
FTransform FRideCasino::Placed(size_t K, const Thing& T) const
{
	FTransform W = Standing(House->ToWorld(K, T.At), House->YawOf(K) + T.Yaw);
	if (T.Is == ThingIs::Die) // its mesh lies round its middle with the one on top; what it shows is turned up, and then it rolls
	{
		const FVector X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1); const auto Up = [&]() -> FMatrix { switch (T.Face) { case 2: return FMatrix(-Z, Y, X, FVector::ZeroVector); case 3: return FMatrix(X, Z, -Y, FVector::ZeroVector); case 4: return FMatrix(X, -Z, Y, FVector::ZeroVector); case 5: return FMatrix(Z, Y, -X, FVector::ZeroVector); case 6: return FMatrix(-X, Y, -Z, FVector::ZeroVector); default: return FMatrix(X, Y, Z, FVector::ZeroVector); } }();
		return FTransform(Up.ToQuat()) * FTransform(FRotator(-FMath::RadiansToDegrees(FMath::Fmod(T.Tilt, 2 * Ride::Pi)), 0, 0)) * FTransform(FVector(0, 0, Felt::DieA * 50)) * W;
	}
	if (T.Is == ThingIs::Puck) return FTransform(FRotator(0, 0, T.Face ? 0 : 180), FVector(0, 0, .7)) * W; constexpr double Half = Felt::CardH * 50;
	if (T.Tilt != 0) W = FTransform(FVector(-Half, 0, 0)) * FTransform(FRotator(-FMath::RadiansToDegrees(T.Tilt), 0, 0)) * FTransform(FVector(Half, 0, 0)) * W; // its far edge stays on the cloth
	if (T.Over != 0) W = FTransform(FRotator(0, 0, 180 * T.Over), FVector(0, 0, .02 * T.Over)) * W; return W;
}

FRideCasino::FMany FRideCasino::Make(const TCHAR* Name, int32 Numbers)
{
	FMany M; UStaticMesh* S = LoadObject<UStaticMesh>(nullptr, *(Name[0] == TCHAR('/') ? FString(Name) : FString::Printf(TEXT("/Game/World/Casino/SM_Ca%s.SM_Ca%s"), Name, Name)), nullptr, LOAD_NoWarn | LOAD_Quiet); AActor* O = Mine.Get(); if (!S || !O) return M; Ready.Add(TStrongObjectPtr<UStaticMesh>(S));
	M.C = NewObject<UInstancedStaticMeshComponent>(O); M.C->SetupAttachment(O->GetRootComponent()); M.C->SetMobility(EComponentMobility::Movable); M.C->SetUsingAbsoluteLocation(true); M.C->SetUsingAbsoluteRotation(true); M.C->SetUsingAbsoluteScale(true); M.C->SetStaticMesh(S); M.C->SetCollisionEnabled(ECollisionEnabled::NoCollision); M.C->NumCustomDataFloats = Numbers; M.C->SetCullDistances(1400, 1800); M.C->RegisterComponent(); M.C->SetWorldTransform(FTransform::Identity); return M;
}
// One more like those in the batch, which goes its own way.
UInstancedStaticMeshComponent* FRideCasino::Alone(const FMany& M)
{
	AActor* O = Mine.Get(); if (!O || !M.C) return nullptr; UInstancedStaticMeshComponent* C = NewObject<UInstancedStaticMeshComponent>(O); C->SetupAttachment(O->GetRootComponent()); C->SetMobility(EComponentMobility::Movable); C->SetUsingAbsoluteLocation(true); C->SetUsingAbsoluteRotation(true); C->SetUsingAbsoluteScale(true); C->SetStaticMesh(M.C->GetStaticMesh()); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->NumCustomDataFloats = M.C->NumCustomDataFloats; C->SetCullDistances(M.C->InstanceStartCullDistance, M.C->InstanceEndCullDistance); C->SetVisibility(false); C->RegisterComponent(); C->AddInstance(FTransform::Identity); return C;
}
FRideCasino::FMany* const* FRideCasino::Lots() { FMany* const All[LotsAre] = {&Cards, &Chips, &Buttons, &Balls, &Dice, &Pucks, &Trays, &Glasses, &Reels, &Tiles, &Ashtrays, &Served[0], &Served[1], &Served[2], &Served[3], &Served[4], &Served[5]}; for (int32 K = 0; K < LotsAre; K++) LotsOf[K] = All[K]; return LotsOf; }
void FRideCasino::Lay(FMany& M)
{
	if (!M.C) { M.At.Reset(); M.Which.Reset(); return; }
	if (M.bMoves && (M.At.Num() || M.Own.Num()))
	{
		static std::vector<Ride::Movers::Item> L; L.resize(size_t(M.At.Num())); for (int32 K = 0; K < M.At.Num(); K++) { const FVector P = M.At[K].GetLocation(); const FQuat Q = M.At[K].GetRotation(); L[size_t(K)] = {{P.X / 100, P.Y / 100, P.Z / 100}, {Q.X, Q.Y, Q.Z, Q.W}, M.Which[K]}; }
		const std::vector<int>& Of = M.Moves.Sort(L, double(Passed)); uint64 Used_ = 0; int32 Stay = 0; for (int32 K = 0; K < M.At.Num(); K++)
		{
			const int S = Of[size_t(K)]; if (S >= 0) { while (M.Own.Num() <= S) M.Own.Add(Alone(M)); if (UInstancedStaticMeshComponent* C = M.Own[S]) { Used_ |= 1ull << S; if (C->NumCustomDataFloats && (C->PerInstanceSMCustomData.IsEmpty() || C->PerInstanceSMCustomData[0] != M.Which[K])) C->SetCustomDataValue(0, 0, M.Which[K], true); C->SetWorldTransform(M.At[K]); if (!C->GetVisibleFlag()) C->SetVisibility(true); continue; } }
			if (Stay != K) { M.At[Stay] = M.At[K]; M.Which[Stay] = M.Which[K]; } Stay++;
		}
		M.At.SetNum(Stay, EAllowShrinking::No); M.Which.SetNum(Stay, EAllowShrinking::No); for (int32 S = 0; S < M.Own.Num(); S++) if (M.Own[S] && !(Used_ >> S & 1) && M.Own[S]->GetVisibleFlag()) M.Own[S]->SetVisibility(false);
	}
	bool bSame = M.At.Num() == M.Was.Num(); if (!bSame) { M.C->ClearInstances(); if (M.At.Num()) M.C->AddInstances(M.At, false, true); M.WasWhich.Reset(); M.Runs.Reset(); } else { for (int32 K = 0; bSame && K < M.At.Num(); K++) bSame = M.At[K].Equals(M.Was[K], 1e-4); if (!bSame) M.C->BatchUpdateInstancesTransforms(0, M.At, true, true, true); }
	if (M.C->NumCustomDataFloats) { bool bNew = false; for (int32 K = 0; K < M.Which.Num(); K++) if (!M.WasWhich.IsValidIndex(K) || M.WasWhich[K] != M.Which[K]) { M.C->SetCustomDataValue(K, 0, M.Which[K], false); bNew = true; } if (M.C->NumCustomDataFloats > 1) { M.Runs.SetNumZeroed(M.Which.Num()); for (int32 K = 0; K < M.Which.Num(); K++) { const double D = M.WasWhich.IsValidIndex(K) ? FMath::Abs(double(M.Which[K] - M.WasWhich[K])) : 0, Places = FMath::Min(D, FMath::Abs(22 - D)) / FMath::Max(.004, double(Passed)); const float How = FMath::RoundToFloat(float(FMath::SmoothStep(2.5, 11., Places)) * 32) / 32; if (M.Runs[K] != How) { M.Runs[K] = How; M.C->SetCustomDataValue(K, 1, How, false); bNew = true; } } } // places a second
		if (bNew) M.C->MarkRenderStateDirty(); } // a card says which one it is
	Swap(M.Was, M.At); Swap(M.WasWhich, M.Which); M.At.Reset(); M.Which.Reset();
}

void FRideCasino::Open(AActor* Owner, const FString& Map, FRideStore& Money, TSharedPtr<Ride::StepSound> Ears, TSharedPtr<Ride::AirSound> Air, TSharedPtr<Ride::VoicePack> Spoken, TSharedPtr<Ride::VoiceSound> Talk)
{
	Close(); const bool bBig = Map.Equals(TEXT("World"), ESearchCase::IgnoreCase); if (!bBig && !Map.Equals(TEXT("Highway"), ESearchCase::IgnoreCase)) return; FString Text; if (!FFileHelper::LoadFileToString(Text, *(FPaths::ProjectDir() / (bBig ? TEXT("Data/casino_world.txt") : TEXT("Data/casino.txt"))))) return; auto Plan = Ride::Casino::HousePlan::Read(TCHAR_TO_UTF8(*Text)); if (!Plan) { UE_LOG(LogTemp, Warning, TEXT("Data/casino.txt cannot be read: tools/unreal/casino_lot.py writes it")); return; }
	Mine = Owner; MapOf = Map; Purse = &Money; Ears_ = Ears; Air_ = Air; House = std::make_unique<Ride::Casino::House>(*Plan); std::vector<Game> Kinds; std::vector<Ride::Casino::Chips> Least; for (const auto& T : House->Is.Tables) { Kinds.push_back(T.Is); Least.push_back(T.Least); }
	struct FDice { FGuid Now; int32 At = 4; }; const auto Luck = [D = FDice()]() mutable -> uint32_t { if (D.At > 3) { D.Now = FGuid::NewGuid(); D.At = 0; } uint32 N = D.Now[D.At++] ^ uint32(FPlatformTime::Cycles64()) * 2654435769u; N ^= N >> 16; N *= 0x85EBCA6Bu; N ^= N >> 13; N *= 0xC2B2AE35u; return N ^ (N >> 16); }; Tables = std::make_unique<Ride::Casino::Tables>(Kinds, Luck, Least); // from Windows' own source of chance; a few of its bits are always the same, so they are stirred
	Tables->Cash = [this] { return Purse ? Purse->Habits.Has.Cash : 0.; }; Tables->Purse = [this](double Sum) { if (Purse) Purse->Earn(Sum); }; Pages.bOver = true;
	Hall = std::make_unique<Ride::Casino::GameFloor>(House->Is.Machines.size(), Luck); Hall->Cash = Tables->Cash; Hall->Purse = Tables->Purse; Hall->SetPot(Money.Habits.Has.Pot); ShownPot = Hall->Pot(); Stood.assign(Hall->Count(), {1, 1, 1}); Ran.assign(Hall->Count(), 0); Nrs.assign(Hall->Count(), 0);
	Hall->Won = [this](int Field, Ride::Casino::Chips Sum)
	{
		const Ride::CarSpec* const S = Ride::FindCar(Turned_); if (!Field && bGives && S) { const int Nr = Turned_ == Ride::Casino::PrizeCars[1]; Counted(Ride::Casino::Tally::AtWheel, 0, 0); Wins(Ride::Casino::CarValue(Nr), uint8(Ride::Casino::OnCar + Nr), -1); Note = "The car is yours! It waits in your garage"; }
		else { Counted(Ride::Casino::Tally::AtWheel, 0, double(Sum)); Wins(Sum, Ride::Casino::OnWheel, -1); Note = Field ? "You won " + Ride::CasinoView::Dollars(Sum) : "The car, and you have it already: " + Ride::CasinoView::Dollars(Sum); }
		 Said = Time; bNote = true; if (Ears_) Ears_->Tell(Field && Sum < 25000 ? Ride::Little::Win : Ride::Little::WinBig);
	};
	Rolling.assign(Kinds.size(), -1); Lines_ = Spoken; Mouths = Talk; if (Lines_ && Mouths && Lines_->Any()) Banter = std::make_unique<Ride::Casino::Banter>(*Lines_, *Tables);
	for (size_t K = 0; K < Kinds.size(); K++) { Felts.push_back(std::make_unique<Felt>(Kinds[K], K)); FStaff S; S.Table = int32(K); S.At = House->ToWorld(K, Felt::DealerAt(Kinds[K])); S.Yaw = House->YawOf(K) + Ride::Pi; S.Hands.bRail = Kinds[K] == Game::Craps; Staff.Add(MoveTemp(S)); }
	{ FStaff S; S.At = House->ToWorld({House->Is.Bar.X + .6, House->Is.Bar.Y, House->Is.Bar.Z - .65}); S.Yaw = House->Is.Yaw + Ride::Pi; Staff.Add(MoveTemp(S)); } if (House->Is.CageHalf > 0) { FStaff S; S.At = House->ToWorld({House->Is.CageX, 0, House->Is.CageZ + .72}); S.Yaw = House->Is.Yaw; Staff.Add(MoveTemp(S)); } // behind the bar, and behind the cash desk
	Cards = Make(TEXT("OneCard"), 1); Chips = Make(TEXT("OneChip"), 1); Buttons = Make(TEXT("Button"), 0); Balls = Make(TEXT("Ball"), 0); Dice = Make(TEXT("OneDie"), 0); Pucks = Make(TEXT("OnOff"), 0); Trays = Make(TEXT("Tray"), 0); Glasses = Make(TEXT("GlassA"), 0); Ashtrays = Make(TEXT("Ashtray"), 0); for (int32 K = 0; K < 6; K++) Served[K] = Make(*FString::Printf(TEXT("/Game/Store/SM_Bottle%d.SM_Bottle%d"), K, K), 0); for (FMany* M : {&Cards, &Chips, &Buttons, &Balls, &Dice, &Pucks, &Trays, &Glasses, &Served[0], &Served[1], &Served[2], &Served[3], &Served[4], &Served[5]}) M->bMoves = true; for (FMany* M : {&Trays, &Glasses}) if (M->C) M->C->SetCullDistances(2500, 3000); Reels = Make(TEXT("OneReel"), 2); Tiles = Make(TEXT("OneTile"), 1); if (Reels.C) Reels.C->SetCullDistances(4000, 4800); if (Tiles.C) Tiles.C->SetCullDistances(5000, 6000); // seen from across the room if (!Cards.C) { UE_LOG(LogTemp, Warning, TEXT("The casino's cards are not there yet: tools/unreal/unreal_casino.py")); }
	for (TActorIterator<AActor> A(Owner->GetWorld()); A; ++A) { for (int32 K = 0; K < 2; K++) if (A->ActorHasTag(FName(*FString::Printf(TEXT("CasinoDoor%d"), K)))) Leaves[K].Add(*A); if (A->ActorHasTag(TEXT("CasinoRotor"))) Rotors.Add(*A); if (A->ActorHasTag(TEXT("CasinoStage"))) Stage.Add(*A); if (A->ActorHasTag(TEXT("CasinoPrize"))) { Stage.Add(*A); Covers.Add(*A); } if (A->ActorHasTag(TEXT("CasinoFortune"))) Big.Add(*A); } OpenFolk(Owner);
}
void FRideCasino::Close()
{
	ShutFolk(); Banter.reset(); if (Mouths) Mouths->Hush(); Mouths.Reset(); Lines_.Reset(); Words_.clear(); if (House) House->Off(); Tables.reset(); Hall.reset(); /* both pay back what is still out there */ if (Air_) Air_->Hall(0); Air_.Reset(); if (Purse) Purse->Aside = 0; Felts.clear(); House.reset(); Waits.reset(); bOrders = bDesk = false; for (int32 I = 0; I < LotsAre; I++) { FMany* const M = Lots()[I]; if (M->C) M->C->DestroyComponent(); for (UInstancedStaticMeshComponent* C : M->Own) if (C) C->DestroyComponent(); *M = FMany(); } Staff.Reset(); Leaves[0].Reset(); Leaves[1].Reset(); Rotors.Reset(); Stage.Reset(); Covers.Reset(); if (ARideCar* C = Prize.Get()) C->Destroy(); Prize.Reset(); PrizeComes.Reset(); PrizeOf.Reset(); PrizeNr = -1; Big.Reset(); Ready.Reset(); Note.clear(); Purse = nullptr; bIn = false; Near = {}; Pages.Close(); Slid = -1; Turned = -99;
}
void FRideCasino::AddReferencedObjects(FReferenceCollector& C) { for (int32 I = 0; I < LotsAre; I++) { FMany* const M = Lots()[I]; C.AddReferencedObject(M->C); C.AddReferencedObjects(M->Own); } C.AddReferencedObject(Flash); }
void FRideCasino::Hook(Ride::Walker& Who)
{
	if (!House) return; const auto Rooms = Who.Rooms; const auto Floors = Who.Floors; Who.Rooms = [this, Rooms](double X, double Z, double Far, std::vector<Ride::Solid>& Out) { if (Rooms) Rooms(X, Z, Far, Out); if (House) House->Walls(X, Z, Far, Out); }; Who.Floors = [this, Floors](double X, double Z, double& H) { return (House && House->Under(X, Z, H)) || (Floors && Floors(X, Z, H)); };
}
void FRideCasino::Off() { if (!House || !House->Seated()) return; if (Tables->Where() >= 0) Tables->Rise(); Hall->Rise(); House->Off(); Pages.Close(); }

void FRideCasino::Read(const APlayerController& P, const Ride::Walker& Who, bool bPhone, bool bBusy)
{
	if (!House) return; const auto Hit = [&P](const FKey& K) { return P.WasInputKeyJustPressed(K); }; const bool bPagesNow = Pages.Open();
	if (!Seated()) { Pick += (Hit(EKeys::MouseScrollDown) || Hit(EKeys::Gamepad_DPad_Down) ? 1 : 0) - (Hit(EKeys::MouseScrollUp) || Hit(EKeys::Gamepad_DPad_Up) ? 1 : 0); return; }
	if (bPagesNow) // how many chips, or what to ask the dealer for: with the mouse, the arrows or a controller
	{
		using Ride::Press; struct FOne { FKey Key; Press Value; }; static const FOne Of[] = {{EKeys::Up, Press::Up}, {EKeys::W, Press::Up}, {EKeys::Gamepad_DPad_Up, Press::Up}, {EKeys::Down, Press::Down}, {EKeys::S, Press::Down}, {EKeys::Gamepad_DPad_Down, Press::Down}, {EKeys::Left, Press::Left}, {EKeys::A, Press::Left}, {EKeys::Gamepad_DPad_Left, Press::Left}, {EKeys::Right, Press::Right}, {EKeys::D, Press::Right}, {EKeys::Gamepad_DPad_Right, Press::Right}, {EKeys::Enter, Press::Accept}, {EKeys::F, Press::Accept}, {EKeys::Gamepad_FaceButton_Bottom, Press::Accept}, {EKeys::BackSpace, Press::Back}, {EKeys::SpaceBar, Press::Back}, {EKeys::RightMouseButton, Press::Back}, {EKeys::Gamepad_FaceButton_Right, Press::Back}}; for (const FOne& O : Of) if (Hit(O.Key)) Presses.push_back(O.Value);
		float Dx = 0, Dy = 0; P.GetInputMouseDelta(Dx, Dy); Px = FMath::Clamp(Px + double(Dx) * .012, 0., 1.); Py = FMath::Clamp(Py - double(Dy) * .021, 0., 1.); bClick = bClick || Hit(EKeys::LeftMouseButton); if (Dx != 0 || Dy != 0) bOther = true; return;
	}
	if (bOrders && !bPhone) { OrderBy += (Hit(EKeys::MouseScrollDown) || Hit(EKeys::Gamepad_RightShoulder) ? 1 : 0) - (Hit(EKeys::MouseScrollUp) || Hit(EKeys::Gamepad_LeftShoulder) ? 1 : 0); bYes |= Hit(EKeys::F) || Hit(EKeys::Gamepad_FaceButton_Left); bNo |= Hit(EKeys::E) || Hit(EKeys::Gamepad_DPad_Down); } else if (!bPhone) bCalls |= Hit(EKeys::E) || Hit(EKeys::Gamepad_DPad_Down); // the waiter stands there and asks; the mouse's buttons go on playing
	bUp = bUp || Hit(EKeys::SpaceBar) || Hit(EKeys::Gamepad_FaceButton_Right); if (bPhone) return; using H = Felt::Hand_; if (!bBusy) { if (Hit(EKeys::LeftMouseButton) || Hit(EKeys::Gamepad_RightTrigger)) Hands.push_back(H::Main); if (Hit(EKeys::RightMouseButton) || Hit(EKeys::Gamepad_LeftTrigger)) Hands.push_back(H::Other); }
	if (bOrders) return; if (Hit(EKeys::F) || Hit(EKeys::Gamepad_FaceButton_Left)) Hands.push_back(H::Use); if (Hit(EKeys::MouseScrollUp) || Hit(EKeys::Gamepad_RightShoulder)) Hands.push_back(H::More); if (Hit(EKeys::MouseScrollDown) || Hit(EKeys::Gamepad_LeftShoulder)) Hands.push_back(H::Less);
}

// The cash desk: from the bank into the pocket, and back.
void FRideCasino::Cage(int Which)
{
	Ride::Pockets& Has = Purse->Habits.Has; const double D = Which == 0 ? 500. : Which == 1 ? 5000. : Which == 2 ? FMath::FloorToDouble(Has.Bank) : -FMath::FloorToDouble(Has.Cash); if ((D > 0 && Has.Bank < D) || D == 0) { if (Ears_) Ears_->Tell(Ride::Little::Beep); if (D > 0) Tells(Speaker::Cash, "poor"); return; } Has.Bank -= D; Tells(Speaker::Cash, "done"); Purse->Earn(D); if (Ears_) Ears_->Tell(Ride::Little::Bills);
}

int32 FRideCasino::Today() { return int32((FDateTime::Now() - FDateTime(1970, 1, 1)).GetDays()); }
// The bar: a beer into the hand, opened, or something over ice in a tumbler, for what it costs in such a place; from the silver card on it costs nothing. What one does with it is Foot/Habits, as with those from the shop.
static constexpr double BarPrices[] = {9, 9, 8, 14, 16, 15};
void FRideCasino::Drink(int Which)
{
	Ride::Pockets& Has = Purse->Habits.Has; const double Costs = Card() >= Ride::Casino::Level::Silver ? 0 : BarPrices[Which]; if (Has.Cash < Costs || int(Has.Beer_.size()) >= Ride::Pockets::Room) { if (Ears_) Ears_->Tell(Ride::Little::Beep); return; } Purse->Earn(-Costs); Tells(Speaker::Bar, Costs > 0 ? "drink" : "free", 4); Has.Beer_.insert(Has.Beer_.begin(), {Which, 1., true, true}); Purse->Reach(); if (Ears_) { if (Ride::InTumbler(Which)) Ears_->Tell(Ride::Little::Glass, .7); else { Ears_->Tell(Ride::Little::Cap); Ears_->Tell(Ride::Little::BottleOut, .8); } }
}

// Lamps are a thousand times weaker than the evening outside. Between which limits the camera sets itself in the room, whatever the time of day; over the last steps through the doors it goes from one to the other.
static TAutoConsoleVariable<float> CasinoLow(TEXT("Ride.CasinoEvLow"), 4.4f, TEXT("In the casino: the camera's lower limit, smaller is brighter")), CasinoHigh(TEXT("Ride.CasinoEvHigh"), 6.2f, TEXT("In the casino: its upper limit"));
void FRideCasino::Room(FPostProcessSettings& P) const
{
	if (Used <= 0) return; P.bOverride_AutoExposureMinBrightness = P.bOverride_AutoExposureMaxBrightness = true;
	P.AutoExposureMinBrightness = FMath::Lerp(P.AutoExposureMinBrightness, CasinoLow.GetValueOnGameThread(), Used); P.AutoExposureMaxBrightness = FMath::Lerp(P.AutoExposureMaxBrightness, CasinoHigh.GetValueOnGameThread(), Used);
}
void FRideCasino::Adapt(const FVector& Eye)
{
	const bool bWas = Used > 0; Used = 0; if (House) { const Ride::Vec P = House->ToHouse({Eye.X / 100, Eye.Z / 100, Eye.Y / 100}); if (FMath::Abs(P.X) < 18 && P.Z > -16.1 && P.Y > -1 && P.Y < 8) Used = float(FMath::Clamp((House->Is.DoorsZ + 1.2 - P.Z) / 2.4, 0., 1.)); }
	if (bWas != (Used > 0)) FRidePerson::Crowded(Used > 0);
	UPostProcessComponent* C = Pupil.Get(); if (!C) { AActor* A = Mine.Get(); if (Used <= 0 || !A) return; C = NewObject<UPostProcessComponent>(A); C->bUnbound = true; C->Priority = 10; FPostProcessSettings& S = C->Settings; S.bOverride_AutoExposureMinBrightness = S.bOverride_AutoExposureMaxBrightness = true; Cheap(S); C->RegisterComponent(); Pupil = C; }
	C->bEnabled = Used > 0; C->BlendWeight = Used; C->Settings.AutoExposureMinBrightness = CasinoLow.GetValueOnGameThread(); C->Settings.AutoExposureMaxBrightness = CasinoHigh.GetValueOnGameThread();
}

void FRideCasino::Tell(Ride::Little What, const Ride::Vec& P, const FVector& Eye, const FVector& Right, double Loud) { const FVector To = Ride::ToUnreal(House->ToWorld(P)) - Eye; const double Far = To.Size() / 100; if (Ears_ && Far < 26) Ears_->Tell(What, Loud * FMath::Min(1.1, 1.15 / (.55 + Far * .75)), .8 * FVector::DotProduct(To.GetSafeNormal(), Right)); }
void FRideCasino::Put(FMany& M, const Ride::Vec& P, double Yaw, double Wide, double Which) { FTransform W = Standing(House->ToWorld(P), House->Is.Yaw + Yaw); W.SetScale3D(FVector(Wide)); M.At.Add(W); M.Which.Add(float(Which)); }

// The reels of every machine, what is in the pot over them, and the last numbers beside the roulette.
void FRideCasino::Machines(double Far, const FVector& Eye, const FVector& Right)
{
	std::vector<double> For(Hall->Count(), 0); std::vector<bool> Theirs(Hall->Count(), false); for (const auto& G : There) if (G.Machine >= 0 && size_t(G.Machine) < Theirs.size() && !Hall->At(size_t(G.Machine)).Who && !Hall->At(size_t(G.Machine)).Runs() && G.For > 3) { Theirs[size_t(G.Machine)] = true; For[size_t(G.Machine)] = G.For; }
	const auto& Is = House->Is; for (size_t K = 0; K < Hall->Count(); K++)
	{
		const auto& M = Hall->At(K); const auto& S = Is.Machines[K]; const Ride::Vec At{S.X, S.Y + 1.31, S.Z}; const double Cs = FMath::Cos(S.Turn), Sn = FMath::Sin(S.Turn); if (M.Nr != Nrs[K]) { Nrs[K] = M.Nr; Stood[K] = {0, 0, 0}; Ran[K] = 0; } // it has just begun
		Ride::Casino::Stop3 Was{}, Stop{}; double Late = 99; if (Theirs[K]) Late = Ride::Casino::Crowd::Reels(int(K), For[K], Was, Stop); // a guest plays here
		for (int R = 0; R < 3; R++) { const double X = (R - 1) * .186; if (Far < 45) Put(Reels, {S.X + X * Cs, At.Y, S.Z - X * Sn}, S.Turn, 1, R * 22 + FMath::Min(Theirs[K] ? Ride::Casino::ReelAt(R, Was[size_t(R)], Stop[size_t(R)], Late) : M.Reel(R), 21.999)); if (!Stood[K][size_t(R)] && M.T >= Ride::Casino::StopsAt[size_t(R)]) { Stood[K][size_t(R)] = 1; Tell(Ride::Little::Reel, At, Eye, Right); if (R == 2 && M.Won + M.Pot > 0) { const bool bBig = M.Pot > 0 || M.Won >= M.Bet * 40; Tell(bBig ? Ride::Little::WinBig : Ride::Little::Win, At, Eye, Right, M.Pot > 0 ? 1.4 : 1); if (Slot() == int(K)) { Note = (M.Pot > 0 ? "Jackpot! " : "+") + Ride::CasinoView::Dollars(M.Won + M.Pot); Said = Time; bNote = false; } } } }
		if (M.Runs() && !Stood[K][2] && M.T > Ran[K] + .1) { Ran[K] = M.T; Tell(Ride::Little::ReelRuns, At, Eye, Right); }
	}
	if (Is.Jackpot.Half > 0 && Far < 45) // it counts up to what is really in it
	{
		ShownPot = ShownPot > Hall->Pot() ? Hall->Pot() : FMath::Min(Hall->Pot(), ShownPot + FMath::Max(.02, (Hall->Pot() - ShownPot) * .03)); const std::string T = "$" + [](int64 V) { std::string N = std::to_string(V); for (int I = int(N.size()) - 3; I > 0; I -= 3) N.insert(size_t(I), ","); return N; }(int64(ShownPot)); const double Wide = FMath::Min(.35, 2 * Is.Jackpot.Half / double(T.size()));
		for (size_t I = 0; I < T.size(); I++) Put(Tiles, {Is.Jackpot.X + .135, Is.Jackpot.Y + (.35 - Wide) * .6, Is.Jackpot.Z + (double(T.size() - 1) / 2 - double(I)) * Wide}, Ride::Pi / 2, Wide * .94, T[I] == '$' ? 47 : T[I] == ',' ? 48 : 37 + (T[I] - '0'));
	}
	if (Is.Board.Y > 0 && Far < 32) for (size_t K = 0; K < Tables->Count(); K++) if (Tables->Kind(K) == Game::Roulette) { const auto& L = Tables->Wheel(K).Before; const double Cs = FMath::Cos(Is.BoardTurn), Sn = FMath::Sin(Is.BoardTurn); for (size_t I = 0; I < L.size() && I < 10; I++) { const double X = I % 2 ? .082 : -.082, Z = .043; Put(Tiles, {Is.Board.X + X * Cs + Z * Sn, Is.Board.Y + .32 - double(I / 2) * .212, Is.Board.Z - X * Sn + Z * Cs}, Is.BoardTurn, .152, L[I]); } break; }
}

// Today's car, from the disk in the background: all at once it takes seconds. False until it is there.
bool FRideCasino::Fetch(double Far)
{
	const FString Id = Ride::Casino::CarOfDay(Today()); if (PrizeOf != Id)
	{
		if (Far > 400) return false; PrizeOf = Id; TArray<FSoftObjectPath> Paths; for (const TCHAR* const Part : {TEXT("body"), TEXT("glass"), TEXT("doorL"), TEXT("doorR"), TEXT("doorL_glass"), TEXT("doorR_glass"), TEXT("window"), TEXT("steering_wheel"), TEXT("mirror0"), TEXT("mirror1"), TEXT("mirror2"), TEXT("wiper0"), TEXT("wheel_FL"), TEXT("wheel_FR"), TEXT("wheel_RL"), TEXT("wheel_RR"), TEXT("caliper_FL"), TEXT("caliper_FR"), TEXT("caliper_RL"), TEXT("caliper_RR")})
		{
			const FString Name = FString::Printf(TEXT("SM_%s_%s"), *Id, Part), Package = FString::Printf(TEXT("/Game/Cars/%s/%s"), *Id, *Name); if (FPackageName::DoesPackageExist(Package)) Paths.Emplace(Package + TEXT(".") + Name);
		}
		PrizeComes = Paths.IsEmpty() ? nullptr : UAssetManager::GetStreamableManager().RequestAsyncLoad(MoveTemp(Paths), FStreamableDelegate());
	}
	if (PrizeComes.IsValid() && PrizeComes->IsLoadingInProgress()) return PrizeNr >= 0; /* until then yesterday's stays */ for (size_t K = 0; K < Ride::Cars().size(); K++) if (Id == Ride::Cars()[K].Id.c_str()) PrizeNr = int32(K); return PrizeNr >= 0;
}

// The stage goes round once in a minute and a half, for all friends alike; the big wheel when somebody has pushed it.
void FRideCasino::Turning(double Far, const FVector& Eye, const FVector& Right)
{
	const auto& Is = House->Is; if (Is.Stage.Half > 0 && Far < 70) { const double A = 2 * Ride::Pi * FMath::Frac(double(FDateTime::UtcNow().GetTicks() % (90ll * ETimespan::TicksPerSecond)) / double(90ll * ETimespan::TicksPerSecond)); const FTransform T = Standing(House->ToWorld({Is.Stage.X, 0, Is.Stage.Z}), Is.Yaw + A); for (const auto& W : Stage) if (AActor* O = W.Get()) O->SetActorTransform(T);
		// Today's car, the same for all friends: it is drawn like a friend's, and only loaded once somebody comes to the casino.
		if (UWorld* const World = Mine.IsValid() ? Mine->GetWorld() : nullptr; World && !Prize.IsValid() && PrizeNr >= 0 && Far < 60) if (ARideCar* const C = World->SpawnActorDeferred<ARideCar>(ARideCar::StaticClass(), FTransform::Identity, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn)) { C->bGhost = true; C->AutoPossessPlayer = EAutoReceiveInput::Disabled; C->MapName = MapOf; C->FinishSpawning(FTransform::Identity); Prize = C; }
		if (ARideCar* const C = Prize.Get()) { const bool bIs = C->Stand_(PrizeNr, FTransform(FVector(0, 0, Is.Stage.Y * 100)) * T, 1 / 60.f, Far < 30); C->SetActorHiddenInGame(!bIs); for (const auto& W : Covers) if (AActor* O = W.Get()) O->SetActorHiddenInGame(bIs); }
	} else if (ARideCar* const C = Prize.Get()) C->SetActorHiddenInGame(true);
	const auto& F = Hall->Fortune(); if (Is.Fortune.Half <= 0 || Far > 45) return; const double A = F.At(); const FTransform T = FTransform(FRotator(0, 0, FMath::RadiansToDegrees(FMath::Fmod(A, 2 * Ride::Pi)))) * Standing(House->ToWorld({Is.Fortune.X, Is.Fortune.Y, Is.Fortune.Z}), Is.Yaw); for (const auto& W : Big) if (AActor* O = W.Get(); O && !O->GetActorTransform().Equals(T, 1e-4)) O->SetActorTransform(T);
	const int Now = FMath::FloorToInt(A / (2 * Ride::Pi) * Ride::Casino::Fields + .5); if (Now != Pin && F.Runs()) Tell(Ride::Little::Pin, {Is.Fortune.X, Is.Fortune.Y + 1.3, Is.Fortune.Z}, Eye, Right, .8); Pin = Now;
}

bool FRideCasino::Step(Ride::Walker& Who, Ride::WalkInput& In, const std::vector<Ride::Vec>& Others)
{
	if (!House) return false; std::vector<Ride::Vec> Folk = Others; const bool bFeet = Who.Now() == Ride::Doing::Walking; if (bFeet) Folk.push_back(Who.Pos); const bool bClose = House->Far(Who.Pos) < 60; if (bClose) House->Step(Folk, Ride::StepTime); bIn = bFeet && bClose && House->Inside(Who.Pos); Feet = Who.Pos; Feet_ = Folk;
	if (!Sits()) { Purse->Habits.Table.bOn = false; bDesk = false; }
	if (!Seated())
	{
		Near = bFeet && bClose ? House->Near(Who.Pos, Who.Yaw, *Tables, Others) : Ride::Casino::House::Offer(); if (const int M = Near.Table - int(House->Is.Tables.size()); M >= 0 && (Hall->At(size_t(M)).Who || Playing(M))) Near = {}; /* a friend or a guest sits there */ if (const int Of = Near.bBar ? 6 : Near.bCage ? 4 : 2; Near.bCage || Near.bBar || (Near.bFeet && !Near.bOnly)) Chosen = ((Chosen + Pick) % Of + Of) % Of; Pick = 0; if (!In.bUse || !Offers()) return false; In.bUse = false;
		if (Near.bCage) { Cage(Chosen); return false; } if (Near.bBar) { Drink(Chosen); return false; } if (Near.bValet) { AskValet(); return false; }
		if (Near.bFortune) { Ride::Pockets& Has = Purse->Habits.Has; if (Has.WheelDay != Today() && Hall->Turn(Has.Misses, !Has.Owns(Ride::Casino::CarOfDay(Today())))) { Has.WheelDay = Today(); Turned_ = Ride::Casino::CarOfDay(Today()); bGives = !Hall->Fortune().Field && !Has.Owns(Turned_); if (bGives) Has.Cars.push_back(Turned_); /* at once, so that it is kept even if the game stops while the wheel turns */ Has.Misses = Hall->Fortune().Field ? Has.Misses + 1 : 0; Purse->Earn(0); bNote = false; } else if (Ears_) Ears_->Tell(Ride::Little::Beep); return false; } // the day counts from the moment it turns
		if (House->Slot(Near.Table) && !Hall->Sit(size_t(Near.Table) - House->Is.Tables.size())) return false; const bool bFeet_ = Near.bFeet && (Near.bOnly || Chosen % 2 == 0); House->Sit(Who, Near.Table, Near.Chair, bFeet_); bAsked = false; bUp = false; Hands.clear(); if (Ears_ && !bFeet_) Ears_->Tell(Ride::Little::PhoneOut); return true; // cloth on leather
	}
	if (House->OnFeet()) { House->Keep(Who, 0, 0, Ride::StepTime); const bool bMenu = Pages.Open(); In.bUse = In.bJump = In.bDoor = false; if (bMenu) In = Ride::WalkInput(); return false; } // their legs are their own
	House->Keep(Who, Pages.Open() ? 0 : In.TurnBy, Pages.Open() ? 0 : In.LookBy, Ride::StepTime); { Ride::Ledge L; if (Sits() && Slot() < 0 && House->Now() == Ride::Casino::House::Now_::In) { const size_t T = size_t(House->Table()); Ride::Vec Gl, As; if (Felt::LedgeAt(Felts[T]->Kind, House->Chair(), Gl, As)) { L.bOn = true; L.Glass = House->ToWorld(T, Gl); L.Ash = House->ToWorld(T, As); L.Yaw = House->YawOf(T) + Felt::ChairAt(Felts[T]->Kind, House->Chair()).Yaw; } } Purse->Habits.Table = L; bDesk = L.bOn; } return Seated();
}

void FRideCasino::Hear(size_t K, const FVector& Eye, const FVector& Right)
{
	const auto Tell = [&](Ride::Little What, const Ride::Vec& At) { const FVector To = Ride::ToUnreal(House->ToWorld(K, At)) - Eye; const double Far = To.Size() / 100; if (Ears_ && Far < 16) Ears_->Tell(What, FMath::Min(1.2, 1.15 / (.55 + Far * .75)), .8 * FVector::DotProduct(To.GetSafeNormal(), Right)); };
	for (const Heard_& H : Felts[K]->Heard)
	{
		if (H.What == Heard_::Roll) Rolling[K] = 0; else Tell(Ride::Little(uint8(Ride::Little::Deal) + uint8(H.What)), H.At); if (H.What == Heard_::Drop) Rolling[K] = -1;
		if (H.What != Heard_::Tap && Staff.IsValidIndex(int32(K))) { const Ride::Vec D = Felt::DealerAt(Felts[K]->Kind); Staff[int32(K)].Hands.Go({D.X - H.At.X, H.At.Y, D.Z - H.At.Z}); } // the dealer faces the players, so left is right
	}
	Felts[K]->Heard.clear(); if (Rolling[K] >= 0 && Time - Rolling[K] > .1) { Rolling[K] = Time; Tell(Ride::Little::Roll, {Felt::WheelX, Felt::Top, 0}); }
}

void FRideCasino::People(float Seconds, const FVector& Eye)
{
	for (int32 I = 0; I < Staff.Num(); I++)
	{
		FStaff& S = Staff[I]; const double Far = (Ride::ToUnreal(S.At) - Eye).Size() / 100; if (Far > 60) { S.Body.Reset(); continue; } if (Far > 45 && !S.Body) continue; if (Trying == ETry::People) { if (S.Body) S.Body->Show(false); continue; }
		if (!S.Body || S.Body->Soon()) { if (!S.Body) S.Body = MakeUnique<FRidePerson>(); Ride::Self As; As.bGirl = I % 2 == 1; auto& Of = As.Is().Of; Of = {(I * 2 + 3) % 6, (I * 3) % 4, I % 4, I % 3, 3 /* long sleeves */, 0 /* all in black */, 0, 0, 4}; if (!S.Body->Bring(Mine->GetWorld(), As, I) || !*S.Body) continue; } if (!*S.Body) continue;
		S.Body->Show(true); S.Body->Headless(false); S.Hands.Step(double(Seconds)); Ride::Vec At = Ride::FromUnreal(Eye); const bool bMine = S.Table < 0 || (Seated() && House->Table() == S.Table); if (!bMine || Far > 7) At = S.Table < 0 ? S.At + Ride::Vec{-FMath::Sin(S.Yaw) * 3, 1.4, -FMath::Cos(S.Yaw) * 3} : House->ToWorld(size_t(S.Table), {.5 * FMath::Sin(Time * .31 + I), 1.15, .4}); if (S.Hands.Out() > .4 && S.Table >= 0) At = House->ToWorld(size_t(S.Table), {0, .95, 0}); // they look at whoever plays, and at their own hands while they deal
		const double Cs = FMath::Cos(S.Yaw), Sn = FMath::Sin(S.Yaw); const Ride::Vec D = At - S.At; const Ride::Vec Look{D.X * Cs - D.Z * Sn, D.Y, D.X * Sn + D.Z * Cs}; Ride::Poser Pose(*S.Body->Rest()); if (S.Table >= 0 || I == Staff.Num() - 1) S.Hands.Pose(Pose, Time + I * 7, Look); else { Ride::Stand(Pose, Time + I * 7); Ride::LookAt(Pose, Look, .85, 1.1); }
		Ride::Frame3 B; B.At = S.At; B.Right = {Cs, 0, -Sn}; B.Up = {0, 1, 0}; B.Out = {Sn, 0, Cs}; S.Body->Move(Pose, B); { const Speaker Who_ = I < int32(Tables->Count()) && Banter ? Banter->At(size_t(I)) : I == int32(Tables->Count()) ? Speaker::Bar : Speaker::Cash; Lips[size_t(Who_)] = {S.At + Ride::Vec{0, 1.58, 0}, true}; S.Body->Talk(Mouth(Who_, Eye)); }
	}
}

void FRideCasino::Show(Ride::Party* Room, const Ride::Walker& Who, float Seconds, const FVector& Eye, const FVector& Right)
{
	if (!House || !Mine.IsValid()) return; Time += double(Seconds); Tables->Enter(Room); Hall->Enter(Room); /* nothing, if they are there already */ Tables->Tick(double(Seconds)); Hall->Tick(double(Seconds)); Purse->Aside = double(Tables->Mine() + Hall->Mine()); Purse->Habits.Has.Pot = Hall->Pot(); // friends play on while one is far away
	const double Far = House->Far(Ride::FromUnreal(Eye)); Trial(Seconds); Save(Seconds, House->Inside(Ride::FromUnreal(Eye))); Burn(Eye, Far); People(Seconds, Eye); if (Air_) { const Ride::Vec P = House->ToHouse(Ride::FromUnreal(Eye)); const double Out = House->Inside(Ride::FromUnreal(Eye)) ? 0 : FMath::Max(1., P.Z - House->Is.DoorsZ); Air_->Hall(Far > 60 ? 0 : Out <= 0 ? .32 * Aside : (.02 + .15 * House->Slid) / (1 + Out * .35) * Aside); } const int K = Tables->Where(); if (K >= 0 && !Seated()) Tables->Rise(); // put somewhere else in the middle of a hand
	if (const int M = Slot(); M >= 0)
	{
		const bool bIn_ = House->Now() == Ride::Casino::House::Now_::In; if (bIn_) for (const Felt::Hand_ H : Hands) { if (H == Felt::Hand_::Main) { if (Hall->Play(Bet)) { Note.clear(); Tell(Ride::Little::Keys, {House->Is.Machines[size_t(M)].X, 1.3, House->Is.Machines[size_t(M)].Z}, Eye, Right); } else if (Ears_ && !Hall->At(size_t(M)).Runs() && !Hall->Waits()) Ears_->Tell(Ride::Little::Beep); } else if (H == Felt::Hand_::More || H == Felt::Hand_::Less) { Bet = Ride::Casino::BetBy(Bet, H == Felt::Hand_::More ? 1 : -1); if (Ears_) Ears_->Tell(Ride::Little::Tick, .6); } }
		if (bUp || (Hall->Where() < 0 && Hall->Lost())) { Hall->Rise(); House->Rise(); }
	}
	else if (!Seated() && Hall->Where() >= 0) Hall->Rise();
	if (Seated() && Slot() < 0)
	{
		const size_t At = size_t(House->Table()); Felt& F = *Felts[At]; const Ride::Gaze G = House->Eyes(); const Ride::Vec Eyes = House->ToTable(At, G.At), Way = House->ToTable(At, G.At + Ride::Vec{-FMath::Sin(G.Yaw) * FMath::Cos(G.Pitch), FMath::Sin(G.Pitch), -FMath::Cos(G.Yaw) * FMath::Cos(G.Pitch)}) - Eyes; const bool bPlays = House->Now() == Ride::Casino::House::Now_::In && K == int(At);
		if (House->Now() == Ride::Casino::House::Now_::In && K < 0 && !bAsked) { bAsked = true; Pages.Sit(int(At), House->Chair()); Px = .5; Py = .8; } F.Look(*Tables, Eyes, Way);
		if (!Pages.Open()) for (const Felt::Hand_ H : Hands) { if (!bPlays) { if (H == Felt::Hand_::Main || H == Felt::Hand_::Use) bAsked = false; continue; } const Felt::Wants W = F.Do(*Tables, H); if (W != Felt::Wants::Nothing) { Pages.Ask(*Tables, W == Felt::Wants::Dealer); Px = .5; Py = .8; } }
		if ((bUp && !Pages.Open()) || House->Strayed()) { Pages.Close(); if (K >= 0) Tables->Rise(); House->Rise(); }
	}
	Hands.clear(); bUp = false;
	if (Far < 45) for (size_t I = 0; I < Felts.size(); I++)
	{
		Felt& F = *Felts[I]; F.Step(*Tables, double(Seconds)); Hear(I, Eye, Right); if (Far < 25) for (const Thing& T : F.Things) { FMany& M = T.Is == ThingIs::Card ? Cards : T.Is == ThingIs::Chip ? Chips : T.Is == ThingIs::Button ? Buttons : T.Is == ThingIs::Die ? Dice : T.Is == ThingIs::Puck ? Pucks : Balls; M.At.Add(Placed(I, T)); M.Which.Add(float(T.Is == ThingIs::Card ? FMath::Min(T.Face, 52) : T.Face)); }
		if (F.Kind == Game::Roulette && F.Rotor != Turned) { Turned = F.Rotor; for (const auto& A : Rotors) if (AActor* R = A.Get()) R->SetActorTransform(Standing(House->ToWorld(I, {Felt::WheelX, 0, 0}), House->YawOf(I) + F.Rotor)); }
	}
	Fetch(Far); if (Far < 70) { Machines(Far, Eye, Right); Turning(Far, Eye, Right); } ShowFolk(Seconds, Eye, Right, Far); if (Far < 60) Chat(Seconds, Eye, Right);
	if (Far < 25 && Ashtrays.C) for (size_t I = 0; I < Felts.size(); I++) for (int S = 0; S < 6; S++) if (Ride::Vec Gl, As; Felt::LedgeAt(Felts[I]->Kind, S, Gl, As)) { Ashtrays.At.Add(Standing(House->ToWorld(I, As), House->YawOf(I))); Ashtrays.Which.Add(0); }
	Passed = Seconds; for (int32 I = 0; I < LotsAre; I++) Lay(*Lots()[I]);
	if (Slid != House->Slid) { Slid = House->Slid; for (int32 I = 0; I < 2; I++) { const double E = I ? 1 : -1; const FTransform T = Standing(House->ToWorld({E * House->Is.Door * (.5 + .94 * Slid), 0, House->Is.DoorsZ - .07}), House->Is.Yaw + (I ? Ride::Pi : 0)); for (const auto& A : Leaves[I]) if (AActor* L = A.Get()) L->SetActorTransform(T); } } if (House->bSlides) { House->bSlides = false; if (Ears_ && Far < 20) Ears_->Tell(Ride::Little::Slide, .7); }
}

void FRideCasino::Draw(Ride::Sheet& S, bool bPad, double Seconds)
{
	if (!House) return; const bool bShout = Time - Shouted < 7 && !Shout.empty() && (bIn || House->Far(Feet) < 60), bValets = Near.bValet && !Seated(); if (!bIn && !bShout && !bValets) return; State = {}; State.bPad = bPad; const APawn* Me = Cast<APawn>(Mine.Get()); const APlayerController* C = Me ? Cast<APlayerController>(Me->GetController()) : nullptr; int32 Wx = 0, Wy = 0; if (C) C->GetViewportSize(Wx, Wy); if (Wx <= 0 || Wy <= 0) return; FVector Eye; FRotator Way; C->GetPlayerViewPoint(Eye, Way);
	const auto On = [&](const FVector& At, double& X, double& Y) { FVector2D P; if (FVector::DotProduct(At - Eye, Way.Vector()) < 5 || !C->ProjectWorldLocationToScreen(At, P, true)) return false; X = P.X / Wx; Y = P.Y / Wy; return X > -.1 && X < 1.1 && Y > -.1 && Y < 1.1; };
	if (Pages.Open()) { for (const Ride::Press P : Presses) Pages.Take(P); if (bOther || bClick) Pages.Point(Px * S.Wide, Py * S.High, bClick); } Presses.clear(); Pages.Draw(S, *Tables, Seconds); if (Pages.Open()) { const double U = S.High / 100; S.Band({Px * S.Wide, Py * S.High}, 0, 360, .55 * U, .85 * U, {1, 1, 1, .9}); } const bool bPages = Pages.Open(); bClick = bOther = false; if (bPages) return; if (bShout) { State.Shout = Shout; State.ShoutAt = Time - Shouted; } State.Speaker = Speaks; State.Says = Words_; State.SaidAt = Time - Spoke; State.SaidFor = SpokeFor;
	const Ride::Pockets& Has = Purse->Habits.Has; if (Time - Said < 6 && !Note.empty()) { const auto& Is = House->Is; const int M = Slot(); if (bNote || M >= 0) { const FVector W = Ride::ToUnreal(House->ToWorld(bNote ? Ride::Vec{Is.Fortune.X, Is.Fortune.Y, Is.Fortune.Z + .2} : Ride::Vec{Is.Machines[size_t(M)].X, Is.Machines[size_t(M)].Y + 1.53, Is.Machines[size_t(M)].Z})); Ride::FeltState::Word O; if (On(W, O.X, O.Y)) { O.Far = 1; O.Text = Note; O.bMine = O.bGood = true; State.Words.push_back(O); } } }
	if (const int M = Slot(); M >= 0)
	{
		const auto& Is = Hall->At(size_t(M)); State.bSits = true; State.Up = "Get up"; State.Y = .62; State.Stack = Ride::CasinoView::Dollars(int64(Has.Cash)); State.Of = "in cash"; if (House->Now() == Ride::Casino::House::Now_::In) { State.Chip = "Bet " + Ride::CasinoView::Dollars(Bet); if (!Is.Runs() && !Hall->Waits()) State.Main = Has.Cash >= double(Bet) ? "Spin for " + Ride::CasinoView::Dollars(Bet) : "Not enough cash"; State.Left = "Jackpot " + Ride::CasinoView::Dollars(int64(Hall->Pot())) + (Bet < Ride::Casino::PotFrom ? ", from a bet of " + Ride::CasinoView::Dollars(Ride::Casino::PotFrom) : ""); }
	}
	else if (Seated())
	{
		const size_t At = size_t(House->Table()); const Felt& F = *Felts[At]; const bool bPlays = Tables->Where() == int(At) && Tables->Seat() >= 0; State.bSits = true; State.Up = House->OnFeet() ? "Leave the table" : "Get up"; for (const Felt::Label& L : F.Labels(*Tables)) { const FVector W = Ride::ToUnreal(House->ToWorld(At, L.At)); Ride::FeltState::Word O; if (On(W, O.X, O.Y)) { O.Far = (W - Eye).Size() / 100; O.Text = L.Text; O.bMine = L.bMine; O.bGood = L.bGood; State.Words.push_back(O); } }
		if (bPlays) { const Felt::Offer& O = F.Now(); State.Main = O.Main; State.Other = O.Other; State.Use = O.Use; if (!On(Ride::ToUnreal(House->ToWorld(At, O.At)), State.X, State.Y)) State.X = State.Y = .5; State.Stack = Ride::CasinoView::Dollars(Tables->At(At).Seats[size_t(Tables->Seat())].Stack); State.Chip = O.Scroll == "Chip" ? std::string("Chip ") + Ride::CasinoView::Dollars(F.Chip) : O.Scroll; if (const double Left = Tables->At(At).Left; Left >= 1) State.Left = std::to_string(int(Left)) + " s"; }
		else if (House->Now() == Ride::Casino::House::Now_::In) { State.Main = "Buy chips"; State.Y = .55; }
		if (bOrders) { const bool bFree = Card() >= Ride::Casino::Level::Silver; State.Use.clear(); State.Prompt = Order == 7 ? "Say no" : Has.Cash < Costs(Order + 1) ? "Not enough cash" : bFree && Order < 6 ? "Order, on the house" : "Order"; for (int I = 0; I < 6; I++) State.Choices.push_back({std::string(Ride::Beers()[size_t(I)].Name) + " " + Ride::Beers()[size_t(I)].Kind, bFree ? "" : "$" + std::to_string(int(BarPrices[I]))}); State.Choices.push_back({"A pack of cigarettes", "$" + std::to_string(int(Costs(7)))}); State.Choices.push_back({"Nothing, thank you", ""}); State.Chosen = Order; }
		else if (bDesk) { const auto& D = Purse->Habits.There(); if (!(Waits && Waits->Comes())) State.Desk.push_back({bPad ? "D-pad down" : "E", "Call the waiter"}); if (!Has.Beer_.empty() && !(D.bGlass && D.Left <= .02 && Has.Beer_.size() < 2)) State.Desk.push_back({bPad ? "D-pad left" : "1", "Hold to drink"}); if (D.bSmokes || (Has.bLighter && Has.Cigarettes + Has.Joints > 0)) State.Desk.push_back({bPad ? "D-pad right" : "2", "Hold to smoke"}); }
	}
	else if (Near.bCage) { { const auto& T = House->Is.Atm; const Ride::Vec P = House->ToHouse(Feet); State.Prompt = House->Is.bAtm && FMath::Square(P.X - T.X) + FMath::Square(P.Z - T.Z) < 4 ? "Cash machine" : "Cash desk"; } State.Card = CardText(); State.Choices = {{"Take out $500", ""}, {"Take out $5,000", ""}, {"Take out everything", Ride::CasinoView::Dollars(int64(Has.Bank))}, {"Put all your cash in the bank", Ride::CasinoView::Dollars(int64(Has.Cash))}}; State.Chosen = Chosen; }
	else if (Near.bBar) { const bool bFree = Card() >= Ride::Casino::Level::Silver; State.Prompt = int(Has.Beer_.size()) >= Ride::Pockets::Room ? "Your hands are full" : !bFree && Has.Cash < BarPrices[Chosen % 6] ? "Not enough cash" : bFree ? "Order, on the house" : "Order"; for (int I = 0; I < 6; I++) State.Choices.push_back({std::string(Ride::Beers()[size_t(I)].Name) + " " + Ride::Beers()[size_t(I)].Kind, bFree ? "" : "$" + std::to_string(int(BarPrices[I]))}); State.Chosen = Chosen % 6; }
	else if (Near.bValet) { using N = Ride::Casino::Valet::Now_; State.Prompt = Time - ValetSaid < 3.5 ? ValetSays : Valet.Now() == N::Free ? "Give the valet your key" : Valet.Now() == N::Parked ? "Ask for your car" : Valet.Now() == N::Fetches ? "Your car is on its way" : ""; State.bTells = Time - ValetSaid < 3.5 || Valet.Drives(); }
	else if (Near.bGate) State.Prompt = "High-roller room: gold card, " + Ride::CasinoView::Dollars(int64(FMath::Max(0., Ride::Casino::LevelFrom[2] - Has.Played))) + " more in bets", State.bTells = true;
	else if (Near.bFortune) { if (!Hall->Fortune().Runs()) State.Prompt = Has.WheelDay == Today() ? "Come back tomorrow, one turn a day" : std::string("Turn the wheel, once a day. Today's car: ") + Ride::Casino::WinName(uint8_t(Ride::Casino::OnCar + (Ride::Casino::CarOfDay(Today()) == std::string(Ride::Casino::PrizeCars[1])))); }
	else if (House->Slot(Near.Table)) State.Prompt = "Play";
	else if (Near.Table >= 0) { const Ride::Casino::Table& T = Tables->At(size_t(Near.Table)); if (Near.bFeet && !Near.bOnly) { State.Choices = {{"Play standing", ""}, {"Sit down", ""}}; State.Chosen = Chosen % 2; } State.Prompt = std::string(Near.bFeet ? Near.bOnly ? "Play standing, " : "" : "Sit down, ") + Ride::Casino::GameName(Tables->Kind(size_t(Near.Table))) + ", from " + Ride::CasinoView::Dollars(T.Is.Least); }
	Words.Draw(S, State, Seconds);
}
