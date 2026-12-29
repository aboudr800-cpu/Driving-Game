#include "World/RideLitter.h"
#include <array>
#include <map>

namespace Ride
{
	namespace
	{
		struct Dice
		{
			uint64_t S; explicit Dice(uint64_t Seed) : S(Seed * 0x9E3779B97F4A7C15ull + 0x632BE59BD9B4E019ull) {}
			double One() { S += 0x9E3779B97F4A7C15ull; uint64_t Z = S; Z = (Z ^ Z >> 30) * 0xBF58476D1CE4E5B9ull; Z = (Z ^ Z >> 27) * 0x94D049BB133111EBull; return double((Z ^ Z >> 31) >> 11) / 9007199254740992.0; }
			double In(double A, double B) { const double T = One(); return A + (B - A) * T; }
			double Bell() { const double A = One(), B = One(), C = One(); return (A + B + C) * 2 / 3 - 1; } // -1 to 1, mostly near 0
		};
		using Color = std::array<double, 3>;

		uint32_t Add(LitterMesh& M, const Vec& P, const Vec& N, double U, double V, const Color& C) { M.Points.push_back({float(P.X), float(P.Y), float(P.Z), float(N.X), float(N.Y), float(N.Z), float(U), float(V), float(C[0]), float(C[1]), float(C[2])}); return uint32_t(M.Points.size() - 1); }
		void Tri(LitterMesh& M, uint32_t A, uint32_t B, uint32_t C) { M.Corners.insert(M.Corners.end(), {A, B, C}); }
		Color Shade(const Color& C, double S) { return {C[0] * S, C[1] * S, C[2] * S}; }

		// What has fallen: mostly tan and rust, some old and dark, a few grey, now and then one that is still green.
		Color Fallen(Dice& D)
		{
			const double K = D.One(), S = D.In(.75, 1.25); return Shade(K < .44 ? Color{.178, .122, .076} : K < .68 ? Color{.118, .076, .047} : K < .93 ? Color{.056, .041, .030} : K < .975 ? Color{.19, .165, .125} : Color{.115, .125, .045}, S);
		}

		// One curled leaf or needle along a bent line. Width is the widest, Fold how deep its two halves meet in the middle.
		void Leaf(LitterMesh& M, Dice& D, const Vec& At, double Turn, double Long, double Width, double Fold, double Curl, double Bow, double Pitch, double Roll, int Steps, const Color& C)
		{
			M.Pieces.push_back(uint32_t(M.Points.size())); const Vec F{std::cos(Turn), 0, std::sin(Turn)}, R{-F.Z, 0, F.X}; std::vector<Vec> Mid, Side, Up; Vec P{0, 0, 0}; const double Ds = Long / Steps;
			for (int K = 0; K <= Steps; K++)
			{
				const double T = double(K) / Steps - .5, A = Pitch + Curl * T * 2, B = Bow * T * 2; const Vec Way = (F * std::cos(B) + R * std::sin(B)) * std::cos(A) + Vec{0, std::sin(A), 0}, S = (Way.Cross({0, 1, 0})).Unit(), U = S.Cross(Way); const double Q = Roll + T * D.In(.2, .7);
				Mid.push_back(P); Side.push_back(S * std::cos(Q) + U * std::sin(Q)); Up.push_back(U * std::cos(Q) - S * std::sin(Q)); P += Way * Ds;
			}
			double Low = 1e9; const auto Half = [&](int K) { const double T = double(K) / Steps; return Width / 2 * std::max(.06, std::pow(std::sin(Pi * std::min(1.0, .12 + T * .88)), .7)); }; // pointed in front, blunt where it broke off
			for (int K = 0; K <= Steps; K++) for (double Z : {-1., 0., 1.}) Low = std::min(Low, (Mid[size_t(K)] + Side[size_t(K)] * (Z * Half(K)) + Up[size_t(K)] * (Z == 0 ? 0 : Fold * Half(K))).Y);
			const Vec Off = At - (Mid.front() + Mid.back()) * .5 + Vec{0, (Mid.front().Y + Mid.back().Y) * .5 - Low, 0}; // its lowest point lies at the height asked for
			const uint32_t First = uint32_t(M.Points.size()); const Color Dark = Shade(C, .72); for (int K = 0; K <= Steps; K++)
			{
				const size_t I = size_t(K); const double W = Half(K), T = double(K) / Steps; const Color E = Shade(C, .8 + .35 * T); const Vec Cp = Mid[I] + Off;
				Add(M, Cp - Side[I] * W + Up[I] * (Fold * W), (Up[I] + Side[I] * Fold).Unit(), 0, T, E); Add(M, Cp, Up[I], .5, T, Dark); Add(M, Cp + Side[I] * W + Up[I] * (Fold * W), (Up[I] - Side[I] * Fold).Unit(), 1, T, E);
			}
			for (uint32_t K = 0; K < uint32_t(Steps); K++) for (uint32_t S = 0; S < 2; S++) { const uint32_t A = First + K * 3 + S, B = A + 1, C2 = A + 4, D2 = A + 3; Tri(M, A, B, C2); Tri(M, A, C2, D2); }
		}

