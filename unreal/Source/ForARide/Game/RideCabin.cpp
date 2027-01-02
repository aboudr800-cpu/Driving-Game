#include "Game/RideCabin.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "Game/RideMood.h"
#include "Game/RidePaint.h"
#include "Game/RideSpeed.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "ImageUtils.h"
#include "Materials/MaterialInstanceDynamic.h"

void FRideCabin::Open(AActor* Owner, UStaticMeshComponent* InBody, UStaticMeshComponent* InGlass, UStaticMeshComponent* InWheel, UStaticMeshComponent* DoorL, UStaticMeshComponent* DoorR) { Of = Owner; Body = InBody; Glass = InGlass; Wheel = InWheel; Door[0] = DoorL; Door[1] = DoorR; }
static TAutoConsoleVariable<int32> Mirrors_(TEXT("Ride.Mirrors"), 45, TEXT("How many pictures a second the mirrors get between them, seen from the seat; 0: none, they reflect what the ray-traced scene holds, as from outside"));
void FRideCabin::Strip() { for (int32 K = 0; K < 3; K++) { if (Back[K]) Back[K]->DestroyComponent(); Back[K] = nullptr; BackT[K] = nullptr; BackAt[K] = -9; } BackHid = -9; for (UStaticMeshComponent* C : Made) if (C) C->DestroyComponent(); for (UPointLightComponent* L : Lamps) if (L) L->DestroyComponent(); Made.Reset(); Lamps.Reset(); Buttons.Reset(); Signs.Reset(); Strips = StarsC = Pane = nullptr; Paddle[0] = Paddle[1] = Arm[0] = Arm[1] = nullptr; for (int32 K = 0; K < 3; K++) { Mirror[K] = nullptr; MirrorM[K] = nullptr; } for (auto& M : LedM) M = nullptr; StarM = ScreenM = DialM = ShiftM = nullptr; if (bRains && Glass) Glass->SetOverlayMaterial(nullptr); bRains = bAimed = bPainted = false; Dials_ = Ride::Dials(); }
void FRideCabin::Close() { Strip(); Body = Glass = Wheel = Door[0] = Door[1] = nullptr; ScreenT = DialT = FaceT = LitT = CoverT = nullptr; CoverOwn = nullptr; RainM = nullptr; Of = nullptr; At = nullptr; }
void FRideCabin::AddReferencedObjects(FReferenceCollector& C)
{
	C.AddReferencedObject(Body); C.AddReferencedObject(Glass); C.AddReferencedObject(Wheel); C.AddReferencedObject(Strips); C.AddReferencedObject(StarsC); C.AddReferencedObject(Pane); C.AddReferencedObject(StarM); C.AddReferencedObject(ScreenM); C.AddReferencedObject(DialM); C.AddReferencedObject(ShiftM); C.AddReferencedObject(RainM); C.AddReferencedObject(ScreenT); C.AddReferencedObject(DialT); C.AddReferencedObject(FaceT); C.AddReferencedObject(LitT); C.AddReferencedObject(CoverT); C.AddReferencedObject(CoverOwn);
	for (int32 K = 0; K < 2; K++) { C.AddReferencedObject(Door[K]); C.AddReferencedObject(Paddle[K]); C.AddReferencedObject(Arm[K]); } for (int32 K = 0; K < 3; K++) { C.AddReferencedObject(Mirror[K]); C.AddReferencedObject(MirrorM[K]); C.AddReferencedObject(Back[K]); C.AddReferencedObject(BackT[K]); } for (auto& M : LedM) C.AddReferencedObject(M); for (auto& M : Made) C.AddReferencedObject(M); for (auto& L : Lamps) C.AddReferencedObject(L); for (FPiece& P : Buttons) { C.AddReferencedObject(P.C); C.AddReferencedObject(P.M); } for (FPiece& P : Signs) { C.AddReferencedObject(P.C); C.AddReferencedObject(P.M); }
}

