//   g++ -std=c++20 -O2 -Iunreal/Source/ForARide unreal/Tests/Arrest.cpp <Police but Patrol, Driving, Wheels/Rating> -o arrest && ./arrest unreal/Data/highway.ride hard
// How chases end. Arrest <map.ride> <easy|medium|hard> [chases of each kind]: people who touch nothing, and people who run, in slow and fast cars; how long until they are caught, how often they get away,
// how much the police push from behind, and whether the police keep up. Says what is wrong at the end.
#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include "../Source/ForARide/Police/Chase.h"
#include "../Source/ForARide/Wheels/Rating.h"
using namespace Ride;

static std::function<double()> Dice(uint32_t Seed) { auto A = std::make_shared<uint32_t>(Seed); return [A] { *A += 0x6D2B79F5u; uint32_t N = *A; N = (N ^ (N >> 15)) * (1 | N); N = (N + (N ^ (N >> 7)) * (61 | N)) ^ N; return double(N ^ (N >> 14)) / 4294967296.; }; }
static bool Load(RideMap& M, const std::string& Name) { std::ifstream F(Name, std::ios::binary); const std::vector<char> Raw((std::istreambuf_iterator<char>(F)), {}); return M.Read(reinterpret_cast<const uint8_t*>(Raw.data()), Raw.size()); }

// People who run from the police: test/police/runaway.js of the browser game, and one who goes flat out.
struct Manner { Skill S; double Fast[2] = {1e3, 1e3}; double Turns = 0; bool bTricks = false, bFearless = false; };
static const Manner& MannerOf(const std::string& Kind)
{
	static const std::map<std::string, Manner> List = []
	{
		Skill B; B.Think = .12; B.Look = 3; B.Gates = 5; B.Margin = .5; B.Push = 1; B.Slip = .03; B.Line = .8; B.Grip = .85; std::map<std::string, Manner> L; for (const char* N : {"calm", "quick", "reckless", "tricky", "flat"}) L[N].S = B;
		Manner& C = L["calm"]; C.S.Grip = .6; C.S.Line = .2; C.S.Push = .6; C.S.Margin = .8; C.Fast[0] = 40; C.Fast[1] = 28; C.Turns = .1; L["quick"].Turns = .25;
		Manner& R = L["reckless"]; R.S.Think = .2; R.S.Look = 1.9; R.S.Gates = 3; R.S.Margin = .1; R.S.Slip = .14; R.S.Grip = 1; R.S.Line = 1; R.Turns = .25; Manner& T = L["tricky"]; T.S.Grip = .82; T.Turns = .6; T.bTricks = true;
		Manner& F = L["flat"]; F.S.Think = .06; F.S.Look = 4; F.S.Gates = 7; F.S.Margin = .12; F.S.Slip = .01; F.S.Line = 1; F.S.Grip = .97; F.bFearless = true; return L;
	}(); return List.at(Kind);
}
struct Runaway
{
	Manner K; PoliceDriver D; RoadNet& N; std::function<double()> Rnd; double Next, Left = 0; int Trick = 0; // 1 stops dead, 2 turns round
	Runaway(CarPhysics& Car, RoadNet& Roads, const std::string& Kind, std::function<double()> Random) : K(MannerOf(Kind)), D(Car, Roads, K.S, Random), N(Roads), Rnd(Random), Next(14 + Random() * 8)
	{
		D.Level = &K.S; D.bFearless = K.bFearless; D.Aim.Cap = K.Fast[Roads.bHighway ? 0 : 1];
		D.Aim.Choose = [this](const Junction& M, const Junction::End& E, int, int) { if (Rnd() > K.Turns) return &E == &M.B && E.Out ? Rnd() < .5 ? 1 : -1 : 0; const auto& O = &E == &M.A ? M.B : M.A; if (O.Out) return O.Out; if (N.bHighway) return D.Ahead.Way[size_t(std::max(0, D.Ahead.N - 1))] < 0 ? 1 : -1; return Rnd() < .5 ? 1 : -1; };
	}
	Runaway(const Runaway&) = delete;
	const Input& Drive(double Dt, const std::vector<Person>& People, bool bChased)
	{
		if (K.bTricks)
		{
			Left -= Dt; if (Trick && Left <= 0) { Trick = 0; D.Aim.Cap = 1e3; D.Aim.Way = 0; Next = 9 + Rnd() * 12; }
			if (!Trick && (Next -= Dt) <= 0 && bChased) { Trick = Rnd() < .5 ? 1 : 2; Left = Trick == 1 ? 2.2 : 6; if (Trick == 2) { const int W = D.Ahead.Way[size_t(std::max(0, std::min(2, D.Ahead.N - 1)))]; D.Aim.Way = -(W ? W : 1); } }
			if (Trick == 1) D.Aim.Cap = Left > .8 ? 3 : 1e3;
		}
		return D.Drive(Dt, People);
	}
};


