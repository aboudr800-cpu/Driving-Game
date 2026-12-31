// The police without a picture. Police <folder with the maps>: whole chases with one and several players, what is sent over the network, and what it all costs.
// Police <map.ride> <in> <out>: answers the questions of tools/unreal/match_police.mjs, one on each line.
#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <sstream>
#include "../Source/ForARide/Police/Chase.h"
#include "../Source/ForARide/Police/Sight.h"
#include "../Source/ForARide/Police/Touch.h"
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
		D.Aim.Choose = [this](const Junction& M, const Junction::End& E, int, int Way) { if (N.bMixed) { const Junction::End& T = &E == &M.A ? M.B : M.A; const int Side = N.SideOf(T.Strip), Go = T.Out ? T.Out : Side ? Side : Rnd() < .5 ? 1 : -1; return (Side && Go != Side) || (M.bSlip && N.SideOf(E.Strip) != Way) || N.Strips[size_t(T.Strip)].bQuiet || Rnd() > (M.bBoth ? .1 : .6) ? 0 : Go; } if (Rnd() > K.Turns) return &E == &M.B && E.Out ? Rnd() < .5 ? 1 : -1 : 0; const auto& O = &E == &M.A ? M.B : M.A; if (O.Out) return O.Out; if (N.bHighway) return D.Ahead.Way[size_t(std::max(0, D.Ahead.N - 1))] < 0 ? 1 : -1; return Rnd() < .5 ? 1 : -1; };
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