UStaticMeshComponent* FRideCabin::Make(const FString& Name, USceneComponent* To, const FVector& Where, bool bShadow)
{
	const FString Full = FString::Printf(TEXT("SM_%s_%s"), *From, *Name); UStaticMesh* const M = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Cars/%s/%s.%s"), *From, *Full, *Full), nullptr, LOAD_NoWarn | LOAD_Quiet); if (!M || !To || !Of.IsValid()) return nullptr;
	UStaticMeshComponent* const C = NewObject<UStaticMeshComponent>(Of.Get()); C->SetupAttachment(To); C->SetMobility(EComponentMobility::Movable); C->SetStaticMesh(M); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetCastShadow(bShadow); C->SetRelativeLocation(Where); C->RegisterComponent(); Made.Add(C); return C;
}
// The one of a mesh's materials that has this job, as something whose numbers can be changed. unreal_cars.py puts the job into its name.
UMaterialInstanceDynamic* FRideCabin::Slot(UStaticMeshComponent* C, const TCHAR* Role)
{
	const UStaticMesh* const M = C ? C->GetStaticMesh().Get() : nullptr; if (!M) return nullptr; for (int32 K = 0; K < M->GetStaticMaterials().Num(); K++) if (UMaterialInterface* const Built = M->GetMaterial(K); Built && Built->GetName().Contains(FString(TEXT("_")) + Role)) { UMaterialInstanceDynamic* const I = UMaterialInstanceDynamic::Create(Built, Of.Get()); C->SetMaterial(K, I); return I; } return nullptr;
}

void FRideCabin::Fit(const FString& Folder, const FString& CarId, const Ride::Doors& Doors, bool bWhole)
{
	Strip(); From = Folder; Car = TCHAR_TO_UTF8(*CarId); At = Ride::PlacesOf(Car); if (At) Sat = *At; bWholeOne = bWhole; if (!At || !Body || !Of.IsValid()) return; const auto Hinge = [&Doors](int32 D) { return Doors.Of && D ? On(Doors.Of->Leaf[size_t(D - 1)].Hinge) * 100 : FVector::ZeroVector; }; const auto To = [this](int32 D) -> USceneComponent* { return D ? Door[D - 1].Get() : Body.Get(); };
	// The lines of light, for everybody; the rest of the cabin only for whoever sits in it.
	Strips = Make(TEXT("strips"), Body, FVector::ZeroVector, false); for (int32 K = 0; K < 7; K++) LedM[K] = Slot(Strips, *FString::Printf(TEXT("led__led%d"), K));
	const int32 DriverSide = At->bRight ? 2 : 1; Pane = Make(TEXT("window"), To(Doors.Of ? DriverSide : 0), FVector::ZeroVector, false); for (int32 K = 0; K < 2; K++) { Arm[K] = Make(FString::Printf(TEXT("wiper%d"), K), Body, FVector::ZeroVector, false); if (!Arm[K]) continue; Arm[K]->SetBoundsScale(3); const Ride::WiperArm& W = At->Wipers[size_t(K)]; const UStaticMesh* const M = Arm[K]->GetStaticMesh(); for (int32 S = 0; S < M->GetStaticMaterials().Num(); S++) if (UMaterialInterface* const Built = M->GetMaterial(S)) { UMaterialInstanceDynamic* const I = UMaterialInstanceDynamic::Create(Built, Of.Get()); Arm[K]->SetMaterial(S, I); const auto& Q = At->Curve; I->SetVectorParameterValue(TEXT("Up"), FLinearColor(float(At->GlassUp[0]), float(At->GlassUp[1]), 0, 0)); I->SetVectorParameterValue(TEXT("Pivot"), FLinearColor(float(W.X), float(W.S), float(W.Low), 0)); I->SetVectorParameterValue(TEXT("CurveA"), FLinearColor(float(Q[0]), float(Q[1]), float(Q[2]), float(Q[3]))); I->SetVectorParameterValue(TEXT("CurveB"), FLinearColor(float(Q[4]), float(Q[5]), 0, 0)); } }
	for (int32 K = 0; K < 3; K++) if (const Ride::MirrorAt& M = At->Mirrors[size_t(K)]; M.Size.Length() > 0) { Mirror[K] = Make(FString::Printf(TEXT("mirror%d"), K), To(M.Door), FVector::ZeroVector, false); MirrorM[K] = Slot(Mirror[K], TEXT("mirror__")); } for (int32 K = 0; K < 2; K++) Paddle[K] = Make(FString::Printf(TEXT("paddle%d"), K), Wheel, On(At->Paddles[size_t(K)].Hinge) * 100, true); if (const UStaticMesh* const W = Wheel ? Wheel->GetStaticMesh().Get() : nullptr) ShiftM = Slot(Wheel, TEXT("shift__")); ScreenM = Slot(Body, TEXT("screen__")); DialM = Slot(Body, TEXT("cluster__"));
	for (size_t I = 0; I < At->Keys.size(); I++) // the buttons' own pieces belong to every car of this kind, or it would have holes; their lights only to one's own
	{
		const Ride::CabinKey& B = At->Keys[I]; USceneComponent* Base = To(B.Door); const FVector Rest = On(B.Pivot) * 100 - Hinge(B.Door); if (B.bMoves) if (UStaticMeshComponent* const C = Make(FString::Printf(TEXT("btn%d"), int32(I)), Base, Rest, false)) { FPiece P; P.C = C; P.Key = int32(I); P.Rest = Rest; Buttons.Add(P); if (B.bRides) Base = C; }
		if (B.bSign && bWhole) if (UStaticMeshComponent* const C = Make(FString::Printf(TEXT("sym%d"), int32(I)), Base, B.bRides ? FVector::ZeroVector : -Hinge(B.Door), false)) { FPiece P; P.C = C; P.Key = int32(I); P.M = Slot(C, TEXT("symbol__")); C->SetVisibility(false); Signs.Add(P); }
	}
	if (!bWhole) return; StarsC = Make(TEXT("stars"), Body, FVector::ZeroVector, false); StarM = Slot(StarsC, TEXT("stars__")); if (StarsC) StarsC->SetVisibility(false);
	// What the strips and lamps throw on the cabin: long thin lights without shadows that reach no further than the seats, and three lamps in the roof.
	const auto Light = [this](UPointLightComponent* L, const Ride::Vec& Where, double Reach) { L->SetupAttachment(Body); L->SetMobility(EComponentMobility::Movable); L->SetRelativeLocation(On(Where) * 100); L->SetIntensityUnits(ELightUnits::Candelas); L->SetIntensity(0); L->SetAttenuationRadius(float(Reach)); L->SetCastShadows(false); L->SetVisibility(false); L->SetAffectTranslucentLighting(false); Lamps.Add(L); };
	for (const Ride::LedLine& Q : At->Leds) { UPointLightComponent* const L = NewObject<UPointLightComponent>(Of.Get()); Light(L, (Q.A + Q.B) * .5, 85); const FVector Way = On(Q.B - Q.A) * 100; L->SetSourceLength(float(FMath::Max(1.0, Way.Size()))); L->SetSourceRadius(.4f); if (!Way.IsNearlyZero()) L->SetRelativeRotation(FRotationMatrix::MakeFromZ(Way.GetSafeNormal()).ToQuat()); L->SetSpecularScale(.35f); L->RegisterComponent(); }
	for (int32 K = 0; K < 3; K++) { const Ride::CabinLamp& Q = At->Lamps[size_t(K)]; UPointLightComponent* L; if (K && Q.Edge > .2) { USpotLightComponent* const S = NewObject<USpotLightComponent>(Of.Get()); S->SetOuterConeAngle(float(FMath::RadiansToDegrees(FMath::Acos(Q.Edge)))); S->SetInnerConeAngle(float(FMath::RadiansToDegrees(FMath::Acos(Q.Edge)) * .45)); L = S; } else L = NewObject<UPointLightComponent>(Of.Get()); Light(L, Q.At + Q.To.Unit() * .02, 190); L->SetRelativeRotation(On(Q.To).Rotation()); L->SetSourceRadius(1.5f); L->SetUseTemperature(false); L->SetLightColor(Car == "nascar" ? FLinearColor(1, .05f, .02f) : FLinearColor(1, .745f, .479f)); L->RegisterComponent(); }
}

