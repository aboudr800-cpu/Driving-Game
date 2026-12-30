#include "Sound/Jukebox.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <sstream>

namespace Ride
{
	const std::array<const char*, 3> FromNames = {"radio", "mine", "youtube"};
	double& SoundSet::Of(const std::string& Id) { return Id == "bass" ? Bass : Id == "mids" ? Mids : Id == "treble" ? Treble : Id == "sub" ? Sub : Id == "balance" ? Balance : Id == "speakers" ? Speakers : SpeedLoud; }
	static void Letter(std::string& S, uint32_t U) { if (U < 0x80) S += char(U); else if (U < 0x800) { S += char(0xC0 | U >> 6); S += char(0x80 | (U & 63)); } else if (U < 0x10000) { S += char(0xE0 | U >> 12); S += char(0x80 | (U >> 6 & 63)); S += char(0x80 | (U & 63)); } else { S += char(0xF0 | U >> 18); S += char(0x80 | (U >> 12 & 63)); S += char(0x80 | (U >> 6 & 63)); S += char(0x80 | (U & 63)); } }
	// Title, artist and cover from the tag at the start of an MP3.
	Tags ReadTags(std::span<const uint8_t> B)
	{
		Tags T; if (B.size() < 20 || B[0] != 'I' || B[1] != 'D' || B[2] != '3' || B[3] < 3) return T; const auto Safe = [&B](size_t I) { return size_t(B[I]) << 21 | size_t(B[I + 1]) << 14 | size_t(B[I + 2]) << 7 | size_t(B[I + 3]); }; const auto Big = [&B](size_t I) { return size_t(B[I]) << 24 | size_t(B[I + 1]) << 16 | size_t(B[I + 2]) << 8 | size_t(B[I + 3]); }; const size_t End = std::min(B.size(), 10 + Safe(6));
		const auto Words = [&B](size_t A, size_t E) { std::string S; if (A >= E) return S; const int How = B[A++]; if (How == 0) { for (; A < E && B[A]; A++) Letter(S, B[A]); } else if (How == 3) { for (; A < E && B[A]; A++) S += char(B[A]); } else { bool bLow = How == 1; if (How == 1 && A + 1 < E) { if (B[A] == 0xFE && B[A + 1] == 0xFF) { bLow = false; A += 2; } else if (B[A] == 0xFF && B[A + 1] == 0xFE) A += 2; } uint32_t High = 0; for (; A + 1 < E; A += 2) { const uint32_t U = bLow ? uint32_t(B[A] | B[A + 1] << 8) : uint32_t(B[A] << 8 | B[A + 1]); if (!U) break; if (U >= 0xD800 && U < 0xDC00) { High = U; continue; } if (U >= 0xDC00 && U < 0xE000) { if (High) Letter(S, 0x10000 + ((High - 0xD800) << 10) + (U - 0xDC00)); High = 0; continue; } Letter(S, U); } } while (!S.empty() && S.back() == ' ') S.pop_back(); while (!S.empty() && S.front() == ' ') S.erase(0, 1); return S; };
		size_t I = 10; if (B[5] & 64) I += B[3] == 4 ? Safe(10) : Big(10) + 4; while (I + 10 < End)
		{
			const std::string Id(reinterpret_cast<const char*>(&B[I]), 4); const size_t Size = B[3] == 4 ? Safe(I + 4) : Big(I + 4), At = I + 10, To = At + Size; if (!std::all_of(Id.begin(), Id.end(), [](char C) { return (C >= 'A' && C <= 'Z') || (C >= '0' && C <= '9'); }) || !Size || To > End || To < At) break;
			if (Id == "TIT2") T.Title = Words(At, To); else if (Id == "TPE1") T.Artist = Words(At, To); else if (Id == "APIC" && !T.PicSize) { const bool bWide = B[At] == 1 || B[At] == 2; size_t J = At + 1; while (J < To && B[J]) J++; J += 2; if (bWide) { while (J + 1 < To && (B[J] || B[J + 1])) J += 2; J += 2; } else { while (J < To && B[J]) J++; J++; } if (J + 100 < To) { T.PicAt = J; T.PicSize = To - J; } } I = To;
		}
		return T;
	}
	static bool Is(const std::string& S, size_t Low, size_t High) { return S.size() >= Low && S.size() <= High && std::all_of(S.begin(), S.end(), [](char C) { return std::isalnum(uint8_t(C)) || C == '_' || C == '-'; }); }
	bool ReadLink(const std::string& Given, std::string& Id, std::string& List)
	{
		Id.clear(); List.clear(); std::string T = Given; T.erase(std::remove_if(T.begin(), T.end(), [](char C) { return C == ' ' || C == '\n' || C == '\r' || C == '\t'; }), T.end()); if (Is(T, 11, 11)) { Id = T; return true; } if (const size_t P = T.find("://"); P != std::string::npos) T = T.substr(P + 3); const size_t Cut = T.find_first_of("/?"); if (Cut == std::string::npos) return false; std::string Host = T.substr(0, Cut), Rest = T.substr(Cut); for (const char* const W : {"www.", "m.", "music."}) if (Host.starts_with(W)) { Host = Host.substr(std::strlen(W)); break; } if (Host != "youtube.com" && Host != "youtu.be" && Host != "youtube-nocookie.com") return false;
		if (const size_t H = Rest.find('#'); H != std::string::npos) Rest.resize(H); const size_t Q = Rest.find('?'); const std::string Way = Rest.substr(0, Q), Ask = Q == std::string::npos ? "" : "&" + Rest.substr(Q + 1); const auto Of = [&Ask](const char* K) { const size_t A = Ask.find(std::string("&") + K + "="); if (A == std::string::npos) return std::string(); const size_t B = A + std::strlen(K) + 2; return Ask.substr(B, Ask.find('&', B) - B); }; std::vector<std::string> Part; { std::istringstream S(Way); for (std::string P; std::getline(S, P, '/');) if (!P.empty()) Part.push_back(P); }
		const std::string V = Host == "youtu.be" ? Part.empty() ? "" : Part[0] : Part.size() > 1 && (Part[0] == "shorts" || Part[0] == "live" || Part[0] == "embed" || Part[0] == "v") ? Part[1] : Of("v"); if (Is(V, 11, 11)) Id = V; if (const std::string L = Of("list"); Is(L, 12, 64)) List = L; return !Id.empty() || !List.empty();
	}

