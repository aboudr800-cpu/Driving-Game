#include "Game/RideCrew.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Game/RideBody.h"
#include "Game/RideCar.h"
#include "Game/RideParty.h"
#include "People/AtTable.h"
#include "Game/RideUnits.h"
#include "GameFramework/PlayerController.h"
#include "Sound/RideSound.h"

// ---- a voice
URideVoice::URideVoice(const FObjectInitializer& I) : Super(I) { NumChannels = 2; bAutoActivate = false; }
bool URideVoice::Init(int32& SampleRate) { NumChannels = 2; Step = double(URideParty::VoiceRate) / FMath::Max(1, SampleRate); Way = MakeUnique<Ride::VoiceAir>(double(FMath::Max(1, SampleRate))); return true; }
void URideVoice::Add(const TArray<int16>& Sound) { const FScopeLock L(&Door); if (At > 48000) { Kept.RemoveAt(0, At); At = 0; } if (Kept.Num() - At > URideParty::VoiceRate) { Kept.Reset(); At = 0; } for (const int16 S : Sound) Kept.Add(float(S) / 32768.f); } // never more than a second behind
int32 URideVoice::OnGenerateAudio(float* Out, int32 N)
{
	const FScopeLock L(&Door); const int32 Left = Kept.Num() - At; if (!bRuns) bRuns = Left > URideParty::VoiceRate / 12; if (!bRuns) { FMemory::Memzero(Out, N * sizeof(float)); return N; } // a twelfth of a second in hand, so that a late piece leaves no gap
	const int32 M = N / 2; Mono.SetNumZeroed(M, EAllowShrinking::No); for (int32 I = 0; I < M; I++) { if (At + 1 >= Kept.Num()) { bRuns = false; for (; I < M; I++) Mono[I] = 0; break; } Mono[I] = FMath::Lerp(Kept[At], Kept[At + 1], float(Part)); Part += Step; while (Part >= 1) { Part -= 1; At++; } } if (Way) Way->Run(Mono.GetData(), Out, M); return N;
}

// ---- everybody
void FRideCrew::Open(AActor* Owner, const FString& Map) { Of = Owner; Map_ = Map; }
void FRideCrew::Drop(FMate& M) { if (M.Car) { M.Car->LetGo(); M.Car->Destroy(); } M.Person.Reset(); if (M.Voice) M.Voice->DestroyComponent(); if (M.Hands) M.Hands->Close(); if (M.Phone) M.Phone->DestroyComponent(); M = FMate(); }
void FRideCrew::Close() { for (FMate& M : Mates) Drop(M); Mates.Reset(); Of = nullptr; }
ARideCar* FRideCrew::Led(URideParty& P, Ride::Vec& At) const { if (Ride::Party* Room = P.Room()) for (const FMate& M : Mates) if (const Ride::Friend* F = Room->Find(M.Id); F && M.Car && F->Visible() && F->bWalks && !F->Rides && F->Car->Vel.Length() > .4) { At = F->Car->Pos; return M.Car; } return nullptr; }
void FRideCrew::Cars(TArray<FRideEffectCar>& Out) const { for (const FMate& M : Mates) if (M.Car && M.Car->Spec() && !M.Car->IsHidden()) Out.Add(M.Car->Effect(1000 + M.Id)); }
void FRideCrew::AddReferencedObjects(FReferenceCollector& C) { for (FMate& M : Mates) { C.AddReferencedObject(M.Car); C.AddReferencedObject(M.Voice); C.AddReferencedObject(M.Phone); } }

