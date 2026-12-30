//   g++ -std=c++20 -O2 -Iunreal/Source/ForARide unreal/Tests/Laps.cpp unreal/Source/ForARide/{Race,Tune,Driving,Police,Net,Foot,Shop,...}/*.cpp -o laps && ./laps unreal/Data/racepark.ride
// The clocks of the race park: laps against a stopwatch held beside them, laps that must not count, runs down the strip alone, the board, and what friends send each other about it.
#include <cstdio>
#include <fstream>
#include <iterator>
#include <memory>
#include "Police/Chase.h"
#include "Race/Laps.h"
using namespace Ride;
static int Checks = 0, Wrong = 0; static void Must(bool bGood, const std::string& What, double Is = 0, double Of = 0) { Checks++; if (!bGood) { Wrong++; std::printf("  WRONG %s: %.4f %.4f\n", What.c_str(), Is, Of); } }
static std::function<double()> Luck(uint32_t Seed) { auto A = std::make_shared<uint32_t>(Seed); return [A] { *A = *A * 1664525u + 1013904223u; return *A / 4294967296.; }; }
int main(int Count, char** Names)
{
	if (Count < 2) return 2; std::ifstream F(Names[1], std::ios::binary); const std::vector<char> Raw((std::istreambuf_iterator<char>(F)), {}); RideMap M; if (!M.Read(reinterpret_cast<const uint8_t*>(Raw.data()), Raw.size())) { std::puts("the map cannot be read"); return 1; }
	const int Line = M.LapLine(); const RoadLine* Ring = nullptr; for (const RoadLine& R : M.Lines()) if (Line >= R.From && Line < R.From + R.Count) Ring = &R; if (!Ring) return 1; const RoadPoint& P = M.Points()[size_t(Line)]; const auto Past = [&](const CarPhysics& C) { return (C.Pos.X - P.X) * P.Dx + (C.Pos.Z - P.Z) * P.Dz; };
	RoadNet Roads(M); const std::vector<Person> Nobody;
	// Three laps, timed here by the plane through the line, and by the clock.
	{
		CarPhysics C(FindCar("gt2rs")->Fitted({}), M); C.PutAt(M.OnRoad(Ring->From + (Line - Ring->From + Ring->Count - 60) % Ring->Count, 1)); Skill How; How.Think = .05; How.Look = 5; How.Gates = 3; How.Margin = .6; How.Push = 1; How.Slip = 0; How.Line = 1; How.Grip = .95; PoliceDriver D(C, Roads, How, Luck(5)); D.bFearless = true;
		TrackDay Day(M); Records Board; int Told = 0; Day.Tell = [&](Records::Of, const Best&) { Told++; }; double Now = 0, Began = -1, Last = Past(C), Worst = 0; int Laps = 0; double Ahead = 0; bool bAhead = false; std::vector<double> Mine;
		for (; Now < 520 && Laps < 3; Now += StepTime)
		{
			if (int(std::lround(Now / StepTime)) % 4 == 0) D.Drive(StepTime * 4, Nobody); C.Hit = 0; C.Step(D.State); const double X = Past(C), Side = std::abs((C.Pos.X - P.X) * -P.Dz + (C.Pos.Z - P.Z) * P.Dx); const int Had = Day.Laps.Laps; Day.Step(StepTime, C, Board, "Me", 20000);
			if (Last < 0 && X >= 0 && Side < 30) { const double At = Now + StepTime - StepTime * X / (X - Last); if (Began >= 0) Mine.push_back(At - Began); Began = At; } Last = X;
			if (Day.Laps.Laps > Had) { Laps++; const LapClock::Lap_& L = *Day.Laps.Last; const double Off = std::abs(L.Time - Mine.back()); Worst = std::max(Worst, Off); std::printf("lap %s  %s %s %s  %.0f mph\n", LapText(L.Time).c_str(), LapText(L.Parts[0]).c_str(), LapText(L.Parts[1]).c_str(), LapText(L.Parts[2]).c_str(), L.Mph); Must(L.Is == LapClock::Why::Fine, "a clean lap counts"); Must(std::abs(L.Parts[0] + L.Parts[1] + L.Parts[2] - L.Time) < 1e-6, "its parts make the lap"); Must(L.Parts[0] > 20 && L.Parts[1] > 20 && L.Parts[2] > 20, "each part is long"); }
			if (const auto A = Day.Laps.Ahead()) { bAhead = true; Ahead = std::max(Ahead, std::abs(*A)); }
		}
		Must(Laps == 3, "three laps", Laps); Must(Worst < .002, "as the stopwatch says", Worst); Must(bAhead && Ahead < 15, "how far ahead of the fastest", Ahead); Must(Board.List(Records::Lap).size() == 1 && Told >= 1, "one line on the board for one driver and car"); Must(Board.Mine(Records::Lap, "Me", "gt2rs") && std::abs(Board.List(Records::Lap)[0].Time - Day.Laps.Fastest) < 1e-9, "and it is the fastest");
	}
	// Moved round by hand, at a steady speed: what must count, and what must not.
	const auto Round = [&](auto&& Where, int Points, double Side0 = 0) { CarPhysics C(FindCar("m4")->Fitted({}), M); LapClock K(M); std::vector<LapClock::Lap_> Out; Vec Was; for (int I = -80; I < Points * 4; I++) { const int Q = Where(I); const RoadPoint& A = M.Points()[size_t(Ring->From + ((Line - Ring->From + Q / 4) % Ring->Count + Ring->Count) % Ring->Count)]; const double S = (Q % 4) * .5; C.Pos = {A.X + A.Dx * S - A.Dz * Side0, A.Y, A.Z + A.Dz * S + A.Dx * Side0}; for (WheelState& W : C.Wheels) { W.bGrounded = true; W.bPaved = M.Sample(C.Pos.X, C.Pos.Z).bPaved; } if (const auto L = K.Step(.01, C)) Out.push_back(*L); } return Out; };
	const int N = Ring->Count; { const auto L = Round([](int I) { return I + 80 * 4; }, 100); Must(L.empty(), "part of a lap is none"); }
	{ const auto L = Round([](int I) { return I + 4 * 10000 * 0; }, N + 20); Must(L.size() == 1 && L[0].Is == LapClock::Why::Fine, "once round", double(L.size())); }
	{ const auto L = Round([&](int I) { return I > 400 ? I + (N / 2) * 4 : I; }, N + 20); Must(L.empty(), "a jump over half the circuit ends the lap", double(L.size())); }
	{ const auto L = Round([&](int I) { return I < 200 ? I : I < 600 ? 400 - I : I - 800; }, N + 260); Must(L.size() == 1, "back over the line and off again: one lap", double(L.size())); }
	{ const auto L = Round([&](int I) { return 4 * N * 3 - I; }, N * 2); Must(L.empty(), "the wrong way round", double(L.size())); }
	{ const RoadPoint& A = M.Points()[size_t(Line)]; const auto L = Round([](int I) { return I; }, N + 20, A.Half + 2.2); Must(L.empty() || L[0].Is != LapClock::Why::Fine, "beside the road"); }
	// Alone on the strip.
	{
		const CarSpec S = FindCar("m4")->Fitted({}); CarPhysics C(S, M); const Place L = *M.DragLine(), Own = M.LaneOf(1); C.PutAt({Own.X + std::sin(L.Yaw) * 22, Own.Z + std::cos(L.Yaw) * 22, L.Yaw}); TrackDay Day(M); Day.bPro = true; Records Board; DragDriver D(1); bool bEnded = false; const DragRace None(true, false, true);
		for (int K = 0; K < 240 * 60 && !bEnded; K++) { C.Step(D.Drive(StepTime, C, Own, Day.Run ? *Day.Run : None, 0)); Day.Step(StepTime, C, Board, "Me", 20000); bEnded = Day.Latest.Age < 1; } const TimeSlip Slip = Practise(S, 1, 1); Must(bEnded && Day.Latest.What == Records::Quarter && Day.Latest.Place == 1, "a run is on the board"); Must(Day.Lane == 1, "in the right lane"); std::printf("strip %s at %.0f mph, practice %.3f\n", LapText(Day.Latest.Is.Time).c_str(), Day.Latest.Is.Mph, Slip.Time); Must(std::abs(Day.Latest.Is.Time - Slip.Time) < .5, "about what it does in practice", Day.Latest.Is.Time, Slip.Time);
	}
	// The board.
	{
		Records A; Must(A.Add(Records::Lap, {"Ann", "m4", 150, 90, {50, 50, 50}, 1}) == 1, "first"); Must(A.Add(Records::Lap, {"Bo", "m4", 140, 95, {}, 1}) == 1, "faster goes first"); Must(A.Add(Records::Lap, {"Ann", "m4", 151, 90, {}, 1}) == 0, "slower than one's own is no news"); Must(A.Add(Records::Lap, {"Ann", "gt2rs", 145, 92, {}, 1}) == 2, "another car is another line"); Must(A.Add(Records::Lap, {"Ann", "m4", 139, 92, {}, 2}) == 1 && A.List(Records::Lap).size() == 3, "a better one takes the place of the old");
		for (const Best& B : {Best{"", "m4", 100, 1, {}, 1}, Best{"X\ty", "m4", 100, 1, {}, 1}, Best{"X", "m4", 2, 1, {}, 1}, Best{"X", "m4", std::nan(""), 1, {}, 1}, Best{std::string(200, 'a'), "m4", 100, 1, {}, 1}, Best{"X", "m4", 100, 1, {-1, 0, 0}, 1}}) Must(A.Add(Records::Lap, B) == 0, "nonsense is not on it"); Must(A.Add(Records::Quarter, {"Zoë \"Z\"", "765 lt", 9.87, 143, {.1, 1.4, 6.3}, 3}) == 1, "a run");
		Records B; B.Read(A.Text()); Must(B.Text() == A.Text() && B.List(Records::Lap).size() == 3 && B.List(Records::Quarter)[0].Who == "Zoë \"Z\"", "as it was saved"); B.Read("rubbish\nlap\ta\n\tq\t1\t2\t3\t4\t5\t6\t7\n"); Must(B.Text() == A.Text(), "a broken file harms nothing");
		for (int K = 0; K < 90; K++) A.Add(Records::Lap, {"D" + std::to_string(K), "m4", 200. - K, 80, {}, K}); Must(A.List(Records::Lap).size() == Records::Most, "no longer than it may be"); bool bSorted = true; for (size_t K = 1; K < Records::Most; K++) bSorted &= A.List(Records::Lap)[K - 1].Time <= A.List(Records::Lap)[K].Time; Must(bSorted, "in order");
		Records Theirs; size_t New = 0, Big = 0; bool bAsks = false; for (const auto& Piece : A.Pack(true)) { Big = std::max(Big, Piece.size()); const auto H = Theirs.Hear(Piece); Must(H.has_value(), "a letter is read"); if (H) { New += H->New.size(); bAsks |= H->bAsks; } } Must(Theirs.Text() == A.Text() && New == 61 && bAsks, "a friend has the same board", double(New)); Must(Big < 1100, "each letter fits", double(Big)); Must(Theirs.Hear(A.Pack(false)[0])->New.empty(), "twice is no news"); Must(Records().Pack(true).size() == 1 && Records().Pack(false).empty(), "an empty board only asks");
		auto Dice = Luck(3); const auto Good = A.Pack(true)[0]; int Read_ = 0; for (int K = 0; K < 60000; K++) { auto Bad = Good; const int Hits = 1 + int(Dice() * 5); for (int I = 0; I < Hits; I++) Bad[size_t(1 + Dice() * double(Bad.size() - 1))] = uint8_t(Dice() * 256); if (Dice() < .3) Bad.resize(size_t(1 + Dice() * double(Bad.size() - 1))); Records Q; if (Q.Hear(Bad)) { Read_++; Records Again; Again.Read(Q.Text()); Must(Again.List(Records::Lap).size() == Q.List(Records::Lap).size(), "what broken letters leave behind can still be saved"); } } std::printf("%d broken letters of 60000 were read as something\n", Read_);
	}
	Must(LapText(137.7044) == "2:17.704" && LapText(9.8765) == "9.877" && LapText(59.9996) == "1:00.000" && GapText(.318) == "+0.318", "how times are written");
	std::printf("%d checks, %d wrong\n", Checks, Wrong); return Wrong ? 1 : 0;
}
