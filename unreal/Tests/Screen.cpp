// Pictures of the car's touchscreen, and a player who presses everything on it, in every car; outside Unreal.
//   g++ -std=c++20 -O2 -Iunreal/Source/ForARide unreal/Tests/Screen.cpp unreal/Source/ForARide/Cabin/*.cpp unreal/Source/ForARide/UI/Sheet.cpp unreal/Source/ForARide/Driving/RideMath.cpp -o screen && ./screen <folder for the pictures>
#include <set>
#include <chrono>
#include <cstdio>
#include <fstream>
#include "Cabin/ScreenPaint.h"
#include "UI/Menu.h"
#include "../../Tests/Raster.h"
using namespace Ride;
static void Fill(ScreenNow& E, const std::string& Car, bool bLean) { const ScreenShape Sh = ScreenOf(Car); const double K = bLean ? ScreenNear : Sh.Seat; E.W = (Sh.Wide - 2 * Sh.PadX) / K; E.H = (Sh.High - 2 * Sh.PadY) / K; E.bLean = bLean; E.Clock = "10:42"; E.M.Title = "Midnight Cruiser"; E.M.Artist = "Ragnar Random"; E.M.bPlays = true; E.M.Time = 83; E.M.Length = 214; for (const char* const T : {"We Drove All Night", "Midnight Drive", "Space City", "Synth Wave", "Midnight Cruiser", "Wednesday Night", "Funked Up", "Down to Business", "Rainy Forest", "Cat Caffe"}) E.M.List.push_back({T, "Holizna", std::string(T) == "Midnight Cruiser"}); for (const char* const N : {"bass", "mids", "treble", "sub"}) E.Knobs[N] = {0, -10, 10, 1, 0}; E.Knobs["volume"] = {40, 0, 100, 1, 40}; E.Knobs["balance"] = {0, -1, 1, .05, 0}; E.Knobs["speakers"] = {1, 0, 1, .05, 1}; E.Knobs["speedLoud"] = {.3, 0, 1, .05, .3}; E.Knobs["bass"].V = 4; }
int main(int N, char** V)
{
	int Bad = 0; size_t Most = 0; double Cost = 0; int Drawn = 0; Sheet S; const std::string To = N > 1 ? V[1] : "";
	for (const char* const Car : {"m4", "svj", "trackhawk", "mclaren", "gt2rs", "nismo", "rx7", "nascar", "gtd", "huracan"}) for (const bool bLean : {false, true}) for (const char* const Page : {"home", "music", "lights", "sound", "car", "off"})
	{
		CabinState L; CabinLook K = CabinOf(Car); L.Take(Car, K); L.Set(Lit::Dome, 1); ScreenNow E; Fill(E, Car, bLean); E.Page = Page; E.Lights = &L; const ScreenSheet Is = LayOut(E); const ScreenShape Sh = ScreenOf(Car); const double Zoom = 1.2 * (bLean ? ScreenNear : Sh.Seat); ScreenArt A; A.Inks = InksFor(DashHot, DashBright, DashOn, false); A.Title = E.M.Title; A.Beat = 3; const auto T = std::chrono::steady_clock::now(); S.Clear(Sh.Wide * 1.2, Sh.High * 1.2, 1); S.Shade(0, 0, S.Wide, S.High, A.Inks.Top, A.Inks.Top, A.Inks.Low, A.Inks.Low); PaintScreen(S, Is, A, Sh.PadX * 1.2, Sh.PadY * 1.2, Zoom); S.Finish(); Cost += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - T).count(); Drawn++; Most = std::max(Most, S.Index.size() / 3);
		for (const uint32_t I : S.Index) Bad += I >= S.Corners.size(); for (const uint32_t I : S.Index) if (const auto& C = S.Corners[I]; C.A && !(C.X > -30 && C.X < S.Wide + 30 && C.Y > -30 && C.Y < S.High + 30)) { if (!Bad++) std::printf("  outside the screen: %s %s %d at %.0f %.0f of %.0f %.0f\n", Car, Page, bLean, double(C.X), double(C.Y), S.Wide, S.High); }
		if (!To.empty() && (std::string(Car) == "m4" || std::string(Car) == "mclaren" || std::string(Car) == "gt2rs")) Save(S, To + "/" + Car + (bLean ? "_near_" : "_seat_") + Page + ".ppm");
	}
	{ // new players: everybody somebody else, and the same for their friends as for themselves
		int Twins = 0, Lost = 0, Girls = 0; std::set<std::string> All; for (uint32_t K = 0; K < 2000; K++) { Choices C, D; C.Me.Anybody(K * 7919); D.Read(C.Text()); Lost += !(C.Me == D.Me); Girls += C.Me.bGirl; std::string S; for (const int V : C.Me.Is().Of) S += std::to_string(V) + ","; Twins += !All.insert(S).second; }
		std::printf("2000 new players: %d girls, %d twins, %d changed on the way to a friend\n", Girls, Twins, Lost); Bad += Lost > 0 || Twins > 20 || Girls < 850 || Girls > 1150;
	}
	std::printf("%d pages: at most %zu triangles, %.2f ms each; %d wrong\n", Drawn, Most, Cost / Drawn, Bad); return Bad ? 1 : 0;
}
