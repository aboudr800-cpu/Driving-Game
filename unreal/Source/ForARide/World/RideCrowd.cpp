// The crowd of the race park as models: each of the people of Race/Stands, dressed, in each pose of People/AtRace, taken as they stand there and kept as a Nanite mesh. tools/unreal/unreal_crowd.py asks for it, after the MetaHumans have been built.
#include "World/RideEditor.h"

#if WITH_EDITOR
#include "Components/SkeletalMeshComponent.h"
#include "Editor.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Game/RideBody.h"
#include "Game/RidePerson.h"
#include "GroomAsset.h"
#include "GroomComponent.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceConstant.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Race/Stands.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "StaticMeshResources.h"
#include "UObject/Package.h"

namespace
{
	const FString Into = TEXT("/Game/World/Crowd");

	// What somebody wears has its colours only while the game runs: a lasting copy, once for each.
	TMap<FString, TObjectPtr<UMaterialInterface>> Kept;
	UMaterialInterface* Lasting(UMaterialInterface* M, const FString& Name)
	{
		if (const TObjectPtr<UMaterialInterface>* Has = Kept.Find(Name)) return *Has;
		if (UMaterialInstanceDynamic* I = Cast<UMaterialInstanceDynamic>(M))
		{
			const FString Path = Into + TEXT("/Skins/MI_") + Name; UMaterialInstanceConstant* C = LoadObject<UMaterialInstanceConstant>(nullptr, *(Path + TEXT(".MI_") + Name), nullptr, LOAD_NoWarn | LOAD_Quiet); if (!C) { UPackage* P = CreatePackage(*Path); P->FullyLoad(); C = NewObject<UMaterialInstanceConstant>(P, *(TEXT("MI_") + Name), RF_Public | RF_Standalone); }
			C->ClearParameterValuesEditorOnly(); C->SetParentEditorOnly(I->Parent); for (const FScalarParameterValue& V : I->ScalarParameterValues) C->SetScalarParameterValueEditorOnly(V.ParameterInfo, V.ParameterValue); for (const FVectorParameterValue& V : I->VectorParameterValues) C->SetVectorParameterValueEditorOnly(V.ParameterInfo, V.ParameterValue); for (const FTextureParameterValue& V : I->TextureParameterValues) if (V.ParameterValue) C->SetTextureParameterValueEditorOnly(V.ParameterInfo, V.ParameterValue); C->PostEditChange(); URideEditor::Keep(C); M = C;
		}
		if (UMaterial* Of = M ? M->GetMaterial() : nullptr; Of && !(Of->GetUsageByFlag(MATUSAGE_Nanite) && Of->GetUsageByFlag(MATUSAGE_InstancedStaticMeshes))) { bool bAgain = false; Of->SetMaterialUsage(bAgain, MATUSAGE_Nanite); Of->SetMaterialUsage(bAgain, MATUSAGE_InstancedStaticMeshes); /* without the second they stand there in Unreal's grey */ if (Of->GetPathName().StartsWith(TEXT("/Game/"))) URideEditor::Keep(Of); else UE_LOG(LogTemp, Warning, TEXT("crowd: %s lies outside the project and cannot be kept for Nanite"), *Of->GetPathName()); }
		Kept.Add(Name, M); return M;
	}
	struct FTaking
	{
		FRideShape Shape; FTaking() { Shape.Uvs.SetNum(1); }
		FRideShape::FPart& Part(FName Slot, UMaterialInterface* M) { for (FRideShape::FPart& P : Shape.Parts) if (P.Slot == Slot) return P; FRideShape::FPart& P = Shape.Parts.AddDefaulted_GetRef(); P.Slot = Slot; P.Material = M; return P; }
		void Thing(const UStaticMesh* Mesh, const FTransform& T, const FString& Name, bool bOwn) // bOwn: with its own materials, otherwise unreal_crowd.py gives this slot one
		{
			if (!Mesh || !Mesh->GetRenderData() || !Mesh->GetRenderData()->LODResources.Num()) return; const FStaticMeshLODResources& L = Mesh->GetRenderData()->LODResources[0]; const int32 From = Shape.At.Num(), N = int32(L.VertexBuffers.PositionVertexBuffer.GetNumVertices()); const FMatrix Turn = T.ToMatrixWithScale().InverseFast().GetTransposed();
			for (int32 K = 0; K < N; K++) { Shape.At.Add(FVector3f(T.TransformPosition(FVector(L.VertexBuffers.PositionVertexBuffer.VertexPosition(K))))); Shape.Normal.Add(FVector3f(FVector(Turn.TransformVector(FVector(FVector3f(L.VertexBuffers.StaticMeshVertexBuffer.VertexTangentZ(K))))).GetSafeNormal())); Shape.Uvs[0].Add(L.VertexBuffers.StaticMeshVertexBuffer.GetVertexUV(K, 0)); }
			const FIndexArrayView I = L.IndexBuffer.GetArrayView(); int32 Nr = 0; for (const FStaticMeshSection& Q : L.Sections) { FRideShape::FPart& P = Part(bOwn ? FName(*(Name + FString::FromInt(Nr++))) : FName(*Name), bOwn ? Lasting(Mesh->GetMaterial(Q.MaterialIndex), Name) : nullptr); for (uint32 K = 0; K < Q.NumTriangles * 3; K++) P.Corners.Add(From + int32(I[Q.FirstIndex + K])); }
		}
		void Skin(USkeletalMeshComponent* C, const FString& Name)
		{
			const USkeletalMesh* Mesh = C ? C->GetSkeletalMeshAsset() : nullptr; const FSkeletalMeshRenderData* Data = Mesh ? Mesh->GetResourceForRendering() : nullptr; if (!Data || !Data->LODRenderData.Num() || !C->IsVisible()) return; const int32 Lod = FMath::Min(1, Data->LODRenderData.Num() - 1); /* nobody comes closer than a few metres */ const FSkeletalMeshLODRenderData& L = Data->LODRenderData[Lod]; const FSkinWeightVertexBuffer* W = C->GetSkinWeightBuffer(Lod); if (!W || !L.GetNumVertices()) return;
			TArray<FMatrix44f> Bones; C->GetCurrentRefToLocalMatrices(Bones, Lod); /* not CacheRefToLocalMatrices: clothes and face have bones of their own and follow the body by name */ TArray<FVector3f> At; USkinnedMeshComponent::ComputeSkinnedPositions(C, At, Bones, L, *W); const FTransform T = C->GetComponentTransform(); TArray<uint32> I; L.MultiSizeIndexContainer.GetIndexBuffer(I); const FSkeletalMeshLODInfo* Info = Mesh->GetLODInfo(Lod);
			const int32 From = Shape.At.Num(); for (FVector3f& P : At) P = FVector3f(T.TransformPosition(FVector(P))); TArray<FVector3f> Normal; Normal.Init(FVector3f::ZeroVector, At.Num()); TMap<FIntVector, FVector3f> Shared; const auto Key = [&](uint32 K) { const FVector3f& P = At[int32(K)]; return FIntVector(FMath::RoundToInt(P.X * 200), FMath::RoundToInt(P.Y * 200), FMath::RoundToInt(P.Z * 200)); };
			for (int32 K = 0; K + 2 < I.Num(); K += 3) { const FVector3f N = FVector3f::CrossProduct(At[int32(I[K + 2])] - At[int32(I[K])], At[int32(I[K + 1])] - At[int32(I[K])]); for (int32 Q = 0; Q < 3; Q++) Shared.FindOrAdd(Key(I[K + Q])) += N; }
			for (int32 K = 0; K < At.Num(); K++) { const FVector3f* N = Shared.Find(Key(uint32(K))); Shape.At.Add(At[K]); Shape.Normal.Add(N ? N->GetSafeNormal() : FVector3f::UpVector); Shape.Uvs[0].Add(L.StaticVertexBuffers.StaticMeshVertexBuffer.GetVertexUV(uint32(K), 0)); }
			for (const FSkelMeshRenderSection& Q : L.RenderSections)
			{
				if (Q.bDisabled) continue; const int32 Nr = Info && Info->LODMaterialMap.IsValidIndex(int32(&Q - L.RenderSections.GetData())) && Info->LODMaterialMap[int32(&Q - L.RenderSections.GetData())] >= 0 ? Info->LODMaterialMap[int32(&Q - L.RenderSections.GetData())] : Q.MaterialIndex; UMaterialInterface* M = C->GetMaterial(Nr); if (!M || IsTranslucentBlendMode(M->GetBlendMode())) continue; // the film over the eyes: nobody sees it from there, and Nanite has nothing for it
				const FString Slot = FString::Printf(TEXT("%s_%d"), *Name, Nr); FRideShape::FPart* Has = Shape.Parts.FindByPredicate([&](const FRideShape::FPart& P) { return P.Slot == FName(*Slot); }); FRideShape::FPart& P = Has ? *Has : Part(FName(*Slot), Lasting(M, Slot)); for (uint32 K = 0; K < Q.NumTriangles * 3; K++) P.Corners.Add(From + int32(I[int32(Q.BaseIndex + K)]));
			}
		}
	};
}

