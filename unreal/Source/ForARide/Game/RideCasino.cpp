#include "Game/RideCasino.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Game/RideStore.h"
#include "Game/RideUnits.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Misc/FileHelper.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"

// The meshes of casino_parts.py: their X is the way ahead (-z of the house), Y right, Z up.
static double YawInUnreal(double Yaw) { return FMath::RadiansToDegrees(FMath::Atan2(-FMath::Cos(Yaw), -FMath::Sin(Yaw))); }
FTransform FRideCasino::Standing(const Ride::Vec& World, double Yaw) const { return FTransform(FRotator(0, YawInUnreal(Yaw), 0), Ride::ToUnreal(World)); }
FTransform FRideCasino::Placed(size_t K, const Thing& T) const
{
	FTransform W = Standing(House->ToWorld(K, T.At), House->YawOf(K) + T.Yaw); constexpr double Half = Felt::CardH * 50;
	if (T.Tilt != 0) W = FTransform(FVector(-Half, 0, 0)) * FTransform(FRotator(-FMath::RadiansToDegrees(T.Tilt), 0, 0)) * FTransform(FVector(Half, 0, 0)) * W; // its far edge stays on the cloth
	if (T.Over != 0) W = FTransform(FRotator(0, 0, 180 * T.Over), FVector(0, 0, .02 * T.Over)) * W; return W;
}

FRideCasino::FMany FRideCasino::Make(const TCHAR* Name, int32 Numbers)
{
	FMany M; UStaticMesh* S = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/World/Casino/SM_Ca%s.SM_Ca%s"), Name, Name), nullptr, LOAD_NoWarn | LOAD_Quiet); AActor* O = Mine.Get(); if (!S || !O) return M; Ready.Add(TStrongObjectPtr<UStaticMesh>(S));
	M.C = NewObject<UInstancedStaticMeshComponent>(O); M.C->SetupAttachment(O->GetRootComponent()); M.C->SetMobility(EComponentMobility::Movable); M.C->SetUsingAbsoluteLocation(true); M.C->SetUsingAbsoluteRotation(true); M.C->SetUsingAbsoluteScale(true); M.C->SetStaticMesh(S); M.C->SetCollisionEnabled(ECollisionEnabled::NoCollision); M.C->NumCustomDataFloats = Numbers; M.C->SetCullDistances(1400, 1800); M.C->RegisterComponent(); M.C->SetWorldTransform(FTransform::Identity); return M;
}
void FRideCasino::Lay(FMany& M)
{
	if (!M.C) { M.At.Reset(); M.Which.Reset(); return; } bool bSame = M.At.Num() == M.Was.Num(); if (!bSame) { M.C->ClearInstances(); if (M.At.Num()) M.C->AddInstances(M.At, false, true); M.WasWhich.Reset(); } else { for (int32 K = 0; bSame && K < M.At.Num(); K++) bSame = M.At[K].Equals(M.Was[K], 1e-4); if (!bSame) M.C->BatchUpdateInstancesTransforms(0, M.At, true, true, true); }
	if (M.C->NumCustomDataFloats) { bool bNew = false; for (int32 K = 0; K < M.Which.Num(); K++) if (!M.WasWhich.IsValidIndex(K) || M.WasWhich[K] != M.Which[K]) { M.C->SetCustomDataValue(K, 0, M.Which[K], false); bNew = true; } if (bNew) M.C->MarkRenderStateDirty(); } // a card says which one it is
	Swap(M.Was, M.At); Swap(M.WasWhich, M.Which); M.At.Reset(); M.Which.Reset();
}

