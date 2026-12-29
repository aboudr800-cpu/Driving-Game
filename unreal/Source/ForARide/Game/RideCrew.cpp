#include "Game/RideCrew.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Game/RideBody.h"
#include "Game/RideCar.h"
#include "Game/RideParty.h"
#include "Game/RideUnits.h"
#include "GameFramework/PlayerController.h"
#include "Sound/RideSound.h"

// ---- a voice
URideVoice::URideVoice(const FObjectInitializer& I) : Super(I) { NumChannels = 1; bAutoActivate = false; }
bool URideVoice::Init(int32& SampleRate) { NumChannels = 1; Step = double(URideParty::VoiceRate) / FMath::Max(1, SampleRate); return true; }
void URideVoice::Add(const TArray<int16>& Sound) { const FScopeLock L(&Door); if (At > 48000) { Kept.RemoveAt(0, At); At = 0; } if (Kept.Num() - At > URideParty::VoiceRate) { Kept.Reset(); At = 0; } for (const int16 S : Sound) Kept.Add(float(S) / 32768.f); } // never more than a second behind
int32 URideVoice::OnGenerateAudio(float* Out, int32 N)
{
	const FScopeLock L(&Door); const int32 Left = Kept.Num() - At; if (!bRuns) bRuns = Left > URideParty::VoiceRate / 12; if (!bRuns) { FMemory::Memzero(Out, N * sizeof(float)); return N; } // a twelfth of a second in hand, so that a late piece leaves no gap
	const float K = Loud; for (int32 I = 0; I < N; I++) { if (At + 1 >= Kept.Num()) { bRuns = false; for (; I < N; I++) Out[I] = 0; break; } Out[I] = FMath::Lerp(Kept[At], Kept[At + 1], float(Part)) * K; Part += Step; while (Part >= 1) { Part -= 1; At++; } } return N;
}

// ---- everybody
void FRideCrew::Open(AActor* Owner, const FString& Map) { Of = Owner; Map_ = Map; }
void FRideCrew::Drop(FMate& M) { if (M.Car) { M.Car->LetGo(); M.Car->Destroy(); } if (M.Person) M.Person->Destroy(); if (M.Voice) M.Voice->DestroyComponent(); if (M.Hands) M.Hands->Close(); if (M.Phone) M.Phone->DestroyComponent(); M = FMate(); }
void FRideCrew::Close() { for (FMate& M : Mates) Drop(M); Mates.Reset(); Of = nullptr; }
void FRideCrew::Quiet() { for (FMate& M : Mates) if (M.Car) M.Car->Hush(); }
void FRideCrew::AddReferencedObjects(FReferenceCollector& C) { for (FMate& M : Mates) { C.AddReferencedObject(M.Car); C.AddReferencedObject(M.Person); C.AddReferencedObject(M.Body); C.AddReferencedObject(M.Move); C.AddReferencedObject(M.Voice); C.AddReferencedObject(M.Phone); } }