struct Result { int Caught = 0, Lost = 0, Runs = 0; double Time = 0, Slow = 0, Near = 0, Gap = 0, Pushed = 0, Fastest = 0; int Wrecks = 0; };
int main(int Count, char** Names)
{
	if (Count < 3) return 2; RideMap M; if (!Load(M, Names[1])) { std::puts("the map file cannot be read"); return 1; } const std::string Level = Names[2]; const int Each = Count > 3 ? std::atoi(Names[3]) : 6; const bool bHighway = M.Divide() > 0; int Bad = 0;
	{ // the police are as fast as the car they chase, and faster when it is tuned
		const Skill& Q = LevelOf(Level); double Was = 0; for (const auto& [Car, Engine] : {std::pair{"nismo", 0}, {"trackhawk", 0}, {"m4", 0}, {"m4", 1}, {"m4", 2}, {"m4", 3}, {"m4", 4}, {"rx7", 4}, {"gt2rs", 3}})
		{
			Mods P; P.Engine = Engine; const CarSpec Mine = FindCar(Car)->Fitted(P); const Rated A = RatedOf(Mine); for (size_t Nr = 0; Nr < Q.Fleet.size(); Nr++) { const PoliceKind K = Q.Fleet[Nr]; if (Nr > 1) break; const CarSpec S = Dispatch(PoliceCarOf(K), Mine, {}, Q); const Rated B = RatedOf(S); const double More = B.Top / A.Top, Ton = B.Power / B.Weight / (A.Power / A.Weight); std::printf("%-6s %-9s tune %d: %4.0f hp, %3.0f mph, %.1f s to 60; the %-8s after it %4.0f hp, %3.0f mph, %.1f s\n", Level.c_str(), Car, Engine, A.Power, A.Top * 2.237, A.Sixty, S.Id.c_str(), B.Power, B.Top * 2.237, B.Sixty); if (More < .99 || More > Q.Top + .06 || Ton < 1.02 || Ton > 1.6 || B.Sixty > A.Sixty + 1.2) { Bad++; std::puts("  WRONG: that is not a match for it"); } if (std::string(Car) == "m4") { if (B.Power <= Was && !Nr) { Bad++; std::puts("  WRONG: a tuned car does not meet stronger police"); } if (!Nr) Was = B.Power; } }
		}
	}
	struct Case { const char* Car; int Engine; const char* Kind; double V; }; // V: how fast they are when it begins
	const std::vector<Case> Cases = {{"m4", 2, "hands off", 0}, {"m4", 2, "hands off", 1}, {"trackhawk", 0, "hands off", 1}, {"m4", 4, "hands off", 2}, {"trackhawk", 0, "calm", 1}, {"nismo", 0, "quick", 1}, {"m4", 2, "quick", 1}, {"m4", 4, "quick", 1}, {"gt2rs", 3, "tricky", 1}, {"m4", 2, "reckless", 1}, {"m4", 2, "flat", 1}, {"m4", 4, "flat", 1}};
	const char* const Only = std::getenv("ONLY"); const char* const Trace = std::getenv("TRACE"); // ONLY: the number of one kind; TRACE: the number of one chase, told every second
	for (const Case& K : Cases)
	{
		if (Only && std::atoi(Only) != int(&K - Cases.data())) continue;
		Result R; const bool bOff = std::string(K.Kind) == "hands off"; const auto T0 = std::chrono::steady_clock::now(); for (int S = 0; S < Each; S++)
		{
			if (Trace && std::atoi(Trace) != S) continue;
			const auto Rnd = Dice(uint32_t(S) * 7919 + 17); Mods P; P.Engine = K.Engine; CarPhysics C(FindCar(K.Car)->Fitted(P), M); const auto T = Traffic::For(M, Rnd); T->bCareful = false; T->Amount = .6; const double V = K.V * (bHighway ? 38 : 20); C.Launch(M.OnRoad(700 + S * 1571, bHighway ? 5 : 2), V); C.Step({}); for (int I = 0; I < 30; I++) T->Step(.1, C); T->Leave(C.Pos.X, C.Pos.Z, 40);
			Chase H(M, *T, Level, Rnd); H.Join(1, C); Wanted& W = *H.Find(1); Runaway Run(C, H.Roads, bOff ? "calm" : K.Kind, Rnd); H.Begin(1); double Near = 0, All = 0, Gap = 0, Push = 0, Top = 0; int N = 0; const int Most = 240 * (bOff ? 90 : 180);
			for (; N < Most && W.Active(); N++)
			{
				if (N % 4 == 0) { H.Crowd(); if (!bOff) Run.Drive(1. / 60, H.People, true); } C.Hit = 0; C.Step(bOff ? Input{} : Run.D.State); T->Step(StepTime, C); const Vec F = C.Fwd; H.Step(); const double On = W.Pushed.X * F.X + W.Pushed.Z * F.Z; if (On > 0) { Push += On; if (std::getenv("PUSH") && On > .3) { const PoliceUnit* By = nullptr; for (const auto& U : H.Units) if (U->Touched >= .999 && (!By || U->Near < By->Near)) By = U.get(); if (By) { const Vec D = By->Car.Pos - C.Pos; std::printf("push %.1f by %s plan %d at %+.1f/%+.1f, they %.0f, it %.0f cap %.0f\n", On, By->Job == PoliceJob::Front ? "FRONT" : By->Job == PoliceJob::Beside ? "beside" : "tail", int(By->Plan), D.X * F.X + D.Z * F.Z, D.X * C.Right.X + D.Z * C.Right.Z, C.Vel.Length(), By->Car.Vel.Length(), std::min(By->Driver.Aim.Cap, 999.)); } } } Top = std::max(Top, C.Vel.Length());
				if (Trace && std::atoi(Trace) == S && N % 240 == 0) { std::printf("%3d s  %5.1f m/s  held %.1f  pushed %.1f |", N / 240, C.Vel.Length(), W.Hold, Push); for (const auto& U : H.Units) { const Vec D = U->Car.Pos - C.Pos; std::printf("  %d %s %+.0f/%+.1f at %.0f>%.0f", U->Id, U->bOut ? "wreck" : U->Job == PoliceJob::Front ? "FRONT" : U->Job == PoliceJob::Beside ? "beside" : U->Job == PoliceJob::Tail ? "tail" : "chase", D.X * C.Fwd.X + D.Z * C.Fwd.Z, D.X * C.Right.X + D.Z * C.Right.Z, U->Car.Vel.Length(), std::min(U->Driver.Aim.Cap, 999.)); } std::puts(""); }
				if (N % 24 == 0) { double G = 999; for (const auto& U : H.Units) if (!U->bOut) G = std::min(G, U->Near); All++; Near += G < 40; Gap += G; }
			}
			R.Runs++; R.Caught += W.State == Hunt::Caught; R.Lost += W.State == Hunt::Lost; R.Time += N / 240.; R.Slow = std::max(R.Slow, N / 240.); R.Near += Near / All; R.Gap += Gap / All; R.Pushed += Push; R.Fastest = std::max(R.Fastest, Top); R.Wrecks += H.Log.Wrecks;
			if (std::getenv("SHOW")) std::printf("      %d: %s after %.0f s, %.0f m from the start on\n", S, W.State == Hunt::Caught ? "caught" : W.State == Hunt::Lost ? "lost" : "still going", N / 240., Gap / All);
		}
		const double Q = R.Runs; std::printf("%-6s %-9s tune %d %-9s from %3.0f mph: caught %2d, away %2d of %2d; %4.0f s (longest %3.0f), within 40 m %3.0f%%, %4.0f m away, pushed on %4.1f m/s, up to %3.0f mph, wrecks %.1f  [%.0f s]\n", Level.c_str(), K.Car, K.Engine, K.Kind, K.V * (bHighway ? 38 : 20) * 2.237, R.Caught, R.Lost, R.Runs, R.Time / Q, R.Slow, 100 * R.Near / Q, R.Gap / Q, R.Pushed / Q, R.Fastest * 2.237, R.Wrecks / Q, std::chrono::duration<double>(std::chrono::steady_clock::now() - T0).count()); std::fflush(stdout);
		if (bOff && R.Caught < R.Runs) { Bad++; std::printf("  WRONG: somebody who touches nothing is not arrested\n"); }
	}
	std::printf("%s\n", Bad ? "something is wrong" : "all right"); return Bad ? 1 : 0;
}
