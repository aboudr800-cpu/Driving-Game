#include "Touch.h"

namespace Ride
{
	static double YawOf(const CarPhysics& C) { return std::atan2(-C.Fwd.X, -C.Fwd.Z); }

	void Shape::Put(const std::vector<Pair>& Hull, double AtX, double AtZ, double Yaw, double Hw, double Hl)
	{
		const double S = std::sin(Yaw), C = std::cos(Yaw); X = AtX; Z = AtZ; Reach = std::hypot(Hw, Hl); N = 0; const auto Add = [&](double U, double V) { if (N < int(P.size())) P[size_t(N++)] = {X + U * C + V * S, Z - U * S + V * C}; };
		if (Hull.empty()) { Add(Hw, -Hl); Add(Hw, Hl); Add(-Hw, Hl); Add(-Hw, -Hl); } else for (const Pair& Q : Hull) Add(Q[0], Q[1]);
	}
	void Shape::Put(const CarPhysics& Car)
	{
		const CarSpec& Q = Car.S; const double Yaw = YawOf(Car), S = std::sin(Yaw), C = std::cos(Yaw), Back = Q.Wheelbase * (Q.FrontWeight - .5); if (Q.HalfOutline.empty()) { Put({}, Car.Pos.X, Car.Pos.Z, Yaw, Q.Width / 2, Q.Length / 2); return; }
		X = Car.Pos.X; Z = Car.Pos.Z; Reach = std::hypot(Q.Width / 2, Q.Length / 2); N = 0; const auto Add = [&](double U, double V) { if (N < int(P.size())) P[size_t(N++)] = {X + U * C + V * S, Z - U * S + V * C}; };
		for (const Pair& O : Q.HalfOutline) Add(O[0], O[1] + Back);
		for (size_t I = Q.HalfOutline.size(); I-- > 0;) if (Q.HalfOutline[I][0] > .001) Add(-Q.HalfOutline[I][0], Q.HalfOutline[I][1] + Back);
	}
	void Shape::Move(double Dx, double Dz) { X += Dx; Z += Dz; for (int I = 0; I < N; I++) { P[size_t(I)][0] += Dx; P[size_t(I)][1] += Dz; } }

	static bool Holds(const Shape& O, double X, double Z)
	{
		double Side = 0; for (int I = 0; I < O.N; I++) { const Pair &P = O.P[size_t(I)], &Q = O.P[size_t((I + 1) % O.N)]; const double D = (Q[0] - P[0]) * (Z - P[1]) - (Q[1] - P[1]) * (X - P[0]); if (std::abs(D) < .01) continue; if (Side != 0 && D * Side < 0) return false; Side = D; }
		return true;
	}

	// The same sum as Traffic::Overlap, which is private to the traffic.
	Overlapping Overlap(const Shape& A, const Shape& B)
	{
		const double R = A.Reach + B.Reach + 1; if ((A.X - B.X) * (A.X - B.X) + (A.Z - B.Z) * (A.Z - B.Z) > R * R) return {}; double Depth = 1e9, Nx = 0, Nz = 0;
		for (const Shape* O : {&A, &B}) for (int I = 0; I < O->N; I++)
		{
			const Pair &U = O->P[size_t(I)], &V = O->P[size_t((I + 1) % O->N)]; double X = V[1] - U[1], Z = U[0] - V[0]; const double L = std::hypot(X, Z); if (L < 1e-4) continue; X /= L; Z /= L; double A0 = 1e9, A1 = -1e9, B0 = 1e9, B1 = -1e9;
			for (int K = 0; K < A.N; K++) { const double D = A.P[size_t(K)][0] * X + A.P[size_t(K)][1] * Z; A0 = std::min(A0, D); A1 = std::max(A1, D); }
			for (int K = 0; K < B.N; K++) { const double D = B.P[size_t(K)][0] * X + B.P[size_t(K)][1] * Z; B0 = std::min(B0, D); B1 = std::max(B1, D); }
			const double On = A1 - B0, Back = B1 - A0; if (On <= 0 || Back <= 0) return {}; if (On < Depth) { Depth = On; Nx = X; Nz = Z; } if (Back < Depth) { Depth = Back; Nx = -X; Nz = -Z; }
		}
		// They touch where A reaches furthest towards B and B towards A, averaged over whatever lies flat against the other.
		double X = 0, Z = 0; int N = 0; for (const auto& [U, V] : {std::pair{&A, &B}, std::pair{&B, &A}}) for (int K = 0; K < U->N; K++) { const Pair& W = U->P[size_t(K)]; if (Holds(*V, W[0], W[1])) { X += W[0]; Z += W[1]; N++; } }
		if (!N) for (const auto& [O, S] : {std::pair{&A, 1.}, std::pair{&B, -1.}}) { double Best = -1e9; Pair Top{}; for (int K = 0; K < O->N; K++) { const Pair& W = O->P[size_t(K)]; const double D = (W[0] * Nx + W[1] * Nz) * S; if (D > Best) { Best = D; Top = W; } } X += Top[0]; Z += Top[1]; N++; }
		return {true, Depth, Nx, Nz, X / N, Z / N};
	}