void FRideCabin::Lights(const FNow& N)
{
	const double Dim = 1 - .84 * N.Dark, Eye = .22 + .78 * Dim, Day = FMath::SmoothStep(.5, 1.0, Dim); if (!N.Glow) { if (Strips) Strips->SetVisibility(false); return; } const Ride::CabinGlow& G = *N.Glow; double Any = 0;
	for (int32 K = 0; K < 7; K++) { const Ride::CabinGlow::Strip& Q = G.Strips[size_t(K)]; const FLinearColor C(float(Q.Tint[0]), float(Q.Tint[1]), float(Q.Tint[2])); Any = FMath::Max(Any, Q.Tube); if (LedM[K]) LedM[K]->SetVectorParameterValue(TEXT("Tint"), C * float(Q.Tube * Eye * N.White)); if (Lamps.Num() < 10) continue; UPointLightComponent* const L = Lamps[K]; const double How = Q.Throw * At->Leds[size_t(K)].Strength * Eye * (1 - .8 * Day); const bool bOn = N.bNear && How > 1e-4; L->SetVisibility(bOn); if (bOn) { const float Top = FMath::Max3(C.R, C.G, C.B); L->SetLightColor(C * (1 / FMath::Max(Top, .001f)), false); L->SetIntensity(float(How * Top * N.White)); } } // white in the picture is the measure: the same light looks many times brighter at night, when the eye opens up
	if (Strips) Strips->SetVisibility(N.bNear && Any > .002); if (Lamps.Num() < 10) return; for (int32 K = 0; K < 3; K++) { const double How = G.Lamps[size_t(K)] * At->Lamps[size_t(K)].Power * Eye * (1 - .5 * Day); UPointLightComponent* const L = Lamps[7 + K]; L->SetVisibility(How > .001); if (How > .001) L->SetIntensity(float(How * N.White)); }
	if (StarsC) { const bool bOn = G.StarsUp > 0 && N.bSeat; StarsC->SetVisibility(bOn); if (bOn && StarM) { StarM->SetScalarParameterValue(TEXT("Bright"), float(5 * G.Stars * Eye * N.White)); StarM->SetScalarParameterValue(TEXT("Up"), float(G.StarsUp)); StarM->SetScalarParameterValue(TEXT("Twinkle"), G.bTwinkle ? 1.f : 0.f); } }
	if (N.Hand) for (const FPiece& P : Signs) { const std::array<double, 3>& S = N.Hand->Keys[size_t(P.Key)].Shine; const double Top = FMath::Max3(S[0], S[1], S[2]); P.C->SetVisibility(N.bSeat && Top > .004); if (P.M && Top > .004) P.M->SetVectorParameterValue(TEXT("Shine"), FLinearColor(float(S[0]), float(S[1]), float(S[2])) * float((.3 + .7 * Dim) * N.White)); }
}

