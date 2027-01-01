#include "World/RidePolice.h"
#include "Game/RideMood.h"
#include "Camera/CameraComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Game/RideUnits.h"
#include "Materials/MaterialInterface.h"
#include "Sound/RideSound.h"
#include "World/RideLamps.h"
#include "World/RideTraffic.h"

static const TCHAR* NameOf(Ride::PoliceKind K) { return K == Ride::PoliceKind::Viper ? TEXT("viper") : K == Ride::PoliceKind::Charger ? TEXT("charger") : TEXT("explorer"); }
static const char* VoiceOf(Ride::PoliceKind K) { return K == Ride::PoliceKind::Viper ? "viper" : K == Ride::PoliceKind::Charger ? "trackhawk" : "explorer"; } // the Charger has the Trackhawk's engine, as in life
static const char* LevelName(int32 N) { static const char* const L[] = {"off", "easy", "medium", "hard"}; return L[FMath::Clamp(N, 0, 3)]; }

ARidePolice::ARidePolice() { RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root")); RootComponent->SetMobility(EComponentMobility::Movable); Roar = CreateDefaultSubobject<URideSound>(TEXT("Roar")); }
void ARidePolice::Open(const Ride::RideMap& Map, ARideTraffic* Others, Ride::CarPhysics& Mine, int32 At) { Level = At; Ride::Traffic* const T = Others ? Others->People() : nullptr; if (!T) { UE_LOG(LogTemp, Warning, TEXT("No police: they need the traffic (tools/unreal/unreal_traffic.py)")); return; } Rules = std::make_unique<Ride::Patrol>(Map, *T, Mine, LevelName(Level)); }
void ARidePolice::SetLevel(int32 To) { if (Rules && To != Level) Rules->SetLevel(LevelName(To)); Level = To; }

// A car for this one: one that stands idle, or a new one.
ARidePolice::FLook& ARidePolice::LookFor(const Ride::PoliceUnit& U)
{
	for (FLook& L : Looks) if (L.Id == U.Id) return L; for (FLook& L : Looks) if (L.Id < 0 && L.Kind == U.Kind) { L.Id = U.Id; L.Root->SetVisibility(true, true); return L; }
	FLook& L = Looks.AddDefaulted_GetRef(); L.Id = U.Id; L.Kind = U.Kind; const FString Of = NameOf(U.Kind);
	const auto Add = [this, &L](USceneComponent* C) { C->SetMobility(EComponentMobility::Movable); C->SetupAttachment(L.Root ? L.Root : RootComponent.Get()); C->RegisterComponent(); Kept.Add(C); }; L.Root = NewObject<USceneComponent>(this); { USceneComponent* const R = L.Root; L.Root = nullptr; Add(R); L.Root = R; }
	const auto Part = [&](const TCHAR* Name) { UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this); const FString Is = FString::Printf(TEXT("SM_%s_%s"), *Of, Name); if (UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Cars/%s/%s.%s"), *Of, *Is, *Is), nullptr, LOAD_NoWarn | LOAD_Quiet)) C->SetStaticMesh(M); else UE_LOG(LogTemp, Warning, TEXT("%s is missing: node tools/unreal/prepare.mjs --again cars, then unreal_cars.py viper charger explorer"), *Is); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); Add(C); return C; };
	L.Body = Part(TEXT("body")); L.Glass = Part(TEXT("glass")); static const TCHAR* const Corner[] = {TEXT("FL"), TEXT("FR"), TEXT("RL"), TEXT("RR")}; for (int32 I = 0; I < 4; I++) { L.Wheels[I] = Part(*(FString(TEXT("wheel_")) + Corner[I])); L.Calipers[I] = Part(*(FString(TEXT("caliper_")) + Corner[I])); } { TArray<UStaticMeshComponent*> All; for (UStaticMeshComponent* W : L.Wheels) All.Add(W); L.Spin.Hang(this, All); for (int32 I = 0; I < 4; I++) L.Spin.Wear(Of, I); }
	// Every module of the bar is a small plate of six lenses (M_PoliceLed), as bright as its three numbers say.
	L.Leds = NewObject<UInstancedStaticMeshComponent>(this); L.Leds->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"))); if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/World/Materials/M_PoliceLed.M_PoliceLed"), nullptr, LOAD_NoWarn | LOAD_Quiet)) L.Leds->SetMaterial(0, M); L.Leds->SetNumCustomDataFloats(3); L.Leds->SetCastShadow(false); L.Leds->SetCollisionEnabled(ECollisionEnabled::NoCollision); Add(L.Leds);
	TArray<FTransform> At; for (const Ride::Led& D : Ride::LedsOf(U.Kind)) { const FVector N = FVector(-D.Nz, D.Nx, 0).GetSafeNormal(), Along(N.Y, -N.X, 0); At.Emplace(FRotationMatrix::MakeFromZX(N, Along).ToQuat(), FVector(-D.Z, D.X, D.Y) * 100 + N * .15, FVector(.094 * D.W, .046 * D.H, 1)); } L.Leds->AddInstances(At, false, false); // the engine's plane is a metre wide
	const auto Lit = [&](auto* C, float Reach) { C->SetIntensityUnits(ELightUnits::Candelas); C->SetIntensity(0); C->SetAttenuationRadius(Reach); C->SetCastShadows(false); Add(C); C->SetVisibility(false); return C; };
	for (int32 I = 0; I < 2; I++)
	{
		const double S = I ? 1 : -1; FVector Lamp(200, S * 68, 70); if (const UStaticMesh* M = L.Body->GetStaticMesh()) if (const UStaticMeshSocket* K = M->FindSocket(I ? TEXT("LampR") : TEXT("LampL"))) Lamp = K->RelativeLocation; L.Beams[I] = Lit(NewObject<USpotLightComponent>(this), 7000); L.Beams[I]->SetInnerConeAngle(8); L.Beams[I]->SetOuterConeAngle(28); L.Beams[I]->SetUseTemperature(true); L.Beams[I]->SetTemperature(5600); L.Beams[I]->SetSourceRadius(5); L.Beams[I]->SetVolumetricScatteringIntensity(.13f); RideBeam(L.Beams[I], 22000); L.Beams[I]->SetRelativeLocationAndRotation(Lamp + FVector(12, 0, 0), FRotator(0, 0, 0));
		double Top = 0; for (const Ride::Led& D : Ride::LedsOf(U.Kind)) Top = FMath::Max(Top, D.Y); L.Sides[I] = Lit(NewObject<UPointLightComponent>(this), 5200); L.Sides[I]->SetLightColor(I ? FLinearColor(.02f, .09f, 1) : FLinearColor(1, .02f, .012f)); L.Sides[I]->SetSourceRadius(4); L.Sides[I]->SetVolumetricScatteringIntensity(2.2f); L.Sides[I]->SetRelativeLocation(FVector(-20, S * 32, Top * 100 + 28)); // a little above the bar, or the car's own roof would be all there is to see
	}
	return L;
}