static int Answer(const char* MapName, const char* InName, const char* OutName)
{
	RideMap M; if (!Load(M, MapName)) { std::puts("the map file cannot be read"); return 1; }
	RoadNet N(M); std::ifstream In(InName); std::ofstream Out(OutName); Out.precision(17); std::string Line; const auto Stand = [&](CarPhysics& C, std::istream& L) { double X, Z, Yaw, V; L >> X >> Z >> Yaw >> V; C.Launch({X, Z, Yaw}, V); C.Step({}); C.Hit = 0; };
	const auto Where = [](std::istream& L) { Stop S; L >> S.Strip >> S.I >> S.Lat; S.bOn = true; return S; };
	while (std::getline(In, Line))
	{
		std::istringstream L(Line); std::string Do; L >> Do;
		if (Do == "levels") { for (const Skill& S : Levels()) { Out << S.Id << ' ' << S.Name; for (const PoliceKind K : S.Fleet) Out << ' ' << PoliceCarOf(K).Spec.Id; for (const double V : {S.Grip, S.Line, S.Think, S.Look, double(S.Gates), S.Margin, S.Push, S.Dare, S.Slip, S.React, S.Sight, S.Side, double(S.Guess), S.GiveUp, double(S.Cars), double(S.Calls), S.First, S.Join, S.Arrive, S.Wreck, double(S.bAhead), double(S.bWrongWay), double(S.bBeside), double(S.bBlock), double(S.bNudge), S.Ram, S.Rest, S.Hold, S.Power, S.Tires, S.Lift, S.Lag}) Out << ' ' << V; Out << ' '; } }
		else if (Do == "car")
		{
			int Car, Engine, Kind, Level; Tune T; L >> Car >> Engine >> Kind >> Level >> T.Power >> T.Grip; const CarSpec& B = Cars()[size_t(Car)]; Mods Parts = B.Usual; if (Engine >= 0) { Parts = {}; Parts.Engine = Engine; } const CarSpec S = Dispatch(PoliceCarOf(PoliceKind(Kind)), B.Fitted(Parts), T, Levels()[size_t(Level)]);
			Out << S.Id; for (const double V : {S.Mass, S.Wheelbase, S.Track, S.FrontWeight, S.CgHeight, S.Length, S.Width, S.Height, S.WheelRadius, S.Nose, S.Torque, S.Idle, S.Redline, S.Reverse, S.Final, S.ShiftTime, S.FrontDrive, S.DiffLock, S.DragArea, S.Downforce, S.RearDownforce, S.Grip, S.RearGrip, S.Bite, S.Ride, S.Brake, S.SteerLock, S.Swing, S.LoadSense, S.WheelInertia, S.Drop, S.Slide, S.Horsepower()}) Out << ' ' << V; for (const double G : S.Gears) Out << ' ' << G; for (const Pair& P : S.Pull.Points) Out << ' ' << P[0] << ' ' << P[1]; for (const Pair& P : S.Hull()) Out << ' ' << P[0] << ' ' << P[1];
		}
		else if (Do == "net") { Out << N.Gap; for (const Junction& J : N.Meets) Out << ' ' << J.A.Strip << ' ' << J.A.I << ' ' << J.B.Strip << ' ' << J.B.I << ' ' << J.B.Out << ' ' << J.bBoth; }
		else if (Do == "line") { size_t S; L >> S; for (const float F : N.Lines[S]) Out << F << ' '; }
		else if (Do == "spot") { double X, Z; L >> X >> Z; Stop S; N.Spot(X, Z, S); Out << S.Strip << ' ' << S.I << ' ' << S.bOn; if (S.I >= 0) Out << ' ' << S.T << ' ' << S.Lat << ' ' << S.Dx << ' ' << S.Dz; }
		else if (Do == "trip") { const Stop A = Where(L), B = Where(L); int Way; double Turn; L >> Way >> Turn; const Trip T = N.Find(A, B, Way, Turn); Out << T.D << ' ' << T.Way << ' ' << (T.Meet ? T.Meet->A.I : -1); }
		else if (Do == "lay")
		{
			const Stop A = Where(L); int Way, bB, BWay; uint32_t Seed; double Far, Taste; Stop B = Where(L); L >> Way >> bB >> BWay >> Far >> Taste >> Seed; const auto Rnd = Dice(Seed); Route R; N.Lay(R, A, Way, bB ? &B : nullptr, BWay, Far, Taste, Seed ? Chooser([&](const Junction& J, const Junction::End& E, int, int) { return Rnd() < .6 ? &E == &J.A ? J.B.Out : Rnd() < .5 ? 1 : -1 : 0; }) : Chooser());
			Out << R.N << ' ' << R.bEnd; for (size_t I = 0; I < size_t(R.N); I++) Out << ' ' << R.X[I] << ' ' << R.Z[I] << ' ' << R.Lo[I] << ' ' << R.Hi[I] << ' ' << R.Line[I] << ' ' << R.Lane[I] << ' ' << R.K[I] << ' ' << R.Bank[I];
		}
		else if (Do == "sees") { int Level; double X, Y, Z, Reach; CarPhysics C(PoliceCarOf(PoliceKind::Charger).Spec, M); L >> Level; Stand(C, L); L >> X >> Y >> Z >> Reach; Out << Sees(M, C, Levels()[size_t(Level)], {X, Y, Z}, Reach); }
		else if (Do == "touch")
		{
			int Ka, Kb; L >> Ka >> Kb; CarPhysics A(Cars()[size_t(Ka)].Fitted(Cars()[size_t(Ka)].Usual), M), B(PoliceCarOf(PoliceKind(Kb)).Spec, M); Stand(A, L); Stand(B, L); L >> B.Pos.X >> B.Pos.Z >> B.Vel.X >> B.Vel.Z >> B.Ang.Y; B.Pos.Y = A.Pos.Y; const double H = Collide(A, B); Out << H; for (const CarPhysics* C : {&A, &B}) Out << ' ' << C->Pos.X << ' ' << C->Pos.Z << ' ' << C->Vel.X << ' ' << C->Vel.Z << ' ' << C->Ang.Y << ' ' << C->Hit;
		}
		else if (Do == "drive") // one driver among others: the first plan, and what it does with wheel and pedals for some time
		{
			int Level, Kind, Ticks, Many, bR, bTo, ToWay, Way; uint32_t Seed; L >> Level >> Kind >> Seed >> Ticks; CarPhysics C(PoliceCarOf(PoliceKind(Kind)).Spec, M); Stand(C, L); PoliceDriver D(C, N, Levels()[size_t(Level)], Dice(Seed)); double R; L >> D.Aim.Cap >> bR >> R >> D.Aim.Pull >> Way >> bTo; if (bR) D.Aim.R = R; D.Aim.Way = Way; D.Aim.To = Where(L); D.Aim.bTo = bTo; L >> ToWay; D.Aim.ToWay = ToWay;
			L >> Many; std::vector<Person> People(static_cast<size_t>(Many)); for (Person& P : People) { int bSoft; L >> P.X >> P.Y >> P.Z >> P.Vx >> P.Vz >> P.Fx >> P.Fz >> P.Length >> P.Width >> bSoft >> P.Blink; P.bSoft = bSoft; }
			for (int T = 0; T < Ticks; T++) { D.Drive(1. / 60, People); if (!T) { Out << D.Ahead.N; for (size_t I = 0; I < size_t(D.Ahead.N); I++) Out << ' ' << D.R[I] << ' ' << D.V[I]; } Out << ' ' << D.State.Steer << ' ' << D.State.Throttle << ' ' << D.State.Brake << ' ' << D.State.bHandbrake << ' ' << C.Pos.X << ' ' << C.Pos.Z; for (int S = 0; S < 4; S++) C.Step(D.State); for (Person& P : People) { P.X += P.Vx / 60; P.Z += P.Vz / 60; } }
		}
		else if (Do == "rails") // a chase in which every car is put where the question says, sixty times a second: what the police know and decide, without a hair that decides anything
		{
			std::string Level; uint32_t Seed; int Ticks, bPatrol; L >> Level >> Seed >> bPatrol >> Ticks; const auto Rnd = Dice(Seed); CarPhysics C(Cars()[1].Fitted(Cars()[1].Usual), M); const auto T = Traffic::For(M, Rnd); T->Amount = 0; Chase H(M, *T, Level, Rnd); H.bRoam = true;
			for (int K = 0; K < Ticks; K++)
			{
				const auto Put = [&](CarPhysics* Car) { double X, Z, Yaw, V; L >> X >> Z >> Yaw >> V; if (Car) { Car->Launch({X, Z, Yaw}, V); Car->Fwd = {-std::sin(Yaw), 0, -std::cos(Yaw)}; Car->Right = {std::cos(Yaw), 0, -std::sin(Yaw)}; } }; Put(&C); L >> H.Reach; for (int Q = 0; Q < 6; Q++) { CarPhysics* Car = nullptr; for (auto& U : H.Units) if (U->Id % 6 == Q) Car = &U->Car; Put(Car); }
				if (!K) { H.Join(1, C); if (bPatrol) H.Patrol(); else H.Begin(1); }
				for (int S = 0; S < 4; S++) H.Step();
				const Wanted& W = *H.Find(1); if (K % 6 != 5) continue;
				Out << int(W.State) << ' ' << W.Hold << ' ' << W.Unseen << ' ' << W.Calls << ' ' << std::max(W.Next, -9.) << ' ' << H.Units.size() << ' ' << W.Ideas.size(); double Sum = 0; for (const Idea& I : W.Ideas) Sum += I.I * I.W + I.V + I.Way; Out << ' ' << Sum; for (const auto& U : H.Units) { const Goal& G = U->Driver.Aim; Out << ' ' << U->Id << ' ' << int(U->Kind) << ' ' << int(U->Job) << ' ' << U->bSiren << ' ' << U->bOut << ' ' << U->Along << ' ' << G.Cap << ' ' << G.R.value_or(99) << ' ' << G.Pull << ' ' << G.Way << ' ' << G.Back << ' ' << (G.bTo ? G.To.I : -1) << ' ' << (G.Trail != nullptr) << ' ' << (G.Skip != nullptr) << ' ' << U->Side << ' ' << int(U->Plan); } Out << " |";
			}
		}
		else if (Do == "chase") // a whole one: how it went in numbers, then where everybody was every second
		{
			std::string Level, Kind, Start; int CarNr; uint32_t Seed; double Amount, X, Z, Yaw, V, Seconds; L >> Level >> Kind >> Start >> CarNr >> Seed >> Amount >> Seconds >> X >> Z >> Yaw >> V; const auto Rnd = Dice(Seed); CarPhysics C(Cars()[size_t(CarNr)].Fitted(Cars()[size_t(CarNr)].Usual), M);
			const auto T = Traffic::For(M, Rnd); T->bCareful = false; T->Amount = Amount; C.Launch({X, Z, Yaw}, V); C.Step({}); for (int K = 0; K < 30; K++) T->Step(.1, C); T->Leave(C.Pos.X, C.Pos.Z, 25);
			Chase H(M, *T, Level, Rnd); H.Join(1, C); Wanted& W = *H.Find(1); Runaway Run(C, H.Roads, Kind, Rnd); if (Start == "patrol") H.Patrol(); else H.Begin(1); double Active = 0, Near = 0, Gap = 0; int Ticks = 0; std::ostringstream Trace; Trace.precision(10);
			for (; Ticks < Seconds * 240 && (W.Active() || W.State == Hunt::Patrol); Ticks++)
			{
				if (Ticks % 4 == 0) { H.Crowd(); Run.Drive(1. / 60, H.People, H.Active()); } C.Hit = 0; C.Step(Run.D.State); T->Step(StepTime, C); H.Step();
				if (Ticks % 24 == 0 && W.Active()) { double G = 1e4; for (const auto& U : H.Units) if (!U->bOut) G = std::min(G, U->Near); Active += .1; Gap += std::min(G, 999.); if (G < 40) Near += .1; }
				if (Ticks % 240 == 239) { Trace << ' ' << C.Pos.X << ' ' << C.Pos.Z << ' ' << H.Units.size() << ' ' << (H.Units.empty() ? 0 : H.Units[0]->Car.Pos.X) << ' ' << (H.Units.empty() ? 0 : H.Units[0]->Car.Pos.Z); }
			}
			Out << int(W.State) << ' ' << Active << ' ' << Near << ' ' << Gap << ' ' << H.Log.Touches << ' ' << H.Log.Hits << ' ' << H.Log.Wrecks << ' ' << H.Made << Trace.str();
		}
		Out << '\n';
	}
	return 0;
}

