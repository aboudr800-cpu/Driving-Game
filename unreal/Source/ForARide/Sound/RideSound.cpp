#include "Sound/RideSound.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

URideSound::URideSound(const FObjectInitializer& Init) : Super(Init) { NumChannels = 2; bAutoActivate = false; }
bool URideSound::Init(int32& SampleRate) { NumChannels = 2; Rate = SampleRate; return true; }

void URideSound::Play(const Ride::CarSpec& Car)
{
	const FString Folder = FPaths::ProjectDir() / TEXT("Import/Sounds"); const auto Load = [&Folder](const std::string& Name, Ride::Recording& Into) { TArray64<uint8> B; return FFileHelper::LoadFileToArray(B, *(Folder / FString(UTF8_TO_TCHAR(Name.c_str())) + TEXT(".wav"))) && Into.Read(B.GetData(), size_t(B.Num())); };
	Stop(); Initialize(); { TSharedPtr<Ride::CarMixer> New = MakeShared<Ride::CarMixer>(Car, Load, double(Rate)); New->SetTaste(Taste); const FScopeLock L(&Changing); ::Swap(Mixer, New); } /* the sound card's thread may still be busy with the last one */ if (Mixer->Missing) UE_LOG(LogTemp, Warning, TEXT("%d recordings are missing in %s"), Mixer->Missing, *Folder); Start();
}

TSharedPtr<Ride::Sirens> URideSound::Sirens() { if (!Cops) Cops = MakeShared<Ride::Sirens>(double(Rate)); return Cops; }
TSharedPtr<Ride::StormSound> URideSound::Storm()
{
	if (!Sky) { const FString Folder = FPaths::ProjectDir() / TEXT("Import/Sounds"); Sky = MakeShared<Ride::StormSound>(double(Rate), [&Folder](const std::string& Name, Ride::Recording& Into) { TArray64<uint8> B; return FFileHelper::LoadFileToArray(B, *(Folder / FString(UTF8_TO_TCHAR(Name.c_str())) + TEXT(".wav"))) && Into.Read(B.GetData(), size_t(B.Num())); }); if (Sky->Missing) UE_LOG(LogTemp, Warning, TEXT("The thunder is missing: node tools/unreal/prepare.mjs --again sounds")); } return Sky;
}
TSharedPtr<Ride::Radios> URideSound::Music() { if (!Songs) Songs = MakeShared<Ride::Radios>(double(Rate)); return Songs; }
bool URideSound::Wav(const std::string& Name, Ride::Recording& Into) const { TArray64<uint8> B; return FFileHelper::LoadFileToArray(B, *(FPaths::ProjectDir() / TEXT("Import/Sounds") / FString(UTF8_TO_TCHAR(Name.c_str())) + TEXT(".wav"))) && Into.Read(B.GetData(), size_t(B.Num())); }
TSharedPtr<Ride::AirSound> URideSound::Air() { if (!Around) { Around = MakeShared<Ride::AirSound>(double(Rate), [this](const std::string& N, Ride::Recording& R) { return Wav(N, R); }); if (Around->Missing) UE_LOG(LogTemp, Warning, TEXT("The city's air is missing: node tools/unreal/prepare.mjs --again ambience")); } return Around; }
TSharedPtr<Ride::PassingSound> URideSound::Passing() { if (!Others) Others = MakeShared<Ride::PassingSound>(double(Rate), [this](const std::string& N, Ride::Recording& R) { return Wav(N, R); }); return Others; }
TSharedPtr<Ride::EchoSound> URideSound::Echo() { if (!Rocks) Rocks = MakeShared<Ride::EchoSound>(double(Rate)); return Rocks; }
static void Unpack(const TCHAR* Folder, const TCHAR* Name, Ride::VoicePack& Into)
{
	const FString From = FPaths::ProjectDir() / Folder / Name; TArray64<uint8> Index, Sound; if (FFileHelper::LoadFileToArray(Index, *(From + TEXT(".txt"))) && FFileHelper::LoadFileToArray(Sound, *(From + TEXT(".bin")))) Into.Read(std::string(reinterpret_cast<const char*>(Index.GetData()), size_t(Index.Num())), std::vector<uint8_t>(Sound.GetData(), Sound.GetData() + Sound.Num()));
}
TSharedPtr<Ride::StepSound> URideSound::Steps()
{
	if (!Foot) { const TSharedPtr<Ride::StepSound> New = MakeShared<Ride::StepSound>(double(Rate)); Ride::VoicePack Pack; Unpack(TEXT("Sounds"), TEXT("sounds"), Pack); if (!Ride::Stock(*New, Pack)) UE_LOG(LogTemp, Warning, TEXT("The recordings of steps, doors and crashes are missing: unreal/Sounds comes with the repository")); Foot = New; } return Foot; // filled before the sound card's thread can see it
}
TSharedPtr<Ride::VoicePack> URideSound::Spoken()
{
	if (!Lines) { Lines = MakeShared<Ride::VoicePack>(); Unpack(TEXT("Voices"), TEXT("voices"), *Lines); if (!Lines->Any()) UE_LOG(LogTemp, Warning, TEXT("The voices of the casino are missing: unreal/Voices comes with the repository")); } return Lines;
}
TSharedPtr<Ride::VoiceSound> URideSound::Talk() { if (!Talkers) Talkers = MakeShared<Ride::VoiceSound>(double(Rate)); return Talkers; }

int32 URideSound::OnGenerateAudio(float* OutAudio, int32 NumSamples)
{
	TSharedPtr<Ride::CarMixer> M; { const FScopeLock L(&Changing); M = Mixer; } if (M) M->Fill(OutAudio, NumSamples / 2); else FMemory::Memzero(OutAudio, NumSamples * sizeof(float));
	if (Rocks) Rocks->Run(OutAudio, NumSamples / 2); // before anything else is mixed in: music does not come back from rocks
	const float To = Loud; if (To != 1 || Heard != 1) for (int32 I = 0; I + 1 < NumSamples; I += 2) { Heard += (To - Heard) * .0004f; OutAudio[I] *= Heard; OutAudio[I + 1] *= Heard; }
	if (Foot) Foot->Add(OutAudio, NumSamples / 2); if (Talkers) Talkers->Add(OutAudio, NumSamples / 2); if (Cops) Cops->Add(OutAudio, NumSamples / 2); if (Sky) Sky->Add(OutAudio, NumSamples / 2); if (Songs) Songs->Add(OutAudio, NumSamples / 2); if (Others) Others->Add(OutAudio, NumSamples / 2); if (Around) Around->Add(OutAudio, NumSamples / 2);
	return NumSamples;
}
