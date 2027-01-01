#include "Game/RideBody.h"
#include "Foot/Habits.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/AnimNodeBase.h"

using J = Ride::Joint;
// Our joints by the names of the arms' file, and by Unreal's own, which MetaHumans use too.
static TArray<TArray<FName>> Names()
{
	TArray<TArray<FName>> N; N.SetNum(int32(Ride::Joints)); const auto Put = [&N](J Joint, std::initializer_list<const TCHAR*> L) { for (const TCHAR* S : L) N[int32(Joint)].Add(S); };
	Put(J::Pelvis, {TEXT("pelvis")}); Put(J::Spine1, {TEXT("spine1"), TEXT("spine_01")}); Put(J::Spine2, {TEXT("spine2"), TEXT("spine_03"), TEXT("spine_02")}); Put(J::Spine3, {TEXT("spine3"), TEXT("spine_05"), TEXT("spine_03")}); Put(J::Neck, {TEXT("neck"), TEXT("neck_01")}); Put(J::Head, {TEXT("head")});
	for (const bool W : {false, true})
	{
		const TCHAR* const S = W ? TEXT("R") : TEXT("L"); const TCHAR* const U = W ? TEXT("_r") : TEXT("_l"); const auto Two = [&](J Joint, const TCHAR* Ours, const TCHAR* Theirs) { N[int32(Ride::On(Joint, W))] = {FName(*(FString(Ours) + S)), FName(*(FString(Theirs) + U))}; };
		Two(J::ClavL, TEXT("clav"), TEXT("clavicle")); Two(J::UarmL, TEXT("uarm"), TEXT("upperarm")); Two(J::FarmL, TEXT("farm"), TEXT("lowerarm")); Two(J::TwistL, TEXT("twist"), TEXT("lowerarm_twist_01")); Two(J::HandL, TEXT("hand"), TEXT("hand")); Two(J::ThighL, TEXT("thigh"), TEXT("thigh")); Two(J::ShinL, TEXT("shin"), TEXT("calf")); Two(J::FootL, TEXT("foot"), TEXT("foot")); Two(J::ToeL, TEXT("toe"), TEXT("ball"));
		static const TCHAR* const F[] = {TEXT("t"), TEXT("i"), TEXT("m"), TEXT("r"), TEXT("p")}; static const TCHAR* const G[] = {TEXT("thumb"), TEXT("index"), TEXT("middle"), TEXT("ring"), TEXT("pinky")}; for (int32 K = 0; K < 15; K++) Two(J(int32(J::T1L) + K), *FString::Printf(TEXT("%s%d"), F[K / 3], K % 3 + 1), *FString::Printf(TEXT("%s_%02d"), G[K / 3], K % 3 + 1));
	}
	return N;
}

