#include "Sheet.h"

namespace Ride
{
	struct Glyph { int Point, Corner, Ring, Points, Corners, Rings, Advance; };
#include "Glyphs.inc"
	static constexpr int Letters = 164;
	static const Glyph& Find(Face F, const std::string& S, size_t& At) // reads one letter: plain ASCII, five more signs and the letters of western Europe
	{
		const uint8_t C = uint8_t(S[At++]); int Nr = 0; if (C >= 32 && C < 127) Nr = C - 32; else if (C >= 0xC0) { uint32_t U = C & (C >= 0xE0 ? 15 : 31); while (At < S.size() && (uint8_t(S[At]) & 0xC0) == 0x80) U = U << 6 | (uint8_t(S[At++]) & 63); Nr = U == 0xB7 ? 95 : U == 0x2013 ? 96 : U == 0xB0 ? 97 : U == 0x2019 || U == 0x2018 ? 98 : U == 0x2026 ? 99 : U >= 0xC0 && U <= 0xFF ? 100 + int(U - 0xC0) : 31; }
		return Glyphs[int(F) * Letters + Nr];
	}

	uint32_t Sheet::Put(double X, double Y, const Ink& C) { const auto B = [](double V) { return uint8_t(std::lround(Clamp(V, 0, 1) * 255)); }; Corners.push_back({float(X), float(Y), B(C.R), B(C.G), B(C.B), B(C.A * Fade), .5f, .5f}); return uint32_t(Corners.size() - 1); }

	// A ring's edge half a dot in and half a dot out, from full colour to none. The outside is to the left of the way round, seen with Y downwards.
	void Sheet::Soft(const std::vector<Spot2>& P, double Grow, const Ink& C, std::vector<uint32_t>& Inner)
	{
		const size_t N = P.size(); Inner.clear(); std::vector<uint32_t> Outer;
		for (size_t K = 0; K < N; K++)
		{
			const Spot2 &A = P[(K + N - 1) % N], &B = P[K], &D = P[(K + 1) % N]; double Ax = B.X - A.X, Ay = B.Y - A.Y, Bx = D.X - B.X, By = D.Y - B.Y; const double La = std::max(1e-9, std::hypot(Ax, Ay)), Lb = std::max(1e-9, std::hypot(Bx, By)); Ax /= La; Ay /= La; Bx /= Lb; By /= Lb;
			double Nx = Ay + By, Ny = -Ax - Bx; const double L = Nx * Nx + Ny * Ny; if (L < .1) { Nx = Ay; Ny = -Ax; } else { Nx *= 2 / L; Ny *= 2 / L; } const double M = std::hypot(Nx, Ny); if (M > 2) { Nx *= 2 / M; Ny *= 2 / M; }
			Inner.push_back(Put(B.X + Nx * (Grow - Pixel / 2), B.Y + Ny * (Grow - Pixel / 2), C)); Outer.push_back(Put(B.X + Nx * (Grow + Pixel / 2), B.Y + Ny * (Grow + Pixel / 2), C.Faded(0)));
		}
		for (size_t K = 0; K < N; K++) { const size_t J = (K + 1) % N; Index.insert(Index.end(), {Inner[K], Inner[J], Outer[J], Inner[K], Outer[J], Outer[K]}); }
	}

	void Sheet::Fill(const std::vector<Spot2>& Given, const Ink& Top, const Ink& Bottom, double Y0, double Y1)
	{
		if (Given.size() < 3) return;
		double Area = 0; for (size_t K = 0; K < Given.size(); K++) { const Spot2 &A = Given[K], &B = Given[(K + 1) % Given.size()]; Area += A.X * B.Y - B.X * A.Y; }
		std::vector<Spot2> P = Given; if (Area < 0) std::reverse(P.begin(), P.end());
		const size_t From = Corners.size(); std::vector<uint32_t> In; Soft(P, 0, Top, In); for (size_t K = 2; K < In.size(); K++) Index.insert(Index.end(), {In[0], In[K - 1], In[K]});
		for (size_t K = From; K < Corners.size(); K++) { Corner& C = Corners[K]; const double T = Clamp((double(C.Y) - Y0) / (Y1 - Y0), 0, 1); const bool bEdge = C.A == 0; const auto B = [T](double U, double V) { return uint8_t(std::lround(Clamp(Mix(U, V, T), 0, 1) * 255)); }; C = {C.X, C.Y, B(Top.R, Bottom.R), B(Top.G, Bottom.G), B(Top.B, Bottom.B), bEdge ? uint8_t(0) : B(Top.A * Fade, Bottom.A * Fade), .5f, .5f}; }
	}