void FRideCasino::Open(AActor* Owner, const FString& Map, FRideStore& Money, TSharedPtr<Ride::StepSound> Ears)
{
	Close(); if (!Map.Equals(TEXT("Highway"), ESearchCase::IgnoreCase)) return; FString Text; if (!FFileHelper::LoadFileToString(Text, *(FPaths::ProjectDir() / TEXT("Data/casino.txt")))) return; auto Plan = Ride::Casino::HousePlan::Read(TCHAR_TO_UTF8(*Text)); if (!Plan) { UE_LOG(LogTemp, Warning, TEXT("Data/casino.txt cannot be read: tools/unreal/casino_lot.py writes it")); return; }
	Mine = Owner; Purse = &Money; Ears_ = Ears; House = std::make_unique<Ride::Casino::House>(*Plan); std::vector<Game> Kinds; for (const auto& T : House->Is.Tables) Kinds.push_back(T.Is);
	struct FDice { FGuid Now; int32 At = 4; }; Tables = std::make_unique<Ride::Casino::Tables>(Kinds, [D = FDice()]() mutable -> uint32_t { if (D.At > 3) { D.Now = FGuid::NewGuid(); D.At = 0; } uint32 N = D.Now[D.At++] ^ uint32(FPlatformTime::Cycles64()) * 2654435769u; N ^= N >> 16; N *= 0x85EBCA6Bu; N ^= N >> 13; N *= 0xC2B2AE35u; return N ^ (N >> 16); }); // from Windows' own source of chance; a few of its bits are always the same, so they are stirred
	Tables->Cash = [this] { return Purse ? Purse->Habits.Has.Cash : 0.; }; Tables->Purse = [this](double Sum) { if (Purse) Purse->Earn(Sum); }; Pages.bOver = true; Rolling.assign(Kinds.size(), -1);
	for (size_t K = 0; K < Kinds.size(); K++) { Felts.push_back(std::make_unique<Felt>(Kinds[K], K)); FStaff S; S.Table = int32(K); S.At = House->ToWorld(K, Felt::DealerAt(Kinds[K])); S.Yaw = House->YawOf(K) + Ride::Pi; Staff.Add(MoveTemp(S)); }
	{ FStaff S; S.At = House->ToWorld({.6, 0, -6.05}); S.Yaw = House->Is.Yaw + Ride::Pi; Staff.Add(MoveTemp(S)); } if (House->Is.CageHalf > 0) { FStaff S; S.At = House->ToWorld({House->Is.CageX, 0, House->Is.CageZ + .72}); S.Yaw = House->Is.Yaw; Staff.Add(MoveTemp(S)); } // behind the bar, and behind the cash desk
	Cards = Make(TEXT("OneCard"), 1); Chips = Make(TEXT("OneChip"), 1); Buttons = Make(TEXT("Button"), 0); Balls = Make(TEXT("Ball"), 0); if (!Cards.C) { UE_LOG(LogTemp, Warning, TEXT("The casino's cards are not there yet: tools/unreal/unreal_casino.py")); }
	for (TActorIterator<AActor> A(Owner->GetWorld()); A; ++A) { for (int32 K = 0; K < 2; K++) if (A->ActorHasTag(FName(*FString::Printf(TEXT("CasinoDoor%d"), K)))) Leaves[K].Add(*A); if (A->ActorHasTag(TEXT("CasinoRotor"))) Rotors.Add(*A); }
}
void FRideCasino::Close()
{
	if (House) House->Off(); Tables.reset(); /* pays back what is still on the tables */ if (Purse) Purse->Aside = 0; Felts.clear(); House.reset(); for (FMany* M : {&Cards, &Chips, &Buttons, &Balls}) { if (M->C) M->C->DestroyComponent(); *M = FMany(); } Staff.Reset(); Leaves[0].Reset(); Leaves[1].Reset(); Rotors.Reset(); Ready.Reset(); Room_ = nullptr; Purse = nullptr; bIn = false; Near = {}; Pages.Close(); Slid = -1; Turned = -99;
}
void FRideCasino::AddReferencedObjects(FReferenceCollector& C) { for (FMany* M : {&Cards, &Chips, &Buttons, &Balls}) C.AddReferencedObject(M->C); }
void FRideCasino::Hook(Ride::Walker& Who)
{
	if (!House) return; const auto Rooms = Who.Rooms; const auto Floors = Who.Floors; Who.Rooms = [this, Rooms](double X, double Z, double Far, std::vector<Ride::Solid>& Out) { if (Rooms) Rooms(X, Z, Far, Out); if (House) House->Walls(X, Z, Far, Out); }; Who.Floors = [this, Floors](double X, double Z, double& H) { return (House && House->Under(X, Z, H)) || (Floors && Floors(X, Z, H)); };
}
void FRideCasino::Off() { if (!House || !House->Seated()) return; if (Tables->Where() >= 0) Tables->Rise(); House->Off(); Pages.Close(); }

