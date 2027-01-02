#include "Game/RideFoot.h"
#include "Camera/CameraComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/RectLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "CanvasItem.h"
#include "CanvasTypes.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Game/RideUnits.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/StaticMesh.h"
#include "HAL/PlatformProcess.h"
#include "HighResScreenshot.h"
#include "Misc/Paths.h"
#include "RenderUtils.h"
#include "Sound/RideSound.h"
#include "TextureResource.h"
#include "UnrealClient.h"
#include "World/RideForest.h"
#include "World/RideTraffic.h"

static const FPostProcessSettings& LookOf(UWorld* World) { static const FPostProcessSettings None; for (TActorIterator<APostProcessVolume> V(World); V; ++V) if (V->bUnbound) return V->Settings; return None; } // how the weather of the moment is photographed
static FString Str(const std::string& S) { return FString(UTF8_TO_TCHAR(S.c_str())); }

void FRideFoot::Open(AActor* Owner, const Ride::RideMap& Map, URideSound* Ears)
{
	Mine = Owner; Road = &Map; Who = MakeUnique<Ride::Walker>(Map); Ears_ = Ears ? Ears->Steps() : nullptr; for (TActorIterator<ARideForest> F(Owner->GetWorld()); F; ++F) Forest = *F;
	Who->Things = [this](double X, double Z, double Far, std::vector<Ride::Round>& Out) { if (const ARideForest* F = Forest.Get()) F->Trunks(X, Z, Far, Out); }; const bool bForest = Forest.IsValid(); const bool bDry = !Owner->GetWorld()->GetMapName().Contains(TEXT("Forest")); Who->Ground = [bForest, bDry, Lands = &Map.Regions()](double X, double Z) { if (Lands->Any()) return Lands->Wood(X, Z) > .5 ? Ride::Sole::Needles : Ride::Sole::Gravel; return bDry ? Ride::Sole::Gravel : bForest ? Ride::Sole::Needles : Ride::Sole::Dirt; };
	Place = Owner->GetWorld()->GetMapName(); Place.RemoveFromStart(Owner->GetWorld()->StreamingLevelsPrefix); Store.Open(Owner, Place, Ears_); Store.Hook(*Who); Casino.Open(Owner, Place, Store, Ears_, Ears ? Ears->Air() : nullptr, Ears ? Ears->Spoken() : nullptr, Ears ? Ears->Talk() : nullptr); Casino.Hook(*Who);
	Lamp = NewObject<USpotLightComponent>(Owner); Lamp->SetupAttachment(Owner->GetRootComponent()); Lamp->SetUsingAbsoluteLocation(true); Lamp->SetUsingAbsoluteRotation(true); Lamp->SetIntensityUnits(ELightUnits::Lumens); Lamp->SetIntensity(140); Lamp->SetOuterConeAngle(48); Lamp->SetInnerConeAngle(12); Lamp->SetAttenuationRadius(2200); Lamp->SetSourceRadius(.4f); Lamp->SetUseTemperature(true); Lamp->SetTemperature(5600); Lamp->SetVisibility(false); Lamp->RegisterComponent();
	// The phone of tools/unreal/make_phone.py. Without it a flat one is drawn over the picture.
	if (UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Phone/SM_Phone.SM_Phone"), nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		Glass = NewObject<UStaticMeshComponent>(Owner); Glass->SetupAttachment(Owner->GetRootComponent()); Glass->SetUsingAbsoluteLocation(true); Glass->SetUsingAbsoluteRotation(true); Glass->SetStaticMesh(M); Glass->SetCollisionEnabled(ECollisionEnabled::NoCollision); Glass->SetVisibility(false); Glass->bVisibleInRayTracing = false; Glass->RegisterComponent();
		Face = NewObject<UTextureRenderTarget2D>(); Face->ClearColor = FLinearColor::Black; Face->InitCustomFormat(702, 1519, PF_B8G8R8A8, false); if (const int32 Slot = Glass->GetMaterialIndex(TEXT("screen")); Slot != INDEX_NONE) { Shows = Glass->CreateDynamicMaterialInstance(Slot); if (Shows) Shows->SetTextureParameterValue(TEXT("Picture"), Face); }
		Glow = NewObject<URectLightComponent>(Owner); Glow->SetupAttachment(Owner->GetRootComponent()); Glow->SetUsingAbsoluteLocation(true); Glow->SetUsingAbsoluteRotation(true); Glow->SetSourceWidth(6.6f); Glow->SetSourceHeight(14.2f); Glow->SetIntensityUnits(ELightUnits::Lumens); Glow->SetIntensity(.8); Glow->SetAttenuationRadius(170); Glow->SetCastShadows(false); Glow->SetVisibility(false); Glow->RegisterComponent();
	}
}
void FRideFoot::AddReferencedObjects(FReferenceCollector& C) { C.AddReferencedObject(Capture); C.AddReferencedObject(Seen); C.AddReferencedObject(Lamp); C.AddReferencedObject(Glass); C.AddReferencedObject(Face); C.AddReferencedObject(Shows); C.AddReferencedObject(Glow); } // here, where every one of these classes is known in full
void FRideFoot::OpenHomes(AActor* Owner, const FString& Map, Ride::Homes::Estate& Has, URideSound* Ears) { Homes.Open(Owner, Map, Has, Ears ? Ears->Steps() : nullptr); if (Who) Homes.Hook(*Who); }
void FRideFoot::Close() { Homes.Close(); Casino.Close(); /* first: it pays back what is on the tables */ Store.Close(); Who.Reset(); if (Capture) Capture->DestroyComponent(); if (Lamp) Lamp->DestroyComponent(); for (USceneComponent* C : {(USceneComponent*)Glass.Get(), (USceneComponent*)Glow.Get()}) if (C) C->DestroyComponent(); Capture = nullptr; Seen = nullptr; Lamp = nullptr; Glass = nullptr; Face = nullptr; Shows = nullptr; Glow = nullptr; }

