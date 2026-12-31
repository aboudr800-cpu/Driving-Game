// Somebody at the wheel of each car: do the hands reach the rim and stay on it, do the feet reach the pedals, do arms and legs keep a human shape, whatever the wheel does? And with a folder: pictures of it. `hands` as the first word prints what match_hands.mjs compares with the browser game.
//   g++ -std=c++20 -O2 -Iunreal/Source/ForARide unreal/Tests/AtWheel.cpp unreal/Source/ForARide/People/*.cpp unreal/Source/ForARide/Driving/RideMath.cpp unreal/Source/ForARide/UI/Sheet.cpp -o atwheel && ./atwheel <folder>
#include <cmath>
#include <cstdio>
#include <cstring>
#include "People/AtWheel.h"
#include "Raster.h"
using namespace Ride;
static int Checks = 0, Bad = 0; static void Is(bool bOk, const char* What, const char* Car, double V) { Checks++; if (!bOk && Bad++ < 24) std::printf("  wrong: %s %s %.3f\n", Car, What, V); }
struct Place_ { const char* Car; Vec At, Axis; }; static const Place_ Cars[] = {{"gt2rs", {-.3363, .832, -.2369}, {0, .2789, .9603}}, {"gtd", {-.3703, .8865, -.1422}, {.0032, .3618, .9323}}, {"m4", {-.3755, .8737, -.246}, {-.004, .3672, .9301}}, {"mclaren", {-.3197, .7363, -.5539}, {0, .2193, .9757}}, {"nascar", {-.4188, .7268, -.0126}, {0, .1569, .9876}}, {"nismo", {.325, .8098, -.3901}, {0, .3726, .928}}, {"rx7", {.3624, .6784, -.0683}, {0, .3225, .9466}}, {"svj", {-.3735, .6784, -.4689}, {.0007, .2441, .9698}}, {"trackhawk", {-.3884, 1.1397, -.3307}, {-.0171, .381, .9244}}, {"sp3", {.3264, .7212, -.485}, {.0019, .2926, .9562}}, {"gt3r", {-.2999, .6949, -.1649}, {0, .1493, .9888}}};
static double Wheel(int K) { const double T = K / 60.; return T < 4 ? std::sin(T * Pi / 2) * .8 : T < 9 ? std::sin((T - 4) * Pi / 2.5) * 7.5 : T < 10 ? 3.1 * (T - 9) : T < 14 ? 3.1 : T < 15 ? 3.1 * (15 - T) : T < 18 ? 0 : -6 * std::sin((T - 18) * Pi / 2); }
static void Draw(const Poser& P, const Place_& C, const AtWheel& A, const std::string& To, double Turn)
{
	Sheet S; S.Clear(900, 460, 1); S.Box(0, 0, 900, 460, {.08, .09, .11, 1}, 0); const auto& Up = Parents(); const Vec Mid{C.At.X, C.At.Y - .1, C.At.Z + .05};
	for (int V = 0; V < 3; V++) { const auto At = [&](const Vec& W) { const Vec D = W - Mid; const double X = V == 0 ? D.X : V == 1 ? -D.Z : D.X, Y = V == 2 ? -D.Z : D.Y; return Spot2{150. + V * 300 + X * 250, 215. - Y * 250}; }; const auto Line = [&](const Vec& U, const Vec& W, double Wide, const Ink& K) { S.Line({At(U), At(W)}, Wide, K); };
		const Vec Ax = C.Axis.Unit(), Hi = (Vec{0, 1, 0} - Ax * Ax.Y).Unit(); for (int K = 0; K < 48; K++) Line(C.At + About(Ax, K * Pi / 24).Turn(Hi) * .172, C.At + About(Ax, (K + 1) * Pi / 24).Turn(Hi) * .172, 7, {.3, .33, .4, 1}); Line(C.At, C.At + About(Ax, Turn).Turn(Hi) * .172, 4, {.9, .3, .1, 1});
		for (size_t K = 1; K < Joints; K++) { const bool bFinger = (K >= size_t(Joint::T1L) && K <= size_t(Joint::P3L)) || (K >= size_t(Joint::T1R) && K <= size_t(Joint::P3R)); const bool bLeft = (K >= size_t(Joint::ClavL) && K <= size_t(Joint::P3L)) || (K >= size_t(Joint::ThighL) && K <= size_t(Joint::ToeL)); Line(P.S.At[size_t(Up[K])], P.S.At[K], bFinger ? 2.5 : 8, bLeft ? Ink{.35, .7, 1, 1} : Ink{1, .75, .4, 1}); }
		for (const Vec& B : A.Balls) Line(B + Vec{-.03, 0, 0}, B + Vec{.03, 0, 0}, 5, {.3, 1, .4, 1}); }
	S.Finish(); Save(S, To);
}
int main(int N, char** V)
{
	if (N > 1 && !std::strcmp(V[1], "hands")) { for (const char* const Car : {"gt2rs", "nismo", "nascar"}) { AtWheel A; A.Sit(Car); for (int K = 0; K < 1500; K++) { const bool bGas = K % 200 < 120, bStop = K % 330 > 260; A.Hands.Update(Wheel(K), 1 / 60.); A.Feet.Update(bGas ? .8 : 0, bStop ? .7 : 0, K % 150 < 12, 1 / 60.); if (K % 5 == 0) std::printf("%.5f %.5f %.5f %.5f %.5f %.5f %.5f %.5f\n", A.Hands.Pair[0].At, A.Hands.Pair[0].Lift, A.Hands.Pair[1].At, A.Hands.Pair[1].Lift, A.Feet.Gas, A.Feet.Brake, A.Feet.Clutch, A.Feet.Right); } } return 0; }
	const std::string To = N > 1 ? V[1] : ""; double Worst = 0;
	for (const Place_& C : Cars) for (const double Tall : {1., .94, 1.05})
	{
		AtWheel A; A.Sit(C.Car); Is(A.Of() != nullptr, "has no seat", C.Car, 0); Poser P(Man()); AtWheel::Now W; W.Hub = C.At; W.Axis = C.Axis; double Most = 0, Apart = 9, Straight = 0, Elbow = 9, Was = 0; std::array<Vec, 2> Before; double Jerk = 0;
		for (int K = 0; K < 60 * 22; K++)
		{
			W.Turn = Wheel(K); W.Gas = K % 200 < 120 ? .8 : 0; W.Brake = K % 330 > 260 ? .7 : 0; W.bShifting = K % 150 < 12; W.Paddle = K % 150 == 0 ? K % 300 ? 1 : -1 : 0; W.Time = K / 60.; A.Pose(P, W, 1 / 60., Tall); const auto At = [&](Joint J) { return P.S.At[size_t(J)] * Tall; };
			Most = std::max(Most, A.Short * Tall); for (const bool R : {false, true}) { const Vec H = At(On(Joint::HandL, R)), G = P.InHand(R, {.085, .028, 0}) * Tall; const Vec D = G - C.At; const double Along = D.Dot(C.Axis.Unit()), Out = (D - C.Axis.Unit() * Along).Length(); if (K > 20) { Is(std::abs(Out - .168) < .05, "palm off the rim, across", C.Car, Out); Is(std::abs(Along) < .07, "palm off the rim, along", C.Car, Along); } if (K) Jerk = std::max(Jerk, (H - Before[R]).Length()); Before[R] = H; { const Vec E = At(On(Joint::FarmL, R)), M = At(Joint::Spine2); Elbow = std::min(Elbow, std::hypot(E.X - M.X, E.Z - M.Z)); } }
			{ const Vec Hip = At(Joint::ThighR), Kn = At(Joint::ShinR), An = At(Joint::FootR); Straight = std::max(Straight, (An - Hip).Length() / ((Kn - Hip).Length() + (An - Kn).Length())); } Apart = std::min(Apart, (At(Joint::ShinR).X - At(Joint::ShinL).X)); for (const bool R : {false, true}) { const Vec F = At(On(Joint::FootL, R)); Is(F.Y > A.Of()->Floor - .02 && F.Y < A.Of()->Floor + .25, "foot off the floor", C.Car, F.Y - A.Of()->Floor); } Is(At(Joint::Head).Y > C.At.Y + .02, "head under the wheel", C.Car, At(Joint::Head).Y - C.At.Y); Was = W.Turn;
			if (!To.empty() && Tall == 1 && (K == 30 || K == 290 || K == 420)) Draw(P, C, A, To + "/" + C.Car + "_" + std::to_string(K) + ".ppm", Was);
		}
		Is(Most < .03, "arms too short by", C.Car, Most); Is(Straight < .99, "legs stretched out", C.Car, Straight); Is(Apart > .10, "knees together", C.Car, Apart); Is(Elbow > .09, "elbow in the body", C.Car, Elbow); Is(Jerk < .12, "a hand jumps", C.Car, Jerk); Worst = std::max(Worst, Most); if (Tall == 1) std::printf("  %-9s arms short %.1f mm, elbow %.2f, knees %.2f apart, legs %.3f straight, fastest hand %.1f m/s\n", C.Car, Most * 1000, Elbow, Apart, Straight, Jerk * 60);
	}
	std::printf("%d checks, %d wrong; arms short by %.1f mm at most\n", Checks, Bad, Worst * 1000); return Bad ? 1 : 0;
}
