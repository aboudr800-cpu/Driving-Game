#include "World/RideTraffic.h"
#include "World/RideLamps.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Game/RideUnits.h"

namespace { constexpr int32 Beams_ = 6, Numbers = 8; constexpr double Seen_ = 1420; }

ARideTraffic::ARideTraffic()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root")); RootComponent->SetMobility(EComponentMobility::Movable);
	for (int32 I = 0; I < Beams_; I++) { USpotLightComponent* L = CreateDefaultSubobject<USpotLightComponent>(*FString::Printf(TEXT("Beam%d"), I)); L->SetupAttachment(RootComponent); L->SetMobility(EComponentMobility::Movable); L->SetIntensityUnits(ELightUnits::Candelas); L->SetIntensity(6500); L->SetAttenuationRadius(5500); L->SetInnerConeAngle(8); L->SetOuterConeAngle(27); L->SetUseTemperature(true); L->SetTemperature(4600); L->SetCastShadows(false); L->SetVolumetricScatteringIntensity(.13f); L->SetSourceRadius(6); L->SetVisibility(false); Beams.Add(L); }
}

void ARideTraffic::Open(const Ride::RideMap& Map, double Amount)
{
	for (USpotLightComponent* L : Beams) RideBeam(L, 15000);
	Road = &Map; std::vector<std::string> Names; for (const auto& K : Ride::Traffic::All()) Names.push_back(K.Name); Names.push_back("trailer"); // the trailer belongs to the cab before it
	const auto Mesh = [](const FString& Name) { return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/World/City/%s.%s"), *Name, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet); };
	for (const std::string& Name : Names)
	{
		FKind K; const FString Of = UTF8_TO_TCHAR(Name.c_str()); UStaticMesh* const Body = Mesh(TEXT("SM_Body_") + Of); if (!Body) { UE_LOG(LogTemp, Warning, TEXT("No traffic: run tools/unreal/unreal_traffic.py")); return; } K.Long = Body->GetBounds().BoxExtent.X * 2;
		Add(K, Body); for (int32 I = 0; ; I++) { UStaticMesh* const M = Mesh(FString::Printf(TEXT("SM_Axle_%s_%d"), *Of, I)); if (!M) break; FPart& P = Add(K, M); P.Hub = M->GetBounds().Origin; P.Hub.Y = 0; P.Radius = M->GetBounds().BoxExtent.Z; if (K.Wheel <= 0) K.Wheel = P.Radius; if (TSharedPtr<FRideSheet, ESPMode::ThreadSafe> S = FRideSheet::Of(FString::Printf(TEXT("SM_Axle_%s_%d"), *Of, I), true, true, P.Hub)) K.Fast.Add({S, P.Hub, P.Radius}); } Kinds.Add(MoveTemp(K));
	}
	Drivers = Ride::Traffic::For(Map); Drivers->Amount = Amount;
}

ARideTraffic::FPart& ARideTraffic::Add(FKind& Kind, UStaticMesh* M)
{
	UInstancedStaticMeshComponent* C = NewObject<UInstancedStaticMeshComponent>(this); C->SetMobility(EComponentMobility::Movable); C->SetStaticMesh(M); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetNumCustomDataFloats(Numbers); C->SetHasPerInstancePrevTransforms(true); C->SetupAttachment(RootComponent); C->RegisterComponent(); All.Add(C); FPart P; P.Mesh = C; return Kind.Parts.Add_GetRef(P);
}

void ARideTraffic::Put(FKind& Kind, int64 Id, const FTransform& At, double Way, uint32 Paint, const Ride::Driver& D, float Dive)
{
	const FPose* Old = Before.Find(Id); const FTransform& From = Old ? Old->At : At; const double Then = Old ? Old->Spin : Way; After.Add(Id, {At, Way, Dive});
	for (FPart& P : Kind.Parts)
	{
		if (P.Radius <= 0) { P.Now.Add(At); P.Was.Add(From); continue; }
		const auto Turned = [&P](double Metres) { return FTransform(FRotator(-FMath::RadiansToDegrees(FMath::Fmod(Metres * 100 / P.Radius, 2 * UE_DOUBLE_PI)), 0, 0).Quaternion(), P.Hub); }; const FTransform Home(-P.Hub); P.Now.Add(Home * Turned(Way) * At); P.Was.Add(Home * Turned(Then) * From);
	}
	const double Arc = Kind.Wheel > 0 ? Ride::WheelBlur::Arc(D.V * 100 / Kind.Wheel) : 0; const FLinearColor C = FLinearColor::FromSRGBColor(FColor(uint8(Paint >> 16), uint8(Paint >> 8), uint8(Paint))); for (const float V : {C.R, C.G, C.B, float(D.Brake), float(D.Signal), float(D.Id % 97) / 97, float(Arc), float(Ride::WheelBlur::Shows(Arc))}) Kind.Looks.Add(V);
}

void ARideTraffic::Show(double K, double Seconds, const FVector& Eye)
{
	if (!Drivers) return; using namespace Ride; Time += Seconds;
	for (FKind& Q : Kinds) for (int32 I = Q.Fast.Num() - 1; I >= 0; I--) { const FFast W = Q.Fast[I]; if (!W.Sheet->bReady) continue; Q.Fast.RemoveAt(I); if (UStaticMesh* M = W.Sheet->Mesh()) { FPart& P = Add(Q, M); P.Hub = W.Hub; P.Radius = W.Radius; P.Mesh->SetCastShadow(false); P.Mesh->SetCullDistances(9000, 11000); } } // over the sharp wheels, as thick as the spokes have run together
	const auto& Table = Traffic::All(); const auto& Pts = Road->Points(); After.Reset(); for (FKind& Q : Kinds) { Q.Looks.Reset(); for (FPart& P : Q.Parts) { P.Now.Reset(); P.Was.Reset(); } }
	struct FLamp { double Far; FTransform At; double Long; size_t Kind; }; TArray<FLamp, TInlineAllocator<64>> Near; const Vec Me = FromUnreal(Eye);
	const auto Turn = [](double Yaw, double Pitch, double Roll) { return FRotator(FMath::RadiansToDegrees(Pitch), FMath::RadiansToDegrees(FMath::Atan2(-FMath::Cos(Yaw), -FMath::Sin(Yaw))), -FMath::RadiansToDegrees(Roll)).Quaternion(); };
	const auto Lights = [&](const FTransform& At, size_t Kind) { const double Far = FVector::Dist(At.GetLocation(), Eye); if (Far < 16000) Near.Add({Far, At, Kinds[int32(Kind)].Long, Kind}); };
	for (const auto& P : Drivers->List)
	{
		const Driver& C = *P; if (FMath::Square(C.X - Me.X) + FMath::Square(C.Z - Me.Z) > Seen_ * Seen_) continue; const TrafficKind& Of = Table[size_t(C.Kind)];
		const double X = FMath::Lerp(C.Px, C.X, K), Z = FMath::Lerp(C.Pz, C.Z, K), Yaw = C.Pyaw + FMath::FindDeltaAngleRadians(C.Pyaw, C.Yaw) * K, Way = C.Roll - C.V * StepTime * (1 - K); const RoadSpot Q = Road->Road(X, Z, C.Y + .5); if (Q.Index < 0 || FMath::Abs(Q.Lat) > 40) continue;
		if (Of.bRig) // the cab leads and its trailer follows the same road behind it
		{
			const auto [Cab, Behind] = Traffic::Rig(); for (const auto& [Off, Kind, Paint] : {std::tuple{Cab, size_t(C.Kind), C.Paint}, std::tuple{Behind, Table.size(), C.Load}})
			{
				const OnRoadSpot S = Drivers->Spot(C.S - C.V * StepTime * (1 - K) * C.Side + Off * C.Side, C.Lat * C.Side); const FTransform At(Turn(FMath::Atan2(-S.Dx * C.Side, -S.Dz * C.Side) - C.Slip, FMath::Atan(S.Slope * C.Side), FMath::Atan(S.Bank * C.Side)), ToUnreal({S.X, S.Y, S.Z}));
				Put(Kinds[int32(Kind)], int64(C.Id) * 2 + (Kind == Table.size() ? 1 : 0), At, Way, Paint, C, 0); if (Kind != Table.size()) Lights(At, Kind);
			}
			continue;
		}
		const RoadPoint &A = Pts[size_t(Q.Index)], &B = Pts[size_t(Road->StepAlong(Q.Index, 1))]; const double Run = FMath::Max(.5, FMath::Sqrt(FMath::Square(double(B.X) - A.X) + FMath::Square(double(B.Z) - A.Z))), Slope = (double(B.Y) - A.Y) / Run, Along = -FMath::Sin(Yaw) * Q.Dx - FMath::Cos(Yaw) * Q.Dz;
		const FPose* Old = Before.Find(int64(C.Id) * 2); float Dive = Old ? Old->Dive : 0; Dive += float((C.Off ? -C.Brake * 4 : C.Acc) - double(Dive)) * float(FMath::Min(1., Seconds * 5)); // the nose dips under braking
		const FTransform At(Turn(Yaw, FMath::Atan(Slope * Along) + (Of.bHeavy ? 0 : FMath::Clamp(double(Dive) * .0045, -.03, .012)), FMath::Atan(Q.Bank * Along)), ToUnreal({X, Q.Height + Q.Lat * Q.Bank, Z})); Put(Kinds[C.Kind], int64(C.Id) * 2, At, Way, C.Paint, C, Dive); Lights(At, size_t(C.Kind));
	}
	for (FKind& Q : Kinds) for (FPart& P : Q.Parts)
	{
		const int32 Used = P.Now.Num(), Have = P.Mesh->GetInstanceCount(); static const FTransform Away(FQuat::Identity, FVector(0, 0, -500000), FVector(.001)); if (!Used && !Have) continue; while (P.Now.Num() < Have) { P.Now.Add(Away); P.Was.Add(Away); } // those not needed wait far below
		if (Used > Have) { TArray<FTransform> More; for (int32 I = Have; I < Used; I++) More.Add(P.Now[I]); P.Mesh->AddInstances(More, false, true); }
		for (int32 I = 0; I < Used; I++) P.Mesh->SetCustomData(I, MakeArrayView(Q.Looks.GetData() + I * Numbers, Numbers), false); P.Mesh->BatchUpdateInstancesTransforms(0, P.Now, P.Was, true, false, false); // in place: made new each frame, the picture would not know how they moved
	}
	// Real light on the road from the closest few.
	Near.Sort([](const FLamp& A, const FLamp& B) { return A.Far < B.Far; }); for (int32 I = 0; I < Beams.Num(); I++) { const bool bOn = I < Near.Num(); Beams[I]->SetVisibility(bOn); if (!bOn) continue; const auto& S = Traffic::Outlines()[Near[I].Kind].Front; const double High = S.empty() ? 70 : S[0][1] * 100, Ahead = S.empty() ? Near[I].Long / 2 : -S[0][2] * 100; Beams[I]->SetWorldLocationAndRotation(Near[I].At.TransformPosition(FVector(Ahead + 15, 0, High)), Near[I].At.GetRotation() * FRotator(0, 0, 0).Quaternion()); }
	::Swap(Before, After);
}