	const Track* Jukebox::Playlist() const { return Source == From::Tube && size_t(Index) < Links.size() && !Links[size_t(Index)].List.empty() ? &Links[size_t(Index)] : nullptr; }
	Track Jukebox::SongAt(const Track& L, int I) const { Track T; T.Id = L.Songs[size_t(I)]; const auto N = Names.find(T.Id); T.Title = N == Names.end() ? "Song " + std::to_string(I + 1) : N->second.first; if (N != Names.end()) T.Artist = N->second.second; return T; }
	Track Jukebox::Label(const Track& L) const { Track T = L; if (!L.List.empty()) { const auto N = Names.find(L.List); T.Title = N != Names.end() ? N->second.first : L.bListed ? "YouTube playlist" : L.Title; T.Artist = L.bListed ? "Playlist, " + std::to_string(L.Songs.size()) + (L.Songs.size() == 1 ? " song" : " songs") : "Playlist"; } return T; }
	Track Jukebox::Now() const { if (const Track* L = Playlist(); L && Song >= 0 && size_t(Song) < L->Songs.size()) return SongAt(*L, Song); const auto& A = Of(Source); return size_t(Index) < A.size() ? A[size_t(Index)] : Track(); }
	int Jukebox::Count() const { const Track* L = Playlist(); return L && !L->Songs.empty() ? int(L->Songs.size()) : int(Of(Source).size()); } int Jukebox::Place() const { const Track* L = Playlist(); return L && !L->Songs.empty() ? std::max(0, Song) : Index; }
	int Jukebox::Step(int At, int By, int N) const { if (N <= 0) return -1; if (Order.empty()) return ((At + By) % N + N) % N; const auto F = std::find(Order.begin(), Order.end(), At); const int I = F == Order.end() ? 0 : int(F - Order.begin()); return Order[size_t(((I + By) % N + N) % N)]; }
	void Jukebox::Mix_() { if (!bShuffle) { Order.clear(); return; } const int N = Count(), P = Place(); if (int(Order.size()) == N) return; Order.clear(); for (int I = 0; I < N; I++) if (I != P) Order.push_back(I); for (int I = int(Order.size()) - 1; I > 0; I--) std::swap(Order[size_t(I)], Order[size_t(Dice() * (I + 1))]); if (N) Order.insert(Order.begin(), P); }

