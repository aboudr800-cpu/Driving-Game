#include "Game/RideWheels.h"
#include "Async/Async.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/AssetManager.h"
#include "Engine/StaticMesh.h"
#include "Engine/StreamableManager.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Game/RidePaint.h"
#include "Game/RideSlot.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "StaticMeshAttributes.h"

using Ride::WheelPart; static constexpr int32 Parts = int32(WheelPart::Many);

static TArray<uint8> LoadRim(const FString& Name) { TArray<uint8> Raw; const FString File = FPaths::ProjectDir() / TEXT("Data/Rims") / Name + TEXT(".rim"); if (!FFileHelper::LoadFileToArray(Raw, *File)) UE_LOG(LogTemp, Warning, TEXT("No %s: run node tools/unreal/prepare.mjs wheels"), *File); return Raw; }

void FRideWheels::Order(int32 Car, const Ride::RimSet& Rims, const Ride::FitWith& With, const Ride::WheelLook& Look)
{
	const FWish Now{Car, Rims, With, Look}; if (Wish && *Wish == Now) return; Wish = Now; if (!bBusy) Launch();
}
void FRideWheels::Launch()
{
	bBusy = true; Making = Wish; { FScopeLock Hold(&Post->Lock); Post->Newest = Orders + 1; } Async(EAsyncExecution::ThreadPool, [Car = Wish->Car, Rims = Wish->Rims, With = Wish->With, Look = Wish->Look, Nr = ++Orders, To = Post]
	{
		FBox_ M = MakeShared<FMade, ESPMode::ThreadSafe>(); M->Order = Nr; M->Rims = Rims; M->Look = Look; Ride::RimFace Face; Ride::Caliper Brakes[2]; const TArray<uint8> Raw = LoadRim(UTF8_TO_TCHAR(Ride::RimStyles()[size_t(Rims.Style)].Id.c_str())), F = LoadRim(TEXT("caliper_front")), R = LoadRim(TEXT("caliper_rear"));
		M->bGood = Face.Read(Raw.GetData(), size_t(Raw.Num())) && Brakes[0].Read(F.GetData(), size_t(F.Num())) && Brakes[1].Read(R.GetData(), size_t(R.Num())); if (!M->bGood) { FScopeLock Hold(&To->Lock); if (!To->Last || To->Last->Order < Nr) To->Last = M; return; }
		for (int32 E = 0; E < 2; E++) M->At[E] = Ride::CornerOf(Car, &Rims, E, With);
		for (int32 I = 0; I < 4; I++) Ride::BuildWheel(Face, &Brakes[I / 2], Rims.Style, M->At[I / 2], Rims.End[size_t(I / 2)], Look, I > 1, I % 2 == 1, M->Mesh[I]); for (int32 I = 0; I < 4; I++) for (int32 K = 0; K < 3; K++) Fill(M->Mesh[I], I % 2 == 1, K, M->Shape[I][K], M->Kinds[I][K]);
		{ FScopeLock Hold(&To->Lock); if (!To->Last || To->Last->Order < Nr) To->Last = M; } // while a slider is being moved only the newest counts
		// Then, without anybody waiting for it, how each looks when it turns fast.
		TSharedPtr<FRideSheet, ESPMode::ThreadSafe> Sheet[4]; for (int32 I = 0; I < 4; I++) { { FScopeLock Hold(&To->Lock); if (To->Newest != Nr) return; } Sheet[I] = FRideSheet::Of(Ride::BlurOf(M->Mesh[I], Rims.Style, Look, M->At[I / 2].RimR - .012), I % 2 == 1); }
		FScopeLock Hold(&To->Lock); if (To->Newest == Nr) { To->SheetsOf = Nr; for (int32 I = 0; I < 4; I++) To->Sheet[I] = Sheet[I]; }
	});
}

// From the wheel's own measure (x to the right as seen from outside, y up, z out of the car) to Unreal's (x forward, y right, z up), centimetres.
static FVector3f Way(float X, float Y, float Z, bool bRight) { return bRight ? FVector3f(X, Z, Y) : FVector3f(-X, -Z, Y); }