void FRideCasino::Read(const APlayerController& P, const Ride::Walker& Who, bool bPhone, bool bBusy)
{
	if (!House) return; const auto Hit = [&P](const FKey& K) { return P.WasInputKeyJustPressed(K); }; const bool bPagesNow = Pages.Open();
	if (!Seated()) { Pick += (Hit(EKeys::MouseScrollDown) || Hit(EKeys::Gamepad_DPad_Down) ? 1 : 0) - (Hit(EKeys::MouseScrollUp) || Hit(EKeys::Gamepad_DPad_Up) ? 1 : 0); return; }
	if (bPagesNow) // how many chips, or what to ask the dealer for: with the mouse, the arrows or a controller
	{
		using Ride::Press; struct FOne { FKey Key; Press Value; }; static const FOne Of[] = {{EKeys::Up, Press::Up}, {EKeys::W, Press::Up}, {EKeys::Gamepad_DPad_Up, Press::Up}, {EKeys::Down, Press::Down}, {EKeys::S, Press::Down}, {EKeys::Gamepad_DPad_Down, Press::Down}, {EKeys::Left, Press::Left}, {EKeys::A, Press::Left}, {EKeys::Gamepad_DPad_Left, Press::Left}, {EKeys::Right, Press::Right}, {EKeys::D, Press::Right}, {EKeys::Gamepad_DPad_Right, Press::Right}, {EKeys::Enter, Press::Accept}, {EKeys::F, Press::Accept}, {EKeys::Gamepad_FaceButton_Bottom, Press::Accept}, {EKeys::BackSpace, Press::Back}, {EKeys::SpaceBar, Press::Back}, {EKeys::RightMouseButton, Press::Back}, {EKeys::Gamepad_FaceButton_Right, Press::Back}}; for (const FOne& O : Of) if (Hit(O.Key)) Presses.push_back(O.Value);
		float Dx = 0, Dy = 0; P.GetInputMouseDelta(Dx, Dy); Px = FMath::Clamp(Px + double(Dx) * .012, 0., 1.); Py = FMath::Clamp(Py - double(Dy) * .021, 0., 1.); bClick = bClick || Hit(EKeys::LeftMouseButton); if (Dx != 0 || Dy != 0) bOther = true; return;
	}
	bUp = bUp || Hit(EKeys::SpaceBar) || Hit(EKeys::Gamepad_FaceButton_Right); if (bPhone) return; using H = Felt::Hand_; if (!bBusy) { if (Hit(EKeys::LeftMouseButton) || Hit(EKeys::Gamepad_RightTrigger)) Hands.push_back(H::Main); if (Hit(EKeys::RightMouseButton) || Hit(EKeys::Gamepad_LeftTrigger)) Hands.push_back(H::Other); }
	if (Hit(EKeys::F) || Hit(EKeys::Gamepad_FaceButton_Left)) Hands.push_back(H::Use); if (Hit(EKeys::MouseScrollUp) || Hit(EKeys::Gamepad_RightShoulder)) Hands.push_back(H::More); if (Hit(EKeys::MouseScrollDown) || Hit(EKeys::Gamepad_LeftShoulder)) Hands.push_back(H::Less);
}