void FRideFoot::SetFriends(std::vector<Ride::NearCar> Now)
{
	const int Mine_ = Rides(), At = Who ? Who->InCar() : -1; Friends = std::move(Now); if (Mine_ && Rides() != Mine_) { By.clear(); for (const Ride::NearCar& N : Friends) By.push_back(Ride::ShapeOf(N)); Who->Drop(By); } else if (At > 0 && size_t(At) > Friends.size()) Who->Drop({}); // whoever drove has left the room: out on the road
}
double FRideFoot::FromCar(const Ride::CarPhysics& Car) const { return OnFoot() ? (Who->Eyes(0).At - Car.Pos).Length() : 0; }
Ride::Afoot FRideFoot::Shared() const { Ride::Afoot A; if (!Who) return A; A.X = float(Who->Pos.X); A.Y = float(Who->Pos.Y); A.Z = float(Who->Pos.Z); A.Yaw = float(Who->Yaw); A.Pitch = float(Who->Pitch); A.Body = float(Who->Body); A.Speed = float(Who->Speed); A.Phase = float(FMath::Fmod(Who->Phase, 2.0)); A.Low = float(Who->Low); A.What = Who->Now(); A.Hand = Phone.Hand() ? Phone.Hand() : Store.InHand() ? uint8(2 + Store.InHand()) : uint8(0); if (Casino.Sits()) { A.What = Ride::Doing::AtTable; A.Low = Casino.Dicing() ? 1.f : 0.f; /* at the dice they stand */ } A.Ride = uint8(Who->SeatNr() && Who->InCar() >= 0 ? 1 + Who->InCar() : 0); A.Seat = uint8(Who->SeatNr()); return A; }

std::vector<Ride::NearCar> FRideFoot::Near(const Ride::CarPhysics& Car) const { std::vector<Ride::NearCar> All = {Ride::NearOf(Car, const_cast<Ride::Doors*>(&Doors))}; All.insert(All.end(), Friends.begin(), Friends.end()); return All; }
std::vector<Ride::CarShape> FRideFoot::Cars(const Ride::CarPhysics& Car, const ARideTraffic* Others, double Far) const
{
	std::vector<Ride::CarShape> All; for (const Ride::NearCar& N : Near(Car)) All.push_back(Ride::ShapeOf(N)); const Ride::Vec& At = Who->OnFoot() ? Who->Pos : Car.Pos; if (Others) Others->Around(At, Far, All); return All;
}

