#include "Cabin/ScreenPaint.h"
#include <algorithm>
#include <cmath>

namespace Ride
{
	static Ink Hex(uint32_t N, double A = 1) { return {(N >> 16 & 255) / 255., (N >> 8 & 255) / 255., (N & 255) / 255., A}; } static Ink Blend(const Ink& A, const Ink& B, double K) { return {Mix(A.R, B.R, K), Mix(A.G, B.G, K), Mix(A.B, B.B, K), Mix(A.A, B.A, K)}; }
	Ink HueInk(double D, double S, double L, double A) { D = std::fmod(D + 720, 360); const double Q = S * std::min(L, 1 - L); const auto F = [&](double N) { const double K = std::fmod(N + D / 30, 12); return L - Q * std::max(-1., std::min({K - 3, 9 - K, 1.})); }; return {F(0), F(8), F(4), A}; }
	ScreenInks InksFor(uint32_t Hot, uint32_t Bright, uint32_t On, bool bNight)
	{
		ScreenInks C; if (bNight) { C.InkIs = Hex(0xdcd9d1); C.Dim = Hex(0x8d959d); C.Card = Hex(0x101418); C.Rim = Hex(0x1f262d); C.Field = Hex(0x1b2127); C.Over = Hex(0x2b343d); C.Rail = Hex(0x303942); C.Top = Hex(0x030405); C.Low = Hex(0); } else { C.InkIs = Hex(0xf4f3ee); C.Dim = Hex(0x99a2ab); C.Card = Hex(0x161b21); C.Rim = Hex(0x29313a); C.Field = Hex(0x222930); C.Over = Hex(0x35404b); C.Rail = Hex(0x3a444e); C.Top = Hex(0x0e1116); C.Low = Hex(0x060709); }
		C.Dark = Hex(0x0d0f12); C.Black = Hex(0); C.Go = bNight ? Blend(Hex(Hot), Hex(0), .15) : Hex(Hot); C.GoBright = Hex(Bright); C.OnGo = Hex(On); C.Lit = Blend(C.Card, Hex(Hot), .3); C.LitLine = Blend(Hex(Hot), Hex(0), .1); C.Row = Blend(C.Card, Hex(Hot), .16); return C;
	}
	const Ink& ScreenInks::Named(const std::string& N) const { static const std::map<std::string, Ink ScreenInks::*> M = {{"ink", &ScreenInks::InkIs}, {"dim", &ScreenInks::Dim}, {"card", &ScreenInks::Card}, {"line", &ScreenInks::Rim}, {"field", &ScreenInks::Field}, {"over", &ScreenInks::Over}, {"rail", &ScreenInks::Rail}, {"dark", &ScreenInks::Dark}, {"black", &ScreenInks::Black}, {"go", &ScreenInks::Go}, {"goBright", &ScreenInks::GoBright}, {"onGo", &ScreenInks::OnGo}}; const auto F = M.find(N); return F == M.end() ? InkIs : this->*F->second; }

	// ---- strokes with round ends, discs and rounded boxes
	static std::vector<Spot2> Ring_(double X, double Y, double R, double Dot) { const int N = std::clamp(int(R / Dot * 1.2) + 8, 10, 72); std::vector<Spot2> P; for (int K = 0; K < N; K++) P.push_back({X + std::cos(K * 2 * Pi / N) * R, Y + std::sin(K * 2 * Pi / N) * R}); return P; }
	static void Disc(Sheet& S, double X, double Y, double R, const Ink& C) { if (R > 0) S.Fill(Ring_(X, Y, R, S.Pixel), C); }
	static std::vector<Spot2> Rounded(double X, double Y, double W, double H, double R, double Dot) { R = std::min({R, W / 2, H / 2}); if (R <= 0) return {{X, Y}, {X + W, Y}, {X + W, Y + H}, {X, Y + H}}; const int N = std::clamp(int(R / Dot / 2) + 3, 3, 14); std::vector<Spot2> P; for (int Q = 0; Q < 4; Q++) for (int K = 0; K <= N; K++) { const double A = (Q + 2 + double(K) / N) * Pi / 2, Cx = Q == 0 || Q == 3 ? X + R : X + W - R, Cy = Q < 2 ? Y + R : Y + H - R; P.push_back({Cx + std::cos(A) * R, Cy + std::sin(A) * R}); } return P; }
	static void Stroke(Sheet& S, const std::vector<Spot2>& P, double W, const Ink& C) { S.Line(P, W, C); if (W > S.Pixel * 1.5) { Disc(S, P.front().X, P.front().Y, W / 2, C); Disc(S, P.back().X, P.back().Y, W / 2, C); for (size_t K = 1; K + 1 < P.size(); K++) { const double Ax = P[K].X - P[K - 1].X, Ay = P[K].Y - P[K - 1].Y, Bx = P[K + 1].X - P[K].X, By = P[K + 1].Y - P[K].Y; if ((Ax * Bx + Ay * By) / std::max(1e-9, std::hypot(Ax, Ay) * std::hypot(Bx, By)) < .8) Disc(S, P[K].X, P[K].Y, W / 2, C); } } }

