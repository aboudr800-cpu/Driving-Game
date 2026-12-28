#include "Game/RideCar.h"
#include "Camera/CameraComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Game/RideMapSubsystem.h"
#include "Game/RideUnits.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Sound/RideSound.h"

ARideCar::ARideCar()
{
	PrimaryActorTick.bCanEverTick = true; AutoPossessPlayer = EAutoReceiveInput::Player0;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root")); const auto Part = [this](const FString& Name) { UStaticMeshComponent* C = CreateDefaultSubobject<UStaticMeshComponent>(*Name); C->SetupAttachment(RootComponent); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); return C; };
	Body = Part(TEXT("Body")); Glass = Part(TEXT("Glass")); Glass->SetCastShadow(false); SteeringWheel = Part(TEXT("SteeringWheel")); for (const TCHAR* Name : {TEXT("FrontLeft"), TEXT("FrontRight"), TEXT("RearLeft"), TEXT("RearRight")}) { WheelMeshes.Add(Part(Name)); Calipers.Add(Part(FString(Name) + TEXT("Caliper"))); }
	for (const TCHAR* Name : {TEXT("LampLeft"), TEXT("LampRight")}) { USpotLightComponent* L = CreateDefaultSubobject<USpotLightComponent>(Name); L->SetupAttachment(Body); L->SetMobility(EComponentMobility::Movable); L->SetIntensityUnits(ELightUnits::Candelas); L->SetIntensity(22000); L->SetAttenuationRadius(9000); L->SetInnerConeAngle(9); L->SetOuterConeAngle(33); L->SetUseTemperature(true); L->SetTemperature(5400); L->SetVolumetricScatteringIntensity(.6f); L->SetSourceRadius(4); Lamps.Add(L); }
	Sound = CreateDefaultSubobject<URideSound>(TEXT("Sound")); Sound->SetupAttachment(RootComponent);
	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera")); Camera->SetupAttachment(RootComponent); Camera->SetUsingAbsoluteLocation(true); Camera->SetUsingAbsoluteRotation(true); Camera->SetFieldOfView(70);
}

void ARideCar::BeginPlay()
{
	Super::BeginPlay(); const Ride::CarSpec* Spec = Ride::FindCar(TCHAR_TO_UTF8(*CarId)); const Ride::RideMap* Map = GetWorld()->GetSubsystem<URideMapSubsystem>()->Open(MapName); if (!Spec || !Map) return;
	Road = Map;	Dress();
	Physics = MakeUnique<Ride::CarPhysics>(Spec->Fitted(Spec->Usual), *Map); Physics->PutAt(Map->OnRoad(FMath::Clamp(StartPoint, 0, int32(Map->Points().size()) - 1), 1)); Draw(1, 0); Sound->Play(Physics->S);
}

