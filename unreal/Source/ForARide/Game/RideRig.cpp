#include "Game/RideRig.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"

UStaticMeshComponent* FRideRig::Make(AActor* O, const TCHAR* Name)
{
	UStaticMesh* const M = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Chassis/SM_%s.SM_%s"), Name, Name), nullptr, LOAD_NoWarn | LOAD_Quiet); if (!M) return nullptr;
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(O); C->SetupAttachment(O->GetRootComponent()); C->SetStaticMesh(M); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetVisibility(false); C->RegisterComponent(); return C;
}
void FRideRig::AddReferencedObjects(FReferenceCollector& C) { for (FCorner& K : Corners) { for (TObjectPtr<UStaticMeshComponent>* P : {&K.Low, &K.Top, &K.Ring, &K.Main, &K.Tender, &K.Post}) C.AddReferencedObject(*P); for (TObjectPtr<UStaticMeshComponent>& P : K.Rods) C.AddReferencedObject(P); for (TObjectPtr<UStaticMeshComponent>& P : K.Joints) C.AddReferencedObject(P); } for (TObjectPtr<UStaticMeshComponent>& P : Bars) C.AddReferencedObject(P); for (TArray<TObjectPtr<UMaterialInterface>>& A : Was) C.AddReferencedObjects(A); }

// The car's skin turns to glass and back: whatever it wore is kept meanwhile.
void FRideRig::See(const TArray<UStaticMeshComponent*>& Skin, bool bThrough)
{
	if (bThrough == bThin) return; UMaterialInterface* const X = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/World/Materials/M_XRay.M_XRay"), nullptr, LOAD_NoWarn | LOAD_Quiet); if (!X) return; bThin = bThrough;
	if (bThrough) { Thin.Reset(); Was.Reset(); for (UStaticMeshComponent* C : Skin) if (C && C->GetStaticMesh()) { Thin.Add(C); TArray<TObjectPtr<UMaterialInterface>>& W = Was.AddDefaulted_GetRef(); for (int32 K = 0; K < C->GetNumMaterials(); K++) { W.Add(C->GetMaterial(K)); C->SetMaterial(K, X); } } }
	else { for (int32 I = 0; I < Thin.Num(); I++) if (UStaticMeshComponent* C = Thin[I].Get()) for (int32 K = 0; K < Was[I].Num(); K++) C->SetMaterial(K, Was[I][K]); Thin.Reset(); Was.Reset(); }
}
void FRideRig::Close()
{
	See({}, false); const auto Gone = [](TObjectPtr<UStaticMeshComponent>& C) { if (C) C->DestroyComponent(); C = nullptr; }; for (FCorner& K : Corners) { for (TObjectPtr<UStaticMeshComponent>* P : {&K.Low, &K.Top, &K.Ring, &K.Main, &K.Tender, &K.Post}) Gone(*P); for (TObjectPtr<UStaticMeshComponent>& P : K.Rods) Gone(P); for (TObjectPtr<UStaticMeshComponent>& P : K.Joints) Gone(P); } for (TObjectPtr<UStaticMeshComponent>& P : Bars) Gone(P); Rig.Reset(); bMade = false; Up = 0;
}