		// A stick along a bent line, thinner towards its end, its bark uneven. Returns its line, for others to grow from.
		std::vector<Vec> Stick(LitterMesh& M, Dice& D, const Vec& From, Vec Way, double Long, double Thick, double Thin, double Wild, int Steps, int Sides, const Color& C, double Limp)
		{
			M.Pieces.push_back(uint32_t(M.Points.size())); std::vector<Vec> Line; Vec P = From; Way = Way.Unit(); std::vector<double> Bump; for (int K = 0; K < Sides; K++) Bump.push_back(D.In(.82, 1.18));
			const uint32_t First = uint32_t(M.Points.size()); double Along = 0; for (int K = 0; K <= Steps; K++)
			{
				const double T = double(K) / Steps, R = Mix(Thick, Thin, std::pow(T, .8)) * D.In(.9, 1.1); const Vec S = Way.Cross(std::abs(Way.Y) < .9 ? Vec{0, 1, 0} : Vec{1, 0, 0}).Unit(), U = S.Cross(Way); Line.push_back(P);
				for (int I = 0; I <= Sides; I++) { const double A = 2 * Pi * I / Sides, B = R * Bump[size_t(I % Sides)]; const Vec N = S * std::cos(A) + U * std::sin(A); Add(M, P + N * B, N, double(I) / Sides, Along, Shade(C, .8 + .4 * (Bump[size_t(I % Sides)] - .82) / .36)); }
				Way = (Way + Vec{D.Bell() * Wild, D.Bell() * Wild * .35 - Limp * Way.Y, D.Bell() * Wild}).Unit(); P += Way * (Long / Steps); Along += Long / Steps;
			}
			const uint32_t Row = uint32_t(Sides) + 1; for (uint32_t K = 0; K < uint32_t(Steps); K++) for (uint32_t I = 0; I < uint32_t(Sides); I++) { const uint32_t A = First + K * Row + I; Tri(M, A, A + Row + 1, A + 1); Tri(M, A, A + Row, A + Row + 1); }
			for (uint32_t E = 0; E < 2; E++) // broken ends, paler than the bark
			{
				const Vec N = (E ? Line[size_t(Steps)] - Line[size_t(Steps) - 1] : Line[0] - Line[1]).Unit(); const double R = E ? Thin : Thick; const Color Wood{.36, .25, .14}; const uint32_t Mid = Add(M, Line[E ? size_t(Steps) : 0] + N * (R * D.In(.1, .9)), N, .5, .5, Wood), Rim = First + (E ? uint32_t(Steps) * Row : 0);
				const uint32_t Copy = uint32_t(M.Points.size()); for (uint32_t I = 0; I < Row; I++) { const LitterPoint Q = M.Points[Rim + I]; Add(M, {Q.X, Q.Y, Q.Z}, N, 0, 0, Shade(Wood, .8)); } for (uint32_t I = 0; I < uint32_t(Sides); I++) if (E) Tri(M, Mid, Copy + I + 1, Copy + I); else Tri(M, Mid, Copy + I, Copy + I + 1);
			}
			return Line;
		}

