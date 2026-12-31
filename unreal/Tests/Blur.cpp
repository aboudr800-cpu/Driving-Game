// g++ -std=c++20 -O2 -Iunreal/Source/ForARide unreal/Tests/Blur.cpp unreal/Source/ForARide/Wheels/{WheelBlur,WheelShape,WheelFit}.cpp unreal/Source/ForARide/Driving/{CarSpec,RideMath}.cpp -o blur && ./blur unreal/Data/Rims [folder for pictures]
// Fast wheels, for every rim there is: how much a wheel that turns seems to stand still, sharp and smeared; that nothing is lost on the way; and pictures of what the eye gets to see.
#include <chrono>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include "Wheels/WheelBlur.h"
using namespace Ride;

static int Checks = 0, Wrong = 0; static void Must(bool bGood, const std::string& What, double Is = 0) { Checks++; if (!bGood && Wrong++ < 24) std::printf("  WRONG %s: %g\n", What.c_str(), Is); }
static std::vector<uint8_t> File(const std::string& At) { std::ifstream I(At, std::ios::binary); return {std::istreambuf_iterator<char>(I), {}}; }
// How much of the ups and downs round the wheel is left at half way out, with so much smearing, 0 to 1.
static double Left(const WheelBlur& B, double Arc)
{
	const int N = WheelBlur::Round; double Sum = 0, All = 0; for (int J = 24; J < 56; J += 4) for (int K = 1; K < 60; K++) { double C = 0, S = 0; for (int I = 0; I < N; I++) { const double V = B.Color[size_t((J * N + I) * 4 + 3)] / 255., A = 6.283185307179586 * K * I / N; C += V * std::cos(A); S += V * std::sin(A); } const double P = C * C + S * S, X = 3.14159265358979 * K * Arc, F = X < 1e-6 ? 1 : std::sin(X) / X; All += P; Sum += P * F * F; } return All > 0 ? std::sqrt(Sum / All) : 0;
}
int main(int Many, char** Of)
{
	const std::string From = Many > 1 ? Of[1] : "unreal/Data/Rims", To = Many > 2 ? Of[2] : ""; const auto& L = RimStyles(); double Slow = 0, SlowToo = 0; std::vector<uint8_t> Cs, Ks; std::string Worst; double Most = 0; Caliper Cal; { const auto C = File(From + "/caliper_front.rim"); Must(Cal.Read(C.data(), C.size()), "the caliper"); }
	for (size_t K = 0; K < L.size(); K++)
	{
		RimFace Face; const auto Raw = File(From + "/" + L[K].Id + ".rim"); Must(Face.Read(Raw.data(), Raw.size()), L[K].Id); RimSet R; R.Style = int(K); R.End = StockEnds(int(K % 9)); R = CleanRims(int(K % 9), R); const Corner C = CornerOf(int(K % 9), &R, 0); WheelMesh M; BuildWheel(Face, &Cal, int(K), C, R.End[0], {}, false, K % 2 == 1, M);
		const auto T0 = std::chrono::steady_clock::now(); const WheelBlur B = BlurOf(M, int(K), {}, C.RimR - .012); Slow = std::max(Slow, std::chrono::duration<double>(std::chrono::steady_clock::now() - T0).count()); Must(bool(B), L[K].Id + ": nothing came of it"); double Cover = 0; for (size_t I = 3; I < B.Color.size(); I += 4) { Cover += B.Color[I] / 255.; } Cover /= double(B.Color.size() / 4); Must(Cover > .2 && Cover < 1, L[K].Id + ": how much is metal", Cover);
		for (int J = 0; J < WheelBlur::Rows; J++) { Must(std::abs(B.Z[size_t(J)]) < .2, L[K].Id + ": where the sheet lies", double(B.Z[size_t(J)])); if (J) Must(std::abs(B.Z[size_t(J)] - B.Z[size_t(J - 1)]) < .02f, L[K].Id + ": a step in the sheet", double(B.Z[size_t(J)] - B.Z[size_t(J - 1)])); }
		{ double Good = 0, Bad = 0; const WheelPiece& P = M[WheelPart::Face]; for (size_t T = 0; T + 2 < P.Corners.size(); T += 3) { const WheelPoint *A = &P.Points[size_t(P.Corners[T])], *Q = &P.Points[size_t(P.Corners[T + 1])], *E = &P.Points[size_t(P.Corners[T + 2])]; const double Area = double((Q->X - A->X) * (E->Y - A->Y) - (E->X - A->X) * (Q->Y - A->Y)); if (std::abs(A->Nz) > .7f) (Area * double(A->Nz) > 0 ? Good : Bad) += std::abs(Area); } Must(Good > Bad * 20, L[K].Id + ": corners do not go round against the clock", Bad); }
		// Smeared: as much metal in every row as before, a whole turn has no spokes at all, and a hundredth of one has nearly all of them.
		{ const auto T1 = std::chrono::steady_clock::now(); B.Smeared(Cs, Ks); SlowToo = std::max(SlowToo, std::chrono::duration<double>(std::chrono::steady_clock::now() - T1).count()); constexpr int N_ = WheelBlur::Round, W_ = WheelBlur::Wide; for (int J = 0; J < WheelBlur::Rows; J += 3) { double Was = 0; for (int I = 0; I < N_; I++) Was += B.Color[size_t((J * N_ + I) * 4 + 3)] / 255. / N_; for (int Q = 0; Q < WheelBlur::Steps; Q++) { double Is = 0, Lo = 1, Hi = 0; for (int I = 0; I < W_; I++) { double Gap = 1; for (int Z = 0; Z < WheelBlur::Sides; Z++) Gap *= 1 - Cs[size_t((((Z * WheelBlur::Steps + Q) * WheelBlur::Rows + J) * W_ + I) * 4 + 3)] / 255.; Is += (1 - Gap) / W_; Lo = std::min(Lo, 1 - Gap); Hi = std::max(Hi, 1 - Gap); } Must(std::abs(Is - Was) < .012, L[K].Id + ": metal lost on the way", Is - Was); if (Q == WheelBlur::Steps - 1) Must(Hi - Lo < .005, L[K].Id + ": a whole turn still has spokes", Hi - Lo); } } }
		// From the speed on at which the spokes jump by half a gap from one picture to the next, at 60 a second, hardly anything of them may be left.
		int N = 1; { double Best = 0; for (int Q = 3; Q < 41; Q++) { double P = 0; for (int J = 24; J < 56; J += 4) { double Co = 0, Si = 0; for (int I = 0; I < WheelBlur::Round; I++) { const double V = B.Color[size_t((J * WheelBlur::Round + I) * 4 + 3)] / 255., A = 6.283185307179586 * Q * I / WheelBlur::Round; Co += V * std::cos(A); Si += V * std::sin(A); } P += Co * Co + Si * Si; } if (P > Best * 3) { Best = P; N = Q; } } } // the coarsest pattern counts: pairs of spokes come round five times, not ten
		const double Speeds[] = {.5, 1, 1.5, 2}; for (const double Turn : Speeds) { const double Omega = Turn / N * 6.283185307179586 * 60, Is = Left(B, WheelBlur::Arc(Omega)); if (Turn >= 1 && Is > Most) { Most = Is; Worst = L[K].Id; } Must(Is < (Turn < 1 ? .5 : .3), L[K].Id + ": spokes left", Is); if (Turn >= 1 && N < 12) Must(WheelBlur::Shows(WheelBlur::Arc(Omega)) == 1, L[K].Id + ": the sheet is not there yet", N); }
		if (To.empty() || K % 5) continue; // the strip, sharp and at three speeds, as a round picture before a grey brake
		const int W = 300; const double Mph[] = {0, 15, 35, 70}; std::ofstream O(To + "/" + L[K].Id + ".ppm", std::ios::binary); O << "P6\n" << W * 4 << " " << W << "\n255\n"; for (int Y = 0; Y < W; Y++) for (const double S : Mph) for (int X = 0; X < W; X++)
		{
			const double Px = (X + .5) / W * 2 - 1, Py = 1 - (Y + .5) / W * 2, Rr = std::sqrt(Px * Px + Py * Py) * B.R1 * 1.02, A = std::atan2(Py, Px) / 6.283185307179586 + 2; double P[4] = {}; const double Behind = Rr > .11 && Rr < .19 ? .16 : .012; if (Rr < B.R1 && Rr > B.R0) { const double Arc = WheelBlur::Arc(S * .44704 / C.R); const int J = std::min(WheelBlur::Rows - 1, int((Rr - B.R0) / (B.R1 - B.R0) * WheelBlur::Rows)); for (int Q = 0; Q < 120; Q++) { const int I = int((A + ((Q + .5) / 120 - .5) * Arc) * WheelBlur::Round) % WheelBlur::Round; const uint8_t* V = &B.Color[size_t((J * WheelBlur::Round + I) * 4)]; for (int Z = 0; Z < 3; Z++) { P[Z] += std::pow(V[Z] / 255., 2.2) / 120; } P[3] += V[3] / 255. / 120; } } else if (Rr >= B.R1) P[3] = 0;
			for (int Z = 0; Z < 3; Z++) O.put(char(uint8_t(std::pow(std::min(1., P[Z] + (1 - P[3]) * Behind), 1 / 2.2) * 255)));
		}
	}
	std::printf("%zu rims, %.0f ms for the slowest; most of the spokes left where they would stand still: %.0f%% (%s); %.0f ms to smear\n%d checks, %d wrong\n", L.size(), Slow * 1000, Most * 100, Worst.c_str(), SlowToo * 1000, Checks, Wrong); return Wrong != 0;
}
