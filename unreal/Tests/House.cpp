// g++ -std=c++20 -O2 -Iunreal/Source/ForARide unreal/Tests/House.cpp unreal/Source/ForARide/{Casino,Net,Police,Driving,Foot,People,Money}/*.cpp ... -o house && ./house <highway.ride with the casino in it> [unreal/Data/casino.txt]
// The casino to walk about in: from the forecourt through the doors that open by themselves, to every chair and to the cash desk; nobody goes through a wall, sits in one or gets up inside a table; cars get onto the forecourt but not into the house. And the bodies of whoever sits and deals.
#include <cstdio>
#include <deque>
#include <fstream>
#include <iterator>
#include <sstream>
#include "Net/House.h"
#include "People/AtTable.h"
using namespace Ride; using namespace Ride::Casino;

static int Checks = 0, Wrong = 0; static void Must(bool bGood, const std::string& What, double Is = 0) { Checks++; if (!bGood && Wrong++ < 24) std::printf("  WRONG %s: %g\n", What.c_str(), Is); }
int main(int N, char** Of)
{
	if (N < 2) return 2; const auto Text = [](const char* F) { std::ifstream In(F, std::ios::binary); return std::string(std::istreambuf_iterator<char>(In), {}); }; const auto Plan = HousePlan::Read(Text(N > 2 ? Of[2] : "unreal/Data/casino.txt")); const std::string B = Text(Of[1]); RideMap World; const bool bMap = World.Read(reinterpret_cast<const uint8_t*>(B.data()), B.size()); const RideMap* const Map = &World;
	if (!Plan || !bMap) { std::puts("no plan or no map"); return 2; }
	House H(*Plan); std::vector<Game> Kinds; for (const auto& T : Plan->Tables) Kinds.push_back(T.Is); uint32_t Seed = 5; Tables T(Kinds, [&] { return Seed = Seed * 1664525u + 1013904223u; }); double Cash = 100000; T.Cash = [&] { return Cash; }; T.Purse = [&](double D) { Cash += D; };
	{ const Vec P{1.2, .3, -2.5}; Must((H.ToHouse(H.ToWorld(P)) - P).Length() < 1e-9 && (H.ToTable(1, H.ToWorld(1, P)) - P).Length() < 1e-9, "there and back"); }

	Walker W(*Map); W.Rooms = [&](double X, double Z, double F, std::vector<Solid>& Out) { H.Walls(X, Z, F, Out); }; W.Floors = [&](double X, double Z, double& Y) { return H.Under(X, Z, Y); };
	CarPhysics Car(*FindCar("m4"), *Map); const Vec Lot = H.ToWorld({0, 0, 34}); Car.PutAt({Lot.X, Lot.Z, Plan->Yaw - Pi / 2}); for (int K = 0; K < 200; K++) Car.Step({}); Must(std::abs(Car.Pos.Y - Plan->At.Y - Plan->Ground) < .9, "a car stands on the forecourt", Car.Pos.Y - Plan->At.Y); // sideways before the house
	Doors D(DoorsOf("m4")); std::vector<NearCar> Cars{NearOf(Car, &D)}; const std::vector<CarShape> All{ShapeOf(Car)}; WalkInput In; const auto Step = [&](const WalkInput& I) { H.Step({W.Pos}, StepTime); W.Step(I, Cars, All); D.Step(StepTime, 0); };
	In.bUse = true; Step(In); In = {}; for (int K = 0; K < 1500 && W.Now() != Doing::Walking; K++) Step(In); Must(W.Now() == Doing::Walking, "out of the car");
	const auto To = [&](double X, double Z, int Most = 6000) { for (int K = 0; K < Most; K++) { const Vec P = H.ToHouse(W.Pos); if (std::hypot(P.X - X, P.Z - Z) < .12) return true; const Vec G = H.ToWorld({X, 0, Z}) - W.Pos; WalkInput I; I.Along = 1; I.TurnBy = -std::remainder(std::atan2(-G.X, -G.Z) - W.Yaw, 2 * Pi) * .2; Step(I); } return false; };
	Must(To(0, 28), "to the front"); const double Before = W.Pos.Y; Must(To(0, 13.6), "under the roof"); Must(To(0, 11.4), "up the step"); Must(std::abs(W.Pos.Y - Plan->At.Y) < .02 && Before < W.Pos.Y - .1, "on the terrace", W.Pos.Y - Plan->At.Y); Must(To(0, 5), "through the doors", H.ToHouse(W.Pos).Z); Must(H.Inside(W.Pos), "inside"); Must(To(-3.0, 3.2), "across the room", H.ToHouse(W.Pos).Z);
	{ int Out = 0; W.Heard.clear(); for (const auto& [X, Z] : {std::pair{-14., 3.}, std::pair{14., 0.}, std::pair{4., -12.}, std::pair{-7., 12.}, std::pair{7., 12.}}) { To(0, 3.6); To(X, Z, 1500); if (!H.Inside(W.Pos)) Out++; To(-3, 3.2, 900); To(0, 4, 900); To(0, 5, 900); To(0, 3.6, 900); } Must(!Out, "through a wall", Out); }

	// Where somebody can get to from the doors, on a net of ten centimetres.
	constexpr int Nx = 220, Nz = 200; std::vector<uint8_t> At(size_t(Nx * Nz)); const auto Cell = [](double X, double Z) { return size_t(int(std::lround((Z + 8) * 10)) * Nx + int(std::lround((X + 11) * 10))); }; const auto Open_ = [&](double X, double Z) { const Vec P = H.ToWorld({X, 0, Z}); std::vector<Solid> By; H.Walls(P.X, P.Z, Walker::Wide, By); return By.empty() && H.Inside(P); };
	std::deque<std::pair<int, int>> Go{{110, 130}}; At[130 * Nx + 110] = 1; while (!Go.empty()) { const auto [I, J] = Go.front(); Go.pop_front(); for (const auto& [A, E] : {std::pair{1, 0}, std::pair{-1, 0}, std::pair{0, 1}, std::pair{0, -1}}) { const int U = I + A, V = J + E; if (U < 0 || V < 0 || U >= Nx || V >= Nz || At[size_t(V * Nx + U)] || !Open_(U * .1 - 11, V * .1 - 8)) continue; At[size_t(V * Nx + U)] = 1; Go.push_back({U, V}); } }
	int Chairs = 0; for (size_t K = 0; K < Kinds.size(); K++) for (int C = 0; C < int(T.At(K).Seats.size()); C++)
	{
		const std::string Name = std::string(GameName(Kinds[K])) + " chair " + std::to_string(C); const Vec S = H.ToWorld(K, Felt::ChairAt(Kinds[K], C).At), P = H.ToHouse(S); bool bOffered = false; for (int A = 0; A < 24 && !bOffered; A++) for (const double R : {.4, .55, .7}) { const Vec Q{P.X + R * std::sin(A * Pi / 12), 0, P.Z + R * std::cos(A * Pi / 12)}; if (Q.X < -10 || Q.X > 10 || Q.Z < -7 || Q.Z > 6 || !At[Cell(Q.X, Q.Z)]) continue; const Vec E = H.ToWorld(Q), G = H.ToWorld(K, {0, 0, 0}) - E; const auto O = H.Near(E, std::atan2(-G.X, -G.Z), T, {}); if (O.Table == int(K) && O.Chair == C) { bOffered = true; W.Pos = E; W.Yaw = std::atan2(-G.X, -G.Z); Must(H.Near(E, W.Yaw, T, {S}).Chair != C, Name + " is taken by a friend"); break; } }
		Must(bOffered, Name + " can be reached"); if (!bOffered) continue; Chairs++; H.Sit(W, int(K), C); Vec Was = H.Eyes().At; double Jump = 0; for (int I = 0; I < int(1.4 / StepTime); I++) { H.Keep(W, 0, 0, StepTime); Jump = std::max(Jump, (H.Eyes().At - Was).Length()); Was = H.Eyes().At; } Must(H.Now() == House::Now_::In, Name + " sat down"); Must(Jump < .02, Name + " the eyes glide", Jump);
		{ const Vec E = H.ToTable(K, H.Eyes().At), M = Felt::ChairAt(Kinds[K], C).Eyes; Must((E - M).Length() < .15, Name + " eyes", (E - M).Length()); H.Keep(W, 30, 0, StepTime); const double Off = std::abs(std::remainder(H.Eyes().Yaw - H.YawOf(K) - Felt::ChairAt(Kinds[K], C).Yaw, 2 * Pi)); Must(Off < 2.31, Name + " neck", Off); }
		H.Rise(); for (int I = 0; I < int(1.2 / StepTime); I++) { H.Keep(W, 0, 0, StepTime); Jump = std::max(Jump, (H.Eyes().At - Was).Length()); } Must(!H.Seated(), Name + " got up"); const Vec Q = H.ToHouse(W.Pos); Must(Open_(Q.X, Q.Z) && At[Cell(Q.X, Q.Z)], Name + " stands free", Q.Z);
	}
	{ bool bCage = false; for (int A = 0; A < 30; A++) { const Vec Q{Plan->CageX - 1.5 + A * .1, 0, Plan->CageZ - .5}; if (At[Cell(Q.X, Q.Z)] && H.Near(H.ToWorld(Q), Plan->Yaw + Pi, T, {}).bCage) bCage = true; } Must(bCage, "the cash desk"); }
	Must(T.Sit(0, 2, 5000) && Cash == 95000, "chips"); Must(H.Near(H.ToWorld(0, Felt::ChairAt(Kinds[0], 2).At + Vec{0, 0, .5}), H.YawOf(0), T, {}).Chair != 2, "a chair that is taken");
	for (int K = 0; K < 400; K++) H.Step({}, .01); Must(H.Slid == 0, "the doors shut"); { std::vector<Solid> By; const Vec P = H.ToWorld({0, 0, Plan->DoorsZ - .05}); H.Walls(P.X, P.Z, .2, By); Must(By.size() == 2, "shut means shut", double(By.size())); }

	// A car at full speed: over the forecourt, and stopped by the house. And from the road onto it.
	{ const Vec P = H.ToWorld({9, 0, 40}); Car.PutAt({P.X, P.Z, Plan->Yaw}); double Deep = 99; Input I; I.Throttle = 1; for (int K = 0; K < int(6 / StepTime); K++) { Car.Step(I); Deep = std::min(Deep, H.ToHouse(Car.Pos).Z); } Must(Deep > 10.9 && Deep < 18, "a car stops at the house", Deep); }
	{ int Got = 0, Far = 0; for (double X = -50; X <= 50; X += 2) for (double Z = 14; Z < 78; Z += 2) { const Vec P = H.ToWorld({X, 0, Z}); const double Y = Map->Sample(P.X, P.Z).Height - Plan->At.Y - Plan->Ground; const Barrier R = Map->RailAt(P.X, P.Z, std::nullopt); if (std::abs(X) < 30 && Z < 56) { Got++; Far += R.Depth > 0 || std::abs(Y) > .12; } } Must(!Far, "the forecourt is level and free", Far); std::printf("%d places of the forecourt\n", Got); }

	// Bodies: hands on the table, not in it, feet on the chair's rail; the dealer's hand gets where it should.
	{ const Body& Me = Man(); const auto At_ = [](const Poser& P, Joint J) { return P.S.At[size_t(J)]; }; for (int K = 0; K < 30; K++) { Poser P(Me); SitAt(P, K * .7); for (const bool R : {false, true}) { const Vec Hand = At_(P, On(Joint::HandL, R)), Elbow = At_(P, On(Joint::FarmL, R)), Foot = At_(P, On(Joint::FootL, R)); Must(Hand.Y > .94 && Hand.Y < 1.02 && Hand.Z < -.33, "a hand on the table", Hand.Y); Must(Elbow.Y > .84, "an elbow below the table's top", Elbow.Y); Must(Foot.Y > .30 && Foot.Y < .42, "feet on the rail", Foot.Y); } const Vec Head = At_(P, Joint::Head); if (!K) std::printf("seated: head %.2f %.2f, elbow %.2f %.2f, knee %.2f %.2f\n", Head.Y, Head.Z, At_(P, Joint::FarmR).Y, At_(P, Joint::FarmR).Z, At_(P, Joint::ShinR).Y, At_(P, Joint::ShinR).Z); Must(std::abs(Head.Y - 1.36) < .1, "the head where the eyes are", Head.Y); Must(At_(P, Joint::ShinR).Y < .84, "knees under the table", At_(P, Joint::ShinR).Y); }
	  for (const Vec G : {Vec{.2, .93, -.55}, Vec{-.3, .93, -.5}, Vec{.6, .93, -.35}, Vec{0, .93, -1.3}}) { Croupier C; C.Go(G); double Close = 9; for (int K = 0; K < 60; K++) { C.Step(.02); Poser P(Me); C.Pose(P, K * .02, {0, 1.2, -1.5}); const Vec A = At_(P, Joint::HandR); if (!std::isfinite(A.X + A.Y + A.Z)) Must(false, "a broken arm"); Close = std::min(Close, std::hypot(A.X - G.X, A.Z - G.Z)); } Must(Close < (G.Z < -1 ? .75 : .20), "the dealer reaches", Close); } }
	std::printf("%d chairs; %d checks, %d wrong\n", Chairs, Checks, Wrong); return Wrong != 0;
}
