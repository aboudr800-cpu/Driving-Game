#include "Cabin/Dash.h"
#include <algorithm>
#include <cmath>

namespace Ride
{
	static double Rnd(double V) { return std::floor(V + .5); }
	void Dash::Fit(const std::string& Id, bool bDriverRight) { Is = &ScreenOf(Id); bRight = !bDriverRight; Car.Miles = Car.Top = 0; Hover.clear(); Ring.clear(); Pressed.clear(); bGrip = bPull = false; Scroll = Goal = 0; bNew = true; } // the row of symbols stands on the side away from the driver
	void Dash::Lean(bool bNear) { if (bNear == bLean) return; bLean = bNear; Ring.clear(); Hover.clear(); Scroll = Goal = 0; TurnAt = At; TurnWay = 0; bNew = true; }
	void Dash::SetPage(const std::string& To) { if (To == Page_) return; const auto Nr = [](const std::string& P) { for (size_t I = 0; I < ScreenRail.size(); I++) if (P == ScreenRail[I]) return int(I); return -1; }; const int By = Nr(To) - Nr(Page_); TurnWay = By < 0 ? -1 : 1; TurnAt = At; Page_ = To; Scroll = Goal = 0; Ring.clear(); Picker.reset(); bListing = false; Touched = At; bNew = true; }
	const Track* Dash::Inside() const { return Music && Music->Tab == From::Tube && Music->Open >= 0 && size_t(Music->Open) < Music->Links.size() && !Music->Links[size_t(Music->Open)].List.empty() ? &Music->Links[size_t(Music->Open)] : nullptr; }
	std::vector<Track> Dash::Listing() const { std::vector<Track> L; if (!Music) return L; if (const Track* P = Inside()) for (size_t I = 0; I < P->Songs.size(); I++) L.push_back(Music->SongAt(*P, int(I))); else for (const Track& T : Music->Of(Music->Tab)) L.push_back(Music->Tab == From::Tube ? Music->Label(T) : T); return L; }
	bool Dash::TubeOn() const { return Music && Music->Source == From::Tube && Music->Started() && !Music->bBlocked; } bool Dash::IsOn(int I) const { return Music->Source == Music->Tab && (Inside() ? Music->Index == Music->Open && Music->Song == I : Music->Index == I); }