void FRideWheels::Fill(const Ride::WheelMesh& M, bool bRight, int32 Which, FMeshDescription& D, TArray<int32>& Kinds) // on the other thread. Which: 0 what looks the same however far it has turned, 1 the caliper, 2 the spokes and bolts
{
	FStaticMeshAttributes A(D); A.Register(); auto At = A.GetVertexPositions(); auto Normals = A.GetVertexInstanceNormals(); auto Tangents = A.GetVertexInstanceTangents(); auto Signs = A.GetVertexInstanceBinormalSigns(); auto Uvs = A.GetVertexInstanceUVs(); Uvs.SetNumChannels(5); auto Slots = A.GetPolygonGroupMaterialSlotNames();
	for (int32 K = 0; K < Parts; K++)
	{
		const Ride::WheelPiece& P = M.Of[size_t(K)]; if (P.Corners.empty() || (WheelPart(K) == WheelPart::Caliper ? 1 : WheelPart(K) == WheelPart::Face || WheelPart(K) == WheelPart::Bits ? 2 : 0) != Which) continue; const FName Slot(*FString::Printf(TEXT("Part%d"), K)); const FPolygonGroupID Group = D.CreatePolygonGroup(); Slots[Group] = Slot; Kinds.Add(K);
		const bool bTread = WheelPart(K) == WheelPart::Tread, bBack = WheelPart(K) == WheelPart::Back; const float Round = bRight && bTread ? -1.f : 1.f; TArray<FVertexInstanceID> Corner; Corner.Reserve(int32(P.Points.size()));
		for (const Ride::WheelPoint& V : P.Points)
		{
			const FVertexID Id = D.CreateVertex(); At[Id] = Way(V.X, V.Y, V.Z, bRight) * 100.f; const FVertexInstanceID I = D.CreateVertexInstance(Id); Corner.Add(I);
			// Along U: round the wheel, clockwise as seen from outside. Along V: outwards on a wall, from the outer shoulder to the inner one on the tread.
			const float R = FMath::Max(1e-4f, float(FMath::Sqrt(V.X * V.X + V.Y * V.Y))); const FVector3f N = Way(V.Nx, V.Ny, V.Nz, bRight); FVector3f T = Way(V.Y / R * Round, -V.X / R * Round, 0, bRight); T = (T - N * FVector3f::DotProduct(T, N)).GetSafeNormal(); const FVector3f B = bTread ? Way(0, 0, -1, bRight) : Way(V.X / R, V.Y / R, 0, bRight); (void)bBack;
			Normals[I] = N; Tangents[I] = T; Signs[I] = FVector3f::DotProduct(FVector3f::CrossProduct(N, T), B) < 0 ? -1.f : 1.f; Uvs.Set(I, 0, FVector2f(V.U, V.V)); Uvs.Set(I, 1, FVector2f(V.Cut, V.Light)); Uvs.Set(I, 2, FVector2f(V.Metal, V.Rough)); Uvs.Set(I, 3, FVector2f(V.Tint[0], V.Tint[1])); Uvs.Set(I, 4, FVector2f(V.Tint[2], V.Coat));
		}
		for (size_t T = 0; T + 2 < P.Corners.size(); T += 3) { const FVertexInstanceID Three[] = {Corner[P.Corners[T]], Corner[P.Corners[T + 1]], Corner[P.Corners[T + 2]]}; D.CreateTriangle(Group, Three); }
	}
}
UStaticMesh* FRideWheels::Build(UObject* Owner, const FMeshDescription& D, const TArray<int32>& Kinds, const TArray<UMaterialInterface*>& Wear)
{
	UStaticMesh* const Mesh = NewObject<UStaticMesh>(Owner); for (const int32 K : Kinds) Mesh->GetStaticMaterials().Add(Ride::SlotOf(Wear[K], FName(*FString::Printf(TEXT("Part%d"), K))));
	UStaticMesh::FBuildMeshDescriptionsParams How; How.bBuildSimpleCollision = false; How.bFastBuild = true; How.bUseHashAsGuid = false; How.bMarkPackageDirty = false; How.bCommitMeshDescription = false; TArray<const FMeshDescription*> All; All.Add(&D); Mesh->NeverStream = true; Mesh->BuildFromMeshDescriptions(All, How); return Mesh;
}

