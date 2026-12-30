//   g++ -std=c++20 -O2 -Iunreal/Source/ForARide unreal/Tests/Tally.cpp unreal/Source/ForARide/{Casino,Foot,People,Driving,Police,Net}/*.cpp unreal/Source/ForARide/UI/{FootView,Sheet}.cpp unreal/Source/ForARide/Money/Skills.cpp unreal/Source/ForARide/Wheels/Rating.cpp -o tally && ./tally unreal/Data/highway.ride [folder: pictures of the page]
// What one has done in the casino: counted right, kept with the money, and shown on the phone with nothing over its edge.
#include <algorithm>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <tuple>
#include "Casino/Club.h"
#include "Foot/Habits.h"
#include "Raster.h"
#include "UI/FootView.h"
using namespace Ride; using namespace Ride::Casino;
static int Checks = 0, Wrong = 0; static void Must(bool bGood, const char* What, double Is = 0) { Checks++; if (!bGood) { Wrong++; std::printf("  WRONG %s: %g\n", What, Is); } }

int main(int Many, char** Args)
{
	class Tally T; Must(T.Favorite() < 0 && T.BestAt() < 0, "nothing yet"); for (int K = 0; K < 130; K++) T.Bets(Tally::AtRoulette, 100); for (int K = 0; K < 40; K++) T.Bets(Tally::AtSlots, 25); T.Bets(Tally::AtPoker, 900); T.Bets(9, 5); T.Bets(-1, 5); T.Ends(Tally::AtRoulette, 3500); T.Ends(Tally::AtRoulette, -4200); T.Ends(Tally::AtSlots, 12500); T.Ends(Tally::AtSlots, -900); T.Ends(Tally::AtPoker, -900); T.Ends(Tally::AtWheel, 1000);
	const auto A = T.All(); Must(T.Favorite() == Tally::AtRoulette && T.BestAt() == Tally::AtSlots && A.Best == 12500 && A.Won == 17000 && A.Lost == 6000 && A.Put == 14900, "counted", A.Won);
	{ class Tally B; B.Read(T.Text()); Must(B.Is == T.Is && T.Text().find(' ') == std::string::npos, "written and read again"); B.Read("5,5"); Must(B.All().Times == 0, "nonsense"); B.Read("nan,1,-5,1e300,2/1,1,1,1,1"); Must(B.Is[0].Times == 0 && B.Is[0].Won == 0 && B.Is[0].Lost == 1e15 && B.Is[1].Best == 1, "wild numbers"); }
	{ Pockets P, Q; P.Cash = 321.5; P.Played = 14900; P.WheelDay = 9; P.Pot = 700; P.Tally = T.Text(); P.Wins = "Cole beats tally 5|12500|10|3"; P.Beer_.push_back({2, .5, true, true}); Q.Read(P.Text()); Must(Q.Tally == P.Tally && Q.Wins == P.Wins && Q.Played == 14900 && Q.Pot == 700 && Q.Beer_.size() == 1 && Q.Cash == 321.5, "kept with the money"); P.Tally.clear(); Q.Read(P.Text()); Must(Q.Tally.empty() && Q.Wins == P.Wins, "from before there was one"); }
	{ const CasinoPage P = PageOf(14900, T.Text()); Must(P.Card == "Silver card" && P.Next == "$35,100 more in bets to Gold" && std::abs(P.Share - .22) < .001 && P.Net == "+$11,000" && P.Best == "$12,500" && P.BestAt == "Slots" && P.Favorite == "Roulette" && P.Times == "Played 130 times" && P.Rows.size() == 4 && P.Rows[0].Net == "-$700", "what it says"); std::printf("%s, %s; %s: %s\n", P.Card.c_str(), P.Next.c_str(), P.Favorite.c_str(), P.Times.c_str()); Must(!PageOf(0, "").bPlayed && PageOf(0, "").Card == "Guest", "a new guest"); Must(PageOf(9e14, "").Share == 1, "the top"); }
	if (Many < 2) return 1; std::ifstream Mf(Args[1], std::ios::binary); const std::vector<char> Raw((std::istreambuf_iterator<char>(Mf)), {}); RideMap M; if (!M.Read(reinterpret_cast<const uint8_t*>(Raw.data()), Raw.size())) { std::puts("the map cannot be read"); return 1; }
	Walker Who(M); CarPhysics Car(Cars()[4].Fitted({}), M); Car.PutAt(M.OnRoad(900, 1)); Input Held; Held.bHandbrake = true; for (int K = 0; K < 200; K++) Car.Step(Held); WalkInput Use; Use.bUse = true; Doors Hinged(DoorsOf(Car.S.Id)); for (int K = 0; K < 1200; K++) { Hinged.Step(StepTime, 0); Who.Step(K ? WalkInput{} : Use, {NearOf(Car, &Hinged)}, {}); }
	Phone P; const auto Go = [&](PhoneInput In, double For) { for (double Q = 0; Q < For; Q += 1 / 60.) { P.Step(In, Who, 5, 1 / 60.); In.bShow = In.bPage = In.bShoot = In.bFlip = false; } }; PhoneInput In; In.bShow = true; Go(In, 1); Must(P.Up() && !P.Paged(), "the camera first"); In = {}; In.bPage = true; Go(In, 1); Must(P.Paged() && P.Across() == 0 && P.Close() > .15 && P.Close() < .5, "the page, upright and closer", P.Close());
	In = {}; In.bShoot = In.bFlip = true; Go(In, 1); Must(P.Taken == 0 && !P.Selfie(), "no camera while one reads"); In = {}; In.bClose = true; Go(In, 1); Must(P.Close() < .5, "never so close that the camera's picture takes over", P.Close());
	class Tally Full; for (int K = 0; K < Tally::Games; K++) { for (int I = 0; I < 40 - K * 6; I++) Full.Bets(K, 1e9); Full.Ends(K, K % 2 ? 8.6e12 : 99999999); Full.Ends(K, -(K % 3) * 7654321.); } FootState F; F.Held = &P; F.Clock = "21:47";
	const std::tuple<const char*, double, std::string> Of[] = {{"page_new", 0, ""}, {"page_silver", 14900, T.Text()}, {"page_gold", 249000, Full.Text()}, {"page_black", 3e6, Full.Text()}}; for (const auto& [Name, Played, Text] : Of)
	{
		F.Casino = PageOf(Played, Text); Sheet S; S.Clear(702, 1519, 1); FootView::Face(S, F, 0, false); S.Finish(); double X0 = 9e9, X1 = -9e9, Y1 = -9e9; size_t N = 0; for (const auto& C : S.Corners) { if (N++ < 8) continue; X0 = std::min(X0, double(C.X)); X1 = std::max(X1, double(C.X)); Y1 = std::max(Y1, double(C.Y)); } Must(X0 >= -2 && X1 <= 704 && Y1 <= 1521, "inside the screen", X1); if (Many > 2) Save(S, std::string(Args[2]) + "/" + Name + ".ppm");
	}
	std::printf("%d checks, %d wrong\n", Checks, Wrong); return Wrong != 0;
}
