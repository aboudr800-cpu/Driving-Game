// Checks the needles, twigs and pebbles: the same every time, lying on the ground and not above it, no broken triangles, and the carpet as thick as it has to be.  litter
#include <cstdio>
#include <cstring>
#include "../Source/ForARide/World/RideLitter.h"
using namespace Ride;

int main()
{
	int Bad = 0; const auto Look = [&](const char* What, int Nr, LitterMesh (*Make)(int), double Lift, double Tall, double Wide)
	{
		const LitterMesh M = Make(Nr), Again = Make(Nr); const auto Say = [&](bool bWrong, const char* Why, double V) { if (bWrong) { Bad++; std::printf("  %s %d: %s %.4f\n", What, Nr, Why, V); } }; Say(M.Points.size() != Again.Points.size() || std::memcmp(M.Points.data(), Again.Points.data(), M.Points.size() * sizeof(LitterPoint)), "different the second time", 0);
		double High = 0, Out = 0, Low = 0, Hang = 0; int Thin = 0, Turned = 0, Skew = 0; for (const LitterPoint& P : M.Points) { High = std::max(High, double(P.Y)); Low = std::min(Low, double(P.Y)); Out = std::max(Out, std::hypot(double(P.X), double(P.Z))); Skew += !(std::abs(std::sqrt(P.Nx * P.Nx + P.Ny * P.Ny + P.Nz * P.Nz) - 1) < .001f) || !(P.R > 0 && P.R < .7f && P.G > 0 && P.B > 0); }
		for (size_t K = 0; K < M.Pieces.size(); K++) { float L = 1e9f; for (size_t I = M.Pieces[K]; I < (K + 1 < M.Pieces.size() ? M.Pieces[K + 1] : M.Points.size()); I++) L = std::min(L, M.Points[I].Y); Hang = std::max(Hang, double(L)); }
		for (size_t K = 0; K < M.Corners.size(); K += 3) { const auto At = [&](size_t I) { const LitterPoint& P = M.Points[M.Corners[K + I]]; return Vec{P.X, P.Y, P.Z}; }; const Vec N = (At(1) - At(0)).Cross(At(2) - At(0)); Thin += N.Length() < 1e-11; const LitterPoint& P = M.Points[M.Corners[K]]; Turned += N.Dot({P.Nx, P.Ny, P.Nz}) < 0 && N.Length() > 1e-9; }
		Say(Hang > Lift, "a piece hangs above the ground by", Hang); Say(High > Tall, "too tall", High); Say(Low < -.09, "too deep", Low); Say(Out > Wide || Out < .35, "wrong width", Out); Say(Thin > 0, "empty triangles", Thin); Say(Skew > 0, "bad normals or colours", Skew); Say(Turned > (*What == 'p' ? 0 : int(M.Corners.size() / 300)), "triangles facing the wrong way", Turned);
		return M;
	};
	size_t Tris[3] = {}, Most = 0; double Cover = 0, Loose = 0; for (int N = 0; N < NeedlePatches; N++)
	{
		const LitterMesh M = Look("needles", N, MakeNeedles, N < ThickPatches ? .027 : .02, .075, .6); Tris[0] += M.Corners.size() / 3; Most = std::max(Most, M.Corners.size() / 3);
		// How much of the ground it hides, seen from above, within a square of 40 cm in the middle.
		constexpr int G = 400; std::vector<char> Hit(G * G); for (size_t K = 0; K < M.Corners.size(); K += 3) { double X[3], Z[3]; for (size_t I = 0; I < 3; I++) { X[I] = (double(M.Points[M.Corners[K + I]].X) + .2) * 1000; Z[I] = (double(M.Points[M.Corners[K + I]].Z) + .2) * 1000; } const double A = (X[1] - X[0]) * (Z[2] - Z[0]) - (Z[1] - Z[0]) * (X[2] - X[0]); if (std::abs(A) < 1e-9) continue; for (int J = std::max(0, int(std::min({Z[0], Z[1], Z[2]}))); J <= std::min(G - 1., std::max({Z[0], Z[1], Z[2]})); J++) for (int I = std::max(0, int(std::min({X[0], X[1], X[2]}))); I <= std::min(G - 1., std::max({X[0], X[1], X[2]})); I++) { const double U = ((I + .5 - X[0]) * (Z[2] - Z[0]) - (J + .5 - Z[0]) * (X[2] - X[0])) / A, V = ((X[1] - X[0]) * (J + .5 - Z[0]) - (Z[1] - Z[0]) * (I + .5 - X[0])) / A; if (U >= 0 && V >= 0 && U + V <= 1) Hit[size_t(J * G + I)] = 1; } }
		double C = 0; for (char H : Hit) C += H; (N < ThickPatches ? Cover : Loose) += C / (G * G) / (N < ThickPatches ? ThickPatches : StrayPatches);
	}
	for (int N = 0; N < TwigShapes; N++) Tris[1] += Look("twig", N, MakeTwig, .2, .22, .75).Corners.size() / 3;
	for (int N = 0; N < PebbleShapes; N++) Tris[2] += Look("pebbles", N, MakePebbles, 0, .2, .62).Corners.size() / 3;
	std::printf("%d wrong; triangles: needles %zu a patch (%zu at most), twigs %zu, pebbles %zu; one thick patch hides %.0f%% of the ground under its middle, a loose one %.0f%%\n", Bad, Tris[0] / size_t(NeedlePatches), Most, Tris[1] / size_t(TwigShapes), Tris[2] / size_t(PebbleShapes), Cover * 100, Loose * 100);
	return Bad || Cover < .55 || Loose > .25 ? 1 : 0;
}
