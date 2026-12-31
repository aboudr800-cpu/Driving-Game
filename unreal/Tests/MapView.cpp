// Paints the map screen and tries it out: every map, close and far, mouse, stick and keys; that places lie on roads one can be put on, that the cursor finds them, and how long it all takes.  mapview <folder with .ride files> [folder for pictures]
#include <chrono>
#include <cstdlib>
#include <cstdio>
#include <fstream>
#include <iterator>
#include "Raster.h"
#include "UI/MapView.h"
using namespace Ride;

int main(int Count, char** Names)
{
	if (Count < 2) return 2; int Bad = 0; const auto Need = [&Bad](bool b, const std::string& What) { if (!b) { Bad++; std::printf("  WRONG: %s\n", What.c_str()); } }; const auto Clock = [] { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); };
	const std::vector<std::string> Every = Count > 3 ? std::vector<std::string>(Names + 3, Names + Count) : std::vector<std::string>{"forest", "canyon", "highway"}; for (const std::string& N : Every)
	{
		std::ifstream F(std::string(Names[1]) + "/" + N + ".ride", std::ios::binary); const std::vector<char> Raw((std::istreambuf_iterator<char>(F)), {}); RideMap M; if (!M.Read(reinterpret_cast<const uint8_t*>(Raw.data()), Raw.size())) { std::printf("%s cannot be read\n", N.c_str()); return 1; }
		if (std::ifstream L(std::string(Names[1]) + "/" + N + ".lands", std::ios::binary); L) { const std::vector<char> R((std::istreambuf_iterator<char>(L)), {}); Need(M.ReadLands(reinterpret_cast<const uint8_t*>(R.data()), R.size()), N + ": its lands"); } if (std::ifstream L(std::string(Names[1]) + "/" + N + ".names"); L) M.ReadNames(std::string((std::istreambuf_iterator<char>(L)), {}));
		MapView V(M, N); const std::vector<MapPlace> Stops = PlacesOf(N, M); Need(!Stops.empty(), N + ": no places"); for (const MapPlace& P : Stops) { const Place At = M.OnRoad(P.Point, P.Side); const RoadSpot R = M.Road(At.X, At.Z); Need(std::hypot(At.X - P.X, At.Z - P.Z) < 260 && R.Index >= 0 && std::abs(R.Lat) < 15.6, P.Name + " is not at a road"); }
		MapState S; const Place Home = M.OnRoad(M.Lines()[0].Count / 3, 1); S.X = Home.X; S.Z = Home.Z; S.Yaw = Home.Yaw; S.Says = "4:32 PM   Rain"; const auto Put = [&](const char* Who, int Point, uint32_t Paint, int Nr) { const Place P = M.OnRoad(Point, 1); S.Friends.push_back({Who, P.X, P.Z, P.Yaw, Paint, Nr, Nr == 2}); }; Put("Marco", M.Lines()[0].Count / 2, 0x1f7be0, 1); Put("Jess", M.Lines()[0].Count * 4 / 5, 0xd2490e, 2); const Place Cop = M.OnRoad(M.Lines()[0].Count / 3 - 40, 1); S.Police.push_back({Cop.X, Cop.Z, Cop.Yaw});
		Sheet Sh; double Most = 0, All = 0; int Drawn = 0; size_t Corners = 0; const auto Run = [&](int Times) { for (int K = 0; K < Times; K++) { Sh.Clear(1920, 1080, 1); const double T = Clock(); V.Draw(Sh, S, 1 / 60.); const double D = Clock() - T; Most = std::max(Most, D); All += D; Drawn++; if (std::getenv("SAY") && Sh.Corners.size() > Corners * 1.1) std::printf("%zu corners, %zu threes\n", Sh.Corners.size(), Sh.Index.size() / 3); Corners = std::max(Corners, Sh.Corners.size()); } for (const Sheet::Corner& C : Sh.Corners) if (!std::isfinite(C.X) || !std::isfinite(C.Y)) { Need(false, N + ": a corner that is nowhere"); break; } for (const uint32_t I : Sh.Index) if (I >= Sh.Corners.size()) { Need(false, N + ": a triangle without corners"); break; } }; const auto Paint = [&](const char* What) { if (Count > 2) Save(Sh, std::string(Names[2]) + "/map_" + N + "_" + What + ".ppm"); };
		Run(1); Need(Sh.Corners.empty() && V.Shown == 0, N + ": drawn while shut"); while (V.Kept() < 60) { const size_t Had = V.Kept(); V.Warm(4); if (V.Kept() == Had) break; } V.Toggle(S); Run(40); Need(V.Pending() == 0 && V.Shown == 1, N + ": the land does not come"); Paint("all"); const double First = Most; Most = All = 0; Drawn = 0;
		// The keys: once round all friends and places, and there.
		std::string Been; for (size_t K = 0; K < Stops.size() + 2; K++) { Need(V.Take(MapView::Key::Next) == MapView::Asks::Nothing && V.Goal(), N + ": next"); Been += V.Goal()->Name + ";"; } for (const MapPlace& P : Stops) Need(Been.find(P.Name) != std::string::npos, P.Name + " is never reached"); Need(Been.find("Marco") != std::string::npos, "friends are never reached"); V.Take(MapView::Key::Next); V.Take(MapView::Key::Last); Run(70); Paint("place"); Need(V.Take(MapView::Key::Accept) == MapView::Asks::Go, N + ": enter");
		// The stick: from afar to a place, and it lets go in the middle of it.
		V.Stick(0, 0, 0, 1 / 60.); const MapPlace& Far = Stops[0]; for (int K = 0; K < 9; K++) V.Take(MapView::Key::Further); Run(60); V.Take(MapView::Key::Me); Run(90); Paint("me"); V.Stick(1, 0, 0, .3); Run(1); for (int K = 0; K < 60; K++) { V.Stick(0, 0, -1, 1 / 60.); Run(1); } Need(V.Kept() < 1500, "too much land is kept");
		// The mouse: what the wheel points at stays put; a click holds the place, a second one goes; dragging picks nothing.
		V.Take(MapView::Key::Back); Need(!V.bOpen, "back"); Run(20); V.Toggle(S); Run(30); double Hx = 0, Hy = 0; int Hits = 0; for (double Y = 160; Y < 980; Y += 7) for (double X = 60; X < 1860; X += 7) { V.Mouse(X, Y, false, 0); V.Mouse(X, Y, true, 0); V.Mouse(X, Y, false, 0); if (V.Goal() && V.Goal()->Name == Far.Name) { Hx += X; Hy += Y; Hits++; } }
		if (Hits) { const double X = Hx / Hits, Y = Hy / Hits; const auto Click = [&](double Ax) { V.Mouse(Ax, Y, false, 0); V.Mouse(Ax, Y, true, 0); return V.Mouse(Ax, Y, false, 0); }; Click(X); Need(V.Goal() && V.Goal()->Name == Far.Name, N + ": a click does not hold it"); Need(V.Mouse(X, Y, false, 3) == MapView::Asks::Nothing, "the wheel goes somewhere"); Run(60); Need(Click(X) == MapView::Asks::Go && V.Goal()->Name == Far.Name, N + ": what was under the pointer has moved away"); V.Mouse(X, Y, true, 0); V.Mouse(X + 200, Y, true, 0); Need(V.Mouse(X + 200, Y, false, 0) == MapView::Asks::Nothing && V.Goal() && V.Goal()->Name == Far.Name, N + ": a drag loses what is held"); Run(20); Paint("mouse"); }
		Need(Corners < (N == "world" ? 230000u : 150000u), N + ": too much to draw"); Need(Hits > 0, N + ": the pointer does not find " + Far.Name);
		std::printf("%s: %d places, opens in %.1f ms at most a picture, then %.1f ms on average and %.1f at most, %zu corners, %zu squares of land kept\n", N.c_str(), int(Stops.size()), First, All / std::max(1, Drawn), Most, Corners, V.Kept());
	}
	std::printf("%d wrong\n", Bad); return Bad ? 1 : 0;
}
