#include "Game/RideFetch.h"
#include "AssetRegistry/AssetData.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "Engine/AssetManager.h"
#include "Engine/StaticMesh.h"
#include "Engine/StreamableManager.h"

bool FRideFetch::Ready(const FString& Folder, const FString& Id)
{
	const FString Want = Folder + TEXT("+") + Id; if (Is != Want)
	{
		Is = Want; Comes.Reset(); TArray<FSoftObjectPath> Paths; const FTopLevelAssetPath Mesh = UStaticMesh::StaticClass()->GetClassPathName(); if (const IAssetRegistry* const All = IAssetRegistry::Get())
			for (const FString& From : {Folder, Id}) { TArray<FAssetData> Found; All->GetAssetsByPath(FName(*(FString(TEXT("/Game/Cars/")) + From)), Found); for (const FAssetData& A : Found) if (A.AssetClassPath == Mesh) Paths.AddUnique(A.ToSoftObjectPath()); }
		if (Paths.Num()) Comes = UAssetManager::GetStreamableManager().RequestAsyncLoad(MoveTemp(Paths), FStreamableDelegate());
	}
	return !Comes.IsValid() || !Comes->IsLoadingInProgress(); // nothing found: whoever asks loads it the old way
}
