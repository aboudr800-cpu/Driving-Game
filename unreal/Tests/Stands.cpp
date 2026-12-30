// The crowd: poses that a body can hold, nobody on somebody's lap, and a wave of cheering that ends. Run by unreal/Saved/Tests. Args: racecrowd.txt [picture of the poses.ppm]
#include <chrono>
#include <cstdio>
#include <fstream>
#include <map>
#include <sstream>
#include "Race/Stands.h"
using namespace Ride;
static int Checks = 0, Wrong = 0; static void Must(bool bOk, const char* What) { Checks++; if (!bOk && Wrong++ < 20) std::printf("  WRONG: %s\n", What); }
int main(int Nr, char** Of)
{
	const Body& B = Man(); const auto N = [](Joint J) { return size_t(J); };
	for (int H = 0; H < int(Watching::Count); H++) for (int K = 0; K < Watchers; K++) for (const bool bAlive : {false, true}) for (int F = 0; F < (bAlive ? 40 : 1); F++)
	{
		const Watching How = Watching(H); Poser P(B); const Frame3 T = PoseWatching(P, How, K * 1.7 + F * .05, bAlive, {.4, .6, -14}); const double Head = P.S.At[N(Joint::Head)].Y; Must(Seated(How) ? Head > 1.0 && Head < 1.32 : Head > 1.5, "a head at the wrong height"); Must(std::abs(P.S.At[N(Joint::Pelvis)].Y - (Seated(How) ? .525 : .96)) < .08, "a hip at the wrong height");
		for (const bool W : {false, true}) { const Vec Hd = P.S.At[N(On(Joint::HandL, W))], Ft = P.S.At[N(On(Joint::FootL, W))], C = P.S.At[N(Joint::Spine3)], El = P.S.At[N(On(Joint::FarmL, W))]; Must(std::abs(Ft.Y - B.At[N(Joint::FootL)].Y) < .06, "a foot in the air or in the ground"); Must(std::hypot(Hd.X - C.X, Hd.Z - C.Z) > .10 || std::abs(Hd.Y - C.Y) > .3, "a hand in the chest"); Must((El - C).Length() > .16, "an elbow in the chest"); Must((Hd - El).Length() < .33, "a torn arm"); }
		if (How == Watching::ClapsShut && !bAlive) Must((P.S.At[N(Joint::HandL)] - P.S.At[N(Joint::HandR)]).Length() < .10, "hands that do not meet"); if (How == Watching::ArmsUp && !bAlive) Must(P.S.At[N(Joint::HandR)].Y > Head, "a hand that is not up"); if (How == Watching::Films) Must((P.S.At[N(Joint::HandR)] - T.At).Length() < .16, "a phone out of the hand");
	}
	if (Nr > 2) // lines from joint to joint, from the front and from the side
	{
		const int Wd = 1600, Ht = 1000; std::vector<unsigned char> Px(size_t(Wd * Ht * 3), 245); const auto Dot = [&](double X, double Y, int R, int C) { for (int J = -R; J <= R; J++) for (int I = -R; I <= R; I++) { const int U = int(X) + I, V = int(Y) + J; if (I * I + J * J <= R * R && U >= 0 && V >= 0 && U < Wd && V < Ht) { auto* Q = &Px[size_t((V * Wd + U) * 3)]; Q[0] = C & 1 ? 190 : 20; Q[1] = 40; Q[2] = C & 2 ? 200 : 40; } } };
		for (int H = 0; H < 8; H++) for (int K = 0; K < 3; K++) for (int V = 0; V < 2; V++) { Poser P(B); PoseWatching(P, Watching(H), K * 2.8 + .3, false, {0, .8, -14}); const auto To = [&](const Vec& A) { return std::pair{100. + H * 200 + (V ? 45 : -45) + (V ? A.Z : A.X) * 110, 40 + K * 320 + 285 - A.Y * 135}; }; const auto& Up = Parents(); for (size_t J = 1; J < Joints; J++) { const auto A = To(P.S.At[J]), C = To(P.S.At[size_t(Up[J])]); for (int Q = 0; Q <= 40; Q++) Dot(A.first + (C.first - A.first) * Q / 40, A.second + (C.second - A.second) * Q / 40, 1, J >= size_t(Joint::ClavR) && J <= size_t(Joint::P3R) ? 1 : J <= size_t(Joint::Head) ? 0 : 2); } const auto Hd = To(P.S.At[N(Joint::Head)] + Vec{0, .09, -.02}); Dot(Hd.first, Hd.second, 11, 0); }
		std::ofstream Out(Of[2], std::ios::binary); Out << "P6\n" << Wd << " " << Ht << "\n255\n"; Out.write(reinterpret_cast<const char*>(Px.data()), std::streamsize(Px.size()));
	}
	Stands S; std::ifstream In(Of[1]); std::stringstream All; All << In.rdbuf(); S.Read(All.str()); Must(S.All.size() > 5000, "nobody came"); std::map<std::pair<int, int>, std::vector<int>> Cells; for (int K = 0; K < int(S.All.size()); K++) Cells[{int(std::floor(S.All[size_t(K)].At.X)), int(std::floor(S.All[size_t(K)].At.Z))}].push_back(K);
	int Laps = 0; for (int K = 0; K < int(S.All.size()); K++) { const auto& F = S.All[size_t(K)]; for (int I = -1; I < 2; I++) for (int J = -1; J < 2; J++) if (const auto C = Cells.find({int(std::floor(F.At.X)) + I, int(std::floor(F.At.Z)) + J}); C != Cells.end()) for (const int Q : C->second) if (Q > K && (S.All[size_t(Q)].At - F.At).Length() < .40) Laps++; } Must(Laps == 0, "two people in one place"); if (Laps) std::printf("  %d times\n", Laps);
	// Down the strip at speed, then somebody wins.
	const Vec Eye{-560, S.All[0].At.Y, 0}; std::vector<int> Shown; int Most = 0, Alive = 0, Total = 0; const auto Count = [&](auto What) { int C = 0; for (const auto& F : S.All) C += What(F); return C; }; const auto Ran = [&](double Sec, const std::vector<Stands::Car>& Cars) { for (int K = 0; K < int(Sec * 60); K++) { int C = 0; S.Step(1 / 60., Eye, Cars, [&](int) { C++; Total++; }); Most = std::max(Most, C); Alive = std::max(Alive, int(S.Alive.size())); } };
	Ran(3, {}); Must(Count([](const auto& F) { return F.Now != F.Does; }) == 0, "cheering for nothing"); Must(Alive == S.Living, "nobody near is alive"); { double Far = 0; for (const int K : S.Alive) Far = std::max(Far, (S.All[size_t(K)].At - Eye).Length()); Must(Far < Stands::Near * 1.3, "somebody far off is alive"); }
	Ran(3, {{Eye, 55}}); const int Clap = Count([](const auto& F) { return F.Now != F.Does; }); Must(Clap > 5, "a fast car and nobody claps"); S.Cheer(Eye, 170, 1); Ran(4, {}); const int Up = Count([](const auto& F) { return F.Now == Watching::ArmsUp || F.Now == Watching::ArmsDown; }), Near_ = Count([&](const auto& F) { return (F.At - Eye).Length() < 120; }); Must(Up > Near_ / 4, "somebody won and they stay in their seats"); Ran(20, {}); Must(Count([](const auto& F) { return F.Now != F.Does; }) == 0, "they never settle"); Must(Most <= Stands::Most + 2 * S.Living + 60, "too much at once");
	const auto Then = std::chrono::steady_clock::now(); S.Cheer(Eye, 170, 1); Ran(8, {{Eye, 70}}); const double Ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Then).count() / 480; Must(Ms < .5, "too slow"); std::printf("stands: %d people, %d clap for a fast car, %d of %d near the line are up when somebody wins, at most %d changes in one picture, %.3f ms each; %d checks, %d wrong\n", int(S.All.size()), Clap, Up, Near_, Most, Ms, Checks, Wrong); return Wrong != 0;
}
