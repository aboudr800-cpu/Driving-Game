// Draws a UI/Sheet into a picture file as the graphics card will, triangle after triangle. For tests only.
#pragma once
#include <fstream>
#include "UI/Sheet.h"
namespace Ride
{
inline void Save(const Sheet& S, const std::string& To)
{
	const int W = int(S.Wide), H = int(S.High); std::vector<float> P(size_t(W * H * 3), 0.f); for (size_t K = 0; K + 2 < S.Index.size(); K += 3)
	{
		const Sheet::Corner* C[3] = {&S.Corners[S.Index[K]], &S.Corners[S.Index[K + 1]], &S.Corners[S.Index[K + 2]]}; const double Ax = C[0]->X, Ay = C[0]->Y, Bx = C[1]->X - C[0]->X, By = C[1]->Y - C[0]->Y, Cx = C[2]->X - C[0]->X, Cy = C[2]->Y - C[0]->Y, D = Bx * Cy - By * Cx; if (std::abs(D) < 1e-9) continue; const auto Lo = [&](double A, double B, double E) { return std::max(0, int(std::floor(std::min({A, B, E})))); }; const int X0 = Lo(C[0]->X, C[1]->X, C[2]->X), Y0 = Lo(C[0]->Y, C[1]->Y, C[2]->Y), X1 = std::min(W - 1, int(std::max({C[0]->X, C[1]->X, C[2]->X}))), Y1 = std::min(H - 1, int(std::max({C[0]->Y, C[1]->Y, C[2]->Y})));
		for (int Y = Y0; Y <= Y1; Y++) for (int X = X0; X <= X1; X++) { const double Px = X + .5 - Ax, Py = Y + .5 - Ay, U = (Px * Cy - Py * Cx) / D, V = (Bx * Py - By * Px) / D; if (U < 0 || V < 0 || U + V >= 1) continue; const double T = 1 - U - V; const auto M = [&](uint8_t A, uint8_t B, uint8_t E) { return float((A * T + B * U + E * V) / 255); }; const float A = M(C[0]->A, C[1]->A, C[2]->A), Col[3] = {M(C[0]->R, C[1]->R, C[2]->R), M(C[0]->G, C[1]->G, C[2]->G), M(C[0]->B, C[1]->B, C[2]->B)}; for (int E = 0; E < 3; E++) { float& Q = P[size_t((Y * W + X) * 3 + E)]; Q += (Col[E] - Q) * A; } }
	}
	std::ofstream F(To, std::ios::binary); F << "P6\n" << W << " " << H << "\n255\n"; for (const float V : P) F.put(char(uint8_t(std::lround(Clamp(double(V), 0, 1) * 255))));
}
}
