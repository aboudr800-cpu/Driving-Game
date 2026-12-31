// Music in cars. In one's own, the player's songs, in full. Out of anybody else's - or one's own while one stands beside it - the same music as it comes out of a car: one place in the world, bass through the metal, the rest through the windows, a little late and with its pitch bent as the car goes by, each ear as a head hears it, and some of it handed back by the road.
// Friends' music is sent as it plays, one channel at 24000 a second, 4 bits each: whoever hears a car from outside hears no more than that anyway. Plain C++, no Unreal; tested by unreal/Tests/Radio.cpp. The browser game's src/stereo.js is its little sister.
#pragma once
#include <array>
#include <atomic>
#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <span>
#include <string>
#include <vector>
#include "Sound/CarMixer.h"
#include "Sound/CarSpeakers.h"
#include "Sound/Jukebox.h"

namespace Ride
{
	struct StereoAt { double Right = 0, Ahead = 5, Far = 5, Open = 0, Side = .7, Loud = 0, Shut = 0; bool operator==(const StereoAt&) const = default; }; // metres to the right and ahead of the listener, and altogether; Open: the car's windows, 0 to 1; Side: 1 seen from the side, 0 from in front or behind; Loud: 0 to 1.5, as its driver has it; Shut: how much the listener's own closed car keeps out
	class CarStereo // from one channel to two ears
	{
	public:
		explicit CarStereo(double Rate); void Set(const StereoAt& To); void Add(const float* Mono, int Frames, float* Out); static constexpr double Reach = 95; bool Heard() const { return Loud > 1e-5 || Goal.Loud > 0; } // Reach: metres until nothing is left
	private:
		struct Ear { double Late = 0, Low = 0, Keep = 1, Gain = 1; }; struct Way { double Late, High[2], Gain[2]; }; static Way HeadFor(double Right, double Ahead); float Taken(double Back) const; void Tune();
		double Hz; StereoAt Goal; double Loud = 0, Late = -1, Glass = .1, Around = .2, Lag[2]{}, High[2]{1, 1}, Vol[2]{1, 1}, Lp[2]{}, Dull = 0, AirNow = 15000, DoorNow = 260, TopNow = 1500; int Since = 0; Biquad Floor, Boom, Box, Door, Ring, Top, Air, Shut; double Hp = 0; std::vector<float> Line; size_t At = 0;
	};

	// ---- on its way
	struct SongPiece { static constexpr int Rate = 24000, Many = 480, Bytes = 2 + 3 + Many / 2; }; // a fiftieth of a second
	class SongSender { public: void Take(const float* Mono, int Many); bool Next(std::vector<uint8_t>& Out); private: std::vector<float> Wait; int Was = 0, Step = 0; uint16_t Nr = 0; }; // Next: true for every piece that is ready
	class SongLine // puts the pieces in order, fills holes with the fading echo of what was there, and gives them out at any rate
	{
	public:
		void Hear(std::span<const uint8_t> Piece); void Give(float* Mono, int Many, double Rate); bool Plays() const { return bRuns; }
	private:
		std::mutex Door; struct Kept { uint16_t Nr; std::array<int16_t, SongPiece::Many> S; }; std::deque<Kept> Wait; std::array<int16_t, SongPiece::Many> Last{}; std::vector<float> Out; double At = 0, Fade = 1; uint16_t Want = 0; int Holes = 0; bool bRuns = false;
	};

	// ---- one's own
	struct Song { std::string File, Title, Artist; }; Song SongFrom(const std::string& File); // "we-drove-all-night.mp3" or "Artist - Title.mp3"
	class Radio
	{
	public:
		explicit Radio(double Rate); ~Radio(); std::vector<Song> Songs; int Now = 0; std::atomic<bool> bOn{false}; std::atomic<double> Volume{.6}; // for the game's own thread; whoever reads files gives them to Load
		bool Load(std::vector<uint8_t> Mp3); void Set(bool bInside, const StereoAt& Outside, double Slider); CarSpeakers Cabin; /* what the car's own speakers make of it */ bool Ended() const { return bEnded; } bool Take(Tags& T, std::vector<uint8_t>& Pic) { const std::lock_guard<std::mutex> L(Door); if (!bTagged) return false; bTagged = false; T = Is; Pic = std::move(Art); return true; } /* once after every Load: what the file says about itself, and its cover */ int Step(int By) { if (Songs.empty()) return 0; Now = (Now + By + int(Songs.size()) * 9) % int(Songs.size()); return Now; } double Seconds() const { return Played; } double Length() const { return Long; } void Seek(double To); double Bass() const { return Low; } // Bass: how strong it is at this moment, 0 to 1, for the lights that follow the music
		void Add(float* Out, int Frames); bool Piece(std::vector<uint8_t>& Out) { const std::lock_guard<std::mutex> L(Door); return Sends.Next(Out); } std::atomic<bool> bSends{false}; // bSends: somebody near enough hears it too
	private:
		bool Decode(); struct Reader; std::unique_ptr<Reader> R; double Hz; std::mutex Door; CarStereo Street; std::vector<float> Pcm, Mono, Inner; double At = 0, In = 0, Vol = 0, InGoal = 1, Slide = 1; std::atomic<bool> bEnded{false}; std::atomic<double> Played{0}, Long{0}, Low{0}; std::vector<uint32_t> Frames_; int PerFrame = 1152; Tags Is; std::vector<uint8_t> Art; bool bTagged = false; Biquad Deep; double LowNow = 0; SongSender Sends; double Send = 0, SendLow = 0; std::vector<float> Small;
	};
	// Everything of this kind in one place, for the sound card's thread: the player's own radio, and the cars of up to four friends. Inside: how loud it is for somebody who sits in that car with them, otherwise 0.
	class Radios { public: explicit Radios(double Rate) : Hz(Rate), Mine(Rate) {} double Hz; Radio Mine; struct Other { explicit Other(double Rate) : Car(Rate) { Deep.LowPass(150, Rate); } SongLine Line; CarStereo Car; std::mutex Door; StereoAt At; double In = 0, WasIn = 0; bool bNew = false; Biquad Deep; double LowNow = 0; std::atomic<double> Low{0}; /* as Radio::Bass */ void Put(const StereoAt& To, double Inside) { const std::lock_guard<std::mutex> L(Door); At = To; In = Inside; bNew = true; } }; std::shared_ptr<Other> Of(uint64_t Who); void Forget(uint64_t Who); void Add(float* Out, int Frames); private: std::mutex Door; std::vector<std::pair<uint64_t, std::shared_ptr<Other>>> All; std::vector<float> Mono; };
}