	// The symbols, all lines of one width with round ends, in a square from -1 to 1.
	using Path = std::vector<Spot2>; struct Symbol { std::vector<Path> Lines; std::vector<std::array<double, 5>> Arcs; std::vector<std::array<double, 3>> Dots; };
	static const std::map<std::string, Symbol>& Symbols()
	{
		static const std::map<std::string, Symbol> M = {
			{"home", {{{{-.82, .02}, {0, -.72}, {.82, .02}}, {{-.56, -.16}, {-.56, .72}, {.56, .72}, {.56, -.16}}}, {}, {}}}, {"music", {{{{-.18, .5}, {-.18, -.6}, {.76, -.78}, {.76, .34}}}, {}, {{-.42, .5, .25}, {.52, .34, .25}}}}, {"bulb", {{{{-.24, .6}, {.24, .6}}, {{-.15, .84}, {.15, .84}}}, {{0, -.2, .56, 2.1, 7.323}}, {}}}, {"sliders", {{{{-.58, -.78}, {-.58, .78}}, {{0, -.78}, {0, .78}}, {{.58, -.78}, {.58, .78}}}, {}, {{-.58, .3, .2}, {0, -.34, .2}, {.58, .06, .2}}}},
			{"car", {{{{-.9, .34}, {-.92, .02}, {-.6, -.1}, {-.3, -.52}, {.36, -.52}, {.68, -.1}, {.92, .02}, {.9, .34}, {-.9, .34}}}, {}, {{-.48, .38, .2}, {.48, .38, .2}}}}, {"window", {{{{-.86, .68}, {-.86, -.04}, {-.3, -.68}, {.86, -.68}, {.86, .68}, {-.86, .68}}, {{-.86, .14}, {.86, .14}}, {{.02, -.42}, {.02, -.06}, {-.12, -.2}}, {{.02, -.06}, {.16, -.2}}}, {}, {}}},
			{"dome", {{{{-.78, -.32}, {.78, -.32}}, {{-.5, .5}, {-.68, .84}}, {{0, .56}, {0, .92}}, {{.5, .5}, {.68, .84}}}, {{0, -.32, .54, 0, Pi}}, {}}}, {"mapL", {{{{-.8, -.5}, {.4, -.04}}, {{-.46, .4}, {-.84, .86}}, {{-.08, .46}, {-.46, .92}}, {{.3, .5}, {-.08, .96}}}, {{-.2, -.27, .5, .366, 3.507}}, {}}}, {"mapR", {{{{.8, -.5}, {-.4, -.04}}, {{.46, .4}, {.84, .86}}, {{.08, .46}, {.46, .92}}, {{-.3, .5}, {.08, .96}}}, {{.2, -.27, .5, -.366, 2.776}}, {}}},
			{"back", {{{{.3, -.66}, {-.36, 0}, {.3, .66}}}, {}, {}}}, {"into", {{{{-.3, -.66}, {.36, 0}, {-.3, .66}}}, {}, {}}}, {"plus", {{{{-.7, 0}, {.7, 0}}, {{0, -.7}, {0, .7}}}, {}, {}}}, {"minus", {{{{-.7, 0}, {.7, 0}}}, {}, {}}}, {"check", {{{{-.66, .04}, {-.18, .52}, {.7, -.46}}}, {}, {}}}, {"list", {{{{-.3, -.56}, {.86, -.56}}, {{-.3, 0}, {.86, 0}}, {{-.3, .56}, {.86, .56}}}, {}, {{-.76, -.56, .1}, {-.76, 0, .1}, {-.76, .56, .1}}}},
			{"shuffle", {{{{-.86, -.44}, {-.42, -.44}, {.36, .46}, {.7, .46}}, {{-.86, .46}, {-.42, .46}, {.36, -.44}, {.7, -.44}}}, {}, {}}}, {"hazard", {{{{0, -.8}, {.92, .72}, {-.92, .72}, {0, -.8}}, {{0, -.24}, {.42, .44}, {-.42, .44}, {0, -.24}}}, {}, {}}}, {"off", {{{{0, -.86}, {0, -.1}}}, {{0, .06, .72, -.95, 4.09}}, {}}}, {"wiper", {{{{0, .74}, {.42, -.42}}, {{-.86, -.08}, {-.46, -.44}, {0, -.56}, {.46, -.44}, {.86, -.08}}}, {}, {{0, .74, .13}}}},
			{"beams", {{{{-.92, -.44}, {-.3, -.3}}, {{-.96, 0}, {-.3, 0}}, {{-.92, .44}, {-.3, .3}}, {{.04, -.56}, {.04, .56}}}, {{.04, 0, .56, -1.571, 1.571}}, {}}}, {"gears", {{{{-.62, -.7}, {-.62, .7}}, {{0, -.7}, {0, .7}}, {{.62, -.7}, {.62, 0}, {-.62, 0}}}, {}, {}}}, {"reload", {{}, {{0, 0, .66, -.7, 4.3}}, {}}}}; return M;
	}
	void PaintIcon(Sheet& S, const std::string& Kind, double X, double Y, double R, const Ink& C)
	{
		const double W = .17 * R; const auto P = [&](double A, double B) { return Spot2{X + A * R, Y + B * R}; }; const auto Solid = [&](std::vector<Spot2> L) { for (Spot2& Q : L) Q = P(Q.X, Q.Y); S.Fill(L, C); std::vector<Spot2> O = L; O.push_back(L[0]); Stroke(S, O, .1 * R, C); };
		if (Kind == "next" || Kind == "prev") { const double Z = Kind == "prev" ? -1 : 1; Solid({{-.7 * Z, -.66}, {.34 * Z, 0}, {-.7 * Z, .66}}); S.Fill(Rounded(X + (Z > 0 ? .44 : -.66) * R, Y - .7 * R, .22 * R, 1.4 * R, .08 * R, S.Pixel), C); return; } if (Kind == "pause") { for (const double A : {-.6, .2}) S.Fill(Rounded(X + A * R, Y - .72 * R, .4 * R, 1.44 * R, .1 * R, S.Pixel), C); return; } if (Kind == "play") { Solid({{-.48, -.76}, {.8, 0}, {-.48, .76}}); return; }
		if (Kind == "star") { for (int I = 0; I < 8; I++) { const double A = I * Pi / 4, K = I % 2 ? .46 : .9; Stroke(S, {P(0, 0), P(std::cos(A) * K, std::sin(A) * K)}, (I % 2 ? .12 : .17) * R, C); } return; }
		const auto F = Symbols().find(Kind); if (F == Symbols().end()) return; for (const Path& L : F->second.Lines) { std::vector<Spot2> Q; for (const Spot2& A : L) Q.push_back(P(A.X, A.Y)); Stroke(S, Q, W, C); } for (const auto& A : F->second.Arcs) { std::vector<Spot2> Q; for (int K = 0; K <= 26; K++) { const double T = Mix(A[3], A[4], K / 26.); Q.push_back(P(A[0] + std::cos(T) * A[2], A[1] + std::sin(T) * A[2])); } Stroke(S, Q, W, C); } for (const auto& D : F->second.Dots) Disc(S, X + D[0] * R, Y + D[1] * R, D[2] * R, C);
		if (Kind == "reload") S.Fill({P(.16, -.86), P(.72, -.5), P(.2, -.1)}, C); if (Kind == "shuffle") for (const double B : {-.44, .46}) S.Fill({P(.62, B - .26), P(1, B), P(.62, B + .26)}, C);
	}