	double Collide(CarPhysics& A, CarPhysics& B)
	{
		const double Reach = (A.S.Length + B.S.Length) / 2 + .6, Dx = B.Pos.X - A.Pos.X, Dz = B.Pos.Z - A.Pos.Z; if (Dx * Dx + Dz * Dz > Reach * Reach || std::abs(A.Pos.Y - B.Pos.Y) > 1.6) return 0;
		Shape Sa, Sb; Sa.Put(A); Sb.Put(B); const Overlapping H = Overlap(Sa, Sb); if (!H.bHit) return 0;
		const double M = A.S.Mass, N = B.S.Mass, I = A.TurningInertia(), K = B.TurningInertia(), Share = N / (M + N), Give = std::min(H.Depth, .25); A.Pos.X -= H.Nx * Give * Share; A.Pos.Z -= H.Nz * Give * Share; B.Pos.X += H.Nx * Give * (1 - Share); B.Pos.Z += H.Nz * Give * (1 - Share);
		double Ax = H.X - A.Pos.X, Az = H.Z - A.Pos.Z, Bx = H.X - B.Pos.X, Bz = H.Z - B.Pos.Z; const double Vx = A.Vel.X + A.Ang.Y * Az - B.Vel.X - B.Ang.Y * Bz, Vz = A.Vel.Z - A.Ang.Y * Ax - B.Vel.Z + B.Ang.Y * Bx, Into = Vx * H.Nx + Vz * H.Nz; if (Into <= 0) return 0;
		if (Into < 1.5) { const double Q = .4 + .4 * Into; Ax *= Q; Az *= Q; Bx *= Q; Bz *= Q; } // a light brush leans on the other car instead of spinning both
		const double Ra = Az * H.Nx - Ax * H.Nz, Rb = Bz * H.Nx - Bx * H.Nz, Inv = 1 / M + Ra * Ra / I + 1 / N + Rb * Rb / K, J = Into * 1.12 / Inv; double Tx = Vx - Into * H.Nx, Tz = Vz - Into * H.Nz; const double L = std::hypot(Tx, Tz), F = L > .01 ? std::min(.2 * J, L * .3 / Inv) / L : 0; Tx = -Tx * F - H.Nx * J; Tz = -Tz * F - H.Nz * J;
		A.Vel.X += Tx / M; A.Vel.Z += Tz / M; A.Ang.Y += (Az * Tx - Ax * Tz) / I; B.Vel.X -= Tx / N; B.Vel.Z -= Tz / N; B.Ang.Y -= (Bz * Tx - Bx * Tz) / K; A.Hit = std::max(A.Hit, Into); B.Hit = std::max(B.Hit, Into); return Into;
	}
}
