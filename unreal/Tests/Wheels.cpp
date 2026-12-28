// Answers match_wheels.mjs: for every line of settings, what the workshop makes of them.
#include "Wheels/Handling.h"
#include <cstdio>
#include <iostream>
using namespace Ride;
static void Say(double V) { std::printf(" %.17g", V); }
static void Say(const RimSet& R) { for (const RimEnd& E : R.End) for (double V : {E.Size, E.Width, E.Concave, E.Spacing, E.Camber, E.Stretch, double(int(E.Kind))}) Say(V); }
static size_t Sum(const char* T) { size_t N = 0; for (; T && *T; T++) N = (N * 31 + size_t(*T)) % 1000003; return N; }
static void Say(const Limit& L) { Say(L.Min); Say(L.Max); Say(double(Sum(L.WhyMin))); Say(double(Sum(L.WhyMax))); }
int main()
{
	int Car, Style, Wide, Low, Kit; while (std::cin >> Car >> Style >> Wide >> Low >> Kit)
	{
		RimSet R; R.Style = Style; for (RimEnd& E : R.End) { int K; std::cin >> E.Size >> E.Width >> E.Concave >> E.Spacing >> E.Camber >> E.Stretch >> K; E.Kind = Tire(K); } const FitWith W{Wide != 0, Low != 0, Kit};
		const RimSet C = CleanRims(Car, R, W); Say(C); for (int E = 0; E < 2; E++) for (const RimSet* Of : {static_cast<const RimSet*>(&R), static_cast<const RimSet*>(nullptr)}) { const Corner O = CornerOf(Car, Of, E, W); for (double V : {O.R, O.TireWidth, O.TireWall, O.Well[0], O.Well[1], O.Well[2], O.Well[3], O.RimR, O.Size, O.RimWidth, O.Lip, O.Face, O.Depth, O.Hub, O.X, O.Camber, O.BrakeScale, O.BrakeZ, O.ClearArch, O.ClearInner, O.ClearBrake, O.ClearSteer, O.Poke, O.Gap, O.Drop, O.Lock}) Say(V); size_t N = 0; for (const std::string& T : O.Notes) N += Sum(T.c_str()); Say(double(N)); }
		for (int E = 0; E < 2; E++) { const EndLimits L = LimitsOf(Car, R, E, W); for (const Limit& Q : {L.Size, L.Width, L.Concave, L.Spacing, L.Camber, L.Stretch}) Say(Q); }
		{ const Limit L = RideLimits(Car, &C, W); Say(L.Min); Say(double(Sum(L.WhyMin))); } if (Style >= 0) { Say(Fresh(Car, Style, W)); for (int K = 0; K < 5; K++) { const Setup S = ReadySetup(Car, K, K % 2 ? &C : nullptr, W); Say(double(S.Rims.Style)); Say(S.Rims); Say(S.Ride); } }
		{ Mods M; M.bWide = W.bWide; M.bLowered = W.bLowered; const Figures F = FiguresOf(FittedOut(Cars()[size_t(Car)], M, &C, W)); for (double V : {F.Corner, F.Launch, F.Stop, F.Sharp, F.Slide}) Say(V); for (double V : BarsOf(F)) Say(V); }
		std::printf("\n");
	}
}