// ---- on its own
static int Bad = 0;
static void Check(bool bGood, const char* What) { if (!bGood) { Bad++; std::printf("  WRONG: %s\n", What); } }

static void Network()
{
	const auto Rnd = Dice(5); double Worst = 0, Angle = 0, Fast = 0; for (int K = 0; K < 20000; K++)
	{
		PoliceNow P; P.Id = int(Rnd() * 65535); P.Kind = PoliceKind(int(Rnd() * 3)); P.Job = PoliceJob(int(Rnd() * 5)); P.bSiren = Rnd() < .5; P.Of = int(Rnd() * (MostPlayers + 1)) - 1; P.Pos = {(Rnd() - .5) * 48000, Rnd() * 1500 - 100, (Rnd() - .5) * 48000}; P.Vel = {(Rnd() - .5) * 240, (Rnd() - .5) * 20, (Rnd() - .5) * 240}; P.Rot = Quat{Rnd() - .5, Rnd() - .5, Rnd() - .5, Rnd() - .5}.Unit(); P.Steer = Rnd() * 1.2 - .6; P.Spin = Rnd() * 8 - 4;
		uint8_t B[PoliceNow::Bytes]; P.Pack(B); PoliceNow Q; Q.Unpack(B); Check(Q.Id == P.Id && Q.Kind == P.Kind && Q.Job == P.Job && Q.bSiren == P.bSiren && Q.Of == P.Of, "what a police car is, over the network");
		Worst = std::max(Worst, (P.Pos - Q.Pos).Length()); Fast = std::max(Fast, (P.Vel - Q.Vel).Length()); Angle = std::max(Angle, 2 * std::acos(std::min(1., std::abs(P.Rot.X * Q.Rot.X + P.Rot.Y * Q.Rot.Y + P.Rot.Z * Q.Rot.Z + P.Rot.W * Q.Rot.W)))); Check(std::abs(P.Steer - Q.Steer) < .0051 && std::abs(P.Spin - Q.Spin) < .00051, "steering and spin over the network"); if (Bad > 5) return;
	}
	Check(Worst < .003 && Fast < .005 && Angle < .0002, "place, speed and turning over the network");
	PoliceNews N, Q; for (int I = 0; I < 5; I++) N.Players.push_back({I * 300, Hunt(I + 1), I / 5.}); for (int I = 0; I < 7; I++) { PoliceNow P; P.Id = I + 1; P.Of = I % 5; P.Pos = {I * 10., 3, 4}; N.Units.push_back(P); }
	std::vector<uint8_t> B; N.Pack(B); Check(Q.Unpack(B) && Q.Units.size() == 7 && Q.Players.size() == 5 && Q.Players[4].State == Hunt::Caught && Q.Units[6].Id == 7 && std::abs(Q.Players[2].Held - .4) < .003, "a whole message"); std::printf("network: %zu bytes for 5 players and 7 cars; off by %.2f mm, %.4f degrees, %.1f mm/s at most\n", B.size(), Worst * 1000, Angle * 57.3, Fast * 1000);
	for (size_t L = 0; L < B.size(); L++) Check(!Q.Unpack(std::span<const uint8_t>(B.data(), L)), "a message that was cut off is refused");
	Check(Q.Units.size() == 7, "a refused message changes nothing");
	for (int K = 0; K < 20000; K++) { std::vector<uint8_t> R(size_t(Rnd() * 250)); for (uint8_t& X : R) X = uint8_t(Rnd() * 256); if (R.size() > 2) { R[0] = B[0]; R[1] %= MostPlayers + 1; R[2] %= MostUnits + 2; R.resize(3 + size_t(R[1]) * 4 + size_t(R[2]) * PoliceNow::Bytes); } if (Q.Unpack(R)) for (const PoliceNow& P : Q.Units) Check(std::isfinite(P.Rot.X + P.Rot.W + P.Pos.X) && int(P.Kind) < 3 && int(P.Job) < 5 && P.Of < MostPlayers, "nonsense stays harmless"); }
	PoliceNow P; P.Vel = {0, 0, -30}; P.Spin = .5; for (int I = 0; I < 10; I++) P.Drift(.01); PoliceNow R; R.Vel = {0, 0, -30}; R.Spin = .5; R.Drift(.1); Check((P.Pos - R.Pos).Length() < .01 && P.Pos.Z < -2.9 && P.Pos.X < 0, "carried on between two messages");
}

