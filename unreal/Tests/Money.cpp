//   g++ -std=c++20 -O2 -Iunreal/Source/ForARide unreal/Tests/Money.cpp unreal/Source/ForARide/{Money,Police,Driving}/*.cpp unreal/Source/ForARide/Wheels/Rating.cpp -o money && ./money unreal/Data/highway.ride [minutes]
// What driving earns: every skill by itself, on cars that are pushed past each other by hand; crashes, circles on one spot, being put somewhere else; the police; and what an hour of several kinds of driving comes to.
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include "../Source/ForARide/Money/Skills.h"
#include "../Source/ForARide/Police/Patrol.h"
using namespace Ride;

static int Checks = 0, Wrong = 0; static void Must(bool bGood, const char* What, double Is = 0) { Checks++; if (!bGood) { Wrong++; std::printf("  WRONG %s: %g\n", What, Is); } }
static std::function<double()> Dice(uint32_t Seed) { auto A = std::make_shared<uint32_t>(Seed); return [A] { *A += 0x6D2B79F5u; uint32_t N = *A; N = (N ^ (N >> 15)) * (1 | N); N = (N + (N ^ (N >> 7)) * (61 | N)) ^ N; return double(N ^ (N >> 14)) / 4294967296.; }; }

int main(int N, char** V)
{
	if (N < 2) return 2; RideMap M; { std::ifstream F(V[1], std::ios::binary); const std::vector<char> B((std::istreambuf_iterator<char>(F)), {}); if (!M.Read(reinterpret_cast<const uint8_t*>(B.data()), B.size())) return 2; }
	const CarSpec Spec = *FindCar("m4"); CarPhysics C(Spec, M); C.PutAt(M.OnRoad(400, 1)); for (int K = 0; K < 240; K++) C.Step({}); const Vec Home = C.Pos;
	Traffic Road(M, Dice(3)); const auto Lay = [&](double Side, double V_, bool bToward) { auto D = std::make_unique<Driver>(); D->Id = int(Road.List.size()) + 1; D->Kind = 0; const Vec P = Home + C.Fwd * 60 + C.Right * Side; D->X = P.X; D->Y = P.Y; D->Z = P.Z; D->V = V_; D->Yaw = std::atan2(-C.Fwd.X, -C.Fwd.Z) + (bToward ? Pi : 0); Road.List.push_back(std::move(D)); }; // somebody 60 m ahead
	const double Both = (Traffic::All()[0].Width + Spec.Width) / 2; const auto Go = [&](Skills& S, double Speed, double Seconds, bool bMine = true) { C.Vel = C.Fwd * Speed; for (double T = 0; T < Seconds; T += StepTime) { C.Pos += C.Vel * StepTime; for (const auto& D : Road.List) { D->X -= std::sin(D->Yaw) * D->V * StepTime; D->Z -= std::cos(D->Yaw) * D->V * StepTime; } S.Step(StepTime, C, &Road, bMine, false); } };
	const auto Fresh = [&] { C.Pos = Home; C.Hit = 0; Road.List.clear(); };
	{ Skills S; Fresh(); Lay(Both + .5, 10, false); Go(S, 35, 3.2); Must(S.Pot > 25 && S.Pot < 50 && S.Times > 1.05, "a near miss", S.Pot); Must(S.Take() == 0, "not paid at once"); Go(S, 35, 3); const double T = S.Take(); Must(T > 28 && T < 70, "paid after three seconds", T); Must(S.Pot == 0 && S.Take() == 0, "paid once"); }
	{ Skills S; Fresh(); Lay(Both + 2, 10, false); Go(S, 35, 4); Must(S.Pot == 0, "two metres are no near miss", S.Pot); } { Skills S; Fresh(); Lay(Both + .5, 33, false); Go(S, 35, 6); Must(S.Pot == 0, "crawling past somebody is none", S.Pot); }
	{ Skills S; Fresh(); Lay(Both + .5, 20, true); Go(S, 35, 1.5); Must(S.Pot > 40, "one who comes towards you pays more", S.Pot); C.Hit = 5; S.Step(StepTime, C, &Road, true, false); C.Hit = 0; Must(S.Pot == 0 && S.Lost > 40, "a crash costs the pot", S.Lost); Go(S, 35, 4); Must(S.Take() == 0, "nothing is left of it"); }
	{ Skills S; Fresh(); Lay(Both + .5, 10, false); Go(S, 35, 3.2, false); Must(S.Pot == 0, "a test lap earns nothing", S.Pot); }
	{ Skills S; Fresh(); Lay(Both + .5, 20, true); Go(S, 35, 1.5); C.Hit = 5; S.Step(StepTime, C, &Road, true, true); C.Hit = 0; Must(S.Pot > 0, "the police may push a little"); C.Pos = Home + Vec{300, 0, 0}; S.Step(StepTime, C, &Road, true, false); Must(S.Pot == 0 && S.LostAge > 9, "put somewhere else: gone without a word"); }
	// Drifts: a sideways car on its way along the road, and one that goes round and round.
	{ const auto Drift = [&](double Seconds, bool bRound) { Skills S; Fresh(); double Yaw = 0, All = 0; for (double T = 0; T < Seconds + 5; T += StepTime) { const bool bOn = T < Seconds; Yaw += bRound ? StepTime * 1.2 : 0; const Vec Way = bRound ? Vec{std::sin(Yaw), 0, std::cos(Yaw)} : C.Fwd; C.Vel = bOn ? bRound ? Way * 14. : (C.Fwd * .87 + C.Right * .5) * 22. : C.Fwd * 14.; if (bRound && bOn) C.Vel = (C.Fwd * .8 + C.Right * .6) * 14.; if (!bRound) C.Pos += C.Vel * StepTime; S.Step(StepTime, C, nullptr, true, false); All += S.Take(); } return All; };
		const double Short = Drift(.5, false), One = Drift(3, false), Long = Drift(9, false), Round = Drift(20, true), Hour = Drift(300, true); std::printf("drifts of .5, 3 and 9 s pay %.0f, %.0f and %.0f; circles for 20 s %.0f and for five minutes %.0f\n", Short, One, Long, Round, Hour); Must(Short == 0, "a twitch is no drift", Short); Must(One > 25 && One < 90, "a drift", One); Must(Long > 110 && Long < 500, "a long one", Long); Must(Hour < Round * 1.3 + 1, "circles wear out", Hour); }
	// The police.
	{ Skills S; Must(S.Escaped("easy", 100) == 1000 && S.Escaped("medium", 100) == 2500 && S.Escaped("hard", 75) == 6000, "getting away"); Must(S.Take() == 9500, "is paid"); Must(S.Escaped("hard", 5) == 1200, "a short chase pays less"); double Cash = 5000; Must(S.Arrested(Cash) == 2000 && Cash == 3000, "an arrest", Cash); Cash = 60; Must(S.Arrested(Cash) == 60 && Cash == 0, "somebody poor", Cash); Must(S.Arrested(Cash) == 0 && Cash == 0, "somebody with nothing"); }
	{ auto Own = Traffic::For(M, Dice(5)); CarPhysics Me(Spec, M); Me.PutAt(M.OnRoad(400, 1)); Patrol P(M, *Own, Me, "easy"); int Ends = 0; std::string At; P.Ended = [&](bool bCaught, const std::string& Level, double) { Ends += bCaught; At = Level; }; Input Stands; Stands.bHandbrake = true; for (int K = 0; K < 4; K++) Me.Step(Stands); P.Begin(); for (int K = 0; K < 240 * 60 && !Ends; K++) { Me.Hit = 0; Me.Step(Stands); Own->Step(StepTime, Me); P.Step(StepTime); } Must(Ends == 1 && At == "easy", "whoever stands still is told of the arrest once", Ends); }
	Must(Dollars(1234567) == "$1,234,567" && Dollars(999) == "$999" && Dollars(0) == "$0" && Dollars(1000) == "$1,000" && Dollars(-2500) == "-$2,500", "how sums are written");

	// An hour of it.
	const double Minutes = N > 2 ? std::atof(V[2]) : 6; RoadNet Net(M); for (const auto& [Name, Cap, Push] : {std::tuple{"careful, 65 mph", 29., .6}, {"quick, 110 mph", 49., 1.}, {"flat out", 1e3, 1.}})
	{
		auto Own = Traffic::For(M, Dice(11)); CarPhysics Me(Spec, M); Me.PutAt(M.OnRoad(400, 1)); Skill How; How.Think = .1; How.Look = 3.6; How.Gates = 7; How.Margin = Push < 1 ? .9 : .35; How.Push = Push; How.Grip = Push < 1 ? .6 : .92; How.Line = .4; PoliceDriver D(Me, Net, How, Dice(9)); D.Aim.Cap = Cap;
		Skills S; double Sum = 0; int Lost = 0, Misses = 0; double Far = 0; Chase Eyes(M, *Own, "easy"); Eyes.Join(0, Me); int K = 0; for (double T = 0; T < Minutes * 60; T += StepTime) { if (K++ % 4 == 0) { Eyes.Crowd(); D.Drive(StepTime * 4, Eyes.People); } Me.Hit = 0; Me.Step(D.State); Own->Step(StepTime, Me); const double Before = S.LostAge; const size_t L = S.Lines.size(); S.Step(StepTime, Me, Own.get(), true, false); Lost += S.LostAge < Before; Misses += !S.Lines.empty() && S.Lines[0].Age == 0 && S.Lines.size() >= L; Sum += S.Take(); Far += Me.Vel.Length() * StepTime; if (Me.Up.Y < .3) Me.Reset(); }
		std::printf("%-16s %4.0f mph on average: $%6.0f an hour, %3.0f skills and %.0f lost pots an hour\n", Name, Far / Minutes / 60 * 2.237, Sum / Minutes * 60, Misses / Minutes * 60, Lost / Minutes * 60);
	}
	std::printf("%d checks, %d wrong\n", Checks, Wrong); return Wrong ? 1 : 0;
}
