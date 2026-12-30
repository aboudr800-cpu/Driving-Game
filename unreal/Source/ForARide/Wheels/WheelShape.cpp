#include "Wheels/WheelShape.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <set>

namespace Ride
{
	static constexpr double Bore = .070, Edge = .2625, SeatR = .254, Tau = 6.283185307179586;
	static double Hold(double X, double A, double B) { return std::max(A, std::min(B, X)); }
	static double Mix(double A, double B, double T) { return A + (B - A) * T; }
	static double Soft(double A, double B, double X) { const double T = Hold((X - A) / (B - A), 0, 1); return T * T * (3 - 2 * T); }
	static double Grow(double D) { return (Edge + D - Bore) / (Edge - Bore); }
	static double Sized(double R, double D) { const double A = Bore + (R - Bore) * Grow(D); if (R <= Bore) return R; if (R <= .245) return A; return A + (R + D - A) * std::min(1., (R - .245) / .005); }

	const std::vector<TireKind>& TireKinds() { static const std::vector<TireKind> L = {
#define FIT_TIRES
#include "Fit.inc"
#undef FIT_TIRES
	}; return L; }
	// The slick: bald, a square shoulder that gives, a wall as tall as the rim lets it be. Its pictures are tools/unreal/pictures/slick_*.webp.
	const TireKind& ShapeOf(Tire Kind) { static const TireKind Slick{"slick", "HOLESHOT", {4., 15., 2.2, .55, 13.}, 290., 24., 64, 8, {{0., 0.}, {290., 0.}}, {}, {}, {.4, .1}, 130., {{4., 13., 1.8, 3.}, {117., 124., .9, 2.}}, {{13., 21.}, {100., 106.}}, {.855, 24., 9.}, 0xe6e3d8}; return Kind == Tire::Slick ? Slick : TireKinds()[size_t(Kind)]; }
	void Linear(int Color, float Out[3]) { for (int K = 0; K < 3; K++) { const double C = ((Color >> (16 - K * 8)) & 255) / 255.; Out[K] = float(C <= .04045 ? C / 12.92 : std::pow((C + .055) / 1.055, 2.4)); } }

	// ---- Reading the files.
	struct Reader { const uint8_t* D; size_t Left; bool bOk = true; template <class T> T One() { T V{}; Many(&V, 1); return V; } template <class T> void Many(T* To, size_t N) { const size_t B = N * sizeof(T); if (B > Left) { bOk = false; return; } std::memcpy(To, D, B); D += B; Left -= B; } };
	struct RawPart { std::vector<std::array<float, 6>> At; std::vector<uint16_t> Mark; std::vector<int32_t> Faces; };
	static bool ReadPart(Reader& F, RawPart& O)
	{
		const size_t N = size_t(F.One<double>()); double Lo[3], Size[3]; F.Many(Lo, 3); F.Many(Size, 3); if (!F.bOk || N > F.Left / 12) return false; std::vector<uint16_t> P(N * 4); std::vector<int16_t> Q(N * 2); F.Many(P.data(), P.size()); F.Many(Q.data(), Q.size()); O.At.resize(N); O.Mark.resize(N);
		for (size_t I = 0; I < N; I++)
		{
			for (size_t K = 0; K < 3; K++) O.At[I][K] = float(Lo[K] + P[I * 4 + K] / 65535. * Size[K]);
			O.Mark[I] = P[I * 4 + 3];
			double X = Q[I * 2] / 32767., Y = Q[I * 2 + 1] / 32767.; const double Z = 1 - std::abs(X) - std::abs(Y); if (Z < 0) { const double A = X; X = (1 - std::abs(Y)) * (A < 0 ? -1 : 1); Y = (1 - std::abs(A)) * (Y < 0 ? -1 : 1); } const double L = 1 / std::sqrt(X * X + Y * Y + Z * Z); O.At[I][3] = float(X * L); O.At[I][4] = float(Y * L); O.At[I][5] = float(Z * L);
		}
		const int32_t T = F.One<int32_t>(); if (!F.bOk || T < 0 || size_t(T) > F.Left / 12) return false; O.Faces.resize(size_t(T) * 3); F.Many(O.Faces.data(), O.Faces.size()); for (int32_t V : O.Faces) if (V < 0 || size_t(V) >= N) return false; return F.bOk;
	}

	bool RimFace::Read(const uint8_t* Data, size_t Size)
	{
		Reader F{Data, Size}; char M[4]; F.Many(M, 4); if (!F.bOk || std::memcmp(M, "RRIM", 4)) return false; double H[14]; F.Many(H, 14); Depth = H[0]; P = H[1]; R0 = H[2]; R1 = H[3]; bMulti = H[4] != 0; bLock = H[5] != 0; bSwept = H[6] != 0; Bolts = int(H[7]); BoltsAt = H[8]; Clamps = int(H[9]); ClampAt = H[10]; ValveR = H[11]; ValveDeg = H[12]; Inset = H[13];
		const size_t N = size_t(F.One<double>()); BackFrom = F.One<double>(); BackStep = F.One<double>(); if (!F.bOk || N < 2 || N > 999) return false; Back.resize(N); F.Many(Back.data(), N); RawPart A; if (!ReadPart(F, A)) return false; At = std::move(A.At); Faces = std::move(A.Faces); Is.resize(At.size());
		for (size_t I = 0; I < At.size(); I++) // what never changes about each point of the face
		{
			const double X = At[I][0], Y = At[I][1], Q = std::hypot(X, Y), T = Hold((Q - R0) / (R1 - R0), 0, 1), W = std::pow(1 - T, P), Under = -Depth * W - At[I][2];
			Is[I] = {float(Q), float(Q > 1e-9 ? X / Q : 1), float(Q > 1e-9 ? Y / Q : 0), float(W), float(T > 0 && T < 1 ? -P * std::pow(std::max(1 - T, 1e-4), P - 1) / (R1 - R0) : 0), float(Under), float(1 - .62 * Soft(.001, .034, Under) - .25 * Soft(.2, -.6, At[I][5]))};
		}
		Valve = Gap(); return true;
	}