	void Jukebox::Play(From S, int I, int Nr)
	{
		auto& L = Of(S); if (I < 0 || size_t(I) >= L.size()) return; const From WasS = Source; const int WasI = Index; Source = S; Index = I; bPlays = bStarted = true; Note.clear(); Time = Length = 0; const Track& T = L[size_t(I)]; const int N = Playlist() ? int(T.Songs.size()) : 0; const auto At = std::find(T.Songs.begin(), T.Songs.end(), T.Id); Song = N ? Nr >= 0 ? std::min(Nr, N - 1) : bShuffle ? int(Dice() * N) : At == T.Songs.end() ? 0 : int(At - T.Songs.begin()) : -1;
		if (WasS != S || (S == From::Tube && WasI != I) || int(Order.size()) != Count()) Order.clear(); Mix_(); Touch(); if (S == From::Tube) { if (bBlocked) { Blocked(""); return; } Say(Tell_::Video, N ? SongAt(T, Song) : T); } else { if (WasS == From::Tube) Say(Tell_::Stop); Say(Tell_::File, T); }
	}
	void Jukebox::Go(int By)
	{
		if (By < 0 && Time > 4) { Seek(0); return; } const Track* L = Playlist(); if (!L) { if (Count()) Play(Source, Step(Index, By, Count())); } else if (!L->Songs.empty()) Play(From::Tube, Index, Step(Song, By, Count())); else Say(By < 0 ? Tell_::LastVideo : Tell_::NextVideo);
	}
	void Jukebox::Toggle() { if (bPlays) { bPlays = false; Say(Tell_::Pause); } else if (!bStarted) { Play(Source, Index, Song); return; } else { bPlays = true; Say(Tell_::Resume); } Touch(); }
	double TubeLoud(double V) { return 1 - std::pow(1 - std::clamp(V / Loudest, 0., 1.), 4); } double BesideTube(double V) { return 1 - .65 * std::sqrt(std::clamp(V / Loudest, 0., 1.)); }
	void Jukebox::Seek(double K) { Time = K * Length; Say(Tell_::Seek, {}, Time); Touch(); } void Jukebox::SetShuffle(bool bOn) { bShuffle = bOn; Order.clear(); Mix_(); Save(); } void Jukebox::SetVolume(double V) { Volume = std::round(std::clamp(V, 0., Loudest) * 200) / 200; Say(Tell_::Loud, {}, Volume); Save(); }
	// What cannot be played is skipped, but it does not go round for ever.
	void Jukebox::Fail() { const auto& L = Of(Source); if (size_t(Index) < L.size()) Broken.insert(L[size_t(Index)].File); if (std::all_of(L.begin(), L.end(), [this](const Track& T) { return Broken.contains(T.File); })) { bPlays = bStarted = false; Note = Source == From::Radio ? "The music files are missing" : "These files cannot be played"; Broken.clear(); Touch(); } else { Time = 0; Go(1); } }

