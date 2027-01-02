#include "Game/RideScreen.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformProcess.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "UI/RideOverlay.h"

static FString KeptAt() { return FPaths::ProjectSavedDir() / TEXT("Ride.txt"); }
void FRideScreen::Like(Ride::Choices& To, const Ride::Choices& From, int32 Car) { const size_t K = size_t(Car); To.Looks[K] = From.Looks[K]; To.Under[K] = From.Under[K]; To.Bays[K] = From.Bays[K]; To.Cabins[K] = From.Cabins[K]; }
void FRideScreen::Borrow(int32 Car, const std::string& Wears) { Lift(Car, Wears); Kept.Car = Car; }
void FRideScreen::Lift(int32 Car, const std::string& Wears) { const int32 Mine_ = Real(); GiveBack(); Own = Kept; Own->Car = Mine_; Lent = Car; Ride::Choices Theirs; Theirs.Read(Wears); Like(Kept, Theirs, Car); }
void FRideScreen::GiveBack() { if (Own) Like(Kept, *Own, Lent); Own.Reset(); }
void FRideScreen::Save() const { Unsaved = 0; Ride::Choices Now = Mine(); if (Own && Now.Car == Lent) Now.Car = Own->Car; FFileHelper::SaveStringToFile(FString(UTF8_TO_TCHAR(Now.Text().c_str())), *KeptAt()); }

bool FRideScreen::Open(UWorld* World, const Ride::RideMap& Map)
{
	FString Old; const bool bOld = FFileHelper::LoadFileToString(Old, *KeptAt()); if (bOld) Kept.Read(TCHAR_TO_UTF8(*Old)); if (!Old.Contains(TEXT("you.girl "))) { Kept.Me.Anybody(FPlatformTime::Cycles()); Save(); } // the first time
	Menu.Places.clear(); for (const TCHAR* Name : {TEXT("World"), TEXT("Forest"), TEXT("Canyon"), TEXT("Highway"), TEXT("Racepark")}) if (FPackageName::DoesPackageExist(FString(TEXT("/Game/Maps/")) + Name)) Menu.Places.push_back(TCHAR_TO_UTF8(Name)); // only places that have been built
	if (Menu.Places.empty()) Menu.Places.push_back("Forest");
	Menu.Moods = {"Damp", "Evening", "Rain", "Dusk", "Living"}; Atlas = MakeUnique<Ride::MapView>(Map, TCHAR_TO_UTF8(*World->GetMapName().ToLower().Replace(TEXT("uedpie_0_"), TEXT("")))); Roads = MakeUnique<Ride::RoadMap>(Map); Sheet = MakeShared<Ride::Sheet>(); SAssignNew(Overlay, SRideOverlay); Overlay->Sheet = Sheet; Overlay->Load(Ride::PictureNames()); if (UGameViewportClient* V = World->GetGameViewport()) V->AddViewportWidgetContent(Overlay.ToSharedRef(), 10);
	{ FString File; if (!FFileHelper::LoadFileToString(File, *(FPaths::ProjectConfigDir() / TEXT("News.txt")))) FFileHelper::LoadFileToString(File, *(FPaths::ProjectDir() / TEXT("Data/News.txt"))); /* the packed game has it there */ const std::vector<Ride::Update> All = Ride::ReadNews(TCHAR_TO_UTF8(*File)); Fresh.Open(All, Kept.News, bOld); if (!All.empty() && Kept.News != All[0].Id) { Kept.News = All[0].Id; Save(); } } return bOld;
}
// The player's own photographs, newest first, for the frames in their house.
void FRideScreen::Pictures()
{
	TArray<FString> All; IFileManager::Get().FindFiles(All, *(FPaths::ConvertRelativePathToFull(FString(FPlatformProcess::UserDir()) / TEXT("../Pictures/For a Ride")) / TEXT("*.png")), true, false); All.Sort([](const FString& A, const FString& B) { return A > B; }); Menu.Mine.Shots.clear(); for (int32 K = 0; K < FMath::Min(All.Num(), 200); K++) Menu.Mine.Shots.push_back(TCHAR_TO_UTF8(*All[K]));
}
void FRideScreen::Close(UWorld* World) { if (UGameViewportClient* V = World->GetGameViewport(); V && Overlay) V->RemoveViewportWidgetContent(Overlay.ToSharedRef()); Overlay.Reset(); }

