#include "World/RideSpin.h"
#include "Async/Async.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Game/RideSlot.h"
#include "GameFramework/Actor.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "StaticMeshAttributes.h"

using FSheetRef = TSharedPtr<FRideSheet, ESPMode::ThreadSafe>;

FSheetRef FRideSheet::Of(const FString& Name, bool bRight, bool bBoth, const FVector& Hub)
{
	static TMap<FString, TWeakPtr<FRideSheet, ESPMode::ThreadSafe>> Known; if (const auto* Old = Known.Find(Name)) if (FSheetRef S = Old->Pin()) return S; const FString File = FPaths::ProjectDir() / TEXT("Data/Spins") / Name + TEXT(".spin"); if (!FPaths::FileExists(File)) return nullptr;
	FSheetRef S = MakeShared<FRideSheet, ESPMode::ThreadSafe>(); S->bRight = bRight; S->bBoth = bBoth; S->Hub = Hub; Known.Add(Name, S); Async(EAsyncExecution::ThreadPool, [S, File] { TArray<uint8> Raw; if (FFileHelper::LoadFileToArray(Raw, *File) && S->Is.Read(Raw.GetData(), size_t(Raw.Num()))) S->Is.Smeared(S->Colors, S->Kinds); else S->bFailed = true; S->bReady = true; }); return S;
}
FSheetRef FRideSheet::Of(Ride::WheelBlur&& Blur, bool bRight) { FSheetRef S = MakeShared<FRideSheet, ESPMode::ThreadSafe>(); S->bRight = bRight; S->Is = MoveTemp(Blur); if (S->Is) S->Is.Smeared(S->Colors, S->Kinds); else S->bFailed = true; S->bReady = true; return S; }

static UTexture2D* SheetPicture(const std::vector<uint8>& From, bool bColor)
{
	UTexture2D* T = UTexture2D::CreateTransient(Ride::WheelBlur::Wide, Ride::WheelBlur::High, PF_B8G8R8A8); T->SRGB = bColor; T->NeverStream = true; T->Filter = TF_Bilinear; T->AddressX = TA_Wrap; T->AddressY = TA_Clamp; FTexture2DMipMap& M = T->GetPlatformData()->Mips[0]; void* const To = M.BulkData.Lock(LOCK_READ_WRITE); FMemory::Memcpy(To, From.data(), From.size()); M.BulkData.Unlock(); T->UpdateResource(); return T;
}