		// Moves the points from First on up or down until the lowest is at Y.
		void Lay(LitterMesh& M, size_t First, double Y) { float Low = 1e9f; for (size_t K = First; K < M.Points.size(); K++) Low = std::min(Low, M.Points[K].Y); for (size_t K = First; K < M.Points.size(); K++) M.Points[K].Y += float(Y) - Low; }

		// A stone: a ball flattened on several sides, as broken gravel is, with its edges worn.
		void Stone(LitterMesh& M, Dice& D, double X, double Z, double Wide, const Color& C)
		{
			static const auto Ball = [] {
				std::vector<Vec> P; std::vector<std::array<uint32_t, 3>> F; const double G = (1 + std::sqrt(5.)) / 2; for (const Vec& V : {Vec{-1, G, 0}, Vec{1, G, 0}, Vec{-1, -G, 0}, Vec{1, -G, 0}, Vec{0, -1, G}, Vec{0, 1, G}, Vec{0, -1, -G}, Vec{0, 1, -G}, Vec{G, 0, -1}, Vec{G, 0, 1}, Vec{-G, 0, -1}, Vec{-G, 0, 1}}) P.push_back(V.Unit());
				F = {{0, 11, 5}, {0, 5, 1}, {0, 1, 7}, {0, 7, 10}, {0, 10, 11}, {1, 5, 9}, {5, 11, 4}, {11, 10, 2}, {10, 7, 6}, {7, 1, 8}, {3, 9, 4}, {3, 4, 2}, {3, 2, 6}, {3, 6, 8}, {3, 8, 9}, {4, 9, 5}, {2, 4, 11}, {6, 2, 10}, {8, 6, 7}, {9, 8, 1}};
				for (int R = 0; R < 3; R++) { std::map<std::pair<uint32_t, uint32_t>, uint32_t> Known; const auto Half = [&](uint32_t A, uint32_t B) { const auto K = std::minmax(A, B); const auto It = Known.find({K.first, K.second}); if (It != Known.end()) return It->second; P.push_back(((P[A] + P[B]) * .5).Unit()); return Known[{K.first, K.second}] = uint32_t(P.size() - 1); }; std::vector<std::array<uint32_t, 3>> N; for (const auto& T : F) { const uint32_t A = Half(T[0], T[1]), B = Half(T[1], T[2]), E = Half(T[2], T[0]); N.insert(N.end(), {{T[0], A, E}, {T[1], B, A}, {T[2], E, B}, {A, B, E}}); } F = N; }
				return std::pair(P, F);
			}();
			M.Pieces.push_back(uint32_t(M.Points.size())); std::vector<std::pair<Vec, double>> Cuts; for (int K = 0; K < 13; K++) Cuts.push_back({Vec{D.Bell(), D.Bell(), D.Bell()}.Unit(), D.In(.6, .88)});
			const double Turn = D.In(0, 2 * Pi), Tall = D.In(.45, .8), Deep = D.In(.6, .95), Cs = std::cos(Turn), Sn = std::sin(Turn); std::vector<Vec> P; for (Vec V : Ball.first)
			{
				double Sum = 1; for (const auto& [N, H] : Cuts) if (const double Q = V.Dot(N); Q > 0) Sum += std::pow(Q / H, 22); // the nearest of all its flat sides, their edges worn round
				double R = std::pow(Sum, -1. / 22);
				R *= 1 + .09 * (Noise(V.X * 2.5 + X * 50, V.Z * 2.5 + V.Y * 2) - .5) + .035 * (Noise(V.X * 9 + V.Y * 5, V.Z * 9 - V.Y * 4 + Z * 40) - .5); V = V * (R * Wide * .56); V.Y *= Tall; V.Z *= Deep; P.push_back({V.X * Cs - V.Z * Sn, V.Y, V.X * Sn + V.Z * Cs});
			}
			std::vector<Vec> N(P.size()); for (const auto& T : Ball.second) { const Vec Q = (P[T[1]] - P[T[0]]).Cross(P[T[2]] - P[T[0]]); for (uint32_t I : T) N[I] += Q; }
			const size_t First = M.Points.size(); for (size_t K = 0; K < P.size(); K++) Add(M, P[K] + Vec{X, 0, Z}, N[K].Unit(), P[K].X / Wide, P[K].Z / Wide, Shade(C, .85 + .3 * Noise(P[K].X * 90 + X * 31, P[K].Z * 90))); for (const auto& T : Ball.second) Tri(M, uint32_t(First) + T[0], uint32_t(First) + T[1], uint32_t(First) + T[2]);
			Lay(M, First, -Wide * Tall * D.In(.12, .3)); // sunk in a little
		}
		Color Bark(Dice& D) { const double K = D.One(), S = D.In(.75, 1.2); return Shade(K < .5 ? Color{.13, .095, .068} : K < .8 ? Color{.19, .155, .12} : Color{.075, .055, .042}, S); }
	}

