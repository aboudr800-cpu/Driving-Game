// A friend's voice on its way to the listener: over the headset radio, narrow and close to the ear however far they are, with a click when they start and stop; or through the air from where they stand or sit, quieter and duller with every metre and through shut windows, and on the side they are on. The browser game's src/voice.js.
// Plain C++, no Unreal; tested by unreal/Tests/Radio.cpp. Set from the game, Run from the sound card's thread.
#pragma once
#include <mutex>
#include "Sound/CarMixer.h"

namespace Ride
{
	enum VoiceWay : uint8_t { ByAir = 1, ByRadio = 2 }; constexpr int Channels = 5; constexpr double VoiceReach = 50; // what a piece of voice says about itself: its way, and above that the channel, see HowOf. Metres a voice carries
	inline uint8_t HowOf(bool bNear, bool bRadio, int Channel) { return uint8_t((bNear ? ByAir : 0) | (bRadio ? ByRadio : 0) | Channel << 4); } inline int ChannelOf(uint8_t How) { return How >> 4; }
	struct AirPath { double Loud = 0, Top = 750; }; AirPath Carry(double Metres, double Open); // Open: how far the two cars' windows are down, 0 to 1
	struct VoiceAt { bool bRadio = false, bNear = false; double Far = 1000, Right = 0, Open = 1; }; // Right: -1 to 1, which side of the head; Open: both windows together, 1 for somebody on foot
	class VoiceAir
	{
	public:
		explicit VoiceAir(double Rate); void Set(const VoiceAt& To) { const std::lock_guard<std::mutex> L(Door); At = To; } void Run(const float* Mono, float* Stereo, int Frames); // adds nothing: Stereo is written over
	private:
		double Hz; std::mutex Door; VoiceAt At; Biquad Low[2], Thin[2], Air[2]; double High = 0, Radio = 0, Near = 0, Pan = 0, Click = 0; bool bOver = false; uint32_t Seed = 11;
	};
}
