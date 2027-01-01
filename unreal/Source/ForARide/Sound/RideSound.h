#pragma once
#include "CoreMinimal.h"
#include "Components/SynthComponent.h"
#include "Foot/Steps.h"
#include "Sound/CarMixer.h"
#include "Sound/Echo.h"
#include "Sound/Passing.h"
#include "Sound/Radio.h"
#include "Sound/Siren.h"
#include "Sound/Storm.h"
#include "Sound/Foley.h"
#include "Sound/Voices.h"
#include <atomic>
#include "RideSound.generated.h"

// Plays what CarMixer mixes. The recordings are read from Import/Sounds beside the project (tools/unreal/export_sounds.mjs makes them).
UCLASS()
class FORARIDE_API URideSound : public USynthComponent
{
	GENERATED_BODY()

public:
	URideSound(const FObjectInitializer& Init);
	void Play(const Ride::CarSpec& Car); void SetTaste(double Long, double Hard) { Taste.Long = Long; Taste.Hard = Hard; if (Mixer) Mixer->SetTaste(Taste); } /* the player's exhaust: how long it pops, and how hard */ void Tell(double Dt, const Ride::EngineState& Car, const Ride::RoadNoise& Road) { Take(); Alive(Dt); if (Mixer) Mixer->Tell(Dt, Car, Road); }
	FString Says() const { return FString::Printf(TEXT("sound %s%s, loud %.2f x %.2f, started again %d times"), IsPlaying() ? TEXT("on") : TEXT("OFF"), Mixer ? TEXT("") : TEXT(" WITHOUT A CAR"), float(Whole), float(Loud), Again); } int32 Again = 0; // for Saved/Speed.txt
	TSharedPtr<Ride::Sirens> Sirens(); // of police cars around
	TSharedPtr<Ride::StormSound> Storm(); // rain and thunder
	TSharedPtr<Ride::Radios> Music(); // the player's own songs, and what comes out of friends' cars
	TSharedPtr<Ride::AirSound> Air(); TSharedPtr<Ride::PassingSound> Passing(); TSharedPtr<Ride::EchoSound> Echo(); // the air round the car, others that go by, and what tunnels and rocks give back of one's own
	TSharedPtr<Ride::VoicePack> Spoken(); TSharedPtr<Ride::VoiceSound> Talk(); // what the people of the casino can say, and their voices in the room
	void Given(float All, float Cars, float Apart) { Whole = All; Engines = Cars; Theirs = All * Apart; } void As(const URideSound& Mine) { Whole = Mine.Theirs; Engines = Mine.Engines; } /* what the player has set: Given to their own ears, and As those for every friend's car, which sounds by itself. Apart: how much of them comes into the closed car or the room one is in */
	TSharedPtr<Ride::StepSound> Steps(); void SetCarLoudness(float To) { Loud = To * Engines; } // Steps: feet, doors and the phone, played on top; the car's loudness for someone who walks away from it

protected:
	virtual bool Init(int32& SampleRate) override; virtual int32 OnGenerateAudio(float* OutAudio, int32 NumSamples) override;

private:
	struct FNext { FCriticalSection Lock; TSharedPtr<Ride::CarMixer> Is; int32 Nr = 0; }; TSharedPtr<FNext, ESPMode::ThreadSafe> Next = MakeShared<FNext, ESPMode::ThreadSafe>(); int32 Asked = 0; void Alive(double Dt); void Take(); /* the recordings of a car come from the disk in the background; until then the last one sounds on */
	FCriticalSection Changing; Ride::ExhaustTaste Taste; TSharedPtr<Ride::CarMixer> Mixer; TSharedPtr<Ride::StepSound> Foot; TSharedPtr<Ride::Sirens> Cops; TSharedPtr<Ride::StormSound> Sky; TSharedPtr<Ride::Radios> Songs; TSharedPtr<Ride::AirSound> Around; TSharedPtr<Ride::PassingSound> Others; TSharedPtr<Ride::EchoSound> Rocks; TSharedPtr<Ride::VoicePack> Lines; TSharedPtr<Ride::VoiceSound> Talkers; bool Wav(const std::string& Name, Ride::Recording& Into) const; std::atomic<float> Loud{1.f}; std::atomic<float> Whole{1.f}; std::atomic<uint32> Beats{0}; uint32 Beat = 0; double Since = 0; /* Whole is worked in here and not given to Unreal: a sound it takes for silent it may end for good. Beats: how often the sound card has asked for more */ float Engines = 1, Theirs = 1, WholeNow = 1; float Heard = 1; int32 Rate = 48000;
};