	void Sheet::Band(Spot2 M, double From, double To, double R0, double R1, const Ink& C, const Ink* Outer)
	{
		if (To <= From) return;
		const int N = std::max(1, int(std::ceil((To - From) / 180 * Pi * R1 / (Pixel * 7)))); const double H = Pixel / 2, R[4] = {std::max(0.0, R0 - H), R0 + (R0 > 0 ? H : 0), R1 - H, R1 + H}; const Ink& O = Outer ? *Outer : C; const Ink Cs[4] = {C.Faded(R0 > 0 ? 0 : 1), C, O, O.Faded(0)}; const uint32_t First = uint32_t(Corners.size());
		for (int K = 0; K <= N; K++) { const double A = Mix(From, To, double(K) / N) * Pi / 180; for (int E = 0; E < 4; E++) Put(M.X - std::cos(A) * R[E], M.Y - std::sin(A) * R[E], Cs[E]); }
		for (int K = 0; K < N; K++) for (int E = 0; E < 3; E++) { const uint32_t A = First + uint32_t(K * 4 + E); Index.insert(Index.end(), {A, A + 1, A + 5, A, A + 5, A + 4}); }
	}

	void Sheet::Line(const std::vector<Spot2>& P, double Width, const Ink& C, bool bClosed)
	{
		const size_t N = P.size(); if (N < 2) return;
		const double W = std::max(Width, Pixel) / 2, H = Pixel / 2, S[4] = {-W - H, -W + H, W - H, W + H}; const Ink Ci = C.Faded(std::min(1.0, Width / Pixel)); const uint32_t First = uint32_t(Corners.size());
		for (size_t K = 0; K < N; K++)
		{
			const Spot2 &B = P[K], &A = K ? P[K - 1] : bClosed ? P[N - 1] : B, &D = K + 1 < N ? P[K + 1] : bClosed ? P[0] : B; double Ax = B.X - A.X, Ay = B.Y - A.Y, Bx = D.X - B.X, By = D.Y - B.Y; const double La = std::hypot(Ax, Ay), Lb = std::hypot(Bx, By); if (La > 1e-9) { Ax /= La; Ay /= La; } if (Lb > 1e-9) { Bx /= Lb; By /= Lb; } if (La <= 1e-9) { Ax = Bx; Ay = By; } if (Lb <= 1e-9) { Bx = Ax; By = Ay; }
			double Nx = Ay + By, Ny = -Ax - Bx; const double L = Nx * Nx + Ny * Ny; if (L < .1) { Nx = Ay; Ny = -Ax; } else { Nx *= 2 / L; Ny *= 2 / L; } const double M = std::hypot(Nx, Ny); if (M > 1.8) { Nx *= 1.8 / M; Ny *= 1.8 / M; } for (int E = 0; E < 4; E++) Put(B.X + Nx * S[E], B.Y + Ny * S[E], E == 0 || E == 3 ? Ci.Faded(0) : Ci);
		}
		for (size_t K = 0; K + (bClosed ? 0 : 1) < N; K++) for (uint32_t E = 0; E < 3; E++) { const uint32_t A = First + uint32_t(K) * 4 + E, B = First + uint32_t((K + 1) % N) * 4 + E; Index.insert(Index.end(), {A, A + 1, B + 1, A, B + 1, B}); }
	}