void FRideFoot::Read(const APlayerController& P, float Seconds, bool bMenu)
{
	const bool bUsed = In.bUse, bDoored = In.bDoor, bJumped = In.bJump; /* pressed a picture ago, and the driving model has not had a step since: at more than 120 pictures a second a key would be lost now and then */ In = {}; Hand = {}; if (!Who || bMenu) return; const auto Down = [&P](const FKey& K) { return P.IsInputKeyDown(K); }; const auto Hit = [&P](const FKey& K) { return P.WasInputKeyJustPressed(K); };
	Casino.Read(P, *Who, Phone.Up(), Store.Habits.Busy() && !Store.Habits.Table.bOn); Store.Read(P, Phone.Up() || Casino.Menus(), Who->HandsFree()); In.bUse = bUsed || (Who->OnFoot() ? Hit(EKeys::F) || Hit(EKeys::Gamepad_FaceButton_Left) : bLeave); if (!Who->OnFoot()) { Knocks = (Hit(EKeys::LeftBracket) || Hit(EKeys::G) ? 1 : 0) | (Hit(EKeys::RightBracket) ? 2 : 0); return; }
	Homes.Read(P, *Who, bAtCar || Phone.Up() || Casino.Seated() || Store.Habits.Busy()); if (Homes.Takes()) In.bUse = false; if (!Other.empty() && Homes.Also().empty() && !Phone.Up() && (Hit(EKeys::E) || Hit(EKeys::Gamepad_FaceButton_Top))) bOther = true; In.bDoor = bDoored || Hit(EKeys::G) || (!Phone.Up() && Hit(EKeys::Gamepad_DPad_Right));
	const auto Stick = [&P](const FKey& K) { const double V = double(P.GetInputAnalogKeyState(K)); return FMath::Abs(V) < .14 ? 0.0 : FMath::Sign(V) * (FMath::Abs(V) - .14) / .86; };
	In.Along = FMath::Clamp(Stick(EKeys::Gamepad_LeftY) + (Down(EKeys::W) || Down(EKeys::Up) ? 1 : 0) - (Down(EKeys::S) || Down(EKeys::Down) ? 1 : 0), -1.0, 1.0); In.Across = FMath::Clamp(Stick(EKeys::Gamepad_LeftX) + (Down(EKeys::D) || Down(EKeys::Right) ? 1 : 0) - (Down(EKeys::A) || Down(EKeys::Left) ? 1 : 0), -1.0, 1.0);
	float Dx = 0, Dy = 0; P.GetInputMouseDelta(Dx, Dy); const double Fine = Phone.Close() > .5 && !Phone.Selfie() ? FMath::Min(1.0, 24 / Ride::Phone::Lenses()[size_t(Phone.Lens())]) : 1; const double Rx = Stick(EKeys::Gamepad_RightX), Ry = Stick(EKeys::Gamepad_RightY); // with a long lens before the eyes, the hands go slowly
	In.TurnBy = (double(Dx) * .035 + Rx * FMath::Abs(Rx) * 3.2 * double(Seconds)) * Fine; In.LookBy = (double(Dy) * .035 + Ry * FMath::Abs(Ry) * 2.4 * double(Seconds)) * Fine; In.bRun = Down(EKeys::LeftShift) || Down(EKeys::Gamepad_LeftThumbstick); In.bSlow = Down(EKeys::LeftControl) || Phone.Close() > .3; In.bCrouch = Down(EKeys::C) || Down(EKeys::Gamepad_RightThumbstick); In.bJump = bJumped || Hit(EKeys::SpaceBar) || Hit(EKeys::Gamepad_FaceButton_Bottom);
	Hand.bShow = Hit(EKeys::T) || Hit(EKeys::Gamepad_DPad_Up); if (!Phone.Up()) return;
	Hand.bClose = Down(EKeys::RightMouseButton) || double(P.GetInputAnalogKeyState(EKeys::Gamepad_LeftTriggerAxis)) > .4; if (Hit(EKeys::LeftMouseButton) || Hit(EKeys::Gamepad_RightTrigger)) bAsked = true; Hand.bFlip = Hit(EKeys::Q) || Hit(EKeys::Gamepad_LeftShoulder); Hand.bAcross = Hit(EKeys::R) || Hit(EKeys::Gamepad_RightShoulder); Hand.bTimer = Hit(EKeys::Z) || Hit(EKeys::Gamepad_DPad_Left); Hand.bLight = Hit(EKeys::X) || Hit(EKeys::Gamepad_DPad_Down); Hand.Look = Hit(EKeys::E) || Hit(EKeys::Gamepad_DPad_Right) ? 1 : 0; Hand.bPage = Hit(EKeys::B) || Hit(EKeys::Gamepad_FaceButton_Right); Hand.Zoom = Hit(EKeys::MouseScrollUp) ? 1 : Hit(EKeys::MouseScrollDown) ? -1 : 0;
}

