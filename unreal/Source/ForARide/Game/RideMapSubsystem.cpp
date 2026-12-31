#include "Game/RideMapSubsystem.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

const Ride::RideMap* URideMapSubsystem::Open(const FString& Name)
{
	if (Map && Opened == Name) return Map.Get();
	const FString File = FPaths::ProjectDir() / TEXT("Data") / Name + TEXT(".ride"); TArray64<uint8> Bytes;
	if (!FFileHelper::LoadFileToArray(Bytes, *File)) { UE_LOG(LogTemp, Error, TEXT("No map at %s"), *File); return nullptr; }
	TUniquePtr<Ride::RideMap> Fresh = MakeUnique<Ride::RideMap>(); if (!Fresh->Read(Bytes.GetData(), size_t(Bytes.Num()))) { UE_LOG(LogTemp, Error, TEXT("%s is not a map this version can read"), *File); return nullptr; }
	if (TArray64<uint8> Own; FPaths::FileExists(FPaths::ChangeExtension(File, TEXT("lands"))) && !(FFileHelper::LoadFileToArray(Own, *FPaths::ChangeExtension(File, TEXT("lands"))) && Fresh->ReadLands(Own.GetData(), size_t(Own.Num())))) UE_LOG(LogTemp, Error, TEXT("%s: its lands cannot be read"), *File);
	if (FString Names; FPaths::FileExists(FPaths::ChangeExtension(File, TEXT("names"))) && FFileHelper::LoadFileToString(Names, *FPaths::ChangeExtension(File, TEXT("names")))) Fresh->ReadNames(TCHAR_TO_UTF8(*Names));
	Map = MoveTemp(Fresh); Opened = Name; return Map.Get();
}
