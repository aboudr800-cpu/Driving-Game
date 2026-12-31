//   compiled with all plain .cpp files; ./meet unreal/Data/racepark.ride [people | strip | circuit]      without a word: all three
// Who turns up at the race park, and races against them: are they really all different, do their cars work, does the money add up, and do the races always come to an end.
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include "Race/Meet.h"
#include "Wheels/WheelShape.h"
using namespace Ride;
static int Checks = 0, Wrong = 0; static void Must(bool bGood, const std::string& What, double Is = 0, double Of = 0) { Checks++; if (!bGood) { Wrong++; std::printf("  WRONG %s: %.3f %.3f\n", What.c_str(), Is, Of); } }
static double Seconds() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

static void People()
{
	std::map<std::string, int> Kinds, Cars_; std::map<std::string, std::vector<double>> Runs, Power; std::set<std::string> Builds, Looks_, Names; std::vector<double> All; int Same = 0, Gone = 0; const int N = 400; const double T0 = Seconds();
	for (int K = 0; K < N; K++)
	{
		Taste How; How.bStrip = true; const Stranger W = Somebody(uint32_t(K * 977 + 5), How); Kinds[W.Kind]++; Gone += W.Is.Breaks > .05; Cars_[W.CarId()]++; Names.insert(W.Name); Builds.insert(W.CarId() + W.Wears.Bays[size_t(W.Wears.Car)].Text() + std::to_string(W.Wears.Looks[size_t(W.Wears.Car)].Engine)); const std::string Worn = WornText(W.Wears); Looks_.insert(Worn); Power[W.Kind].push_back(W.Hp);
		Must(W.Spec.Mass > 500 && W.Spec.Mass < 3200 && W.Hp > 80 && W.Hp < 5000 && std::isfinite(W.Hp), W.Name + "'s " + W.CarId() + " makes sense", W.Spec.Mass, W.Hp); Choices Back; Back.Read(Worn); const CarSpec Again = SpecOf(Back, Back.Car); Same += Back.Car == W.Wears.Car && std::abs(Again.Mass - W.Spec.Mass) < .5 && std::abs(Again.Torque - W.Spec.Torque) < W.Spec.Torque * .01 && Back.Looks[size_t(Back.Car)].Kit == W.Wears.Looks[size_t(W.Wears.Car)].Kit;
		if (K % 4 == 0) { const TimeSlip S = Practise(W.Spec, .85); Must(S.bDone, W.Name + " gets down the strip in the " + W.CarId() + " (" + W.Kind + ")", W.Hp); if (S.bDone) { Runs[W.Kind].push_back(S.Time); All.push_back(S.Time); } }
	}
	std::sort(All.begin(), All.end()); std::printf("%d people in %.1f s: %zu names, %zu engines, %zu looks; quarter mile %.2f to %.2f, half of them between %.2f and %.2f\n", N, Seconds() - T0, Names.size(), Builds.size(), Looks_.size(), All.front(), All.back(), All[All.size() / 4], All[All.size() * 3 / 4]);
	for (auto& [K, L] : Power) { std::sort(L.begin(), L.end()); auto& R = Runs[K]; std::sort(R.begin(), R.end()); std::printf("  %-9s %3d  %4.0f to %4.0f hp  %5.2f to %5.2f s\n", K.c_str(), Kinds[K], L.front(), L.back(), R.empty() ? 0 : R.front(), R.empty() ? 0 : R.back()); } for (const auto& [K, V] : Cars_) std::printf("  %s %d", K.c_str(), V); std::puts("");
	std::printf("  %d of them have an engine that may not last\n", Gone); Must(Same == N, "a build arrives as it was sent to the drawing side", Same, N); Must(Kinds.size() == 12, "all sorts of people come", double(Kinds.size())); Must(Cars_.size() == CarsForAll(), "in every car but the casino's", double(Cars_.size())); Must(Builds.size() > N * .7, "hardly two engines are the same", double(Builds.size())); Must(Looks_.size() == N, "no two look the same", double(Looks_.size())); Must(All.back() - All.front() > 4, "from very slow to very fast", All.back() - All.front());
	Taste Low; Low.MostHp = 500; Taste High; High.LeastHp = 1000; Taste One; One.Car = 4; int Off = 0; for (uint32_t K = 0; K < 60; K++) { Off += Somebody(K, Low).Hp > 500; Off += Somebody(K, High).Hp < 1000; Off += Somebody(K, One).Wears.Car != 4; } Must(Off <= 3, "an evening's rules are kept", Off);
	for (int Car = 0; Car < int(CarCards().size()); Car++) { double Was = 0; for (int T = 0; T < 4; T++) { Choices C; C.Car = Car; C.Bays[size_t(Car)].Parts[size_t(Bay::Slot::Tires)] = uint8_t(T); const auto R = ShoesOf(C, Car); if (!T) { Must(!R, "no drag tires, the car's own wheels"); continue; } const Corner K = CornerOf(Car, R ? &*R : nullptr, 1, WithOf(C, Car)), Came = CornerOf(Car, nullptr, 1, WithOf(C, Car)); Must(R && R->End[1].Kind == (T == 1 ? Tire::Drag : Tire::Slick) && K.TireWall >= Came.TireWall - .02 && K.TireWall >= Was - .02 && std::abs(K.R - Came.R) < 1e-9 && K.ClearInner > -.001, "drag tires that fit under the " + CarCards()[size_t(Car)].Id, K.TireWall, K.TireWidth); Was = K.TireWall; } }
	const Stranger A = Somebody(7), B = Somebody(7); Must(A.Name == B.Name && WornText(A.Wears) == WornText(B.Wears), "the same number is the same person");
	{ const Stranger W = Somebody(11); std::vector<double> T; for (uint32_t K = 0; K < 200; K++) { StripDriver D(W.Is, K); T.push_back(D.Reacts); } std::sort(T.begin(), T.end()); Must(T.back() - T.front() > .02, "and is never quite the same twice", T.front(), T.back()); }
}