struct Rider { CarPhysics Car; std::unique_ptr<Runaway> Run; bool bStop = false; Rider(const CarSpec& S, const RideMap& M) : Car(S, M) {} };
struct Party // several players on one map with traffic round the first
{
	const RideMap& M; std::function<double()> Rnd; std::unique_ptr<Traffic> T; Chase H; std::map<int, std::unique_ptr<Rider>> Riders; double Ms = 0, Slowest = 0; int Steps = 0, Switches = 0, Jumps = 0; std::map<int, int> After; std::map<int, Vec> Last;
	Party(const RideMap& Map_, const std::string& Level, uint32_t Seed, double Amount) : M(Map_), Rnd(Dice(Seed)), T(Traffic::For(M, Rnd)), H(M, *T, Level, Rnd) { T->Amount = Amount; }
	Rider& Add(int Id, size_t Car, int Point, double V, const std::string& Kind) { auto R = std::make_unique<Rider>(Cars()[Car % Cars().size()].Fitted({}), M); R->Car.Launch(M.OnRoad(Point, 2), V); R->Car.Step({}); H.Join(Id, R->Car); R->Run = std::make_unique<Runaway>(R->Car, H.Roads, Kind, Rnd); return *(Riders[Id] = std::move(R)); }
	void Go(double Seconds, const std::function<void()>& Look = {})
	{
		for (int N = 0; N < int(Seconds * 240); N++, Steps++)
		{
			if (Steps % 4 == 0) { H.Crowd(); for (auto& [Id, R] : Riders) R->Run->Drive(1. / 60, H.People, H.Active(Id)); }
			for (auto& [Id, R] : Riders) { Input I = R->Run->D.State; if (R->bStop) { I = {}; I.Brake = R->Car.Speed() > .3 ? 1 : 0; I.bHandbrake = R->Car.Speed() < 1; } R->Car.Step(I); } if (!Riders.empty()) T->Step(StepTime, Riders.begin()->second->Car);
			const auto T0 = std::chrono::steady_clock::now(); H.Step(); const double Took = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - T0).count(); Ms += Took; Slowest = std::max(Slowest, Took);
			for (const Wanted& W : H.Seats) if (W.Hit > 0 && !(W.Pushed.Length() > 0)) Bad++; // whoever was hit was pushed, and it is known how far
			for (const auto& U : H.Units) { const auto W = After.find(U->Id); if (W != After.end() && W->second != U->Of) Switches++; After[U->Id] = U->Of; const auto L = Last.find(U->Id); if (L != Last.end() && (L->second - U->Car.Pos).Length() > (U->bOut ? 2.5 : 1.2)) Jumps++; /* a wreck may be thrown clear of what it ran into */ Last[U->Id] = U->Car.Pos; if (!std::isfinite(U->Car.Pos.X + U->Car.Vel.X)) Bad++; }
			if (Look && Steps % 24 == 0) Look();
		}
	}
	int CarsOf(int Id) { int N = 0; const Wanted* W = H.Find(Id); if (W) for (const auto& U : H.Units) N += !U->bOut && U->Of == int(W - H.Seats.data()); return N; }
};

