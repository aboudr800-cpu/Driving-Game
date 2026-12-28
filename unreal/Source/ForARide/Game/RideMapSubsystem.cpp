#include "Game/RideMapSubsystem.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

const Ride::RideMap* URideMapSubsystem::Open(const FString& Name)
{
	if (Map && Opened == Name) return Map.Get();
	const FString File = FPaths::ProjectDir() / TEXT("Data") / Name + TEXT(".ride"); TArray64<uint8> Bytes;
	if (!FFileHelper::LoadFileToArray(Bytes, *File)) { UE_LOG(LogTemp, Error, TEXT("No map at %s"), *File); return nullptr; }
	TUniquePtr<Ride::RideMap> Fresh = MakeUnique<Ride::RideMap>(); if (!Fresh->Read(Bytes.GetData(), size_t(Bytes.Num()))) { UE_LOG(LogTemp, Error, TEXT("%s is not a map this version can read"), *File); return nullptr; }
	Map = MoveTemp(Fresh); Opened = Name; return Map.Get();
}