	// The middle of the widest gap between the spokes near the outer edge, for the valve; the one nearest to where a hand would look for it.
	double RimFace::Gap() const
	{
		constexpr double Want = -1.9; if (ValveR != 0) return Tau / 4 - ValveDeg * Tau / 360; constexpr int N = 360; std::array<bool, N> Full{}; const double A0 = bMulti ? .190 : .218, A1 = bMulti ? .204 : .234;
		for (size_t I = 0; I < Faces.size(); I += 3)
		{
			bool bHit = false; double A[3]; for (size_t K = 0; K < 3; K++) { const size_t V = size_t(Faces[I + K]); bHit = bHit || (double(Is[V][0]) > A0 && double(Is[V][0]) < A1 && double(Is[V][5]) < .012); A[K] = std::atan2(double(At[V][1]), double(At[V][0])); }
			if (bHit) for (size_t K = 0; K < 3; K++) { const double B = A[K]; double T = A[(K + 1) % 3] - B; T -= Tau * std::floor(T / Tau + .5); const int M = int(std::ceil(std::abs(T) / Tau * N)) + 1; for (int Q = 0; Q <= M; Q++) Full[size_t(std::floor(std::fmod((B + T * Q / M) / Tau + 2, 1) * N))] = true; }
		}
		std::vector<std::array<double, 2>> G; for (int I = 0; I < N; I++) if (!Full[size_t(I)] && Full[size_t((I + N - 1) % N)]) { int M = 0; while (M < N && !Full[size_t((I + M) % N)]) M++; G.push_back({(I + M / 2.) / N * Tau, double(M)}); }
		if (G.empty()) return Want;
		double Wide = 0; for (const auto& Q : G) Wide = std::max(Wide, Q[1]); double Best = 1e9, Is_ = Want; for (const auto& Q : G) { const double T = Q[0] - Want, Off = std::abs(T - Tau * std::floor(T / Tau + .5)); if (Q[1] > Wide * .8 && Off < Best) { Best = Off; Is_ = Q[0]; } } return Is_;
	}

	// The hub ends up ToDepth below the outer end of the spokes, the tire's seat D further out than on a 20 inch rim, the front of the face at FaceZ. Slopes follow exactly.
	void RimFace::Bend(double ToDepth, double D, double FaceZ, WheelPiece& Out) const
	{
		const double K = Grow(D), Dz = Depth - ToDepth; Out.Points.resize(At.size()); Out.Corners = Faces;
		for (size_t I = 0; I < At.size(); I++)
		{
			const double Q = double(Is[I][0]), C = double(Is[I][1]), S = double(Is[I][2]), R = Q > Bore ? Bore + (Q - Bore) * K : Q, A = Q > Bore ? K : 1, B = Q > Bore ? R / Q : 1, X = double(At[I][3]), Y = double(At[I][4]), Z = double(At[I][5]), Nr = (X * C + Y * S - Dz * double(Is[I][4]) * Z) / A, Nt = (Y * C - X * S) / B, L = 1 / std::sqrt(Nr * Nr + Nt * Nt + Z * Z);
			WheelPoint& P_ = Out.Points[I]; P_ = {}; P_.X = float(C * R); P_.Y = float(S * R); P_.Z = float(double(At[I][2]) + Dz * double(Is[I][3]) + FaceZ); P_.Nx = float((Nr * C - Nt * S) * L); P_.Ny = float((Nr * S + Nt * C) * L); P_.Nz = float(Z * L); P_.Cut = Is[I][5] * 1000; P_.Light = Is[I][6];
		}
	}
	double RimFace::BackAt(double R, double ToDepth) const { const double X = Hold((R - BackFrom) / BackStep, 0, double(Back.size() - 1)); const size_t I = std::min(Back.size() - 2, size_t(std::floor(X))); return Back[I] + (Back[I + 1] - Back[I]) * (X - double(I)) + (Depth - ToDepth) * std::pow(1 - Hold((R - R0) / (R1 - R0), 0, 1), P); }

	// ---- The lathe.
	struct Look { double C[3], M, R, L; }; // colour, metal, rough, lacquer
	static constexpr Look Steel{{.42, .43, .45}, 1, .26, 0}, Dark{{.018, .018, .02}, .55, .5, 0}, HatLook{{.030, .031, .034}, .85, .42, 0}, Black{{.004, .004, .004}, 0, .95, 0}, Picked{{-1, 0, 0}, 0, 0, 0};
	struct Knot { double R, Z, Q; }; struct Turned { double R, Z, Nr, Nz, Light = -1; };

	// An outline to be turned: points with the radius of their rounding. Metal lies to the right of the way it is drawn.
	static std::vector<Turned> Rounded(const std::vector<Knot>& P, int Seg = 4)
	{
		std::vector<Turned> O; const size_t N = P.size(); struct Way { double X, Z, L; }; std::vector<Way> W; for (size_t I = 0; I + 1 < N; I++) { const double X = P[I + 1].R - P[I].R, Z = P[I + 1].Z - P[I].Z; double L = std::hypot(X, Z); if (L == 0) L = 1e-9; W.push_back({X / L, Z / L, L}); }
		O.push_back({P[0].R, P[0].Z, W[0].Z, -W[0].X});
		for (size_t I = 1; I + 1 < N; I++)
		{
			const auto [R, Z, Q] = P[I]; const Way A = W[I - 1], B = W[I]; const double Ax = A.Z, Ay = -A.X; if (Q == 0) { O.push_back({R, Z, Ax, Ay}); O.push_back({R, Z, B.Z, -B.X}); continue; }
			const double Turn = std::atan2(A.X * B.Z - A.Z * B.X, A.X * B.X + A.Z * B.Z), H = std::tan(std::min(1.5, std::abs(Turn) / 2)), C = std::min({Q * H, A.L * .49, B.L * .49}), Rr = H > 1e-4 ? C / H : 0, Side = Turn > 0 ? 1 : -1, Ox = R - A.X * C - Ax * Side * Rr, Oz = Z - A.Z * C - Ay * Side * Rr;
			for (int K = 0; K <= Seg; K++) { const double T = Turn * K / Seg, Co = std::cos(T), S = std::sin(T), X = Ax * Co - Ay * S, Y = Ax * S + Ay * Co; O.push_back({Ox + X * Side * Rr, Oz + Y * Side * Rr, X, Y}); }
		}
		O.push_back({P[N - 1].R, P[N - 1].Z, W[N - 2].Z, -W[N - 2].X}); return O;
	}