void FRideBones::Learn(const USkeletalMesh* Mesh)
{
	bGood = false; if (!Mesh) return; const FReferenceSkeleton& R = Mesh->GetRefSkeleton(); const TArray<FTransform>& Local = R.GetRefBonePose(); static const TArray<TArray<FName>> Known = Names(); Of.Init(INDEX_NONE, int32(Ride::Joints));
	for (int32 K = 0; K < Known.Num(); K++) for (const FName& N : Known[K]) if (Of[K] == INDEX_NONE) Of[K] = R.FindBoneIndex(N);
	TArray<FTransform> At; At.SetNum(Local.Num()); for (int32 K = 0; K < Local.Num(); K++) { const int32 P = R.GetParentIndex(K); At[K] = P == INDEX_NONE ? Local[K] : Local[K] * At[P]; } // in the mesh's own space, cm
	for (const J Need : {J::UarmL, J::FarmL, J::HandL, J::UarmR, J::FarmR, J::HandR, J::I1L, J::P1L, J::I1R, J::P1R, J::Pelvis, J::Head}) if (Of[int32(Need)] == INDEX_NONE) { UE_LOG(LogTemp, Warning, TEXT("%s has no bone for joint %d"), *Mesh->GetName(), int32(Need)); return; }
	const auto Place = [&](J Joint) { return At[Of[int32(Joint)]].GetLocation(); }; const auto Snap = [](FVector V) { int32 B = 0; for (int32 K = 1; K < 3; K++) if (FMath::Abs(V[K]) > FMath::Abs(V[B])) B = K; FVector O = FVector::ZeroVector; O[B] = V[B] < 0 ? -1 : 1; return O; };
	Up = Snap(Place(J::Head) - Place(J::Pelvis)); Right = Snap(Place(J::UarmR) - Place(J::UarmL)); Fwd = FVector::CrossProduct(Right, Up); // Unreal's axes: forward is right by up
	const auto Ours = [this](const FVector& V) { return Ride::Vec{(V | Right) / 100, (V | Up) / 100, -(V | Fwd) / 100}; }; static const auto& Parents = Ride::Parents();
	for (int32 K = 0; K < int32(Ride::Joints); K++) { const int32 P = Parents[size_t(K)]; if (Of[K] != INDEX_NONE) Rest.At[size_t(K)] = Ours(At[Of[K]].GetLocation()); else { const Ride::Body& M = Ride::Man(); Rest.At[size_t(K)] = P < 0 ? M.At[0] : Rest.At[size_t(P)] + (M.At[size_t(K)] - M.At[size_t(P)]); } }
	for (const bool W : {false, true}) if (Of[int32(Ride::On(J::TwistL, W))] == INDEX_NONE) Rest.At[size_t(Ride::On(J::TwistL, W))] = (Rest.At[size_t(Ride::On(J::FarmL, W))] + Rest.At[size_t(Ride::On(J::HandL, W))]) * .5;
	Lips = Ride::EyesOf(Rest) + Ride::Vec{0, -.066, -.030}; bGood = true;
}
void FRideBones::Kiss(const USkeletalMesh* Face)
{
	if (!Face || !bGood) return; const FReferenceSkeleton& R = Face->GetRefSkeleton(); const TArray<FTransform>& Local = R.GetRefBonePose(); TArray<FTransform> At; At.SetNum(Local.Num()); int32 N = 0; Ride::Vec Sum; double Front = 1e9;
	for (int32 K = 0; K < Local.Num(); K++)
	{
		const int32 P = R.GetParentIndex(K); At[K] = P == INDEX_NONE ? Local[K] : Local[K] * At[P]; const FString Is = R.GetBoneName(K).ToString(); if (!Is.StartsWith(TEXT("FACIAL_C_LipUpper")) && !Is.StartsWith(TEXT("FACIAL_C_LipLower"))) continue;
		const FVector V = At[K].GetLocation(); const Ride::Vec Q{(V | Right) / 100, (V | Up) / 100, -(V | Fwd) / 100}; Sum += Q; Front = FMath::Min(Front, Q.Z); N++;
	}
	if (!N) { UE_LOG(LogTemp, Warning, TEXT("Ride: %s has no lips by name; a cigarette goes to where they usually are"), *Face->GetName()); return; }
	const Ride::Vec M{Sum.X / N, Sum.Y / N, Front}; if ((M - Lips).Length() < .12) Lips = M; else UE_LOG(LogTemp, Warning, TEXT("Ride: the lips of %s lie %.0f mm from where lips are, not used"), *Face->GetName(), (M - Lips).Length() * 1000);
}

FTransform FRideBones::InWorld(const Ride::Frame3& B) const
{
	const auto W = [](const Ride::Vec& V) { return FVector(V.X, V.Z, V.Y); }; const FVector R = W(B.Right), U = W(B.Up), F = -W(B.Out); const auto Axis = [&](const FVector& A) { return R * (Right | A) + U * (Up | A) + F * (Fwd | A); };
	return FTransform(FMatrix(Axis(FVector::XAxisVector), Axis(FVector::YAxisVector), Axis(FVector::ZAxisVector), FVector::ZeroVector).ToQuat(), W(B.At) * 100);
}

