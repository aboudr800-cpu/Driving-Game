#include "Wheels/WheelBlur.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace Ride
{
	static uint8_t Byte8(double X) { return uint8_t(std::lround(std::clamp(X, 0., 1.) * 255)); }
	static double ToSrgb(double X) { return X <= .0031308 ? X * 12.92 : 1.055 * std::pow(X, 1 / 2.4) - .055; }

	bool WheelBlur::Read(const uint8_t* Data, size_t Size)
	{
		constexpr size_t Spots = size_t(Round * Rows * 4), Head = 12 + 8 + size_t(Rows) * 8; int32_t N[2]; float R[2]; if (Size != Head + Spots * 2 || std::memcmp(Data, "SPIN", 4) != 0) return false; std::memcpy(N, Data + 4, 8); if (N[0] != Round || N[1] != Rows) return false;
		std::memcpy(R, Data + 12, 8); R0 = double(R[0]); R1 = double(R[1]); std::memcpy(Z.data(), Data + 20, size_t(Rows) * 4); std::memcpy(Rough.data(), Data + 20 + size_t(Rows) * 4, size_t(Rows) * 4); Color.assign(Data + Head, Data + Head + Spots); Is.assign(Data + Head + Spots, Data + Size); return bool(*this);
	}

	void WheelBlur::Smeared(std::vector<uint8_t>& Colors, std::vector<uint8_t>& Kinds) const
	{
		Colors.assign(size_t(Wide * High * 4), 0); Kinds = Colors; if (!*this) return; double Of[256]; for (int K = 0; K < 256; K++) { const double X = K / 255.; Of[K] = X <= .04045 ? X / 12.92 : std::pow((X + .055) / 1.055, 2.4); }
		enum { Red, Green, Blue, Much, Tilt, Lean, Tilt2, Lean2, Dull, Metal, Many }; std::vector<std::array<double, size_t(Many)>> Sum(size_t(Round * 2 + 1)); std::vector<double> Left(size_t(Steps * Wide)); for (int J = 0; J < Rows; J++)
		{
			std::fill(Left.begin(), Left.end(), 1.); for (int Side = 0; Side < Sides; Side++)
			{
				Sum[0] = {}; for (int I = 0; I < Round * 2; I++)
				{
					const size_t At = size_t((J * Round + I % Round) * 4); const uint8_t *C = &Color[At], *Q = &Is[At]; const double A = C[3] / 255., By = A > .004 ? 1 / A : 0, T = std::clamp((Q[0] / 255. - .5) * 2 * By, -1., 1.), O = std::clamp((Q[1] / 255. - .5) * 2 * By, -1., 1.), K = std::clamp(T / .4, -1., 1.), W = Side == 1 ? 1 - std::abs(K) : std::max(0., Side ? K : -K), M = A * W;
					const std::array<double, size_t(Many)> V = {Of[C[0]] * W, Of[C[1]] * W, Of[C[2]] * W, M, T * M, O * M, T * T * M, O * O * M, Q[2] / 255. * W, Q[3] / 255. * W}; for (size_t P = 0; P < V.size(); P++) Sum[size_t(I + 1)][P] = Sum[size_t(I)][P] + V[P];
				}
				const auto Upto = [&](double X, size_t K) { const int I = std::min(int(X), Round * 2 - 1); return Sum[size_t(I)][K] + (Sum[size_t(I + 1)][K] - Sum[size_t(I)][K]) * (X - I); };
				for (int L = 0; L < Steps; L++) for (int I = 0; I < Wide; I++)
				{
					const double Far = StepArc(L) * Round, A = std::fmod((I + .5) * Round / Wide - Far / 2 + Round, double(Round)); double V[Many]; for (size_t K = 0; K < size_t(Many); K++) V[K] = (Upto(A + Far, K) - Upto(A, K)) / Far;
					const double By = V[Much] > .002 ? 1 / V[Much] : 0, T = V[Tilt] * By, O = V[Lean] * By, Un = std::max(0., V[Tilt2] * By - T * T + V[Lean2] * By - O * O), R = std::clamp(V[Dull] * By, 0., 1.); double& Free = Left[size_t(L * Wide + I)]; const double Here = Free > .003 ? std::clamp(V[Much] / Free, 0., 1.) : 0; Free -= V[Much];
					const size_t To = size_t((((Side * Steps + L) * Rows + J) * Wide + I) * 4); uint8_t *C = &Colors[To], *Q = &Kinds[To]; for (size_t K = 0; K < 3; K++) C[2 - K] = Byte8(ToSrgb(std::max(0., V[K] * By))); C[3] = Byte8(Here); Q[2] = Byte8(.5 + T / 2); Q[1] = Byte8(.5 + O / 2); Q[0] = Byte8(std::pow(R * R * R * R + Un, .25)); Q[3] = Byte8(V[Metal] * By);
				}
			}
		}
	}

	struct Spot_ { float Z = -1e9f; bool bMetal = false; float C[3] = {}, N[3] = {}, Metal = 0, Rough = 0; };
	WheelBlur BlurOf(const WheelMesh& M, int Style, const WheelLook& Look, double LipR)
	{
		WheelBlur Out; if (LipR < .1 || M[WheelPart::Face].Corners.empty()) return Out; Out.R0 = .004; Out.R1 = LipR; constexpr int Side = 860; const double To = Side / (2.04 * LipR); std::vector<Spot_> Seen(size_t(Side) * size_t(Side));
		struct Paint_ { double C[3], Metal, Rough, Coat; }; const auto& All = RimFinishes(); const WheelFinishes Fin = FinishesOf(Style, Look); const auto Of = [&](int F) { Paint_ P{{0, 0, 0}, 1, .24, 0}; float L[3]; if (F < 0) Linear(0x8d9096, L); else { const RimFinish& Q = All[size_t(F)]; Linear(Q.Cloth ? 0x0c0c0d : Q.Color, L); P.Metal = Q.Cloth ? .2 : Q.Metal; P.Rough = Q.Cloth ? .4 : Q.Rough; P.Coat = Q.Coat; } for (int K = 0; K < 3; K++) P.C[K] = double(L[K]); return P; };
		const Paint_ Front = Of(Fin.Face), Deep = Fin.Face >= 0 && All[size_t(Fin.Face)].Pocket >= 0 ? Of(All[size_t(Fin.Face)].Pocket) : Front, Bolt = Of(Fin.Bolts);
		// Looked at from outside, straight along the axle: whatever lies in front is seen. Lip, barrel and brake only hide what is behind them; they stay as they are, because turning changes nothing about them.
		for (const WheelPart Part : {WheelPart::Face, WheelPart::Bits, WheelPart::Lip, WheelPart::Barrel, WheelPart::Disc})
		{
			const WheelPiece& P = M[Part]; const bool bMetal = Part == WheelPart::Face || Part == WheelPart::Bits; for (size_t T = 0; T + 2 < P.Corners.size(); T += 3)
			{
				const WheelPoint* V[3]; double X[3], Y[3]; for (size_t K = 0; K < 3; K++) { V[K] = &P.Points[size_t(P.Corners[T + K])]; X[K] = double(V[K]->X) * To + Side * .5; Y[K] = double(V[K]->Y) * To + Side * .5; }
				const double Area = (X[1] - X[0]) * (Y[2] - Y[0]) - (X[2] - X[0]) * (Y[1] - Y[0]); if (std::abs(Area) < 1e-9) { continue; }
				const int X0 = std::max(0, int(std::ceil(std::min({X[0], X[1], X[2]}) - .5))), X1 = std::min(Side - 1, int(std::floor(std::max({X[0], X[1], X[2]}) - .5))), Y0 = std::max(0, int(std::ceil(std::min({Y[0], Y[1], Y[2]}) - .5))), Y1 = std::min(Side - 1, int(std::floor(std::max({Y[0], Y[1], Y[2]}) - .5)));
				for (int J = Y0; J <= Y1; J++) for (int I = X0; I <= X1; I++)
				{
					const double Px = I + .5, Py = J + .5, A = ((X[1] - Px) * (Y[2] - Py) - (X[2] - Px) * (Y[1] - Py)) / Area, B = ((X[2] - Px) * (Y[0] - Py) - (X[0] - Px) * (Y[2] - Py)) / Area, C = 1 - A - B; if (A < -1e-7 || B < -1e-7 || C < -1e-7) { continue; }
					const auto Mix3 = [&](float WheelPoint::* F) { return A * double(V[0]->*F) + B * double(V[1]->*F) + C * double(V[2]->*F); }; Spot_& S = Seen[size_t(J) * size_t(Side) + size_t(I)]; const float Z = float(Mix3(&WheelPoint::Z)); if (Z <= S.Z) { continue; }
					S.Z = Z; S.bMetal = bMetal; if (!bMetal) { continue; }
					const bool bOwn = Part == WheelPart::Bits && V[0]->Tint[0] >= 0; const double High = Part == WheelPart::Face ? std::clamp(.5 + (.62 - Mix3(&WheelPoint::Cut)) * 8, 0., 1.) : 1, Light = std::clamp(Mix3(&WheelPoint::Light), 0., 1.); const Paint_& Q = Part == WheelPart::Face ? Front : Bolt; Paint_ Is = Q;
					if (bOwn) { for (int K = 0; K < 3; K++) { Is.C[K] = double(V[0]->Tint[K]); } Is.Metal = double(V[0]->Metal); Is.Rough = double(V[0]->Rough); Is.Coat = double(V[0]->Coat); } else if (High < 1) { for (int K = 0; K < 3; K++) { Is.C[K] = Deep.C[K] + (Q.C[K] - Deep.C[K]) * High; } Is.Metal = Deep.Metal + (Q.Metal - Deep.Metal) * High; Is.Rough = Deep.Rough + (Q.Rough - Deep.Rough) * High; Is.Coat = Deep.Coat + (Q.Coat - Deep.Coat) * High; }
					for (int K = 0; K < 3; K++) { S.C[K] = float(Is.C[K] * Light); } S.Metal = float(Is.Metal); S.Rough = float(Is.Rough * (1 - .35 * Is.Coat)); S.N[0] = float(Mix3(&WheelPoint::Nx)); S.N[1] = float(Mix3(&WheelPoint::Ny)); S.N[2] = float(Mix3(&WheelPoint::Nz));
				}
			}
		}
		// Laid out once round. Three looks across and two along for every spot, so that thin spokes are neither lost nor jagged.
		Out.Color.assign(size_t(WheelBlur::Round * WheelBlur::Rows * 4), 0); Out.Is = Out.Color; std::array<double, size_t(WheelBlur::Rows)> Zs{}; std::vector<float> Near; constexpr int Nx = 3, Ny = 2;
		for (int J = 0; J < WheelBlur::Rows; J++)
		{
			Near.clear(); double Facing[3] = {}, Tilts = 0, Count = 0; for (int I = 0; I < WheelBlur::Round; I++)
			{
				double C[3] = {}, Nt = 0, Nr = 0, Metal = 0, Rough = 0, Much = 0; for (int K = 0; K < Nx * Ny; K++)
				{
					const double A = (I + (K % Nx + .5) / Nx) / WheelBlur::Round * 6.283185307179586, R = Out.R0 + (Out.R1 - Out.R0) * (J + (K / Nx + .5) / Ny) / WheelBlur::Rows, Co = std::cos(A), Si = std::sin(A); const int X = std::clamp(int(R * Co * To + Side * .5), 0, Side - 1), Y = std::clamp(int(R * Si * To + Side * .5), 0, Side - 1); const Spot_& S = Seen[size_t(Y) * size_t(Side) + size_t(X)]; if (!S.bMetal) { continue; }
					Much++; for (int Q = 0; Q < 3; Q++) { C[Q] += double(S.C[Q]); } Metal += double(S.Metal); Rough += double(S.Rough); const double T = double(S.N[1]) * Co - double(S.N[0]) * Si, O = double(S.N[0]) * Co + double(S.N[1]) * Si; Nt += T; Nr += O; Facing[0] += T; Facing[1] += O; Tilts += T * T + O * O; Count++; Near.push_back(S.Z);
				}
				uint8_t* const P = &Out.Color[size_t((J * WheelBlur::Round + I) * 4)]; uint8_t* const Q = &Out.Is[size_t((J * WheelBlur::Round + I) * 4)]; constexpr double N = Nx * Ny; for (int K = 0; K < 3; K++) { P[K] = Byte8(ToSrgb(C[K] / N)); } P[3] = Byte8(Much / N); Q[0] = Byte8(.5 + Nt / N / 2); Q[1] = Byte8(.5 + Nr / N / 2); Q[2] = Byte8(Rough / N); Q[3] = Byte8(Metal / N);
			}
			Zs[size_t(J)] = -1e9; if (!Near.empty()) { const size_t K = std::min(Near.size() - 1, Near.size() * 9 / 10); std::nth_element(Near.begin(), Near.begin() + std::ptrdiff_t(K), Near.end()); Zs[size_t(J)] = double(Near[K]); } Out.Rough[size_t(J)] = Count > 0 ? float(std::sqrt(std::max(0., Tilts / Count - (Facing[0] * Facing[0] + Facing[1] * Facing[1]) / Count / Count))) : 0.f;
		}
		// The sheet: where the front of the metal lies, without steps; a row that is all gap lies where its neighbours do.
		double Last = 0; for (const double Q : Zs) if (Q > -1e8) { Last = Q; break; }
		for (double& Q : Zs) { if (Q > -1e8) { Last = Q; } else { Q = Last; } }
		for (int J = 0; J < WheelBlur::Rows; J++) { double Sum = 0, N = 0; for (int K = -3; K <= 3; K++) { if (J + K >= 0 && J + K < WheelBlur::Rows) { const double W = 4 - std::abs(K); Sum += Zs[size_t(J + K)] * W; N += W; } } Out.Z[size_t(J)] = float(Sum / N); }
		return Out;
	}
}