	struct Set { double X = 0, Y = 0, Z = 0, A = 0, K = 1, Light = 1; Look L = Steel; };
	static WheelPoint Point(double X, double Y, double Z, double Nx, double Ny, double Nz, double Light, const Look& L) { WheelPoint P; P.X = float(X); P.Y = float(Y); P.Z = float(Z); P.Nx = float(Nx); P.Ny = float(Ny); P.Nz = float(Nz); P.Light = float(Light); for (int K = 0; K < 3; K++) P.Tint[K] = float(L.C[K]); P.Metal = float(L.M); P.Rough = float(L.R); P.Coat = float(L.L); return P; }
	static void Spin(WheelPiece& H, const std::vector<Turned>& P, int Seg, const Set& S = {})
	{
		const int32_t M = int32_t(P.size()), At = int32_t(H.Points.size()); for (int I = 0; I < Seg; I++) { const double C = std::cos(double(I) / Seg * Tau), N = std::sin(double(I) / Seg * Tau); for (const Turned& Q : P) H.Points.push_back(Point(S.X + Q.R * C * S.K, S.Y + Q.R * N * S.K, S.Z + Q.Z, Q.Nr * C, Q.Nr * N, Q.Nz, Q.Light >= 0 ? Q.Light : S.Light, S.L)); }
		for (int32_t I = 0; I < Seg; I++) { const int32_t A = At + I * M, B = At + (I + 1) % Seg * M; for (int32_t J = 0; J + 1 < M; J++) H.Corners.insert(H.Corners.end(), {A + J, B + J, A + J + 1, B + J, B + J + 1, A + J + 1}); }
	}
	static void Put(WheelPiece& H, const WheelPiece& O, const Set& S) // sets down a finished piece: turned by A about its own axis, then moved
	{
		const double C = std::cos(S.A), N = std::sin(S.A); const int32_t At = int32_t(H.Points.size()); for (const WheelPoint& P : O.Points) { const double X = double(P.X), Y = double(P.Y), U = double(P.Nx), W = double(P.Ny); H.Points.push_back(Point(S.X + (X * C - Y * N) * S.K, S.Y + (X * N + Y * C) * S.K, S.Z + double(P.Z), U * C - W * N, U * N + W * C, double(P.Nz), S.Light * double(P.Light), S.L)); }
		for (int32_t V : O.Corners) H.Corners.push_back(V + At);
	}
	using Flat = std::vector<std::array<double, 2>>;
	static void Prism(WheelPiece& H, const Flat& P, double Z0, double Z1, double Light, const Look& L, bool bTop) // a block with flat sides, its outline drawn left round
	{
		const size_t M = P.size(); const auto Add = [&](double X, double Y, double Z, double A, double B, double C) { H.Points.push_back(Point(X, Y, Z, A, B, C, Light, L)); return int32_t(H.Points.size() - 1); };
		for (size_t I = 0; I < M; I++) { const auto &A = P[I], &B = P[(I + 1) % M]; const double Dx = B[0] - A[0], Dy = B[1] - A[1]; double Q = std::hypot(Dx, Dy); if (Q == 0) Q = 1; const int32_t V = Add(A[0], A[1], Z0, Dy / Q, -Dx / Q, 0); Add(B[0], B[1], Z0, Dy / Q, -Dx / Q, 0); Add(B[0], B[1], Z1, Dy / Q, -Dx / Q, 0); Add(A[0], A[1], Z1, Dy / Q, -Dx / Q, 0); H.Corners.insert(H.Corners.end(), {V, V + 1, V + 2, V, V + 2, V + 3}); }
		if (bTop) { const int32_t At = int32_t(H.Points.size()); for (const auto& A : P) Add(A[0], A[1], Z1, 0, 0, 1); for (int32_t I = 1; I + 1 < int32_t(M); I++) H.Corners.insert(H.Corners.end(), {At, At + I, At + I + 1}); }
	}

	// The outer part of the rim, from the tire's seat over the flange and down to the face; then the barrel behind it, with its well, to the inner flange.
	static void Drum(double Zl, double Zo, double Back, double D, double Seat, bool bMulti, int Seg, std::vector<Turned>& Lip, std::vector<Turned>& Barrel)
	{
		Seat = std::min(Seat, Zl - .0045); const double Dish = Zl - Zo, Zi = -Zl, Step = std::min(.016, Dish * .30); std::vector<Knot> L = {{.2548, Seat - .018, 0}, {.2562, Seat - .0062, .004}, {.2620, Seat - .0024, .002}, {.2674, Seat, .0016}, {.2675, Zl - .0016, .0016}, {.2650, Zl, .0014}, {.2555, Zl - .0004, .0024}};
		if (bMulti) for (const Knot& K : std::initializer_list<Knot>{{.2492, Zl - .0060, .0060}, {.2462, Zl - .0105 - Step * .25, .0040}, {.2446, Zl - .0120 - Step, .0030}, {.2408, Zl - .0145 - Step, .0030}, {.2388, std::max(Zo + .0060, Zl - .0160 - Step - .15 * Dish), .0060}, {.2368, Zo + .0032, .0036}, {.2264, Zo + .0026, .0012}, {.2250, Zo - .0010, .0008}, {.2246, Zo - .0185, 0}}) L.push_back(K);
		else for (const Knot& K : std::initializer_list<Knot>{{.2492, Zl - .0052, .0050}, {.2466, Zl - .0100, .0060}, {.2452, Zl - .0100 - std::max(0., Dish - .0100) * .5, .0060}, {.2447, Zo + .0004, .0002}, {.2444, std::min(Zo - .004, Back + .0050), 0}}) L.push_back(K);
		const double From = L.back().Z, K = std::min(1., std::max(.35, (From - (Zi + .034)) / .118)), R = L.back().R; std::vector<Knot> I = bMulti ? std::vector<Knot>{{R, From, 0}, {.2246, From - .008 * K, .004}, {.2240, From - .062 * K, .010}} : std::vector<Knot>{{R, From, 0}, {.2436, From - .010 * K, .005}, {.2246, From - .034 * K, .010}, {.2240, From - .076 * K, .010}};
		for (const Knot& Q : std::initializer_list<Knot>{{.2440, From - .108 * K, .012}, {.2452, Zi + .0230, .008}, {.2490, Zi + .0040, .004}, {.2600, Zi, .002}, {.2672, Zi + .0010, .002}, {.2674, -Seat, .0016}, {.2620, .0024 - Seat, .002}, {.2562, .0062 - Seat, .004}, {.2548, .018 - Seat, 0}}) I.push_back(Q);
		const double Deep = std::max(.02, From - Zi); for (auto* V : {&L, &I}) for (Knot& Q : *V) Q.R = Sized(Q.R, D); Lip = Rounded(L, Seg); Barrel = Rounded(I, Seg);
		for (auto* V : {&Lip, &Barrel}) for (Turned& Q : *V) Q.Light = Q.Z > Zo ? 1 - .45 * std::min(1., (Zl - Q.Z) / .11) * (Q.Nr < -.2 ? 1 : .4) : std::max(.16, .62 - .40 * (Zo - Q.Z) / Deep);
	}