	LitterMesh MakeNeedles(int Nr)
	{
		LitterMesh M; Dice D(uint64_t(Nr) + 100); const bool bThick = Nr < ThickPatches; const int Many = bThick ? 3200 : 260 + 110 * (Nr - ThickPatches); const double Ox = D.In(0, 90), Oz = D.In(0, 90);
		// How thickly it lies here: a ragged heap that thins out to its rim, so that no patch shows where it ends.
		const auto Heap = [&](double X, double Z) { const double R = std::hypot(X, Z) + .16 * (Noise(X * 5 + Ox, Z * 5 + Oz) - .5); return Smooth(.5, bThick ? .2 : .05, R) * (bThick ? .55 + .45 * Smooth(.25, .5, Noise(X * 11 + Oz, Z * 11 + Ox)) : Smooth(.3, .6, Noise(X * 6 + Oz, Z * 6 + Ox)) + .15); };
		const auto Place = [&](double& X, double& Z) { for (int K = 0; K < 400; K++) { X = D.In(-.45, .45); Z = D.In(-.45, .45); if (std::hypot(X, Z) < .45 && D.One() < Heap(X, Z)) return; } };
		for (int K = 0; K < Many; K++)
		{
			double X = 0, Z = 0; Place(X, Z); const double Pile = bThick ? Heap(X, Z) * .024 * D.One() : .001 * D.One(), Turn = D.In(0, 2 * Pi), Kind = D.One(); const Color C = Fallen(D);
			if (Kind < .34) Leaf(M, D, {X, Pile, Z}, Turn, D.In(.024, .062), D.In(.0035, .0085), D.In(.15, .9), D.In(.15, 1.05), D.Bell() * .8, D.Bell() * .3, D.Bell() * .9, 4, C); // curled bits, lying on their belly with both ends up
			else { const double Long = D.In(.045, .095), Bow = D.Bell() * .5; for (int T = 0; T < 2; T++) Leaf(M, D, {X, Pile, Z}, Turn + T * D.In(.12, .5), Long * D.In(.85, 1), .0016, .8, D.In(0, .45), Bow, D.Bell() * .12, D.Bell(), 3, C); } // needles, in pairs as they fall
		}
		for (int K = 0; K < (bThick ? 5 : 1); K++) // flakes of bark
		{
			double X = 0, Z = 0; Place(X, Z); Leaf(M, D, {X, bThick ? .018 : 0, Z}, D.In(0, 2 * Pi), D.In(.025, .06), D.In(.012, .026), D.In(.1, .35), D.In(-.1, .3), D.Bell() * .2, D.Bell() * .15, D.Bell() * .25, 4, Bark(D));
		}
		for (int K = 0; K < (bThick ? 4 : Nr - ThickPatches + 1); K++) // and thin twigs
		{
			double X = 0, Z = 0; Place(X, Z); const double A = D.In(0, 2 * Pi), Long = D.In(.07, .2); X *= .6; Z *= .6; const size_t First = M.Points.size(); const auto Line = Stick(M, D, {X - std::cos(A) * Long / 2, 0, Z - std::sin(A) * Long / 2}, {std::cos(A), 0, std::sin(A)}, Long, D.In(.0016, .003), .0009, .22, 6, 5, Bark(D), .1);
			if (D.One() < .7) { const double B = A + (D.One() < .5 ? -1 : 1) * D.In(.5, .9); Stick(M, D, Line[size_t(D.In(2, 4.9))], {std::cos(B), .25, std::sin(B)}, Long * .35, .0013, .0007, .25, 4, 4, Bark(D), .3); }
			Lay(M, First, bThick ? .012 : 0);
		}
		return M;
	}

