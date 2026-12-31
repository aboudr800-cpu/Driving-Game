#include "Cabin/ScreenPages.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace Ride
{
	static const ScreenShape Shapes[] = {{"m4", 1280, 489, 0, 0, 3.3}, {"svj", 1280, 725, 65, 48, 4.1}, {"trackhawk", 1280, 965, 0, 0, 4.85}, {"mclaren", 800, 1221, 20, 12, 4.3}, {"gt2rs", 1280, 817, 0, 0, 5.2}, {"nismo", 1280, 750, 0, 0, 4.6}, {"rx7", 1280, 886, 0, 0, 4.7}, {"nascar", 1280, 806, 0, 0, 5.6}, {"gtd", 1280, 633, 0, 0, 3.1}, {"huracan", 800, 1182, 0, 0, 4.3}};
	const ScreenShape& ScreenOf(const std::string& Car) { for (const ScreenShape& S : Shapes) if (Car == S.Car) return S; return Shapes[0]; }
	const std::array<const char*, 5> ScreenRail = {"home", "music", "lights", "sound", "car"}; const std::array<const char*, 4> ToneNames = {"bass", "mids", "treble", "sub"}; const std::array<TonePreset, 6> TonePresets = {{{"Flat", {0, 0, 0, 0}}, {"Boost", {5, 0, 0, 6}}, {"Rock", {4, -2, 4, 2}}, {"Vocal", {-3, 4, 2, -3}}, {"Bright", {0, 0, 6, 0}}, {"Soft", {2, 0, -5, 0}}}};
	static double Rnd(double V) { return std::floor(V + .5); } static std::string Percent(double V) { return std::to_string(int(Rnd(V * 100))) + "%"; }
	static std::string Num(double V) { char B[32]; std::snprintf(B, sizeof B, "%.10g", V); return B; } static std::string Signed(double V) { return (V > 0 ? "+" : "") + Num(V); }
	static std::string TimeOf(double S) { char B[32]; std::snprintf(B, sizeof B, "%d:%02d", int(S / 60), int(std::fmod(S, 60))); return B; }
	static std::string KnobName(const std::string& Id) { static const std::map<std::string, const char*> N = {{"volume", "Volume"}, {"balance", "Balance"}, {"speakers", "Speaker sound"}, {"speedLoud", "Louder with speed"}, {"bass", "Bass"}, {"mids", "Middle"}, {"treble", "Treble"}, {"sub", "Subwoofer"}}; return N.at(Id); }
	static std::string KnobSays(const std::string& Id, double V) { if (Id == "volume") return Num(V); if (Id == "balance") return V != 0 ? (V < 0 ? "Left " : "Right ") + std::to_string(int(Rnd(std::abs(V) * 100))) : "Center"; if (Id == "speakers") return Percent(V); if (Id == "speedLoud") return V != 0 ? Percent(V) : "Off"; return Signed(V); }

	namespace
	{
		constexpr int Mid = 1, End_ = 2;
		struct TileOf { std::string Key, Icon, Name; bool bOn; Deed Does; std::string Sub; };
		struct Maker
		{
			const ScreenNow& E; ScreenSheet Out; bool bLean; double Big, Title, Body, Small, Gap; explicit Maker(const ScreenNow& N) : E(N), bLean(N.bLean), Big(bLean ? 20 : 18), Title(bLean ? 17 : 16), Body(bLean ? 14 : 13), Small(bLean ? 12.5 : 11), Gap(bLean ? 9 : 6) { Out.Body = Body; }
			Piece_& Add(Piece_::Kind T, double X, double Y, double W = 0, double H = 0) { Piece_ P; P.T = T; P.X = X; P.Y = Y; P.W = W; P.H = H; Out.Items.push_back(P); return Out.Items.back(); }
			void Box(double X, double Y, double W, double H, const char* Col = "card", double R = 9, const char* Line = nullptr) { Piece_& P = Add(Piece_::Box, X, Y, W, H); P.Col = Col; P.R = R; P.Line = Line ? Line : P.Col == "card" ? "line" : ""; }
			void Text(const std::string& S, double X, double Y, double Px, const char* Col = "ink", int Heavy = 500, int Align = 0, double Max = 0, bool bEven = false) { Piece_& P = Add(Piece_::Text, X, Y); P.S = S; P.Px = Px; P.Col = Col; P.Heavy = Heavy; P.Align = Align; P.Max = Max; P.bEven = bEven; }
			void Icon(const std::string& Kind, double X, double Y, double R, const char* Col = "ink") { Piece_& P = Add(Piece_::Icon, X, Y); P.S = Kind; P.R = R; P.Col = Col; }
			bool Press(const std::string& Key, double X, double Y, double W, double H, const Deed& Does, const Slide* S = nullptr, bool bRow = false) { Tap T{Key, X, Y, W, H, Does, S != nullptr, bRow, S ? *S : Slide{}}; Out.Taps.push_back(T); return E.Hover == Key; }
			template <class F> void Button(const std::string& Key, double X, double Y, double W, double H, const Deed& Does, F&& Draw, bool bRow = false) { const bool bHot = Press(Key, X, Y, W, H, Does, nullptr, bRow); Add(Piece_::In, X, Y, W, H).Key = Key; Draw(bHot); Add(Piece_::Out, 0, 0); } // it gives a little while it is pressed: what is drawn inside belongs together
			void Round(const std::string& Key, const std::string& Kind, double X, double Y, double R, const Deed& Does, const char* Col = "ink", const char* Back = nullptr) { Button(Key, X - R, Y - R, R * 2, R * 2, Does, [&](bool bHot) { if (Back || bHot) Box(X - R, Y - R, R * 2, R * 2, Back ? bHot ? "goBright" : Back : "field", R); Icon(Kind, X, Y, R * .5, Col); }); }
			void Pill(const std::string& Key, double X, double Y, double W, double H, const std::string& Name, bool bOn, const Deed& Does, double Px) { Button(Key, X, Y, W, H, Does, [&](bool bHot) { Box(X, Y, W, H, bOn ? "go" : bHot ? "over" : "field", H / 2); Text(Name, X + W / 2, Y + H / 2, Px, bOn ? "onGo" : "ink", 600, Mid, W - 6); }); }
			void Tile(const std::string& Key, double X, double Y, double W, double H, const TileOf& T, bool bSub)
			{
				Button(Key, X, Y, W, H, T.Does, [&](bool bHot) { Piece_& P = Add(Piece_::Tile, X, Y, W, H); P.bOn = T.bOn; P.bHot = bHot; const double Px = std::min(Body, std::max(11.2, H * .28 + 1)), R = std::min(W, H) * (bSub ? .17 : .2); const char* const Col = T.bOn ? "ink" : "dim";
					if (H < 40) { Icon(T.Icon, X + H * .5, Y + H / 2, H * .24, Col); Text(T.Name, X + H * .92, Y + H / 2, Px, Col, 600, 0, W - H - 4); return; }
					Icon(T.Icon, X + W / 2, Y + H * (bSub ? .27 : .37), R, Col); Text(T.Name, X + W / 2, Y + H * (bSub ? .6 : .77), Px, T.bOn || bSub ? "ink" : "dim", 600, Mid, W - 6); if (bSub) Text(T.Sub, X + W / 2, Y + H * .82, std::min(Small, Px), T.bOn ? "goBright" : "dim", 500, Mid, W - 6); });
			}
			// Tiles in rows and columns. Where the last row is not full its tiles are wider, so that no hole is left.
			template <class F> void Grid(const std::vector<TileOf>& L, double X, double Y, double W, double H, int Cols, F&& Put, double Most = 1e9) { if (L.empty()) return; const int Many = int(L.size()), Rows = (Many + Cols - 1) / Cols; const double Ch = std::min(Most, (H - (Rows - 1) * Gap) / Rows); for (int Q = 0; Q < Many; Q++) { const int Row = Q / Cols, N = std::min(Cols, Many - Row * Cols); const double Cw = (W - (N - 1) * Gap) / N; Put(L[size_t(Q)], X + (Q - Row * Cols) * (Cw + Gap), Y + Row * (Ch + Gap), Cw, Ch); } }
			void Slider(const std::string& Key, double X, double Y, double W, double H, const std::string& Name, const std::string& Says, double V, double Min, double Max, double Step, const Deed& To, const char* Hues = "", bool bPlain = true)
			{
				const double K = Clamp((V - Min) / (Max - Min), 0, 1), By = !Name.empty() ? Y + H * .74 : Y + H / 2, Ty = Y + H * .3; const Slide S{X, W, Min, Max, Step, V, 0}; const bool bHot = Press(Key, X - 6, Y, W + 12, H, To, &S);
				if (!Name.empty()) { Text(Name, X, Ty, Body, "ink", 600, 0, W * .68); Text(Says, X + W, Ty, Body, bPlain ? "dim" : "go", 600, End_); }
				Piece_& P = Add(Piece_::Slider, X, By, W); P.K = K; P.From = Min < 0 && !*Hues ? -Min / (Max - Min) : 0; P.bHot = bHot; P.S = Hues; P.bThin = H < 34;
			}
			void Toggle(const std::string& Key, double X, double Y, bool bOn, const Deed& Does) { Button(Key, X, Y, 38, 21, Does, [&](bool) { Add(Piece_::Switch, X, Y).bOn = bOn; }); }
			void ClockAt(double X, double Y, double Px, int Align = 0) { Piece_& P = Add(Piece_::Clock, X, Y); P.Px = Px; P.S = E.Clock; P.Sub = E.Half; P.Align = Align; }
			void Cover(double X, double Y, double W, double H, double R = 7, bool bDim = false, const std::string& Seed = "") { Piece_& P = Add(Piece_::Cover, X, Y, W, H); P.R = R; P.bDim = bDim; P.S = Seed; }
			void Name(const std::string& T, const std::string& Sub, double X, double Y, double W, double H, double Px, double Sm, int Align = 0, int Lines = 0, const char* Col = "ink") { Piece_& P = Add(Piece_::Name, X, Y, W, H); P.S = T; P.Sub = Sub; P.Px = Px; P.Small = Sm; P.Align = Align; P.Lines = Lines; P.Col = Col; }
			double Head(const char* Title_, double X, double Y, double W, double H) { if (H < (bLean ? 300 : 200)) return 0; const double Q = bLean ? 32 : 24; if (*Title_) { Text(Title_, X + 8, Y + Q / 2 - 2, Big, "ink", 600); ClockAt(X + W - 8, Y + Q / 2 - 2, Body, End_); } else ClockAt(X + 8, Y + Q / 2 - 2, Big + 2); return Q; }

			// What is playing: cover, title, how far along, and the buttons. Low ones keep only the title and the way to stop it.
			void Playing(double X, double Y, double W, double H, bool bFull = false)
			{
				const auto& M = E.M; const double P = bLean ? 11 : 7, Btn = bLean ? 23 : 20, Room = !bLean && W < 150 ? 17 : Btn; const Deed Open = bFull ? Deed{"view", "video"} : Deed{"page", "music"}; const char* const Now = M.bPlays ? "pause" : "play"; Box(X, Y, W, H);
				if (H < 92)
				{
					const double C = H - 2 * P, R = std::min(Btn, H / 2 - 3), Right = X + W - P - R; const bool bTwo = W > 230; if (!bFull || M.bTube) Press("now", X, Y, W, H, Open); Cover(X + P, Y + P, C, C); Name(M.Title, M.Artist, X + P * 2 + C, Y + 2, Right - (bTwo ? R * 2 + 6 : 0) - R - (X + P * 2 + C) - 5, H - 4, Title, Small);
					if (bTwo) { Round("play", Now, Right - R * 2 - 6, Y + H / 2, R, {"toggle"}, "onGo", "go"); Round("next", "next", Right, Y + H / 2, R, {"go", "", 1}); } else Round("play", Now, Right, Y + H / 2, R, {"toggle"}, "onGo", "go"); return;
				}
				const bool bLine = H >= (bLean ? 180 : 128); const double Foot = Room * 2 + (bLine ? bLean ? 34 : 24 : 4), Tallest = H - 2 * P - Foot, C = std::min(Tallest, (W - 2 * P) * (W < 150 ? .4 : .46)); const bool bBig = Tallest > C + 56; const double Cb = bBig ? std::min(Tallest - 52, W - 2 * P) : C, Sink = bBig ? (Tallest - Cb - 52) / 2 : 0; if (!bFull || M.bTube) Press("now", X, Y, W, H - Foot, Open);
				if (bBig) { Cover(X + (W - Cb) / 2, Y + P + Sink, Cb, Cb); Name(M.Title, M.Artist, X + P, Y + P + Sink + Cb + 4, W - 2 * P, 46, Title, Small, Mid, 1); } else { Cover(X + P, Y + P + (Tallest - C) / 2, C, C); Name(M.Title, M.Artist, X + P * 2 + C, Y + P, W - 3 * P - C, Tallest, Title, Small); }
				const double Cy = Y + H - P - Room; if (bLine) { const double By = Y + H - P - Room * 2 - (bLean ? 22 : 13), Q = bLean ? 34 : 28; Text(TimeOf(M.Time), X + P, By, Small, "dim", 500, 0, 0, true); Text(M.Length > 0 ? TimeOf(M.Length) : "", X + W - P, By, Small, "dim", 500, End_, 0, true); Progress(X + P + Q, By, W - 2 * P - 2 * Q); }
				const bool bMix = bLean && W > 6.8 * Room + 2 * P; const double Wide = W - 2 * P - (bMix ? Room * 1.7 + 6 : 0), Step = std::min((Wide - Room * 2) / 2, bLean ? 64. : 54.), Mx = X + P + Wide / 2; Round("prev", "prev", Mx - Step, Cy, Room, {"go", "", -1}); Round("play", Now, Mx, Cy, Room, {"toggle"}, "onGo", "go"); Round("next", "next", Mx + Step, Cy, Room, {"go", "", 1}); if (bMix) Round("mix", "shuffle", X + W - P - Room * .85, Cy, Room * .85, {"shuffle"}, M.bShuffle ? "go" : "dim");
			}
			void Progress(double X, double Y, double W) { const auto& M = E.M; const double K = M.Length > 0 ? Clamp(M.Time / M.Length, 0, 1) : 0; const Slide S{X, W, 0, 1, 0, K, .03}; Press("seek", X - 4, Y - 9, W + 8, 18, {"seek"}, &S); Piece_& P = Add(Piece_::Slider, X, Y, W); P.K = K; P.bThin = true; P.bHot = E.Hover == "seek"; }

			static Deed LightAct(Lit K) { return {"light", LitName(K), double(int(K))}; } static Deed SetAct(Lit K, double V = 0) { return {"set", LitName(K), V}; }
			void Home(double X, double Y, double W, double H, bool bTall)
			{
				const CabinState& L = *E.Lights; std::vector<TileOf> All; const auto Lamp = [&](Lit K, const char* Key, const char* Icon_, const char* N) { if (L.Has(K)) All.push_back({Key, Icon_, N, L.On(K), LightAct(K), ""}); }; Lamp(Lit::Ambient, "ambient", "bulb", "Ambient"); Lamp(Lit::Stars, "stars", "star", "Stars"); Lamp(Lit::Dome, "dome", "dome", "Dome"); if (!L.Has(Lit::Dome)) Lamp(Lit::MapL, "mapL", "mapL", "Lamp");
				if (!E.bFixed) All.push_back({"window", "window", "Window", E.Window > .02, {"window"}, ""}); Lamp(Lit::Hazard, "hazard", "hazard", "Hazard"); All.push_back({"wipers", "wiper", "Wipers", E.Car.Wipers != "Off" && E.Car.Wipers != "Auto", {"do", "wipers"}, ""}); const auto Put = [&](size_t Many, double Tx, double Ty, double Tw, double Th, int Cols) { const std::vector<TileOf> List(All.begin(), All.begin() + ptrdiff_t(std::min(Many, All.size()))); Grid(List, Tx, Ty, Tw, Th, Cols, [&](const TileOf& T, double Ax, double Ay, double Aw, double Ah) { Tile("t-" + T.Key, Ax, Ay, Aw, Ah, T, false); }); };
				if (!bTall && W / H > 1.85) { const double Cw = Rnd(W * (W / H > 2.3 ? .58 : .56)), Rx = X + Cw + Gap, Rw = W - Cw - Gap, T = std::min(bLean ? 56. : 38., H * .27); Playing(X, Y, Cw, H); ClockAt(Rx + 2, Y + T / 2 - 2, T * .74); Put(4, Rx, Y + T, Rw, H - T, 2); return; }
				const double Q = Head("", X, Y, W, H); Y += Q; H -= Q; const int Many = int(All.size()), Cols = bTall ? 2 : W > 225 && Many > 3 ? 4 : 3, Rows = bTall ? 2 : H > 330 && Many > Cols ? 2 : 1; const double Th = bTall ? H * .44 : Rows == 2 ? H * .46 : Clamp(H * .46, 58, 110); Playing(X, Y, W, H - Th - Gap); Put(size_t(std::min(Cols * Rows, bTall ? 4 : 8)), X, Y + H - Th, W, Th, std::min(Cols, Many));
			}

			// Radio, own songs and YouTube. The list scrolls; what is playing stands beside it, over it or under it.
			void Music(double X, double Y, double W, double H, bool bTall)
			{
				const auto& M = E.M; const bool bSide = !bTall && W > 330, bMini = !bTall && !bSide && H > 175; double Lx = X, Lw = W, Ly = Y, Lh = H;
				if (bSide) { const double Cw = Rnd(Clamp(W * .4, 140, 300)); Playing(X, Y, Cw, H, true); Lx = X + Cw + Gap; Lw = W - Cw - Gap; } else if (bTall) { const double Ch = Rnd(H * (bLean ? .42 : .45)); Playing(X, Y, W, Ch, true); Ly += Ch + Gap; Lh -= Ch + Gap; } else if (bMini) { const double Ch = std::min(46., H * .3); Playing(X, Y + H - Ch, W, Ch, true); Lh -= Ch + Gap; }
				const double Th = bLean ? 32 : 27; double Tw = Lw; if (bLean && Lw > 340) { Tw = Lw - 118; const double Cy = Ly + Th / 2, Rx = Lx + Lw; Round("vol-", "minus", Rx - 96, Cy, 16, {"volume", "", -5}); Text(std::to_string(M.Volume), Rx - 55, Cy, Body, "ink", 600, Mid); Round("vol+", "plus", Rx - 16, Cy, 16, {"volume", "", 5}); }
				const double Pw = (Tw - 2 * 5) / 3; static constexpr const char* Tabs[3][2] = {{"radio", "Radio"}, {"mine", "My music"}, {"youtube", "YouTube"}}; for (int I = 0; I < 3; I++) { const bool bOn = M.Tab == Tabs[I][0]; const double Px = Lx + I * (Pw + 5); Button(std::string("tab-") + Tabs[I][0], Px, Ly, Pw, Th, {"tab", Tabs[I][0]}, [&](bool bHot) { Box(Px, Ly, Pw, Th, bOn ? "ink" : bHot ? "over" : "field", Th / 2); Text(Tabs[I][1], Px + Pw / 2, Ly + Th / 2, Body, bOn ? "dark" : "ink", 600, Mid, Pw - 8); }); } Ly += Th + Gap * .8; Lh -= Th + Gap * .8;
				if (M.Inside) { const double Q = bLean ? 38 : 26; Round("close", "back", Lx + Q / 2, Ly + Q / 2, Q / 2, {"close"}); Name(M.Inside->Title, bLean ? M.Inside->Artist : "", Lx + Q + 5, Ly, Lw - 2 * Q - 12, Q, Body, Small, 0, 1); Round("reload", "reload", Lx + Lw - Q / 2, Ly + Q / 2, Q / 2, {"reload"}, "dim"); Ly += Q + 4; Lh -= Q + 4; }
				if (!M.Note.empty()) { const double Q = bLean ? 38 : 30; Piece_& P = Add(Piece_::Words, Lx + 4, Ly, Lw - 8, Q); P.S = M.Note; P.Px = Small; Ly += Q + 4; Lh -= Q + 4; }
				const double Rh = bLean ? 47 : 34; const bool bAdd = M.Tab != "radio" && !M.Inside; const int Extra = bAdd ? 1 : 0, Many = int(M.List.size()) + Extra; const double Full = Many * Rh - 4, Max = std::max(0., Full - Lh), At = Clamp(E.Scroll, 0, Max); Out.List = ScreenSheet::List_{{Lx, Ly, Lw, Lh}, Max, Rh, Extra, int(M.List.size())}; Add(Piece_::Clip, Lx - 1, Ly, Lw + 2, Lh);
				for (int I = int(std::floor(At / Rh)); I < Many && I * Rh - At < Lh; I++)
				{
					const ScreenSong* const L = I < Extra ? nullptr : &M.List[size_t(I - Extra)]; const double Ry = Ly + I * Rh - At, A = std::max(Ry, Ly), B = std::min(Ry + Rh - 4, Ly + Lh); if (B - A < 4) continue;
					Button(L ? "row" + std::to_string(I - Extra) : "add", Lx, A, Lw, B - A, L ? Deed{"row", "", double(I - Extra)} : Deed{"add", M.Tab}, [&](bool bHot)
					{
						if (!L) { Box(Lx, Ry, Lw, Rh - 4, bHot ? "over" : "field", 8); Icon("plus", Lx + Rh * .42, Ry + Rh / 2 - 2, 6, "go"); Text(M.Tab == "mine" ? "Add your own songs" : "Add a YouTube link", Lx + Rh * .8, Ry + Rh / 2 - 2, Body, "ink", 600, 0, Lw - Rh - 6); return; }
						{ Piece_& P = Add(Piece_::Row, Lx, Ry, Lw, Rh - 4); P.bOn = L->bOn; P.bHot = bHot; } const bool bPic = M.Tab == "youtube" && (bLean || Lw > 190); const double Wp = bPic ? (Rh - 12) * 16 / 9 : 0, Tx = Lx + (bPic ? Wp + 13 : 10), Tail = L->bOn || L->bGroup ? 26 : 8; if (bPic) Cover(Lx + 5, Ry + 4, Wp, Rh - 12, 4, false, L->Title);
						Name(L->Title, bLean ? L->Artist : "", Tx, Ry, Lx + Lw - Tail - Tx, Rh - 4, bLean ? 15 : 14, Small, 0, 1, L->bBad ? "dim" : "ink"); if (L->bOn) Add(Piece_::Beat, Lx + Lw - 20, Ry + Rh / 2 - 2).bOn = M.bPlays; else if (L->bGroup) Icon("into", Lx + Lw - 15, Ry + Rh / 2 - 2, 7, "dim");
					}, true);
				}
				{ Piece_& P = Add(Piece_::End, Lx - 1, Ly, Lw + 2, Lh); P.bUp = At > 1; P.bDown = At < Max - 1; } if (Max > 0) { Piece_& P = Add(Piece_::Bar, Lx + Lw - 2, Ly, 0, Lh); P.K = Lh / Full; P.At = At / Max; }
			}

			// The video as large as the screen allows, never cropped and never covered. The buttons stand beside it where the shape leaves room, else under it; where there is none they go away while nobody points at the screen.
			void Video(double W, double H, bool bTall)
			{
				const auto& M = E.M; const double Q = bLean ? 46 : 40, Bare = W - H * 16 / 9; Box(0, 0, W, H, "black", 0); const auto At = [&](double X, double Y, double Vw, double Vh) { Out.Video = Area{X, Y, Vw, Vh}; if (!M.bLive) { Cover(X, Y, Vw, Vh, 0, true); Name(M.Title, "Starting the video", X + 12, Y, Vw - 24, Vh, Title, Small, Mid); } };
				const auto List = [&](double X, double Y, double R) { Round("list", "list", X, Y, R, {"view", "list"}, "dim"); }; const auto Play = [&](double X, double Y, double R) { Round("play", M.bPlays ? "pause" : "play", X, Y, R, {"toggle"}, "onGo", "go"); }; const auto Prev = [&](double X, double Y, double R) { Round("prev", "prev", X, Y, R, {"go", "", -1}); }; const auto Next = [&](double X, double Y, double R) { Round("next", "next", X, Y, R, {"go", "", 1}); }; const auto Leave = [&](double X, double Y, double R) { Round("to-home", "home", X, Y, R, {"page", "home"}, "dim"); };
				if (!bTall && Bare >= Q * 2.4) { const double C = Bare / 2, R = std::min({Q / 2 + 2, H / 7, C * .36}); At(C, 0, W - 2 * C, H); Leave(C / 2, H * .22, R); List(C / 2, H * .5, R); Round("to-lights", "bulb", C / 2, H * .78, R, {"page", "lights"}, "dim"); Prev(W - C / 2, H * .22, R); Play(W - C / 2, H * .5, R); Next(W - C / 2, H * .78, R); return; }
				if (!bTall && Bare >= Q) { const double R = std::min({H / 10 - 1, Bare / 2 - 3, 28.}), C = W - Bare / 2; At(0, 0, W - Bare, H); Leave(C, H * .1, R); List(C, H * .3, R); Prev(C, H * .5, R); Play(C, H * .7, R); Next(C, H * .9, R); return; }
				const double Vh = W * 9 / 16; if (bTall) { At(0, 0, W, Vh); const double R = std::min(Q / 2, W / 10.6), Y = Vh + 8, Lh = bLean ? 62 : 50; Name(M.Title, M.Artist, 12, Y, W - 24, Lh, Title, Small, Mid); Progress(12, Y + Lh + 12, W - 24); const double Cy = Y + Lh + 24 + R + 6, D = std::min(64., (W - 2 * R - 4) / 4); Leave(W / 2 - 2 * D, Cy, R * .9); Prev(W / 2 - D, Cy, R); Play(W / 2, Cy, R); Next(W / 2 + D, Cy, R); List(W / 2 + 2 * D, Cy, R * .9); return; }
				const double Rest = H - Vh; const bool bFits = Rest >= 34; const double Foot = bFits ? Rest : E.bIdle ? 0 : 36, Hh = std::min(Vh, H - Foot), Ww = Hh * 16 / 9, Yy = E.bIdle && !bFits ? (H - Hh) / 2 : 0; At((W - Ww) / 2, Yy, Ww, Hh); if (Foot <= 0) return;
				const double Cy = H - Foot / 2, R = std::min(Foot / 2 - 2, bLean ? 24. : 18.), D = R * 2 + (bLean ? 14 : 5), Right = W - R - 6; Leave(R + 6, Cy, R); List(R + 6 + D, Cy, R); Next(Right, Cy, R); Play(Right - D, Cy, R); Prev(Right - 2 * D, Cy, R); const double Tx = R * 2 + D + 12, Tw = Right - 2 * D - R - 8 - Tx; if (Tw > 70) Name(M.Title, Foot > 50 ? M.Artist : "", Tx, H - Foot + 2, Tw, Foot - 4, Title, Small, 0, 1);
			}

			// Dome and map lights, stars, the strips with their colour, and how they move.
			void Lights(double X, double Y, double W, double H, bool bTall)
			{
				const CabinState& L = *E.Lights; std::vector<TileOf> Lamps; const auto Lamp = [&](Lit K, const char* Key, const char* Icon_, const char* N) { if (L.Has(K)) Lamps.push_back({Key, Icon_, N, L.On(K), LightAct(K), ""}); }; Lamp(Lit::Dome, "dome", "dome", "Dome"); Lamp(Lit::MapL, "mapL", "mapL", L.Has(Lit::MapR) ? "Left" : "Lamp"); Lamp(Lit::MapR, "mapR", "mapR", "Right"); Lamp(Lit::Stars, "stars", "star", "Stars"); Lamp(Lit::Hazard, "hazard", "hazard", "Hazard");
				const int Count = int(Lamps.size()); const auto Tiles = [&](double Tx, double Ty, double Tw, double Th, int Cols, int Many = 99) { const std::vector<TileOf> List(Lamps.begin(), Lamps.begin() + std::min(Many, Count)); Grid(List, Tx, Ty, Tw, Th, Cols, [&](const TileOf& T, double Ax, double Ay, double Aw, double Ah) { Tile("l-" + T.Key, Ax, Ay, Aw, Ah, T, false); }); };
				const auto Strip = [&](double Tx, double Ty, double Tw, double Th) { Box(Tx, Ty, Tw, Th); const double P = bLean ? 14 : 9, V = L.Get(Lit::Bright); const bool bOn = L.On(Lit::Ambient); if (Th >= 48) { Text("Ambient", Tx + P, Ty + Th * .27, Title, "ink", 600); Text(Percent(V), Tx + Tw - P - 46, Ty + Th * .27, Body, "dim", 500, End_); Toggle("l-ambient", Tx + Tw - P - 38, Ty + Th * .27 - 10.5, bOn, LightAct(Lit::Ambient)); Slider("l-bright", Tx + P + 6, Ty + Th * .5, Tw - 2 * P - 12, Th * .46, "", "", V, .05, 1, .05, SetAct(Lit::Bright)); } else { Toggle("l-ambient", Tx + Tw - P - 38, Ty + Th / 2 - 10.5, bOn, LightAct(Lit::Ambient)); const double Q = Tw > 230 ? 74 : 0; if (Q > 0) Text("Ambient", Tx + P, Ty + Th / 2, Body, "ink", 600); Slider("l-bright", Tx + P + 6 + Q, Ty, Tw - 2 * P - 62 - Q, Th, "", "", V, .05, 1, .05, SetAct(Lit::Bright)); } };
				const auto Color = [&](double Tx, double Ty, double Tw, double Th) // nine colours and one of your own, and what the light does
				{
					Box(Tx, Ty, Tw, Th); const double P = bLean ? 12 : 6; const int Mc = (Tw - 2 * P - 15) / 4 < 38 ? 2 : 4; const int Mode = int(L.Get(Lit::Mode)); const double Mh = Mc == 2 ? 23 : Clamp(Th * .32, 24, bLean ? 36 : 30), Note = bLean && Mode == 3 && E.M.Source == "youtube" ? 20 : 0, All4 = Mc == 2 ? Mh * 2 + 4 : Mh, Dh = Th - All4 - 3 * P - Note; const auto Led = uint32_t(L.Get(Lit::Color)); const int N = int(LedColors.size()) + 1; const bool bTwo = Dh > 36 && ((Tw < 290 && Dh > 46) || Tw / N < 22); const int Cols = bTwo ? (N + 1) / 2 : N, Rows = bTwo ? 2 : 1; const double Cw = (Tw - 2 * P) / Cols, Ch = Dh / Rows, R = std::min({Cw * .36, Ch * .38, bLean ? 19. : 15.});
					if (E.Picker) { const bool bSide = Dh < 38; const double Bh = bSide ? Dh : Dh / 2, All = Tw - 2 * P - 60, Bw = bSide ? All / 2 - 12 : All; Slider("hue", Tx + P + 8, Ty + P, Bw, Bh, "", "", E.Picker->Hue, 0, 1, .005, {"hue"}, "hue"); Slider("sat", Tx + P + 8 + (bSide ? Bw + 24 : 0), Ty + P + (bSide ? 0 : Bh), Bw, Bh, "", "", E.Picker->Sat, 0, 1, .02, {"sat"}, "sat"); Round("picked", "check", Tx + Tw - P - 22, Ty + P + Dh / 2, std::min(18., Dh / 2), {"picker"}, "onGo", "go"); }
					else for (int I = 0; I < N; I++) { const double Cx = Tx + P + Cw * (I % Cols + .5), Cy = Ty + P + Ch * (I / Cols + .5); const bool bOwn = I == N - 1, bOn = bOwn ? std::none_of(LedColors.begin(), LedColors.end(), [Led](const NamedColor& C) { return C.Rgb == Led; }) : LedColors[size_t(I)].Rgb == Led; Button("c" + std::to_string(I), Cx - Cw / 2, Cy - Ch / 2, Cw, Ch, bOwn ? Deed{"picker"} : SetAct(Lit::Color, LedColors[size_t(I)].Rgb), [&](bool bHot) { Piece_& D = Add(Piece_::Dot, Cx, Cy); D.R = bHot ? R * 1.08 : R; D.Rgb = bOwn ? -1 : int64_t(LedColors[size_t(I)].Rgb); D.Mine = bOwn && bOn ? int64_t(Led) : -1; D.bOn = bOn; }); }
					const double My = Ty + Th - P - All4 - Note, Mw = (Tw - 2 * P - (Mc - 1) * 5) / Mc; for (int I = 0; I < 4; I++) Pill("m-" + std::to_string(I), Tx + P + I % Mc * (Mw + 5), My + (I / Mc) * (Mh + 4), Mw, Mh, LedModes[size_t(I)], Mode == I, SetAct(Lit::Mode, I), Tw < 215 ? 12 : Body); if (Note > 0) Text("YouTube cannot be heard by the lights, so they keep their own beat.", Tx + Tw / 2, Ty + Th - P - 5, Small, "dim", 500, Mid, Tw - 20);
				};
				if (!L.Has(Lit::Ambient)) { const double Q = Head("Lights", X, Y, W, H); Tiles(X, Y + Q, W, std::min(H - Q, 150.), std::min(3, Count)); return; }
				if (!bTall && H < 175 && Count < 2) { Tiles(X, Y, 62, 46, 1); Strip(X + 62 + Gap, Y, W - 62 - Gap, 46); Color(X, Y + 46 + Gap, W, H - 46 - Gap); return; }
				if (!bTall && H < 175 && W < 330) // the smallest: one half at a time
				{
					const double Th = 26, Pw = (W - 5) / 2; for (int I = 0; I < 2; I++) { const double Px = X + I * (Pw + 5); const bool bOn = E.HalfNow == I; Button("half" + std::to_string(I), Px, Y, Pw, Th, {"half", "", double(I)}, [&](bool bHot) { Box(Px, Y, Pw, Th, bOn ? "ink" : bHot ? "over" : "field", Th / 2); Text(I ? "Ambient" : "Lamps", Px + Pw / 2, Y + Th / 2, Body, bOn ? "dark" : "ink", 600, Mid); }); } Y += Th + 5; H -= Th + 5;
					if (E.HalfNow) { Strip(X, Y, W, 31); Color(X, Y + 35, W, H - 35); } else Tiles(X, Y, W, H, Count == 4 ? 2 : std::min(3, Count)); return;
				}
				if (!bTall && W / H > 1.95) { const int Many = W > 520 ? Count : std::min(4, Count); const double A = Rnd(Clamp(H * .37, 50, 110)), Tw = std::min(W * .6, Many * (bLean ? 84. : 54.)); Tiles(X, Y, Tw, A, Many, Many); Strip(X + Tw + Gap, Y, W - Tw - Gap, A); Color(X, Y + A + Gap, W, H - A - Gap); return; }
				const double Q = Head("Lights", X, Y, W, H); Y += Q; H -= Q; const bool bStars = L.Has(Lit::Stars) && H > 330; const int Cols = W < 260 ? std::min(4, Count) : Count, Many = Cols == 4 ? std::min(4, Count) : Count, Rows = (Many + Cols - 1) / Cols; const double A = std::min(Rows * (bLean ? 84. : 52.) + (Rows - 1) * Gap, H * .36), B = bLean ? 74 : 38; Tiles(X, Y, W, A, Cols, Many); Y += A + Gap; Strip(X, Y, W, B); Y += B + Gap; H -= A + B + 2 * Gap;
				if (bStars) { const double C = 46, Tx = X + W - 92; Box(X, Y, W, C); Text("Stars", X + 14, Y + C / 2, Title, "ink", 600); Slider("l-starBright", X + 86, Y, Tx - X - 108, C, "", "", L.Get(Lit::StarBright), .1, 1, .05, SetAct(Lit::StarBright)); Pill("l-twinkle", Tx, Y + 8, 80, C - 16, "Twinkle", L.On(Lit::Twinkle), LightAct(Lit::Twinkle), Body); Y += C + Gap; H -= C + Gap; }
				Color(X, Y, W, std::min(H, bLean ? 230. : 150.));
			}

			void Sound(double X, double Y, double W, double H, bool bTall)
			{
				const auto Of = [this](const char* Id) { const auto F = E.Knobs.find(Id); return F == E.Knobs.end() ? Knob_() : F->second; }; if (bTall) { const double Q = Head("Sound", X, Y, W, H); Y += Q; H -= Q; } const int Cols = bTall && W < 300 ? 3 : W < 230 ? 4 : 6; const double Ph = bLean ? 34 : 27, Pw = (W - (Cols - 1) * 5) / Cols;
				for (int I = 0; I < (W < 230 && !bTall ? 4 : 6); I++) { const TonePreset& T = TonePresets[size_t(I)]; bool bOn = true; for (size_t J = 0; J < 4; J++) bOn &= Of(ToneNames[J]).V == T.Of[J]; Pill("p" + std::to_string(I), X + I % Cols * (Pw + 5), Y + (I / Cols) * (Ph + 5), Pw, Ph, T.Name, bOn, {"preset", "", double(I)}, W < 260 && Cols > 3 ? 12 : Body); } const double Top = (bTall && W < 300 ? 2 : 1) * (Ph + 5) + Gap - 5; Y += Top; H -= Top;
				if (bLean && E.M.Source == "youtube") { Text("YouTube only follows Volume. The rest is for the radio and your own songs.", X + W / 2, Y + H - 7, Small, "dim", 500, Mid, W); H -= 20; }
				using Side = std::vector<const char*>; const std::vector<Side> Sides = bLean ? std::vector<Side>{{"volume", "balance", "speakers", "speedLoud"}, {"bass", "mids", "treble", "sub"}} : bTall ? std::vector<Side>{{"volume", "bass", "mids", "treble", "sub"}} : std::vector<Side>{{"volume", "mids"}, {"bass", "treble"}}; const int C = bTall ? 1 : 2, R = bTall ? int(Sides.size()) : 1; const double Cw = (W - (C - 1) * Gap) / C, Ch = std::min((H - (R - 1) * Gap) / R, double(Sides[0].size()) * 84), P = bLean ? 16 : 10;
				for (size_t I = 0; I < Sides.size(); I++) { const double Cx = X + (bTall ? 0 : double(I) * (Cw + Gap)), Cy = Y + (bTall ? double(I) * (Ch + Gap) : 0), Rh = (Ch - 8) / double(Sides[I].size()); Box(Cx, Cy, Cw, Ch); for (size_t J = 0; J < Sides[I].size(); J++) { const std::string Id = Sides[I][J]; const Knob_ K = Of(Sides[I][J]); Slider("k-" + Id, Cx + P, Cy + 4 + double(J) * Rh, Cw - 2 * P, Rh, KnobName(Id), KnobSays(Id, K.V), K.V, K.Min, K.Max, K.Step, Id == "volume" ? Deed{"volumeTo"} : Deed{"knob", Id}, "", Id == "volume" || K.V == K.Base); } }
			}

			// The driver's window, the wipers and lamps, and a few figures.
			void Car(double X, double Y, double W, double H, bool bTall)
			{
				const auto& C = E.Car; const CabinState& L = *E.Lights; const double V = E.Window; const std::string Shut = V < .02 ? "Shut" : V > .98 ? "Open" : Percent(V); std::vector<TileOf> Tiles; const bool bBig = bLean && !E.bFixed; if (!bBig && !E.bFixed) Tiles.push_back({"window", "window", "Window", V > .02, {"window"}, Shut}); if (L.Has(Lit::Hazard)) Tiles.push_back({"hazard", "hazard", "Hazard", L.On(Lit::Hazard), LightAct(Lit::Hazard), L.On(Lit::Hazard) ? "On" : "Off"}); Tiles.push_back({"wipers", "wiper", "Wipers", C.Wipers != "Off" && C.Wipers != "Auto", {"do", "wipers"}, C.Wipers}); Tiles.push_back({"beams", "beams", "Headlights", C.Headlights == "On", {"do", "headlights"}, C.Headlights}); Tiles.push_back({"gearbox", "gears", "Gearbox", false, {"do", "gearbox"}, C.Gearbox});
				const double Q = Head("Car", X, Y, W, H); Y += Q; H -= Q; const auto Put = [&](double Tx, double Ty, double Tw, double Th, int Cols) { Grid(Tiles, Tx, Ty, Tw, Th, Cols, [&](const TileOf& T, double Ax, double Ay, double Aw, double Ah) { Tile("v-" + T.Key, Ax, Ay, Aw, Ah, T, Ah >= 50); }, 130); };
				if (bLean) { char Mi[32], To[32]; std::snprintf(Mi, sizeof Mi, "%.1f mi", C.Miles); std::snprintf(To, sizeof To, "%d mph", int(Rnd(C.Top))); const double F = 50, Cw = W / 3; const std::string All[3][2] = {{"Fuel", Percent(C.Fuel)}, {"This drive", Mi}, {"Top speed", To}}; Box(X, Y + H - F, W, F); for (int I = 0; I < 3; I++) { Text(All[I][0], X + Cw * I + 16, Y + H - F * .7, Small, "dim"); Text(All[I][1], X + Cw * I + 16, Y + H - F * .31, Title, "ink", 600); } H -= F + Gap; }
				if (!bBig) { Put(X, Y, W, H, bTall ? 2 : Tiles.size() > 4 ? 3 : W > 320 ? 4 : 2); return; }
				std::string Low = Shut; if (Low[0] >= 'A' && Low[0] <= 'Z') Low[0] = char(Low[0] + 32); const double Ww = bTall ? W : Rnd(W * .5), Wh = bTall ? H * .52 : std::min(H, 300.), Bh = 34, Bw = (Ww - 24 - 2 * 6) / 3; Box(X, Y, Ww, Wh); { Piece_& P = Add(Piece_::Pane, X + 12, Y + 12, Ww - 24, Wh - Bh - 32); P.At = V; P.S = "Window " + Low; } static constexpr struct { const char* N; double To; } Ways[] = {{"Open", 1}, {"Half", .5}, {"Shut", 0}}; for (int I = 0; I < 3; I++) Pill("w" + std::to_string(I), X + 12 + I * (Bw + 6), Y + Wh - Bh - 10, Bw, Bh, Ways[I].N, std::abs(V - Ways[I].To) < .02, {"windowTo", "", Ways[I].To}, Body);
				if (bTall) Put(X, Y + Wh + Gap, W, H - Wh - Gap, 2); else Put(X + Ww + Gap, Y, W - Ww - Gap, Wh, 2);
			}
		};
	}

	ScreenSheet LayOut(const ScreenNow& E)
	{
		static const CabinState None; ScreenNow Safe; const ScreenNow* Now = &E; if (!E.Lights) { Safe = E; Safe.Lights = &None; Now = &Safe; } Maker S(*Now); const double W = E.W, H = E.H; const bool bTall = H > W * 1.1; const double M = S.Gap;
		if (E.Page == "off") { S.Press("wake", 0, 0, W, H, {"wake"}); Piece_& P = S.Add(Piece_::Clock, W / 2, H / 2); P.Px = std::min(W * .16, H * .3); P.S = E.Clock; P.bDim = true; P.Align = 1; return S.Out; }
		if (E.Page == "music" && E.bVideo && !E.bListing) { S.Video(W, H, bTall); return S.Out; }
		static constexpr const char* Marks[6][2] = {{"home", "home"}, {"music", "music"}, {"lights", "bulb"}, {"sound", "sliders"}, {"car", "car"}, {"off", "off"}}; const int N = E.bLean ? 6 : 5; const double R = E.bLean ? 46 : Clamp(W * .1, 30, 36), Foot = R + 2;
		// The row of symbols keeps clear of the driver's arm: along the side away from the driver, and in the tall screen along the top.
		const bool bRight = !bTall && E.bRight; const double Edge = bRight ? W - R - 2 : 0;
		for (int I = 0; I < N; I++) { const double X = bTall ? W * (I + .5) / N : Edge + R / 2 + (bRight ? 0 : 2), Y = bTall ? Foot / 2 + 1 : M / 2 + (H - M) * (I + .5) / N, Q = std::min(R - 4, (H - M) / N - 2); const bool bOn = E.Page == Marks[I][0]; S.Button(std::string("to-") + Marks[I][0], bTall ? W * I / N : Edge, bTall ? 0 : M / 2 + (H - M) * I / N, bTall ? W / N : R + 2, bTall ? Foot : (H - M) / N, {"page", Marks[I][0]}, [&](bool bHot) { if (bOn || bHot) S.Box(X - Q / 2, Y - Q / 2, Q, Q, "field", Q * .28); S.Icon(Marks[I][1], X, Y, Q * .27, bOn ? "go" : bHot ? "ink" : "dim"); }); }
		S.Out.Rail = bTall ? Area{0, Foot, W, H - Foot} : Area{bRight ? 0 : R + 4, 0, W - R - 4, H}; const double X = bTall || bRight ? M : R + 4 + M * .5, Y = bTall ? Foot + M * .5 : M, Iw = bTall ? W - 2 * M : W - R - 4 - M * 1.5, Ih = H - Y - M;
		if (E.Page == "music") S.Music(X, Y, Iw, Ih, bTall); else if (E.Page == "lights") S.Lights(X, Y, Iw, Ih, bTall); else if (E.Page == "sound") S.Sound(X, Y, Iw, Ih, bTall); else if (E.Page == "car") S.Car(X, Y, Iw, Ih, bTall); else S.Home(X, Y, Iw, Ih, bTall);
		if (!E.Says.empty()) { Piece_& P = S.Add(Piece_::Say, X + Iw / 2, Y + Ih - 18); P.S = E.Says; P.Max = Iw - 20; P.Px = S.Body; } return S.Out;
	}

	const Tap* NextTap(const std::vector<Tap>& All, const Tap* From, int Dx, int Dy)
	{
		if (!From) { for (const Tap& T : All) if (T.Key == "play") return &T; return All.empty() ? nullptr : &All[0]; } const double A = From->X + From->W / 2, B = From->Y + From->H / 2; const Tap* Best = nullptr; double Far = 1e9;
		for (const Tap& S : All) { if (S.Key == From->Key || S.Key == "now") continue; const double X = S.X + S.W / 2, Y = S.Y + S.H / 2, Along = Dx ? (Dx > 0 ? S.X - (From->X + From->W) : From->X - (S.X + S.W)) : Dy > 0 ? S.Y - (From->Y + From->H) : From->Y - (S.Y + S.H), Way = (X - A) * Dx + (Y - B) * Dy; if (Way <= 1 || Along < -std::min(Dx ? From->W : From->H, Dx ? S.W : S.H) * .4) continue;
			const double Off = Dx ? std::max({0., S.Y - (From->Y + From->H), From->Y - (S.Y + S.H)}) + std::abs(Y - B) * .15 : std::max({0., S.X - (From->X + From->W), From->X - (S.X + S.W)}) + std::abs(X - A) * .15, D = std::max(0., Along) + 2 * Off + Way * .02; if (D < Far) { Far = D; Best = &S; } }
		return Best;
	}
}