	// ---- Small parts, each made once.
	static Flat Hexagon(double R) { Flat P; for (int I = 0; I < 6; I++) P.push_back({R * std::cos(I / 6. * Tau), R * std::sin(I / 6. * Tau)}); return P; }
	static const WheelPiece& Bolt() { static const WheelPiece P = [] { WheelPiece H; Spin(H, Rounded({{.0067, 0, 0}, {.0067, .0010, .0004}, {.0051, .0012, .0002}, {.0050, .0042, .0007}, {.0028, .0046, .0003}, {.0025, .0022, .0001}, {0, .0022, 0}}, 1), 12); return H; }(); return P; }
	static const WheelPiece& Lug() { static const WheelPiece P = [] { WheelPiece H; Spin(H, Rounded({{.0118, -.002, 0}, {.0116, .0004, .0006}, {.0092, .0030, .0004}, {.0092, .0040, 0}}, 2), 24); Prism(H, Hexagon(.0096), .003, .0136, 1, Steel, false); Spin(H, Rounded({{.0099, .0130, 0}, {.0090, .0146, .0012}, {.0060, .0154, .0004}, {.0055, .0100, .0004}, {0, .0100, 0}}, 2), 24); return H; }(); return P; }
	static const WheelPiece& Cap(bool bFlip) // its mark the other way round for the right side of a car, where everything is mirrored
	{
		static const auto Make = [](bool bF) { WheelPiece H; Spin(H, Rounded({{.0301, -.006, 0}, {.0296, .0026, .0012}, {.0268, .0034, .0006}, {.0254, .0020, .0005}, {.0238, .0020, .0004}, {0, .0031, 0}}, 3), 64); for (int Q = -1; Q < 2; Q++) { const double W = .0021, L = .0076 - std::abs(Q) * .0022, X = Q * .0066, K = bF ? -.42 : .42; Prism(H, {{X - W - L * K, -L}, {X + W - L * K, -L}, {X + W + L * K, L}, {X - W + L * K, L}}, .002, .0040, 1, Steel, true); } return H; };
		static const WheelPiece Plain = Make(false), Flipped = Make(true); return bFlip ? Flipped : Plain;
	}
	static const WheelPiece& LockNut() // the single nut of a racing car: a collar, eight round lugs for the gun to grip, and a locking pin inside
	{
		static const WheelPiece P = [] {
			WheelPiece H; const auto O = Rounded({{.0405, -.010, 0}, {.0405, .0052, .0022}, {.0385, .0072, .0016}, {.0352, .0078, .0016}, {.0344, .0226, .0032}, {.0298, .0246, .0022}, {.0276, .0228, .0014}, {.0268, .0150, .0016}, {.0186, .0146, .0014}, {.0176, .0190, .0018}, {0, .0198, 0}}, 4); Spin(H, O, 192); const size_t M = O.size(); const double E = std::tanh(2.4);
			for (size_t I = 0; I < 192; I++) for (size_t J = 0; J < M; J++) { WheelPoint& V = H.Points[I * M + J]; const double L = .5 + .5 * std::tanh(2.4 * std::cos(double(I) / 192 * Tau * 8)) / E, K = 1 - .105 * (1 - L) * Soft(.0070, .0098, O[J].Z) * Soft(.0268, .0300, O[J].R); V.X = float(double(V.X) * K); V.Y = float(double(V.Y) * K); }
			std::vector<std::array<double, 3>> Sum(H.Points.size()); for (size_t T = 0; T < H.Corners.size(); T += 3) { const WheelPoint &A = H.Points[size_t(H.Corners[T])], &B = H.Points[size_t(H.Corners[T + 1])], &C = H.Points[size_t(H.Corners[T + 2])]; const double Ux = double(B.X) - double(A.X), Uy = double(B.Y) - double(A.Y), Uz = double(B.Z) - double(A.Z), Vx = double(C.X) - double(A.X), Vy = double(C.Y) - double(A.Y), Vz = double(C.Z) - double(A.Z), N[3] = {Uy * Vz - Uz * Vy, Uz * Vx - Ux * Vz, Ux * Vy - Uy * Vx}; for (size_t K = 0; K < 3; K++) for (size_t Q = 0; Q < 3; Q++) Sum[size_t(H.Corners[T + K])][Q] += N[Q]; }
			for (size_t I = 0; I < Sum.size(); I++) { const double L = std::hypot(Sum[I][0], Sum[I][1], Sum[I][2]); if (L > 1e-16) { H.Points[I].Nx = float(Sum[I][0] / L); H.Points[I].Ny = float(Sum[I][1] / L); H.Points[I].Nz = float(Sum[I][2] / L); } } return H; }();
		return P;
	}
	static const WheelPiece& ValveStem() { static const WheelPiece P = [] { WheelPiece H; Spin(H, Rounded({{.0058, -.002, 0}, {.0056, .0030, .0010}, {.0040, .0046, .0010}, {.0036, .0180, .0004}}, 2), 14); Spin(H, Rounded({{.0040, .0170, 0}, {.0044, .0180, .0004}, {.0042, .0270, .0010}, {0, .0280, 0}}, 2), 14); return H; }(); return P; }

	WheelFinishes FinishesOf(int Style, const WheelLook& L)
	{
		const auto& F = RimFinishes(); const RimStyle& S = RimStyles()[size_t(Style)]; const auto Named = [&](const char* Id) { for (size_t K = 0; K < F.size(); K++) if (F[K].Id == Id) return int(K); return 0; }; WheelFinishes O; O.Face = L.Face >= 0 ? L.Face : S.Finish; const int Pocket = F[size_t(O.Face)].Pocket;
		O.Barrel = L.Barrel >= 0 ? L.Barrel : Pocket >= 0 ? Pocket : S.bClosed ? Named("satin-black") : O.Face; O.Lip = L.Lip >= 0 ? L.Lip : S.bMulti ? Named("polished") : Pocket >= 0 ? -2 : O.Face; O.Bolts = L.Bolts >= 0 ? L.Bolts : -2; return O;
	}

	// ---- The tire.
	std::string TireSize(Tire Kind, double R, double RimR, double Width)
	{
		const auto Rn = [](double X) { return int(std::floor(X + .5)); }; const int W = std::max(145, Rn((Width * 1000 - 5) / 10) * 10 + 5), Rim = Rn(RimR * 2 / .0254), Aspect = std::max(20, Rn((R - RimR) * 1000 / W * 20) * 5); char T[64];
		if (Kind == Tire::Track) { std::snprintf(T, sizeof T, "%d/%d-%d", Rn(W / 10.) * 10, Rn(R * 200) * 10, Rim); return T; } if (Kind == Tire::Slick) { std::snprintf(T, sizeof T, "%.1f/%.1f-%d", R * 2 / .0254, Rn(Width / .0254 * 2) / 2., Rim); return T; } if (Kind == Tire::Drag) { const double Half = Rn(Width / .0254 * 2) / 2.; std::snprintf(T, sizeof T, Half == std::floor(Half) ? "%d/%d ZR%d %.1fx%.0f" : "%d/%d ZR%d %.1fx%.1f", W, Aspect, Rim, R * 2 / .0254, Half); return T; }
		std::snprintf(T, sizeof T, "%d/%d ZR%d (%dY) XL", W, Aspect, Rim, Rn(137.548 * std::log10(W) + 76.014 * std::log10(Aspect) + 61.13 * std::log10(Rim) - 430.631)); return T;
	}

