// Checks the sums behind the materials (unreal/Shaders/RideSurface.ush) over everything they can be given: no colour out of range, normals of length 1, darker and smoother when wet, the lines still lines.  surface
#include <cstdio>
#include <random>
#include "ShaderLike.h"
using namespace Surface;

int main()
{
	std::mt19937 Rnd(5); const auto R = [&](float A = 0, float B = 1) { return A + (B - A) * float(Rnd() / 4294967296.0); }; const auto R4 = [&] { return float4{R(), R(), R(), R()}; }; int Bad = 0; const float3 Mean(.05f, .045f, .04f);
	const auto Good = [&](const char* What, float3 C, float3 N, float Rough, float Spec, float Shade) { const float L = N.x * N.x + N.y * N.y + N.z * N.z; const bool bOk = C.x >= 0 && C.y >= 0 && C.z >= 0 && C.x < 1.3f && C.y < 1.3f && C.z < 1.3f && std::abs(L - 1) < 1e-3f && N.z > .2f && Rough >= .05f && Rough <= 1 && Spec >= 0 && Spec <= .5001f && Shade >= 0 && Shade <= 1.001f; if (!bOk && Bad++ < 5) std::printf("  %s: colour %.3f %.3f %.3f normal %.2f %.2f %.2f rough %.2f spec %.2f shade %.2f\n", What, double(C.x), double(C.y), double(C.z), double(N.x), double(N.y), double(N.z), double(Rough), double(Spec), double(Shade)); };
	{ // brushed and turned rims: hair lines close up, an even sheen from afar, never patches wider than a few millimetres; no seam where the angle starts again
		double Sum = 0; float Far_ = 0, Low = 1, High = 0, Patch = 0; for (int K = 0; K < 60000; K++)
		{
			const float T = R() < .5f ? 1.f : 0.f, Rr = R(6, 25), A = R(0, 6.2831853f), Y = R(-8, 8); const auto At_ = [&](float Q, float B) { return float3(Q * std::cos(B), Y, Q * std::sin(B)); }; const float V = Brush(At_(Rr, A), T, 25, 0); Sum += double(V); Low = std::min(Low, V); High = std::max(High, V); Far_ = std::max(Far_, std::abs(Brush(At_(Rr, A), T, 25, .7f) - .5f));
			if (K % 60 == 0) { const bool bRings = T > .5f || Rr > 22.6f; float Mean_ = 0; for (int N = 0; N < 64; N++) { const float O = 1.5f * (float(N) / 64 - .5f); Mean_ += (bRings ? Brush(At_(Rr + O, A), 1, 99, 0) : Brush(At_(Rr, A + O / Rr), 0, 99, 0)) / 64; } Patch = std::max(Patch, std::abs(Mean_ - .5f)); } // what is left over 15 mm across the lines
		}
		const float Seam = std::abs(Brush(float3(-20, 0, 1e-4f), 0, 25, 0) - Brush(float3(-20, 0, -1e-4f), 0, 25, 0)); const bool bOk = std::abs(Sum / 60000 - .5) < .01 && Low >= 0 && High <= 1 && High - Low > .5f && Far_ < 1e-4f && Patch < .2f && Seam < .02f; if (!bOk) Bad++; std::printf("rims: mean %.3f, %.2f to %.2f, patches %.3f, from afar %.4f, seam %.4f%s\n", Sum / 60000, double(Low), double(High), double(Patch), double(Far_), double(Seam), bOk ? "" : "  WRONG");
	}
	double Dry = 0, Damp = 0, Pour = 0, DryR = 0, DampR = 0, PourR = 0, White = 0, Road = 0, Whole = 0; constexpr int Many = 60000; int Order = 0;
	{ // a race track: rubber, kerbs, gravel
		double Bare = 0, Dark = 0; int Stray = 0; for (int K = 0; K < 60000; K++)
		{
			const float4 Gc{.05f, .048f, .045f, R()}, Gm = R4(), Mac = R4(), Pc{R(.1f, .8f), R(.1f, .8f), R(.1f, .8f), R()}; const float U = R(-7, 7), V = R(0, 6400), Line = K % 3 ? R(-5.5f, 5.5f) : 104.6f, Much = R(), Wet = R(); float3 N(R(-.4f, .4f), R(-.4f, .4f), 1), C(.03f, .03f, .03f); N = normalize(N); float Ro = .85f, Sp = .5f, Sh = .9f; const float3 Q = Rubbered(C, U, V, Line, Much, R(0, 90), Gc, Mac, N, Ro, Sp, Sh); Good("rubber", Q, N, Ro, Sp, Sh); const float Off = std::abs((K % 3 ? U : std::abs(U)) - (K % 3 ? Line : 4.6f)); if (Off > 9 && Q.x < .0298f && !(K % 3 == 0)) Stray++; if (Off < .8f && Much > .8f) { Dark += double(Q.x); Bare++; }
			float N0 = Streaks(U, V / 8, 8), N1 = Streaks(U, V / 8 + 8, 8); if (std::abs(N0 - N1) > 2e-2f && Bad++ < 5) std::printf("  the streaks do not repeat after 64 m: %.4f %.4f\n", double(N0), double(N1));
			float3 A, B; float X, Y, Z; const float3 Kc = KerbStone(R(0, 1.35f), V, R(), Gc, Gm, Mac, Wet, A, X, Y, Z); Good("kerb", Kc, A, X, Y, Z); const float3 Bc = GravelBed(U, V, R(0, 9), Pc, Gm, float3(.45f, .4f, .32f), Mac, Wet, B, X, Y, Z); Good("gravel", Bc, B, X, Y, Z);
		}
		std::printf("rubber on the racing line leaves %.2f of the asphalt's light\n", Dark / Bare / .03); if (Dark / Bare > .03 * .72 || Stray > 100) { std::printf("  too little rubber on the line or too much beside it: %d\n", Stray); Bad++; }
	}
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
	// Wheels: metal and rubber stay in range, the road presses a tire flat and no deeper, and nothing of it stands out through a fender.
	double Deepest = 0, Outside = 0; for (int K = 0; K < Many; K++)
	{
		float M, Ro, Co, Cr, Sh; const float3 Rc = Rim(float3(R(), R(), R()), R(), R(.03f, .7f), R(), R(0, .45f), R(), R() < .2f ? 1.f : 0.f, R() < .3f ? 1.f : 0.f, float3(R(), R(), R()), R4(), R(-1, 40), R(), R(), Brush(float3(R(-25, 25), R(-10, 10), R(-25, 25)), R() < .5f ? 1.f : 0.f, 25, R(0, .5f)), R(0, .8f), R(0, .4f), R4(), R(), M, Ro, Co, Cr, Sh); Good("rim", Rc, float3(0, 0, 1), Ro, M * .5f, Sh); const float3 Ru = Rubber(R4(), R4(), R(0, .8f), R(0, .4f), R4(), R(), Ro, Sh); Good("rubber", Ru, float3(0, 0, 1), Ro, 0, Sh);
		const float Ra = R(.30f, .39f), Ri = Ra - R(.05f, .13f), A = R(0, 6.2832f), T = R(0, 6.2832f), H = R(-.14f, .14f), Ca = std::cos(A), Sa = std::sin(A), Sink = R(.002f, .012f), Q = R() < .5f ? Ra : R(Ri, Ra), Ar = Ra - R(-.03f, .05f), Hx = R(.7f, .9f); const float3 At(std::cos(T) * Q, H, std::sin(T) * Q); // spun by A about its axle: the car's axes as the wheel sees them
		const float4 Up{Sa, 0, Ca, 0}, Back{-Ca, 0, Sa, 0}, Side{0, 1, 0, Hx}, Load{-Sa, 0, -Ca, Sink}, Well{Hx + R(.0f, .1f), Hx + R(-.02f, .08f), 0, 0}; const float3 D = TyreMove(At, Up, Back, Side, Load, Well, float4{Ra, Ri, Ar, 0}), P = At + D; const float Low = -(P.x * Up.x + P.z * Up.z); Deepest = std::max(Deepest, double(Low - (Ra - Sink)));
		const float Y = P.x * Up.x + P.z * Up.z, Z = P.x * Back.x + P.z * Back.z, Over = std::sqrt(Y * Y + Z * Z) - Ar; if (Over > .007f && Y > -.1f) Outside = std::max(Outside, double(P.y + Hx - (Well.x + (Well.y - Well.x) * std::clamp((Over - .008f) / .056f, 0.f, 1.f)))); const float L = std::sqrt(D.x * D.x + D.y * D.y + D.z * D.z); if (!(L < .4f)) Bad++;
	}
	std::printf("a tire goes %.1f mm into the road at most, and stands %.1f mm out of a fender\n", Deepest * 1000, Outside * 1000); if (Deepest > .0015 || Outside > .003) Bad++;
	// In the woods it is needles, on a cliff rock, in a clearing moss, against the asphalt gravel.
	const auto Most = [&](float Woods, float Up, float Edge) { double S[5] = {}; for (int K = 0; K < 4000; K++) { float A[5]; Ground(Woods, Up, Edge, 100, R4(), R(), R(), R(), R(), R(), A[0], A[1], A[2], A[3], A[4]); for (int I = 0; I < 5; I++) S[I] += double(A[I]) / 4000; } S[1] += S[0]; return int(std::max_element(S + 1, S + 5) - S); };
	const bool bPlaces = Most(1, .98f, 4) == 1 && Most(0, .98f, 30) == 2 && Most(1, .98f, .02f) == 3 && Most(1, .5f, 20) == 4; if (!bPlaces) std::puts("  the ground is not what it should be somewhere"); const double N = Many;
	std::printf("%d wrong, %d not darker or smoother when wet; asphalt is %.3f bright dry, %.3f damp, %.3f streaming, its roughness %.2f, %.2f, %.2f; a damp white line %.2f, %.0f%% of it whole\n", Bad, Order, Dry / N, Damp / N, Pour / N, DryR / N, DampR / N, PourR / N, White / N, 100 * Whole / N);
	return Bad || Order || !bPlaces || Damp > Dry * .8 || DampR > DryR * .85 || PourR > DampR * .8 || White < Road * 5 ? 1 : 0;
}