// The cash desk: from the bank into the pocket, and back.
void FRideCasino::Cage(int Which)
{
	Ride::Pockets& Has = Purse->Habits.Has; const double D = Which == 0 ? 500. : Which == 1 ? 5000. : Which == 2 ? FMath::FloorToDouble(Has.Bank) : -FMath::FloorToDouble(Has.Cash); if ((D > 0 && Has.Bank < D) || D == 0) { if (Ears_) Ears_->Tell(Ride::Little::Beep); return; } Has.Bank -= D; Purse->Earn(D); if (Ears_) Ears_->Tell(Ride::Little::Bills);
}

bool FRideCasino::Step(Ride::Walker& Who, Ride::WalkInput& In, const std::vector<Ride::Vec>& Others)
{
	if (!House) return false; std::vector<Ride::Vec> Folk = Others; const bool bFeet = Who.Now() == Ride::Doing::Walking; if (bFeet) Folk.push_back(Who.Pos); const bool bClose = House->Far(Who.Pos) < 60; if (bClose) House->Step(Folk, Ride::StepTime); bIn = bFeet && bClose && House->Inside(Who.Pos);
	if (!Seated())
	{
		Near = bIn ? House->Near(Who.Pos, Who.Yaw, *Tables, Others) : Ride::Casino::House::Offer(); if (Near.bCage && Pick) Chosen = (Chosen + Pick % 4 + 4) % 4; Pick = 0; if (!In.bUse || !Offers()) return false; In.bUse = false;
		if (Near.bCage) { Cage(Chosen); return false; } House->Sit(Who, Near.Table, Near.Chair); bAsked = false; bUp = false; Hands.clear(); if (Ears_) Ears_->Tell(Ride::Little::PhoneOut); return true; // cloth on leather
	}
	House->Keep(Who, Pages.Open() ? 0 : In.TurnBy, Pages.Open() ? 0 : In.LookBy, Ride::StepTime); return Seated();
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
		FStaff& S = Staff[I]; const double Far = (Ride::ToUnreal(S.At) - Eye).Size() / 100; if (Far > 60) { S.Body.Reset(); continue; } if (Far > 45 && !S.Body) continue;
		if (!S.Body) { S.Body = MakeUnique<FRidePerson>(); Ride::Self As; As.bGirl = I % 2 == 1; auto& Of = As.Is().Of; Of = {(I * 2 + 3) % 6, (I * 3) % 4, I % 4, I % 3, 3 /* long sleeves */, 0 /* all in black */, 0, 0, 4}; if (!S.Body->Bring(Mine->GetWorld(), As, I) || !*S.Body) continue; } if (!*S.Body) continue;
		S.Body->Show(true); S.Body->Headless(false); S.Hands.Step(double(Seconds)); Ride::Vec At = Ride::FromUnreal(Eye); const bool bMine = S.Table < 0 || (Seated() && House->Table() == S.Table); if (!bMine || Far > 7) At = S.Table < 0 ? S.At + Ride::Vec{-FMath::Sin(S.Yaw) * 3, 1.4, -FMath::Cos(S.Yaw) * 3} : House->ToWorld(size_t(S.Table), {.5 * FMath::Sin(Time * .31 + I), 1.15, .4}); if (S.Hands.Out() > .4 && S.Table >= 0) At = House->ToWorld(size_t(S.Table), {0, .95, 0}); // they look at whoever plays, and at their own hands while they deal
		const double Cs = FMath::Cos(S.Yaw), Sn = FMath::Sin(S.Yaw); const Ride::Vec D = At - S.At; const Ride::Vec Look{D.X * Cs - D.Z * Sn, D.Y, D.X * Sn + D.Z * Cs}; Ride::Poser Pose(*S.Body->Rest()); if (S.Table >= 0 || I == Staff.Num() - 1) S.Hands.Pose(Pose, Time + I * 7, Look); else { Ride::Stand(Pose, Time + I * 7); Ride::LookAt(Pose, Look, .85, 1.1); }
		Ride::Frame3 B; B.At = S.At; B.Right = {Cs, 0, -Sn}; B.Up = {0, 1, 0}; B.Out = {Sn, 0, Cs}; S.Body->Move(Pose, B);
	}
}