static FLinearColor Colour(int32 C) { float L[3]; Ride::Linear(C, L); return FLinearColor(L[0], L[1], L[2]); }

static FString TireAt(const Ride::RimEnd& E, const TCHAR* Part, const TCHAR* Fast, const TCHAR* K) { const FString Name = FString::Printf(TEXT("T_Tire_%s_%s%s_%s"), UTF8_TO_TCHAR(Ride::ShapeOf(E.Kind).Id.c_str()), Part, Fast, K); return FString(TEXT("/Game/World/Tires/")) + Name + TEXT(".") + Name; }

// One thing in each picture: everything at once held the game up for everybody who saw the car.
bool FRideWheels::Arrived(UObject* Owner, const TArray<TObjectPtr<UStaticMeshComponent>>& Wheels, const TArray<TObjectPtr<UStaticMeshComponent>>& Calipers, const FLinearColor& Caliper, FRideSpin& Spin)
{
	FBox_ M; { FScopeLock Hold(&Post->Lock); M = Post->Last; Post->Last.Reset(); if (bOn && !M && !Coming && Post->SheetsOf == Orders) { for (int32 I = 0; I < 4; I++) { Spin.Wear(I, Turning[I], Post->Sheet[I]); Post->Sheet[I].Reset(); } Post->SheetsOf = 0; } }
	if (M && M->Order == Orders)
	{
		if (!M->bGood) { bBusy = false; return false; } Stop(); Coming = M; TArray<FSoftObjectPath> Paths; for (const Ride::RimEnd& E : M->Rims.End) for (const TCHAR* Part : {TEXT("wall"), TEXT("tread")}) for (const TCHAR* Fast : {TEXT(""), TEXT("_fast")}) for (const TCHAR* K : {TEXT("C"), TEXT("N"), TEXT("M")}) { const FString At_ = TireAt(E, Part, Fast, K); if (FPackageName::DoesPackageExist(FPackageName::ObjectPathToPackageName(At_))) Paths.AddUnique(FSoftObjectPath(At_)); }
		if (Paths.Num()) Skins = UAssetManager::GetStreamableManager().RequestAsyncLoad(MoveTemp(Paths), FStreamableDelegate()); return false;
	}
	if (!Coming || (Skins.IsValid() && Skins->IsLoadingInProgress())) return false;
	if (Step < 0) { if (!Materials(Owner)) { Stop(); bBusy = false; return false; } Step = 0; return false; }
	if (Step < 12) { const int32 I = Step / 3, K = Step % 3; New[I][K] = Build(Owner, Coming->Shape[I][K], Coming->Kinds[I][K], Wears[I / 2]); Holds.Add(TStrongObjectPtr<UObject>(New[I][K])); Step++; return false; }
	for (int32 I = 0; I < 4; I++)
	{
		UStaticMeshComponent* const Both[] = {Wheels[I], Calipers[I]}; for (int32 K = 0; K < 2; K++) { UStaticMeshComponent* C = Both[K]; C->EmptyOverrideMaterials(); C->SetStaticMesh(New[I][K]); } Turning[I] = New[I][2]; Spin.Wear(I, Turning[I], nullptr);
	}
	At[0] = Coming->At[0]; At[1] = Coming->At[1]; bOn = true; Painted.Reset(); Painted.Add(Cal_); Spin.Paint(false); Paint(Caliper); Stop(); bBusy = false; if (Wish && !(*Wish == *Making)) Launch(); return true; // something else has been asked for meanwhile
}