// What is in their hands, and the hands where it is: a bottle that goes to the lips and empties, a cigarette that burns down, the fan of money, the phone.
void FRideCrew::Hold(FMate& M, const Ride::Friend& F, Ride::Poser& Pose, const Ride::Frame3& Body, const Ride::Afoot& A, float Seconds, const FVector& Eye, URideSound* Ears)
{
	if (!M.Hands) { M.Hands = MakeUnique<FRideStore>(); M.Hands->OpenHands(Of.Get()); } Ride::Habits& H = M.Hands->Habits; if (M.Heard != F.HandsNr) { M.Heard = F.HandsNr; H.Follow(F.Hands); } const double Pitch = double(A.Pitch) + H.S.Pitch; const double Tall = M.Person->TallNow();
	if (H.S.Pitch != 0) Ride::LookAt(Pose, {0, 1.6 + FMath::Tan(Pitch) * 4, -4}, 1); /* first the head goes back, then the hands go to it */ Ride::Frame3 In = Ride::EyesIn(Pose, Pitch); if (const FRideBones* const B = M.Person->Bones()) In = Ride::Between(In, Ride::FaceIn(Pose, B->Lips, Pitch, Tall), H.AtLips()); const Ride::Gaze G = Ride::GazeOf(Body, In, Tall); // what they hold lies in the world at its true size, so it has to know how tall they are: smaller people smoked at their forehead
	const bool bNear = (Ride::ToUnreal(G.At) - Eye).Size() < 500; const TSharedPtr<Ride::StepSound> S = bNear && Ears ? Ears->Steps() : nullptr; const double Fast = double(A.Speed); M.Hands->Theirs(G, F.Rides && F.Car ? F.Car->Vel : Ride::WayOf(double(A.Body), 0) * Fast, double(A.Y), Seconds, S.Get(), &Eye);
	Ride::HandGoal Right = H.S.Right; const bool bPhone = A.Hand == 1 || A.Hand == 2; if (bPhone && !M.Phone) if (UStaticMesh* Is = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Phone/SM_Phone.SM_Phone"), nullptr, LOAD_NoWarn | LOAD_Quiet)) { M.Phone = NewObject<UStaticMeshComponent>(Of.Get()); M.Phone->SetupAttachment(Of->GetRootComponent()); M.Phone->SetUsingAbsoluteLocation(true); M.Phone->SetUsingAbsoluteRotation(true); M.Phone->SetStaticMesh(Is); M.Phone->SetCollisionEnabled(ECollisionEnabled::NoCollision); M.Phone->RegisterComponent(); }
	if (bPhone) { Ride::Frame3 T; T.At = A.Hand == 2 ? Ride::Vec{.13, -.04, -.40} : Ride::Vec{.05, -.15, -.33}; const Ride::Vec To = (T.At * -1.).Unit(); T.Out = To; T.Right = Ride::Vec{0, 1, 0}.Cross(To).Unit(); T.Up = To.Cross(T.Right); Right = Ride::HandOn(T, Ride::Holds::Phone, true); if (M.Phone) { const Ride::Frame3 W = Ride::InWorld(G, T); M.Phone->SetWorldLocationAndRotation(Ride::ToUnreal(W.At), FMatrix(-Ride::WayToUnreal(W.Out), Ride::WayToUnreal(W.Right), Ride::WayToUnreal(W.Up), FVector::ZeroVector).ToQuat()); } } // at arm's length for a picture of themselves; its screen to their eyes
	if (M.Phone) M.Phone->SetVisibility(bPhone); Ride::HandGoal Left = H.S.Left; Left.Wrist = Left.Wrist * (1 / Tall); Right.Wrist = Right.Wrist * (1 / Tall); Ride::ArmsUp(Pose, Left, Right, In);
}
void FRideCrew::Walk(FMate& M, const Ride::Friend& F, URideParty& P, double Between, float Seconds, const FVector& Eye, URideSound* Ears, const FTransform& Mine)
{
	const bool bRides = F.Rides != 0, bOut = F.bWalks && F.bHere; if (!bOut) { const bool bDrives = F.bHere && F.Visible() && M.Car && M.Car->Spec() && (M.Car->GetActorLocation() - Eye).Size() < 6000; if (bDrives) { if (!M.Person) M.Person = MakeUnique<FRidePerson>(); if (M.Looks != F.Dressed || !*M.Person) { M.Looks = F.Dressed; Ride::Choices Its; Its.Read(F.Wears); M.Person->Bring(Of->GetWorld(), Its.Me, F.Nr); } if (*M.Person) M.Car->AtWheel(*M.Person, M.Holds, Seconds, false); } else if (M.Person) M.Person->Show(false); if (M.Phone) M.Phone->SetVisibility(false); if (M.Hands) { M.Hands->Close(); M.Hands.Reset(); } return; } if (!M.Person) M.Person = MakeUnique<FRidePerson>(); if (M.Looks != F.Dressed || !*M.Person) { M.Looks = F.Dressed; Ride::Choices Its; Its.Read(F.Wears); if (!M.Person->Bring(Of->GetWorld(), Its.Me, F.Nr) && !M.Person->Soon() && !bMissed) { bMissed = true; UE_LOG(LogTemp, Warning, TEXT("No people for friends on foot yet: tools/unreal/unreal_humans.py")); } } if (!*M.Person) return; M.Person->Show(true); M.Person->Headless(false);
	const Ride::Afoot A = F.Shown(P.Now()); Ride::Poser Pose(*M.Person->Rest()); if (!bRides || A.What != Ride::Doing::Sitting)
	{
		const bool bDice = A.What == Ride::Doing::AtTable && A.Low > .5f, bSits = A.What == Ride::Doing::AtTable && !bDice; M.Sits = FMath::FInterpConstantTo(M.Sits, bSits ? 1. : 0., double(Seconds), 1.1); if (M.Sits > 0) Ride::SitAt(Pose, Time + F.Nr * 5, M.Sits); /* on a chair of the casino */ else if (bDice) Ride::PoseIn(Pose, Ride::InRoom::Dice, {}, 0, Time + F.Nr * 5, 0, {0, .9, -1.2}); else if (A.Speed > .15f || A.Low > .05f) Ride::Walk(Pose, {A.Phase, A.Speed, A.Low, 0}, Time); else Ride::Stand(Pose, Time + F.Nr * 5); Ride::LookAt(Pose, {FMath::Sin(A.Body - A.Yaw) * 4, 1.6 + FMath::Tan(A.Pitch) * 4, -FMath::Cos(A.Body - A.Yaw) * 4}, .8); const double Cs = FMath::Cos(double(A.Body)), Sn = FMath::Sin(double(A.Body));
		Ride::Frame3 B; B.At = {A.X, A.Y, A.Z}; B.Right = {Cs, 0, -Sn}; B.Up = {0, 1, 0}; B.Out = {Sn, 0, Cs}; Hold(M, F, Pose, B, A, Seconds, Eye, Ears); M.Person->Move(Pose, B); return;
	}
	// Along in somebody's car, on the seat beside the driver or in the back: ours, or another friend's.
	if (A.Seat > 1) Ride::SitAt(Pose, Time + F.Nr * 3, 1); /* knees up: there is less room behind */ else Ride::SitIn(Pose, Time + F.Nr * 3); Ride::LookAt(Pose, {FMath::Sin(Time * .13 + F.Nr) * 1.6, 1.0, -4}, .7); const Ride::Party& Room = *P.Room(); const Ride::CarPhysics* C = nullptr; FTransform At = Mine; if (F.Rides != Room.Me()) for (const auto& O : Room.All()) if (O->Id == F.Rides && O->Visible()) { C = O->Car.get(); At = FTransform(FQuat::Slerp(Ride::TurnToUnreal(C->PrevRot), Ride::TurnToUnreal(C->Rot), Between), FMath::Lerp(Ride::ToUnreal(C->PrevPos), Ride::ToUnreal(C->Pos), Between)); }
	const Ride::CarSpec* S = C ? &C->S : F.Rides == Room.Me() && Of.IsValid() ? CastChecked<ARideCar>(Of.Get())->Spec() : nullptr; if (!S) { M.Person->Show(false); return; }
	const Ride::Vec Head = Pose.S.At[size_t(Ride::Joint::Head)]; const Ride::Vec Eyes_ = Ride::SeatOf(*S, FMath::Max(1, int(A.Seat))); const FVector Seat = FVector(-S->Wheelbase * (S->FrontWeight - .5) - Eyes_.Z - .09 + Head.Z, Eyes_.X - Head.X, Eyes_.Y - S->CgHeight - S->Drop - .07 - Head.Y) * 100; // the driver's eyes, mirrored; the head's joint lies behind and below them
	const FTransform B = FTransform(Seat) * At; const FVector X = B.GetUnitAxis(EAxis::X), Y = B.GetUnitAxis(EAxis::Y), Z = B.GetUnitAxis(EAxis::Z); const auto Back = [](const FVector& V) { return Ride::FromUnreal(V * 100); }; /* the world's axes, not the car's */ Ride::Frame3 Fr; Fr.At = Ride::FromUnreal(B.GetLocation()); Fr.Right = Back(Y); Fr.Up = Back(Z); Fr.Out = Back(-X); Hold(M, F, Pose, Fr, A, Seconds, Eye, Ears); M.Person->Move(Pose, Fr);
}

void FRideCrew::Show(URideParty& P, double Between, float Seconds, const FVector& Eye, const FVector& Right, URideSound* Ears, const FTransform& Mine)
{
	Time += double(Seconds); Ride::Party* Room = P.Room(); UWorld* World = Of.IsValid() ? Of->GetWorld() : nullptr; for (int32 K = Mates.Num(); K-- > 0;) if (!Room || !Room->Find(Mates[K].Id)) { if (Ears) Ears->Music()->Forget(Mates[K].Id); Drop(Mates[K]); Mates.RemoveAt(K); } if (!Room || !World) { P.Voices.Reset(); P.Tunes.Reset(); return; }
	const TSharedPtr<Ride::Radios> Air = Ears ? Ears->Music() : nullptr; const double Eyes = FMath::Atan2(-Ride::FromUnreal(Right * 100).Z, Ride::FromUnreal(Right * 100).X); // which way the listener looks
	for (const auto& F : Room->All())
	{
		FMate* M = Mates.FindByPredicate([&F](const FMate& O) { return O.Id == F->Id; }); if (!M) { M = &Mates.AddDefaulted_GetRef(); M->Id = F->Id; }
		if (F->Visible() && !M->Car) { M->Car = World->SpawnActorDeferred<ARideCar>(ARideCar::StaticClass(), FTransform::Identity, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn); if (M->Car) { M->Car->bGhost = true; M->Car->AutoPossessPlayer = EAutoReceiveInput::Disabled; M->Car->MapName = Map_; M->Car->FinishSpawning(FTransform::Identity); } }
		if (M->Car) M->Car->Follow_(F->Visible() ? F->Car.get() : nullptr, *F, M->Dressed != F->Dressed, Between, Seconds, Eye, Right, Ears); if (F->Visible()) M->Dressed = F->Dressed; F->Door.Heard.clear(); Walk(*M, *F, P, Between, Seconds, Eye, Ears, Mine);
		if (M->Voice) { const FVector To = F->Visible() ? Ride::ToUnreal(F->bWalks && !F->Rides ? Ride::Vec{F->Feet.X, F->Feet.Y + 1.6, F->Feet.Z} : F->Car->Pos) - Eye : FVector(1e6); const bool bBeside = (Along && Along == F->Nr) || F->Rides == Room->Me(); Ride::VoiceAt V; V.bRadio = (F->How & Ride::ByRadio) && Ride::ChannelOf(F->How) == Channel; V.bNear = (F->How & Ride::ByAir) != 0; V.Far = bBeside ? .8 : To.Size() / 100; V.Right = bBeside ? 0 : FVector::DotProduct(To.GetSafeNormal(), Right); V.Open = bBeside ? 1 : (Window + (F->bWalks && !F->Rides ? 1 : FMath::Max(F->Last.Window, FMath::Max(F->Door.At(0), F->Door.At(1))))) / 2; M->Voice->Set(V); }
		// Their music: out of their car or, at their party, out of their house, one place in the world, or all around whoever sits in it with them.
		if (Air) { Ride::StereoAt S; const Ride::CarPhysics* C = F->Visible() ? F->Car.get() : nullptr; bool bIn = C && Along == F->Nr; Ride::Vec Desk; if (Booth && Booth(F->Id, Desk, bIn, Eye)) { C = nullptr; const Ride::Vec To = Desk - Ride::FromUnreal(Eye), Way{-FMath::Sin(Eyes), 0, -FMath::Cos(Eyes)}; S.Right = To.X * FMath::Cos(Eyes) - To.Z * FMath::Sin(Eyes); S.Ahead = To.Dot(Way); S.Far = To.Length(); S.Open = .2; S.Side = 1; S.Loud = F->Loud; S.Shut = Shut; } if (C && !bIn) { const Ride::Vec To = Ride::FromUnreal(FMath::Lerp(Ride::ToUnreal(C->PrevPos), Ride::ToUnreal(C->Pos), Between) - Eye), Way{-FMath::Sin(Eyes), 0, -FMath::Cos(Eyes)}; S.Right = To.X * FMath::Cos(Eyes) - To.Z * FMath::Sin(Eyes); S.Ahead = To.Dot(Way); S.Far = To.Length(); S.Open = FMath::Max(F->Last.Window, FMath::Max(F->Door.At(0), F->Door.At(1))); const double L = To.Dot(C->Fwd) / FMath::Max(1.0, S.Far); S.Side = FMath::Sqrt(FMath::Max(0.0, 1 - L * L)); S.Loud = F->Loud; S.Shut = Shut; } Air->Of(F->Id)->Put(S, bIn ? FMath::Pow(FMath::Clamp(F->Loud, 0.0, 1.5), 1.6) * .85 : 0); }
	}
	for (const URideParty::FSaid& S : P.Voices) if (FMate* M = Mates.FindByPredicate([&S](const FMate& O) { return O.Id == S.Who; })) { if (!M->Voice) { M->Voice = NewObject<URideVoice>(Of.Get()); M->Voice->SetupAttachment(Of->GetRootComponent()); M->Voice->RegisterComponent(); M->Voice->Initialize(); M->Voice->Start(); } M->Voice->Add(S.Sound); } P.Voices.Reset(); for (const URideParty::FTune& T : P.Tunes) if (Air) Air->Of(T.Who)->Line.Hear({T.Piece.GetData(), size_t(T.Piece.Num())}); P.Tunes.Reset();
}

// Where on the screen each name belongs.
void FRideCrew::Tags(URideParty& P, const APlayerController& C, const Ride::CarPhysics& Mine, Ride::CrewState& Out) const
{
	const Ride::Party* Room = P.Room(); Out.Friends.clear(); if (!Room) return; Ride::RoomView V; Ride::Choices None; P.Fill(V, None, Mine); int32 Wx = 0, Wy = 0; C.GetViewportSize(Wx, Wy); FVector Eye; FRotator Way; C.GetPlayerViewPoint(Eye, Way);
	for (const auto& F : Room->All()) { Ride::CrewState::Tag T; T.Name = F->Name; T.Far = 1e9; for (const auto& W : V.Friends) if (W.Nr == F->Nr) { T.Paint = W.Paint; T.bTalks = W.bTalks; } if (F->Visible() && Wx > 0 && Wy > 0) { const bool bFeet = F->bWalks && !F->Rides; const Ride::Vec At = bFeet ? Ride::Vec{F->Feet.X, F->Feet.Y + 1.95, F->Feet.Z} : F->Car->Pos + Ride::Vec{0, F->Car->S.Height - F->Car->S.CgHeight + .3, 0}; const FVector To = Ride::ToUnreal(At); T.Far = (To - Eye).Size() / 100; FVector2D S; T.bShown = FVector::DotProduct(To - Eye, Way.Vector()) > 0 && C.ProjectWorldLocationToScreen(To, S, true) && Room->Me() != F->Rides; T.X = S.X / Wx; T.Y = S.Y / Wy; } Out.Friends.push_back(T); }
}