	// ---- covers
	void PaintCover(Sheet& S, const std::string& Name, double X0, double Y0, double W, double H)
	{
		uint32_t Seed = 2166136261u; for (const char Ch : Name) Seed = (Seed ^ uint8_t(Ch)) * 16777619u; const auto Rnd = [&Seed] { Seed = (Seed ^ Seed >> 15) * 2246822519u; Seed = (Seed ^ Seed >> 13) * 3266489917u; Seed ^= Seed >> 16; return Seed / 4294967296.; }; constexpr double N = 256; const int Kind = int(Rnd() * 4); static constexpr double Hues[8] = {255, 205, 330, 225, 285, 190, 345, 240}; double Base = Hues[size_t(Rnd() * 8)]; Base += Rnd() * 14; const auto Hsl = [Base](double A, double Sa, double L, double O = 1) { return HueInk(Base + A, Sa / 100, L / 100, O); };
		const double Z = std::max(W, H) / N, Ox = X0 + (W - N * Z) / 2, Oy = Y0 + (H - N * Z) / 2; const size_t From = S.Index.size(); const auto At = [&](double X, double Y) { return Spot2{Ox + X * Z, Oy + Y * Z}; }; const auto Rect = [&](double X, double Y, double Wr, double Hr, const Ink& A, const Ink& B) { const Spot2 P = At(X, Y); S.Shade(P.X, P.Y, Wr * Z, Hr * Z, A, A, B, B); }; const auto Sky = [&](const Ink& A, const Ink& B, const Ink& C) { Rect(0, 0, N, N / 2, A, B); Rect(0, N / 2, N, N / 2, B, C); }; const auto Ball = [&](double X, double Y, double R, const Ink& C) { const Spot2 P = At(X, Y); Disc(S, P.X, P.Y, R * Z, C); }; const auto Ray = [&](double Ax, double Ay, double Bx, double By, double Wide, const Ink& C) { S.Line({At(Ax, Ay), At(Bx, By)}, Wide * Z, C); };
		if (Kind == 0) // a low sun behind blinds, over a grid that runs to the horizon
		{
			Sky(Hsl(0, 62, 16), Hsl(45, 66, 36), Hsl(80, 78, 58)); const double Y = N * .7, R = N * (.2 + Rnd() * .07), Mid = Y - R * .72; double T = Y - R * 1.8; for (int I = 0; T < Y; I++) { const double Q = std::max(N * .012, N * .062 - I * N * .0045), A = std::max(T, Mid - R), B = std::min({T + Q, Mid + R, Y}); if (B > A) { std::vector<Spot2> L, G; for (int K = 0; K <= 5; K++) { const double V = Mix(A, B, K / 5.), Hw = std::sqrt(std::max(0., R * R - (V - Mid) * (V - Mid))); G.push_back(At(N / 2 + Hw, V)); L.push_back(At(N / 2 - Hw, V)); } G.insert(G.end(), L.rbegin(), L.rend()); const double K0 = (A - (Y - R * 1.7)) / (R * 1.7), K1 = (B - (Y - R * 1.7)) / (R * 1.7); S.Fill(G, Blend(Hsl(120, 95, 72), Hsl(75, 92, 60), K0), Blend(Hsl(120, 95, 72), Hsl(75, 92, 60), K1), At(0, A).Y, At(0, B).Y); } T += Q + N * .004 + I * N * .0012; }
			Rect(0, Y, N, N - Y, Hsl(-6, 60, 9), Hsl(-6, 60, 9)); for (int I = -9; I <= 9; I++) Ray(N / 2 + I * N * .035, Y, N / 2 + I * N * .24, N, N * .006, Hsl(70, 90, 62, .7)); for (int I = 0; I < 6; I++) { const double V = Y + (N - Y) * (I / 5.) * (I / 5.); Ray(0, V, N, V, N * .006, Hsl(70, 90, 62, .7)); }
		}
		else if (Kind == 1) // a town at night
		{
			Sky(Hsl(0, 55, 8), Hsl(20, 58, 22), Hsl(60, 62, 44)); Ball(N * (.22 + Rnd() * .56), N * .24, N * .075, Hsl(50, 60, 92, .95));
			for (int Row = 0; Row < 3; Row++) for (double X = -Rnd() * 20; X < N;) { const double Wb = N * (.08 + Rnd() * .1), T = N * (.44 + Row * .15 + Rnd() * .17); const Ink C = Hsl(10, 46, 20 - Row * 7); Rect(X, T, Wb - 1, N - T, C, C); for (double A = X + 5; A < X + Wb - 7; A += 9) for (double B = T + 7; B < N - 4; B += 11) if (Rnd() < .3) { const Ink L = Hsl(Rnd() < .7 ? 130 : 75, 90, 74, .35 + Row * .3); Rect(A, B, 4, 5, L, L); } X += Wb; }
		}
		else if (Kind == 2) // rain on glass, with lamps behind it
		{
			Sky(Hsl(0, 42, 20), Hsl(25, 48, 11), Hsl(45, 55, 7)); for (int I = 0; I < 16; I++) { const double X = Rnd() * N, Y = N * (.3 + Rnd() * .62), R = N * (.035 + Rnd() * .1), Ha = Rnd() * 130, Hb = Rnd() * 130; const Spot2 P = At(X, Y); const Ink A = Hsl(Ha, 88, 66, .6), B = Hsl(Hb, 85, 60, .38); Disc(S, P.X, P.Y, R * .2 * Z, A); S.Band(P, 0, 360, R * .2 * Z, R * .82 * Z, A, &B); const Ink Off = B.Faded(0); S.Band(P, 0, 360, R * .82 * Z, R * Z, B, &Off); }
			for (int I = 0; I < 46; I++) { const double X = Rnd() * N * 1.2, Y = Rnd() * N, Q = N * (.05 + Rnd() * .16), A = .1 + Rnd() * .3, Lw = N * (.003 + Rnd() * .005); Ray(X, Y, X - Q * .22, Y + Q, Lw, {1, 1, 1, A}); }
		}
		else // hills behind hills, with a moon over them
		{
			Sky(Hsl(0, 58, 13), Hsl(30, 60, 34), Hsl(70, 78, 66)); const double Mx = N * (.24 + Rnd() * .52); Ball(Mx, N * .4, N * (.09 + Rnd() * .05), Hsl(85, 90, 90)); for (int I = 0; I < 5; I++) { const double Y = N * (.5 + I * .105), A = N * (.09 - I * .006), P = Rnd() * 7, Q = 1.3 + Rnd() * 1.6; const Ink C = Hsl(50 - I * 12, 58 - I * 3, 46 - I * 9); const auto Top = [&](double T) { return Y - A * (.6 * std::sin(P + T / N * Q * 6.3) + .4 * std::sin(P * 2.3 + T / N * Q * 14)); }; for (double T = 0; T < N; T += 8) S.Fill({At(T, Top(T)), At(T + 8.4, Top(T + 8.4)), At(T + 8.4, N), At(T, N)}, C); }
		}
		S.Clip(From, X0, Y0, W, H);
	}