static void Alone(const RideMap& M, const char* Name)
{
	RoadNet N(M); std::printf("%s: %zu strips, %zu places where they meet, points %g m apart, %d in a route\n", Name, N.Strips.size(), N.Meets.size(), N.Gap, N.bHighway ? 150 : int(450 / N.Gap)); for (const Junction& J : N.Meets) { const RoadPoint &A = M.Points()[size_t(J.A.I)], &B = M.Points()[size_t(J.B.I)]; Check(std::hypot(double(A.X) - B.X, double(A.Z) - B.Z) < 3, "the two places of a meeting are the same place"); }
	// From every road to every other one there is a way, and the route that is laid goes there without a jump.
	const auto Rnd = Dice(3); int Ways = 0; for (int K = 0; K < 200; K++) { Stop A, B; for (Stop* S : {&A, &B}) { const size_t R = size_t(Rnd() * double(N.Strips.size())); S->Strip = int(R); S->I = N.Strips[R].From + int(Rnd() * N.Strips[R].N); S->Lat = 2; } const int Way = Rnd() < .5 ? 1 : -1; const Trip T = N.Find(A, B, Way); if (std::isfinite(T.D)) Ways++; Route R; N.Lay(R, A, Way, &B, 1, 440, 1, {}); Check(R.N > 3, "a route"); for (size_t I = 1; I < size_t(R.N); I++) Check(R.S[I] - R.S[I - 1] < 16, "no jumps in a route"); } Check(Ways == 200, "a way from everywhere to everywhere");
	for (const char* Level : {"easy", "medium", "hard"})
	{
		double Near = 0, All = 0, Off = 0, Ms = 0, Slowest = 0; int Caught = 0, Lost = 0, Touches = 0, Jumps = 0, Steps = 0; const uint32_t Chases = Level[0] == 'h' ? 12 : 3; /* three hard ones alone may all go oddly */ for (uint32_t S = 0; S < Chases; S++)
		{
			Party P(M, Level, S * 977 + 13, 1); P.Add(1, S + 1, 900 + int(S % 3) * 2300 + int(S / 3) * 137, N.bHighway ? 40 : 22, S % 3 == 1 ? "tricky" : "quick"); P.H.Begin(1); Wanted& W = *P.H.Find(1); Check(W.Active() && P.H.Units.size() == 1, "a chase begins with one police car");
			P.Go(60, [&] { if (!W.Active()) return; All++; double G = 1e4; for (const auto& U : P.H.Units) { G = std::min(G, U->Near); Off += U->Car.GroundedWheels > 2 && !U->Car.Wheels[2].bPaved; } Near += G < 60; Check(int(P.H.Units.size()) <= FewUnits, "never too many police cars"); }); Caught += W.State == Hunt::Caught; Lost += W.State == Hunt::Lost; Touches += P.H.Log.Touches; Jumps += P.Jumps; Ms += P.Ms; Steps += P.Steps; Slowest = std::max(Slowest, P.Slowest);
		}
		Check(Jumps == 0, "a police car is never put anywhere else"); Check(All > 0 && (Level[0] != 'h' || Near / All > .5), "they stay with the player"); std::printf("  %s: within 60 m %.0f%% of the time, off the asphalt %.0f s of %.0f, touches %d, caught %d, lost %d of %u; %.4f ms a step, slowest %.2f\n", Level, 100 * Near / All, Off / 10, All / 10, Touches, Caught, Lost, Chases, Ms / Steps, Slowest);
	}
}

