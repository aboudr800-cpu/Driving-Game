// The cabin outside Unreal: `play` answers tools/unreal/match_cabin.mjs, which holds pages, lights, window and wipers against the browser game's.
//   node tools/unreal/match_cabin.mjs
#include <cstdio>
#include <iostream>
#include <sstream>
#include "Cabin/ScreenPages.h"
using namespace Ride;
static std::string Next() { std::string L; std::getline(std::cin, L); return L; }
static void Out(const Piece_& P)
{
	static const char* const T[] = {"box", "text", "icon", "in", "out", "tile", "row", "slider", "switch", "clock", "cover", "name", "words", "beat", "dot", "pane", "clip", "end", "bar", "say"};
	std::printf("%s|%.3f|%.3f|%.3f|%.3f|%.3f|%.3f|%.3f|%.4f|%.4f|%.4f|%s|%s|%s|%s|%s|%d|%d|%d%d%d%d%d%d%d|%lld|%lld\n", T[P.T], P.X, P.Y, P.W, P.H, P.R, P.Px, P.Small, P.K, P.From, P.At, P.S.c_str(), P.Sub.c_str(), P.Col.c_str(), P.Line.c_str(), P.Key.c_str(), P.Align, P.Lines, P.bOn, P.bHot, P.bThin, P.bEven, P.bDim, P.bUp, P.bDown, (long long)P.Rgb, (long long)P.Mine);
}
int main()
{
	for (std::string What; What = Next(), !What.empty();)
	{
		if (What == "page")
		{
			ScreenNow E; E.Clock = "10:42"; CabinState L; CabinLook K; std::string Car; { std::istringstream S(Next()); int V[9]; S >> Car >> E.Page >> E.W >> E.H >> E.Scroll; for (int& X : V) S >> X; E.bLean = V[0]; E.bRight = V[1]; E.bVideo = V[2]; E.bListing = V[3]; E.bIdle = V[4]; E.HalfNow = V[5]; E.bFixed = V[6]; E.M.Volume = V[7]; if (V[8]) E.Picker = HueSat{.3, .7}; } { std::istringstream S(Next()); int A, B, C, D, F; S >> A >> B >> C >> D >> K.Led >> K.Bright >> K.StarBright >> F >> E.Window; K.bLeds = A; K.bStars = B; K.bTwinkle = C; K.Mode = LedMode(D); L.Take(Car, K); L.Lamps = CabinState::Open(uint8_t(F)); }
			{ std::istringstream S(Next()); int A, B, C, D; S >> E.M.Source >> E.M.Tab >> A >> B >> C >> D >> E.M.Time >> E.M.Length; E.M.bPlays = A; E.M.bShuffle = B; E.M.bTube = C; E.M.bLive = D; } E.Hover = Next(); E.Says = Next(); E.M.Note = Next(); E.M.Title = Next(); E.M.Artist = Next(); { const std::string I = Next(); if (!I.empty()) E.M.Inside = ScreenSong{I, "Someone"}; } { const int N = std::stoi(Next()); for (int I = 0; I < N; I++) { ScreenSong G; G.Title = Next(); G.Artist = Next(); const std::string F = Next(); G.bOn = F[0] == '1'; G.bBad = F[1] == '1'; G.bGroup = F[2] == '1'; E.M.List.push_back(G); } }
			{ const int N = std::stoi(Next()); for (int I = 0; I < N; I++) { std::istringstream S(Next()); std::string Id; Knob_ Q; S >> Id >> Q.V >> Q.Min >> Q.Max >> Q.Step >> Q.Base; E.Knobs[Id] = Q; } } { std::istringstream S(Next()); S >> E.Car.Wipers >> E.Car.Headlights >> E.Car.Gearbox >> E.Car.Fuel >> E.Car.Miles >> E.Car.Top; }
			E.Lights = &L; const ScreenSheet Is = LayOut(E); for (const Piece_& P : Is.Items) Out(P); const Tap* At = nullptr; std::string Way; for (int I = 0; I < 12; I++) { At = NextTap(Is.Taps, At, I % 3 == 0 ? 1 : 0, I % 3 == 0 ? 0 : I % 2 ? 1 : -1); if (!At) break; Way += At->Key + ","; } for (const Tap& T : Is.Taps) std::printf("tap|%s|%.3f|%.3f|%.3f|%.3f|%d%d|%.4f|%.4f\n", T.Key.c_str(), T.X, T.Y, T.W, T.H, T.bSlides, T.bRow, T.S.V, T.S.W); std::printf("way %s\n", Way.c_str());
		}
		else if (What == "wipe") { Wipers W; std::istringstream S(Next()); int M, N; S >> M >> N; W.Mode = WiperMode(M); PowerWindow P; BeatEar B; for (int I = 0; I < N; I++) { std::istringstream L(Next()); double Dt, F, Sp, Bass; int Sn, Press, Down; L >> Dt >> F >> Sn >> Sp >> Press >> Down >> Bass; W.Step(Dt, F, Sn, Sp); if (Press == 1) P.Press(); else if (Press == 2) P.Set(.5); P.Step(Dt, Down); std::printf("%.6f %.6f %.6f %d %.6f %.6f\n", W.Reach(), W.Water, W.Wiped(.4), W.Strokes, P.At, B.Follow(Bass, Dt)); } }
		else if (What == "glow") { double T, N, B; int M; std::istringstream S(Next()); S >> M >> T >> N >> B; const Glow G = ModeNow(LedMode(M), T, N, B); const auto C = Turned({.3, .1, .8}, G.Hue, M == 2); const auto H = Welcome(std::fmod(T, 6)); std::printf("%.6f %.6f %.6f %.6f %.6f %.6f %.6f %.6f %d %.6f %.6f\n", G.Level, G.Hue, C[0], C[1], C[2], CalmBeat(T), H ? H->Low + H->High * 2 + H->Dome * 4 : -1, HazardFlash(T), HazardRelay(T), PushNow(std::fmod(T, .3), B > .5 ? std::fmod(T, .1) : -1), HushTo(.6, N - 3, .1)); }
		else if (What == "press") { std::string Car; std::istringstream S(Next()); int N; S >> Car >> N; CabinState L; CabinLook K = CabinOf(Car); L.Take(Car, K); for (int I = 0; I < N; I++) { int W; std::cin >> W; const bool bDid = L.Next(Lit(W)); std::printf("%d %s %d %d %.2f\n", bDid, L.Say(Lit(W)).c_str(), L.Pack(), K.bLeds, L.Get(Lit(W))); } Next(); }
	}
}