// The player: a robot with DragDriver's feet, in this car.
static void Strip(const RideMap& M, uint32_t From, int Races)
{
	double Cash = 20000, Paid = 0, Won = 0; int Wins = 0, Losses = 0, Neither = 0, Reds = 0, Broke = 0, Missed = 0, Again = 0, Close = 0; std::vector<double> Stakes; TrackDay Day(M); Records Board; Day.bPro = true; Meet Q(M, Day, From); CarPhysics C(FindCar("m4")->Fitted({}), M); const Place L = *M.DragLine(); const auto At = [&](int Lane, double Back) { Place P = M.LaneOf(Lane); P.X += std::sin(L.Yaw) * Back; P.Z += std::cos(L.Yaw) * Back; return P; };
	Q.Car = &C; Q.bFree = true; Q.Pay = [&](double Sum) { Cash += Sum; if (Sum < 0) Paid -= Sum; else Won += Sum; Must(Cash >= -1e-6, "nobody pays what they do not have", Cash); }; Q.Put = [&](const Place& P) { C.PutAt(P); }; C.PutAt(At(1, 34)); const DragRace None(true, false, false); std::unique_ptr<DragDriver> Me; int Done = 0; double Now = 0, Began = 0; Meet::Stage Was = Meet::Stage::Idle; Stranger Last; double Before = Cash, Longest = 0;
	for (; Done < Races && Now < Races * 120.; Now += StepTime)
	{
		Q.Cash = Cash; Input In; const Meet::Stage S = Q.Now(); if (S != Was) { if (S == Meet::Stage::Offer && Was == Meet::Stage::Idle) { Must(Q.Asks() && Q.Says("K", "L", true).Any(), "somebody asks"); } if (S == Meet::Stage::Lining) { Me = std::make_unique<DragDriver>(.8, uint32_t(Done + 1)); Began = Now; Before = Cash; Stakes.push_back(Q.Stake()); Last = Q.Riders.front()->Who; }
			if (S == Meet::Stage::Result) { const DragRace* R = Day.Run.get(); Must(R != nullptr, "the lights are still there"); Longest = std::max(Longest, Now - Began); const auto& O = *Q.Riders.front(); if (R) { const int W = R->Winner(); Wins += W == 0; Losses += W == 1; Neither += W < 0; Reds += R->Lanes[1].Slip.bRed; Broke += O.bBroke; Missed += O.Strip->bMissed; Close += R->Margin() > 0 && R->Margin() < .2; const double Is = Cash - Before, Of = W == 0 ? Q.Stake() : 0; (void)Of; Must(W == 0 ? Is >= 150 - 1e-6 : W < 0 ? std::abs(Is) < 1e-6 : Is <= 1e-6, "the money goes the right way", Is); if (Done < 6) std::printf("  %-11s %-26s %4.0f hp %-9s $%-5.0f %s\n", O.Who.Name.c_str(), O.Who.CarName().c_str(), O.Who.Hp, O.Who.Kind.c_str(), Stakes.back(), (Q.Says("K", "L", true).Head + ".  " + Q.Says("K", "L", true).Line).c_str()); } } Was = S; }
		if (S == Meet::Stage::Offer) { static int Wait = 0; if (++Wait % 60 == 0) { if (Wait % 180 == 0) Q.Next(); else Q.Key(); } In.bHandbrake = true; } else if (S == Meet::Stage::Lining || S == Meet::Stage::Racing) In = Me->Drive(StepTime, C, M.LaneOf(1), Day.Run && Day.Run->Lanes[1].bIn ? *Day.Run : None, 0); else if (S == Meet::Stage::Result) { In.Brake = .5; static int Rest = 0; if (++Rest % 480 == 0) { Done++; const bool bMore = Q.Says("K", "L", true).Hint.find("wants another") != std::string::npos; Q.Key(); Again += bMore; if (bMore) Must(Q.Asks() && Q.Asks()->Name == Last.Name, "it is the same person again"); } } else In.bHandbrake = true;
		C.Hit = 0; C.Step(In); Day.Step(StepTime, C, Board, "Me", 1); Q.Step(StepTime);
	}
	std::sort(Stakes.begin(), Stakes.end()); std::printf("%d races on the strip, from %u: %d won, %d lost, %d neither; %d red lights, %d engines gone, %d missed shifts, %d closer than .2 s, %d wanted another; stakes $%.0f to $%.0f; cash 20000 to %.0f, one race took %.0f s at most\n", Done, From, Wins, Losses, Neither, Reds, Broke, Missed, Close, Again, Stakes.empty() ? 0 : Stakes.front(), Stakes.empty() ? 0 : Stakes.back(), Cash, Longest);
	Must(Done == Races, "every race comes to an end", Done, Races); Must(std::abs(20000 - Paid + Won - Cash) < 1e-6, "no money comes from nowhere"); Must(Wins > 0 && Losses > 0, "both happens", Wins, Losses);
}

