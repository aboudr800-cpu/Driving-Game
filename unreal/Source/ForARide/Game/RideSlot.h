// A place for a material on a mesh that is made while the game runs. The editor also wants the name it was brought in with; the packed game has no room for that.
#pragma once
#include "CoreMinimal.h"
#include "Engine/StaticMesh.h"

namespace Ride
{
	inline FStaticMaterial SlotOf(UMaterialInterface* M, FName Name)
	{
#if WITH_EDITORONLY_DATA
		FStaticMaterial S(M, Name, Name);
#else
		FStaticMaterial S(M, Name);
#endif
		S.UVChannelData = FMeshUVChannelInfo(1.f); return S; // else the packed game complains once that nobody measured the texture
	}
}