// Their body: a MetaHuman called Friend1 to Friend4, or Friend, or one of the two men of the gas stations until there are any (tools/unreal/HOME.md).
void FRideCrew::Bring(FMate& M, int32 Nr)
{
	UWorld* World = Of.IsValid() ? Of->GetWorld() : nullptr; if (!World) return; UClass* C = nullptr; for (const FString& N : {FString::Printf(TEXT("Friend%d"), Nr), FString(TEXT("Friend")), FString(Nr % 2 ? TEXT("Dealer") : TEXT("Clerk"))}) if (!C) C = LoadObject<UClass>(nullptr, *FString::Printf(TEXT("/Game/MetaHumans/%s/BP_%s.BP_%s_C"), *N, *N, *N), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!C) { if (!bMissed) UE_LOG(LogTemp, Warning, TEXT("No MetaHuman for a friend on foot yet: see HOME.md")); bMissed = true; return; }
	FActorSpawnParameters S; S.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn; M.Person = World->SpawnActor<AActor>(C, FTransform::Identity, S); if (!M.Person) return; M.Person->SetActorEnableCollision(false); TArray<USkeletalMeshComponent*> Skins; M.Person->GetComponents(Skins); for (USkeletalMeshComponent* B : Skins) if (B->GetName().Equals(TEXT("Body"))) M.Body = B; if (M.Body) M.Move = URideAnim::TakeOver(M.Body);
}
// What is in their hands, and the hands where it is: a bottle that goes to the lips and empties, a cigarette that burns down, the fan of money, the phone.
void FRideCrew::Hold(FMate& M, const Ride::Friend& F, Ride::Poser& Pose, const Ride::Frame3& Body, const Ride::Afoot& A, float Seconds, const FVector& Eye, URideSound* Ears)
{
	if (!M.Hands) { M.Hands = MakeUnique<FRideStore>(); M.Hands->OpenHands(Of.Get()); } Ride::Habits& H = M.Hands->Habits; if (M.Heard != F.HandsNr) { M.Heard = F.HandsNr; H.Follow(F.Hands); } const double Pitch = double(A.Pitch) + H.S.Pitch; const Ride::Frame3 In = Ride::EyesIn(Pose, Pitch); const Ride::Gaze G = Ride::GazeOf(Body, In);
	const bool bNear = (Ride::ToUnreal(G.At) - Eye).Size() < 500; const TSharedPtr<Ride::StepSound> S = bNear && Ears ? Ears->Steps() : nullptr; const double Fast = double(A.Speed); M.Hands->Theirs(G, F.Rides && F.Car ? F.Car->Vel : Ride::WayOf(double(A.Body), 0) * Fast, double(A.Y), Seconds, S.Get());
	Ride::HandGoal Right = H.S.Right; const bool bPhone = A.Hand == 1 || A.Hand == 2; if (bPhone && !M.Phone) if (UStaticMesh* Is = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Phone/SM_Phone.SM_Phone"), nullptr, LOAD_NoWarn | LOAD_Quiet)) { M.Phone = NewObject<UStaticMeshComponent>(Of.Get()); M.Phone->SetupAttachment(Of->GetRootComponent()); M.Phone->SetUsingAbsoluteLocation(true); M.Phone->SetUsingAbsoluteRotation(true); M.Phone->SetStaticMesh(Is); M.Phone->SetCollisionEnabled(ECollisionEnabled::NoCollision); M.Phone->RegisterComponent(); }
	if (bPhone) { Ride::Frame3 T; T.At = A.Hand == 2 ? Ride::Vec{.13, .03, -.52} : Ride::Vec{.05, -.15, -.33}; const Ride::Vec To = (T.At * -1.).Unit(); T.Out = To; T.Right = Ride::Vec{0, 1, 0}.Cross(To).Unit(); T.Up = To.Cross(T.Right); Right = Ride::HandOn(T, Ride::Holds::Phone, true); if (M.Phone) { const Ride::Frame3 W = Ride::InWorld(G, T); M.Phone->SetWorldLocationAndRotation(Ride::ToUnreal(W.At), FMatrix(-Ride::WayToUnreal(W.Out), Ride::WayToUnreal(W.Right), Ride::WayToUnreal(W.Up), FVector::ZeroVector).ToQuat()); } } // at arm's length for a picture of themselves; its screen to their eyes
	if (M.Phone) M.Phone->SetVisibility(bPhone); Ride::ArmsUp(Pose, H.S.Left, Right, In); if (H.S.Pitch != 0) Ride::LookAt(Pose, {0, 1.6 + FMath::Tan(Pitch) * 4, -4}, 1); M.Move->Set(Pose.S);
}
void FRideCrew::Walk(FMate& M, const Ride::Friend& F, URideParty& P, double Between, float Seconds, const FVector& Eye, URideSound* Ears, const FTransform& Mine)
{
	const bool bRides = F.Rides != 0, bOut = F.bWalks && F.bHere; if (!bOut) { if (M.Person) M.Person->SetActorHiddenInGame(true); if (M.Phone) M.Phone->SetVisibility(false); if (M.Hands) { M.Hands->Close(); M.Hands.Reset(); } return; } if (!M.Person && !bMissed) Bring(M, F.Nr); if (!M.Person || !M.Move || !M.Body) return; M.Person->SetActorHiddenInGame(false);
	const Ride::Afoot A = F.Shown(P.Now()); Ride::Poser Pose(M.Move->Bones.Rest); if (!bRides || A.What != Ride::Doing::Sitting)
	{
		if (A.Speed > .15f || A.Low > .05f) Ride::Walk(Pose, {A.Phase, A.Speed, A.Low, 0}, Time); else Ride::Stand(Pose, Time + F.Nr * 5); Ride::LookAt(Pose, {FMath::Sin(A.Body - A.Yaw) * 4, 1.6 + FMath::Tan(A.Pitch) * 4, -FMath::Cos(A.Body - A.Yaw) * 4}, .8); const double Cs = FMath::Cos(double(A.Body)), Sn = FMath::Sin(double(A.Body));
		Ride::Frame3 B; B.At = {A.X, A.Y, A.Z}; B.Right = {Cs, 0, -Sn}; B.Up = {0, 1, 0}; B.Out = {Sn, 0, Cs}; Hold(M, F, Pose, B, A, Seconds, Eye, Ears); M.Body->SetWorldTransform(M.Move->Bones.InWorld(B)); return;
	}
	// Along in somebody's car, on the seat beside the driver: ours, or another friend's.
	Ride::SitIn(Pose, Time + F.Nr * 3); Ride::LookAt(Pose, {FMath::Sin(Time * .13 + F.Nr) * 1.6, 1.0, -4}, .7); const Ride::Party& Room = *P.Room(); const Ride::CarPhysics* C = nullptr; FTransform At = Mine; if (F.Rides != Room.Me()) for (const auto& O : Room.All()) if (O->Id == F.Rides && O->Visible()) { C = O->Car.get(); At = FTransform(FQuat::Slerp(Ride::TurnToUnreal(C->PrevRot), Ride::TurnToUnreal(C->Rot), Between), FMath::Lerp(Ride::ToUnreal(C->PrevPos), Ride::ToUnreal(C->Pos), Between)); }
	const Ride::CarSpec* S = C ? &C->S : F.Rides == Room.Me() && Of.IsValid() ? CastChecked<ARideCar>(Of.Get())->Spec() : nullptr; if (!S) { M.Person->SetActorHiddenInGame(true); return; }
	const Ride::Vec Head = Pose.S.At[size_t(Ride::Joint::Head)]; const FVector Seat = FVector(-S->Wheelbase * (S->FrontWeight - .5) - S->Eye[2] - .09 + Head.Z, -S->Eye[0] - Head.X, S->Eye[1] - S->CgHeight - S->Drop - .07 - Head.Y) * 100; // the driver's eyes, mirrored; the head's joint lies behind and below them
	const FTransform B = FTransform(Seat) * At; const FVector X = B.GetUnitAxis(EAxis::X), Y = B.GetUnitAxis(EAxis::Y), Z = B.GetUnitAxis(EAxis::Z); const auto Back = [](const FVector& V) { return Ride::Vec{V.Y, V.Z, -V.X}; }; Ride::Frame3 Fr; Fr.At = Ride::FromUnreal(B.GetLocation()); Fr.Right = Back(Y); Fr.Up = Back(Z); Fr.Out = Back(-X); Hold(M, F, Pose, Fr, A, Seconds, Eye, Ears); M.Body->SetWorldTransform(M.Move->Bones.InWorld(Fr));
}

void FRideCrew::Show(URideParty& P, double Between, float Seconds, const FVector& Eye, const FVector& Right, URideSound* Ears, const FTransform& Mine)
{
	Time += double(Seconds); Ride::Party* Room = P.Room(); UWorld* World = Of.IsValid() ? Of->GetWorld() : nullptr; for (int32 K = Mates.Num(); K-- > 0;) if (!Room || !Room->Find(Mates[K].Id)) { Drop(Mates[K]); Mates.RemoveAt(K); } if (!Room || !World) { P.Voices.Reset(); return; }
	for (const auto& F : Room->All())
	{
		FMate* M = Mates.FindByPredicate([&F](const FMate& O) { return O.Id == F->Id; }); if (!M) { M = &Mates.AddDefaulted_GetRef(); M->Id = F->Id; }
		if (F->Visible() && !M->Car) { M->Car = World->SpawnActorDeferred<ARideCar>(ARideCar::StaticClass(), FTransform::Identity, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn); if (M->Car) { M->Car->bGhost = true; M->Car->AutoPossessPlayer = EAutoReceiveInput::Disabled; M->Car->MapName = Map_; M->Car->FinishSpawning(FTransform::Identity); } }
		if (M->Car) M->Car->Follow_(F->Visible() ? F->Car.get() : nullptr, *F, M->Dressed != F->Dressed, Between, Seconds, Eye, Right, Ears); if (F->Visible()) M->Dressed = F->Dressed; F->Door.Heard.clear(); Walk(*M, *F, P, Between, Seconds, Eye, Ears, Mine);
		const double Far = F->Visible() ? (Ride::ToUnreal(F->bWalks && !F->Rides ? Ride::Vec{F->Feet.X, F->Feet.Y + 1.6, F->Feet.Z} : F->Car->Pos) - Eye).Size() / 100 : 1000; if (M->Voice) M->Voice->SetLoudness(float(FMath::Clamp(1.2 / (1 + Far / 12), .45, 1.0)));
	}
	for (const URideParty::FSaid& S : P.Voices) if (FMate* M = Mates.FindByPredicate([&S](const FMate& O) { return O.Id == S.Who; })) { if (!M->Voice) { M->Voice = NewObject<URideVoice>(Of.Get()); M->Voice->SetupAttachment(Of->GetRootComponent()); M->Voice->RegisterComponent(); M->Voice->Initialize(); M->Voice->Start(); } M->Voice->Add(S.Sound); } P.Voices.Reset();
}

// Where on the screen each name belongs.
void FRideCrew::Tags(URideParty& P, const APlayerController& C, const Ride::CarPhysics& Mine, Ride::CrewState& Out) const
{
	const Ride::Party* Room = P.Room(); Out.Friends.clear(); if (!Room) return; Ride::RoomView V; Ride::Choices None; P.Fill(V, None, Mine); int32 Wx = 0, Wy = 0; C.GetViewportSize(Wx, Wy); FVector Eye; FRotator Way; C.GetPlayerViewPoint(Eye, Way);
	for (const auto& F : Room->All()) { Ride::CrewState::Tag T; T.Name = F->Name; T.Far = 1e9; for (const auto& W : V.Friends) if (W.Nr == F->Nr) { T.Paint = W.Paint; T.bTalks = W.bTalks; } if (F->Visible() && Wx > 0 && Wy > 0) { const bool bFeet = F->bWalks && !F->Rides; const Ride::Vec At = bFeet ? Ride::Vec{F->Feet.X, F->Feet.Y + 1.95, F->Feet.Z} : F->Car->Pos + Ride::Vec{0, F->Car->S.Height - F->Car->S.CgHeight + .3, 0}; const FVector To = Ride::ToUnreal(At); T.Far = (To - Eye).Size() / 100; FVector2D S; T.bShown = FVector::DotProduct(To - Eye, Way.Vector()) > 0 && C.ProjectWorldLocationToScreen(To, S, true) && Room->Me() != F->Rides; T.X = S.X / Wx; T.Y = S.Y / Wy; } Out.Friends.push_back(T); }
}
