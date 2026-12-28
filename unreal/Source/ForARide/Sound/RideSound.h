#pragma once
#include "CoreMinimal.h"
#include "Components/SynthComponent.h"
#include "Sound/CarMixer.h"
#include "RideSound.generated.h"

// Plays what CarMixer mixes. The recordings are read from Import/Sounds beside the project (tools/unreal/export_sounds.mjs makes them).
UCLASS()
class FORARIDE_API URideSound : public USynthComponent
{
	GENERATED_BODY()

public:
	URideSound(const FObjectInitializer& Init);
	void Play(const Ride::CarSpec& Car); void Tell(double Dt, const Ride::EngineState& Car, const Ride::RoadNoise& Road) { if (Mixer) Mixer->Tell(Dt, Car, Road); }

protected:
	virtual bool Init(int32& SampleRate) override; virtual int32 OnGenerateAudio(float* OutAudio, int32 NumSamples) override;

private:
	TSharedPtr<Ride::CarMixer> Mixer; int32 Rate = 48000;
};
