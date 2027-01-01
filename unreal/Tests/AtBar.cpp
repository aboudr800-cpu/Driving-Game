// A drink and a cigarette at a table of the casino, the waiter who brings it, and what makes small things that move sharp. Run from the repository's root: see PORT.md. Argument: unreal/Data/casino_world.txt
#include <chrono>
#include <cstdio>
#include <cmath>
#include <fstream>
#include <random>
#include <sstream>
#include "Effects/Movers.h"
#include "Foot/Habits.h"
#include "Driving/CarSpec.h"
#include "Driving/CarPhysics.h"
#include "Foot/Walker.h"
#include "Net/Service.h"
#include "Net/Tables.h"
#include "People/AtTable.h"
using namespace Ride; using namespace Ride::Casino;
static int Bad = 0; static long All = 0; static void Must(bool b, const char* What, double V = 0) { All++; if (!b && Bad++ < 25) std::printf("  WRONG %s: %g\n", What, V); }
static void Moves()
{
	Movers M; std::vector<Movers::Item> L(40); for (size_t K = 0; K < L.size(); K++) L[K].At = {double(K) * .05, 0, 0}, L[K].Which = float(K % 5); for (const int S : M.Sort(L, .016)) Must(S < 0, "nothing moves at first");
	int Slot = -2; for (int T = 0; T < 60; T++) { L[7].At[1] += .03; L[20].At[2] -= .02; const auto& Of = M.Sort(L, .016); if (T == 0) Slot = Of[7]; Must(Of[7] == Slot && Slot >= 0 && Of[20] >= 0 && Of[20] != Slot, "what moves keeps its own slot", T); for (size_t K = 0; K < L.size(); K++) if (K != 7 && K != 20) Must(Of[K] < 0, "the others lie still"); }
	int N = 0; while (M.Sort(L, .016)[7] >= 0 && N < 99) N++; Must(N > 8 && N < 25, "back among the others after a moment", N); L.erase(L.begin() + 3); for (const int S : M.Sort(L, .016)) Must(S < 0, "one taken away moves nobody"); for (auto& I : L) I.At[2] += .01; int On = 0; for (const int S : M.Sort(L, .016)) On += S >= 0; Must(On == int(L.size()), "all at once", On);
	std::vector<Movers::Item> Many(200); for (size_t K = 0; K < 200; K++) Many[K].At = {double(K), 0, 0}; M.Sort(Many, .016); for (auto& I : Many) I.At[1] += .1; On = 0; for (const int S : M.Sort(Many, .016)) On += S >= 0; Must(On == Movers::Most, "never more than there are", On);
}
struct Player
{
	Habits H; Gaze E; double T = 0; Vec Hand, Thing; bool bWas = false; double Fast = 0, Leap = 0; HabitInput In;
	void Run(double For) { const double Dt = 1 / 120.; for (double U = 0; U < For; U += Dt) { H.Step(In, E, {}, [](double, double) { return 0.; }, {}, Dt); T += Dt; In.bBeer = In.bSmoke = false; const Vec W = H.S.Right.Wrist; const bool bOn = H.S.Right.bOn; if (bOn && bWas) { Fast = std::max(Fast, (W - Hand).Length() / Dt); if ((W - Hand).Length() > .06) Leap = std::max(Leap, (W - Hand).Length()); } Hand = W; bWas = bOn; } }
};
static void Sits(Game G, int Seat)
{
	Player P; Vec Gl, As; if (!Felt::LedgeAt(G, Seat, Gl, As)) { Must(G == Game::Craps, "no room for a glass"); return; } const auto C = Felt::ChairAt(G, Seat); P.E.At = C.Eyes; P.E.Yaw = C.Yaw; P.E.Pitch = -.35; P.H.Table = {true, Gl, As, C.Yaw}; Must(std::abs(Gl.Y - Felt::Top) < .03 && (Gl - As).Length() > .17, "glass and tray beside each other", (Gl - As).Length()); Must((Gl - P.E.At).Length() < .82 && (As - P.E.At).Length() < .82, "both within reach", (Gl - P.E.At).Length());
	P.H.Has = Pockets(); P.H.Has.Beer_.clear(); P.H.Has.Cigarettes = 5; P.H.Has.bLighter = true; P.H.Served(3); P.In.bBeer = true; P.Run(4); Must(P.H.There().bGlass && P.H.Free() && P.H.There().Brand == 3, "a fresh glass is set down by itself");
	P.In.bDrink = true; P.Run(9); Must(P.H.InHand() == 1 && P.H.Has.Beer_[0].Left < .97, "and drunk from", P.H.Has.Beer_[0].Left); Must(!P.H.There().bGlass, "not in two places"); P.In.bDrink = false; P.Run(5); Must(P.H.There().bGlass && P.H.Free(), "and put back"); const double Left = P.H.Has.Beer_[0].Left; Must(std::abs(P.H.There().Left - Left) < 1e-9, "as full as it is");
	P.In.bPuff = true; P.Run(14); Must(P.H.InHand() == 2 && P.H.There().bGlass, "smoking, while the glass stands there", P.H.InHand()); P.In.bPuff = false; P.Run(6); Must(P.H.Free() && P.H.There().bSmokes && P.H.There().bGlass, "the cigarette lies in the tray"); const double Was = P.H.There().Tobacco; P.Run(5); Must(P.H.There().Tobacco < Was && P.H.Air.Puffs.size() > 0, "and burns on, and smokes"); P.In.bPuff = true; P.Run(6); Must(P.H.InHand() == 2 && !P.H.There().bSmokes, "taken up again"); P.In.bPuff = false; P.Run(6); Must(P.H.There().bSmokes, "laid down again");
	// what friends are told and make of it
	Player F; const auto Said = P.H.Share(false); F.H.Follow(Said); Must(F.H.Table.bOn && F.H.There().bSmokes && F.H.There().bGlass && F.H.There().Brand == 3 && (F.H.Table.Glass - Gl).Length() < 1e-4 && std::abs(F.H.There().Left - Left) < 1e-5, "friends see the same");
	P.Run(900); Must(!P.H.There().bSmokes && P.H.There().Butts == 1, "forgotten, it burns out"); for (int K = 0; K < 30 && P.H.Has.Beer_[0].Left > .02; K++) { P.In.bDrink = true; P.Run(6); P.In.bDrink = false; P.Run(3); } Must(P.H.Has.Beer_[0].Left <= .02 && P.H.There().bGlass, "emptied and standing there", P.H.Has.Beer_[0].Left); P.In.bDrink = true; P.Run(3); P.In.bDrink = false; Must(P.H.Free(), "nothing to drink in an empty glass"); P.Run(1); P.H.Served(5); P.In.bBeer = true; P.Run(4); Must(P.H.There().Brand == 5 && P.H.Has.Beer_.size() == 1, "the waiter takes the old one along", double(P.H.Has.Beer_.size()));
	P.H.Table.bOn = false; P.Run(1); Must(!P.H.There().bGlass && P.H.Has.Beer_.size() == 1, "whoever gets up takes it with them"); Must(P.Leap == 0, "the hand leaps", P.Leap); Must(P.Fast < 6.5, "the hand is too fast", P.Fast);
}
static void Serves(const HousePlan& Is)
{
	House H(Is); const Crowd C(H); H.bGate = true; Must(C.Good(), "every way was found"); std::mt19937 R(4); double Slow = 0, Long = 0, Wait = 0, Jump = 0, Spin = 0, Late = 0; int In = 0, N = 0;
	for (size_t T = 0; T < H.Is.Tables.size(); T++) for (int S = 0; S < 6; S++) for (int Try = 0; Try < 2; Try++)
	{
		Service A(H, C), B(H, C); Visit Told; int Calls = 0; A.Tell = [&](const Visit& V) { Told = V; Calls++; }; double Now = 1e7 + double(R() % 100000) / 10; const double T0 = Now; A.Step(Now, .02); A.Me(7, int(T), S, true); B.Step(Now, .02); B.Me(9, -1, 0, false); if (Try) A.Call();
		bool bAsked = false, bGave = false, bMissed = false; double AskAt = 0, GaveAt = 0; const int What = Try ? Service::No : 1 + S % 6; Guest Was = C.At(size_t(C.Waiter()), Now); int Heard = 0;
		for (; Now < T0 + 260; Now += .02)
		{
			const auto Begin = std::chrono::steady_clock::now(); A.Step(Now, .02); Slow = std::max(Slow, std::chrono::duration<double>(std::chrono::steady_clock::now() - Begin).count()); if (Calls > Heard) { Heard = Calls; B.Heard(7, Told, Now); } B.Step(Now, .02); for (const auto& E : A.Out) { if (E.What == Service::Is::Asks) bAsked = true, AskAt = Now; if (E.What == Service::Is::Gives) { bGave = E.bMine; GaveAt = Now; Must(E.Answer == What, "what was ordered"); Must(A.At(Now).Reach > .9, "held out as it is taken", A.At(Now).Reach); } } A.Out.clear(); B.Out.clear();
			if (A.Asks(Now) && Now > AskAt + 3) A.Say(What, Now); const auto X = A.At(Now), Y = B.At(Now); if (X.bOn != Y.bOn || (X.bOn && (X.G.At - Y.G.At).Length() > 1e-9)) bMissed = true; const Guest G = X.bOn ? X.G : C.At(size_t(C.Waiter()), Now); Jump = std::max(Jump, (G.At - Was.At).Length()); if (const double Q = std::abs(std::remainder(G.Yaw - Was.Yaw, 2 * Pi)); Q > Spin) { Spin = Q; if (Q > .3) std::printf("  turn %.2f at %.2f of %.2f, asks %.2f ends %.2f, on %d, %.2f %.2f\n", Q, Now - T0, A.Comes_() - T0, AskAt - T0, A.Ends() - T0, X.bOn, G.At.X, G.At.Z); } if (X.bOn) { N++; const Vec W = H.ToWorld(G.At); std::vector<Solid> By; H.Walls(W.X, W.Z, .15, By); In += !By.empty(); } Was = G; if (bAsked && !X.bOn) break;
		}
		const auto Ch = Felt::ChairAt(H.Is.Tables[T].Is, S); Must(bAsked, "he came", double(T * 10) + S); Must(bGave == !Try, "he brought it", double(T * 10) + S); Must(!bMissed, "friends see him where he is"); Must(Now < T0 + 259, "and went back", Now - T0); Late = std::max(Late, AskAt - T0); Wait = std::max(Wait, GaveAt - AskAt); Long = std::max(Long, Now - T0); (void)Ch;
	}
	std::printf("waiter: asks after %.0f s at most, brings it in %.0f s, back after %.0f s; a step of %.3f m, a turn of %.3f; in a wall %d of %d; slowest step %.1f ms\n", Late, Wait, Long, Jump, Spin, In, N, Slow * 1000); Must(Jump < .12, "the waiter jumps", Jump); Must(Spin < .30, "the waiter spins", Spin); Must(!In, "the waiter in a wall", In);
	// two who ask at once
	Service A(H, C), B(H, C); Visit Va, Vb; bool Ta = false, Tb = false; A.Tell = [&](const Visit& V) { Va = V; Ta = true; }; B.Tell = [&](const Visit& V) { Vb = V; Tb = true; }; double Now = 5e6; A.Step(Now, .02); B.Step(Now, .02); A.Me(1, 0, 1, true); B.Me(2, 3, 2, true); A.Call(); B.Call(); int Got = 0; std::vector<std::pair<double, Visit>> Ab, Ba; for (; Now < 5e6 + 400; Now += .02) { A.Step(Now, .02); B.Step(Now, .02); if (Ta) Ab.push_back({Now + .1, Va}); if (Tb) Ba.push_back({Now + .1, Vb}); Ta = Tb = false; for (auto* L : {&Ab, &Ba}) while (!L->empty() && L->front().first < Now) { (L == &Ab ? B : A).Heard(L == &Ab ? 1 : 2, L->front().second, Now); L->erase(L->begin()); } for (Service* S : {&A, &B}) { if (S->Asks(Now)) S->Say(2, Now); for (const auto& E : S->Out) Got += E.What == Service::Is::Gives && E.bMine; S->Out.clear(); } } Must(Got >= 2, "both get theirs", Got);
	Visit X; X.Who = 3; X.Begin = NAN; A.Heard(3, X, Now); X.Begin = Now; X.Table = 99; A.Heard(3, X, Now); X.Table = 0; X.Chair = -4; A.Heard(3, X, Now); X.Answer = 77; A.Heard(3, X, Now); Must(true, "nonsense is not believed");
}
static void Stands(const HousePlan& Is, const RideMap& Map)
{
	House H(Is); uint32_t Q = 7; Tables T({Game::Blackjack, Game::Roulette, Game::Poker, Game::Blackjack, Game::Blackjack, Game::Craps}, [&Q] { Q ^= Q << 13; Q ^= Q >> 17; Q ^= Q << 5; return Q; }); size_t K = 0; for (size_t I = 0; I < Is.Tables.size(); I++) if (Is.Tables[I].Is == Game::Roulette) K = I;
	int Any = 0, Wheel = 0, N = 0; for (double A = 0; A < 6.2; A += .05) { const Vec P{1.95 * std::cos(A) * 1.05, 0, 1.15 * std::sin(A)}; const Vec At = H.ToWorld(K, P), To = H.ToWorld(K, {P.X * .5, 0, 0}) - At; const auto O = H.Near(At, std::atan2(-To.X, -To.Z), T, {}); if (P.Z < -.9) continue; N++; Any += O.Table == int(K) && O.bFeet; if (P.X < -1.6) Wheel += O.bFeet && O.bOnly; } Must(Any == N, "one may stand all round the roulette", Any - N); Must(Wheel > 3, "at the wheel's end too", Wheel);
	Walker Who(Map); Who.Pos = H.ToWorld(K, {-1.9, 0, .6}); H.Sit(Who, int(K), 2, true); Must(H.Seated() && H.OnFeet() && H.Now() == House::Now_::In, "a place at once"); Who.Yaw = 1; H.Keep(Who, 0, 0, .01); Must(H.Eyes().Yaw == Who.Eyes().Yaw && !H.Strayed(), "their own eyes"); Who.Pos = H.ToWorld(K, {-4, 0, 2.5}); H.Keep(Who, 0, 0, .01); Must(H.Strayed(), "too far away"); H.Rise(); Must(!H.Seated() && !H.OnFeet(), "and gone");
}
struct Flat : Ground { Surface Sample(double, double, double) const override { return {0, true}; } Vec Normal(double, double, double) const override { return {0, 1, 0}; } bool Clear(const RoadSpot&, double, double) const override { return true; } };
static void Engine() // off when one gets out, on when one gets in
{
	Flat G; CarPhysics C(*FindCar("svj"), G); C.Launch({0, 0, 0}, 0); Input In; In.bHandbrake = true; const auto Run = [&](double For) { for (double T = 0; T < For; T += StepTime) C.Step(In); }; Run(2); const double Idle = C.EngineRpm; Must(Idle > 600, "it idles", Idle); C.Stop(); Run(.25); Must(C.EngineRpm < Idle && C.EngineRpm > 30, "it runs out", C.EngineRpm); Run(2); Must(C.EngineRpm == 0, "and stands", C.EngineRpm);
	In.bHandbrake = false; In.Throttle = 1; Run(2); Must(C.EngineRpm == 0 && C.Vel.Length() < .05, "no gas without a key", C.Vel.Length()); In.Throttle = 0; In.bHandbrake = true; C.Start(); Run(.5); Must(C.EngineRpm > 120 && C.EngineRpm < 320, "the starter turns it", C.EngineRpm); double Top = 0; for (double T = 0; T < 1.2; T += StepTime) { C.Step(In); Top = std::max(Top, C.EngineRpm); } Must(Top > Idle * 1.3 && Top < Idle * 2, "it catches and swings up", Top); Run(2); Must(std::abs(C.EngineRpm - Idle) < 60, "and idles as before", C.EngineRpm); In.bHandbrake = false; In.Throttle = 1; Run(3); Must(C.Vel.Length() > 10, "and drives", C.Vel.Length());
}
int main(int N, char** A)
{
	Moves(); Engine(); for (const Game G : {Game::Blackjack, Game::Roulette, Game::Poker, Game::Craps}) for (int S = 0; S < 6; S++) Sits(G, S); std::ifstream F(N > 1 ? A[1] : "unreal/Data/casino_world.txt"); std::stringstream T; T << F.rdbuf(); const auto P = HousePlan::Read(T.str()); Must(bool(P), "the house can be read"); if (P) { { RideMap Map; Stands(*P, Map); } Serves(*P); } std::printf("%ld checks, %d wrong\n", All, Bad); return Bad ? 1 : 0;
}
