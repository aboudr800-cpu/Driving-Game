// Checks the driving screen and the menu on every shape of screen: nothing outside it or on top of something else, every card within reach by keys and by mouse, choices kept.  hud <map.ride> [folder: writes pictures of it there, over back_<screen>.ppm if that exists]
#include <array>
#include <chrono>
#include "UI/ChaseView.h"
#include "UI/FootView.h"
#include <cstdio>
#include <fstream>
#include <iterator>
#include "../Source/ForARide/UI/Hud.h"
using namespace Ride;
struct Room { double X0 = 1e9, Y0 = 1e9, X1 = -1e9, Y1 = -1e9; bool Meets(const Room& B) const { return X0 < B.X1 && B.X0 < X1 && Y0 < B.Y1 && B.Y0 < Y1; } };
static Room Of(const Sheet& S, size_t From = 0, size_t To = 1u << 30) { Room R; for (size_t K = From; K < std::min(To, S.Corners.size()); K++) { const auto& C = S.Corners[K]; if (!C.A) continue; R.X0 = std::min(R.X0, double(C.X)); R.X1 = std::max(R.X1, double(C.X)); R.Y0 = std::min(R.Y0, double(C.Y)); R.Y1 = std::max(R.Y1, double(C.Y)); } return R; }

struct Pic { int W = 0, H = 0; std::vector<uint8_t> B; }; static std::vector<Pic> Pics; static int Live = -1; // <folder>/T_<name>.rgba: width, height, then the dots
static void Paint(const Sheet& S, const std::string& Folder, const std::string& Name) // draws the triangles one after the other, as the graphics card will
{
	const int W = int(S.Wide), H = int(S.High); std::vector<float> P(size_t(W * H * 3), .25f); if (std::ifstream F(Folder + "/back_" + Name + ".ppm", std::ios::binary); F) { std::string M; int Bw, Bh, Top; F >> M >> Bw >> Bh >> Top; F.get(); std::vector<uint8_t> B(size_t(Bw * Bh * 3)); F.read(reinterpret_cast<char*>(B.data()), std::streamsize(B.size())); for (int Y = 0; Y < H; Y++) for (int X = 0; X < W; X++) for (int E = 0; E < 3; E++) P[size_t((Y * W + X) * 3 + E)] = float(B[size_t((Y * Bh / H * Bw + X * Bw / W) * 3 + E)]) / 255; }
	size_t Nr = 0; for (size_t K = 0; K + 2 < S.Index.size(); K += 3)
	{
		while (Nr < S.Runs.size() && K >= S.Runs[Nr].End) Nr++;
		int Ps = Nr < S.Runs.size() ? S.Runs[Nr].Picture : -1; if (Ps == LivePicture) Ps = Live; const Pic* Tx = Ps >= 0 && size_t(Ps) < Pics.size() && Pics[size_t(Ps)].W ? &Pics[size_t(Ps)] : nullptr;
		const Sheet::Corner* C[3] = {&S.Corners[S.Index[K]], &S.Corners[S.Index[K + 1]], &S.Corners[S.Index[K + 2]]}; const double Ax = C[0]->X, Ay = C[0]->Y, Bx = C[1]->X - Ax, By = C[1]->Y - Ay, Cx = C[2]->X - Ax, Cy = C[2]->Y - Ay, D = Bx * Cy - By * Cx; if (std::abs(D) < 1e-9) continue;
		const auto Span = [](double A, double B, double E, int Most) { return std::pair{std::max(0, int(std::floor(std::min({A, B, E})))), std::min(Most - 1, int(std::ceil(std::max({A, B, E}))))}; }; const auto [X0, X1] = Span(C[0]->X, C[1]->X, C[2]->X, W); const auto [Y0, Y1] = Span(C[0]->Y, C[1]->Y, C[2]->Y, H);
		for (int Y = Y0; Y <= Y1; Y++) for (int X = X0; X <= X1; X++) { const double Px = X + .5 - Ax, Py = Y + .5 - Ay, U = (Px * Cy - Py * Cx) / D, V = (Bx * Py - By * Px) / D; if (U < 0 || V < 0 || U + V >= 1) continue; const double T = 1 - U - V; const auto M = [&](uint8_t A, uint8_t B, uint8_t E) { return float((A * T + B * U + E * V) / 255); }; float A = M(C[0]->A, C[1]->A, C[2]->A), Col[3] = {M(C[0]->R, C[1]->R, C[2]->R), M(C[0]->G, C[1]->G, C[2]->G), M(C[0]->B, C[1]->B, C[2]->B)}; if (Tx) { const double Tu = Clamp((double(C[0]->U) * T + double(C[1]->U) * U + double(C[2]->U) * V) * Tx->W - .5, 0, Tx->W - 1.001), Tv = Clamp((double(C[0]->V) * T + double(C[1]->V) * U + double(C[2]->V) * V) * Tx->H - .5, 0, Tx->H - 1.001); const int I = int(Tu), J = int(Tv); double O[4] = {}; for (int Z = 0; Z < 4; Z++) { const double Wt = (Z % 2 ? Tu - I : 1 - Tu + I) * (Z / 2 ? Tv - J : 1 - Tv + J); for (int E = 0; E < 4; E++) O[E] += Wt * Tx->B[size_t(((J + Z / 2) * Tx->W + I + Z % 2) * 4 + E)] / 255; } for (int E = 0; E < 3; E++) Col[E] *= float(O[E]); A *= float(O[3]); } for (int E = 0; E < 3; E++) { float& Q = P[size_t((Y * W + X) * 3 + E)]; Q += (Col[E] - Q) * A; } }
	}
	std::ofstream F(Folder + "/" + Name + ".ppm", std::ios::binary); F << "P6\n" << W << " " << H << "\n255\n"; for (float V : P) F.put(char(uint8_t(std::lround(Clamp(double(V), 0, 1) * 255))));
}

