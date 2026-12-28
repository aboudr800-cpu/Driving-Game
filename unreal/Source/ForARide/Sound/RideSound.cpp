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

int32 URideSound::OnGenerateAudio(float* OutAudio, int32 NumSamples)
{
	if (const TSharedPtr<Ride::CarMixer> M = Mixer) M->Fill(OutAudio, NumSamples / 2); else FMemory::Memzero(OutAudio, NumSamples * sizeof(float)); return NumSamples;
}