void FRideCasino::Show(Ride::Party* Room, const Ride::Walker& Who, float Seconds, const FVector& Eye, const FVector& Right)
{
	if (!House || !Mine.IsValid()) return; Time += double(Seconds); if (Room != Room_) { Room_ = Room; Tables->Enter(Room); } Tables->Tick(double(Seconds)); Purse->Aside = double(Tables->Mine()); // friends play on while one is far away
	const double Far = House->Far(Ride::FromUnreal(Eye)); People(Seconds, Eye); const int K = Tables->Where(); if (K >= 0 && !Seated()) Tables->Rise(); // put somewhere else in the middle of a hand
	if (Seated())
	{
		const size_t At = size_t(House->Table()); Felt& F = *Felts[At]; const Ride::Gaze G = House->Eyes(); const Ride::Vec Eyes = House->ToTable(At, G.At), Way = House->ToTable(At, G.At + Ride::Vec{-FMath::Sin(G.Yaw) * FMath::Cos(G.Pitch), FMath::Sin(G.Pitch), -FMath::Cos(G.Yaw) * FMath::Cos(G.Pitch)}) - Eyes; const bool bPlays = House->Now() == Ride::Casino::House::Now_::In && K == int(At);
		if (House->Now() == Ride::Casino::House::Now_::In && K < 0 && !bAsked) { bAsked = true; Pages.Sit(int(At), House->Chair()); Px = .5; Py = .8; } F.Look(*Tables, Eyes, Way);
		if (!Pages.Open()) for (const Felt::Hand_ H : Hands) { if (!bPlays) { if (H == Felt::Hand_::Main || H == Felt::Hand_::Use) bAsked = false; continue; } const Felt::Wants W = F.Do(*Tables, H); if (W != Felt::Wants::Nothing) { Pages.Ask(*Tables, W == Felt::Wants::Dealer); Px = .5; Py = .8; } }
		if (bUp && !Pages.Open()) { if (K >= 0) Tables->Rise(); House->Rise(); }
	}
	Hands.clear(); bUp = false;
	if (Far < 45) for (size_t I = 0; I < Felts.size(); I++)
	{
		Felt& F = *Felts[I]; F.Step(*Tables, double(Seconds)); Hear(I, Eye, Right); if (Far < 25) for (const Thing& T : F.Things) { FMany& M = T.Is == ThingIs::Card ? Cards : T.Is == ThingIs::Chip ? Chips : T.Is == ThingIs::Button ? Buttons : Balls; M.At.Add(Placed(I, T)); M.Which.Add(float(T.Is == ThingIs::Card ? FMath::Min(T.Face, 52) : T.Face)); }
		if (F.Kind == Game::Roulette && F.Rotor != Turned) { Turned = F.Rotor; for (const auto& A : Rotors) if (AActor* R = A.Get()) R->SetActorTransform(Standing(House->ToWorld(I, {Felt::WheelX, 0, 0}), House->YawOf(I) + F.Rotor)); }
	}
	for (FMany* M : {&Cards, &Chips, &Buttons, &Balls}) Lay(*M);
	if (Slid != House->Slid) { Slid = House->Slid; for (int32 I = 0; I < 2; I++) { const double E = I ? 1 : -1; const FTransform T = Standing(House->ToWorld({E * House->Is.Door * (.5 + .94 * Slid), 0, House->Is.DoorsZ - .07}), House->Is.Yaw + (I ? Ride::Pi : 0)); for (const auto& A : Leaves[I]) if (AActor* L = A.Get()) L->SetActorTransform(T); } } if (House->bSlides) { House->bSlides = false; if (Ears_ && Far < 20) Ears_->Tell(Ride::Little::Slide, .7); }
}