void FRideRig::Step(AActor* O, bool bOpen, const Ride::CarSpec& Spec, const TArray<UStaticMeshComponent*>& Skin, float Seconds)
{
	if (!bOpen && Up <= 0) return; Up = FMath::Clamp(Up + (bOpen ? 1 : -1.6) * double(Seconds) / .9, 0.0, 1.0); const FString Id = UTF8_TO_TCHAR(Spec.Id.c_str()); if (bOpen && (!Rig || Id != Of)) { See(Skin, false); Rig = MakeUnique<Ride::ShakerRig>(Spec); Of = Id; }
	if (bOpen && !bMade)
	{
		bMade = true; for (int32 I = 0; I < 4; I++) { FCorner& K = Corners[I]; K.Low = Make(O, TEXT("CoilLow")); K.Top = Make(O, TEXT("CoilTop")); K.Ring = Make(O, TEXT("CoilRing")); K.Main = Make(O, TEXT("CoilMain")); K.Tender = Make(O, TEXT("CoilTender")); K.Post = Make(O, TEXT("Post")); for (TObjectPtr<UStaticMeshComponent>& R : K.Rods) R = Make(O, TEXT("Rod")); for (TObjectPtr<UStaticMeshComponent>& J : K.Joints) J = Make(O, TEXT("Joint"));
			if (K.Main) if (UMaterialInstanceDynamic* M = K.Main->CreateDynamicMaterialInstance(0)) M->SetVectorParameterValue(TEXT("Colour"), I < 2 ? FLinearColor(1, .12f, .03f) : FLinearColor(.10f, .45f, 1)); } // as the page has it: orange in front, blue behind
		for (TObjectPtr<UStaticMeshComponent>& B : Bars) B = Make(O, TEXT("Rod")); if (!Corners[0].Low) UE_LOG(LogTemp, Warning, TEXT("Nothing under the car: run tools/unreal/unreal_chassis.py"));
	}
	See(Skin, bOpen || Up > .25); if (Rig) Rig->Step(FMath::Min(double(Seconds), .05));
	if (!bOpen && Up <= 0) { for (FCorner& K : Corners) { for (TObjectPtr<UStaticMeshComponent>* P : {&K.Low, &K.Top, &K.Ring, &K.Main, &K.Tender, &K.Post}) if (*P) (*P)->SetVisibility(false); for (TObjectPtr<UStaticMeshComponent>& P : K.Rods) if (P) P->SetVisibility(false); for (TObjectPtr<UStaticMeshComponent>& P : K.Joints) if (P) P->SetVisibility(false); } for (TObjectPtr<UStaticMeshComponent>& P : Bars) if (P) P->SetVisibility(false); }
}
const char* FRideRig::Doing() const { static const char* const Is[] = {"On the shaker: at rest", "On the shaker: over bumps", "On the shaker: faster and faster", "On the shaker: from side to side", "On the shaker: twisted"}; return Rig ? Is[FMath::Clamp(Rig->Posts.Does, 0, 4)] : ""; }
FTransform FRideRig::Body() const { if (!Rig) return FTransform::Identity; return FTransform(FQuat(FVector::RightVector, -Rig->PitchNow()) * FQuat(FVector::ForwardVector, Rig->LeanNow()), FVector(0, 0, (Rig->Heave() + Lift()) * 100)); }

// A rod, a metre long and a metre thick as it is made, from A to B.
void FRideRig::Between(UStaticMeshComponent* C, const FVector& A, const FVector& B, double Thick) { if (!C) return; const FVector D = B - A; C->SetVisibility(true); C->SetRelativeTransform(FTransform(FRotationMatrix::MakeFromZ(D.GetSafeNormal()).ToQuat(), A, FVector(Thick / 100, Thick / 100, D.Size() / 100))); }