void ARidePolice::Paint(FLook& L, const Ride::LightBar& B, bool bOn)
{
	if (!bOn && !L.bLit) return; L.bLit = bOn; const std::vector<Ride::Led>& All = Ride::LedsOf(L.Kind); static const FLinearColor Red(1, .018f, .012f), Blue(.018f, .1f, 1), White(1, .95f, .86f);
	for (int32 I = 0; I < int32(FMath::Min(All.size(), B.Now.size())); I++) { const Ride::Flash& F = B.Now[size_t(I)]; const FLinearColor& C = F.bWhite ? White : All[size_t(I)].Px < 0 ? Red : Blue; const float K = float(F.Level); L.Leds->SetCustomDataValue(I, 0, C.R * K, false); L.Leds->SetCustomDataValue(I, 1, C.G * K, false); L.Leds->SetCustomDataValue(I, 2, C.B * K, false); } L.Leds->MarkRenderStateDirty();
	L.Body->SetCustomPrimitiveDataFloat(2, float(B.Wash[0])); L.Body->SetCustomPrimitiveDataFloat(3, float(B.Wash[1])); // the coloured lenses over them, in M_CarLamp
}

void ARidePolice::Show(double K, float Seconds, const FVector& Eye, const FVector& Right, URideSound* Ears)
{
	if (!Rules) return; Time += double(Seconds); const auto& Units = Rules->H->Units; for (FLook& L : Looks) if (L.Id >= 0) { bool bThere = false; for (const auto& U : Units) bThere |= U->Id == L.Id; if (!bThere) { L.Id = -1; L.Root->SetVisibility(false, true); } }
	struct FNear { double Far; const Ride::PoliceUnit* U; int32 L; FVector At; }; TArray<FNear, TInlineAllocator<8>> Near;
	for (const auto& Q : Units)
	{
		const Ride::PoliceUnit& U = *Q; const Ride::CarPhysics& C = U.Car; LookFor(U); const int32 Nr = Looks.IndexOfByPredicate([&U](const FLook& X) { return X.Id == U.Id; }); FLook& L = Looks[Nr];
		// As ARideCar::Draw: the mesh stands on the ground midway between its axles, the driving model counts from the centre of mass.
		const FQuat Turn = FQuat::Slerp(Ride::TurnToUnreal(C.PrevRot), Ride::TurnToUnreal(C.Rot), K); const FVector At = FMath::Lerp(Ride::ToUnreal(C.PrevPos), Ride::ToUnreal(C.Pos), K), Stand = FVector(-C.S.Wheelbase * (C.S.FrontWeight - .5), 0, -C.S.CgHeight - C.S.Drop) * 100; L.Root->SetWorldLocationAndRotation(At + Turn.RotateVector(Stand), Turn);
		for (int32 I = 0; I < 4; I++) { const Ride::WheelState& W = C.Wheels[I]; const FQuat Way(FVector::UpVector, W.bFront ? FMath::Lerp(C.WasFacing, C.Facing, K) : 0); const FVector Hub = FVector(-W.Z, W.X, W.Radius - C.S.CgHeight + FMath::Lerp(W.PrevDrop, W.Drop, K)) * 100 - Stand; L.Wheels[I]->SetRelativeLocationAndRotation(Hub, Way * FQuat(FVector::RightVector, W.Spin - W.Omega * Ride::StepTime * (1 - K))); L.Calipers[I]->SetRelativeLocationAndRotation(Hub, Way); L.Spin.Show(I, W.Omega); }
		const Ride::Input& St = U.Driver.State; const bool bBrake = (C.Gear < 0 ? St.Throttle : St.Brake) > .05; L.Body->SetCustomPrimitiveDataFloat(0, bBrake ? RideMood::Brakes() : 0.f); L.Body->SetCustomPrimitiveDataFloat(1, 1.f); L.Far = FVector::Dist(At, Eye) / 100; if (const auto B = Rules->Bars.find(U.Id); B != Rules->Bars.end() && L.Far < 700) Paint(L, B->second, U.bSiren || B->second.Wash[0] + B->second.Wash[1] > .01); Near.Add({L.Far, &U, Nr, At});
	}
	Near.Sort([](const FNear& A, const FNear& B) { return A.Far < B.Far; }); Ride::SirenAt S[Ride::Sirens::Most]; int32 N = 0; const bool bHeld = Rules->Held();
	for (int32 I = 0; I < Near.Num(); I++)
	{
		FLook& L = Looks[Near[I].L]; const Ride::PoliceUnit& U = *Near[I].U; const auto B = Rules->Bars.find(U.Id); const int32 Flash = U.bSiren ? Ride::LightBar::Headlight(Time + U.Id * 1.37) : -1;
		for (int32 E = 0; E < 2; E++)
		{
			const bool bBeam = I < 4 && L.Far < 220; L.Beams[E]->SetVisibility(bBeam); if (bBeam) L.Beams[E]->SetIntensity(Flash < 0 ? 22000.f : Flash == E ? 40000.f : 6000.f);
			const float W = B != Rules->Bars.end() && I < 4 && L.Far < 260 ? float(B->second.Wash[size_t(E)]) : 0.f; L.Sides[E]->SetVisibility(W > .01f); if (W > .01f) { L.Sides[E]->SetIntensity(1500 * W); L.Sides[E]->SetCastShadows(I == 0 && L.Far < 45); } // only the nearest throws the shadows of the trees about
		}
		if (N < Ride::Sirens::Most && L.Far < 420) { const FVector D = (Near[I].At - Eye) / 100; S[N++] = {U.Id, U.bSiren && !bHeld, L.Far < 45, L.Far, (D | Right) / (L.Far + 3), 0}; }
	}
	if (Ears) Ears->Sirens()->Set(S, N, double(Seconds));
	// The engine of the nearest one.
	if (Near.Num() && Near[0].Far < 160)
	{
		const Ride::PoliceUnit& U = *Near[0].U; const Ride::CarPhysics& C = U.Car; if (Roars != int32(U.Kind)) { Roars = int32(U.Kind); Ride::CarSpec Of = C.S; Of.Id = VoiceOf(U.Kind); Roar->Play(Of); } Roar->Tell(FMath::Min(double(Seconds), .1), {C.EngineRpm, C.Throttle, C.Pedal, C.Blip, C.ShiftLeft, C.Vel.Length(), false, 0, 1}, {C.SlideSound, C.Vel.Length(), 0, C.GroundedWheels == 0}); Roar->SetCarLoudness(float(FMath::Clamp(1.1 / (.6 + Near[0].Far / 9), .0, .9)));
	}
	else if (Roars >= 0) { Roar->Stop(); Roars = -1; }
}
void ARidePolice::Quiet(URideSound* Ears) { if (Ears) Ears->Sirens()->Set(nullptr, 0, 0); if (Roars >= 0) { Roar->Stop(); Roars = -1; } }