	const Tap* Dash::Under(const Spot2& P) const { const double X = P.X / Units(), Y = P.Y / Units(); for (size_t I = Laid.Taps.size(); I-- > 0;) { const Tap& T = Laid.Taps[I]; if (X >= T.X && X <= T.X + T.W && Y >= T.Y && Y <= T.Y + T.H) return &T; } const Tap* Best = nullptr; double Least = 4; for (const Tap& T : Laid.Taps) if (const double Off = std::hypot(std::max({T.X - X, 0., X - T.X - T.W}), std::max({T.Y - Y, 0., Y - T.Y - T.H})); !T.bRow && Off < Least) { Least = Off; Best = &T; } return Best; /* a finger just beside a button still means that button */ } const Tap* Dash::Named(const std::string& Key) const { if (!Key.empty()) for (const Tap& T : Laid.Taps) if (T.Key == Key) return &T; return nullptr; }
	bool Dash::Point(const Spot2* P)
	{
		if (P) { if (std::hypot(P->X - Mouse.X, P->Y - Mouse.Y) > 1) { Touched = At; if (!Ring.empty()) { Ring.clear(); bNew = true; } } Mouse = *P; } const double Most = Laid.List ? Laid.List->Max : 0; if (bGrip) { if (P) { SlideTo(Held, P->X / Units()); bNew = true; } return true; } if (bPull) { if (P) { const double By = PullY - P->Y / Units(); if (std::abs(By) > 10) bMoved = true; if (bMoved) { Goal = Scroll = Clamp(PullAt + By, 0, Most); bNew = true; } } return true; }
		const Tap* const T = P ? Under(*P) : nullptr; const std::string Key = T ? T->Key : ""; if (Key != Hover) { Hover = Key; bNew = true; } return T != nullptr;
	}
	void Dash::Press(const Spot2& P) { Touched = At; const Tap* const T = Under(P); if (!T) return; const Tap Copy = *T; Pressed = Copy.Key; PressedAt = At; bNew = true; if (Copy.bSlides) { bGrip = true; Held = Copy; SlideTo(Copy, P.X / Units()); } else if (Copy.bRow) { bPull = true; bMoved = false; Held = Copy; PullY = P.Y / Units(); PullAt = Scroll; } else Run(Copy.Does, Copy.Does.Value); } // a row of a list only counts when it is let go without having pulled the list along
	void Dash::Release() { const bool bRow = bPull && !bMoved; const Tap Copy = Held; bGrip = bPull = false; if (bRow) Run(Copy.Does, Copy.Does.Value); if (!Pressed.empty()) { Pressed.clear(); bNew = true; } }
	void Dash::SlideTo(const Tap& T, double X) { const Slide& S = T.S; const double V = Clamp(S.Min + (X - S.X) / S.W * (S.Max - S.Min), S.Min, S.Max); Run(T.Does, S.Step > 0 ? Clamp(Rnd(Rnd(V / S.Step) * S.Step * 1e4) / 1e4, S.Min, S.Max) : V); } void Dash::Nudge(const Tap& T, int By) { const Slide& S = T.S; Run(T.Does, Clamp(Rnd((S.V + By * (S.By > 0 ? S.By : S.Step)) * 1e4) / 1e4, S.Min, S.Max)); }
	void Dash::Wheel(int By) { Touched = At; if (const Tap* T = Named(Hover); T && T->bSlides) { const Tap Copy = *T; Nudge(Copy, -By); return; } Goal = Clamp(Goal + By * (Laid.List ? Laid.List->Row : 0) * 2, 0, Laid.List ? Laid.List->Max : 0); }
	void Dash::Move(int Dx, int Dy)
	{
		Touched = At; Hover.clear(); bNew = true; const Tap* const T = Named(Ring); if (T && T->bSlides && Dx) { const Tap Copy = *T; Nudge(Copy, Dx); return; }
		if (T && T->bRow && Dy && Laid.List) { const auto& L = *Laid.List; const int I = T->Key == "add" ? -1 : std::stoi(T->Key.substr(3)), To = I + Dy; const double Top = (To + L.Skip) * L.Row; if (To >= -L.Skip && To < L.Many) { Ring = To < 0 ? "add" : "row" + std::to_string(To); Goal = Clamp(Goal, Clamp(Top + L.Row - L.At.H, 0, L.Max), Clamp(Top, 0, L.Max)); return; } } if (const Tap* N = NextTap(Laid.Taps, T, Dx, Dy)) Ring = N->Key;
	}
	void Dash::Choose() { Touched = At; bNew = true; const Tap* const T = Named(Ring); if (!T) { const Tap* const N = NextTap(Laid.Taps, nullptr, 0, 0); Ring = N ? N->Key : ""; return; } const Tap Copy = *T; Pressed = Copy.Key; PressedAt = At; if (!Copy.bSlides) { const std::string Was = Page_; Run(Copy.Does, Copy.Does.Value); if (Was != Page_) Ring = "to-" + Page_; } }
	bool Dash::Back() { Touched = At; bNew = true; if (Picker) Picker.reset(); else if (Page_ == "music" && Music && Music->Open >= 0 && Music->Tab == From::Tube && (bListing || !TubeOn())) Run({"close"}); else if (Page_ != "home") { SetPage("home"); Ring = "to-home"; } else return false; return true; }

