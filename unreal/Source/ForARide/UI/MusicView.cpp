#include "UI/MusicView.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace Ride
{
	static const Ink White{1, 1, 1, 1}, Dark{.02, .024, .03, 1}, Orange{1, .42, .10, 1}; static const char* const TabNames[] = {"Radio", "My music", "YouTube"};
	static std::string Clock(double T) { char B[16]; const int N = int(std::max(0., T)); std::snprintf(B, sizeof B, "%d:%02d", N / 60, N % 60); return B; }
	static std::string Cut(Face F, double Size, const std::string& T, double Room) { if (Sheet::Width(F, Size, T) <= Room) return T; std::string A = T; while (!A.empty() && Sheet::Width(F, Size, A + "...") > Room) { while (!A.empty() && (uint8_t(A.back()) & 0xC0) == 0x80) A.pop_back(); if (!A.empty()) A.pop_back(); } while (!A.empty() && A.back() == ' ') A.pop_back(); return A + "..."; }

	const Track* MusicView::Opened() const { if (!Box || Tab != From::Tube || In < 0 || size_t(In) >= Box->Links.size()) return nullptr; const Track& T = Box->Links[size_t(In)]; return T.Songs.empty() ? nullptr : &T; }
	std::vector<MusicView::Line> MusicView::Lines() const
	{
		std::vector<Line> L{{Job::Tabs}}; if (!Box) return L; L.push_back({Job::Play}); L.push_back({Job::Volume}); L.push_back({Job::Shuffle}); if (Tab != From::Radio) L.push_back({Job::Add});
		const Track* const P = Opened(); if (P) L.push_back({Job::Back}); const int N = P ? int(P->Songs.size()) : int(Box->Of(Tab).size()); for (int I = 0; I < N; I++) L.push_back({Job::Song, I}); return L;
	}
	int MusicView::Rows() const { return int(Lines().size()); }
	void MusicView::Take(int& Row, int By)
	{
		if (!Box) return; const auto L = Lines(); Row = std::clamp(Row, 0, int(L.size()) - 1); const auto Go = [this](From To) { Tab = To; In = -1; Slid = 0; }; if (By >= Tabs) { if (By < Tabs + 3) Go(From(By - Tabs)); Row = 0; return; } const Line R = L[size_t(Row)]; const int Way = By == -1 ? -1 : 1;
		switch (R.Is)
		{
		case Job::Tabs: Go(From((int(Tab) + Way + 3) % 3)); return;
		case Job::Play: if (By == Enter) { if (!Box->bPlays && Starts) Starts(); Box->Toggle(); } else if (By == 1 || By == -1) { if (Starts) Starts(); Box->Go(By); } return;
		case Job::Volume: if (By != Enter) Box->SetVolume(Box->Volume + Way * .05); return;
		case Job::Shuffle: Box->SetShuffle(!Box->bShuffle); return;
		case Job::Add: if (By != -1 && Add) { Says = Add(Tab == From::Mine ? "mine" : "youtube"); Said = 5; } return;
		case Job::Back: Row = 5 + In; In = -1; Slid = 0; return;
		case Job::Song: break;
		}
		if (By == Drop) { if (Tab == From::Tube && !Opened()) { Box->Remove(Tab, R.Nr); Row = std::min(Row, Rows() - 1); } return; }
		if (const Track* const P = Opened()) { if (By == -1) { Row = 5 + In; In = -1; Slid = 0; } else if (By == Enter) { if (Starts) Starts(); Box->Play(From::Tube, In, R.Nr); } (void)P; return; }
		if (By == 1 && Tab == From::Tube && !Box->Links[size_t(R.Nr)].Songs.empty()) { In = R.Nr; Row = 6; Slid = 0; return; } // right: into a playlist
		if (By == Enter) { if (Starts) Starts(); Box->Play(Tab, R.Nr); }
	}
	void MusicView::Draw(Sheet& S, int Row, double Dt, const std::function<void(double, double, double, double, int, int)>& Target)
	{
		const double U = S.High / 100, Side = 6 * U; S.Box(0, 0, S.Wide, S.High, Dark.Faded(.66)); if (!Box) return; if (!bCame) { bCame = true; if (Box->Started()) Tab = Box->Source; } Said = std::max(0., Said - Dt); const auto L = Lines(); Row = std::clamp(Row, 0, int(L.size()) - 1);
		const double Lw = std::min(56 * U, S.Wide * .36), Rx = Side + Lw + 7 * U, Rw = S.Wide - Side - Rx; const Track Now = Box->Now(); const bool bAny = !Now.Title.empty();
		S.Text(Face::Plain, Side, 18.5 * U, 1.7 * U, !Box->bPlays ? "Paused" : bHouse ? "Playing for the whole casino" : "Playing", Box->bPlays ? Orange : White.Faded(.6)); S.Text(Face::Strong, Side, 23.6 * U, 4 * U, Cut(Face::Strong, 4 * U, bAny ? Now.Title : "No music yet", Lw), White); S.Text(Face::Plain, Side, 27 * U, 2.2 * U, Cut(Face::Plain, 2.2 * U, bAny ? Now.Artist : "Add a YouTube link or your own MP3s", Lw), White.Faded(.7));
		S.Box(Side, 29.6 * U, Lw, .5 * U, White.Faded(.2), .25 * U); if (Box->Length > 0) { S.Box(Side, 29.6 * U, Lw * std::clamp(Box->Time / Box->Length, 0., 1.), .5 * U, Orange, .25 * U); S.Text(Face::Plain, Side, 32.6 * U, 1.6 * U, Clock(Box->Time), White.Faded(.6)); S.Text(Face::Plain, Side + Lw, 32.6 * U, 1.6 * U, Clock(Box->Length), White.Faded(.6), 1); }

		double Y = 36 * U; int At = 0; for (; At < int(L.size()) && L[size_t(At)].Is < Job::Back; At++)
		{
			const Line& R = L[size_t(At)]; const double H = 6.4 * U, Mid = Y + 4.1 * U; const bool bOn = At == Row; if (bOn) { S.Shade(Side - 1.4 * U, Y, Lw + 2.8 * U, H, Orange.Faded(.28), Orange.Faded(.06), Orange.Faded(.28), Orange.Faded(.06)); S.Box(Side - 1.4 * U, Y, .4 * U, H, Orange); } Target(Side - 1.4 * U, Y, Side + Lw + 1.4 * U, Y + H, At, 0);
			if (R.Is == Job::Tabs) { double X = Side; for (int T = 0; T < 3; T++) { const bool bIs = From(T) == Tab; const double W = Sheet::Width(Face::Strong, 2.4 * U, TabNames[T]) + 2.8 * U; S.Box(X, Y + 1 * U, W, 4.4 * U, bIs ? White : White.Faded(.12), .4 * U); S.Text(Face::Strong, X + W / 2, Mid, 2.4 * U, TabNames[T], bIs ? Dark : White.Faded(.85), .5); Target(X, Y, X + W, Y + H, At, Tabs + T); X += W + .9 * U; } Y += H + .8 * U; continue; }
			std::string Name, Value; if (R.Is == Job::Play) { Name = Box->bPlays ? "Pause" : "Play"; } else if (R.Is == Job::Volume) { Name = "Volume"; char B[16]; std::snprintf(B, sizeof B, "%.0f%%", Box->Volume * 100); Value = B; } else if (R.Is == Job::Shuffle) { Name = "Shuffle"; Value = Box->bShuffle ? "On" : "Off"; } else Name = Tab == From::Mine ? "Open my music folder" : "Add the link you copied";
			S.Text(Face::Strong, Side, Mid, 2.6 * U, Name, White); if (R.Is == Job::Play || R.Is == Job::Volume || R.Is == Job::Shuffle) { const double Ex = Side + Lw; const auto Arrow = [&](double X, int W) { S.Line({{X - W * .55 * U, Y + 2.2 * U}, {X + W * .55 * U, Y + 3.2 * U}, {X - W * .55 * U, Y + 4.2 * U}}, .32 * U, White.Faded(bOn ? 1 : .5)); Target(X - 2 * U, Y, X + 2 * U, Y + H, At, W); }; Arrow(Ex - 17 * U, -1); Arrow(Ex - 1 * U, 1); S.Text(Face::Strong, Ex - 9 * U, Mid, 2.4 * U, R.Is == Job::Play ? "Next song" : Value, White.Faded(.9), .5); if (R.Is == Job::Play) Target(Side - 1.4 * U, Y, Ex - 20 * U, Y + H, At, Enter); if (R.Is == Job::Shuffle) Target(Side - 1.4 * U, Y, Ex - 20 * U, Y + H, At, 1); } else Target(Side - 1.4 * U, Y, Side + Lw + 1.4 * U, Y + H, At, Enter);
			Y += H;
		}
		const std::string Foot = Said > 0 ? Says : !Box->Note.empty() ? Box->Note : Tab == From::Tube ? "Copy a video's or a playlist's address in your browser, then add it here." : bHouse ? "Friends in the casino hear it too. Whoever presses play last is the DJ." : ""; if (!Foot.empty()) { std::string Rest = Foot; double Fy = Y + 3.4 * U; while (!Rest.empty() && Fy < 90 * U) { size_t End = Rest.size(); while (End != std::string::npos && Sheet::Width(Face::Plain, 1.9 * U, Rest.substr(0, End)) > Lw) { const size_t B = Rest.rfind(' ', End - 1); if (B == std::string::npos || !B) break; End = B; } S.Text(Face::Plain, Side, Fy, 1.9 * U, Rest.substr(0, End), Said > 0 ? White : White.Faded(.65)); Rest = End < Rest.size() ? Rest.substr(End + 1) : ""; Fy += 2.7 * U; } }

		// The songs: as many as fit, and the chosen one always among them.
		const int First = At, Many = int(L.size()) - First; const double High = 5.6 * U, Top = 18 * U; const int Fits = std::max(1, int((S.High - 9 * U - Top) / High)); const double Want = std::clamp(double(Row - First) - Fits / 2, 0., double(std::max(0, Many - Fits))); Slid += (Want - Slid) * (1 - std::exp(-Dt * 14)); if (std::abs(Want - Slid) < .01) Slid = Want; const Track* const P = Opened();
		if (!Many) { S.Text(Face::Strong, Rx, Top + 5 * U, 3 * U, Tab == From::Tube ? "No links yet" : Tab == From::Mine ? "No songs yet" : "The radio's songs are missing", White); S.Text(Face::Plain, Rx, Top + 8.6 * U, 2.1 * U, Cut(Face::Plain, 2.1 * U, Tab == From::Tube ? "Playlists must be Public or Unlisted on YouTube" : Tab == From::Mine ? "MP3s go into Documents / For a Ride / Music" : "", Rw), White.Faded(.7)); return; }
		for (int I = int(Slid); I < Many && I - Slid <= Fits - 1 + .01; I++)
		{
			const int K = First + I; const Line& R = L[size_t(K)]; const double Ry = Top + (I - Slid) * High, Mid = Ry + 3.6 * U; if (Ry < Top - .01 * U) continue; const bool bOn = K == Row; if (bOn) { S.Shade(Rx - 1.4 * U, Ry, Rw + 1.4 * U, High, Orange.Faded(.28), Orange.Faded(.06), Orange.Faded(.28), Orange.Faded(.06)); S.Box(Rx - 1.4 * U, Ry, .4 * U, High, Orange); } Target(Rx - 1.4 * U, Ry, Rx + Rw, Ry + High, K, Enter);
			if (R.Is == Job::Back) { S.Line({{Rx + 1.2 * U, Ry + 1.9 * U}, {Rx + .3 * U, Ry + 2.8 * U}, {Rx + 1.2 * U, Ry + 3.7 * U}}, .32 * U, White); S.Text(Face::Strong, Rx + 4 * U, Mid, 2.3 * U, "All my links", White.Faded(.85)); continue; }
			const Track T = P ? Box->SongAt(*P, R.Nr) : Box->Label(Box->Of(Tab)[size_t(R.Nr)]); const bool bIs = Box->Started() && Box->Source == Tab && (P ? Box->Index == In && Box->Song == R.Nr : Box->Index == R.Nr); double End = Rx + Rw - 1 * U; if (!P && Tab == From::Tube && bOn) { S.Text(Face::Plain, End, Mid, 1.9 * U, "Remove", White.Faded(.75), 1); const double W = Sheet::Width(Face::Plain, 1.9 * U, "Remove"); Target(End - W - 1 * U, Ry, End + 1 * U, Ry + High, K, Drop); End -= W + 2.4 * U; } if (!P && !Box->Of(Tab)[size_t(R.Nr)].Songs.empty()) { S.Line({{End - .9 * U, Ry + 1.9 * U}, {End, Ry + 2.8 * U}, {End - .9 * U, Ry + 3.7 * U}}, .3 * U, White.Faded(.8)); Target(End - 2.4 * U, Ry, End + 1.2 * U, Ry + High, K, 1); End -= 2.8 * U; }
			if (bIs) { for (int B = 0; B < 3; B++) { const double H = (Box->bPlays ? .9 + .8 * std::abs(std::sin(Box->Time * (4.1 + B * 1.3) + B * 2)) : .5) * U; S.Box(Rx + B * .75 * U, Ry + 3.6 * U - H, .45 * U, H, Orange); } } else S.Text(Face::Plain, Rx + 1 * U, Mid, 1.9 * U, std::to_string(R.Nr + 1), White.Faded(.5), .5);
			const double Nx = Rx + 4 * U, Room = End - Nx, By_ = T.Artist.empty() ? 0 : std::min(Room * .38, Sheet::Width(Face::Plain, 1.95 * U, T.Artist)); S.Text(Face::Strong, Nx, Mid, 2.3 * U, Cut(Face::Strong, 2.3 * U, T.Title, Room - By_ - 2 * U), bIs ? Orange : White); if (By_ > 0) S.Text(Face::Plain, End, Mid, 1.95 * U, Cut(Face::Plain, 1.95 * U, T.Artist, By_ + .1), White.Faded(.65), 1); S.Box(Rx, Ry + High - .04 * U, Rw, .07 * U, White.Faded(.1));
		}
		if (Many > Fits) { const double H = Fits * High, B = std::max(4 * U, H * Fits / Many); S.Box(Rx + Rw + 1.2 * U, Top, .35 * U, H, White.Faded(.12), .17 * U); S.Box(Rx + Rw + 1.2 * U, Top + (H - B) * Slid / (Many - Fits), .35 * U, B, White.Faded(.6), .17 * U); }
	}
}