int main(int Count, char** Names)
{
	if (Count < 2) return 2;
	std::ifstream F(Names[1], std::ios::binary); const std::vector<char> Raw((std::istreambuf_iterator<char>(F)), {}); RideMap M; if (!M.Read(reinterpret_cast<const uint8_t*>(Raw.data()), Raw.size())) { std::puts("the map file cannot be read"); return 1; }
	const RoadMap Roads(M); int Bad = 0; size_t Most = 0; double Cost = 0; int Drawn = 0; const auto Wrong = [&](bool bIs, const std::string& What) { if (bIs && Bad++ < 14) std::printf("  %s\n", What.c_str()); }; const RoadPoint& Start = M.Points()[M.Points().size() * 3 / 4];
	const auto Fine = [&](const Sheet& S, const std::string& At, bool bAll) { for (uint32_t I : S.Index) if (I >= S.Corners.size()) { Wrong(true, At + ": points nowhere"); return; } bool bNumbers = true; for (const auto& C : S.Corners) bNumbers &= std::isfinite(C.X) && std::isfinite(C.Y); Wrong(!bNumbers, At + ": a broken number"); if (bAll) { const Room R = Of(S); Wrong(R.X0 < -1 || R.Y0 < -1 || R.X1 > S.Wide + 1 || R.Y1 > S.High + 1, At + ": outside the screen"); } Most = std::max(Most, S.Index.size() / 3); };
	for (const auto& [W, H] : {std::pair{1280., 720.}, {1920., 1080.}, {2560., 1440.}, {3440., 1440.}, {1280., 1024.}})
	{
		const std::string Screen = std::to_string(int(W)) + " by " + std::to_string(int(H)) + ", "; Sheet S; Choices C; HudState D; D.X = double(Start.X); D.Z = double(Start.Z); D.Yaw = std::atan2(double(-Start.Dx), double(-Start.Dz)); D.Time = 4; D.Speed = 41; D.Rpm = 6350; D.Redline = 7000; D.Gear = 4;
		for (const CarCard& Car : CarCards()) for (double Rpm : {0., 3000., 9500.}) { D.Rpm = Rpm; D.Redline = Car.Id == "nascar" ? 9000 : 7000; D.Speed = 88; S.Clear(W, H, 1); Hud X; X.MapShown = 1; X.Draw(S, D, C, &Roads, .016); Fine(S, Screen + "driving", true); }
		D.Rpm = 5900; D.Redline = 7000; D.Speed = 41; S.Clear(W, H, 1); Hud::Gauge(S, W - H * .032, H - H * .032, H * .205 / 670 * 1.6, D, Units::Miles); const Room G = Of(S); S.Clear(W, H, 1); C.Map = MapWhen::Always; Hud X; X.MapShown = 1; D.Time = 100; D.bInside = true; C.bGaugeInside = false; X.Draw(S, D, C, &Roads, .1); const Room Mp = Of(S); S.Clear(W, H, 1); C.Map = MapWhen::Never; D.Time = 4; X.MapShown = 0; X.Draw(S, D, C, &Roads, .1); const Room Hp = Of(S); Wrong(G.Meets(Mp) || G.Meets(Hp) || Hp.Meets(Mp), Screen + "gauge, map and help lie over each other");
		// Every page, row and card, by keys and by mouse.
		for (int Page = 0; Page < Menu::Pages; Page++) for (int Row = 0; Row < 24; Row++)
		{
			Menu Mn; Mn.bOpen = true; Mn.Places = {"Forest", "Canyon", "Highway"}; Mn.Moods = {"Damp", "Evening", "Rain", "Dusk"}; WheelTaste Wt; Mn.Wheel = &Wt; Mn.WheelSays = "SIMAGIC Alpha EVO: connected, 1000 forces a second"; Mn.bWheel = true; Choices Q; while (Mn.At != Page) Mn.Take(Press::NextPage, Q); if (Row >= Mn.Rows()) break;
			while (Mn.Row != Row) Mn.Take(Press::Down, Q);
			const std::string At = Screen + "page " + std::to_string(Page) + " row " + std::to_string(Row); const int N = Mn.Count(Q); int Seen = 0; const int First = Mn.Chosen(Q);
			for (int I = 0; I < std::max(N, 2); I++) { for (int T = 0; T < 5; T++) { S.Clear(W, H, 1); const auto A = std::chrono::steady_clock::now(); Mn.Draw(S, Q, .15); Cost += std::chrono::duration<double>(std::chrono::steady_clock::now() - A).count(); Drawn++; } Fine(S, At, false); if (N > 1) { const Menu::Asks K = Mn.Take(Press::Right, Q); Seen += K != Menu::Asks::Nothing || (Page == Menu::Garage && Mn.On() == Bench::Fit); } else Mn.Take(Press::Right, Q); } Wrong(N > 1 && (Seen != N || Mn.Chosen(Q) != First), At + ": the keys do not reach every card");
			if (N > 1) for (int I = 0; I < N; I++) { int Tries = 0; for (; Mn.Chosen(Q) != I && Tries < 40; Tries++) { for (int T = 0; T < 4; T++) { S.Clear(W, H, 1); Mn.Draw(S, Q, .2); } for (double Px = 0; Px < W && Mn.Chosen(Q) != I; Px += W / 64) { Choices Try = Q; Menu Copy = Mn; Copy.Point(Px, H * .80, true, Try); if (std::abs(Copy.Chosen(Try) - I) < std::abs(Mn.Chosen(Q) - I)) { Q = Try; Mn.Dial = Copy.Dial; } } } Wrong(Mn.Chosen(Q) != I, At + ": the mouse does not reach card " + std::to_string(I)); }
		}
	}
	// Out of the car: the phone and the big camera on every screen, whatever is pressed.
	const auto Foot = [&](double W, double H, const auto& Each) // a phone that is really used, by someone who stands beside the road
	{
		Walker Who(M); CarPhysics Car(Cars()[4].Fitted({}), M); Car.PutAt(M.OnRoad(900, 1)); Input Held; Held.bHandbrake = true; for (int K = 0; K < 200; K++) Car.Step(Held); WalkInput Use; Use.bUse = true; Doors Hinged(DoorsOf(Car.S.Id)); for (int K = 0; K < 1200; K++) { Hinged.Step(StepTime, 0); Who.Step(K ? WalkInput{} : Use, {NearOf(Car, &Hinged)}, {}); } Phone P; PhotoCamera Big; Big.Open(Car.Pos + Vec{4, 1, 4}, .7, -.1, 40, Car.Pos); FootView V; Sheet S; FootState Fs; Fs.Clock = "21:47"; Fs.Place = "The Lookout"; Fs.Key = "Fs"; Fs.Prompt = "Get in"; Fs.bLive = true; Fs.Saved = "For a Ride 2026-12-29 21.47.03 GT2 RS.png"; Fs.SinceSaved = 1; uint32_t Dice = 3;
		for (int K = 0; K < 900; K++) { Dice = Dice * 1664525u + 1013904223u; const uint32_t D = Dice >> 9; PhoneInput In; if (K == 0) In.bShow = true; else if (K % 40 == 39) { In.bShoot = D & 1; In.bFlip = D & 2; In.bTimer = (D & 12) == 12; In.bAcross = D & 16; In.bLight = D & 32; In.Zoom = int(D >> 6 & 3) - 1; In.Look = int(D >> 8 & 1); Big.On = Dial(D % uint32_t(Dial::Count)); Big.Turn(D & 1 ? 1 : -1); } In.bClose = K % 300 > 220; P.Step(In, Who, 5, 1 / 60.); Fs.Big = K % 5 == 4 ? &Big : nullptr; Fs.Held = &P; S.Clear(W, H, 1); V.Draw(S, Fs, 1 / 60.); if (!Each(S, K, Fs)) break; }
	};
	for (const auto& [W, H] : {std::pair{1280., 720.}, {1920., 1080.}, {3440., 1440.}, {1280., 1024.}}) Foot(W, H, [&, W = W](const Sheet& S, int K, const FootState&) { Fine(S, "phone at " + std::to_string(int(W)) + ", " + std::to_string(K), false); return true; });
	Choices A, B; A.Car = 7; A.Mood() = 2; A.Gauge = 1.3; A.Measure = Units::Kilometres; A.Looks[7].Of = {21, 4, 24, 7, 4}; A.Looks[0].Kit = 1; A.Looks[0].Ride = -35; { Menu Mn; A.Car = 0; while (Mn.At != Menu::Garage) Mn.Take(Press::NextPage, A); while (Mn.On() != Bench::Stance) Mn.Take(Press::Down, A); Mn.Take(Press::Right, A); Mn.Take(Press::Right, A); A.Car = 7; } B.Read(A.Text()); Wrong(A.Text() != B.Text(), "choices are not kept"); B.Read("car 77\nm4.0 -3\nm4.rims 99\nm4.front.size 900\nm4.kit 7\nview nonsense\ngauge 1e9\n"); Wrong(A.Text() != B.Text(), "a damaged file changes the choices");
	// Someone who presses anything in the garage, on every car: what they end up with always fits, and is kept.
	{
		Menu Mn; Choices Q; Mn.bOpen = true; while (Mn.At != Menu::Garage) Mn.Take(Press::NextPage, Q); uint32_t Seed = 5; const auto Dice = [&Seed](uint32_t N) { Seed = Seed * 1664525u + 1013904223u; return (Seed >> 8) % N; }; int Odd = 0, Lost = 0;
		for (int I = 0; I < 9000; I++)
		{
			if (I % 100 == 0) Q.Car = I / 100 % 9;
			Mn.Take(std::array{Press::Left, Press::Right, Press::Right, Press::Right, Press::Accept, Press::Down, Press::Up}[Dice(7)], Q); const Look& L = Q.Looks[size_t(Q.Car)]; const auto R = RimsOf(Q, Q.Car); const FitWith Wi = WithOf(Q, Q.Car);
			if (R && !(CleanRims(Q.Car, *R, Wi) == *R)) Odd++;
			if (L.Ride < RideLimits(Q.Car, R ? &*R : nullptr, Wi).Min - 1e-9 || L.Ride > 40) Odd++;
			if (I % 50 == 0) { Choices T; T.Read(Q.Text()); if (T.Text() != Q.Text() || !(T.Looks[size_t(Q.Car)] == L)) Lost++; }
		}
		Wrong(Odd, "wheels that do not fit: " + std::to_string(Odd)); Wrong(Lost, "garages that are not kept: " + std::to_string(Lost));
	}
	if (Count > 2)
	{
		const std::string To = Names[2]; for (const std::string& N : PictureNames()) { Pic I; if (std::ifstream G(To + "/T_" + N + ".rgba", std::ios::binary); G) { int32_t Z[2]; G.read(reinterpret_cast<char*>(Z), 8); I.W = Z[0]; I.H = Z[1]; I.B.resize(size_t(I.W * I.H * 4)); G.read(reinterpret_cast<char*>(I.B.data()), std::streamsize(I.B.size())); } Pics.push_back(I); } Sheet S; Choices C; HudState D; D.X = double(Start.X); D.Z = double(Start.Z); D.Yaw = std::atan2(double(-Start.Dx), double(-Start.Dz)); D.Time = 4; D.Speed = 29; D.Rpm = 5300; D.Gear = 3; Hud H; H.MapShown = 1; S.Clear(1920, 1080, 1); H.Draw(S, D, C, &Roads, 0); S.Finish(); Paint(S, To, "driving");
		const auto Shot = [&](const char* Name, int Page, int Row, const auto& Do) { Menu Mn; Mn.bOpen = true; Mn.Places = {"Forest", "Canyon", "Highway"}; Mn.Moods = {"Damp", "Evening", "Rain", "Dusk"}; Choices Q; while (Mn.At != Page) Mn.Take(Press::NextPage, Q); while (Mn.Row != Row) Mn.Take(Press::Down, Q); Do(Q); if (Page == Menu::Garage && Mn.On() == Bench::Fit) { for (int I = 0; I < 4; I++) Mn.Take(Press::Right, Q); Mn.Take(Press::Accept, Q); } for (int T = 0; T < 90; T++) { S.Clear(1920, 1080, 1); Mn.Draw(S, Q, .016); } S.Finish(); Paint(S, To, Name); };
		// The phone and the camera, with a picture of the canyon for the world.
		for (size_t I = 0; I < PictureNames().size(); I++) if (PictureNames()[I] == "Scene_Canyon") Live = int(I);
		{
			Walker Who(M); CarPhysics Car(Cars()[4].Fitted({}), M); Car.PutAt(M.OnRoad(900, 1)); Input Held; Held.bHandbrake = true; for (int K = 0; K < 200; K++) Car.Step(Held); WalkInput Use; Use.bUse = true; Doors Hinged(DoorsOf(Car.S.Id)); for (int K = 0; K < 1200; K++) { Hinged.Step(StepTime, 0); Who.Step(K ? WalkInput{} : Use, {NearOf(Car, &Hinged)}, {}); } FootState Fs; Fs.Clock = "21:47"; Fs.Place = "The Lookout"; Fs.bLive = true; FootView V;
			{ // a chase, one that lost them, an arrest, and somebody in a shop with a list before him
				const auto Say = [&](const char* Name, ChaseState Is, const FootState* W) { ChaseView Cv; FootView Fv; for (int K = 0; K < 30; K++) { S.Clear(1920, 1080, 1); S.Picture(Live, 0, 0, 1920, 1080, Ink{.75, .75, .75, 1}); Cv.Draw(S, Is, .03); if (W) Fv.Draw(S, *W, .03); } S.Finish(); Paint(S, To, Name); };
				Say("chase_seen", {"Police chase", "1:24   3 cars", 0, 0, 0, "They called for another car"}, nullptr); Say("chase_search", {"They lost sight of you", "Stay hidden", .62, 0, 1, ""}, nullptr); Say("chase_caught", {"Busted", "2:07   4.1 miles   163 mph top speed", 0, .35, 3, ""}, nullptr);
				FootState W; W.Key = "F"; W.Prompt = "Counter"; W.Choices = {{"Cigarettes", "$9.50"}, {"Lighter", "$2.00"}, {"Pay for 3 beers", "$8.37"}}; W.Chosen = 1; W.Spoken = {{"Clerk", "Hey, how's it going?"}}; W.Cash = "$48.50"; Say("shop", {}, &W);
			}
			const auto Show = [&](const char* Name) { for (int K = 0; K < 30; K++) { S.Clear(1920, 1080, 1); S.Picture(Live, 0, 0, 1920, 1080, Ink{.75, .75, .75, 1}); V.Draw(S, Fs, .03); } S.Finish(); Paint(S, To, Name); }; Phone P; const auto Use_ = [&](PhoneInput In, int Many) { P.Step(In, Who, 5, 1 / 60.); for (int K = 0; K < Many; K++) { PhoneInput Still; Still.bClose = In.bClose; P.Step(Still, Who, 5, 1 / 60.); } }; Fs.Key = "Fs"; Fs.Prompt = "Get in"; Show("door"); Fs.Prompt.clear(); PhoneInput Up; Up.bShow = true; Use_(Up, 60); Fs.Held = &P; PhoneInput Shoot; Shoot.bShoot = true; Use_(Shoot, 60); Show("phone"); { Sheet Sm; Sm.Clear(702, 1519, 1); FootState Fv = Fs; FootView::Face(Sm, Fv, 0, false); Sm.Finish(); Paint(Sm, To, "face"); Sm.Clear(1519, 702, 1); FootView::Face(Sm, Fv, 0, true); Sm.Finish(); Paint(Sm, To, "faceside"); } PhoneInput Turn; Turn.bAcross = true; Turn.bFlip = true; Use_(Turn, 60); Show("selfie"); PhoneInput Back; Back.bFlip = Back.bAcross = Back.bClose = true; Use_(Back, 90); PhoneInput Near; Near.bClose = true; Use_(Near, 60); Show("finder"); PhotoCamera Big; Big.Open(Car.Pos + Vec{4, 1, 4}, .7, -.1, 40, Car.Pos); Big.On = Dial::Aperture; Big.Turn(-1); Big.Turn(-1); Fs.Big = &Big; Fs.Saved = "For a Ride 2026-12-29 21.47.03 GT2 RS.png"; Fs.SinceSaved = 1; Show("camera");
		}
		Shot("weather", 0, 1, [](Choices&) {}); Shot("drive", 0, 0, [](Choices&) {}); Shot("cars", 1, 0, [](Choices&) {}); Shot("garage", 2, 0, [](Choices&) {}); Shot("settings", 4, 1, [](Choices&) {}); Shot("suspension", 3, 4, [](Choices& Q) { Q.Under[size_t(Q.Car)] = ReadyChassis()[4].Is; }); { WheelTaste Wt; Menu Mn; Mn.bOpen = true; Mn.Wheel = &Wt; Mn.bWheel = true; Mn.WheelSays = "SIMAGIC Alpha EVO: connected, 1000 forces a second"; Choices Q; while (Mn.At != Menu::Desk) Mn.Take(Press::NextPage, Q); for (int I = 0; I < 5; I++) Mn.Take(Press::Down, Q); for (int I = 0; I < 40; I++) { S.Clear(1920, 1080, 1); Mn.Draw(S, Q, .05); } S.Finish(); Paint(S, To, "wheel"); } const auto Press_ = [](Choices& Q, Bench Row, int Times, int More = 0) { Menu Mn; while (Mn.At != Menu::Garage) Mn.Take(Press::NextPage, Q); while (Mn.On() != Row) Mn.Take(Press::Down, Q); for (int I = 0; I < Times; I++) Mn.Take(Press::Right, Q); (void)More; };
		Shot("rims", 2, int(Bench::Rims), [&](Choices& Q) { Press_(Q, Bench::Rims, 9); Press_(Q, Bench::Metal, 12); }); Shot("metal", 2, int(Bench::Metal), [&](Choices& Q) { Press_(Q, Bench::Rims, 9); Press_(Q, Bench::Metal, 12); }); Shot("tires", 2, int(Bench::Tires), [&](Choices& Q) { Press_(Q, Bench::Rims, 9); Press_(Q, Bench::Tires, 2); }); Shot("stance", 2, int(Bench::Stance), [&](Choices& Q) { Press_(Q, Bench::Rims, 31); Press_(Q, Bench::Stance, 2); });
		Shot("fit", 2, int(Bench::Fit), [&](Choices& Q) { Press_(Q, Bench::Rims, 31); Press_(Q, Bench::Stance, 2); Press_(Q, Bench::Metal, 16); }); Shot("body", 2, int(Bench::Body), [&](Choices& Q) { Q.Car = 0; Press_(Q, Bench::Body, 1); Press_(Q, Bench::Rims, 37); Press_(Q, Bench::Stance, 2); });
	}
	std::printf("%d wrong on 5 screens; at most %zu triangles, %.2f ms a frame\n", Bad, Most, Cost / Drawn * 1e3); return Bad ? 1 : 0;
}