	static From FromOf(const std::string& N) { return N == "mine" ? From::Mine : N == "youtube" ? From::Tube : From::Radio; }
	void Dash::Run(const Deed& A, double V)
	{
		bNew = true; const std::string& W = A.What; if (W == "page") { if (A.On == "music" && Page_ != "music" && Music) Music->Tab = Music->Source; SetPage(A.On); } else if (W == "wake") SetPage("home"); else if (W == "half") HalfNow = int(V); else if (W == "do") { if (Do) Do(A.On); } else if (W == "add") { if (Add) Add(A.On); }
		else if (W == "window") { if (Window) Window->Set(Window->At > .02 ? 0 : 1); } else if (W == "windowTo") { if (Window) Window->Set(V); }
		else if (W == "light" || W == "set" || W == "picker" || W == "hue" || W == "sat")
		{
			if (!Lights) return; Lit K = Lit::Many; for (int I = 0; I < int(Lit::Many); I++) if (A.On == LitName(Lit(I))) K = Lit(I); if (W == "light") Lights->Next(K); else if (W == "set") Lights->Set(K, V); else if (W == "picker") { if (Picker) Picker.reset(); else Picker = FromRgb(Lights->Get(Lit::Color) > 0 ? uint32_t(Lights->Get(Lit::Color)) : 0xff0000); } else if (Picker) { if (W == "hue") { Picker->Hue = std::fmod(V, 1); if (Picker->Sat <= 0) Picker->Sat = 1; } else Picker->Sat = V; Lights->Set(Lit::Color, ToRgb(*Picker)); }
		}
		else if (W == "knob" || W == "preset") { if (!Tone) return; if (W == "knob") Tone->Of(A.On) = V; else for (size_t J = 0; J < 4; J++) Tone->Of(ToneNames[J]) = TonePresets[size_t(V)].Of[J]; if (Kept) Kept(); }
		else if (Music)
		{
			Jukebox& M = *Music; const double Loud = Rnd(M.Volume / Loudest * 100); if (W == "view") { M.Tab = From::Tube; bListing = A.On == "list"; Goal = Scroll = 0; } else if (W == "tab") { M.Tab = FromOf(A.On); Scroll = Goal = 0; bListing = true; M.Touch(); } else if (W == "toggle") M.Toggle(); else if (W == "go") M.Go(int(V)); else if (W == "shuffle") M.SetShuffle(!M.bShuffle); else if (W == "seek") M.Seek(V); else if (W == "volume") M.SetVolume(Clamp(Loud + V, 0, 100) / 100 * Loudest); else if (W == "volumeTo") M.SetVolume(V / 100 * Loudest); else if (W == "row") RowPressed(int(V)); else if (W == "close") { Goal = Scroll = 0; M.Open = -1; M.Touch(); } else if (W == "reload") M.Refresh(M.Open);
		}
	}
	void Dash::RowPressed(int I)
	{
		Jukebox& M = *Music; const auto L = Listing(); if (I < 0 || size_t(I) >= L.size()) return; const Track* const Box = Inside(); if (!Box && !L[size_t(I)].List.empty()) { M.Open = I; M.Touch(); bListing = true; Scroll = Goal = 0; bFollow = M.Playlist() == &M.Links[size_t(I)]; if (!M.Links[size_t(I)].bListed) M.Play(From::Tube, I); return; } // opens a playlist; one whose songs are not known yet starts playing, which is how YouTube tells them
		if (IsOn(I) && M.Started()) { if (TubeOn()) bListing = false; else M.Toggle(); return; } if (Box) M.Play(From::Tube, M.Open, I); else M.Play(M.Tab, I); if (M.Tab == From::Tube) bListing = false;
	}