void FRideRig::Place(const Ride::CarSpec& S, const FVector& Ground)
{
	if (!Rig || !On()) return; const Ride::CarPhysics& C = *Rig->Car; constexpr double Eye = .714, Small = .56; FVector Links[4], Ends[4]; // Eye: from eye to eye in the model's file; Small: how large a car wears it
	const FTransform Stands = Body();
	for (int32 I = 0; I < 4; I++)
	{
		FCorner& K = Corners[I]; const Ride::WheelState& W = C.Wheels[I]; const double Side = W.X < 0 ? -1 : 1, Half = FMath::Abs(W.X) * 100, Fore = -W.Z * 100; const FVector Hub(Fore, W.X * 100, (W.Radius - S.CgHeight + W.Drop) * 100), Rest(Fore, W.X * 100, (W.Radius - S.CgHeight) * 100); const auto At = [Side](const FVector& From, double In, double Along, double Over) { return FVector(From.X + Along, From.Y - Side * In, From.Z + Over); };
		// Two arms, one above the other: their outer ends go with the wheel, their inner ones are the car's.
		const FVector LowOut = At(Hub, 9, 0, -11), HighOut = At(Hub, 12, -1, 13), LowIn[2] = {At(Rest, Half - 26, 19, -9), At(Rest, Half - 26, -19, -9)}, HighIn[2] = {At(Rest, Half - 34, 15, 10), At(Rest, Half - 34, -15, 10)};
		for (int32 E = 0; E < 2; E++) { Between(K.Rods[E], LowIn[E], LowOut, 1.5); Between(K.Rods[2 + E], HighIn[E], HighOut, 1.15); } Between(K.Rods[4], LowOut, HighOut, 2.6); const FVector TieIn = At(Rest, Half - 24, I < 2 ? 11 : -11, -2); Between(K.Rods[5], TieIn, At(Hub, 10, I < 2 ? 12 : -12, -2), .8); // the tie rod, which sets the toe
		const FVector Spots[4] = {LowIn[0], LowIn[1], HighIn[0], HighIn[1]}; for (int32 E = 0; E < 4; E++) if (UStaticMeshComponent* J = K.Joints[E]) { J->SetVisibility(true); J->SetRelativeTransform(FTransform(FQuat::Identity, Spots[E], FVector(.42))); }
		// The coilover stands on the lower arm and leans in towards its mount in the body.
		const FVector Foot = FMath::Lerp(LowOut, (LowIn[0] + LowIn[1]) / 2, .30) + FVector(0, 0, 2.5), FootRest = FMath::Lerp(At(Rest, 9, 0, -11), (LowIn[0] + LowIn[1]) / 2, .30) + FVector(0, 0, 2.5), Mount = FootRest + FVector(0, -Side * 9, 0) + FVector(0, 0, FMath::Sqrt(FMath::Square(Eye * Small * 100) - 81)); const FVector Way = (Mount - Foot).GetSafeNormal(); const double Long = FVector::Dist(Mount, Foot) / 100 / Small, More = Long - Eye; const FQuat Turn = FRotationMatrix::MakeFromZX(Way, FVector::ForwardVector).ToQuat(); // Long, More: in the model's metres
		const auto Put = [&](UStaticMeshComponent* M, double From, double Tall) { if (M) { M->SetVisibility(true); M->SetRelativeTransform(FTransform(Turn, Foot + Way * (From * Small * 100), FVector(Small, Small, Small * Tall))); } };
		constexpr double Bottom = .146, Ring = .036, Perch = .600; const double Room = Perch + More - Bottom - Ring, Main = Room * .638; Put(K.Low, 0, 1); Put(K.Top, More, 1); Put(K.Main, Bottom, Main); Put(K.Ring, Bottom + Main, 1); Put(K.Tender, Bottom + Main + Ring, Room - Main);
		Links[I] = FMath::Lerp(LowOut, LowIn[I < 2 ? 1 : 0], .45); Ends[I] = At(Rest, Half - 30, I < 2 ? -34 : 34, -4); Between(K.Rods[6], Ends[I], Links[I], .9); // the lever at the end of the anti-roll bar
		if (K.Post) { const double High = Rig->Posts.Post(I < 2, W.X > 0) * 100, Rise = Lift() * 100; const FVector Top = Stands.InverseTransformPosition(FVector(Fore, W.X * 100, Ground.Z + Rise + High)); K.Post->SetVisibility(true); K.Post->SetRelativeTransform(FTransform(Stands.GetRotation().Inverse(), Top, FVector(1))); }
	}
	for (int32 E = 0; E < 2; E++) Between(Bars[E], Ends[E * 2], Ends[E * 2 + 1], .7 + .5 * FMath::Sqrt(S.Springs[size_t(E)].Bar)); // the firmer, the thicker; without one there is hardly anything left of it
}