void FRideFoot::Step(const Ride::CarPhysics& Car, const ARideTraffic* Others)
{
	if (!Who) return;
	// The doors of the own car, by hand or from the seat: [ the driver's, ] the other one.
	const double Fast = Car.Vel.Length(); for (int32 K = 0; K < 2; K++) if (Knocks & (1 << K)) { const int Side = (Car.S.Eye[0] < 0 ? 0 : 1) ^ K; if (Doors.Wanted(Side)) Doors.Shut(Side); else if (Fast < Ride::Doors::Slow) Doors.Open(Side, true); }
	Knocks = 0; Doors.Step(Ride::StepTime, Fast); if (Ears_) for (const auto& [What, Side] : Doors.Heard) { static constexpr Ride::Little Is[] = {Ride::Little::Handle, Ride::Little::DoorOpens, Ride::Little::DoorSwings, Ride::Little::DoorStops, Ride::Little::DoorShuts, Ride::Little::HandleBack}; Ears_->Tell(Is[size_t(What)]); }
	Doors.Heard.clear(); if (!Who->OnFoot()) Who->Pos = Car.Pos; /* whoever drives is where the car is: a shop gets ready as they come */ const Ride::Gaze Sitting = Casino.Sits() ? Casino.Eyes() : Ride::Gaze(); Store.Chair = Casino.Sits() ? &Sitting : nullptr; if (Store.Step(*Who, In.bUse, Phone.Out(), Others_, bPolice)) In.bUse = false; Casino.CarIs(Car, Friends, Who->OnFoot()); if (Casino.Valeting()) for (int32 K = 0; K < 2; K++) if (Doors.Wanted(K)) Doors.Shut(K); if (Casino.Step(*Who, In, Others_)) { In.bJump = In.bDoor = In.bUse = false; In.Along = In.Across = 0; } /* on a chair of the casino nobody walks; its doors open for friends too while one drives */ if (!Who->OnFoot() && !In.bUse) return; // F in a shop is not F at a car's door
	By = Cars(Car, Others, 9); bAtCar = Who->Offers(Near(Car)) != Ride::Walker::Offer::None; const bool bWas = Who->OnFoot(); if (!Casino.Sits()) Who->Step(In, Near(Car), By); In.bUse = In.bJump = In.bDoor = false; In.TurnBy = In.LookBy = 0; // a press and a turn of the head count once
	// The picture is taken with the phone before the eyes, so the hand brings it up for a moment by itself.
	if (Phone.Paged()) bAsked = false; if (bAsked || (Phone.Countdown() > 0 && Phone.Countdown() < .7)) { Hold = .45; Hand.bClose = true; } else if (Hold > 0) { Hold -= Ride::StepTime; Hand.bClose = true; }
	Hand.bShoot = bAsked && (Phone.bTimer || Phone.Close() > .985); if (Hand.bShoot) bAsked = false;
	if (Phone.Step(Hand, *Who, Sharp, Ride::StepTime)) bTaken = true;
	const bool bClose = Hand.bClose; Hand = {}; Hand.bClose = bClose; if (!Phone.Up()) bAsked = false; if (bWas && !Who->OnFoot()) { Phone = Ride::Phone(); bAsked = false; }
	if (Ears_)
	{
		const double Wet = FMath::Clamp((1 - Road->Slick()) * 3, 0.0, 1.0); for (const Ride::Footfall& F : Who->Heard) Ears_->Tell(F, Wet); if (Phone.bShutterHeard) Ears_->Tell(Ride::Little::Shutter); if (Phone.bTickHeard) Ears_->Tell(Ride::Little::Tick);
	}
	Who->Heard.clear(); Phone.bShutterHeard = Phone.bTickHeard = false;
}

// A lens in numbers becomes Unreal's: field of view, aperture, focus, and the colours of the chosen look on top of those of the weather.
void FRideFoot::Lens(UCameraComponent* Camera, const Ride::Shot& S, const FPostProcessSettings& Base, double Screen) const
{
	const double Shape = Ride::Shapes()[size_t(S.Shape)].Wide, T = FMath::Tan(FMath::DegreesToRadians(Ride::FieldOfView(S.Mm, S.Focus) / 2)), Across = Shape <= 0 ? T : Shape < 1 ? T * Screen : T * FMath::Max(1.0, Screen / Shape); // on a picture that stands upright the long side of the film does too
	const FVector Fwd = Ride::WayToUnreal(Ride::WayOf(S.Yaw, S.Pitch)), At = Ride::ToUnreal(S.At); FRotator R = Fwd.Rotation(); R.Roll = FMath::RadiansToDegrees(S.Roll); Camera->SetWorldLocationAndRotation(At, R); Camera->SetFieldOfView(float(FMath::RadiansToDegrees(2 * FMath::Atan(Across))));
	FPostProcessSettings& P = Camera->PostProcessSettings; const Ride::PhotoLook& L = Ride::Looks()[size_t(S.Look)]; Camera->PostProcessBlendWeight = 1;
	P.bOverride_DepthOfFieldFstop = P.bOverride_DepthOfFieldSensorWidth = P.bOverride_DepthOfFieldFocalDistance = P.bOverride_DepthOfFieldBladeCount = true; P.DepthOfFieldFstop = float(S.F); P.DepthOfFieldSensorWidth = float(36 / S.Crop * FMath::Max(1.0, Across / T)); P.DepthOfFieldFocalDistance = float(S.Focus * 100); P.DepthOfFieldBladeCount = 9;
	P.bOverride_AutoExposureBias = true; P.AutoExposureBias = Base.AutoExposureBias + float(S.Ev); P.bOverride_MotionBlurAmount = true; P.MotionBlurAmount = 0; P.bOverride_VignetteIntensity = true; P.VignetteIntensity = Base.VignetteIntensity * .5f + float(L.Vignette); P.bOverride_FilmGrainIntensity = true; P.FilmGrainIntensity = Base.FilmGrainIntensity + float(L.Grain);
	P.bOverride_ColorSaturation = P.bOverride_ColorContrast = P.bOverride_ColorGain = P.bOverride_ColorOffset = P.bOverride_ColorGainShadows = true; P.ColorSaturation = Base.ColorSaturation; P.ColorSaturation.W *= L.Saturation; P.ColorContrast = Base.ColorContrast; P.ColorContrast.W *= L.Contrast; P.ColorGain = FVector4(1 + .32 * L.Warm, 1 + .04 * L.Warm + L.Tint, 1 - .36 * L.Warm, 1); P.ColorOffset = FVector4(L.Fade * .06, L.Fade * .06, L.Fade * .07, 0); P.ColorGainShadows = Base.ColorGainShadows; P.ColorGainShadows.W *= 1 + L.Lift * 3;
}
void FRideFoot::Plain(UCameraComponent* Camera) { if (bLensOn) { Camera->PostProcessSettings = FPostProcessSettings(); Camera->PostProcessBlendWeight = 0; bLensOn = false; } }