void FRideAnimProxy::PreUpdate(UAnimInstance* Of, float Seconds) { FAnimInstanceProxy::PreUpdate(Of, Seconds); const URideAnim* A = CastChecked<URideAnim>(Of); Now = A->Want; bOn = A->bOn && A->Bones.bGood; if (bOn && Bones.Of.Num() == 0) Bones = A->Bones; }
bool FRideAnimProxy::Evaluate(FPoseContext& Out)
{
	Out.ResetToRefPose(); if (!bOn) return true;
	// Joints of ours take their place and turn in the mesh's space; whatever hangs between or below them goes along as it did at rest.
	const FBoneContainer& C = Out.Pose.GetBoneContainer(); const int32 N = Out.Pose.GetNumBones(); TArray<FTransform, TInlineAllocator<256>> Rest, New; Rest.SetNum(N); New.SetNum(N); TMap<int32, int32, TInlineSetAllocator<64>> Mine; for (int32 K = 0; K < Bones.Of.Num(); K++) if (Bones.Of[K] != INDEX_NONE) Mine.Add(Bones.Of[K], K);
	for (const FCompactPoseBoneIndex B : Out.Pose.ForEachBoneIndex())
	{
		const int32 I = B.GetInt(); const FCompactPoseBoneIndex P = Out.Pose.GetParentBoneIndex(B); const FTransform Local = Out.Pose[B]; const bool bRoot = P.GetInt() == INDEX_NONE; Rest[I] = bRoot ? Local : Local * Rest[P.GetInt()]; New[I] = bRoot ? Local : Local * New[P.GetInt()];
		if (const int32* K = Mine.Find(C.MakeMeshPoseIndex(B).GetInt())) { New[I].SetRotation((Bones.ToMesh(Now.Turn[size_t(*K)]) * Rest[I].GetRotation()).GetNormalized()); New[I].SetLocation(Bones.ToMesh(Now.At[size_t(*K)]) * 100); }
	}
	for (const FCompactPoseBoneIndex B : Out.Pose.ForEachBoneIndex()) { const FCompactPoseBoneIndex P = Out.Pose.GetParentBoneIndex(B); Out.Pose[B] = P.GetInt() == INDEX_NONE ? New[B.GetInt()] : New[B.GetInt()].GetRelativeTransform(New[P.GetInt()]); }
	Out.Pose.NormalizeRotations(); return true;
}

void URideAnim::NativeInitializeAnimation() { Super::NativeInitializeAnimation(); if (const USkeletalMeshComponent* C = GetSkelMeshComponent()) Bones.Learn(C->GetSkeletalMeshAsset()); }
URideAnim* URideAnim::TakeOver(USkeletalMeshComponent* Body)
{
	if (!Body || !Body->GetSkeletalMeshAsset()) return nullptr; Body->SetAnimationMode(EAnimationMode::AnimationBlueprint); Body->SetAnimInstanceClass(StaticClass()); Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered; URideAnim* A = Cast<URideAnim>(Body->GetAnimInstance()); if (!A || !A->Bones.bGood) return nullptr;
	if (const AActor* Of = Body->GetOwner()) { TArray<USkeletalMeshComponent*> All; Of->GetComponents(All); for (USkeletalMeshComponent* C : All) if (C != Body && C->IsAttachedTo(Body)) { C->SetLeaderPoseComponent(Body); } } return A;
}

// ---- The mouth
URideMouth* URideMouth::TakeOver(USkeletalMeshComponent* Face, USkeletalMeshComponent* Body, const FRideBones& Bones)
{
	if (!Face || !Body || !Bones.bGood || !Face->GetSkeletalMeshAsset() || !Body->GetSkeletalMeshAsset()) return nullptr; const FReferenceSkeleton &F = Face->GetSkeletalMeshAsset()->GetRefSkeleton(), &B = Body->GetSkeletalMeshAsset()->GetRefSkeleton(); const int32 Jaw = F.FindBoneIndex(TEXT("FACIAL_C_Jaw")), Head = F.FindBoneIndex(TEXT("head")); if (Jaw == INDEX_NONE || Head == INDEX_NONE || B.FindBoneIndex(TEXT("head")) == INDEX_NONE) return nullptr;
	Face->SetLeaderPoseComponent(nullptr); Face->SetDisablePostProcessBlueprint(true); Face->SetAnimationMode(EAnimationMode::AnimationBlueprint); Face->SetAnimInstanceClass(StaticClass()); URideMouth* M = Cast<URideMouth>(Face->GetAnimInstance()); if (!M) { Face->SetLeaderPoseComponent(Body); return nullptr; }
	M->Body = Body; M->Jaw = Jaw; M->Head = Head; M->Right = Bones.Right; M->Up = Bones.Up; M->Fwd = Bones.Fwd; M->Shared.Reset(); for (int32 K = 0; K < F.GetNum(); K++) if (const int32 O = B.FindBoneIndex(F.GetBoneName(K)); O != INDEX_NONE) M->Shared.Emplace(K, O); M->Chin.Reset(); for (const TCHAR* N : {TEXT("FACIAL_C_Jaw"), TEXT("FACIAL_C_TeethLower"), TEXT("FACIAL_C_LowerLipRotation"), TEXT("FACIAL_C_Tongue1")}) if (const int32 K = F.FindBoneIndex(N); K != INDEX_NONE) M->Chin.Add(K);
	Face->AddTickPrerequisiteComponent(Body); return M;
}
void URideMouth::GiveBack() { USkeletalMeshComponent* Face = GetSkelMeshComponent(); if (Face && Body.IsValid()) { Face->RemoveTickPrerequisiteComponent(Body.Get()); Face->SetLeaderPoseComponent(Body.Get()); } }