	static constexpr int Fine = 220; struct Outline { std::array<double, Fine + 1> Z, R, S; double Border, Total; }; // half of it, from where the rubber leaves the rim to the middle of the tread
	static double SmoothStep(double A, double B, double X) { return Soft(A, B, X); }
	static Outline TireOutline(const TireKind& K, double R, double RimR, double Width, double RimWidth, double St)
	{
		const auto [Lean_, Round_, Crown_, Belly, DropT] = K.Shape; Outline O; const double W = Width / 2, WallH = R - RimR - .0118, Small = std::min(1., WallH / .06), Rnd = Round_ / 1000 * (1 + .9 * St) * Small, Zf = RimWidth / 2 - .0006, Rf = RimR + .0118, Full = SmoothStep(-.012, .007, W - Zf) * (1 - .55 * St);
		const double Lean = Lean_ / 1000 * (1 + 1.1 * St) * Mix(1, 1.15, 1 - Small), Zc = std::max(.05, W - Lean), Rc = R - Crown_ / 1000, Ry = Rc - Rf, Zm = Mix(Zf + (Zc - Zf) * Belly + .0035, W, Full), Rm = Rf + Ry * (Belly + .03 * Full), Slope = (Zc - Zf) / Ry;
		double Ax = Zm - Zc, Ay = Rm - Rc; const double Q = std::hypot(Ax, Ay); Ax /= Q; Ay /= Q; const double Rr = std::min(Rnd, Q * .72), Sx = Zc + Ax * Rr, Sy = Rc + Ay * Rr, Ez = Zc - Rr * 1.1; const auto Crown = [&](double Z) { return R - Crown_ / 1000 * std::pow(std::abs(Z / Zc), 2.6); }; const double Er = Crown(Ez), Es = 2.6 * Crown_ / 1000 / Zc * std::pow(Ez / Zc, 1.6);
		size_t N = 0; const auto Curve = [&](double X0, double Y0, double Tx0, double Ty0, double X1, double Y1, double Tx1, double Ty1, int M) { for (int I = 0; I < M; I++) { const double T = double(I) / M, T2 = T * T, T3 = T2 * T, A = 2 * T3 - 3 * T2 + 1, B = T3 - 2 * T2 + T, C = 3 * T2 - 2 * T3, E = T3 - T2; O.Z[N] = X0 * A + Tx0 * B + X1 * C + Tx1 * E; O.R[N++] = Y0 * A + Ty0 * B + Y1 * C + Ty1 * E; } };
		const double H1 = Rm - Rf, H2 = std::hypot(Sx - Zm, Sy - Rm), T0 = Mix(Slope * H1, std::max(.9 * H1, 2.2 * (Zm - Zf)), Full), Tm = Slope * (1 - Full), C2 = Rr * 1.72; Curve(Zf, Rf, T0, H1 * Mix(1, .9, Full), Zm, Rm, Tm * H1, H1, 60); Curve(Zm, Rm, Tm * H2, H2, Sx, Sy, -Ax * H2, -Ay * H2, 40); Curve(Sx, Sy, -Ax * C2, -Ay * C2, Ez, Er, -C2, Es * C2, 50);
		for (int I = 0; I <= Fine - 150; I++) { const double Z = Ez * (1 - double(I) / (Fine - 150)); O.Z[N] = Z; O.R[N++] = Crown(Z); } O.S[0] = 0; for (size_t I = 1; I <= Fine; I++) O.S[I] = O.S[I - 1] + std::hypot(O.Z[I] - O.Z[I - 1], O.R[I] - O.R[I - 1]);
		size_t I = 100; const double Rb = R - DropT / 1000 * std::min(1., Small * 1.05); while (O.R[I] < Rb && I < 150) I++; const double Dr = O.R[I] - O.R[I - 1], T = (Rb - O.R[I - 1]) / (Dr != 0 ? Dr : 1); O.Border = O.S[I - 1] + (O.S[I] - O.S[I - 1]) * std::min(1., std::max(0., T)); O.Total = O.S[Fine]; return O;
	}
	struct Spot { double Z, R, Nz, Nr; };
	static Spot ReadAt(const Outline& O, double S) // the outline at S metres along it
	{
		size_t I = 1; while (I < Fine && O.S[I] < S) I++; const size_t A = I - 1, P = A ? A - 1 : 0, Q = std::min<size_t>(Fine, I + 1); double H = O.S[I] - O.S[A]; if (H == 0) H = 1e-9; const double T = std::max(0., (S - O.S[A]) / H), Dz = Mix(O.Z[I] - O.Z[P], O.Z[Q] - O.Z[A], T), Dr = Mix(O.R[I] - O.R[P], O.R[Q] - O.R[A], T); double L = std::hypot(Dz, Dr); if (L == 0) L = 1;
		return {Mix(O.Z[A], O.Z[I], T), Mix(O.R[A], O.R[I], T), Dr / L, -Dz / L};
	}
	static double LeanAt(const TireKind& K, double X) // a smooth line through the points of Skew
	{
		const auto& P = K.Skew; size_t I = 1; while (I < P.size() - 1 && P[I][0] < X) I++; const auto S = [&](size_t J) { const auto &A = P[J ? J - 1 : 0], &B = P[std::min(P.size() - 1, J + 1)]; return (B[1] - A[1]) / (B[0] - A[0]); };
		const double H = P[I][0] - P[I - 1][0], T = std::min(1., std::max(0., (X - P[I - 1][0]) / H)), Q = 1 - T; return P[I - 1][1] * Q * Q * (1 + 2 * T) + P[I][1] * T * T * (3 - 2 * T) + H * T * Q * (S(I - 1) * Q - S(I) * T);
	}
	struct Row { double X, D, Cut, Lean; }; struct WallRow { double X, Up; }; struct Plan { std::vector<Row> Rows; std::vector<std::array<double, 2>> Col; std::vector<double> Half; std::vector<WallRow> Wall; }; // what does not change with the size
	static Plan MakePlan(const TireKind& K)
	{
		Plan O; const int Half = K.P / 2; { static const double S[] = {1, 1.13, 1, .89, .89, 1, 1.13, 1.13, .89}; std::vector<double> W; double Sum = 0; for (int I = 0; I < Half; I++) { W.push_back(K.N > 2 ? 1 : S[(I * 7 + (I >> 2)) % 9]); Sum += W.back(); } O.Half.push_back(0); for (int I = 0; I < Half; I++) O.Half.push_back(O.Half.back() + W[size_t(I)] / Sum); O.Half.back() = 1; }
		const bool bCuts = !K.Slots.empty(); std::vector<std::array<double, 2>> Marks; if (bCuts) { const double C0 = K.Cut[0], Cw = K.Cut[1], E = .012; Marks = {{C0, 0}, {C0 + E, 1}, {C0 + Cw - E, 1}, {C0 + Cw, 0}}; } else { const int Per = K.P > 60 ? 2 : 3; for (int I = 0; I < Per; I++) Marks.push_back({double(I) / Per, 0}); }
		if (bCuts) for (size_t J = Marks.size(); J-- > 0;) { const double A = Marks[J][0], B = J + 1 < Marks.size() ? Marks[J + 1][0] : Marks[0][0] + 1; const int More = int(std::ceil((B - A) * K.P < .02 ? 1 : (B - A) * 210 / K.P)); const double Deep = Marks[J][1] != 0 && Marks[(J + 1) % Marks.size()][1] != 0 ? 1 : 0; std::vector<std::array<double, 2>> In; for (int I = 0; I < More - 1; I++) In.push_back({A + (B - A) * (I + 1) / More, Deep}); Marks.insert(Marks.begin() + std::ptrdiff_t(J) + 1, In.begin(), In.end()); }
		for (int P = 0; P <= K.P; P++) for (const auto& M : Marks) { O.Col.push_back({P + M[0], M[1]}); if (P == K.P) break; }
		std::vector<double> At = {0, 3, 7, 11, 15, 19, 23, 28, 34, K.D / 2}; { const std::vector<double> A = At; for (double X : A) if (std::find(At.begin(), At.end(), K.D - X) == At.end()) At.push_back(K.D - X); } std::vector<std::array<double, 2>> Rows, G3; for (double X : At) Rows.push_back({X, 0});
		for (const auto& [C, W, D] : K.Grooves) { const double A = C - W / 2, B = C + W / 2, I = std::min(1.1, W * .22); G3.push_back({A, B}); std::vector<std::array<double, 2>> Left; for (const auto& R : Rows) if (R[0] < A - 2 || R[0] > B + 2) Left.push_back(R); Rows = Left; for (const auto& R : std::initializer_list<std::array<double, 2>>{{A, 0}, {A + I, D}, {B - I, D}, {B, 0}}) Rows.push_back(R); }
		const auto CutAt = [&](double X) { double M = 0; for (const auto& [A, B, D, Fa, Fb] : K.Slots) if (X >= A - 1e-6 && X <= B + 1e-6) M = std::max(M, D * (Fa != 0 ? std::min(1., (X - A) / Fa) : 1) * (Fb != 0 ? std::min(1., (B - X) / Fb) : 1)); return M; };
		for (const auto& [A, B, D, Fa, Fb] : K.Slots) { (void)D; for (double X : {A, A + Fa, B - Fb, B}) if (std::none_of(Rows.begin(), Rows.end(), [&](const auto& R) { return std::abs(R[0] - X) < .8; })) Rows.push_back({X, 0}); }
		{ auto G = G3; G.push_back({K.D - 30, K.D}); for (const auto& Q : G) { double P = 30; for (const auto& H : G3) if (H[1] < Q[0] - 1) P = std::max(P, H[1]); if (Q[0] - P > 18) Rows.push_back({(Q[0] + P) / 2, 0}); } }
		std::stable_sort(Rows.begin(), Rows.end(), [](const auto& A, const auto& B) { return A[0] < B[0]; }); for (const auto& R : Rows) { const double C = CutAt(R[0]); O.Rows.push_back({R[0], R[1], C != 0 ? std::max(R[1], C) : R[1], LeanAt(K, R[0])}); }
		std::set<double> Wr = {0, 1.5, 3, K.L - 4, K.L - 1.5, K.L}; for (double X = 5; X < K.L - 4; X += 3.6) Wr.insert(X); for (const auto& [A, B, H, S] : K.Bulge) { (void)H; for (double X : {A, A + S / 2, A + S, B - S, B - S / 2, B}) if (X > 0 && X < K.L) Wr.insert(X); } for (const auto& S : K.Stretchy) { Wr.insert(S[0]); Wr.insert(S[1]); }
		const std::vector<double> L(Wr.begin(), Wr.end()); O.Wall = {{-2, 0}, {-1, 0}}; for (size_t I = 0; I < L.size(); I++) if (!I || L[I] - L[I - 1] > .3) { double M = 0; for (const auto& [A, B, H, S] : K.Bulge) M = std::max(M, H * SmoothStep(A, A + S, L[I]) * SmoothStep(B, B - S, L[I])); O.Wall.push_back({L[I], M}); } O.Wall.push_back({K.L + 1, 0}); return O;
	}
	static void Grid(WheelPiece& P, const std::vector<int32_t>& Rows, int32_t Cols, bool bFlip, int32_t Skip = 1) { for (size_t R = 0; R + 1 < Rows.size(); R++) for (int32_t C = 0; C < Cols - 1; C += Skip) { const int32_t A = Rows[R] * Cols + C, B = A + Skip, Q = Rows[R + 1] * Cols + C, S = Q + Skip; if (bFlip) P.Corners.insert(P.Corners.end(), {A, B, Q, B, S, Q}); else P.Corners.insert(P.Corners.end(), {A, Q, B, B, Q, S}); } }
	static void BuildTire(Tire Kind, double R, double RimR, double Width, double RimWidth, double Stretch, WheelPiece& Side, WheelPiece& Tread, WheelPiece& Back)
	{
		const size_t Nr_ = size_t(Kind); static std::array<std::unique_ptr<Plan>, 6> Plans; const TireKind& K = ShapeOf(Kind); if (!Plans[Nr_]) Plans[Nr_] = std::make_unique<Plan>(MakePlan(K)); const Plan& P = *Plans[Nr_]; const Outline O = TireOutline(K, R, RimR, Width, RimWidth, Stretch);
		// Tread: the curved shoulders keep their size, what lies between them widens with the tyre.
		const double S = K.S, D = K.D, Curved = std::min((O.Total - O.Border) * .45, S / 1000 * std::min(1.15, (O.Total - O.Border) / .145)), Flat_ = 2 * (O.Total - O.Border - Curved); const auto Along = [&](double X) { return X < S ? X / S * Curved : X > D - S ? Curved + Flat_ + (X - D + S) / S * Curved : Curved + (X - S) / (D - 2 * S) * Flat_; };
		const int Half = K.P / 2; const auto Turn = [&](double Q) { const double H = std::floor(Q / Half), X = Q - H * Half; const size_t I = size_t(std::min(Half - 1, int(std::floor(X)))); return (H + P.Half[I] + (P.Half[I + 1] - P.Half[I]) * (X - double(I))) / 2; };
		for (const Row& W : P.Rows)
		{
			const double At = O.Border + Along(W.X); const bool bOver = At > O.Total; const Spot A = ReadAt(O, bOver ? O.Total * 2 - At : At); const double F = bOver ? -1 : 1, Nz = A.Nz * F;
			for (const auto& C : P.Col) { const double Dp = (C[1] != 0 ? W.Cut : W.D) / 1000, Ra = A.R - A.Nr * Dp, Ang = Turn(C[0] + W.Lean + K.P) * Tau, X = std::sin(Ang), Y = std::cos(Ang); WheelPoint V{}; V.X = float(X * Ra); V.Y = float(Y * Ra); V.Z = float(A.Z * F - Nz * Dp); V.Nx = float(X * A.Nr); V.Ny = float(Y * A.Nr); V.Nz = float(Nz); V.U = float((C[0] + W.Lean) / K.N); V.V = float(W.X / D); Tread.Points.push_back(V); }
		}
		{ std::vector<int32_t> L(P.Rows.size()); for (size_t I = 0; I < L.size(); I++) L[I] = int32_t(I); Grid(Tread, L, int32_t(P.Col.size()), true); }
		// Walls: on a taller or lower one than the picture was drawn for, letters and rings grow a little and plain strips take up the rest.
		const double Whole = O.Border * 1000; double Blank = 0; for (const auto& Q : K.Stretchy) Blank += Q[1] - Q[0]; const double G = Whole < K.L ? Whole / K.L : std::min(1.3, 1 + (Whole / K.L - 1) * .75), More = (Whole - K.L * G) / Blank; const auto Where = [&](double X) { double Y = X * G; for (const auto& Q : K.Stretchy) Y += std::min(Q[1] - Q[0], std::max(0., X - Q[0])) * More; return Y / 1000; };
		const size_t M = P.Wall.size(); std::vector<double> Z(M), Rr(M); for (size_t I = 0; I < M; I++)
		{
			const auto [X, Up] = P.Wall[I]; if (X == -2) { Z[I] = RimWidth / 2 - .007; Rr[I] = RimR + .001; continue; } if (X == -1) { Z[I] = RimWidth / 2 - .0012; Rr[I] = RimR + .0065; continue; } if (X > K.L) { const Spot A = ReadAt(O, O.Border + .0022); Z[I] = A.Z - A.Nz * .0008; Rr[I] = A.R - A.Nr * .0008; continue; }
			const Spot A = ReadAt(O, Where(X)); Z[I] = A.Z + A.Nz * Up / 1000; Rr[I] = A.R + A.Nr * Up / 1000; if (Z[I] > RimWidth / 2) Rr[I] = std::max(Rr[I], RimR + .0130); // over the flange, never into it
		}
		constexpr int Wc = 192; for (size_t I = 0; I < M; I++)
		{
			const size_t A = I ? I - 1 : 0, B = std::min(M - 1, I + 1); double Nz = Rr[B] - Rr[A], Nq = Z[A] - Z[B]; if (I >= M - 2) { const Spot Q = ReadAt(O, O.Border); Nz = Q.Nz; Nq = Q.Nr; } double L = std::hypot(Nz, Nq); if (L == 0) L = 1; Nz /= L; Nq /= L;
			for (int C = 0; C <= Wc; C++) { const double X = std::sin(double(C) / Wc * Tau), Y = std::cos(double(C) / Wc * Tau); WheelPoint V{}; V.X = float(X * Rr[I]); V.Y = float(Y * Rr[I]); V.Z = float(Z[I]); V.Nx = float(X * Nq); V.Ny = float(Y * Nq); V.Nz = float(Nz); V.U = float(double(C) / Wc * 2); V.V = float(P.Wall[I].X / K.L); Side.Points.push_back(V); V.Z = -V.Z; V.Nz = -V.Nz; Back.Points.push_back(V); }
		}
		std::vector<int32_t> All, Few; for (size_t I = 0; I < M; I++) { All.push_back(int32_t(I)); if (I < 3 || I > M - 4 || I % 2) Few.push_back(int32_t(I)); } Grid(Side, All, Wc + 1, true); Grid(Back, Few, Wc + 1, false, 2);
	}