// Rain on the glass in front of the driver's eyes, and what the wipers do to it.
void FRideCabin::Wet(const FNow& N)
{
	if (!N.Wipe) { Theirs.Mode = Ride::WiperMode::Off; Theirs.Step(N.Seconds, N.bNear ? N.Rain : 0, false, N.Speed); } const Ride::Wipers& W = N.Wipe ? *N.Wipe : Theirs; for (int32 K = 0; K < 2; K++) if (Arm[K]) Arm[K]->SetCustomPrimitiveDataFloat(0, float(At->Wipers[size_t(K)].Sweep * W.Reach()));
	const bool bOn = (N.bSeat || N.bNear) && W.Water > .01; if (bOn != bRains) { if (bOn && !RainM) if (UMaterialInterface* const M = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/World/Materials/M_RainGlass.M_RainGlass"), nullptr, LOAD_NoWarn | LOAD_Quiet)) RainM = UMaterialInstanceDynamic::Create(M, Of.Get()); bRains = bOn; UMaterialInterface* const Skin = bOn ? RainM.Get() : nullptr; if (Glass) Glass->SetOverlayMaterial(Skin); if (Pane) Pane->SetOverlayMaterial(Skin); if (RainM) for (int32 K = 0; K < 2; K++) { const Ride::WiperArm& A = At->Wipers[size_t(K)]; RainM->SetVectorParameterValue(K ? TEXT("WipeB") : TEXT("WipeA"), FLinearColor(float(A.X), float(A.S), float(A.Angle), float(A.Sweep))); RainM->SetVectorParameterValue(K ? TEXT("BladeB") : TEXT("BladeA"), FLinearColor(float(A.Miss), float(A.R0), float(A.R1), 0)); } if (RainM) RainM->SetVectorParameterValue(TEXT("Up"), FLinearColor(float(At->GlassUp[0]), float(At->GlassUp[1]), 0, float(At->GlassEnds[1]))); }
	for (UStaticMeshComponent* const C : {Body.Get(), Door[0].Get(), Door[1].Get()}) if (C) { C->SetCustomPrimitiveDataFloat(28, Run); C->SetCustomPrimitiveDataFloat(29, (Fast > .5f ? 2 : 0) + FMath::Clamp(1 - float(W.Water), 0.f, .99f)); } // the drops on the paint (unreal_cars.py): whether they fly back along it, and how dry this car is: one in its garage is, while it rains outside
	if (!bOn) return; Fast = FMath::FInterpConstantTo(Fast, N.Speed > 13 ? 1.f : 0.f, N.Seconds, 1.5f); Run = FMath::Fmod(Run + N.Seconds * (Fast > .5f ? FMath::Min(1.1f, float(N.Speed - 8) * .025f) : -.05f) * (W.Water > .02 ? 1.f : 0.f), 1000.f); // the drops' clock is counted from this sweep, so that its small steps are not lost in large numbers
	const double Zero = FMath::FloorToDouble(W.Drops / 970) * 970; if (!RainM) return; const auto T = [Zero](double V) { return V < -1e5 ? -1e6f : float(V - Zero); }; const APlayerController* const Who = Of->GetWorld()->GetFirstPlayerController(); const bool bFromIn = N.bSeat || (Body && Who && Who->PlayerCameraManager && FVector::Dist(Who->PlayerCameraManager->GetCameraLocation(), Body->GetComponentTransform().TransformPosition(On({0, At->Eye.Y, At->Eye.Z}) * 100)) < 95); /* also beside a friend */ RainM->SetVectorParameterValue(TEXT("Now"), FLinearColor(float(W.At / W.Length), W.bMoves ? 1.f : 0.f, bFromIn ? 0.f : 1.f, 0)); RainM->SetScalarParameterValue(TEXT("Day"), FMath::Lerp(1.f, .1f, FMath::Clamp(RideMood::Dark(), 0.f, 1.f))); /* the sky that shines in the drops */ RainM->SetVectorParameterValue(TEXT("Clock"), FLinearColor(T(W.Began), T(W.Last), T(W.Ended), float(W.Drops - Zero))); RainM->SetVectorParameterValue(TEXT("Is"), FLinearColor(float(W.Water), float(W.Snow), Run, Fast));
}

void FRideCabin::Cover(const std::string& Title, const std::vector<uint8>* File)
{
	if (File && File->size() > 100) { TArray64<uint8> B; B.Append(File->data(), int64(File->size())); CoverOwn = FImageUtils::ImportBufferAsTexture2D(B); bOwnCover = CoverOwn != nullptr; if (bOwnCover) { CoverOf = Title; return; } } else bOwnCover = false;
	if (Title == CoverOf && CoverT && !bOwnCover) return; CoverOf = Title; if (!CoverT) { CoverT = NewObject<UTextureRenderTarget2D>(); CoverT->ClearColor = FLinearColor::Black; CoverT->InitCustomFormat(320, 320, PF_B8G8R8A8, false); } Sheet.Clear(320, 320, 1); Ride::PaintCover(Sheet, Title, 0, 0, 320, 320); Sheet.Finish(); RidePaint(Of.Get(), CoverT, Sheet, [](int32) -> UTexture* { return nullptr; });
}

// The touchscreen and the dials: painted only when something on them has changed, and as fine as they are seen.
void FRideCabin::Pictures(const FNow& N)
{
	static const FName NeedleA[7] = {TEXT("A0"), TEXT("A1"), TEXT("A2"), TEXT("A3"), TEXT("A4"), TEXT("A5"), TEXT("A6")}, NeedleB[7] = {TEXT("B0"), TEXT("B1"), TEXT("B2"), TEXT("B3"), TEXT("B4"), TEXT("B5"), TEXT("B6")};
	const float Bright = float(N.White * (.62 + .23 * FMath::Clamp((.6 - .84 * N.Dark) / .5, 0.0, 1.0))); const auto Look = [this](TObjectPtr<UTextureRenderTarget2D>& T, UMaterialInstanceDynamic* M, double W, double H) { const int32 Wide = FMath::Clamp(FMath::RoundToInt32(W), 64, 3072), High = FMath::Clamp(FMath::RoundToInt32(H), 32, 3072); if (T && (T->SizeX != Wide || T->SizeY != High)) T = nullptr; /* a new one: made another size, the same one stays black on the glass */ if (!T) { T = NewObject<UTextureRenderTarget2D>(); T->ClearColor = FLinearColor::Black; T->InitCustomFormat(uint32(Wide), uint32(High), PF_B8G8R8A8, false); } if (M) M->SetTextureParameterValue(TEXT("Picture"), T); };
	if (N.Dash && ScreenM) { ScreenM->SetScalarParameterValue(TEXT("Bright"), Bright * .55f); /* more washes its colours out */ if (N.Dash->Step(N.Time, TCHAR_TO_UTF8(*N.Clock), TCHAR_TO_UTF8(*N.Half), N.Dark > .55)) { const Ride::ScreenShape& Sh = N.Dash->Shape(); const double Scale = N.Dash->Leaning() ? 1.5 : 1.6 / Sh.Seat * FMath::Max(1.0, N.Mouse); Look(ScreenT, ScreenM, Sh.Wide * Scale, Sh.High * Scale); N.Dash->Paint(Sheet, double(ScreenT->SizeX) / Sh.Wide); UTexture* const Pic = bOwnCover ? static_cast<UTexture*>(CoverOwn.Get()) : CoverT.Get(); RidePaint(Of.Get(), ScreenT, Sheet, [Pic](int32) { return Pic; }); }
		if (const auto& V = N.Dash->Sheet_().Video; V && N.Film && ScreenT) { const Ride::ScreenShape& Sh = N.Dash->Shape(); const double K = N.Dash->Units(), Fine = double(ScreenT->SizeX) / Sh.Wide; Sheet.Clear(ScreenT->SizeX, ScreenT->SizeY, 1); Sheet.Picture(0, (Sh.PadX + V->X * K) * Fine, (Sh.PadY + V->Y * K) * Fine, V->W * K * Fine, V->H * K * Fine, {1, 1, 1, 1}); Sheet.Finish(); UTexture* const Now = N.Film; RidePaint(Of.Get(), ScreenT, Sheet, [Now](int32) { return Now; }); } } // the film goes over what the page has painted, in every picture. Mouse: how many dots the window has for each of a 1080p screen
	if (N.Dials && DialM)
	{
		const bool bPrinted = Ride::Dials::Printed(Car); const Ride::Spot2 Sz = Ride::DialSize(Car); const auto Paint = [&](TObjectPtr<UTextureRenderTarget2D>& T, const TCHAR* As, Ride::Dials::Layer Which, double Fine) { const int32 W = FMath::RoundToInt32(Sz.X * Fine), H = FMath::RoundToInt32(Sz.Y * Fine); if (!T) { T = NewObject<UTextureRenderTarget2D>(); T->ClearColor = FLinearColor::Black; T->InitCustomFormat(uint32(W), uint32(H), PF_B8G8R8A8, false); } else if (T->SizeX != W || T->SizeY != H) T->ResizeTarget(uint32(W), uint32(H)); DialM->SetTextureParameterValue(As, T); Dials_.Paint(Sheet, Car, Fine, Which); Sheet.Finish(); RidePaint(Of.Get(), T, Sheet, [](int32) -> UTexture* { return nullptr; }); };
		DialM->SetScalarParameterValue(TEXT("Bright"), Bright * .85f); const bool bNew = Dials_.Step(Car, *N.Dials, double(N.Seconds)); if (!bPainted && bPrinted) { Paint(FaceT, TEXT("Face"), Ride::Dials::Face_, 1.5); Paint(LitT, TEXT("Lit"), Ride::Dials::Lit_, 1.5); DialM->SetVectorParameterValue(TEXT("Size"), FLinearColor(float(Sz.X), float(Sz.Y), 0, 0)); } if (bNew || !bPainted) Paint(DialT, bPrinted ? TEXT("Live") : TEXT("Picture"), Ride::Dials::Live_, 1); bPainted = true; // the face is painted once
		if (bPrinted) { DialM->SetScalarParameterValue(TEXT("Night"), float(N.White * .5 * FMath::SmoothStep(.12, .6, N.Dark))); for (int32 K = 0; K < 7; K++) { const Ride::Pointer& Q = Dials_.Needles[size_t(K)]; if (Q.Tip <= 0) continue; DialM->SetVectorParameterValue(NeedleA[K], FLinearColor(float(Q.X), float(Q.Y), float(Q.Tail), float(Q.Tip))); DialM->SetVectorParameterValue(NeedleB[K], FLinearColor(float(Q.Angle), float(Q.Wide), float(Q.Hub), 0)); if (!K) DialM->SetVectorParameterValue(TEXT("Paint"), FLinearColor::FromSRGBColor(FColor(uint8(Q.Color >> 16), uint8(Q.Color >> 8), uint8(Q.Color)))); } } if (ShiftM) { bool bFlash = false; Ride::ShiftLit(N.Dials->Rpm, N.Dials->Redline, bFlash); const bool bOn = FMath::Fmod(N.Time, .12) < .07; ShiftM->SetScalarParameterValue(TEXT("Lit"), bFlash ? 0.f : float(Ride::ShiftUp(N.Dials->Rpm, N.Dials->Redline))); ShiftM->SetScalarParameterValue(TEXT("Flash"), bFlash && bOn ? 1.f : 0.f); ShiftM->SetScalarParameterValue(TEXT("Bright"), float(N.White * (2.6 - 1.4 * N.Dark))); } }
}

void FRideCabin::Show(const FNow& N)
{
	if (!At || !Of.IsValid()) return; Lights(N); Wet(N); if (Pane) { Pane->SetRelativeLocation(On({At->Window[0], At->Window[1], 0}) * (100 * N.Window)); Pane->SetVisibility(N.Window < .985); }
	if (N.Hand) for (const FPiece& P : Buttons) { const Ride::CabinHand::Pose Q = N.Hand->PoseOf(P.Key); P.C->SetRelativeLocationAndRotation(P.Rest + On(Q.Shift) * 100, Q.Angle == 0 ? FQuat::Identity : FQuat(On(At->Keys[size_t(P.Key)].Axis).GetSafeNormal(), -Q.Angle)); }
	if (N.Pads) for (int32 K = 0; K < 2; K++) if (Paddle[K]) Paddle[K]->SetRelativeRotation(FQuat(On(At->Paddles[size_t(K)].Up).GetSafeNormal(), -At->Paddles[size_t(K)].Turn * N.Pads->Pull[size_t(K)]));
	if (N.bSeat != bAimed) // the mirrors are set for whoever sits there; from outside they simply look back
	{
		bAimed = N.bSeat; for (int32 K = 0; K < 3; K++) if (MirrorM[K]) { const Ride::MirrorAt& M = At->Mirrors[size_t(K)]; const FVector Mid = On(M.At) * 100 - (M.Door && N.Doors && N.Doors->Of ? On(N.Doors->Of->Leaf[size_t(M.Door - 1)].Hinge) * 100 : FVector::ZeroVector); Ride::MirrorSet S{{0, 0, 1}, 0}; if (bAimed) S = Ride::SetMirror(Sat, K, Sat.Eye); const FVector Way = On(S.N); MirrorM[K]->SetVectorParameterValue(TEXT("N"), FLinearColor(float(Way.X), float(Way.Y), float(Way.Z), 0)); MirrorM[K]->SetVectorParameterValue(TEXT("Mid"), FLinearColor(float(Mid.X), float(Mid.Y), float(Mid.Z), 0)); MirrorM[K]->SetScalarParameterValue(TEXT("Bend"), float(S.Bend)); }
	}
	Behind(N); if (bWholeOne || N.Dials) Pictures(N); // a friend's only while somebody is close enough to read them
}

// Some cars' own place for the eyes is only a hand's width behind the wheel, or low: one sat in the dash. The mirrors were still set for that place, and in the GT2 RS and the 765LT the middle one showed the road just behind the bumper.
FVector FRideCabin::Sit(const FVector& Steering)
{
	if (!At) return Steering + FVector(-42, 0, 25);
	FVector Head = On(At->Eye) * 100; Head.X = FMath::Min(Head.X, Steering.X - 42); Head.Z = FMath::Max(Head.Z, Steering.Z + 23.5); const Ride::Vec Eye = Off(Head / 100);
	if ((Eye - Sat.Eye).Length() > .001) { Sat.Eye = Eye; bAimed = false; for (int32 K = 0; K < 3; K++) { if (Back[K]) Back[K]->DestroyComponent(); Back[K] = nullptr; BackT[K] = nullptr; BackAt[K] = -9; } }
	return Head;
}
// What the mirrors show the driver: the road behind, drawn a second time and small, one mirror a picture and only those in sight. Ray-traced reflections cannot do it: they know the world only roughly and near by, and the car's own cabin stands in the way.
void FRideCabin::Behind(const FNow& N)
{
	const APlayerController* const P = Of->GetWorld()->GetFirstPlayerController(); const int32 Many = Mirrors_.GetValueOnGameThread(); const bool bLive = N.bSeat && bWholeOne && Many > 0 && P && P->PlayerCameraManager; for (int32 K = 0; K < 3; K++) if (MirrorM[K]) MirrorM[K]->SetScalarParameterValue(TEXT("Live"), bLive && BackAt[K] > -1 ? 1.f : 0.f); if (!bLive) { BackHid = -9; return; }
	const FVector Eye = P->PlayerCameraManager->GetCameraLocation(), Ahead = P->PlayerCameraManager->GetCameraRotation().Vector(); int32 Next = -1; const double Half = FMath::Cos(FMath::DegreesToRadians(FMath::Min(89.0, double(P->PlayerCameraManager->GetFOVAngle()) * .5 + 14)));
	for (int32 K = 0; K < 3; K++) if (Mirror[K] && MirrorM[K]) { const bool bSeen = FVector::DotProduct((Mirror[K]->Bounds.Origin - Eye).GetSafeNormal(), Ahead) > Half; if ((bSeen || BackAt[K] < -1) && (Next < 0 || BackAt[K] < BackAt[Next])) Next = K; }
	if (Next < 0 || ++BackWaits < Ride::MirrorEvery(FRideSpeed::Get().Now().Frame, Many)) return; BackWaits = 0; const int32 K = Next; const Ride::MirrorShot S = Ride::ShotOf(Sat, K);
	if (!Back[K])
	{
		UTextureRenderTarget2D* const T = NewObject<UTextureRenderTarget2D>(); T->ClearColor = FLinearColor::Black; T->bAutoGenerateMips = true; T->Filter = TF_Trilinear; T->AddressX = T->AddressY = TA_Clamp; T->InitCustomFormat(uint32(S.Wide), uint32(S.High), PF_FloatRGBA, true); BackT[K] = T; // light as it is, not as a picture of it: the eye's own exposure comes on top of it like on everything else, and the smaller sizes of the picture smooth its edges
		USceneCaptureComponent2D* const C = NewObject<USceneCaptureComponent2D>(Of.Get()); C->SetupAttachment(Mirror[K]); C->bCaptureEveryFrame = C->bCaptureOnMovement = false; C->bAlwaysPersistRenderingState = true; C->CaptureSource = ESceneCaptureSource::SCS_SceneColorHDR; C->TextureTarget = T; C->FOVAngle = float(FMath::RadiansToDegrees(2 * FMath::Atan(S.Across)));
		C->ShowFlags.SetLumenGlobalIllumination(false); C->ShowFlags.SetLumenReflections(false); C->ShowFlags.SetScreenSpaceReflections(false); C->ShowFlags.SetAmbientOcclusion(false); C->ShowFlags.SetContactShadows(false); C->ShowFlags.SetMotionBlur(false); C->ShowFlags.SetBloom(false); C->ShowFlags.SetVolumetricFog(false); C->LODDistanceFactor = 2; C->ShowFlags.SetEyeAdaptation(false);
		FPostProcessSettings& Q = C->PostProcessSettings; Q.bOverride_DynamicGlobalIlluminationMethod = Q.bOverride_ReflectionMethod = true; Q.DynamicGlobalIlluminationMethod = EDynamicGlobalIlluminationMethod::None; Q.ReflectionMethod = EReflectionMethod::None; C->PostProcessBlendWeight = 1;
		const FVector Way = On(S.Way), Up = On(S.Up); const Ride::MirrorAt& M = At->Mirrors[size_t(K)]; const FVector Hinge = M.Door && N.Doors && N.Doors->Of ? On(N.Doors->Of->Leaf[size_t(M.Door - 1)].Hinge) * 100 : FVector::ZeroVector; C->SetRelativeLocationAndRotation(On(S.At) * 100 - Hinge, FRotationMatrix::MakeFromXZ(Way, Up).ToQuat()); C->RegisterComponent(); Back[K] = C; BackHid = -9;
		const auto Tell = [&](const TCHAR* Name, const FVector& V, double Wide) { MirrorM[K]->SetVectorParameterValue(Name, FLinearColor(float(V.X), float(V.Y), float(V.Z), float(Wide))); }; Tell(TEXT("Across"), On(S.Right), S.Across); Tell(TEXT("Upward"), Up, S.Tall); Tell(TEXT("Back"), Way, 0); MirrorM[K]->SetTextureParameterValue(TEXT("Seen"), T);
	}
	if (N.Time - BackHid > 2) // the one in the middle looks through the car, or it would show seats, an engine cover or nothing; the outer ones have the car's own flank along their edge, as in real life
	{
		BackHid = N.Time; for (int32 I = 0; I < 3; I++) if (Back[I]) { Back[I]->ClearHiddenComponents(); if (I == 1) Back[I]->HideActorComponents(Of.Get(), true); else { for (int32 J = 0; J < 3; J++) if (Mirror[J]) Back[I]->HideComponent(Mirror[J]); if (Pane) Back[I]->HideComponent(Pane); if (Glass) Back[I]->HideComponent(Glass); } }
	}
	Back[K]->ShowFlags.SetSkyLighting(N.Covered < .5); Back[K]->CaptureSceneDeferred(); BackAt[K] = N.Time;
}