// The big map: highway, ramps and small roads in one net. Every trip between any two places, and chases that begin on each kind of road.
static void World(const RideMap& M, int Part)
{
	const auto T0 = std::chrono::steady_clock::now(); RoadNet N(M); const double Made = std::chrono::duration<double>(std::chrono::steady_clock::now() - T0).count(); const auto& P = M.Points(); const auto& R = N.Strips; if (!Part)
	{
		int Slips = 0, Gaps = 0, Ends = 0; for (const Junction& J : N.Meets) { const RoadPoint &A = P[size_t(J.A.I)], &B = P[size_t(J.B.I)]; (J.bSlip ? Slips : J.bBoth ? Gaps : Ends)++; const double D = std::hypot(double(A.X) - B.X, double(A.Z) - B.Z); if (!(D < (J.bSlip ? 17 : 9)) || std::abs(A.Y - B.Y) > 1) { Bad++; std::printf("  WRONG: a meeting %.1f m apart, %.1f m in height at %.0f %.0f\n", D, A.Y - B.Y, A.X, A.Z); } }
		std::printf("%zu strips, %zu meetings: %d ramps at the highway, %d openings in its middle, %d ends of roads; made in %.2f s\n", R.size(), N.Meets.size(), Slips, Gaps, Ends, Made); Check(Slips == 56 && Gaps >= 15, "the meetings of the big map");
		const auto Rnd = Dice(3); int None = 0, Turns = 0, Against = 0; double Ms = 0, Slow = 0, Jump = 0, Bend = 0, Step = 0; for (int K = 0; K < 3000; K++)
		{
			Stop A, B; for (Stop* S : {&A, &B}) { do S->Strip = int(Rnd() * double(R.size())); while (R[size_t(S->Strip)].bQuiet); const Ribbon& L = R[size_t(S->Strip)]; S->I = L.From + 30 + int(Rnd() * (L.N - 60)); S->Lat = (L.Side ? L.Side : 1) * (L.bBig ? 6.8 : 2); }
			int Way = N.SideOf(A.Strip); if (!Way) Way = Rnd() < .5 ? 1 : -1; const auto T1 = std::chrono::steady_clock::now(); Route Q; N.Lay(Q, A, Way, &B, N.SideOf(B.Strip) ? N.SideOf(B.Strip) : 1, 440, .8, {}); const double T = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - T1).count(); Ms += T; Slow = std::max(Slow, T); if (!std::isfinite(Q.D)) None++;
			for (size_t I = 1; I < size_t(Q.N); I++) { const double D = Q.S[I] - Q.S[I - 1]; if (D > Jump) { Jump = D; if (D > 20) std::printf("  a jump of %.0f m at %.0f %.0f\n", D, Q.X[I], Q.Z[I]); } if (Q.I[I] >= 0 && Q.I[I - 1] >= 0) Step = std::max(Step, std::abs(double(P[size_t(Q.I[I])].Y) - P[size_t(Q.I[I - 1])].Y)); else Turns++; if (Q.I[I] >= 0) { const int St = M.LineOf(Q.I[I]); if (M.Lines()[size_t(St)].bOneWay && Q.Way[I] < 0) Against++; } Bend = std::max(Bend, std::abs(Q.K[I])); }
		}
		std::printf("3000 trips: %d without a way, longest step %.1f m, most height between points %.1f m, up ramps the wrong way %d of them; %.3f ms each, slowest %.2f\n", None, Jump, Step, Against, Ms / 3000, Slow); Check(!None, "a way from everywhere to everywhere"); Check(Jump < 20 && Step < 2, "no jumps in a route");
	}
	for (int K = 0; K < 8; K++) if (K % 4 == Part)
	{
		static constexpr int Where[] = {0, 18, 24, 0, 17, 25, 1, 22}; const RoadLine& L = M.Lines()[size_t(Where[K])]; const int At = L.From + L.Count * (K + 2) / 12; Party G(M, K % 3 == 2 ? "medium" : "hard", uint32_t(K * 977 + 13), 1); Rider& Me = G.Add(1, size_t(K), At, L.bDivided ? 38 : 18, K % 2 ? "quick" : "reckless"); G.H.Begin(1); Wanted& W = *G.H.Find(1); double Near = 0, All = 0, Off = 0; int Moves = 0, Was = -1; size_t Most = 0; double Fell = 0;
		G.Go(80, [&] { Stop S; N.Spot(Me.Car.Pos.X, Me.Car.Pos.Z, S, Me.Car.Pos.Y); if (S.bOn && S.Strip != Was) { Moves += Was >= 0; Was = S.Strip; } if (!W.Active()) return; All++; double D = 1e4; for (const auto& U : G.H.Units) { D = std::min(D, U->Near); Off += U->Car.GroundedWheels > 2 && !U->Car.Wheels[2].bPaved; Fell = std::max(Fell, M.Sample(U->Car.Pos.X, U->Car.Pos.Z, U->Car.Pos.Y).Height - U->Car.Pos.Y); } Near += D < 60; Most = std::max(Most, G.H.Units.size()); });
		std::printf("chase from road %d: %.0f s, police within 60 m %.0f%%, off the asphalt %.0f s, %zu cars at most, player changed roads %d times, %s; %.3f ms a step, slowest %.1f\n", Where[K], All / 10, 100 * Near / std::max(1., All), Off / 10, Most, Moves, W.State == Hunt::Caught ? "caught" : W.State == Hunt::Lost ? "lost" : "still on", G.Ms / G.Steps, G.Slowest); Check(!G.Jumps, "a police car is never put anywhere else"); Check(Fell < .5, "nobody falls through"); Check(Near > All * .3, "they stay with the player");
	}
	std::printf("%d wrong\n", Bad);
}