// At four thousand dots across, cut to the shape that was chosen, into Pictures\For a Ride.
void FRideFoot::Take(const Ride::Shot& S, const FString& Car)
{
	UGameViewportClient* V = Mine.IsValid() ? Mine->GetWorld()->GetGameViewport() : nullptr; if (!V || !V->Viewport) return; const FIntPoint Dots = V->Viewport->GetSizeXY(); if (Dots.X < 16 || Dots.Y < 16) return;
	const FString Folder = FPaths::ConvertRelativePathToFull(FString(FPlatformProcess::UserDir()) / TEXT("../Pictures/For a Ride")); IFileManager::Get().MakeDirectory(*Folder, true); const std::string When = TCHAR_TO_UTF8(*FDateTime::Now().ToString(TEXT("%Y-%m-%d %H.%M.%S"))); FString Name; for (int32 K = 1; K < 100; K++) { Name = Str(Ride::PictureName(When, TCHAR_TO_UTF8(*Car), TCHAR_TO_UTF8(*Place), K)) + TEXT(".png"); if (!FPaths::FileExists(Folder / Name)) break; }
	const double Shape = Ride::Shapes()[size_t(S.Shape)].Wide, Screen = double(Dots.X) / Dots.Y; const int32 W = 3840, H = FMath::RoundToInt32(W / Screen); int32 Cw = W, Ch = H; if (Shape > 0) { if (Shape < Screen) Cw = FMath::RoundToInt32(H * Shape); else Ch = FMath::RoundToInt32(W / Shape); }
	FHighResScreenshotConfig& C = GetHighResScreenshotConfig(); C.SetHDRCapture(false); C.bMaskEnabled = false; C.SetFilename(Folder / Name); C.CaptureRegion = Cw == W && Ch == H ? FIntRect(0, 0, 0, 0) : FIntRect((W - Cw) / 2, (H - Ch) / 2, (W + Cw) / 2, (H + Ch) / 2); C.SetResolution(uint32(W), uint32(H), 1.f); if (V->Viewport->TakeHighResScreenShot()) { Saved = Name; SinceSaved = 0; }
}

// The phone where the hand holds it, in front of the eyes, turned as Foot/Camera says.
void FRideFoot::Held(const Ride::Gaze& G, bool bHide)
{
	if (!Glass) return; const bool bShow = Phone.Out() && !bHide; Glass->SetVisibility(bShow); Glow->SetVisibility(bShow && Phone.Raise() > .3); if (!bShow) return;
	const Ride::PhonePose P = Phone.Pose(); const FVector Fwd = Ride::WayToUnreal(Ride::WayOf(G.Yaw, G.Pitch)), Right = Ride::WayToUnreal({FMath::Cos(G.Yaw), 0, -FMath::Sin(G.Yaw)}), Up = FVector::CrossProduct(Fwd, Right); const auto Turned = [&](const Ride::Vec& V) { return Right * V.X + Up * V.Y + Fwd * V.Z; };
	const FVector At = Ride::ToUnreal(G.At) + Turned(P.At) * 100; const FMatrix M(-Turned(P.Out), Turned(P.Right), Turned(P.Up), FVector::ZeroVector); Glass->SetWorldLocationAndRotation(At, M.ToQuat()); Glow->SetWorldLocationAndRotation(At + Turned(P.Out) * .6, FMatrix(Turned(P.Out), -Turned(P.Right), Turned(P.Up), FVector::ZeroVector).ToQuat()); if (Shows) Shows->SetScalarParameterValue(TEXT("Lit"), float(P.Lit));
}