	// ---- The brakes, and all of it together.
	bool Caliper::Read(const uint8_t* Data, size_t Size)
	{
		Reader F{Data, Size}; char M[4]; F.Many(M, 4); RawPart A; if (!F.bOk || std::memcmp(M, "RCAL", 4) || !ReadPart(F, A)) return false; int32_t Mark[2]; F.Many(Mark, 2); const int32_t N = Mark[1]; if (!F.bOk || N < 0 || size_t(N) > F.Left / 12) return false; std::vector<int32_t> Turned_(size_t(N) * 3); F.Many(Turned_.data(), Turned_.size());
		static constexpr Look Made[] = {Picked, {{.020, .019, .018}, .1, .72, 0}, {{.42, .43, .45}, 1, .3, 0}}; Left = {}; for (size_t I = 0; I < A.At.size(); I++) { const auto& Q = A.At[I]; const size_t K = std::min<size_t>(A.Mark[I], 2); Left.Points.push_back(Point(double(Q[0]), double(Q[1]), double(Q[2]), double(Q[3]), double(Q[4]), double(Q[5]), std::max(.25, std::min(.9, .55 + double(Q[2]) * 7)) * (K == 1 ? .5 : 1), Made[K])); }
		Left.Corners = A.Faces; Right = Left; if (size_t(Mark[0] + N) * 3 > Right.Corners.size() || Mark[0] < 0) return false; for (int32_t V : Turned_) if (V < 0 || size_t(V) >= Left.Points.size()) return false; std::copy(Turned_.begin(), Turned_.end(), Right.Corners.begin() + std::ptrdiff_t(Mark[0]) * 3); return true; // the right side of a car is a mirror image, so its mark is drawn the other way round
	}
	static void Mirror(WheelPiece& P) { for (WheelPoint& V : P.Points) { V.X = -V.X; V.Nx = -V.Nx; } for (size_t T = 0; T + 2 < P.Corners.size(); T += 3) std::swap(P.Corners[T + 1], P.Corners[T + 2]); }

