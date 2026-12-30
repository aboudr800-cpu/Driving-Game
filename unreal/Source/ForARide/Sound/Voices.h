// Spoken words: the pack of recordings that tools/unreal/voices.py makes, and the voices in the room, each from where its person stands, over the car's sound card like everything else.
// Plain C++, no Unreal; tested by unreal/Tests/Voices.cpp.
#pragma once
#include <array>
#include <map>
#include <memory>
#include <mutex>
#include <span>
#include <string>
#include <vector>

namespace Ride
{
	class VoicePack
	{
	public:
		struct Line { std::string Who, What, Words; size_t At = 0, Size = 0; double Long = 0; }; std::vector<Line> Lines; // At, Size: where its MP3 is in the pack; Long: seconds
		bool Read(const std::string& Index, std::vector<uint8_t> Sound); bool Any() const { return !Lines.empty(); }
		const std::vector<int>& Ways(const std::string& Who, const std::string& What) const { static const std::vector<int> None; const auto I = By.find(Who + " " + What); return I == By.end() ? None : I->second; } // every way this person says it, as numbers in Lines
		struct Clip { std::vector<float> Data; std::vector<float> Open; double Rate = 24000; }; std::shared_ptr<const Clip> Take(int Line) const; // unpacks one; Open: how far the mouth is open, a hundred times a second, 0 to 1
	private:
		std::vector<uint8_t> Mp3; std::map<std::string, std::vector<int>> By;
	};

	class VoiceSound
	{
	public:
		static constexpr size_t Most = 12; explicit VoiceSound(double Rate) : Hz(Rate) {} // Most: people who can talk; one says one thing at a time
		void Say(size_t Who, std::shared_ptr<const VoicePack::Clip> What); void Place(size_t Who, double Far, double Pan); void Hush(); // Place: once a picture, how many metres away and how far to the right, -1 to 1
		double Mouth(size_t Who) const; bool Talks(size_t Who) const; void Add(float* Out, int Frames); // Add: on the sound card's thread
		static double Loud(double Far); // what is left of a voice so far away
	private:
		struct One { std::shared_ptr<const VoicePack::Clip> Is; double At = 0, L = 0, R = 0, Dull = 0, Is1 = 0; std::array<float, 4096> Room{}; size_t In = 0; int Rest = 0; }; // Rest: frames the room still answers
		struct Ask { std::shared_ptr<const VoicePack::Clip> New; bool bNew = false; double Far = 99, Pan = 0; }; mutable std::mutex Door; std::array<Ask, Most> Asks; std::array<One, Most> On; std::array<double, Most> Heard_{}; std::array<std::shared_ptr<const VoicePack::Clip>, Most> Says{}; double Hz;
	};
}
