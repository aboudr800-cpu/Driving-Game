#include "Game/RideCar.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Game/RideMapSubsystem.h"
#include "Game/RideUnits.h"

ARideCar::ARideCar()
{
	PrimaryActorTick.bCanEverTick = true; AutoPossessPlayer = EAutoReceiveInput::Player0;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root")); Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body")); Body->SetupAttachment(RootComponent); Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	for (const TCHAR* Name : {TEXT("FrontLeft"), TEXT("FrontRight"), TEXT("RearLeft"), TEXT("RearRight")}) { UStaticMeshComponent* W = CreateDefaultSubobject<UStaticMeshComponent>(Name); W->SetupAttachment(RootComponent); W->SetCollisionEnabled(ECollisionEnabled::NoCollision); WheelMeshes.Add(W); }
	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera")); Camera->SetupAttachment(RootComponent); Camera->SetUsingAbsoluteLocation(true); Camera->SetUsingAbsoluteRotation(true); Camera->SetFieldOfView(70);
}

void ARideCar::BeginPlay()
{
	Super::BeginPlay(); const Ride::CarSpec* Spec = Ride::FindCar(TCHAR_TO_UTF8(*CarId)); const Ride::RideMap* Map = GetWorld()->GetSubsystem<URideMapSubsystem>()->Open(MapName); if (!Spec || !Map) return;
	Physics = MakeUnique<Ride::CarPhysics>(Spec->Fitted(Spec->Usual), *Map); Physics->PutAt(Map->OnRoad(FMath::Clamp(StartPoint, 0, int32(Map->Points().size()) - 1), 1)); Draw(1, 0);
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
	if (P->WasInputKeyJustPressed(EKeys::E) || P->WasInputKeyJustPressed(EKeys::Gamepad_RightShoulder)) Physics->ShiftBy(1); if (P->WasInputKeyJustPressed(EKeys::Q) || P->WasInputKeyJustPressed(EKeys::Gamepad_LeftShoulder)) Physics->ShiftBy(-1); return In;
}

void ARideCar::Tick(float Seconds)
{
	Super::Tick(Seconds); if (!Physics) return;
	const Ride::Input In = Read(Seconds); Left += FMath::Min(double(Seconds), .1); while (Left >= Ride::StepTime) { Physics->Step(In); Left -= Ride::StepTime; } Draw(Left / Ride::StepTime, Seconds);
}

void ARideCar::Draw(double Between, float Seconds)
{
	const Ride::CarPhysics& C = *Physics; const FVector At = FMath::Lerp(Ride::ToUnreal(C.PrevPos), Ride::ToUnreal(C.Pos), Between); const FQuat Turn = FQuat::Slerp(Ride::TurnToUnreal(C.PrevRot), Ride::TurnToUnreal(C.Rot), Between); SetActorLocationAndRotation(At, Turn);
	// The body's mesh stands on the ground, in the middle between its axles; the driving model counts from the centre of mass.
	Body->SetRelativeLocation(FVector(-C.S.Wheelbase * (C.S.FrontWeight - .5), 0, -C.S.CgHeight - C.S.Drop) * 100);
	for (int32 I = 0; I < 4; I++) { const Ride::WheelState& W = C.Wheels[I]; const double Drop = FMath::Lerp(W.PrevDrop, W.Drop, Between), Way = W.bFront ? FMath::Lerp(C.WasFacing, C.Facing, Between) : 0; WheelMeshes[I]->SetRelativeLocationAndRotation(FVector(-W.Z, W.X, C.S.WheelRadius - C.S.CgHeight + Drop) * 100, FQuat(FVector::UpVector, Way) * FQuat(FVector::RightVector, W.Spin)); }
	// Behind the car, a little late, so that it moves within the picture; further back at speed.
	const FVector Fwd = Turn.GetForwardVector().GetSafeNormal2D(), Vel = Ride::ToUnreal(C.Vel), Along = Vel.Size2D() > 300 && C.Speed() > 0 ? (Fwd * .55 + Vel.GetSafeNormal2D() * .45).GetSafeNormal2D() : Fwd, Want = At - Along * (560 + FMath::Min(140.0, C.Speed() * 2.2)) + FVector(0, 0, 150);
	Eye = bFreshView ? Want : FMath::VInterpTo(Eye, Want, Seconds, 14.f); bFreshView = false; Camera->SetWorldLocationAndRotation(Eye, (At + Along * 350 + FVector(0, 0, 60) - Eye).Rotation());
}