// Turning the car by hand on the pages that change it: the right stick, the right mouse button anywhere or the left one where there is nothing to click; triggers or the mouse wheel for closer and further.
void FRideScreen::Looks(const APlayerController& P)
{
	if (!Menu.bFree()) { bDrags = false; Turns.Reset(); return; } Ride::Orbit::Hand H; const auto Axis = [&P](const FKey& K) { return double(P.GetInputAnalogKeyState(K)); }; H.Stick = Ride::Thumb(Axis(EKeys::Gamepad_RightX), Axis(EKeys::Gamepad_RightY)); const auto Pull = [&](const FKey& K) { return FMath::Max(0., (Axis(K) - .08) / .92); }; H.Zoom = Pull(EKeys::Gamepad_RightTriggerAxis) - Pull(EKeys::Gamepad_LeftTriggerAxis);
	float X = 0, Y = 0; const bool bThere = P.GetMousePosition(X, Y); const FVector2D At(X, Y); const double High = FMath::Max(1., Overlay ? double(Overlay->Dots.Y) : 1080.); if (bThere && (P.WasInputKeyJustPressed(EKeys::RightMouseButton) || (P.WasInputKeyJustPressed(EKeys::LeftMouseButton) && !Menu.Over(double(X), double(Y))))) { bDrags = true; DragAt = At; }
	if (bDrags && !P.IsInputKeyDown(EKeys::RightMouseButton) && !P.IsInputKeyDown(EKeys::LeftMouseButton)) bDrags = false; if (bDrags && bThere) { H.Dx = (At.X - DragAt.X) / High * 85; H.Dy = (At.Y - DragAt.Y) / High * 85; DragAt = At; }
	if (bThere && !Rolls(double(X), double(Y))) H.Notches = (P.WasInputKeyJustPressed(EKeys::MouseScrollUp) ? 1 : 0) - (P.WasInputKeyJustPressed(EKeys::MouseScrollDown) ? 1 : 0);
	H.bHome = P.WasInputKeyJustPressed(EKeys::Gamepad_RightThumbstick) || P.WasInputKeyJustPressed(EKeys::MiddleMouseButton); const bool bIn = Menu.bInside(); if (bIn) H.Dy *= -1; else H.Dx *= -1; /* inside the head turns the way the mouse goes; outside one takes hold of the car */ Turns.Step(P.GetWorld()->GetDeltaSeconds(), H, bIn, int(Menu.Where()) + Menu.At * 100, Kept.LookSpeed, Kept.bLookFlip);
}
// Whether the mouse wheel goes through the menu there rather than closer to the car.
bool FRideScreen::Rolls(double X, double Y) const { return !Menu.bFree() || (Menu.At == Ride::Menu::Dyno || Menu.At == Ride::Menu::Suspension ? Menu.Over(X, Y) : !Overlay || Y > double(Overlay->Dots.Y) * .66); }