Ride::ChaseState ARidePolice::Says()
{
	Ride::ChaseState S; if (!Rules) return S; const Ride::ChaseWords W = Rules->Says(); S.Head = W.Head; S.Line = W.Line; S.Bar = W.Bar; S.How = int(W.How); S.Dark = Rules->Dark; if (!Rules->Tips.empty()) { S.Tip = Rules->Tips.front(); Rules->Tips.erase(Rules->Tips.begin()); } return S;
}
std::vector<std::array<double, 2>> ARidePolice::Marks() const { std::vector<std::array<double, 2>> All; if (Rules && Rules->Active()) for (const auto& U : Rules->H->Units) if (U->bSiren && (U->Near < 700 || U->bSees)) All.push_back({U->Car.Pos.X, U->Car.Pos.Z}); return All; }

// Slowly round the car, low, with the police cars behind it.
bool ARidePolice::Film(UCameraComponent* C, const FVector& At, double Ground) const
{
	if (!Rules || !Rules->Held()) return false; const double T = Rules->Since(), A = Rules->Turned + T * .16, Far = 740 - T * 22; FVector P = At + FVector(FMath::Sin(A) * Far, FMath::Cos(A) * Far, 135); P.Z = FMath::Max(P.Z, Ground + 70); C->SetFieldOfView(62); C->SetWorldLocationAndRotation(P, (At + FVector(0, 0, 25) - P).Rotation()); return true;
}