void FRideMouthProxy::PreUpdate(UAnimInstance* Of, float Seconds)
{
	FAnimInstanceProxy::PreUpdate(Of, Seconds); const URideMouth* M = CastChecked<URideMouth>(Of); Open = M->Open; Jaw = M->Jaw; Head = M->Head; Chin = M->Chin; Right = M->Right; Up = M->Up; Fwd = M->Fwd; Lead.Reset(); if (const USkeletalMeshComponent* B = M->Body.Get()) { const TArray<FTransform>& T = B->GetComponentSpaceTransforms(); for (const TPair<int32, int32>& S : M->Shared) if (T.IsValidIndex(S.Value)) Lead.Add(S.Key, T[S.Value]); }
}
bool FRideMouthProxy::Evaluate(FPoseContext& Out)
{
	Out.ResetToRefPose(); if (!Lead.Num()) return true; const FBoneContainer& C = Out.Pose.GetBoneContainer(); const int32 N = Out.Pose.GetNumBones(); TArray<FTransform> Rest, New; Rest.SetNum(N); New.SetNum(N); TArray<bool> Turned; Turned.Init(false, N); FQuat Turn = FQuat::Identity; FVector Hinge = FVector::ZeroVector; bool bHinge = false;
	const auto Walk = [&](bool bMoves) // from the root outwards: with the body where it has the bone, otherwise as at rest on the bone before it
	{
		for (const FCompactPoseBoneIndex B : Out.Pose.ForEachBoneIndex())
		{
			const int32 I = B.GetInt(), Of = C.MakeMeshPoseIndex(B).GetInt(); const FCompactPoseBoneIndex P = Out.Pose.GetParentBoneIndex(B); const bool bRoot = P.GetInt() == INDEX_NONE; if (!bMoves) Rest[I] = bRoot ? Out.Pose[B] : Out.Pose[B] * Rest[P.GetInt()]; New[I] = bRoot ? Out.Pose[B] : Out.Pose[B] * New[P.GetInt()]; if (const FTransform* L = Lead.Find(Of)) New[I] = *L;
			if (!bMoves) { if (Of == Head) { const FQuat Q = (New[I].GetRotation() * Rest[I].GetRotation().Inverse()).GetNormalized(); const FVector Axis = Q.RotateVector(Right); Turn = FQuat(Axis, FMath::DegreesToRadians(7.5) * Open); if ((Turn.RotateVector(Q.RotateVector(Fwd)) | Q.RotateVector(Up)) > 0) Turn = Turn.Inverse(); /* the chin goes down */ } if (Of == Jaw) { Hinge = New[I].GetLocation(); bHinge = true; } continue; }
			Turned[I] = !bRoot && Turned[P.GetInt()]; if (!Turned[I] && bHinge && Chin.Contains(Of)) { Turned[I] = true; New[I].SetLocation(Hinge + Turn.RotateVector(New[I].GetLocation() - Hinge)); New[I].SetRotation((Turn * New[I].GetRotation()).GetNormalized()); }
		}
	};
	Walk(false); Walk(true); for (const FCompactPoseBoneIndex B : Out.Pose.ForEachBoneIndex()) { const FCompactPoseBoneIndex P = Out.Pose.GetParentBoneIndex(B); Out.Pose[B] = P.GetInt() == INDEX_NONE ? New[B.GetInt()] : New[B.GetInt()].GetRelativeTransform(New[P.GetInt()]); }
	Out.Pose.NormalizeRotations(); return true;
}