	void Sheet::Box(double X, double Y, double W, double H, const Ink& C, double Round, double Slant)
	{
		const Spot2 Q[4] = {{X + Slant, Y}, {X + W + Slant, Y}, {X + W, Y + H}, {X, Y + H}}; std::vector<Spot2> P; if (Round <= 0) { Fill({Q[0], Q[1], Q[2], Q[3]}, C); return; }
		for (int K = 0; K < 4; K++) { const Spot2 &A = Q[(K + 3) % 4], &B = Q[K], &D = Q[(K + 1) % 4]; const double La = std::hypot(A.X - B.X, A.Y - B.Y), Lb = std::hypot(D.X - B.X, D.Y - B.Y); const Spot2 U{B.X + (A.X - B.X) / La * Round, B.Y + (A.Y - B.Y) / La * Round}, V{B.X + (D.X - B.X) / Lb * Round, B.Y + (D.Y - B.Y) / Lb * Round}; for (int E = 0; E <= 5; E++) { const double T = E / 5.; P.push_back({Mix(Mix(U.X, B.X, T), Mix(B.X, V.X, T), T), Mix(Mix(U.Y, B.Y, T), Mix(B.Y, V.Y, T), T)}); } }
		Fill(P, C);
	}

	double Sheet::Width(Face F, double Size, const std::string& S, double Stretch, double Apart) { double W = 0; for (size_t K = 0; K < S.size();) W += Find(F, S, K).Advance * Stretch / 1000 + Apart; return S.empty() ? 0 : (W - Apart) * Size; }

	static int Widest(Face F) { static std::array<int, 16> Of{}; int& Is = Of[size_t(F) % Of.size()]; if (!Is) for (char C = '0'; C <= '9'; C++) { size_t K = 0; Is = std::max(Is, Find(F, std::string(1, C), K).Advance); } return Is; }
	double Sheet::LongOf(Face F, double Size, const std::string& S, double Stretch, double Apart) const { double W = Width(F, Size, S, Stretch, Apart); if (bEven) for (size_t K = 0; K < S.size(); K++) if (S[K] >= '0' && S[K] <= '9') { size_t At = K; W += (Widest(F) - Find(F, S, At).Advance) * Stretch / 1000 * Size; } return W; }

	void Sheet::Shape(int Nr, double X, double Y, double Size, const Ink& C, double Stretch, double Heavy, double Sk)
	{
		const Glyph& G = Glyphs[Nr]; const double U = Size / 1000; std::vector<Spot2> P; std::vector<uint32_t> In, All; int Pt = G.Point;
		for (int R = 0; R < G.Rings; R++) { P.clear(); for (int E = 0; E < GlyphRings[G.Ring + R]; E++, Pt++) { const double Gx = GlyphPoints[Pt * 2] * U * Stretch, Gy = GlyphPoints[Pt * 2 + 1] * U; P.push_back({X + Gx + Gy * Sk, Y - Gy}); } Soft(P, Heavy / 2, C, In); All.insert(All.end(), In.begin(), In.end()); }
		for (int E = 0; E < G.Corners; E++) Index.push_back(All[GlyphCorners[G.Corner + E]]);
	}
	double Sheet::Text(Face F, double X, double Y, double Size, const std::string& S, const Ink& C, double Align, double Stretch, double Heavy, double Lean, double Apart)
	{
		const int Most = bEven ? Widest(F) : 0; const double All = LongOf(F, Size, S, Stretch, Apart); double At = X - All * Align; for (size_t K = 0; K < S.size();) { const bool bFigure = Most && S[K] >= '0' && S[K] <= '9'; const Glyph& G = Find(F, S, K); const double Is = bFigure ? Most : G.Advance; Shape(int(&G - Glyphs), At + (Is - G.Advance) / 2 * Stretch / 1000 * Size, Y, Size, C, Stretch, Heavy, std::tan(Lean * Pi / 180)); At += (Is * Stretch / 1000 + Apart) * Size; }
		return All;
	}