bool FRideWheels::Materials(UObject* Owner)
{
	const FBox_& M = Coming; const auto Kept = [this](UMaterialInstanceDynamic* I) { Holds.Add(TStrongObjectPtr<UObject>(I)); return I; };
	const auto From = [](const TCHAR* Name) { UMaterialInterface* I = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/World/Materials/%s.%s"), Name, Name)); if (!I) UE_LOG(LogTemp, Warning, TEXT("No %s: run tools/unreal/unreal_wheels.py"), Name); return I; }; UMaterialInterface *Metal = From(TEXT("M_Rim")), *Piece = From(TEXT("M_RimPart")), *Rubber = From(TEXT("M_Tire")); if (!Metal || !Piece || !Rubber) return false;
	const auto& All = Ride::RimFinishes(); const Ride::WheelFinishes Is = Ride::FinishesOf(M->Rims.Style, M->Look); static const Ride::RimFinish Turned{"", "", 0xd2d5d8, 1, .16, .6, .05, true, .6, .7, 0, 0, -1, 0}, Steel{"", "", 0x8d9096, 1, .24, 0, .04, true, 0, 0, 0, 0, -1, 0};
	const auto Dress = [&](UMaterialInterface* Of, const Ride::RimFinish& F, double Edge = 25, bool bRound = false) // Edge: radius of the rim, cm. bRound: worked on a lathe whatever the finish, like every lip and barrel
	{
		UMaterialInstanceDynamic* I = Kept(UMaterialInstanceDynamic::Create(Of, Owner)); const auto Set = [I](const TCHAR* Name, double V) { I->SetScalarParameterValue(Name, float(V)); }; I->SetVectorParameterValue(TEXT("Colour"), Colour(F.Cloth ? 0x0c0c0d : F.Color)); Set(TEXT("Metal0"), F.Cloth ? .2 : F.Metal); Set(TEXT("Rough0"), F.Cloth ? .4 : F.Rough); Set(TEXT("Coat0"), F.Coat); Set(TEXT("Haze"), F.Haze); Set(TEXT("Grain"), F.Grain); Set(TEXT("Candy"), F.Candy); Set(TEXT("Turned"), F.bTurned || bRound ? 1 : 0); Set(TEXT("Edge"), Edge); Set(TEXT("Machined"), F.Pocket >= 0 ? 1 : 0);
		if (F.Pocket >= 0) { const Ride::RimFinish& Q = All[size_t(F.Pocket)]; I->SetVectorParameterValue(TEXT("DeepColour"), Colour(Q.Color)); I->SetVectorParameterValue(TEXT("DeepIs"), FLinearColor(float(Q.Metal), float(Q.Rough), float(Q.Coat), float(Q.Haze))); } return I;
	};
	Ride::RimFinish Block = Steel; Block.Metal = .1; Block.Rough = .28; Block.Coat = 1; Ride::RimFinish Ceramic = Steel; Ceramic.Color = 0x555556; Ceramic.Metal = .3; Ceramic.Rough = .42; UMaterialInstanceDynamic* const Cal = Dress(Piece, Block); Cal_ = Cal;
	TArray<UMaterialInterface*> (&Wear)[2] = Wears; for (int32 E = 0; E < 2; E++)
	{
		const auto Skin = [&](const TCHAR* Part) { UMaterialInstanceDynamic* I = Kept(UMaterialInstanceDynamic::Create(Rubber, Owner)); for (const TCHAR* K : {TEXT("C"), TEXT("N"), TEXT("M")}) { if (UTexture* T = LoadObject<UTexture>(nullptr, *TireAt(M->Rims.End[size_t(E)], Part, TEXT(""), K))) I->SetTextureParameterValue(FName(*(FString(TEXT("Skin")) + K)), T); if (UTexture* T = LoadObject<UTexture>(nullptr, *TireAt(M->Rims.End[size_t(E)], Part, TEXT("_fast"), K), nullptr, LOAD_NoWarn | LOAD_Quiet)) { I->SetTextureParameterValue(FName(*(FString(TEXT("Fast")) + K)), T); I->SetScalarParameterValue(TEXT("HasFast"), 1); } } return I; };
		// The size on the wall, as this very tire has it: painted here once, and the material raises it out of the rubber.
		const Ride::Corner& Q = M->At[E]; const Ride::TireKind& Is_ = Ride::ShapeOf(M->Rims.End[size_t(E)].Kind); UTextureRenderTarget2D* const Size = NewObject<UTextureRenderTarget2D>(Owner); Size->bAutoGenerateMips = true; Size->ClearColor = FLinearColor::Black; Size->InitCustomFormat(1024, 96, PF_B8G8R8A8, true);
		{ constexpr double Dot = 60 / .72; Ride::Sheet Pic; Pic.Clear(1024, 96, 1); Pic.Text(Ride::Face::Plain, 512, 78, Dot, Ride::TireSize(M->Rims.End[size_t(E)].Kind, Q.R, Q.RimR, Q.TireWidth), Ride::Ink{1, 1, 1, 1}, .5); Pic.Finish(); RidePaint(Owner, Size, Pic, [](int32) -> UTexture* { return nullptr; }); }
		const auto Wall = [&] { UMaterialInstanceDynamic* I = Skin(TEXT("wall")); const double Mm = Is_.Size[2] / 60; I->SetTextureParameterValue(TEXT("Letters"), Size); I->SetVectorParameterValue(TEXT("SizeAt"), FLinearColor(float(Is_.Size[0]), float(Is_.Size[1] / Is_.L), float(1024 * Mm / 974), float(96 * Mm / Is_.L))); return I; };
		Wear[E].SetNum(Parts); const auto Put = [&](WheelPart P, UMaterialInterface* I) { Wear[E][int32(P)] = I; }; const double Edge = M->At[E].RimR * 100; Put(WheelPart::Face, Dress(Metal, All[size_t(Is.Face)], Edge)); Put(WheelPart::Lip, Dress(Metal, Is.Lip < 0 ? Turned : All[size_t(Is.Lip)], Edge, true)); Put(WheelPart::Barrel, Dress(Metal, All[size_t(Is.Barrel)], Edge, true)); Put(WheelPart::Bits, Dress(Piece, Is.Bolts < 0 ? Steel : All[size_t(Is.Bolts)])); Put(WheelPart::Disc, Dress(Piece, Ceramic)); Put(WheelPart::Caliper, Cal); Put(WheelPart::Side, Wall()); Put(WheelPart::Back, Wall()); Put(WheelPart::Tread, Skin(TEXT("tread")));
	}
	return true;
}

void FRideWheels::Paint(const FLinearColor& Caliper) { for (const TWeakObjectPtr<UMaterialInstanceDynamic>& I : Painted) if (I.IsValid()) I->SetVectorParameterValue(TEXT("Colour"), Caliper); }
void FRideWheels::Take() { Wish.Reset(); Making.Reset(); Stop(); bBusy = false; Orders++; { FScopeLock Hold(&Post->Lock); Post->Newest = Orders; } bOn = false; Painted.Reset(); }

void FRideWheels::Press(UStaticMeshComponent* Wheel, const FQuat& Turn, const FVector& Hub, const FVector& Down, float Sink, const Ride::Corner& C, const FVector& Arch, double Omega)
{
	// Hub: from the middle of the car on the ground, metres, x forward, y right, z up. Arch: how high and how far back its middle lies, and its radius. All axes as the turning wheel sees them.
	const FVector Up = Turn.UnrotateVector(FVector::UpVector), Back = Turn.UnrotateVector(FVector::BackwardVector), Side = Turn.UnrotateVector(FVector::RightVector), Fall = Turn.UnrotateVector(Down); const bool bKit = C.Well[3] > 0;
	const auto Say = [Wheel](int32 K, const FVector& V, double W) { Wheel->SetCustomPrimitiveDataVector4(K * 4, FVector4(V.X, V.Y, V.Z, W)); }; Say(0, Up, Hub.Z - Arch.X - (bKit ? C.Well[2] : 0)); Say(1, Back, -Hub.X - Arch.Y); Say(2, Side, Hub.Y); Say(3, Fall, double(Sink)); Say(4, FVector(C.Well[0], C.Well[1], 0), Ride::WheelBlur::Shows(Ride::WheelBlur::Arc(Omega))); Say(5, FVector(C.R, C.RimR, bKit ? C.Well[3] : Arch.Z), 0);
}