void ARideCar::Dress()
{
	const auto Wear = [this](UStaticMeshComponent* C, const TCHAR* Part) { const FString Name = FString::Printf(TEXT("SM_%s_%s"), *CarId, Part); if (UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Cars/%s/%s.%s"), *CarId, *Name, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet)) C->SetStaticMesh(M); };
	Wear(Body, TEXT("body")); Wear(Glass, TEXT("glass")); Wear(SteeringWheel, TEXT("steering_wheel")); const TCHAR* const Corner[] = {TEXT("FL"), TEXT("FR"), TEXT("RL"), TEXT("RR")}; for (int32 I = 0; I < 4; I++) { Wear(WheelMeshes[I], *(FString(TEXT("wheel_")) + Corner[I])); Wear(Calipers[I], *(FString(TEXT("caliper_")) + Corner[I])); }
	const UStaticMesh* M = Body->GetStaticMesh(); if (!M) { UE_LOG(LogTemp, Warning, TEXT("No meshes for %s: run tools/unreal/unreal_cars.py"), *CarId); return; }
	const auto Place = [M](const TCHAR* Name, FVector& Into) { if (const UStaticMeshSocket* S = M->FindSocket(Name)) Into = S->RelativeLocation; }; Place(TEXT("Steering"), SteeringAt); Place(TEXT("SteeringAxis"), SteeringAxis); SteeringAxis.Normalize();
	for (int32 I = 0; I < 2; I++) { FVector At(190, I ? 65 : -65, 65); Place(I ? TEXT("LampR") : TEXT("LampL"), At); Lamps[I]->SetRelativeLocationAndRotation(At + FVector(12, 0, 0), FRotator(-2.2, I ? 1.5 : -1.5, 0)); } // just in front of the glass, a little down and apart
}

// Keys and an Xbox controller, read directly so that nothing has to be set up in the editor for the first drive. Steering by keys builds up and lets go over a moment.
Ride::Input ARideCar::Read(float Seconds)
{
	Ride::Input In; const APlayerController* P = Cast<APlayerController>(GetController()); if (!P) return In;
	const auto Down = [P](const FKey& K) { return P->IsInputKeyDown(K); }; const double Stick = P->GetInputAnalogKeyState(EKeys::Gamepad_LeftX), Free = .08;
	const double Keys = (Down(EKeys::D) || Down(EKeys::Right) ? 1 : 0) - (Down(EKeys::A) || Down(EKeys::Left) ? 1 : 0), Asked = FMath::Abs(Stick) > Free ? FMath::Sign(Stick) * FMath::Pow((FMath::Abs(Stick) - Free) / (1 - Free), 1.4) : Keys;
	Steer = FMath::Abs(Stick) > Free ? Asked : FMath::FInterpConstantTo(Steer, Asked, double(Seconds), Asked == 0 ? 5.0 : 3.2); In.Steer = Steer;
	In.Throttle = FMath::Max(double(P->GetInputAnalogKeyState(EKeys::Gamepad_RightTriggerAxis)), Down(EKeys::W) || Down(EKeys::Up) ? 1.0 : 0.0); In.Brake = FMath::Max(double(P->GetInputAnalogKeyState(EKeys::Gamepad_LeftTriggerAxis)), Down(EKeys::S) || Down(EKeys::Down) ? 1.0 : 0.0);
	In.bHandbrake = Down(EKeys::SpaceBar) || Down(EKeys::Gamepad_FaceButton_Bottom); if (P->WasInputKeyJustPressed(EKeys::R) || P->WasInputKeyJustPressed(EKeys::Gamepad_Special_Left)) { Physics->Reset(); bFreshView = true; }
	if (P->WasInputKeyJustPressed(EKeys::E) || P->WasInputKeyJustPressed(EKeys::Gamepad_RightShoulder)) Physics->ShiftBy(1);
	if (P->WasInputKeyJustPressed(EKeys::Q) || P->WasInputKeyJustPressed(EKeys::Gamepad_LeftShoulder)) Physics->ShiftBy(-1);
	return In;
}

// Key B: a minute along the road from where the car started, always the same, so that two runs can be compared. The result goes on screen, to the log and to Saved/Laps.txt.
void ARideCar::Lap(float Seconds, Ride::Input& In)
{
	const APlayerController* P = Cast<APlayerController>(GetController()); if (P && P->WasInputKeyJustPressed(EKeys::B)) { const int32 At = FMath::Clamp(StartPoint, 0, int32(Road->Points().size()) - 1); Physics->PutAt(Road->OnRoad(At, 1)); Driver = MakeUnique<Ride::AutoDrive>(At, 1, 1); Frames.clear(); bFreshView = true; return; }
	if (!Driver) return;
	const Ride::RoadLine* Line = nullptr; for (const Ride::RoadLine& L : Road->Lines()) if (Driver->At >= L.From && Driver->At < L.From + L.Count) Line = &L;
	Frames.push_back(Seconds); float Time = 0; for (float F : Frames) Time += F; if (Line && Time < 63) { In = Driver->Next(*Physics, *Road, *Line); return; }
	Frames.erase(Frames.begin(), Frames.begin() + FMath::Min(int32(Frames.size()), 180)); const Ride::Smoothness S = Ride::Judge(Frames); const FString Says = FString::Printf(TEXT("%s, %s from point %d: %.0f frames a second, %.0f in the slowest hundredth, %.1f%% later than a sixtieth"), *CarId, *MapName, StartPoint, S.Average, S.Low, S.Late * 100); // the first frames still load things
	UE_LOG(LogTemp, Display, TEXT("%s"), *Says); if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 30, FColor::White, Says); FFileHelper::SaveStringToFile(FDateTime::Now().ToString() + TEXT("  ") + Says + LINE_TERMINATOR, *(FPaths::ProjectSavedDir() / TEXT("Laps.txt")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM, &IFileManager::Get(), FILEWRITE_Append); Driver.Reset();
}

void ARideCar::Tick(float Seconds)
{
	Super::Tick(Seconds); if (!Physics) return;
	if (const APlayerController* P = Cast<APlayerController>(GetController()); P)
	{
		if (P->WasInputKeyJustPressed(EKeys::L)) bLights = !bLights;
		if (P->WasInputKeyJustPressed(EKeys::C) || P->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Top)) { View = (View + 1) % Views; bFreshView = true; }
	}
	Ride::Input In = Read(Seconds); Lap(Seconds, In); Left += FMath::Min(double(Seconds), .1); while (Left >= Ride::StepTime) { Physics->Step(In); Left -= Ride::StepTime; } Draw(Left / Ride::StepTime, Seconds);
	Body->SetCustomPrimitiveDataFloat(0, In.Brake > .03 || In.bHandbrake ? 1.f : 0.f); Body->SetCustomPrimitiveDataFloat(1, bLights ? 1.f : 0.f); for (USpotLightComponent* L : Lamps) L->SetVisibility(bLights); // M_CarLamp reads both
	const Ride::CarPhysics& C = *Physics; Sound->Tell(FMath::Min(double(Seconds), .1), {C.EngineRpm, C.Throttle, C.Pedal, C.Blip, C.ShiftLeft, C.Vel.Length(), View == Seat, 0, 1}, {C.SlideSound, C.Vel.Length(), 0, C.GroundedWheels == 0});
}

void ARideCar::Draw(double Between, float Seconds)
{
	const Ride::CarPhysics& C = *Physics; const FVector At = FMath::Lerp(Ride::ToUnreal(C.PrevPos), Ride::ToUnreal(C.Pos), Between); const FQuat Turn = FQuat::Slerp(Ride::TurnToUnreal(C.PrevRot), Ride::TurnToUnreal(C.Rot), Between); SetActorLocationAndRotation(At, Turn);
	// The body's mesh stands on the ground, in the middle between its axles; the driving model counts from the centre of mass.
	const FVector Stand = FVector(-C.S.Wheelbase * (C.S.FrontWeight - .5), 0, -C.S.CgHeight - C.S.Drop) * 100; Body->SetRelativeLocation(Stand); Glass->SetRelativeLocation(Stand); SteeringWheel->SetRelativeLocationAndRotation(Stand + SteeringAt, FQuat(SteeringAxis, FMath::Lerp(C.WasFacing, C.Facing, Between) * 13));
	for (int32 I = 0; I < 4; I++)
	{
		const Ride::WheelState& W = C.Wheels[I]; const double Drop = FMath::Lerp(W.PrevDrop, W.Drop, Between); const FQuat Way(FVector::UpVector, W.bFront ? FMath::Lerp(C.WasFacing, C.Facing, Between) : 0); const FVector Hub = FVector(-W.Z, W.X, C.S.WheelRadius - C.S.CgHeight + Drop) * 100;
		WheelMeshes[I]->SetRelativeLocationAndRotation(Hub, Way * FQuat(FVector::RightVector, W.Spin)); Calipers[I]->SetRelativeLocationAndRotation(Hub, Way);
	}
	Look(At, Turn, Stand, Seconds);
}

void ARideCar::Look(const FVector& At, const FQuat& Turn, const FVector& Stand, float Seconds)
{
	const Ride::CarPhysics& C = *Physics; Camera->SetFieldOfView(View == Seat ? 78 : 70);
	if (View != Behind) { const FVector Eyes = Stand + (View == Seat ? SteeringAt + FVector(-42, 0, 25) : FVector(75, 0, C.S.Height * 86)); Camera->SetWorldLocationAndRotation(At + Turn.RotateVector(Eyes), Turn * FQuat(FRotator(View == Seat ? -5 : -3, 0, 0))); return; } // as far above and behind the wheel as in the browser game
	// Behind the car, a little late, so that it moves within the picture; further back at speed.
	const FVector Fwd = Turn.GetForwardVector().GetSafeNormal2D(), Vel = Ride::ToUnreal(C.Vel), Along = Vel.Size2D() > 300 && C.Speed() > 0 ? (Fwd * .55 + Vel.GetSafeNormal2D() * .45).GetSafeNormal2D() : Fwd, Want = At - Along * (560 + FMath::Min(140.0, C.Speed() * 2.2)) + FVector(0, 0, 150);
	Eye = bFreshView ? Want : FMath::VInterpTo(Eye, Want, Seconds, 14.f); bFreshView = false; Camera->SetWorldLocationAndRotation(Eye, (At + Along * 350 + FVector(0, 0, 60) - Eye).Rotation());
}