	LitterMesh MakeTwig(int Nr)
	{
		LitterMesh M; Dice D(uint64_t(Nr) + 500); const Color C = Bark(D); const double Thick = D.In(.009, .017); const auto Line = Stick(M, D, {-.5, 0, 0}, {1, 0, D.Bell() * .15}, 1.02, Thick, Thick * .35, .13, 22, 9, C, .2); const int Side = 3 + Nr % 4; double Z = D.One() < .5 ? -1 : 1;
		for (int K = 0; K < Side; K++, Z = -Z)
		{
			const double T = (K + D.In(.6, 1.2)) / (Side + .6); const Vec At = Line[size_t(Clamp(T * 22, 2, 20))]; const double Turn = Z * D.In(.45, 1.05), Long = D.In(.08, .34) * (1.15 - T * .7), Own = Thick * (1 - T * .6); const bool bStub = D.One() < .3; // some snapped off short
			const auto Arm = Stick(M, D, At, {std::cos(Turn), D.In(-.05, .3), std::sin(Turn)}, bStub ? .03 : Long, Own * .6, bStub ? Own * .5 : Own * .2, .2, bStub ? 3 : 10, 7, C, .25);
			if (!bStub && Long > .16) for (int J = 0; J < 2; J++) { const double B = Turn + (J ? -1 : 1) * D.In(.4, .8); Stick(M, D, Arm[size_t(D.In(3, 8))], {std::cos(B), D.In(0, .25), std::sin(B)}, Long * D.In(.25, .5), Own * .28, Own * .12, .25, 5, 5, C, .3); }
		}
		// It lies on the ground: turned about its length until it is at its flattest, then set down.
		double Best = 1e9, Angle = 0; for (int K = -30; K <= 30; K++) { const double A = K * .05; double Low = 1e9, High = -1e9; for (const LitterPoint& P : M.Points) { const double Y = P.Y * std::cos(A) - P.Z * std::sin(A); Low = std::min(Low, Y); High = std::max(High, Y); } if (High - Low < Best) { Best = High - Low; Angle = A; } }
		const float Cs = float(std::cos(Angle)), Sn = float(std::sin(Angle)); for (LitterPoint& P : M.Points) { const float Y = P.Y * Cs - P.Z * Sn, Zp = P.Y * Sn + P.Z * Cs, Ny = P.Ny * Cs - P.Nz * Sn, Nz = P.Ny * Sn + P.Nz * Cs; P.Y = Y; P.Z = Zp; P.Ny = Ny; P.Nz = Nz; }
		Lay(M, 0, -.004); return M;
	}

	LitterMesh MakePebbles(int Nr)
	{
		LitterMesh M; Dice D(uint64_t(Nr) + 900); struct Set { double X, Z, R; }; std::vector<Set> Down; const int Many = 14 + 5 * Nr;
		for (int K = 0; K < Many; K++) for (int Try = 0; Try < 60; Try++)
		{
			const double Wide = Mix(.05, .23, std::pow(1 - double(K) / Many, 2.2)) * D.In(.85, 1.15), R = std::pow(D.One(), .7) * (.5 - Wide * .6), A = D.In(0, 2 * Pi), X = std::cos(A) * R, Z = std::sin(A) * R; bool bFree = true; for (const Set& S : Down) bFree &= std::hypot(S.X - X, S.Z - Z) > (S.R + Wide) * .56; if (!bFree) continue; // the big ones first
			const double G = D.In(.06, .19), W = D.In(-.004, .05) * G * 5; Down.push_back({X, Z, Wide}); Stone(M, D, X, Z, Wide, {G + W * .6, G + W * .25, G - W * .3}); break;
		}
		return M;
	}
}
