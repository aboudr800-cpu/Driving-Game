// Checks the sums behind the materials (unreal/Shaders/RideSurface.ush) over everything they can be given: no colour out of range, normals of length 1, darker and smoother when wet, the lines still lines.  surface
#include <cstdio>
#include <random>
#include "ShaderLike.h"
using namespace Surface;

int main()
{
	std::mt19937 Rnd(5); const auto R = [&](float A = 0, float B = 1) { return A + (B - A) * float(Rnd() / 4294967296.0); }; const auto R4 = [&] { return float4{R(), R(), R(), R()}; }; int Bad = 0; const float3 Mean(.05f, .045f, .04f);
	const auto Good = [&](const char* What, float3 C, float3 N, float Rough, float Spec, float Shade) { const float L = N.x * N.x + N.y * N.y + N.z * N.z; const bool bOk = C.x >= 0 && C.y >= 0 && C.z >= 0 && C.x < 1.3f && C.y < 1.3f && C.z < 1.3f && std::abs(L - 1) < 1e-3f && N.z > .2f && Rough >= .05f && Rough <= 1 && Spec >= 0 && Spec <= .5001f && Shade >= 0 && Shade <= 1.001f; if (!bOk && Bad++ < 5) std::printf("  %s: colour %.3f %.3f %.3f normal %.2f %.2f %.2f rough %.2f spec %.2f shade %.2f\n", What, double(C.x), double(C.y), double(C.z), double(N.x), double(N.y), double(N.z), double(Rough), double(Spec), double(Shade)); };
	double Dry = 0, Damp = 0, Pour = 0, DryR = 0, DampR = 0, PourR = 0, White = 0, Road = 0, Whole = 0; constexpr int Many = 60000; int Order = 0;
	for (int K = 0; K < Many; K++)
	{
		const float U = R(-16, 16), Edge = R(-6, .2f), Age = R(), Lane = R(1.8f, 3.3f); const bool bWide = K % 2; const float Lum = R(.02f, .08f); const float4 Gc{Lum, Lum * .9f, Lum * .8f, R()}, Gm = R4(), Fc{Lum, Lum, Lum, R()}, We{R() < .1f ? R() : 0, R() < .1f ? R() : 0, R(), R()}, Mac = R4();
		float3 N[3], C[3]; float Ro[3], Sp[3], Sh[3], Hi[3]; const float Wets[3] = {0, .42f, 1}; for (int W = 0; W < 3; W++) { C[W] = Asphalt(U, Edge, Gc, Gm, Fc, We, Mac, Mean, Lane, bWide ? 3.6f : 0, bWide ? 3.f : 1.f, Age, Wets[W], N[W], Ro[W], Sp[W], Sh[W], Hi[W]); Good("asphalt", C[W], N[W], Ro[W], Sp[W], Sh[W]); }
		Order += Grey(C[1]) > Grey(C[0]) + 1e-5f || Ro[2] > Ro[0] + 1e-5f; Dry += double(Grey(C[0])); Damp += double(Grey(C[1])); Pour += double(Grey(C[2])); DryR += double(Ro[0]); DampR += double(Ro[1]); PourR += double(Ro[2]); Road += double(Grey(C[1]));
		const float Side = R(-.7f, .7f); float Keep; const float3 P = Paint(C[1], float3(.62f, .6f, .54f), Side, Gc, We, Mac, .3f, .35f, .42f, N[1], Ro[1], Sp[1], Sh[1], Keep); Good("paint", P, N[1], Ro[1], Sp[1], Sh[1]); White += double(Grey(P)); Whole += double(Keep);
		const float4 L[10] = {R4(), R4(), R4(), R4(), R4(), R4(), R4(), R4(), R4(), R4()}; const float3 G(.5f, .5f, .5f); float A, B, D, E, S; const float Wd = R(), Up = R(.2f, 1), Eg = R(0, 60), Hg = R(-2, 300); Ground(Wd, Up, Eg, Hg, Mac, R(), R(), R(), R(), R(), A, B, D, E, S); if (std::abs(A + B + D + E + S - 1) > 1e-4f || std::min({A, B, D, E, S}) < 0) { if (Bad++ < 5) std::printf("  ground: shares %.3f %.3f %.3f %.3f %.3f\n", double(A), double(B), double(D), double(E), double(S)); }
		float3 Nl; float Rl, Sl, Al; const float3 Cl = Land(Wd, Up, Eg, Hg, Mac, L[0], L[1], L[2], L[3], L[4], L[5], L[6], L[7], L[8], L[9], G, G, G, G, G, R(), Nl, Rl, Sl, Al); Good("land", Cl, Nl, Rl, Sl, Al);
		float3 Nb; float Rb, Sb, Ab, Mb; const float3 Cb = Built(L[0], L[1], G, float3(.26f, .25f, .23f), Mac, R(), R(), R(), Nb, Rb, Sb, Ab); Good("built", Cb, Nb, Rb, Sb, Ab); const float3 Cs = Steel(Mac, We, R(), Rb, Mb); Good("steel", Cs, float3(0, 0, 1), Rb, Mb * .5f, 1);
		float3 Th; const float3 Lf = Leaf(L[2], R(), R(), Rb, Sb, Th); Good("leaf", Lf, float3(0, 0, 1), Rb, Sb, 1); Good("through a leaf", Th, float3(0, 0, 1), Rb, Sb, 1); const float3 Bk = Bark(L[3], L[4], R(), R(), R(0, 30), Mac, R(), R(), Nb, Rb, Sb, Ab); Good("bark", Bk, Nb, Rb, Sb, Ab);
		float Mt, Rt, Ct, Kt; const float3 Cc = CarPart(float3(R(), R(), R()), R(), R(), R(), R(0, 1.6f), R(), Mac, R(), Mt, Rt, Ct, Kt); Good("car", Cc, float3(0, 0, 1), Rt, Mt * .5f, Ct); Good("varnish", Cc, float3(0, 0, 1), std::max(Kt, .05f), 0, 1); const float3 Ty = Tyre(Cc, Mac, R(), Rt); Good("tyre", Ty, float3(0, 0, 1), Rt, 0, 1); const float Pn = Pane(R(), R(), R(0, 1.6f), R(), Mac); if (!(Pn >= 0 && Pn <= 1) && Bad++ < 5) std::printf("  glass %.2f\n", double(Pn));
	}
	// In the woods it is needles, on a cliff rock, in a clearing moss, against the asphalt gravel.
	const auto Most = [&](float Woods, float Up, float Edge) { double S[5] = {}; for (int K = 0; K < 4000; K++) { float A[5]; Ground(Woods, Up, Edge, 100, R4(), R(), R(), R(), R(), R(), A[0], A[1], A[2], A[3], A[4]); for (int I = 0; I < 5; I++) S[I] += double(A[I]) / 4000; } S[1] += S[0]; return int(std::max_element(S + 1, S + 5) - S); };
	const bool bPlaces = Most(1, .98f, 4) == 1 && Most(0, .98f, 30) == 2 && Most(1, .98f, .02f) == 3 && Most(1, .5f, 20) == 4; if (!bPlaces) std::puts("  the ground is not what it should be somewhere"); const double N = Many;
	std::printf("%d wrong, %d not darker or smoother when wet; asphalt is %.3f bright dry, %.3f damp, %.3f streaming, its roughness %.2f, %.2f, %.2f; a damp white line %.2f, %.0f%% of it whole\n", Bad, Order, Dry / N, Damp / N, Pour / N, DryR / N, DampR / N, PourR / N, White / N, 100 * Whole / N);
	return Bad || Order || !bPlaces || Damp > Dry * .8 || DampR > DryR * .85 || PourR > DampR * .8 || White < Road * 5 ? 1 : 0;
}