// What its screen shows, laid on the glass triangle for triangle: the same sheet that draws the menu, with the camera's live picture in it. Held sideways, the top of the phone is to the left.
void FRideFoot::Screen_()
{
	if (!Face || !Mine.IsValid()) return; const bool bSide = Phone.Across() > .5; const double W = Face->SizeX, H = Face->SizeY; Small.Clear(bSide ? H : W, bSide ? W : H, 1); Ride::FootView::Face(Small, Says(false, false, nullptr), View.Bumped(), bSide); Small.Finish();
	UCanvas* Canvas = nullptr; FVector2D Size; FDrawToRenderTargetContext Context; UKismetRenderingLibrary::BeginDrawCanvasToRenderTarget(Mine->GetWorld(), Face, Canvas, Size, Context); if (!Canvas) return;
	uint32 From = 0; TArray<FCanvasUVTri> Tris; for (const Ride::Sheet::Run& R : Small.Runs)
	{
		Tris.Reset(); const auto Put = [&](uint32 I, FVector2D& At, FVector2D& Uv, FLinearColor& C) { const Ride::Sheet::Corner& K = Small.Corners[Small.Index[I]]; At = bSide ? FVector2D(W - K.Y, K.X) : FVector2D(K.X, K.Y); Uv = FVector2D(K.U, K.V); C = FLinearColor::FromSRGBColor(FColor(K.R, K.G, K.B, K.A)); };
		for (uint32 I = From; I + 2 < R.End; I += 3) { FCanvasUVTri& T = Tris.AddDefaulted_GetRef(); Put(I, T.V0_Pos, T.V0_UV, T.V0_Color); Put(I + 1, T.V1_Pos, T.V1_UV, T.V1_Color); Put(I + 2, T.V2_Pos, T.V2_UV, T.V2_Color); }
		From = R.End; const FTexture* Of = R.Picture < 0 ? GWhiteTexture : R.Picture == Ride::LivePicture && Seen ? Seen->GetResource() : nullptr; if (!Of || !Tris.Num()) continue;
		FCanvasTriangleItem Item(Tris, Of); Item.BlendMode = R.Picture < 0 ? SE_BLEND_Translucent : SE_BLEND_Opaque; Canvas->DrawItem(Item);
	}
	UKismetRenderingLibrary::EndDrawCanvasToRenderTarget(Mine->GetWorld(), Context);
}