void FRideCasino::Draw(Ride::Sheet& S, bool bPad, double Seconds)
{
	if (!House || !bIn) return; State = {}; State.bPad = bPad; const APawn* Me = Cast<APawn>(Mine.Get()); const APlayerController* C = Me ? Cast<APlayerController>(Me->GetController()) : nullptr; int32 Wx = 0, Wy = 0; if (C) C->GetViewportSize(Wx, Wy); if (Wx <= 0 || Wy <= 0) return; FVector Eye; FRotator Way; C->GetPlayerViewPoint(Eye, Way);
	const auto On = [&](const FVector& At, double& X, double& Y) { FVector2D P; if (FVector::DotProduct(At - Eye, Way.Vector()) < 5 || !C->ProjectWorldLocationToScreen(At, P, true)) return false; X = P.X / Wx; Y = P.Y / Wy; return X > -.1 && X < 1.1 && Y > -.1 && Y < 1.1; };
	if (Pages.Open()) { for (const Ride::Press P : Presses) Pages.Take(P); if (bOther || bClick) Pages.Point(Px * S.Wide, Py * S.High, bClick); } Presses.clear(); Pages.Draw(S, *Tables, Seconds); if (Pages.Open()) { const double U = S.High / 100; S.Band({Px * S.Wide, Py * S.High}, 0, 360, .55 * U, .85 * U, {1, 1, 1, .9}); } const bool bPages = Pages.Open(); bClick = bOther = false; if (bPages) return;
	if (Seated())
	{
		const size_t At = size_t(House->Table()); const Felt& F = *Felts[At]; const bool bPlays = Tables->Where() == int(At) && Tables->Seat() >= 0; State.bSits = true; State.Up = "Get up"; for (const Felt::Label& L : F.Labels(*Tables)) { const FVector W = Ride::ToUnreal(House->ToWorld(At, L.At)); Ride::FeltState::Word O; if (On(W, O.X, O.Y)) { O.Far = (W - Eye).Size() / 100; O.Text = L.Text; O.bMine = L.bMine; O.bGood = L.bGood; State.Words.push_back(O); } }
		if (bPlays) { const Felt::Offer& O = F.Now(); State.Main = O.Main; State.Other = O.Other; State.Use = O.Use; if (!On(Ride::ToUnreal(House->ToWorld(At, O.At)), State.X, State.Y)) State.X = State.Y = .5; State.Stack = Ride::CasinoView::Short(Tables->At(At).Seats[size_t(Tables->Seat())].Stack); State.Chip = O.Scroll == "Chip" ? std::string("Chip ") + Ride::CasinoView::Short(F.Chip) : O.Scroll; if (const double Left = Tables->At(At).Left; Left >= 1) State.Left = std::to_string(int(Left)) + " s"; }
		else if (House->Now() == Ride::Casino::House::Now_::In) { State.Main = "Buy chips"; State.Y = .55; }
	}
	else if (Near.bCage) { const Ride::Pockets& Has = Purse->Habits.Has; State.Prompt = "Cash desk"; State.Choices = {{"Take out $500", ""}, {"Take out $5,000", ""}, {"Take out everything", Ride::CasinoView::Short(int64(Has.Bank))}, {"Put all your cash in the bank", Ride::CasinoView::Short(int64(Has.Cash))}}; State.Chosen = Chosen; }
	else if (Near.Table >= 0) { const Ride::Casino::Table& T = Tables->At(size_t(Near.Table)); State.Prompt = std::string("Sit down, ") + Ride::Casino::GameName(Tables->Kind(size_t(Near.Table))) + ", from " + Ride::CasinoView::Short(T.Is.Least); }
	Words.Draw(S, State, Seconds);
}