UStaticMesh* FRideSheet::Mesh()
{
	if (UStaticMesh* M = Made.Get()) return M; if (!bReady || bFailed) return nullptr; UMaterialInterface* const Stuff = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/World/Materials/M_RimSpin.M_RimSpin"), nullptr, LOAD_NoWarn | LOAD_Quiet); if (!Stuff) { bFailed = true; UE_LOG(LogTemp, Warning, TEXT("No M_RimSpin: run tools/unreal/unreal_wheels.py. Fast wheels stay sharp")); return nullptr; }
	UStaticMesh* const Out = NewObject<UStaticMesh>(GetTransientPackage()); UMaterialInstanceDynamic* const I = UMaterialInstanceDynamic::Create(Stuff, Out); I->SetTextureParameterValue(TEXT("Map"), SheetPicture(Colors, true)); I->SetTextureParameterValue(TEXT("Kinds"), SheetPicture(Kinds, false));
	FMeshDescription D; FStaticMeshAttributes A(D); A.Register(); auto At = A.GetVertexPositions(); auto Normals = A.GetVertexInstanceNormals(); auto Tangents = A.GetVertexInstanceTangents(); auto Signs = A.GetVertexInstanceBinormalSigns(); auto Uvs = A.GetVertexInstanceUVs(); Uvs.SetNumChannels(2); const FPolygonGroupID Group = D.CreatePolygonGroup(); A.GetPolygonGroupMaterialSlotNames()[Group] = TEXT("Sheet"); Out->GetStaticMaterials().Add(Ride::SlotOf(I, TEXT("Sheet")));
	constexpr int32 Seg = 72, Rows = Ride::WheelBlur::Rows; for (int32 Layer = Ride::WheelBlur::Sides - 1; Layer >= 0; Layer--) for (int32 S = 0; S < 2; S++) // three sheets, a fifth of a millimetre apart, the hindmost drawn first
	{
		const bool bR = S == 1; if (!bBoth && bR != bRight) continue; const bool bFlip = bBoth && !bR; // an axle's strip is the right wheel's; the left one is its mirror image
		const auto Way = [bR, bFlip](double X, double Y, double Z) { return bR ? FVector3f(FVector(X, Z, Y)) : FVector3f(FVector(bFlip ? X : -X, -Z, Y)); }; TArray<FVertexInstanceID> P; P.Reserve((Seg + 1) * (Rows + 1));
		for (int32 K = 0; K <= Seg; K++) for (int32 J = 0; J <= Rows; J++)
		{
			const double W = double(K) / Seg * UE_DOUBLE_TWO_PI, C = FMath::Cos(W), N = FMath::Sin(W), R = Is.R0 + (Is.R1 - Is.R0) * J / Rows, Z = .5 * (double(Is.Z[size_t(FMath::Max(J - 1, 0))]) + double(Is.Z[size_t(FMath::Min(J, Rows - 1))])) + .0008 - .0002 * Layer; const FVertexID Id = D.CreateVertex(); At[Id] = Way(R * C, R * N, Z) * 100.f + FVector3f(Hub); const FVertexInstanceID V = D.CreateVertexInstance(Id); P.Add(V);
			// Along U the way round, along V outwards: the pictures say how the metal faces along these two.
			const FVector3f Up = Way(0, 0, 1), T = Way(-N, C, 0), B = Way(C, N, 0); Normals[V] = Up; Tangents[V] = T; Signs[V] = FVector3f::DotProduct(FVector3f::CrossProduct(Up, T), B) < 0 ? -1.f : 1.f; Uvs.Set(V, 0, FVector2f(float(K) / Seg, float(J) / Rows)); Uvs.Set(V, 1, FVector2f(float(Layer), 0));
		}
		for (int32 K = 0; K < Seg; K++) for (int32 J = 0; J < Rows; J++) { const FVertexInstanceID Q[] = {P[K * (Rows + 1) + J], P[K * (Rows + 1) + J + 1], P[(K + 1) * (Rows + 1) + J], P[(K + 1) * (Rows + 1) + J + 1]}; const FVertexInstanceID One[] = {Q[0], bFlip ? Q[2] : Q[1], bFlip ? Q[1] : Q[2]}, Two[] = {Q[1], bFlip ? Q[2] : Q[3], bFlip ? Q[3] : Q[2]}; D.CreateTriangle(Group, One); D.CreateTriangle(Group, Two); }
	}
	UStaticMesh::FBuildMeshDescriptionsParams How; How.bBuildSimpleCollision = false; How.bFastBuild = true; How.bUseHashAsGuid = false; How.bMarkPackageDirty = false; How.bCommitMeshDescription = false; TArray<const FMeshDescription*> All; All.Add(&D); Out->NeverStream = true; Out->BuildFromMeshDescriptions(All, How); Made = Out; return Out;
}

void FRideSpin::Hang(AActor* Owner, const TArray<UStaticMeshComponent*>& Wheels)
{
	if (Of.Num()) return; for (UStaticMeshComponent* W : Wheels)
	{
		const auto Add = [&] { UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(Owner); C->SetMobility(EComponentMobility::Movable); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetupAttachment(W); C->RegisterComponent(); Owner->AddInstanceComponent(C); return C; };
		Of.Add(W); Spokes.Add(Add()); UStaticMeshComponent* const C = Add(); C->SetCastShadow(false); C->SetVisibility(false); Sheets.Add(C); Fast.Add(Add()); Fast.Last()->SetVisibility(false);
	}
}

