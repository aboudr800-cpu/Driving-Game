#include "Cones.h"
#include <algorithm>
#include <cmath>

namespace Ride
{
	ConeMesh MakeCone(int Round)
	{
		ConeMesh M; const auto Lathe = [&](std::initializer_list<Pair> Line, int Part) { const std::vector<Pair> L = Line; double Along = 0; for (size_t I = 0; I + 1 < L.size(); I++) { const double Dr = L[I + 1][0] - L[I][0], Dy = L[I + 1][1] - L[I][1], Long = std::hypot(Dr, Dy); const int From = int(M.Points.size()); for (int K = 0; K <= Round; K++) { const double A = 2 * Pi * K / Round, C = std::cos(A), S = std::sin(A); for (const size_t E : {I, I + 1}) M.Points.push_back({{C * L[E][0], L[E][1], S * L[E][0]}, {C * Dy / Long, -Dr / Long, S * Dy / Long}, double(K) / Round, Along + (E > I ? Long : 0), Part}); } Along += Long; for (int K = 0; K < Round; K++) { const int P = From + K * 2; for (const int Q : {P, P + 1, P + 2, P + 2, P + 1, P + 3}) M.Corners.push_back(Q); } } };
		Lathe({{.168, .036}, {.150, .046}, {.1135, .28}}, 0); Lathe({{.1135, .28}, {.1150, .282}, {.0780, .478}, {.0765, .48}}, 1); Lathe({{.0765, .48}, {.036, .70}, {.031, .712}, {.024, .714}, {.021, .706}, {.020, .60}}, 0); // open at the top, as real ones are
		const double B = .21, H = .036, R = .03; const auto Rim = [&](double Y, double In) { std::vector<Vec> P; for (int Q = 0; Q < 4; Q++) for (int K = 0; K <= 4; K++) { const double A = (Q + K / 4.) * Pi / 2, Cx = (Q == 0 || Q == 3 ? 1 : -1) * (B - R), Cz = (Q < 2 ? 1 : -1) * (B - R); P.push_back({Cx + std::cos(A) * (R - In), Y, Cz + std::sin(A) * (R - In)}); } return P; };
		const auto Band = [&](const std::vector<Vec>& Low, const std::vector<Vec>& High, bool bFlat) { const int N = int(Low.size()), From = int(M.Points.size()); for (int K = 0; K <= N; K++) { const Vec &A = Low[size_t(K % N)], &C = High[size_t(K % N)]; const Vec Nm = bFlat ? Vec{0, 1, 0} : Vec{A.X - Sign(A.X) * (B - R), 0, A.Z - Sign(A.Z) * (B - R)}.Unit(); M.Points.push_back({A, Nm, A.X, A.Z, 2}); M.Points.push_back({C, Nm, C.X, C.Z + .05, 2}); } for (int K = 0; K < N; K++) { const int P = From + K * 2; for (const int Q : {P, P + 1, P + 2, P + 2, P + 1, P + 3}) M.Corners.push_back(Q); } };
		Band(Rim(0, 0), Rim(H - .005, 0), false); Band(Rim(H - .005, 0), Rim(H, .005), false); std::vector<Vec> Ring = Rim(H, .005), Round_; for (const Vec& P : Ring) { const double L = std::hypot(P.X, P.Z); Round_.push_back({P.X / L * .16, H + .002, P.Z / L * .16}); } Band(Ring, Round_, true); return M;
	}
	void YardCones::Open(const Vec& Y) { All.clear(); const auto Add = [&](double X, double Z) { One C; C.Home = C.At = Y + Vec{X, 0, Z}; All.push_back(C); }; for (int I = 0; I < 9; I++) Add(-30 + I * 7, 34 - std::abs(I - 4) * 1.6); for (int I = 0; I < 12; I++) { const double A = I / 12. * Pi * 2; Add(std::cos(A) * 17, std::sin(A) * 17); } }
	void YardCones::Reset() { for (One& C : All) { C.At = C.Home; C.Turn = {}; C.Vel = C.Spin = {}; C.bLoose = false; } }
	double YardCones::Step(double Dt, const std::vector<const CarPhysics*>& Cars, const std::function<double(double, double)>& Height)
	{
		double Struck = 0; for (One& C : All)
		{
			bool bHit = false; for (const CarPhysics* Car : Cars)
			{
				if (!Car) continue; const Vec D = C.At - Car->Pos; if (std::abs(D.X) > 8 || std::abs(D.Z) > 8) continue; const double X = D.Dot(Car->Right), Z = D.Dot(Car->Fwd), V = Car->Vel.Length(); if (std::abs(X) >= Car->S.Width / 2 + .16 || std::abs(Z) >= Car->S.Length / 2 + .16 || V <= .5 || std::abs(D.Y) >= 1.5) continue; bHit = true;
				if (!C.bHit) { Struck = std::max(Struck, V); C.Vel = Car->Vel * 1.12 + Car->Right * (Sign(X) * 2); C.Vel.Y = 1.2 + V * .09; C.Spin = Vec{Random() - .5, Random() - .5, Random() - .5} * 14; C.bLoose = true; }
			}
			C.bHit = bHit; if (!C.bLoose) continue; C.Vel.Y -= Gravity * Dt; C.At += C.Vel * Dt; if (const double S = C.Spin.Length(); S > .01) C.Turn = (Quat::About(C.Spin * (1 / S), S * Dt) * C.Turn).Unit();
			const double H = Height(C.At.X, C.At.Z), Up = C.Turn.Turn({0, 1, 0}).Y, Low = H + .15 * std::sqrt(std::max(0., 1 - Up * Up)) + (Up < 0 ? -.7 * Up : 0); if (C.At.Y < Low) { C.At.Y = Low; C.Vel.Y = std::abs(C.Vel.Y) * .3; const double K = std::max(0., 1 - Dt * 5); C.Vel.X *= K; C.Vel.Z *= K; C.Spin *= K; if (C.Vel.Length() < .3) C.bLoose = false; } // its foot on the ground, or lying on its side
		}
		return Struck;
	}
}
