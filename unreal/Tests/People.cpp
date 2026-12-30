// People: somebody who stands as they were made has not turned a bone, and no stance turns a thigh or a shin round its own length: the front of the knee stays in front. Run by unreal/Saved/Tests.
#include <cmath>
#include <cstdio>
#include "People/Rig.h"
using namespace Ride;
int main(int Nr, char** Of)
{
	int Bad = 0; const Body& B = Man(); const auto N = [](Joint J) { return size_t(J); };
	const auto Look = [&](const char* What, const Poser& P, double Most)
	{
		for (const bool W : {false, true}) for (const Joint J : {Joint::ThighL, Joint::ShinL})
		{
			const Joint K = On(J, W), E = On(J == Joint::ThighL ? Joint::ShinL : Joint::FootL, W); const Vec Along = (B.At[N(E)] - B.At[N(K)]).Unit(), Now = (P.S.At[N(E)] - P.S.At[N(K)]).Unit(); const Quat& Q = P.S.Turn[N(K)];
			const double Off = std::acos(Clamp(Q.Turn(Along).Dot(Now), -1, 1)); double Round = 2 * std::atan2(Q.X * Along.X + Q.Y * Along.Y + Q.Z * Along.Z, Q.W); Round = std::abs(std::remainder(Round, 2 * Pi)) * 180 / Pi; const bool bOk = Off < .02 && Round < Most;
			if (!bOk) Bad++; if (!bOk || Most < 5) std::printf("  %s %s %s: %.0f degrees round its length, %.1f off its bone%s\n", What, W ? "right" : "left", J == Joint::ThighL ? "thigh" : "shin", Round, Off * 180 / Pi, bOk ? "" : "  WRONG");
		}
	};
	{ Poser P(B); for (const bool W : {false, true}) P.Step(W, B.At[N(On(Joint::FootL, W))], {}, {0, 0, -1}); Look("as made", P, 3); }
	{ Poser P(B); Stand(P, 1); Look("standing", P, 25); } { Poser P(B); SitLow(P, 1); Look("on a crate", P, 60); } { Poser P(B); LeanOn(P, 1); Look("leaning", P, 60); }
	for (int K = 0; K < 40; K++) { Poser P(B); Walk(P, {K * .1, K % 2 ? 1.4 : 4.5, 0, 0}, 1); Look("walking", P, 60); }
	struct Legs { const char* Who; std::array<Vec, 5> At; }; const Legs Real[] = { // as built from Epic's people: pelvis, left hip, knee, ankle, ball
		{"Guy1", {{{0.000, 0.982, -0.022}, {-0.091, 0.964, -0.022}, {-0.113, 0.510, -0.013}, {-0.131, 0.083, 0.003}, {-0.156, 0.009, -0.135}}}},
		{"Guy2", {{{-0.000, 0.938, -0.024}, {-0.106, 0.925, -0.028}, {-0.131, 0.476, -0.028}, {-0.147, 0.080, 0.007}, {-0.166, 0.010, -0.147}}}},
		{"Guy3", {{{-0.000, 0.963, -0.025}, {-0.095, 0.958, -0.028}, {-0.116, 0.507, -0.018}, {-0.134, 0.087, -0.002}, {-0.159, 0.011, -0.145}}}},
		{"Girl1", {{{-0.000, 0.917, -0.022}, {-0.100, 0.898, -0.022}, {-0.120, 0.472, -0.013}, {-0.138, 0.079, 0.002}, {-0.161, 0.011, -0.131}}}},
		{"Girl2", {{{0.000, 0.913, -0.025}, {-0.094, 0.895, -0.025}, {-0.114, 0.466, -0.017}, {-0.131, 0.072, -0.001}, {-0.154, 0.009, -0.132}}}},
		{"Clerk", {{{0.000, 0.927, -0.024}, {-0.099, 0.924, -0.026}, {-0.119, 0.491, -0.018}, {-0.137, 0.082, -0.002}, {-0.162, 0.009, -0.140}}}},
		{"Dealer", {{{-0.000, 0.924, -0.026}, {-0.100, 0.927, -0.030}, {-0.121, 0.493, -0.021}, {-0.139, 0.084, -0.005}, {-0.163, 0.010, -0.145}}}}};
	const auto Ease_ = [&](const char* Who, const Body& B) // at ease: nobody straddles, squats or stands on one foot in the air
	{
		for (int K = 0; K < 60; K++)
		{
			Poser P(B); Stand(P, K * 1.7); double Straight = 0; for (const bool W : {false, true})
			{
				const Vec H = P.S.At[N(On(Joint::ThighL, W))], Kn = P.S.At[N(On(Joint::ShinL, W))], F = P.S.At[N(On(Joint::FootL, W))]; const double Bent = std::acos(Clamp((Kn - H).Unit().Dot((F - Kn).Unit()), -1, 1)) * 180 / Pi; Straight = std::max(Straight, 180 - Bent);
				if (Bent > 32 || std::abs(F.Y - B.At[N(On(Joint::FootL, W))].Y) > .004 || std::abs(F.X) > .115 || Kn.Z > (H.Z + F.Z) / 2 + .005) { Bad++; std::printf("  %s standing at %.0f s, %s: knee bent %.0f, ankle %.3f to the side and %.3f high, knee %.3f\n", Who, K * 1.7, W ? "right" : "left", Bent, F.X, F.Y, Kn.Z - (H.Z + F.Z) / 2); }
			}
			if (Straight < 160) { Bad++; std::printf("  %s standing at %.0f s: neither leg carries, %.0f\n", Who, K * 1.7, Straight); }
		}
	};
	Ease_("the figure", B); for (const Legs& R : Real) { Body O = B; O.At[0] = R.At[0]; for (int I = 0; I < 4; I++) for (const bool W : {false, true}) { Vec V = R.At[size_t(I) + 1]; if (W) V.X = -V.X; O.At[N(On(Joint(int(Joint::ThighL) + I), W))] = V; } Ease_(R.Who, O); }
	if (Nr > 1) if (std::FILE* const F = std::fopen(Of[1], "w")) // pic file: every joint of a slow and a fast walk, and of standing, to draw them
	{
		for (int S = 0; S < 3; S++) for (int K = 0; K < 8; K++) { Poser P(B); if (S < 2) Walk(P, {K / 8., S ? 4.5 : 1.4, 0, 0}, 1); else Stand(P, K * 6); for (size_t J = 0; J < Joints; J++) std::fprintf(F, "%.3f %.3f %.3f ", P.S.At[J].X, P.S.At[J].Y, P.S.At[J].Z); std::fprintf(F, "\n"); }
		std::fclose(F);
	}
	std::printf("%d wrong\n", Bad); return Bad ? 1 : 0;
}