	void BuildWheel(const RimFace& Head, const Caliper* Brakes, int Style, const Corner& C, const RimEnd& End, const WheelLook& Wants, bool bRear, bool bRight, WheelMesh& Out)
	{
		Out = {}; const double D = C.RimR - SeatR, Zl = C.Lip, Zo = C.Face, Depth = C.Depth, HubZ = C.Hub; Head.Bend(Depth, D, Zo, Out[WheelPart::Face]); if (bRight && Head.bSwept) Mirror(Out[WheelPart::Face]);
		const double Back = Zo + std::min(Head.BackAt(.238, Depth), Head.bMulti ? -.018 : -.012); std::vector<Turned> Lip, Barrel; Drum(Zl, Zo, Back, D, C.RimWidth / 2, Head.bMulti, 3, Lip, Barrel); constexpr int Seg = 128; const auto Clear = [](WheelPiece& P) { for (WheelPoint& V : P.Points) V.Tint[0] = -1; };
		Spin(Out[WheelPart::Lip], Lip, Seg); if (Head.Clamps) { std::vector<Knot> K = {{.2672, Zl - .0070, 0}, {.2674, Zl - .0002, .0014}, {.2620, Zl + .0052, .0020}, {.2478, Zl + .0052, .0016}, {.2470, Zl - .0060, 0}}; for (Knot& Q : K) Q.R = Sized(Q.R, D); Spin(Out[WheelPart::Lip], Rounded(K, 3), Seg); } Spin(Out[WheelPart::Barrel], Barrel, Seg); Clear(Out[WheelPart::Lip]); Clear(Out[WheelPart::Barrel]);

		// The spinning half of the brake: hat, floating pins, the vanes between the rings; then bolts, cap and valve.
		WheelPiece& H = Out[WheelPart::Bits]; const double K = C.BrakeScale, Z = C.BrakeZ, T = .034, Top = std::max(std::min(Zo + Head.BackAt(.07, Depth) + .003, HubZ - .015), Z + .012), Ro = .196, Ri = .112; const double Up = std::max(.012, Top - Z), Rise = std::min(.030, Up);
		{ Set S; S.Light = .5 * .9; S.L = HatLook; Spin(H, Rounded({{(Ri - .0012) * K, Z - .006, 0}, {(Ri - .0012) * K, Z + .0085, .0010}, {(Ri - .0125) * K, Z + .0100, .0020}, {(Ri - .0165) * K, Z + Rise * .75, .0050}, {std::min((Ri - .026) * K, .090), Z + Up, .0050}, {.030, Z + Up, 0}}, 3), 72, S); }
		{ Set S; S.Light = .15; S.L = Black; Spin(H, {{Ro * .955 * K, Z - T / 2 + .009, 1, 0}, {Ro * .955 * K, Z + T / 2 - .009, 1, 0}}, 72, S); }
		for (int I = 0; I < 12; I++) { const double A = (I + .5) / 12 * Tau; Set S; S.X = std::cos(A) * Ri * K; S.Y = std::sin(A) * Ri * K; S.Z = Z + T / 2 - .0012; S.K = 1.25; S.Light = .5; Put(H, Bolt(), S); }
		for (int I = 0; I < 48; I++) { const double A = I / 48. * Tau, Co = std::cos(A), S = std::sin(A), O = (Ro - .0012) * K, Q = Ro * .95 * K, W = .0021; Prism(H, {{Q * Co + W * S, Q * S - W * Co}, {O * Co + W * S, O * S - W * Co}, {O * Co - W * S, O * S + W * Co}, {Q * Co - W * S, Q * S + W * Co}}, Z - T / 2 + .009, Z + T / 2 - .009, .4, Dark, false); }
		if (Head.bLock) { Set S; S.Z = HubZ - .008; S.L = Picked; Put(H, LockNut(), S); }
		else
		{
			for (int I = 0; I < 5; I++) { const double A = Tau / 4 - Tau / 10 - I * Tau * .2; Set S; S.X = .056 * std::cos(A); S.Y = .056 * std::sin(A); S.Z = HubZ - .0165; S.A = A; S.Light = .8; S.L = Picked; Put(H, Lug(), S); }
			const auto& F = RimFinishes(); const RimFinish* G = &F[size_t(FinishesOf(Style, Wants).Face)]; if (G->Pocket >= 0) G = &F[size_t(G->Pocket)]; float Li[3]; Linear(G->Color, Li); Set S; S.Z = HubZ - .0035; S.L = {{double(Li[0]), double(Li[1]), double(Li[2])}, G->Metal, std::max(.1, G->Rough), G->Coat}; Put(H, Cap(bRight), S);
		}
		if (Head.Bolts) { const double R = Sized(Head.BoltsAt, D); for (int I = 0; I < Head.Bolts; I++) { const double A = Tau / 4 - (I + .5) / Head.Bolts * Tau; Set S; S.X = R * std::cos(A); S.Y = R * std::sin(A); S.Z = Zo + .0001; S.K = .72; S.A = A; Put(H, Bolt(), S); } }
		if (Head.Clamps) { const double R = Sized(Head.ClampAt, D); for (int I = 0; I < Head.Clamps; I++) { const double A = double(I) / Head.Clamps * Tau; Set S; S.X = R * std::cos(A); S.Y = R * std::sin(A); S.Z = Zl + .0051; S.K = .92; S.A = A; Put(H, Bolt(), S); } }
		{ const double A = Head.Valve, R = Sized(Head.ValveR != 0 ? Head.ValveR : Head.bMulti ? .2325 : .2392, D); Set S; S.X = R * std::cos(A); S.Y = R * std::sin(A); S.Z = Head.ValveR != 0 ? Zo - .016 : Head.bMulti ? Zo - .006 : std::min(Zo - .006, Back + .010); S.Light = .8; Put(H, ValveStem(), S); }
		for (const auto& [A, B, S] : {std::array<double, 3>{T / 2 - .0095, T / 2, .58}, std::array<double, 3>{-T / 2, -T / 2 + .0095, .22}}) { const double R = .196, r = .1125, Z0 = Z + A, Z1 = Z + B, Q = .0008; Set W; W.K = K; W.Light = S; Spin(Out[WheelPart::Disc], Rounded({{R, Z0 + Q, 0}, {R, Z1 - Q, 0}, {R - Q, Z1, 0}, {r + Q, Z1, 0}, {r, Z1 - Q, 0}, {r, Z0 + Q, 0}, {r + Q, Z0, 0}, {R - Q, Z0, 0}, {R, Z0 + Q, 0}}), 120, W); }
		if (Brakes) { WheelPiece& B = Out[WheelPart::Caliper]; const WheelPiece& From = bRight ? Brakes->Right : Brakes->Left; const double A = (bRear ? 72 : -72) * Tau / 360, Co = std::cos(A), S = std::sin(A); B = From; for (WheelPoint& V : B.Points) { const double X = double(V.X), Y = double(V.Y), Nx = double(V.Nx), Ny = double(V.Ny); V.X = float((X * Co - Y * S) * K); V.Y = float((X * S + Y * Co) * K); V.Z = float(double(V.Z) + Z); V.Nx = float(Nx * Co - Ny * S); V.Ny = float(Nx * S + Ny * Co); } }
		BuildTire(End.Kind, C.R, C.RimR, C.TireWidth, C.RimWidth, End.Stretch, Out[WheelPart::Side], Out[WheelPart::Tread], Out[WheelPart::Back]); if (bRight) for (WheelPart P : {WheelPart::Lip, WheelPart::Barrel, WheelPart::Bits, WheelPart::Disc, WheelPart::Caliper, WheelPart::Tread}) Mirror(Out[P]);
	}
}