bool FRideFoot::Look(UCameraComponent* Camera, const Ride::CarPhysics& Car, float Seconds)
{
	SinceSaved += double(Seconds); Since += double(Seconds); if (!OnFoot()) { Plain(Camera); if (Lamp) Lamp->SetVisibility(false); if (Glass) { Glass->SetVisibility(false); Glow->SetVisibility(false); } Store.Look(Who ? Who->Eyes() : Ride::Gaze(), nullptr, true, Seconds); return false; }
	Ride::Gaze G = Casino.Sits() ? Casino.Eyes() : Who->Eyes(); G.Pitch += Store.Habits.S.Pitch; const bool bUp = Phone.Up(); const Ride::Shot Now = Phone.Picture(*Who); FPostProcessSettings Base = LookOf(Camera->GetWorld()); Casino.Room(Base); Homes.Shot(Base); double Screen = 16 / 9.0; if (const UGameViewportClient* V = Camera->GetWorld()->GetGameViewport(); V && V->Viewport) { const FIntPoint D = V->Viewport->GetSizeXY(); if (D.Y > 0) Screen = double(D.X) / D.Y; }
	if (bUp) Sharp = Ride::Ahead(*Road, Now.At, Ride::WayOf(Now.Yaw, Now.Pitch), By, {});
	if (Phone.Close() > .5) { Lens(Camera, Now, Base, Screen); bLensOn = true; } // the view goes over into the screen in the middle of the movement
	else { Plain(Camera); FRotator R = Ride::WayToUnreal(Ride::WayOf(G.Yaw, G.Pitch)).Rotation(); R.Roll = FMath::RadiansToDegrees(G.Roll); Camera->SetWorldLocationAndRotation(Ride::ToUnreal(G.At), R); Camera->SetFieldOfView(float(82 - 26 * Phone.Close())); }
	Store.Gait = Shared(); Store.Sideways = Phone.Across() * FMath::Clamp(Phone.Raise(), 0., 1.); Store.bSelf = Phone.Selfie() && Phone.Out(); Held(G, Phone.Close() > .5); { const Ride::PhonePose P = Phone.Pose(); const auto Back = [](const Ride::Vec& V) { return Ride::Vec{V.X, V.Y, -V.Z}; }; const Ride::Frame3 F{Back(P.At), Back(P.Right), Back(P.Up), Back(P.Out)}; Store.Look(G, Phone.Out() ? &F : nullptr, Phone.Close() > .5, Seconds); }
	if (Phone.Close() <= .5) Store.Dazed(Camera);
	if (bTaken) { bTaken = false; Take(Now, Str(Car.S.Name)); }
	if (Lamp) { Lamp->SetVisibility(Phone.Lit()); if (Phone.Lit()) Lamp->SetWorldLocationAndRotation(Ride::ToUnreal(Now.At), Ride::WayToUnreal(Ride::WayOf(Now.Yaw, Now.Pitch)).Rotation()); }
	// The live picture on the phone, thirty times a second and only while it can be seen.
	if (bUp && Phone.Paged()) { if (Since > 1 / 20.) { Since = 0; Screen_(); } } // something to read instead: the world is not drawn a second time
	else if (bUp && Phone.Close() < .5)
	{
		if (!Capture && Mine.IsValid())
		{
			Seen = NewObject<UTextureRenderTarget2D>(); Seen->ClearColor = FLinearColor::Black; Seen->InitCustomFormat(960, 720, PF_B8G8R8A8, false); Capture = NewObject<USceneCaptureComponent2D>(Mine.Get()); Capture->SetupAttachment(Mine->GetRootComponent()); Capture->SetUsingAbsoluteLocation(true); Capture->SetUsingAbsoluteRotation(true); Capture->bCaptureEveryFrame = Capture->bCaptureOnMovement = false; Capture->bAlwaysPersistRenderingState = true; Capture->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR; Capture->TextureTarget = Seen; Capture->RegisterComponent(); if (Glass) Capture->HideComponent(Glass);
		}
		if (Capture && Since > 1 / 30.0)
		{
			Since = 0; const double Shape = Ride::FootView::LiveShape(Phone.Across()); const int32 W = Shape > 1 ? 960 : 720, H = Shape > 1 ? 720 : 960; if (Seen->SizeX != W) Seen->ResizeTarget(uint32(W), uint32(H)); const double T = FMath::Tan(FMath::DegreesToRadians(Ride::FieldOfView(Now.Mm, Now.Focus) / 2)) * (Shape < 1 ? Shape : 1);
			Capture->SetWorldLocationAndRotation(Ride::ToUnreal(Now.At), Ride::WayToUnreal(Ride::WayOf(Now.Yaw, Now.Pitch)).Rotation()); Capture->FOVAngle = float(FMath::RadiansToDegrees(2 * FMath::Atan(T))); Capture->PostProcessSettings = Base; Capture->PostProcessSettings.AutoExposureBias += float(Ride::Trial[17]); Seen->TargetGamma = float(Ride::Trial[16]); Capture->PostProcessBlendWeight = 1; Capture->CaptureScene(); Screen_();
		}
	}
	return true;
}