bool FRideSpin::Wear(const FString& Car, int32 I)
{
	static const TCHAR* const Corner[] = {TEXT("FL"), TEXT("FR"), TEXT("RL"), TEXT("RR")}; const auto Mesh = [&](const TCHAR* Part) { const FString Name = FString::Printf(TEXT("SM_%s_%s_%s"), *Car, Part, Corner[I]); return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Cars/%s/%s.%s"), *Car, *Name, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet); };
	if (!Of.IsValidIndex(I)) return false; FSheetRef S = FRideSheet::Of(Car + TEXT("_") + Corner[I], I % 2 == 1); UStaticMesh *const Still = S ? Mesh(TEXT("still")) : nullptr, *const Turning = Still ? Mesh(TEXT("spokes")) : nullptr; if (!Turning) { Wear(I, nullptr, nullptr); return false; }
	Of[I]->SetStaticMesh(Still); Wear(I, Turning, S); Fast[I]->SetStaticMesh(Mesh(TEXT("fast"))); return true;
}
void FRideSpin::Wear(int32 I, UStaticMesh* Turning, FSheetRef Sheet)
{
	if (!Of.IsValidIndex(I)) return; if (Turning != Spokes[I]->GetStaticMesh()) { Spokes[I]->EmptyOverrideMaterials(); Spokes[I]->SetStaticMesh(Turning); } if (Sheet != Has[I]) { Has[I] = Sheet; Sheets[I]->EmptyOverrideMaterials(); Sheets[I]->SetStaticMesh(nullptr); } Spokes[I]->SetVisibility(true); Sheets[I]->SetVisibility(false); Fast[I]->EmptyOverrideMaterials(); Fast[I]->SetStaticMesh(nullptr); Fast[I]->SetVisibility(false);
}

void FRideSpin::Dye(int32 I)
{
	UStaticMeshComponent* const C = Sheets[I]; if (!C->GetStaticMesh()) return; C->EmptyOverrideMaterials(); if (!bPainted) return; UMaterialInstanceDynamic* const Plain = Cast<UMaterialInstanceDynamic>(C->GetStaticMesh()->GetMaterial(0)), *const M = Plain ? UMaterialInstanceDynamic::Create(Plain->Parent, C) : nullptr; if (!M) return; for (const TCHAR* Name : {TEXT("Map"), TEXT("Kinds")}) { UTexture* T = nullptr; if (Plain->GetTextureParameterValue(FName(Name), T)) M->SetTextureParameterValue(Name, T); } // from the material itself: one made while the game runs cannot stand on another such one
	C->SetMaterial(0, M); M->SetScalarParameterValue(TEXT("Dyed"), 1); M->SetVectorParameterValue(TEXT("Dye"), Color); M->SetScalarParameterValue(TEXT("DyeMetal"), float(Metal)); M->SetScalarParameterValue(TEXT("DyeRough"), float(Rough));
}
void FRideSpin::Paint(bool bOn, const FLinearColor& Color_, double Metal_, double Rough_) { bPainted = bOn; Color = Color_; Metal = Metal_; Rough = Rough_; for (int32 I = 0; I < Sheets.Num(); I++) Dye(I); }

// Seen on 1 January 2027: the spokes were taken away and the sheet was not there, so the rims were empty. Until somebody has seen the sheet in Unreal the spokes stay.
static TAutoConsoleVariable<int32> SpinSheets(TEXT("Ride.WheelSheets"), 1, TEXT("Fast wheels. 0: sharp spokes only; 1: the smeared sheet over the spokes; 2: the sheet instead of them"));
void FRideSpin::Show(int32 I, double Omega)
{
	if (!Of.IsValidIndex(I) || !Has[I]) return; const int32 Way = SpinSheets.GetValueOnGameThread(); const double Arc = Way ? Ride::WheelBlur::Arc(Omega) : 0; double Much = Ride::WheelBlur::Shows(Arc); UStaticMeshComponent* const C = Sheets[I];
	if (Much > 0 && !C->GetStaticMesh()) { if (UStaticMesh* M = Has[I]->Mesh()) { C->SetStaticMesh(M); Dye(I); } else Much = 0; }
	if (C->GetVisibleFlag() != (Much > 0)) C->SetVisibility(Much > 0); if (Much > 0) { C->SetCustomPrimitiveDataFloat(0, float(Arc)); C->SetCustomPrimitiveDataFloat(1, float(Much)); }
	Of[I]->SetCustomPrimitiveDataFloat(19, float(Much)); const bool bNow = Much >= 1 && Way > 1; if (Spokes[I]->GetVisibleFlag() == bNow) Spokes[I]->SetVisibility(!bNow); if (Fast[I]->GetVisibleFlag() != bNow) Fast[I]->SetVisibility(bNow); // whoever hides a whole car and shows it again shows both
}