static void Together(const RideMap& M, const char* Name)
{
	const bool bHighway = M.Divide() > 0; const double V = bHighway ? 35 : 20; const int Gap = bHighway ? 10 : 14;
	{ // three close together: four cars for all, and nobody without one
		Party P(M, "hard", 77, .5); for (int I = 0; I < 3; I++) P.Add(10 + I, size_t(I), 3000 + I * Gap, V, "quick");
		for (int I = 0; I < 3; I++) P.H.Begin(10 + I);
		int Without = 0, Looks = 0; size_t Most = 0;
		P.Go(20); P.Switches = 0; P.Go(40, [&] { int Wants = 0, Fit = 0; for (int I = 0; I < 3; I++) Wants += P.H.Active(10 + I); for (int I = 0; I < 3; I++) if (P.H.Active(10 + I)) { Looks++; Without += !P.CarsOf(10 + I); Fit += P.CarsOf(10 + I); } Most = std::max(Most, P.H.Units.size()); Check(Fit <= std::max(LevelOf("hard").Cars, Wants), "the level's cars are for all together"); });
		std::printf("%s, 3 players: %zu police cars at most, without one %.1f%% of the time, %d changes in 40 s, %.4f ms a step, slowest %.2f\n", Name, Most, 100. * Without / std::max(Looks, 1), P.Switches, P.Ms / P.Steps, P.Slowest); Check(Looks > 0 && Without < Looks * .2, "every wanted player has a car"); Check(P.Switches < 30, "they do not change all the time"); Check(P.Jumps == 0, "nobody is put anywhere else");
	}
	{ // one gives up and is caught, the other goes on; the first leaves; somebody else joins and hits a police car
		Party P(M, "hard", 78, 0); Rider& A = P.Add(1, 0, 4000, V, "quick"); P.Add(2, 1, 4000 + Gap * 5, V, "quick"); std::vector<std::pair<News, int>> Heard; P.H.Tell = [&](News W, int Id) { Heard.push_back({W, Id}); }; P.H.Begin(1); P.H.Begin(2); P.Go(5); A.bStop = true; for (int S = 0; S < 60 && P.H.Active(1); S++) P.Go(1);
		Check(P.H.Find(1)->State == Hunt::Caught, "who stands still is caught"); Check(P.H.Active(2), "the other is still chased"); Check(P.H.Find(2)->Hold < 2, "nobody is held for somebody else"); const bool bSaid = std::find(Heard.begin(), Heard.end(), std::pair{News::Caught, 1}) != Heard.end() && std::find(Heard.begin(), Heard.end(), std::pair{News::Caught, 2}) == Heard.end(); Check(bSaid, "only the one who was caught hears of it");
		P.Go(15); if (P.H.Active(2)) Check(P.CarsOf(2) > 0, "those who are done help with the other"); P.H.Leave(1); P.Riders.erase(1); Check(!P.H.Find(1), "gone"); P.Go(5); const size_t Were = P.H.Units.size(); P.H.Leave(2); P.Riders.erase(2); Check(P.H.Units.empty() && Were > 0, "no police without players"); P.Go(1);
	}
	{ // who is clearly closer to somebody else goes there, one always stays, and ten wanted players have ten cars
		Party P(M, "hard", 82, 0); P.Add(1, 0, 6000, V, "quick"); P.H.Begin(1); for (int S = 0; S < 60 && P.CarsOf(1) < 3; S++) P.Go(1);
		const int Had = P.CarsOf(1); Check(Had >= 3, "several cars after one"); const auto Close = [&](int Id, double Far) { int N = 0; const size_t Seat = size_t(P.H.Find(Id) - P.H.Seats.data()); for (const auto& U : P.H.Units) N += !U->bOut && U->Of == int(Seat) && U->NearTo[Seat] < Far; return N; };
		const auto& Last = *P.H.Units.back(); RoadNet N(M); Stop At; N.Spot(Last.Car.Pos.X, Last.Car.Pos.Z, At); Rider& B = P.Add(2, 1, M.StepAlong(At.I, 8), V, "quick"); P.H.Begin(2); P.Go(.5); Check(P.CarsOf(2) == 1 && P.CarsOf(1) == Had - 1 && Close(2, 260) == 1, "one that is there takes over"); (void)B;
		for (int I = 3; I <= MostPlayers; I++) { P.Add(I, size_t(I), 6000 + I * 60, V, "quick"); P.H.Begin(I); } int Least = 0, Wants = 0; for (int S = 0; S < 60 && Least < 1; S++) { P.Go(1); Least = 9; Wants = 0; for (int I = 1; I <= MostPlayers; I++) if (P.H.Active(I)) { Wants++; Least = std::min(Least, P.CarsOf(I)); } } Check(Least >= 1 && Wants >= 3, "one for every wanted player");
		std::printf("%s, ten wanted: %d still chased, everyone with a car after %.0f s, %zu police cars, %.4f ms a step\n", Name, Wants, P.H.Time, P.H.Units.size(), P.Ms / P.Steps);
	}
	{ // ten at once, coming and going all the time; the same numbers make the same chase
		double Sum[2] = {0, 0}; for (int Round = 0; Round < 2; Round++)
		{
			Party P(M, "hard", 79, .5); const auto Rnd = Dice(9); int Next = 1; size_t Most = 0; for (int S = 0; S < 24; S++)
			{
				if (P.Riders.size() < size_t(MostPlayers) && Rnd() < .8) { const int Id = Next++; P.Add(Id, size_t(Id), 2000 + int(Rnd() * 400), V, Rnd() < .5 ? "tricky" : "reckless"); if (Rnd() < .8) P.H.Begin(Id); } if (P.Riders.size() > 1 && Rnd() < .3) { auto It = P.Riders.begin(); std::advance(It, int(Rnd() * double(P.Riders.size()))); P.H.Leave(It->first); P.Riders.erase(It); }
				P.Go(1.5); Most = std::max(Most, P.H.Units.size()); Check(P.H.Units.size() <= size_t(MostUnits), "never too many police cars"); std::vector<uint8_t> B; const PoliceNews N = P.H.Now(); N.Pack(B); PoliceNews Q; Check(Q.Unpack(B) && Q.Units.size() == P.H.Units.size() && Q.Players.size() == P.Riders.size(), "news of the chase");
			}
			for (const auto& U : P.H.Units) Sum[Round] += U->Car.Pos.X + U->Car.Pos.Z * 3;
			if (Round) std::printf("%s, up to ten players coming and going: %zu police cars at most, %d called in all, %.4f ms a step, slowest %.2f\n", Name, Most, P.H.Made, P.Ms / P.Steps, P.Slowest);
		}
		Check(Sum[0] == Sum[1], "the same numbers make the same chase");
	}
	{ // an eleventh has no seat, and a patrol that sees only the second one
		Party P(M, "medium", 80, 0); P.Add(1, 0, 5000, 5, "calm").bStop = true; P.Add(2, 1, 5000 + (bHighway ? 100 : 60), bHighway ? 55 : 32, "flat"); P.H.bRoam = true; P.H.Patrol(); Check(P.H.Find(1)->State == Hunt::Patrol && P.H.Find(2)->State == Hunt::Patrol && !P.H.Active(), "a patrol"); for (int S = 0; S < 90 && !P.H.Active(); S++) P.Go(1); Check(!P.H.Active(1), "nobody chases who stands"); std::printf("%s, patrol: the one who was too fast is %s after %.0f s\n", Name, P.H.Active(2) ? "chased" : "not seen", P.H.Time);
		for (int I = 3; I <= MostPlayers; I++) P.Add(I, 0, 9000, 5, "calm");
		CarPhysics C(Cars()[0], M); Check(!P.H.Join(MostPlayers + 1, C), "ten seats"); Check(P.H.Join(5, C) && P.H.Find(5)->Car == &C, "another car for the same player"); P.H.Leave(5); P.H.Leave(77); P.H.Begin(77); P.H.Clear(); P.Go(1); Check(P.H.Units.empty(), "no more police");
	}
}

