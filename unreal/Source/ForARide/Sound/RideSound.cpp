#include "Sound/RideSound.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

URideSound::URideSound(const FObjectInitializer& Init) : Super(Init) { NumChannels = 2; bAutoActivate = false; }
bool URideSound::Init(int32& SampleRate) { NumChannels = 2; Rate = SampleRate; return true; }

void URideSound::Play(const Ride::CarSpec& Car)
{
	const FString Folder = FPaths::ProjectDir() / TEXT("Import/Sounds"); const auto Load = [&Folder](const std::string& Name, Ride::Recording& Into) { TArray64<uint8> B; return FFileHelper::LoadFileToArray(B, *(Folder / FString(UTF8_TO_TCHAR(Name.c_str())) + TEXT(".wav"))) && Into.Read(B.GetData(), size_t(B.Num())); };
	Stop(); Initialize(); Mixer = MakeShared<Ride::CarMixer>(Car, Load, double(Rate)); if (Mixer->Missing) UE_LOG(LogTemp, Warning, TEXT("%d recordings are missing in %s"), Mixer->Missing, *Folder); Start();
}

TSharedPtr<Ride::Sirens> URideSound::Sirens() { if (!Cops) Cops = MakeShared<Ride::Sirens>(double(Rate)); return Cops; }
TSharedPtr<Ride::StormSound> URideSound::Storm()
{
	if (!Sky) { const FString Folder = FPaths::ProjectDir() / TEXT("Import/Sounds"); Sky = MakeShared<Ride::StormSound>(double(Rate), [&Folder](const std::string& Name, Ride::Recording& Into) { TArray64<uint8> B; return FFileHelper::LoadFileToArray(B, *(Folder / FString(UTF8_TO_TCHAR(Name.c_str())) + TEXT(".wav"))) && Into.Read(B.GetData(), size_t(B.Num())); }); if (Sky->Missing) UE_LOG(LogTemp, Warning, TEXT("The thunder is missing: node tools/unreal/prepare.mjs --again sounds")); } return Sky;
}
TSharedPtr<Ride::Radios> URideSound::Music() { if (!Songs) Songs = MakeShared<Ride::Radios>(double(Rate)); return Songs; }
TSharedPtr<Ride::StepSound> URideSound::Steps() { if (!Foot) Foot = MakeShared<Ride::StepSound>(double(Rate)); return Foot; }

int32 URideSound::OnGenerateAudio(float* OutAudio, int32 NumSamples)
{
	if (const TSharedPtr<Ride::CarMixer> M = Mixer) M->Fill(OutAudio, NumSamples / 2); else FMemory::Memzero(OutAudio, NumSamples * sizeof(float));
	const float To = Loud; if (To != 1 || Heard != 1) for (int32 I = 0; I + 1 < NumSamples; I += 2) { Heard += (To - Heard) * .0004f; OutAudio[I] *= Heard; OutAudio[I + 1] *= Heard; }
	if (Foot) Foot->Add(OutAudio, NumSamples / 2); if (Cops) Cops->Add(OutAudio, NumSamples / 2); if (Sky) Sky->Add(OutAudio, NumSamples / 2); if (Songs) Songs->Add(OutAudio, NumSamples / 2);
	return NumSamples;
}
