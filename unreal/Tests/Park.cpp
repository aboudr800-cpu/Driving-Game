//   g++ -std=c++20 -O2 -Iunreal/Source/ForARide unreal/Tests/Park.cpp unreal/Source/ForARide/{Race,Tune,Driving,Police}/*.cpp unreal/Source/ForARide/Wheels/Rating.cpp -o park && ./park unreal/Data/racepark.ride
// The race park, driven: races on the strip between real cars, from the paddock to the stop at the end; laps of the circuit by drivers of all sorts; the edges, walls and joins; and that nothing stands in the way.
#include <cstdio>
#include <fstream>
#include <iterator>
#include <memory>
#include "Driving/AutoDrive.h"
#include "Police/Chase.h"
#include "Race/DragStrip.h"
using namespace Ride;
static int Checks = 0, Wrong = 0; static void Must(bool bGood, const std::string& What, double Is = 0, double Of = 0) { Checks++; if (!bGood) { Wrong++; std::printf("  WRONG %s: %.3f %.3f\n", What.c_str(), Is, Of); } }
static std::function<double()> Luck(uint32_t Seed) { auto A = std::make_shared<uint32_t>(Seed); return [A] { *A = *A * 1664525u + 1013904223u; return *A / 4294967296.; }; }
int main(int Count, char** Names)
{
	if (Count < 2) return 2; std::ifstream F(Names[1], std::ios::binary); const std::vector<char> Raw((std::istreambuf_iterator<char>(F)), {}); RideMap M; if (!M.Read(reinterpret_cast<const uint8_t*>(Raw.data()), Raw.size())) { std::puts("the map cannot be read"); return 1; }
	Must(M.DragLine() && M.LapLine() >= 0, "there is a strip and a circuit"); if (!M.DragLine()) return 1; const Place L = *M.DragLine(); const auto On = [&](double Metres, double Aside) { return Vec{L.X - std::sin(L.Yaw) * Metres + std::cos(L.Yaw) * Aside, 0, L.Z - std::cos(L.Yaw) * Metres - std::sin(L.Yaw) * Aside}; };
	{ double High = 0, Bare = 0, Glue = 1; for (double D = -60; D < 1300; D += 1) for (double A = -8.5; A <= 8.5; A += .5) { const Vec P = On(D, A); const Surface S = M.Sample(P.X, P.Z); High = std::max(High, std::abs(S.Height - 100)); Bare += !S.bPaved; if (D >= 0 && D < 402) Glue = std::min(Glue, M.Sticky(P.X, P.Z)); } Must(High < .035, "the strip is level", High); Must(Bare <= 6, "and paved", Bare); Must(Glue > .7, "and sticky", Glue); std::vector<Solid> Things; double Near = 0; for (double D = -60; D < 1380; D += 2) for (const double A : {-4.6, 4.6}) { Things.clear(); const Vec P = On(D, A); M.Solids(P.X, P.Z, 2.5, Things); Near += !Things.empty(); } Must(!Near, "nothing stands in a lane", Near); }

	// Races: two cars roll out of the paddock, and both have to stop before the sand.
	for (uint32_t Nr = 0; Nr < 5; Nr++)
	{
		const Rival A = Challenger(Nr * 2 + 1), B = Challenger(Nr * 2 + 2); CarPhysics C[2] = {CarPhysics(A.Spec(), M), CarPhysics(B.Spec(), M)}; const Place Lane[2] = {M.LaneOf(0), M.LaneOf(1)}; for (int K = 0; K < 2; K++) { const Vec P = On(-70 - K * 9, K ? 4.6 : -4.6); C[K].PutAt({P.X, P.Z, L.Yaw}); } DragDriver D[2] = {DragDriver(A.Skill, Nr * 7 + 1), DragDriver(B.Skill, Nr * 7 + 2)}; DragRace R; double Out = 0, Hit = 0, Far = 0; int K = 0;
		for (; K < 240 * 120; K++) { for (int I = 0; I < 2; I++) { C[I].Hit = 0; C[I].Step(D[I].Drive(StepTime, C[I], Lane[I], R, I)); Out = std::max(Out, std::abs(AsideOf(C[I], Lane[I]))); Hit = std::max(Hit, C[I].Hit); Far = std::max(Far, FrontOf(C[I], Lane[I])); } R.Step(StepTime, FrontOf(C[0], Lane[0]), C[0].Vel.Length(), FrontOf(C[1], Lane[1]), C[1].Vel.Length()); if (R.Is == DragRace::Phase::Over && C[0].Vel.Length() < 3 && C[1].Vel.Length() < 3) break; }
		const TimeSlip &X = R.Lanes[0].Slip, &Y = R.Lanes[1].Slip; std::printf("%-8s %-9s %.3f %5.2f at %3.0f | %-8s %-9s %.3f %5.2f at %3.0f | %s by %.2f, stopped after %4.0f m, %.1f m off line\n", A.Name.c_str(), A.Car.c_str(), X.Reaction, X.Time, X.Mph, B.Name.c_str(), B.Car.c_str(), Y.Reaction, Y.Time, Y.Mph, R.Winner() ? B.Name.c_str() : A.Name.c_str(), R.Margin(), Far, Out); Must(R.Winner() >= 0, "a race has a winner"); Must(Out < 3.5, "they stay in their lanes", Out); Must(Hit < 1, "nobody hits anything", Hit); Must(Far < 1380, "they stop in time", Far); Must(std::abs(X.Time - A.Runs) < .45, "as quick as on the flat test road", X.Time, A.Runs);
	}
	// Laps.
	const int From = M.LapLine(); const RoadLine* Ring = nullptr; for (const RoadLine& R : M.Lines()) if (From >= R.From && From < R.From + R.Count) Ring = &R; Must(Ring && Ring->bLoop, "the circuit closes"); double Length = 0, Turned = 0, Steep = 0; for (int I = Ring->From; I < Ring->From + Ring->Count; I++) { const RoadPoint &A = M.Points()[size_t(I)], &B = M.Points()[size_t(M.StepAlong(I, 1))]; const double D = std::hypot(B.X - A.X, B.Z - A.Z); Length += D; Turned += std::atan2(A.Dx * B.Dz - A.Dz * B.Dx, A.Dx * B.Dx + A.Dz * B.Dz); Steep = std::max(Steep, std::abs(B.Y - A.Y) / D); } std::printf("the circuit: %.0f m, goes round %.2f times, %.1f %% at its steepest\n", Length, Turned / (2 * Pi), Steep * 100); Must(std::abs(std::abs(Turned) - 2 * Pi) < .01, "once round"); Must(Steep < .15, "no steps in it", Steep);
	{ double Worst = 0, Rough = 0; for (int I = Ring->From; I < Ring->From + Ring->Count; I++) { const RoadPoint& P = M.Points()[size_t(I)]; for (const double S : {-1., 1.}) { double Was = 0; bool bWas = false; const double Edge = S < 0 ? P.Left : P.Right; for (double D = 0; D < Edge; D += .25) { const double H = M.Sample(P.X - P.Dz * S * D, P.Z + P.Dx * S * D).Height; if (bWas) Worst = std::max(Worst, std::abs(H - Was)); Was = H; bWas = true; } Rough += Edge < P.Half + 2; } } Must(Worst < .12, "no steps between road and grass", Worst); Must(!Rough, "room beside the road", Rough); }
	// Kerbs, gravel and the racing line.
	{
		int Kerbs = 0, Beds = 0; double Step = 0, Tight = 99, Seen = 0; for (int I = Ring->From; I < Ring->From + Ring->Count; I++)
		{
			const TrackSpot &T = *M.TrackAt(I), &Next = *M.TrackAt(M.StepAlong(I, 1)); const RoadPoint& P = M.Points()[size_t(I)]; Must(std::abs(T.Line) <= P.Half - .9 && T.Rubber >= .25f && T.Rubber <= 1 && T.Pace > 8, "the line stays on the road", T.Line, T.Pace); Step = std::max(Step, double(std::abs(T.Line - Next.Line)));
			for (size_t Sd = 0; Sd < 2; Sd++)
			{
				const double Z = Sd ? 1 : -1; const auto Spot = [&](double Off) { return M.Sample(P.X - P.Dz * Z * (P.Half + Off), P.Z + P.Dx * Z * (P.Half + Off)); }; Kerbs += T.Kerb[Sd] > .5f; Beds += T.Bed[Sd] > .5f;
				if (T.Kerb[Sd] > .95f) { const Surface A = Spot(.8); const RoadSpot Q = M.Road(P.X - P.Dz * Z * (P.Half + .8), P.Z + P.Dx * Z * (P.Half + .8)); const double Up = A.Height - (Q.Height + Q.Lat * Q.Bank); Must(A.bPaved && Up > .03 && Up < .06, "a kerb is as high as a kerb", Up); }
				if (T.Bed[Sd] > .95f) { const Surface A = Spot((BedFrom + T.Far[Sd] - P.Half) / 2); Must(!A.bPaved && A.Loose > .9, "the gravel is loose", A.Loose); Tight = std::min(Tight, double(Sd ? P.Right : P.Left) - T.Far[Sd]); Seen = std::max(Seen, double(T.Far[Sd]) - P.Half - BedFrom); }
			}
		}
		Must(Kerbs > 600 && Kerbs < 2200 && Beds > 900, "kerbs and gravel at the bends", Kerbs, Beds); Must(Tight > 1.5, "the gravel ends before the wall", Tight); Must(Step < .5, "the line has no kinks", Step); std::printf("kerbs along %d m, gravel along %d m, up to %.0f m wide\n", Kerbs * 2, Beds * 2, Seen);
		// A car that comes off at a bend is slowed by the gravel, and still gets out of it.
		double Best = 0; int At = -1; size_t Sd = 0; for (int I = Ring->From; I < Ring->From + Ring->Count; I++) for (size_t K = 0; K < 2; K++) if (const TrackSpot& T = *M.TrackAt(I); T.Bed[K] > .99f && T.Far[K] > Best) { Best = T.Far[K]; At = I; Sd = K; }
		const RoadPoint& P = M.Points()[size_t(At)]; const double Z = Sd ? 1 : -1, Mid = P.Half + BedFrom + 4;
		for (const bool bGas : {false, true})
		{
			CarPhysics C(FindCar("m4")->Fitted({}), M); C.PutAt({P.X - P.Dz * Z * Mid, P.Z + P.Dx * Z * Mid, std::atan2(-double(P.Dx), -double(P.Dz))}); C.Step({}); if (!bGas) C.Vel = C.Fwd * 14.; Input In; In.Throttle = bGas ? 1 : 0; double Fast = 0; const double Long = bGas ? 1.5 : .7; for (double T = 0; T < Long; T += StepTime) { C.Step(In); Fast = std::max(Fast, C.Vel.Length()); }
			if (bGas) Must(Fast > 1, "the car digs itself out", Fast); else Must(C.Vel.Length() < 13 && C.Vel.Length() > 8, "gravel holds a car back", C.Vel.Length()); std::printf("  in the gravel for %.1f s, %s: %.1f m/s\n", Long, bGas ? "from standing" : "rolling in at 14 m/s", C.Vel.Length());
		}
	}
	RoadNet Roads(M); for (const auto& [Car, Grip, Line, Name] : {std::tuple{"gt2rs", .97, 1., "GT2 RS, flat out"}, {"m4", .85, .7, "M4, quick"}, {"trackhawk", .7, .3, "Trackhawk, careful"}, {"nascar", .95, 1., "NASCAR, flat out"}, {"sp3", .97, 1., "Daytona SP3, flat out"}, {"gt3r", .97, 1., "GT3 R, flat out"}, {"mclaren", .97, 1., "765LT, flat out"}})
	{
		CarPhysics C(FindCar(Car)->Fitted({}), M); C.PutAt(M.OnRoad(From, 1)); Skill How; How.Think = .05; How.Look = 5; How.Gates = 3; How.Margin = .6; How.Push = 1; How.Slip = 0; How.Line = Line; How.Grip = Grip; PoliceDriver D(C, Roads, How, Luck(5)); D.bFearless = true; D.Aim.Choose = [](const Junction& J, const Junction::End& E, int, int) { return &E == &J.A && E.Out ? E.Out : 0; }; const std::vector<Person> Nobody; double Lap = 0, Hit = 0, Top = 0, Off = 0, Slowest = 99; int At = 0, Was = 0; double Went = 0; bool bLost = false;
		for (double T = 0; T < 400; T += StepTime) { if (int(T / StepTime) % 4 == 0) D.Drive(StepTime * 4, Nobody); C.Hit = 0; C.Step(D.State); const RoadSpot Q = M.Road(C.Pos.X, C.Pos.Z); if (Q.Index < Ring->From || Q.Index >= Ring->From + Ring->Count) { bLost = true; Off += StepTime; if (Off > 5) break; continue; } At = ((Q.Index - From) % Ring->Count + Ring->Count) % Ring->Count; int Step_ = At - Was; if (Step_ < -Ring->Count / 2) Step_ += Ring->Count; if (Step_ > Ring->Count / 2) Step_ -= Ring->Count; Went += Step_; Was = At; Hit = std::max(Hit, C.Hit); Top = std::max(Top, C.Vel.Length()); if (T > 15) Slowest = std::min(Slowest, C.Vel.Length()); if (Went >= Ring->Count) { Lap = T; break; } }
		std::printf("%-20s lap %d:%05.2f, %3.0f mph on average, %3.0f at most, %2.0f at least%s\n", Name, int(Lap) / 60, std::fmod(Lap, 60), Lap > 0 ? Length / Lap * 2.237 : 0, Top * 2.237, Slowest * 2.237, Hit > 2 ? ", touched something" : ""); Must(Lap > 90 && Lap < 300, std::string(Name) + " gets round", Lap, Went); Must(!bLost, std::string(Name) + " stays on the circuit", Off);
	}
	// Every other road, both ways, and round the yards: nobody falls into a hole or runs into something nobody sees.
	for (const RoadLine& R : M.Lines()) if (&R != Ring) for (const int Way : {1, -1}) { const int A = Way > 0 ? R.From + 4 : R.From + R.Count - 5; CarPhysics C(FindCar("m4")->Fitted({}), M); C.PutAt(M.OnRoad(A, Way)); AutoDrive D(A, Way, 1); D.Fastest = 20; double Hit = 0, Bump = 0; int K = 0; for (; K < 240 * 200; K++) { C.Hit = 0; C.Step(D.Next(C, M, R)); Hit = std::max(Hit, C.Hit); if (K > 240) Bump = std::max(Bump, std::abs(C.Vel.Y)); if (D.Done > R.Count - 24) break; } Must(D.Done > R.Count - 26, "road " + std::to_string(&R - M.Lines().data()) + (Way > 0 ? " out" : " back") + " to its end", D.Done, R.Count); Must(Hit < 1, "without touching anything", Hit); Must(Bump < 2.5, "and evenly", Bump); }
	for (const Pad& P : M.Pads()) { double High = 0; for (double A = -P.Along; A <= P.Along; A += 2) for (double B = -P.Deep; B <= P.Deep; B += 2) { const double X = P.X + P.Dx * A - P.Dz * B, Z = P.Z + P.Dz * A + P.Dx * B; if (M.Yard(P, X, Z) < -.5) { const Surface S = M.Sample(X, Z); High = std::max(High, std::abs(S.Height - P.Height)); if (!S.bPaved) High = 9; } } Must(High < .05, "a level yard", High); }
	std::printf("%d checks, %d wrong\n", Checks, Wrong); return Wrong ? 1 : 0;
}