	// ---- the whole page
	static size_t LetterEnd(const std::string& S, size_t I) { I++; while (I < S.size() && (uint8_t(S[I]) & 0xC0) == 0x80) I++; return I; }
	void PaintScreen(Sheet& S, const ScreenSheet& What, const ScreenArt& Art, double Left, double Top, double Zoom)
	{
		const ScreenInks& C = Art.Inks; double K = Zoom, Ox = Left, Oy = Top, Was[3]{}; const auto Px = [&](double V) { return Ox + V * K; }; const auto Py = [&](double V) { return Oy + V * K; };
		const auto Box = [&](double X, double Y, double W, double H, double R, const Ink& I) { if (W > 0 && H > 0) S.Fill(Rounded(Px(X), Py(Y), W * K, H * K, R * K, S.Pixel), I); }; const auto Rim = [&](double X, double Y, double W, double H, double R, double Wide, const Ink& I) { if (W > 0 && H > 0) S.Line(Rounded(Px(X), Py(Y), W * K, H * K, R * K, S.Pixel), Wide * K, I, true); }; const auto Dot = [&](double X, double Y, double R, const Ink& I) { Disc(S, Px(X), Py(Y), R * K, I); };
		const auto FaceOf = [](int Heavy) { return Heavy >= 600 ? Face::Plain : Face::Medium; }; const auto Wide = [&](const std::string& T, double Size, int Heavy) { return Sheet::Width(FaceOf(Heavy), Size, T); }; const auto Trim = [](std::string T) { while (!T.empty() && T.back() == ' ') T.pop_back(); return T; };
		const auto Cut = [&](const std::string& T, double Max, double Size, int Heavy) { if (Max <= 0 || Wide(T, Size, Heavy) <= Max) return T; std::string Best = "…"; for (size_t I = LetterEnd(T, 0); I < T.size(); I = LetterEnd(T, I)) { const std::string N = Trim(T.substr(0, I)) + "…"; if (Wide(N, Size, Heavy) > Max) break; Best = N; } return Best; };
		const auto Put = [&](const std::string& T, double X, double Y, double Size, int Heavy, const Ink& I, double Align) { S.Text(FaceOf(Heavy), Px(X), Py(Y + Size * .333), Size * K, T, I, Align); }; // canvas counts from the middle of the letters' square
		// Digits stand in cells of one width, so that a running clock does not tremble.
		const auto Even = [&](const std::string& T, double X, double Y, double Size, int Heavy, const Ink& I, double Align) { const double N = Wide("0", Size, Heavy); double W = 0; const auto Cell = [&](char Ch) { return Ch >= '0' && Ch <= '9' ? N : Wide(std::string(1, Ch), Size, Heavy); }; for (const char Ch : T) W += Cell(Ch); double At = X - W * Align; for (const char Ch : T) { const double Q = Cell(Ch); Put(std::string(1, Ch), At + Q / 2, Y, Size, Heavy, I, .5); At += Q; } return W; };
		const auto Lines = [&](const std::string& T, double Max, int Most, double Size, int Heavy) { std::vector<std::string> Out, Words; std::string W; for (const char Ch : T + " ") if (Ch == ' ') { Words.push_back(W); W.clear(); } else W += Ch; std::string Row; for (size_t I = 0; I < Words.size(); I++) { const std::string N = Row.empty() ? Words[I] : Row + " " + Words[I]; if (!Row.empty() && Wide(N, Size, Heavy) > Max) { if (int(Out.size()) == Most - 1) { for (; I < Words.size(); I++) Row += " " + Words[I]; break; } Out.push_back(Row); Row = Words[I]; } else Row = N; } Out.push_back(Row); for (std::string& L : Out) L = Cut(L, Max, Size, Heavy); return Out; };
		const auto Corner_ = [&](double X0, double Y0, double W, double H, double R) { for (int Q = 0; Q < 4; Q++) { const double Cx = Q % 2 ? X0 + W : X0, Cy = Q / 2 ? Y0 + H : Y0, Sx = Q % 2 ? -1 : 1, Sy = Q / 2 ? -1 : 1; for (int N = 0; N < 6; N++) { const double A = N * Pi / 12, B = (N + 1) * Pi / 12; const auto P = [&](double T) { return Spot2{Px(Cx + Sx * R * (1 - std::sin(T))), Py(Cy + Sy * R * (1 - std::cos(T)))}; }; S.Fill({{Px(Cx - Sx * .3), Py(Cy - Sy * .3)}, P(A), P(B)}, C.Card); } } }; // a picture's corners: the card under it is laid over them again
		const auto Halo = [&](double X, double Y, double W, double H, double R, const Ink& I) { for (int N = 5; N > 0; N--) { const double G = N * 1.1; Box(X - G, Y - G, W + 2 * G, H + 2 * G, R + G, I.Faded(.045)); } }; const Tap* Mark = nullptr; for (const Tap& T : What.Taps) if (!Art.Ring.empty() && T.Key == Art.Ring) Mark = &T; size_t Cutting = 0; const auto Al = [](int A) { return A * .5; };
		for (const Piece_& I : What.Items) switch (I.T)
		{
			case Piece_::Box: Box(I.X, I.Y, I.W, I.H, I.R, C.Named(I.Col)); if (!I.Line.empty()) Rim(I.X + .3, I.Y + .3, I.W - .6, I.H - .6, I.R, .6, C.Named(I.Line)); break;
			case Piece_::Text: if (I.bEven) Even(I.S, I.X, I.Y + I.Px * .04, I.Px, I.Heavy, C.Named(I.Col), Al(I.Align)); else Put(Cut(I.S, I.Max, I.Px, I.Heavy), I.X, I.Y + I.Px * .04, I.Px, I.Heavy, C.Named(I.Col), Al(I.Align)); break;
			case Piece_::Icon: PaintIcon(S, I.S, Px(I.X), Py(I.Y), I.R * K, C.Named(I.Col)); break;
			case Piece_::In: Was[0] = K; Was[1] = Ox; Was[2] = Oy; if (!Art.Pressed.empty() && Art.Pressed == I.Key) { const double Mx = I.X + I.W / 2, My = I.Y + I.H / 2; Ox += Mx * K * .045; Oy += My * K * .045; K *= .955; } break; case Piece_::Out: K = Was[0]; Ox = Was[1]; Oy = Was[2]; break;
			case Piece_::Tile: if (I.bOn) Halo(I.X, I.Y, I.W, I.H, 10, C.Go); Box(I.X, I.Y, I.W, I.H, 10, I.bOn ? C.Lit : I.bHot ? C.Field : C.Card); Rim(I.X + .4, I.Y + .4, I.W - .8, I.H - .8, 10, I.bOn ? .9 : .6, I.bOn ? C.LitLine : C.Rim); break;
			case Piece_::Row: if (I.bOn || I.bHot) Box(I.X, I.Y, I.W, I.H, 8, I.bOn ? C.Row : C.Field); if (I.bOn) Box(I.X, I.Y + I.H * .22, 2.4, I.H * .56, 1.2, C.Go); else if (!I.bHot) Box(I.X + 8, I.Y + I.H + 1.5, I.W - 16, .6, 0, C.Rim); break;
			case Piece_::Slider:
			{
				const double R = I.bThin ? 1.7 : 2.4, Kn = I.bThin ? I.bHot ? 5.5 : 4.2 : I.bHot ? 8 : 7; if (!I.S.empty()) { const bool bHue = I.S == "hue"; const auto At = [&](double Q) { return bHue ? HueInk(Q * 360, 1, .5) : HueInk(Art.Hue * 360, 1, 1 - Q / 2); }; Dot(I.X, I.Y, 5, At(0)); Dot(I.X + I.W, I.Y, 5, At(1)); for (int Q = 0; Q < 12; Q++) S.Shade(Px(I.X + I.W * Q / 12), Py(I.Y - 5), I.W * K / 12, 10 * K, At(Q / 12.), At((Q + 1) / 12.), At(Q / 12.), At((Q + 1) / 12.)); }
				else { Box(I.X, I.Y - R, I.W, R * 2, R, C.Rail); const double A = std::min(I.From, I.K), B = std::max(I.From, I.K); Box(I.X + A * I.W, I.Y - R, (B - A) * I.W, R * 2, R, C.Go); if (I.From > 0) Box(I.X + I.From * I.W - .6, I.Y - 5, 1.2, 10, 0, C.Dim); } Dot(I.X + I.K * I.W, I.Y, Kn, C.InkIs); break;
			}
			case Piece_::Switch: Box(I.X, I.Y, 38, 21, 10.5, I.bOn ? C.Go : C.Rail); Dot(I.X + (I.bOn ? 27.5 : 10.5), I.Y + 10.5, 8, C.InkIs); break;
			case Piece_::Clock: if (I.Align == 2) { const double Sm = I.Px * .72; Put(I.Sub, I.X, I.Y + I.Px * .1, Sm, 500, C.Dim, 1); Even(I.S, I.X - Wide(I.Sub, Sm, 500) - I.Px * .25, I.Y + I.Px * .04, I.Px, 600, C.InkIs, 1); } else { const double W = Even(I.S, I.X, I.Y + I.Px * .04, I.Px, 600, I.bDim ? C.Rail : C.InkIs, Al(I.Align)); if (!I.Sub.empty()) Put(I.Sub, I.X + W + I.Px * .18, I.Y + I.Px * .18, I.Px * .5, 500, C.Dim, 0); } break;
			case Piece_::Cover:
			{
				if (I.S.empty() && Art.Cover >= 0) S.Picture(Art.Cover, Px(I.X), Py(I.Y), I.W * K, I.H * K, {1, 1, 1, 1}, {I.W < I.H ? (1 - I.W / I.H) / 2 : 0, I.W > I.H ? (1 - I.H / I.W) / 2 : 0}, {I.W < I.H ? (1 + I.W / I.H) / 2 : 1, I.W > I.H ? (1 + I.H / I.W) / 2 : 1}); else PaintCover(S, I.S.empty() ? Art.Title : I.S, Px(I.X), Py(I.Y), I.W * K, I.H * K);
				if (I.bDim) { Box(I.X, I.Y, I.W, I.H, 0, {0, 0, 0, .72}); break; }
				if (I.R > 0) Corner_(I.X, I.Y, I.W, I.H, I.R); break;
			}
			case Piece_::Name:
			{
				const int Most = I.Lines ? I.Lines : I.H > I.Px * 3.5 ? 2 : 1; const auto Rows = Lines(I.S, I.W, Most, I.Px, 600); const bool bSub = !I.Sub.empty() && I.H > I.Px + I.Small * 1.2; const double Lh = I.Px * 1.12, All = double(Rows.size()) * Lh + (bSub ? I.Small * 1.35 : 0); double Y = I.Y + (I.H - All) / 2 + Lh / 2; const double X = I.Align == 1 ? I.X + I.W / 2 : I.X; for (const std::string& L : Rows) { Put(L, X, Y + I.Px * .04, I.Px, 600, C.Named(I.Col), Al(I.Align)); Y += Lh; } if (bSub) Put(Cut(I.Sub, I.W, I.Small, 500), X, Y - Lh / 2 + I.Small * .72, I.Small, 500, C.Dim, Al(I.Align)); break;
			}
			case Piece_::Words: { const auto Rows = Lines(I.S, I.W, std::max(1, int(I.H / I.Px / 1.15)), I.Px, 500); for (size_t Q = 0; Q < Rows.size(); Q++) Put(Rows[Q], I.X, I.Y + I.Px * (.7 + double(Q) * 1.2), I.Px, 500, C.Dim, 0); break; }
			case Piece_::Beat: for (int Q = 0; Q < 3; Q++) { const double H = I.bOn ? 4 + 8 * std::abs(std::sin(Art.Beat * (2.1 + Q * .7) + Q * 1.9)) : 3; Box(I.X + Q * 4.2, I.Y + 6 - H, 2.8, H, 1, C.Go); } break;
			case Piece_::Dot: if (I.Rgb < 0) { for (int Q = 0; Q < 24; Q++) { const Ink A = HueInk(Q * 15 + 7, .95, .56); S.Band({Px(I.X), Py(I.Y)}, 180 + Q * 15, 180 + Q * 15 + 15.6, I.R * K * .66, I.R * K, A); } if (I.Mine >= 0) Dot(I.X, I.Y, I.R * .5, Hex(uint32_t(I.Mine))); } else Dot(I.X, I.Y, I.R, Hex(uint32_t(I.Rgb))); if (I.bOn) S.Band({Px(I.X), Py(I.Y)}, 0, 360, (I.R + 2.2) * K, (I.R + 3.8) * K, C.InkIs); break;
			case Piece_::Pane:
			{
				const double Hr = I.Y + I.H * .62; const auto Slab = [&](double Y0, double Y1, const Ink& A, const Ink& B) { S.Shade(Px(I.X), Py(Y0), I.W * K, (Y1 - Y0) * K, A, A, B, B); }; Slab(I.Y, Hr, Hex(0x26394d), Hex(0x9c7b72)); Slab(Hr, I.Y + I.H, Hex(0x20262b), Hex(0x0c0f12)); const double T = I.Y + I.H * I.At; if (I.At < .995) { const Ink G{168 / 255., 200 / 255., 222 / 255., .3}; Slab(T, I.Y + I.H, G, G); Box(I.X, T, I.W, 1.4, 0, {1, 1, 1, .75}); S.Fill({{Px(I.X + I.W * .2), Py(T)}, {Px(I.X + I.W * .42), Py(T)}, {Px(I.X + I.W * .22), Py(I.Y + I.H)}, {Px(I.X), Py(I.Y + I.H)}}, Ink{1, 1, 1, .12}); }
				Corner_(I.X, I.Y, I.W, I.H, 7); Put(I.S, I.X + I.W / 2, I.Y + I.H - 12, What.Body, 600, C.InkIs, .5); break;
			}
			case Piece_::Clip: Cutting = S.Index.size(); break;
			case Piece_::End: S.Clip(Cutting, Px(I.X), Py(I.Y), I.W * K, I.H * K); if (I.bUp) S.Shade(Px(I.X), Py(I.Y), I.W * K, 14 * K, C.Low, C.Low, C.Low.Faded(0), C.Low.Faded(0)); if (I.bDown) S.Shade(Px(I.X), Py(I.Y + I.H - 14), I.W * K, 14 * K, C.Low.Faded(0), C.Low.Faded(0), C.Low, C.Low); break;
			case Piece_::Bar: Box(I.X, I.Y + (I.H - I.H * I.K) * I.At, 2.4, I.H * I.K, 1.2, C.Rail); break;
			case Piece_::Say: { const double W = std::min(I.Max, Wide(I.S, I.Px, 600) + 26); Box(I.X - W / 2, I.Y - 14, W, 28, 14, C.InkIs); Put(Cut(I.S, W - 20, I.Px, 600), I.X, I.Y + .5, I.Px, 600, C.Dark, .5); break; }
		}
		if (Mark) { const double Q = 1.5; for (int N = 3; N > 0; N--) Rim(Mark->X + Q, Mark->Y + Q, Mark->W - 2 * Q, Mark->H - 2 * Q, std::min(11., Mark->H / 2), 1.8 + N * 2, C.Go.Faded(.16)); Rim(Mark->X + Q, Mark->Y + Q, Mark->W - 2 * Q, Mark->H - 2 * Q, std::min(11., Mark->H / 2), 1.8, C.InkIs); }
	}
}