Ride::Menu::Asks FRideScreen::Keys(const APlayerController& P, const std::vector<Ride::Press>& Wheel)
{
	using Ride::Press; using Asks = Ride::Menu::Asks; const auto Hit = [&P](const FKey& K) { return P.WasInputKeyJustPressed(K); };
	for (const FKey& K : {EKeys::Gamepad_FaceButton_Bottom, EKeys::Gamepad_FaceButton_Right, EKeys::Gamepad_FaceButton_Left, EKeys::Gamepad_FaceButton_Top, EKeys::Gamepad_LeftShoulder, EKeys::Gamepad_RightShoulder, EKeys::Gamepad_LeftTrigger, EKeys::Gamepad_RightTrigger, EKeys::Gamepad_Special_Left, EKeys::Gamepad_Special_Right, EKeys::Gamepad_DPad_Up, EKeys::Gamepad_DPad_Down, EKeys::Gamepad_DPad_Left, EKeys::Gamepad_DPad_Right, EKeys::Gamepad_LeftStick_Up, EKeys::Gamepad_LeftStick_Down, EKeys::Gamepad_LeftStick_Left, EKeys::Gamepad_LeftStick_Right}) if (Hit(K)) bPad = true;
	for (const FKey& K : {EKeys::W, EKeys::A, EKeys::S, EKeys::D, EKeys::Escape, EKeys::Up, EKeys::Down, EKeys::Left, EKeys::Right, EKeys::Enter, EKeys::LeftMouseButton, EKeys::RightMouseButton}) if (Hit(K)) bPad = false; Menu.Pad = bPad ? PadKind : 0; Looks(P);
	if (Hit(EKeys::P) && !Menu.bOpen) { bPhoto = !bPhoto; return Asks::Nothing; }
	if (bPhoto) { if (Hit(EKeys::Escape) || Hit(EKeys::Gamepad_FaceButton_Right)) bPhoto = false; return Asks::Nothing; }
	if (Fresh.bOpen) { if (Hit(EKeys::Enter) || Hit(EKeys::SpaceBar) || Hit(EKeys::Escape) || Hit(EKeys::LeftMouseButton) || Hit(EKeys::Right) || Hit(EKeys::Gamepad_FaceButton_Bottom) || Hit(EKeys::Gamepad_FaceButton_Right)) Fresh.Page(1); else if (Hit(EKeys::Left) || Hit(EKeys::Gamepad_DPad_Left) || Hit(EKeys::Gamepad_LeftStick_Left)) Fresh.Page(-1); return Asks::Nothing; }
	if (Maps() && !Menu.bOpen) // the map takes every key while it is open
	{
		using K_ = Ride::MapView::Key; using A_ = Ride::MapView::Asks; A_ Is = A_::Nothing; const auto Do = [&](K_ K) { const A_ A = Atlas->Take(K); if (A != A_::Nothing) Is = A; }; float X = 0, Y = 0; const bool bOver = P.GetMousePosition(X, Y); bool bShuts = Hit(EKeys::Escape) || Hit(EKeys::Gamepad_FaceButton_Right); for (const auto* L : {&Kept.Hands.Keys, &Kept.Hands.Pad}) for (const std::string& N : (*L)[size_t(Ride::Job::FullMap)]) bShuts = bShuts || Hit(FKey(UTF8_TO_TCHAR(N.c_str())));
		if (bShuts) Do(K_::Back); else if (Hit(EKeys::Enter) || Hit(EKeys::Gamepad_FaceButton_Bottom)) Do(K_::Accept); else if (Hit(EKeys::Equals) || Hit(EKeys::Add)) Do(K_::Closer); else if (Hit(EKeys::Hyphen) || Hit(EKeys::Subtract)) Do(K_::Further); else if (Hit(EKeys::E) || Hit(EKeys::Right) || Hit(EKeys::Gamepad_RightShoulder)) Do(K_::Next); else if (Hit(EKeys::Q) || Hit(EKeys::Left) || Hit(EKeys::Gamepad_LeftShoulder)) Do(K_::Last); else if (Hit(EKeys::SpaceBar) || Hit(EKeys::Gamepad_FaceButton_Top)) Do(K_::Me);
		const double Sx = double(P.GetInputAnalogKeyState(EKeys::Gamepad_LeftX)), Sy = -double(P.GetInputAnalogKeyState(EKeys::Gamepad_LeftY)), In = double(P.GetInputAnalogKeyState(EKeys::Gamepad_RightY)); if (FMath::Abs(Sx) + FMath::Abs(Sy) + FMath::Abs(In) > .15) Atlas->Stick(Sx, Sy, In, double(P.GetWorld()->GetDeltaSeconds())); else if (bOver) { const A_ A = Atlas->Mouse(double(X), double(Y), P.IsInputKeyDown(EKeys::LeftMouseButton), (Hit(EKeys::MouseScrollUp) ? 1 : 0) - (Hit(EKeys::MouseScrollDown) ? 1 : 0)); if (A != A_::Nothing) Is = A; }
		if (Is == A_::Go) if (const auto Goal = Atlas->Goal(); Goal && Travel) { Travel(*Goal); Atlas->Take(K_::Back); } return Asks::Nothing;
	}
	if (Menu.bOpen && Menu.bListens) // the next key or button that is pressed is the one for this job; Escape leaves it as it was
	{
		if (Hit(EKeys::Escape)) { Menu.bListens = false; return Asks::Nothing; } TArray<FKey> All; EKeys::GetAllKeys(All); for (const FKey& K : All) if (!K.IsAxis2D() && !K.IsAxis3D() && (K.IsGamepadKey() || !K.IsAnalog()) && !K.IsTouch() && !K.IsGesture() && K != EKeys::AnyKey && Hit(K)) { const FString Name = K.ToString(); if (!Menu.Caught(TCHAR_TO_UTF8(*(Name.EndsWith(TEXT("Trigger")) ? Name + TEXT("Axis") : Name)), Kept)) return Asks::Nothing; Save(); return Asks::Control; } return Asks::Nothing; // a trigger is read by how far it is pulled
	}
	const bool bToggle = (Hit(EKeys::Escape) && !bLeans) || Hit(EKeys::M) || Hit(EKeys::Gamepad_Special_Right); if (!Menu.bOpen) { if (bToggle) { Menu.Open(); Pictures(); } return Asks::Nothing; }
	Asks Said = Asks::Nothing; const auto Do = [&](Press K) { const Asks A = Menu.Take(K, Kept); if (A != Asks::Nothing) Said = A; };
	if (Menu.bTypes()) // the code of a friend's room, or the number plate: letters are letters now
	{
		const auto Type = [&](char K) { const Asks A = Menu.Type(K, Kept); if (A != Asks::Nothing) Said = A; }; if (Menu.bPlate()) { if (Hit(EKeys::Zero)) Type('0'); if (Hit(EKeys::One)) Type('1'); if (Hit(EKeys::Hyphen) || Hit(EKeys::Subtract)) Type('-'); if (Hit(EKeys::SpaceBar)) Type(' '); static const FKey Pad[] = {EKeys::NumPadZero, EKeys::NumPadOne, EKeys::NumPadTwo, EKeys::NumPadThree, EKeys::NumPadFour, EKeys::NumPadFive, EKeys::NumPadSix, EKeys::NumPadSeven, EKeys::NumPadEight, EKeys::NumPadNine}; for (int32 K = 0; K < 10; K++) if (Hit(Pad[K])) Type(char('0' + K)); if (Hit(EKeys::Left) || Hit(EKeys::Gamepad_DPad_Left) || Hit(EKeys::Gamepad_LeftStick_Left) || Hit(EKeys::MouseScrollUp)) Do(Press::Left); else if (Hit(EKeys::Right) || Hit(EKeys::Gamepad_DPad_Right) || Hit(EKeys::Gamepad_LeftStick_Right) || Hit(EKeys::MouseScrollDown)) Do(Press::Right); }
		for (int32 K = 0; K < 26; K++) { const TCHAR C[] = {TCHAR(TEXT('A') + K), 0}; if (Hit(FKey(C))) Type(char('A' + K)); } static const FKey Digits[] = {EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine}; for (int32 K = 0; K < 8; K++) if (Hit(Digits[K])) Type(char('2' + K)); if (Hit(EKeys::BackSpace)) Type(8); if (!Menu.bPlate()) { if (Hit(EKeys::SpaceBar)) Type(' '); if (Hit(EKeys::Zero)) Type('0'); if (Hit(EKeys::One)) Type('1'); }
		if (Hit(EKeys::Escape) || Hit(EKeys::Gamepad_FaceButton_Right)) Do(Press::Back); else if (Hit(EKeys::Enter) || Hit(EKeys::Gamepad_FaceButton_Bottom)) Do(Press::Accept); else if (Hit(EKeys::Up) || Hit(EKeys::Gamepad_DPad_Up) || Hit(EKeys::Gamepad_LeftStick_Up) || (!Menu.bPlate() && Hit(EKeys::MouseScrollUp))) Do(Press::Up); else if (Hit(EKeys::Down) || Hit(EKeys::Gamepad_DPad_Down) || Hit(EKeys::Gamepad_LeftStick_Down) || (!Menu.bPlate() && Hit(EKeys::MouseScrollDown))) Do(Press::Down); else if (Hit(EKeys::Tab) || Hit(EKeys::Gamepad_RightShoulder)) Do(Press::NextPage); else if (Hit(EKeys::Gamepad_LeftShoulder)) Do(Press::LastPage); else if (float X = 0, Y = 0; Hit(EKeys::LeftMouseButton) && P.GetMousePosition(X, Y)) Said = Menu.Point(X, Y, true, Kept);
		if (Said != Asks::Nothing) Unsaved = .7f; return Said;
	}
	if (P.IsInputKeyDown(EKeys::LeftMouseButton) && !Hit(EKeys::LeftMouseButton)) { float X = 0, Y = 0; if (P.GetMousePosition(X, Y)) if (const Asks A = Menu.Slide(X, Kept); A != Asks::Nothing) return A; } else if (!Hit(EKeys::LeftMouseButton) && Menu.Let()) Unsaved = .7f; // a slider that is pulled along; written down once it is let go
	const bool bCards = Menu.At == Ride::Menu::Drive || Menu.At == Ride::Menu::Cars || Menu.At == Ride::Menu::Garage; float Mx = 0, My = 0; const bool bRolls = !P.GetMousePosition(Mx, My) || this->Rolls(double(Mx), double(My)); const auto Turned = [&](const FKey& K, bool bThere) { return bCards == bThere && bRolls && Hit(K); }; // the mouse wheel goes along the cards, and up and down where there is a list
	if (bToggle || Hit(EKeys::Gamepad_FaceButton_Right)) Do(Press::Back); else if (Hit(EKeys::Enter) || Hit(EKeys::SpaceBar) || Hit(EKeys::Gamepad_FaceButton_Bottom)) Do(Press::Accept);
	else if (Hit(EKeys::F) || Hit(EKeys::Gamepad_FaceButton_Left)) Do(Press::More);
	else if (Hit(EKeys::Q) || Hit(EKeys::Gamepad_LeftShoulder)) Do(Press::LastPage); else if (Hit(EKeys::E) || Hit(EKeys::Gamepad_RightShoulder)) Do(Press::NextPage);
	else if (Hit(EKeys::W) || Hit(EKeys::Up) || Hit(EKeys::Gamepad_DPad_Up) || Hit(EKeys::Gamepad_LeftStick_Up) || Turned(EKeys::MouseScrollUp, false)) Do(Press::Up); else if (Hit(EKeys::S) || Hit(EKeys::Down) || Hit(EKeys::Gamepad_DPad_Down) || Hit(EKeys::Gamepad_LeftStick_Down) || Turned(EKeys::MouseScrollDown, false)) Do(Press::Down);
	else if (Hit(EKeys::A) || Hit(EKeys::Left) || Hit(EKeys::Gamepad_DPad_Left) || Hit(EKeys::Gamepad_LeftStick_Left) || Turned(EKeys::MouseScrollUp, true)) Do(Press::Left); else if (Hit(EKeys::D) || Hit(EKeys::Right) || Hit(EKeys::Gamepad_DPad_Right) || Hit(EKeys::Gamepad_LeftStick_Right) || Turned(EKeys::MouseScrollDown, true)) Do(Press::Right);
	else if (float X = 0, Y = 0; Hit(EKeys::LeftMouseButton) && P.GetMousePosition(X, Y)) Said = Menu.Point(X, Y, true, Kept);
	for (const Press K : Wheel) if (Menu.bOpen) Do(K); // the buttons on the steering wheel
	if (Said != Asks::Nothing) Unsaved = .7f;
	return Said;
}

