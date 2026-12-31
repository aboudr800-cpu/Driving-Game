// What the car plays: the radio's songs, the player's own MP3s and YouTube links with their playlists; what comes next, shuffled or not. Plain C++, no Unreal; tested by unreal/Tests/Dash.cpp. It only says what to play: Sound/Radio plays files, Game/RideTube the videos. A copy of the browser game's src/music.js.
#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <set>
#include <span>
#include <string>
#include <vector>

namespace Ride
{
	struct Track { std::string Title, Artist, File, Id, List; std::vector<std::string> Songs; bool bListed = false; }; // File: an MP3. Id: a video. List: a playlist, whose Songs are known once YouTube has told them (bListed)
	struct Tags { std::string Title, Artist; size_t PicAt = 0, PicSize = 0; }; Tags ReadTags(std::span<const uint8_t> Mp3); bool ReadLink(const std::string& Text, std::string& Id, std::string& List); // any usual YouTube address, or a bare video id
	struct SoundSet { double Bass = 0, Mids = 0, Treble = 0, Sub = 0, Balance = 0, Speakers = 1, SpeedLoud = 0; double& Of(const std::string& Id); bool operator==(const SoundSet&) const = default; }; // how the car's stereo is set; kept with the other choices
	enum class From : uint8_t { Radio, Mine, Tube }; extern const std::array<const char*, 3> FromNames; constexpr double Loudest = 1.5;
	double TubeLoud(double Volume); double BesideTube(double Volume); // TubeLoud: what YouTube's own player is told, 0 to 1. It cannot go beyond its full volume, so the game's own sounds step back while a video plays: BesideTube is how much of them is left
	class Jukebox
	{
	public:
		std::vector<Track> Radio, Mine, Links; From Source = From::Radio, Tab = From::Radio; int Index = 0, Song = -1, Open = -1; bool bPlays = false, bShuffle = false, bBlocked = false; double Volume = .6, Time = 0, Length = 0; std::string Note; uint32_t Version = 0, Luck = 1; // Song: the place in a playlist; Open: the playlist whose songs are being looked at. Time and Length come from whoever plays
		enum class Tell_ : uint8_t { File, Video, Pause, Resume, Seek, Stop, NextVideo, LastVideo, Loud }; std::function<void(Tell_, const Track&, double)> Out; std::function<void()> Keep; // File, Video: start this one
		std::vector<Track>& Of(From S) { return S == From::Radio ? Radio : S == From::Mine ? Mine : Links; } const std::vector<Track>& Of(From S) const { return const_cast<Jukebox*>(this)->Of(S); } const Track* Playlist() const; Track Now() const; int Count() const; int Place() const; Track SongAt(const Track& L, int I) const; Track Label(const Track& L) const; bool Bad(const std::string& Key) const { return Broken.contains(Key); } bool Started() const { return bStarted; }
		void Play(From S, int I, int SongNr = -1); void Go(int By); void Toggle(); void Seek(double Share); void SetShuffle(bool bOn); void SetVolume(double V); void Touch() { Version++; } void Fail(); void Ended() { Go(1); }
		bool AddLink(const std::string& Text); void Remove(From S, int I); void Refresh(int I); void Listed(const std::vector<std::string>& Ids, int At); void Learn(const std::string& Id, const std::string& Title, const std::string& Artist); void Refused(int Error); void Blocked(const std::string& Why); // Listed to Blocked: what YouTube's player says
		std::string Text() const; void Read(const std::string& Kept); // links, names, shuffle
	private:
		std::vector<int> Order; std::set<std::string> Broken; std::map<std::string, std::pair<std::string, std::string>> Names; std::string Back; bool bStarted = false; int Missed = 0; double Dice() { Luck = Luck * 1664525u + 1013904223u; return Luck / 4294967296.; } void Mix_(); int Step(int At, int By, int N) const; void Say(Tell_ T, const Track& K = {}, double V = 0) { if (Out) Out(T, K, V); } void Save() { Version++; if (Keep) Keep(); }
	};
}