	ScreenNow Dash::Now_() const
	{
		ScreenNow E; const double K = Units(); E.W = (Is->Wide - 2 * Is->PadX) / K; E.H = (Is->High - 2 * Is->PadY) / K; E.bLean = bLean; E.bRight = bRight; E.Page = Page_; E.Hover = Hover; E.Clock = Clock_; E.Half = Half_; E.Says = Says; E.Scroll = Scroll; E.Lights = Lights; E.Picker = Picker; E.HalfNow = HalfNow; E.Car = Car; E.Window = Window ? Window->At : 0; E.bFixed = std::string(Is->Car) == "nascar"; E.bListing = bListing; E.bIdle = At - Touched > 4 && Ring.empty(); // the race car has a net in place of a window
		if (Music)
		{
			const Jukebox& M = *Music; const Track T = M.Now(); auto& O = E.M; if (!T.Title.empty()) { O.Title = T.Title; O.Artist = T.Artist; } O.bPlays = M.bPlays; O.bShuffle = M.bShuffle; O.Time = std::floor(M.Time * (bLean ? 4 : 1)) / (bLean ? 4 : 1); O.Length = M.Length; O.Volume = int(Rnd(M.Volume / Loudest * 100)); O.Source = FromNames[size_t(M.Source)]; O.Tab = FromNames[size_t(M.Tab)]; O.bTube = TubeOn(); O.bLive = bLive; E.bVideo = O.bTube && M.Tab == From::Tube; const Track* const Box = Inside(); if (Box) { const Track L = M.Label(*Box); O.Inside = ScreenSong{L.Title, L.Artist}; }
			if (Page_ == "music") { const auto L = Listing(); for (size_t I = 0; I < L.size(); I++) { ScreenSong S; S.Title = L[I].Title; S.bBad = M.Bad(M.Tab == From::Tube ? L[I].Id : L[I].File); S.Artist = S.bBad && M.Tab == From::Tube ? "Cannot play outside YouTube" : !L[I].Artist.empty() ? L[I].Artist : M.Tab == From::Mine ? "Unknown artist" : ""; S.bOn = IsOn(int(I)); S.bGroup = !Box && !L[I].List.empty(); O.List.push_back(S); } O.Note = !M.Note.empty() ? M.Note : Box && L.empty() && !M.bBlocked ? "Getting the songs from YouTube…" : M.Tab == From::Tube && M.bBlocked ? "YouTube cannot be reached from this PC." : L.empty() && !Box ? M.Tab == From::Mine ? "Your own songs: put MP3s into Documents, For a Ride, Music." : M.Tab == From::Tube ? "Copy a video or playlist link, then press Add." : "The radio's songs are missing." : ""; }
			E.Knobs["volume"] = {double(O.Volume), 0, 100, 1, 40};
		}
		if (Tone) { static const SoundSet Plain; SoundSet Now = *Tone, Base = Plain; for (const char* const Id : ToneNames) E.Knobs[Id] = {Now.Of(Id), -10, 10, 1, 0}; E.Knobs["balance"] = {Now.Balance, -1, 1, .1, 0}; E.Knobs["speakers"] = {Now.Speakers, 0, 1, .05, Base.Speakers}; E.Knobs["speedLoud"] = {Now.SpeedLoud, 0, 1, .1, Base.SpeedLoud}; } return E;
	}
	bool Dash::Step(double Now, const std::string& C, const std::string& H, bool bNight)
	{
		const double Dt = Clamp(Now - At, 0, .05); At = Now; if (!Says.empty() && Now - SaidAt > 2.6) { Says.clear(); bNew = true; } if (!Pressed.empty() && Now - PressedAt > .09 && !bGrip && !bPull) { Pressed.clear(); bNew = true; } if (C != Clock_ || H != Half_ || bNight != bNight_) { Clock_ = C; Half_ = H; bNight_ = bNight; bNew = true; }
		if (Page_ == "music" && Music && Music->Version != Known && Laid.List && Inside() && (bFollow || Followed != Music->Song) && Music->Source == From::Tube && Music->Index == Music->Open) { bFollow = false; Followed = Music->Song; Goal = Clamp((Music->Song - 1) * Laid.List->Row, 0, std::max(0., Laid.List->Many * Laid.List->Row - Laid.List->At.H)); } if (Music) Known = Music->Version;
		if (!bPull) { Goal = Clamp(Goal, 0, Laid.List ? Laid.List->Max : 0); if (const double Was = Scroll; Was != Goal) { Scroll += (Goal - Scroll) * (1 - std::exp(-14 * Dt)); if (std::abs(Goal - Scroll) < .3) Scroll = Goal; } } if (Lights) SeenLights = Lights->Version;
		const bool bTurns = At - TurnAt < .22; Laid = LayOut(Now_()); // laying a page out costs next to nothing: whatever has changed shows in it
		bool bDance = false; for (const Piece_& P : Laid.Items) bDance |= P.T == Piece_::Beat && P.bOn; if (bDance && bLean) bNew |= int(Now * 12) != int((Now - Dt) * 12); const std::string As = Pressed + "|" + Ring + "|" + std::to_string(Cover) + (bNight_ ? "n" : "d"); if (!bNew && !bTurns && As == PaintedAs && Laid.Items == Painted) return false; Painted = Laid.Items; PaintedAs = As; bNew = false; return true;
	}
	void Dash::Paint(Sheet& S, double Scale)
	{
		ScreenArt A; A.Inks = InksFor(DashHot, DashBright, DashOn, bNight_); A.Pressed = Pressed; A.Ring = Ring; A.Cover = Cover; A.Beat = At; A.Hue = Picker ? Picker->Hue : 0; if (Music) A.Title = Music->Now().Title; if (A.Title.empty()) A.Title = "Nothing playing"; const double E = Clamp((At - TurnAt) / .19, 0, 1), Gone = std::pow(1 - E, 3), Z = Units() * Scale, L = Is->PadX * Scale, T = Is->PadY * Scale; S.Clear(Is->Wide * Scale, Is->High * Scale, 1); S.Shade(0, 0, S.Wide, S.High, A.Inks.Top, A.Inks.Top, A.Inks.Low, A.Inks.Low);
		if (Gone > .001) { ScreenSheet Moved = Laid; for (size_t I = 0; I < Moved.Items.size(); I++) if (Laid.Rail && TurnWay != 0 && Moved.Items[I].X >= Laid.Rail->X - 1 && Moved.Items[I].Y >= Laid.Rail->Y - 1 && Moved.Items[I].X <= Laid.Rail->X + Laid.Rail->W) Moved.Items[I].X += TurnWay * 16 * Gone; PaintScreen(S, Moved, A, L, T, Z); const Area R = Laid.Rail && TurnWay != 0 ? *Laid.Rail : Area{0, 0, (Is->Wide - 2 * Is->PadX) / Units(), (Is->High - 2 * Is->PadY) / Units()}; Ink D = A.Inks.Low; D.A = Gone; S.Box(L + R.X * Z, T + R.Y * Z, R.W * Z, R.H * Z, D); } else PaintScreen(S, Laid, A, L, T, Z); S.Finish();
	}
}