void FRideScreen::Draw(const Ride::HudState& Now, float Seconds)
{
	if (Unsaved > 0 && (Unsaved -= Seconds) <= 0) Save(); /* once the player has stopped turning things, not at every step */ if (!Overlay) return;
	Sheet->Clear(FMath::Max(1.f, Overlay->Dots.X), FMath::Max(1.f, Overlay->Dots.Y), 1);
	if (Over) Over(*Sheet, bPad);
	if (bPhoto) { Sheet->Finish(); return; }
	Ride::HudState H = Now; H.bPad = bPad; if (Menu.Shown < 1 && !bOnFoot && !(Atlas && Atlas->Shown > 0)) { Sheet->Fade = 1; Hud.Draw(*Sheet, H, Kept, Roads.Get(), Menu.bOpen ? 0.0 : double(Seconds)); if (Menu.Shown > 0) for (Ride::Sheet::Corner& C : Sheet->Corners) C.A = uint8(C.A * (1 - Menu.Shown)); } // the gauge gives way to the menu
	if (Atlas) { Around.bPad = bPad; Around.bMiles = Kept.Measure == Ride::Units::Miles; if (!Maps()) Atlas->Warm(2); if (Maps() || Atlas->Shown > 0) Atlas->Draw(*Sheet, Around, double(Seconds)); } if (Race) Race(*Sheet, bPad); if (!H.Pace.empty()) { Sheet->Fade = 1; const double Size = Sheet->High * .016, W = Ride::Sheet::Width(Ride::Face::Plain, Size, H.Pace); Sheet->Box(Size, Size * .6, W + Size * 1.4, Size * 1.7, Ride::Ink(0x000000).Faded(.55), Size * .3); Sheet->Text(Ride::Face::Plain, Size * 1.7, Size * 1.8, Size, H.Pace, Ride::Ink(0xffffff)); } Menu.Draw(*Sheet, Kept, double(Seconds)); Fresh.Draw(*Sheet, bPad, double(Seconds)); Sheet->Finish();
}