	void Sheet::Shade(double X, double Y, double W, double H, const Ink& A, const Ink& B, const Ink& C, const Ink& D)
	{
		if (const double Bend = std::max({std::abs(A.R + D.R - B.R - C.R), std::abs(A.G + D.G - B.G - C.G), std::abs(A.B + D.B - B.B - C.B), std::abs(A.A + D.A - B.A - C.A)}); Bend > .02 && W > 40 && H > 40) // two triangles would show a crease: a grid instead
		{
			constexpr int N = 12; const uint32_t First = uint32_t(Corners.size()); for (int J = 0; J <= N; J++) for (int I = 0; I <= N; I++) { const double U = double(I) / N, V = double(J) / N; const auto At = [&](double Ink::*K) { return (A.*K * (1 - U) + B.*K * U) * (1 - V) + (C.*K * (1 - U) + D.*K * U) * V; }; Put(X + W * U, Y + H * V, {At(&Ink::R), At(&Ink::G), At(&Ink::B), At(&Ink::A)}); }
			for (uint32_t J = 0; J < N; J++) for (uint32_t I = 0; I < N; I++) { const uint32_t K = First + J * (N + 1) + I; Index.insert(Index.end(), {K, K + 1, K + N + 2, K, K + N + 2, K + N + 1}); }
			return;
		}
		const uint32_t K = Put(X, Y, A); Put(X + W, Y, B); Put(X + W, Y + H, D); Put(X, Y + H, C); Index.insert(Index.end(), {K, K + 1, K + 2, K, K + 2, K + 3});
	}
	// Whatever was drawn from corner `From` on, kept inside an upright rectangle: each triangle is cut at its four sides, colours and all.
	void Sheet::Clip(size_t From, double X, double Y, double W, double H)
	{
		struct Point { double V[8]; }; const std::vector<uint32_t> Old(Index.begin() + ptrdiff_t(From), Index.end()); Index.resize(From); const double Edge[4] = {X, X + W, Y, Y + H};
		for (size_t K = 0; K + 2 < Old.size(); K += 3)
		{
			std::vector<Point> P; int Out = 0; for (int E = 0; E < 3; E++) { const Corner& C = Corners[Old[K + size_t(E)]]; P.push_back({{double(C.X), double(C.Y), double(C.R), double(C.G), double(C.B), double(C.A), double(C.U), double(C.V)}}); Out += double(C.X) < X || double(C.X) > X + W || double(C.Y) < Y || double(C.Y) > Y + H; } if (!Out) { Index.insert(Index.end(), {Old[K], Old[K + 1], Old[K + 2]}); continue; }
			for (int S = 0; S < 4 && !P.empty(); S++) { std::vector<Point> Q; const int Ax = S / 2; const double Sign = S % 2 ? -1 : 1; for (size_t E = 0; E < P.size(); E++) { const Point &A = P[E], &B = P[(E + 1) % P.size()]; const double Da = (A.V[Ax] - Edge[S]) * Sign, Db = (B.V[Ax] - Edge[S]) * Sign; if (Da >= 0) Q.push_back(A); if ((Da >= 0) != (Db >= 0)) { Point C; const double T = Da / (Da - Db); for (int N = 0; N < 8; N++) C.V[N] = Mix(A.V[N], B.V[N], T); Q.push_back(C); } } P = std::move(Q); }
			const auto First = uint32_t(Corners.size()); for (const Point& C : P) { const auto B = [&C](int N) { return uint8_t(std::lround(C.V[N])); }; Corners.push_back({float(C.V[0]), float(C.V[1]), B(2), B(3), B(4), B(5), float(C.V[6]), float(C.V[7])}); } for (uint32_t E = 2; E < P.size(); E++) Index.insert(Index.end(), {First, First + E - 1, First + E});
		}
	}
	void Sheet::Finish() { if (Runs.empty() ? !Index.empty() : Runs.back().End < Index.size()) Runs.push_back({-1, uint32_t(Index.size())}); }
	void Sheet::Picture(int Nr, double X, double Y, double W, double H, const Ink& C, Spot2 From, Spot2 To)
	{
		Finish(); const uint32_t K = uint32_t(Corners.size()); Shade(X, Y, W, H, C, C, C, C); const double U[4] = {From.X, To.X, To.X, From.X}, V[4] = {From.Y, From.Y, To.Y, To.Y}; for (uint32_t E = 0; E < 4; E++) { Corners[K + E].U = float(U[E]); Corners[K + E].V = float(V[E]); } Runs.push_back({Nr, uint32_t(Index.size())});
	}
}