static void Circuit(const RideMap& M, uint32_t From)
{
	double Cash = 5000; TrackDay Day(M); Records Board; Meet Q(M, Day, From); CarPhysics C(FindCar("gt2rs")->Fitted({}), M); Q.Car = &C; Q.bFree = true; Q.Pay = [&](double Sum) { Cash += Sum; }; std::string Tips; Q.Tip = [&](const std::string& S) { Tips += "    " + S + "\n"; }; Q.Put = [&](const Place& P) { C.PutAt(P); }; C.PutAt(M.OnRoad(M.LapLine(), 1)); RoadNet Roads(M); Skill How; How.Think = .05; How.Look = 4.4; How.Gates = 4; How.Margin = .6; How.Push = 1; How.Slip = 0; How.Line = .9; How.Grip = .9; Luck D(3); PoliceDriver Me(C, Roads, How, [&D] { return D.Any(); }); Me.bFearless = true;
	double Now = 0, Green = 0, Work = 0; int Steps = 0, Hits = 0, Outside = 0; bool bEnded = false; Meet::Stage Was = Q.Now(); std::vector<Person> People_; double Lead = 0; std::set<std::string> First; std::string Order0;
	for (; Now < 760 && !bEnded; Now += StepTime)
	{
		Q.Cash = Cash; const Meet::Stage S = Q.Now(); if (S == Meet::Stage::Offer && Was != S) { while (Q.What().Laps > 2) Q.Next(); } if (S == Meet::Stage::Offer && Now > 4) Q.Key(); if (S == Meet::Stage::Laps && Was != S) { Green = Now; for (const auto& R : Q.Riders) Must(std::hypot(R->Car->Pos.X - C.Pos.X, R->Car->Pos.Z - C.Pos.Z) > 4, "everybody has a place of their own"); } bEnded = S == Meet::Stage::Board; Was = S; Input In; In.bHandbrake = true;
		if (S == Meet::Stage::Laps) { if (Steps % 4 == 0) { People_.clear(); for (const auto& R : Q.Riders) if (!R->bOut) { const CarPhysics& X = *R->Car; Person P; P.X = X.Pos.X; P.Y = X.Pos.Y; P.Z = X.Pos.Z; P.Vx = X.Vel.X; P.Vz = X.Vel.Z; P.Fx = X.Fwd.X; P.Fz = X.Fwd.Z; P.Length = X.S.Length; P.Width = X.S.Width; P.Who = &X; People_.push_back(P); } Me.Drive(StepTime * 4, People_); } In = Me.State; }
		C.Hit = 0; C.Step(In); Day.Step(StepTime, C, Board, "Me", 1); const double A = Seconds(); Q.Step(StepTime); if (S == Meet::Stage::Laps) { Work += Seconds() - A; Steps++; for (const auto& R : Q.Riders) if (!R->bOut) { Hits += R->Car->Hit > 6; if (Steps % 240 == 0) { const RoadSpot X = M.Road(R->Car->Pos.X, R->Car->Pos.Z); Outside += X.Index < 0; } } }
	}
	(void)Green; (void)Lead; const RaceWords W = Q.Says("K", "L", true); int Finished = 0, Out = 0; for (const auto& R : Q.Riders) { Finished += R->bDone; Out += R->bOut || R->bBroke; } std::printf("%s: %d others, %d laps, $%.0f to enter. %s, %s; %d were in, %d out, %d hard knocks; %.2f ms a second of racing for all\n%s", Q.What().Name.c_str(), Q.What().Others, Q.What().Laps, Q.What().Entry, W.Head.c_str(), W.Line.c_str(), Finished, Out, Hits, Work / std::max(1, Steps) * 240 * 1000, Tips.c_str());
	for (const auto& R : W.Rows) std::printf("    %d %-14s %-26s %s\n", R.Place, R.Name.c_str(), R.More.c_str(), R.Text.c_str());
	int Stands = 0; for (const auto& R : Q.Riders) { const double Behind = R->bDone ? 0 : (Q.What().Laps - R->Laps) * R->Clock->Length() - R->Clock->Metres(); std::printf("      %-14s %-9s %4.0f hp, pace %.2f: %5.0f m still to go at %3.0f mph%s\n", R->Who.Name.c_str(), R->Who.Kind.c_str(), R->Who.Hp, R->Who.Is.Pace, Behind, R->Car->Vel.Length() * 2.237, R->bBroke ? ", broken down" : ""); Stands += !R->bDone && !R->bBroke && !R->bOut && Behind > Q.What().Laps * R->Clock->Length() * .5; } Must(Stands == 0, "nobody is stuck far behind", Stands);
	Must(bEnded, "the race ends"); Must(Outside == 0, "nobody leaves the roads", Outside); Must(int(W.Rows.size()) == Q.What().Others + 1, "everybody is on the list"); Must(Work / std::max(1, Steps) * 240 < .12, "and costs little", Work / std::max(1, Steps) * 240);
	const Taste& Law = Q.What().Who; const double Own = TopOf(C.S); Must(Own <= Law.MostHp && Own >= Law.LeastHp && (Law.Car < 0 || CarCards()[size_t(Law.Car)].Id == C.S.Id), "the player keeps the rules too", Own, Law.MostHp);
	const double Had = Cash; for (int K = 0; K < 240 * 20; K++) { Input In; In.Brake = .3; C.Step(In); Q.Step(StepTime); } Must(Cash == Had, "the purse is paid once", Cash, Had); Q.Key(); Must(Q.Now() == Meet::Stage::Idle && Q.Riders.empty(), "and then everybody goes home");
}

int main(int Count, char** Names_)
{
	const char* const Only = Count > 2 ? Names_[2] : ""; if (!*Only || !std::strcmp(Only, "people")) People(); std::ifstream F(Count > 1 ? Names_[1] : "", std::ios::binary); const std::vector<char> Raw((std::istreambuf_iterator<char>(F)), {}); RideMap M; if (!M.Read(reinterpret_cast<const uint8_t*>(Raw.data()), Raw.size())) { std::puts("the map cannot be read"); return 1; }
	const uint32_t From = Count > 3 ? uint32_t(std::atoi(Names_[3])) : 1; if (!*Only || !std::strcmp(Only, "strip")) Strip(M, From, 25); if (!*Only || !std::strcmp(Only, "circuit")) Circuit(M, From); std::printf("%d checks, %d wrong\n", Checks, Wrong); return Wrong ? 1 : 0;
}