void FRideFoot::Photo(const APlayerController& P, UCameraComponent* Camera, const Ride::CarPhysics& Car, const ARideTraffic* Others, float Seconds, bool bFirst)
{
	SinceSaved += double(Seconds); if (!Who) return; const std::vector<Ride::CarShape> All = Cars(Car, Others, 60); if (bFirst) { const Ride::Vec Eye = Ride::FromUnreal(Camera->GetComponentLocation()), F = Ride::FromUnreal(Camera->GetForwardVector() * 100); Big.Open(Eye, FMath::Atan2(-F.X, -F.Z), FMath::Asin(FMath::Clamp(F.Y, -1.0, 1.0)), double(Camera->FieldOfView), Car.Pos + Ride::Vec{0, .1, 0}); bPanel = true; bRound = false; }
	const auto Down = [&P](const FKey& K) { return P.IsInputKeyDown(K) ? 1.0 : 0.0; }; const auto Hit = [&P](const FKey& K) { return P.WasInputKeyJustPressed(K); }; const auto Stick = [&P](const FKey& K) { const double V = double(P.GetInputAnalogKeyState(K)); return FMath::Abs(V) < .14 ? 0.0 : V; }; Ride::CameraInput C; float Dx = 0, Dy = 0; P.GetInputMouseDelta(Dx, Dy);
	C.Along = Down(EKeys::W) - Down(EKeys::S) + Stick(EKeys::Gamepad_LeftY); C.Across = Down(EKeys::D) - Down(EKeys::A) + Stick(EKeys::Gamepad_LeftX); C.Rise = Down(EKeys::E) - Down(EKeys::Q) + Stick(EKeys::Gamepad_RightTriggerAxis) - Stick(EKeys::Gamepad_LeftTriggerAxis); C.TurnBy = double(Dx) * .03 + Stick(EKeys::Gamepad_RightX) * 1.6 * double(Seconds); C.LookBy = double(Dy) * .03 + Stick(EKeys::Gamepad_RightY) * 1.2 * double(Seconds); C.Zoom = Hit(EKeys::MouseScrollUp) ? 5 : Hit(EKeys::MouseScrollDown) ? -5 : 0; C.bFast = Down(EKeys::LeftShift) > 0; if (Hit(EKeys::O) || Hit(EKeys::Gamepad_LeftThumbstick)) bRound = !bRound; C.bRound = bRound;
	const int32 Row = (Hit(EKeys::Down) || Hit(EKeys::Gamepad_DPad_Down) ? 1 : 0) - (Hit(EKeys::Up) || Hit(EKeys::Gamepad_DPad_Up) ? 1 : 0), Many = int32(Ride::Dial::Count); Big.On = Ride::Dial((int32(Big.On) + Row + Many) % Many); if (Hit(EKeys::Right) || Hit(EKeys::Gamepad_DPad_Right)) Big.Turn(1); if (Hit(EKeys::Left) || Hit(EKeys::Gamepad_DPad_Left)) Big.Turn(-1); if (Hit(EKeys::H) || Hit(EKeys::Gamepad_FaceButton_Top)) bPanel = !bPanel;
	std::vector<Ride::Vec> Faces; Big.Step(C, *Road, All, Faces, FMath::Min(double(Seconds), .05)); double Screen = 16 / 9.0; if (const UGameViewportClient* V = Camera->GetWorld()->GetGameViewport(); V && V->Viewport) { const FIntPoint D = V->Viewport->GetSizeXY(); if (D.Y > 0) Screen = double(D.X) / D.Y; }
	const Ride::Shot S = Big.Picture(); Lens(Camera, S, LookOf(Camera->GetWorld()), Screen); bLensOn = true; if (Hit(EKeys::Enter) || Hit(EKeys::LeftMouseButton) || Hit(EKeys::Gamepad_FaceButton_Bottom)) { if (Ears_) Ears_->Tell(Ride::Little::Shutter); Take(S, Str(Car.S.Name)); }
}

void FRideFoot::Draw(Ride::Sheet& S, const Ride::CarPhysics& Car, bool bPhoto, bool bPad, float Seconds)
{
	if (Who) { View.bSolid = Glass != nullptr; View.Draw(S, Says(bPhoto, bPad, &Car), double(Seconds)); if (!bPhoto) Casino.Draw(S, bPad, double(Seconds)); }
}

Ride::FootState FRideFoot::Says(bool bPhoto, bool bPad, const Ride::CarPhysics* Car) const
{
	Ride::FootState F; F.bPad = bPad; F.Key = bPad ? "X" : "F"; if (Car && !bPhoto && !Phone.Out() && Who->OnFoot() && !Casino.Seated() && !Casino.Offers()) switch (Who->Offers(Near(*Car))) { case Ride::Walker::Offer::GetIn: F.Prompt = "Get in"; break; case Ride::Walker::Offer::RideAlong: F.Prompt = "Ride along"; break; case Ride::Walker::Offer::GetOut: F.Prompt = "Get out"; break; default: break; }
	if (F.Prompt.empty() && !bPhoto) { F.Prompt = Homes.Says(); } if (!bPhoto && !Phone.Up() && Who->OnFoot()) { F.Also = Homes.Also(); if (F.Also.empty()) F.Also = Other; F.AlsoKey = bPad ? "Y" : "E"; if (F.Also.empty() && Who->Riding()) for (const Ride::NearCar& N : Friends) if (N.Id == Rides() && N.Seats() > 2) { F.Also = "Change seats"; F.AlsoKey = bPad ? "A" : "Space"; } } if (!bPhoto && !Phone.Out() && Who->OnFoot()) Store.Says(F); if (!F.Choices.empty()) F.Key = bPad ? "X" : "F";
	F.Clock = !Hour.empty() ? Hour : std::string(TCHAR_TO_UTF8(*FDateTime::Now().ToString(TEXT("%H:%M")))); F.Place = !Forecast.empty() && FMath::Fmod(FPlatformTime::Seconds(), 8.) > 4 ? Forecast : std::string(TCHAR_TO_UTF8(*Place)); /* the phone names the place and the weather to come, by turns */ F.bLive = Seen != nullptr; F.Held = Who->OnFoot() ? &Phone : nullptr; F.Big = bPhoto ? &Big : nullptr; F.bPanel = bPanel; F.Sharp = Sharp; F.Saved = TCHAR_TO_UTF8(*Saved); F.SinceSaved = SinceSaved; { const Ride::Pockets& Has = Store.Habits.Has; F.bCasino = Casino.Indoors() || Has.Played > 0; if (Phone.Paged()) F.Casino = Ride::PageOf(Has.Played, Has.Tally); } return F;
}