int32 URideEditor::BakeCrowd(UStaticMesh* Cap, UStaticMesh* Phone, int32 Only)
{
	UWorld* World = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr; if (!World) return 0; int32 Made = 0; Kept.Reset();
	for (int32 Who = 0; Who < Ride::Watchers; Who++)
	{
		if (Only >= 0 && Who != Only) continue; FRidePerson Body; if (!Body.Bring(World, Ride::Watcher(Who), 60 + Who) || !Body.Rest()) { UE_LOG(LogTemp, Error, TEXT("crowd: nobody there for number %d. The people must have been built with unreal_humans.py, and Data/people.txt written"), Who); continue; }
		TArray<USkeletalMeshComponent*> Skins; Body.Is()->GetComponents(Skins); TArray<UGroomComponent*> Grooms; Body.Is()->GetComponents(Grooms); bool bHat = Ride::Capped(Who); TArray<const UStaticMesh*> Hair;
		for (UGroomComponent* G : Grooms) if (G->GroomAsset && G->GetName().StartsWith(TEXT("Hair"), ESearchCase::IgnoreCase)) for (const FHairGroupsMeshesSourceDescription& H : G->GroomAsset->GetHairGroupsMeshes()) if (H.ImportedMesh) { Hair.Add(H.ImportedMesh); break; } // hair as one solid piece, which Epic's grooms bring along for far away
		if (!bHat && !Hair.Num()) { bHat = true; UE_LOG(LogTemp, Display, TEXT("crowd: number %d has no hair for far away and wears a cap"), Who); }
		double Sitting = 0, Standing = 0; FTransform Fits = FTransform::Identity;
		for (int32 How = 0; How < int32(Ride::Watching::Count); How++)
		{
			Ride::Poser P(*Body.Rest()); const Ride::Watching Is = Ride::Watching(How); const Ride::Frame3 Holds = Ride::PoseWatching(P, Is, Who * 1.7, false, {FMath::Sin(Who * 2.1) * 3, Ride::Seated(Is) ? .2 : .6, -12}); Ride::Frame3 At; At.Right = {1, 0, 0}; At.Up = {0, 1, 0}; At.Out = {0, 0, 1}; Body.Move(P, At);
			for (USkeletalMeshComponent* C : Skins) C->SetForcedLOD(1); Body.Settle(); FTaking Take; for (USkeletalMeshComponent* C : Skins) Take.Skin(C, FString::Printf(TEXT("Fan%d_%s"), Who, *C->GetName())); if (!Take.Shape.At.Num()) { UE_LOG(LogTemp, Error, TEXT("crowd: number %d has no skin to take"), Who); break; }
			double Top = 0; for (const FVector3f& V : Take.Shape.At) Top = FMath::Max(Top, double(V.Z)); (Ride::Seated(Is) ? Sitting : Standing) = Top; const FTransform Head = Body.HeadNow();
			if (bHat && Cap)
			{
				if (How == 0) // the cap that fits: how wide and long the skull is, 10 cm down from its top, measured on the face as it was made
				{
					const FRideBones& B = *Body.Bones(); double High = -1e9, Side = 0, Front = -1e9, Back = 1e9; TArray<FVector> Skull; for (const FVector3f& V : Take.Shape.At) { const FVector Q = Head.InverseTransformPosition(FVector(V)); if ((FVector(V) - Head.TransformPosition(B.ToMesh(Body.Rest()->At[size_t(Ride::Joint::Head)]) * 100)).Size() < 30) { Skull.Add(Q); High = FMath::Max(High, Q | B.Up); } }
					for (const FVector& Q : Skull) if ((Q | B.Up) > High - 8.5) { Side = FMath::Max(Side, FMath::Abs(Q | B.Right)); Front = FMath::Max(Front, Q | B.Fwd); Back = FMath::Min(Back, Q | B.Fwd); } if (Side < 5 || Front - Back < 12) { UE_LOG(LogTemp, Warning, TEXT("crowd: the skull of number %d could not be measured"), Who); Side = 7.8; }
					// The cap's own measure (park_parts.py, cap): X to the front, Y to the right, Z up, 1 to its edge each way, the edge at 0; ImportParts has made 100 of each 1.
					const FMatrix Lies(B.Fwd, B.Right, B.Up, FVector::ZeroVector); const FTransform Turn(Lies.ToQuat()); Fits = FTransform(FQuat::Identity, FVector::ZeroVector, FVector((Front - Back) / 2 + .7, Side + .6, 10.9) / 100) * Turn; Fits.SetLocation(B.Fwd * ((Front + Back) / 2) + B.Up * (High - 9.9));
					FTaking One; One.Thing(Cap, Fits, TEXT("Cap"), false); Save(FString::Printf(TEXT("%s/SM_FanCap_%d"), *Into, Who), One.Shape, -1); // for the living ones, on their own head
				}
				Take.Thing(Cap, Fits * Head, TEXT("Cap"), false);
			}
			else for (const UStaticMesh* H : Hair) Take.Thing(H, Head, TEXT("Hair"), false);
			if (Is == Ride::Watching::Films && Phone) { const auto W = [](const Ride::Vec& V) { return FVector(V.X, V.Z, V.Y); }; Take.Thing(Phone, FTransform(FMatrix(-W(Holds.Out), W(Holds.Right), W(Holds.Up), FVector::ZeroVector).ToQuat(), W(Holds.At) * 100 * Body.TallNow()), TEXT("Phone"), true); }
			Save(FString::Printf(TEXT("%s/SM_Fan_%d_%d"), *Into, Who, How), Take.Shape, 5); Made++;
		}
		if (Standing - Sitting < 20) UE_LOG(LogTemp, Error, TEXT("crowd: number %d is %.0f cm high seated and %.0f standing: the poses do not reach the body"), Who, Sitting, Standing); Kept.Reset(); CollectGarbage(GARBAGE_COLLECTION_KEEPFLAGS);
	}
	return Made;
}
#endif
