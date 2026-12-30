//   compiled with all plain .cpp files; ./racers unreal/Data/racepark.ride races <from> <how many> | trouble
// How the strangers race on the circuit: passes, contact, spins, cars that get stuck, how close it is; and what they do when somebody stands in the way, crawls, or knocks them round.
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include "Race/Meet.h"
using namespace Ride; using Stage = Meet::Stage;
static int Checks = 0, Wrong = 0; static void Must(bool bGood, const std::string& What, double Is = 0, double Of = 0) { Checks++; if (!bGood) { Wrong++; std::printf("  WRONG %s: %.2f %.2f\n", What.c_str(), Is, Of); } }
struct Count_ { double Seconds = 0, CarSeconds = 0, Close = 0, Off = 0, Slow = 0, Pressed = 0, NearMe = 0; int Races = 0, Cars = 0, Passes = 0, MyPasses = 0, Knocks = 0, Hard = 0, Walls = 0, Spins = 0, Out = 0, Broke = 0, Longest = 0, Leads = 0; double Gap = 0; };
struct Table
{
	const RideMap& M; TrackDay Day; Records Board; Meet Q; CarPhysics C; RoadNet Roads; Skill How; Luck D; PoliceDriver Me; std::vector<Person> People; int Steps = 0; double Cash = 1e5;
	Table(const RideMap& Map, uint32_t From, const char* Car) : M(Map), Day(Map), Q(Map, Day, From), C(FindCar(Car)->Fitted({}), Map), Roads(Map), D(From), Me(C, Roads, How, [this] { return D.Any(); }) { How.Think = .05; How.Look = 4.4; How.Gates = 4; How.Margin = .6; How.Push = 1; How.Slip = .03; How.Line = .85; How.Grip = .86; Me.bFearless = true; Q.Car = &C; Q.bFree = true; Q.Cash = Cash; Q.Put = [this](const Place& P) { C.PutAt(P); }; C.PutAt(M.OnRoad(M.LapLine(), 1)); }
	void Step(const std::function<Input(Input)>& Hands = {})
	{
		Q.Before(); const Stage S = Q.Now(); Input In; In.bHandbrake = true; if (S == Stage::Laps || S == Stage::Board) { if (Steps % 4 == 0) { People.clear(); for (const auto& R : Q.Riders) if (!R->bOut) { const CarPhysics& X = *R->Car; Person P; P.X = X.Pos.X; P.Y = X.Pos.Y; P.Z = X.Pos.Z; P.Vx = X.Vel.X; P.Vz = X.Vel.Z; P.Fx = X.Fwd.X; P.Fz = X.Fwd.Z; P.Length = X.S.Length; P.Width = X.S.Width; P.Who = &X; People.push_back(P); } Me.Drive(StepTime * 4, People); } In = Me.State; if (Hands) In = Hands(In); } Steps++; C.Hit = 0; C.Step(In); Day.Step(StepTime, C, Board, "Me", 1); Q.Step(StepTime);
	}
	bool Begin(int Laps) { for (int K = 0; K < 240 * 4 && Q.Now() != Stage::Offer; K++) Step(); for (int K = 0; K < 3000 && !(Q.What().Laps == Laps && Q.What().Others >= 5); K++) Q.Next(); Q.Key(); for (int K = 0; K < 240 * 14 && Q.Now() != Stage::Laps; K++) Step(); return Q.Now() == Stage::Laps; }
};
static void OneRace(const RideMap& M, uint32_t From, Count_& N)
{
	static const char* const Drives[] = {"gt2rs", "m4", "mclaren", "gtd", "svj", "nismo"}; Table T(M, From, Drives[From % 6]); if (!T.Begin(2)) { Must(false, "a race begins"); return; } N.Races++; N.Cars += int(T.Q.Riders.size()) + 1; struct Has { double Knock = -9, Spin = -9, Off = 0, Slow = 0; }; std::map<const void*, Has> Of; std::vector<const void*> Was; double Now = 0, SinceOrder = 0; const double Long = T.Day.Laps.Length();
	const auto Far = [&](const Meet::Rider& R) { return R.Laps * Long + R.Clock->Metres(); }; double MyFar = 0; double Stands = 0;
	for (; Now < 420 && T.Q.Now() == Stage::Laps; Now += StepTime)
	{
		T.Step(); if (T.Steps % 4) continue; const double Dt = StepTime * 4; std::vector<std::pair<double, const void*>> Line; MyFar = T.Q.MyMetres(); Line.emplace_back(MyFar, &T);
		for (const auto& R : T.Q.Riders) { if (R->bOut) continue; Has& H = Of[R.get()]; const CarPhysics& X = *R->Car; const double V = X.Vel.Length(); N.CarSeconds += Dt; if (!R->bBroke) Line.emplace_back(Far(*R), R.get()); bool bAll = true; for (const WheelState& W : X.Wheels) bAll &= !W.bPaved; if (bAll) { N.Off += Dt; } if (V > 6 && std::abs(X.Beta) > .7 && Now - H.Spin > 4) { N.Spins++; H.Spin = Now; } if (V < 3 && Now > 5 && !R->bBroke) { H.Slow += Dt; N.Slow += Dt; Stands = std::max(Stands, H.Slow); } else H.Slow = 0; if (X.Hit > 1.2 && Now - H.Knock > 1.5) { H.Knock = Now; double Near = 99; Near = std::min(Near, (T.C.Pos - X.Pos).Length()); for (const auto& O : T.Q.Riders) if (O != R && !O->bOut) Near = std::min(Near, (O->Car->Pos - X.Pos).Length()); if (Near < 6.5) { N.Knocks++; N.Hard += X.Hit > 5; } else N.Walls++; } }
		std::sort(Line.begin(), Line.end(), [](const auto& A, const auto& B) { return A.first > B.first; }); for (size_t K = 1; K < Line.size(); K++) { const double G = Line[K - 1].first - Line[K].first; if (G < 45) N.Close += Dt; if ((Line[K].second == &T || Line[K - 1].second == &T) && G < 45) N.NearMe += Dt; } N.Seconds += Dt;
		if ((SinceOrder += Dt) > .5 && Now > 12) { SinceOrder = 0; std::vector<const void*> Is; for (const auto& L : Line) Is.push_back(L.second); if (Was.size() == Is.size()) for (size_t K = 0; K < Is.size(); K++) { const auto At = std::find(Was.begin(), Was.end(), Is[K]); if (At != Was.end() && size_t(At - Was.begin()) > K) { const int By = int(size_t(At - Was.begin()) - K); N.Passes += By; if (Is[K] == &T) N.MyPasses += By; } } if (!Was.empty() && !Is.empty() && Was[0] != Is[0]) N.Leads++; Was = Is; }
	}
	for (const auto& R : T.Q.Riders) { N.Out += R->bOut && !R->bBroke; N.Broke += R->bBroke; } N.Longest = std::max(N.Longest, int(Stands)); N.Gap += T.Q.PlaceNow();
}
// Kind 0: the player has stopped across the road behind a bend; 1: crawls in the middle; 2: weaves and brakes for nothing; 3: knocks others round; 4: comes the wrong way.
static void Trouble(const RideMap& M, int Kind)
{
	static const char* const Is[] = {"stands across the road", "crawls", "weaves and brakes", "spins others round", "comes the wrong way"}; Table T(M, uint32_t(40 + Kind), "m4"); if (!T.Begin(2)) { Must(false, "a race begins"); return; } int Hard = 0, Spun = 0, Rescued = 0; double Now = 0, Worst = 0, Next = 25, Stands = 0; std::map<const void*, double> Hurt, Knock, Still; std::map<const void*, int> Past; const double Long = T.Day.Laps.Length(); Luck D(5); const double From = Kind == 4 ? 30 : 12; /* in front of most of them */ bool bSet = false;
	for (; Now < 230 && T.Q.Now() == Stage::Laps; Now += StepTime)
	{
		if ((Kind == 0 || Kind == 4) && !bSet && Now > From) { bSet = true; const RoadSpot Q = M.Road(T.C.Pos.X, T.C.Pos.Z); T.C.PutAt({T.C.Pos.X, T.C.Pos.Z, std::atan2(-Q.Dx, -Q.Dz) + (Kind == 0 ? 1.4 : 3.14159)}); }
		T.Step([&](Input In) { if (Kind == 0) { if (bSet) { In = Input(); In.bHandbrake = true; } } else if (Kind == 1) { if (Now > 20 && T.C.Vel.Length() > 9) { In.Throttle = 0; In.Brake = .3; } } else if (Kind == 2) { if (Now > 15) { In.Steer = Clamp(In.Steer + .35 * std::sin(Now * 1.7), -1, 1); if (std::fmod(Now, 7) < .8) { In.Throttle = 0; In.Brake = .9; } } } else if (Kind == 4 && bSet) { In = Input(); In.Throttle = T.C.Vel.Length() < 14 ? .5 : 0; const RoadSpot Q = M.Road(T.C.Pos.X, T.C.Pos.Z); const double Turn = std::atan2(-Q.Dx * T.C.Right.X - Q.Dz * T.C.Right.Z, -Q.Dx * T.C.Fwd.X - Q.Dz * T.C.Fwd.Z); In.Steer = Clamp(Turn * 2.5 - (Q.Lat + 2.5) * -.06, -1, 1); } return In; });
		if (T.Steps % 4) continue; const double Dt = StepTime * 4; for (const auto& R : T.Q.Riders)
		{
			if (R->bOut || R->bBroke || R->bDone) continue; CarPhysics& X = *R->Car; if (X.Hit > 6 && Now - Knock[R.get()] > 2) { Knock[R.get()] = Now; Hard++; } double& S = Still[R.get()]; S = X.Vel.Length() < 2 && Now > 6 ? S + Dt : 0; Stands = std::max(Stands, S);
			const RoadSpot Q = M.Road(X.Pos.X, X.Pos.Z); const double Fwd = X.Vel.X * Q.Dx + X.Vel.Z * Q.Dz; if (const auto H = Hurt.find(R.get()); H != Hurt.end()) { if (Fwd > 14 && std::abs(X.Beta) < .3) { Worst = std::max(Worst, Now - H->second); Hurt.erase(H); } else if (Now - H->second > 30) { Worst = 99; Hurt.erase(H); } }
		}
		if (Kind == 3 && Now > Next) { Next = Now + 9; const auto& R = T.Q.Riders[size_t(D.Pick(int(T.Q.Riders.size())))]; if (!R->bBroke && !R->bOut && !Hurt.count(R.get())) { const double By = D.Won(.5) ? 1 : -1; R->Car->Rot = (Quat::About({0, 1, 0}, By * D.In(1.2, 3)) * R->Car->Rot).Unit(); R->Car->Ang.Y += By * 4; Hurt[R.get()] = Now; Spun++; } }
	}
	int Behind = 0, Run = 0; double Least = 1e9, Most = 0; for (const auto& R : T.Q.Riders) { Rescued += R->Rescued; if (R->bBroke) continue; Run++; const double Far = R->bDone ? 2 * Long : R->Laps * Long + R->Clock->Metres(); Least = std::min(Least, Far); Most = std::max(Most, Far); Behind += Far < Long * (Kind == 3 ? .8 : .9); }
	std::printf("somebody who %s: %d others came %.0f to %.0f m in %.0f s; %d hard knocks, longest standing %.0f s, %d put back%s\n", Is[Kind], Run, Least, Most, Now, Hard, Stands, Rescued, Kind == 3 ? (", " + std::to_string(Spun) + " spun round, going again after " + std::to_string(int(Worst)) + " s at most").c_str() : ""); Must(Behind == 0, "nobody is lost", Behind); Must(Stands < 16, "nobody stands about", Stands); Must(Hard <= (Kind == 3 ? 6 : 3), "they do not simply drive into it", Hard); if (Kind == 3) Must(Worst < 14, "and they come back", Worst);
}
int main(int Count, char** Names)
{
	std::ifstream F(Count > 1 ? Names[1] : "", std::ios::binary); const std::vector<char> Raw((std::istreambuf_iterator<char>(F)), {}); RideMap M; if (!M.Read(reinterpret_cast<const uint8_t*>(Raw.data()), Raw.size())) { std::puts("the map cannot be read"); return 1; } const char* const Only = Count > 2 ? Names[2] : "races"; const int From = Count > 3 ? std::atoi(Names[3]) : 1, Many = Count > 4 ? std::atoi(Names[4]) : 3;
	if (!std::strcmp(Only, "races")) { Count_ N; for (int K = 0; K < Many; K++) OneRace(M, uint32_t(From + K), N); const double R = N.Races; std::printf("DATA %.0f %d %d %d %d %d %d %d %d %d %d %d %.1f %.1f %.1f %.1f %.1f %.1f\n", R, N.Cars, N.Passes, N.MyPasses, N.Leads, N.Knocks, N.Hard, N.Walls, N.Spins, N.Out, N.Broke, N.Longest, N.Seconds, N.CarSeconds, N.Close, N.Off, N.NearMe, N.Gap); }
	if (!std::strcmp(Only, "trouble")) Trouble(M, From);
	std::printf("%d checks, %d wrong\n", Checks, Wrong); return Wrong ? 1 : 0;
}