	bool Jukebox::AddLink(const std::string& T) { Track L; if (!ReadLink(T, L.Id, L.List)) return false; for (const Track& O : Links) if (O.Id == L.Id && O.List == L.List) return true; L.Title = L.List.empty() ? "Video " + L.Id : "YouTube playlist"; L.Artist = "YouTube"; Links.push_back(L); Save(); return true; }
	void Jukebox::Remove(From S, int I) { auto& L = Of(S); if (S == From::Radio || I < 0 || size_t(I) >= L.size()) return; const bool bHere = Source == S; L.erase(L.begin() + I); if (S == From::Tube) Open = -1; if (bHere && Index == I) { Say(Tell_::Stop); bPlays = bStarted = false; Source = From::Radio; Index = 0; Song = -1; } else if (bHere && Index > I) Index--; Order.clear(); Mix_(); Save(); }
	void Jukebox::Refresh(int I) { if (I < 0 || size_t(I) >= Links.size() || Links[size_t(I)].List.empty()) return; Track& L = Links[size_t(I)]; Back = Playlist() == &L && Song >= 0 && size_t(Song) < L.Songs.size() ? L.Songs[size_t(Song)] : ""; L.Songs.clear(); L.bListed = false; Play(From::Tube, I); }
	void Jukebox::Listed(const std::vector<std::string>& Ids, int At) { Track* L = Source == From::Tube && size_t(Index) < Links.size() ? &Links[size_t(Index)] : nullptr; if (!L || L->List.empty() || L->bListed || Ids.empty()) return; L->Songs.assign(Ids.begin(), Ids.begin() + ptrdiff_t(std::min<size_t>(Ids.size(), 500))); L->bListed = true; Save(); const auto F = std::find(L->Songs.begin(), L->Songs.end(), Back); const int B = Back.empty() || F == L->Songs.end() ? -1 : int(F - L->Songs.begin()); Back.clear(); Play(From::Tube, Index, B >= 0 ? B : bShuffle ? -1 : std::clamp(At, 0, int(L->Songs.size()) - 1)); }
	void Jukebox::Learn(const std::string& Id, const std::string& Title, const std::string& Artist) { if (Title.empty() || Id.empty()) return; auto& N = Names[Id]; const std::pair P{Title, Artist}; if (N != P) { N = P; for (Track& L : Links) if (L.List.empty() && L.Id == Id) { L.Title = Title; L.Artist = Artist; } Save(); } }
	void Jukebox::Refused(int E)
	{
		if (Source != From::Tube || size_t(Index) >= Links.size()) return; const Track& L = Links[size_t(Index)]; const std::string T = Now().Title, Why = E == 101 || E == 150 || E == 153 ? "The owner of " + T + " does not allow it to play outside YouTube." : "YouTube cannot play " + T + "."; if (!L.List.empty() && !L.bListed) { if (++Missed < 6) { Say(Tell_::NextVideo); return; } Missed = 0; } Say(Tell_::Pause); int Next = -1;
		if (!L.Songs.empty()) { Broken.insert(L.Songs[size_t(std::max(0, Song))]); int At = Song; for (size_t K = 1; K < L.Songs.size() && Next < 0; K++) { At = Step(At, 1, int(L.Songs.size())); if (!Broken.contains(L.Songs[size_t(At)])) Next = At; } if (Next >= 0) { Play(From::Tube, Index, Next); Note = Why; Touch(); return; } } Broken.insert(L.List.empty() ? L.Id : L.List); for (size_t I = 0; I < Links.size() && Next < 0; I++) if (!Broken.contains(Links[I].List.empty() ? Links[I].Id : Links[I].List)) Next = int(I); const bool bClosed = !L.List.empty() && !L.bListed; if (Next >= 0) Play(From::Tube, Next); else { Say(Tell_::Stop); bPlays = bStarted = false; Broken.clear(); } Note = bClosed ? "YouTube did not open this playlist. Make sure it is set to Public or Unlisted." : Why; Touch();
	}
	void Jukebox::Blocked(const std::string& Why) { if (Source == From::Tube) { Say(Tell_::Stop); Source = From::Radio; Index = 0; Song = -1; bPlays = bStarted = false; Order.clear(); } if (!Why.empty()) Note = Why; Touch(); }

	static std::string Flat(std::string S) { for (char& C : S) if (C == '\n' || C == '\t' || C == '\r') C = ' '; return S; }
	std::string Jukebox::Text() const { std::ostringstream S; S << "shuffle\t" << bShuffle << "\n"; for (const Track& L : Links) { S << "link\t" << L.Id << "\t" << L.List << "\t" << Flat(L.Title) << "\t" << Flat(L.Artist) << "\t"; for (const auto& I : L.Songs) S << I << " "; S << "\n"; } size_t N = 0; for (const auto& [Id, W] : Names) if (N++ < 3000) S << "name\t" << Id << "\t" << Flat(W.first) << "\t" << Flat(W.second) << "\n"; return S.str(); }
	void Jukebox::Read(const std::string& K) { std::istringstream S(K); for (std::string L; std::getline(S, L);) { std::vector<std::string> P; size_t A = 0; for (;;) { const size_t E = L.find('\t', A); P.push_back(L.substr(A, E - A)); if (E == std::string::npos) break; A = E + 1; } if (P[0] == "shuffle" && P.size() > 1) bShuffle = P[1] == "1"; else if (P[0] == "name" && P.size() > 3) Names[P[1]] = {P[2], P[3]}; else if (P[0] == "link" && P.size() > 5) { Track T; T.Id = Is(P[1], 11, 11) ? P[1] : ""; T.List = Is(P[2], 12, 64) ? P[2] : ""; if (T.Id.empty() && T.List.empty()) continue; T.Title = P[3]; T.Artist = P[4]; std::istringstream Q(P[5]); for (std::string I; Q >> I;) if (Is(I, 11, 11)) T.Songs.push_back(I); T.bListed = !T.Songs.empty(); Links.push_back(T); } } Touch(); }
}