static void Cost(const RideMap& M, const char* Name)
{
	Party P(M, "hard", 81, 1); P.Add(1, 1, 3000, M.Divide() > 0 ? 50 : 24, "quick"); P.H.Begin(1); P.Go(12); double Ms = 0; int Steps = 0; std::vector<double> Took; for (int S = 0; S < 120 * 10 && Steps < 240 * 30; S++) { const double Was = P.Ms; P.Slowest = 0; const bool bFour = P.H.Units.size() >= 4; P.Go(.1); if (bFour) { Ms += P.Ms - Was; Steps += 24; Took.push_back(P.Slowest); } if (!P.H.Active()) { P.H.Begin(1); } }
	std::sort(Took.begin(), Took.end()); if (Took.empty()) { std::printf("%s: never four cars at once\n", Name); return; } std::printf("%s, four cars or more: %.4f ms a step, %.3f ms a frame at 60; the slowest step in a tenth of a second %.2f ms as a rule, %.2f at worst (%d steps)\n", Name, Ms / Steps, Ms / Steps * 4, Took[Took.size() / 2], Took.back(), Steps);
}

int main(int Count, char** Names)
{
	if (Count > 2 && std::string(Names[1]) == "world") { RideMap M; if (!Load(M, Names[2])) return 1; World(M, Count > 3 ? std::atoi(Names[3]) : 0); return Bad != 0; }
	if (Count > 3) return Answer(Names[1], Names[2], Names[3]);
	const std::string Folder = Count > 1 ? Names[1] : "unreal/Data", Only = Count > 2 ? Names[2] : ""; Network(); for (const char* Name : {"highway", "canyon", "forest"}) { if (!Only.empty() && Only != Name) continue; RideMap M; if (!Load(M, Folder + "/" + Name + ".ride")) { std::printf("%s cannot be read\n", Name); return 1; } Alone(M, Name); Together(M, Name); Cost(M, Name); }
	std::printf(Bad ? "%d things are wrong\n" : "the police are all right\n", Bad); return Bad ? 1 : 0;
}
