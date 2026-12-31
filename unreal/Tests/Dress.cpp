// What the houses look like: every choice has its model and its material, everything stands inside its lot, doors close without gaps, letters fit the wall, light goes the way it is set, fish stay in the tank.
//   g++ ... Tests/Dress.cpp ... && ./Dress unreal/Data        after plan.py and build_houses.py, home_parts.txt copied to Data
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iterator>
#include "Homes/Dress.h"
using namespace Ride; using namespace Ride::Homes;
static int Checks = 0, Wrong = 0; static void Must(bool bOk, const std::string& What, double A = 0, double B = 0, double C = 0) { Checks++; if (!bOk && ++Wrong < 25) std::printf("WRONG: %s (%g, %g, %g)\n", What.c_str(), A, B, C); }
static std::string All(const std::string& Name) { std::ifstream F(Name, std::ios::binary); return {std::istreambuf_iterator<char>(F), {}}; }

int main(int Count, char** Args)
{
	if (Count < 2) return 2; const std::string Data = std::string(Args[1]) + "/"; Parts P; const std::string Text = All(Data + "home_parts.txt"); if (!P.Read(Text)) { std::printf("no home_parts.txt\n"); return 1; } static constexpr const char* const Kinds[] = {"glass", "tower", "estate"};
	for (size_t I = 1; I < 400; I++) { std::string T = Text.substr(0, Text.size() * I / 400); Parts Q; (void)Q.Read(T); T = Text.substr(0, 60000); T[I * 149] = 'x'; (void)Q.Read(T); } // a file cut short or spoiled does no harm
	for (int K = 0; K < 3; K++)
	{
		const auto Is = *Plan::Read(All(Data + "home_" + Kinds[K] + ".txt")); Site At(Is, Kind(K), 0, {100, 20, -300}, .7); const Home H0 = Home::New(Kind(K)); int Many = 0, Lamps = 0;
		const auto Fine = [&](const Set& In, const std::string& Of) { for (const Thing& T : In.Things) { const auto& Q = T.At; Must(P.Meshes().count(T.Mesh) != 0, "a model that is missing: " + T.Mesh); Must(std::abs(Q.Qx * Q.Qx + Q.Qy * Q.Qy + Q.Qz * Q.Qz + Q.Qw * Q.Qw - 1) < 1e-3, "a turn: " + T.Mesh); Must(std::hypot(Q.X, Q.Y) < At.Round + 12 && Q.Z > -8 && Q.Z < 112, "far away: " + Of + " " + T.Mesh, Q.X, Q.Y, Q.Z); } for (const Bulb& B : In.Bulbs) { Must(std::abs(B.Way.Length() - 1) < .01 && B.Power > 0 && B.Power < 6000 && std::hypot(B.At.X, B.At.Y) < At.Round + 12, "a lamp of " + Of, B.Way.Length(), B.Power); } };
		{ const Set B = P.Bare(Kind(K)); Fine(B, "the house"); Many += int(B.Things.size()); Lamps += int(B.Bulbs.size()); }
		for (int Q = 0; Q < int(Part::Count); Q++) for (size_t C = 0; C < ChoicesOf(Part(Q)).size(); C++)
		{
			Look L = H0.Done; L.Of[size_t(Q)] = uint8_t(C); const std::string Id = ChoicesOf(Part(Q))[C].Id, Name = std::string(Kinds[K]) + " " + IdOf(Part(Q)) + " " + Id; const Set X = P.Of(Kind(K), Part(Q), L, "Cliffside 7"); Fine(X, Name); const std::string Slot = std::string("@") + IdOf(Part(Q)); const bool bWears = P.Wears(Slot, L) != Slot;
			if (!Has(Kind(K), Part(Q))) Must(X.Things.empty() && X.Bulbs.empty(), "this house has none: " + Name); else if (Id == "none" || Id == "open") Must(X.Things.empty(), "nothing chosen: " + Name); else if (Part(Q) != Part::GarageDoor) Must(!X.Things.empty() || !X.Bulbs.empty() || bWears, "a choice that shows nothing: " + Name);
			if (C == H0.Done.Of[size_t(Q)]) { Many += int(X.Things.size()); Lamps += int(X.Bulbs.size()); }
		}
		std::printf("%s: %d things and %d lamps as it is bought\n", Kinds[K], Many, Lamps); Must(Many > 30 && Lamps > 40 && Lamps < 400, "things in it", K, Many, Lamps);
		// doors: shut they fill their opening, open they leave it free; garage doors end under the ceiling
		Home H = H0; for (size_t I = 0; I < H.Garage.size(); I++) { H.Garage[I].Car = "gt3rs"; if (H.Fits(int(I), Stand::Lift)) H.Garage[I].On = Stand::Lift; Fine(P.Place(Kind(K), int(I), H.Garage[I], "Porsche 911 GT3 RS", "518 hp  \xc2\xb7  1,450 kg"), "a car's place"); } At.Has = &H;
		for (const double Open : {0., 1.}) { for (double& O : At.Open) O = Open; for (double& U : At.Up) U = Open * Site::LiftHigh; const auto M = P.Moving(At, &H); size_t N = 0; for (const auto& D : Is.Doors) { const int Pieces = D.Is == Plan::Rolls ? Panels : 2; for (int I = 0; I < Pieces; I++, N++) { Must(N < M.size(), "a leaf is missing", K, double(N)); if (N >= M.size()) return 1; const auto& Q = M[N].At; const double Along = (Q.Y - D.X) * D.Ux + (-Q.X - D.Z) * D.Uz, Off = std::abs((-Q.X - D.Z) * D.Ux - (Q.Y - D.X) * D.Uz);
			if (D.Is == Plan::Slides) Must(std::abs(std::abs(Along) - D.A * (Open > 0 ? 1.44 : .5)) < .01 && Off < .08 && std::abs(Q.Z - D.Low) < 1e-6, "a sliding leaf", Along, Off, Open); else if (D.Is == Plan::Rolls) Must(Open > 0 ? Q.Z > D.High - .6 : std::abs(Q.Z - D.Low - (D.High - D.Low) / 6 * I) < .01 && Off < .01, "a leaf of the garage door", Q.Z, Off, I); else Must(Open > 0 ? Q.Z < D.Low - 1.7 || Q.Z > D.High - .05 : std::abs(Q.Z - D.Low - 1.75 * I) < .01, "the elevator's door", Q.Z, D.Low, Open); } }
			for (; N < M.size(); N++) if (M[N].Mesh == "LiftDeck") Must(M[N].At.Z > -5.41 + Open * 1.9, "a lift", M[N].At.Z); Must(M.size() == P.Moving(At, &H).size(), "as many every time"); }
		// what stands with the cars stands where the rules have them
		for (size_t I = 0; I < Is.Spots.size(); I++) { const Vec W = At.ToHouse(At.SpotPlace(int(I))); const Set X = P.Place(Kind(K), int(I), H.Garage[I], "", ""); for (const Thing& T : X.Things) Must(std::hypot(T.At.Y - W.X, -T.At.X - W.Z) < .01 && std::abs(T.At.Z - W.Y) < .03, "under the car: " + T.Mesh, T.At.X, T.At.Y, T.At.Z - W.Y); }
	}
	for (const char* W : {"A", "Cliffside", "WWWWWWWWWWWWWWWWWWWWWWWW", "7 o'clock & more"}) { const auto L = P.Write(W, "steel", .75, 5); Must(!L.empty() && std::abs(L.front().At.Y) < 2.51 && L.back().At.Y < 2.5 && L.front().At.Sx < .7501, W, L.empty() ? 0 : L.front().At.Y); for (size_t I = 1; I < L.size(); I++) Must(L[I].At.Y > L[I - 1].At.Y, "letters go on to the right"); } Must(P.Write("", "steel", 1, 5).empty() && P.Write("\xff\xfe", "steel", 1, 5).empty(), "no letters");
	{ const Vec N = (Standing(0, 0, 0, 0) * Pose()).Point({-1, 0, 0}), E = Standing(2, 3, 1, Pi / 2).Point({-1, 0, 0}); Must(std::abs(N.X + 1) < 1e-9 && std::abs(E.X + 3) < 1e-9 && std::abs(E.Y - 3) < 1e-9 && E.Z == 1, "which way things look", E.X, E.Y); }
	{ const Tone N = ToneOf({.5, .8, -1}), C = ToneOf({0, .8, -1}), D = ToneOf({1, .8, -1}), Low = ToneOf({.5, .1, -1}), R = ToneOf({.5, .8, 0}), B = ToneOf({.5, .8, 240}); Must(std::abs(N.Red * N.Green * N.Blue * N.Bright - 1) < 1e-9, "the light as it was made"); Must(C.Blue < .6 && D.Red < .95 && D.Blue > 1.1, "candle light and daylight"); Must(Low.Bright < .1, "dim"); Must(R.Red > .9 && R.Green < .1 && R.Blue < .1 && B.Blue > .9 && B.Red < .1, "red and blue", R.Red, R.Green, B.Blue); }
	for (int K = 0; K < 3; K++) // the wall of trophies: 27 places, never one thing in another, letters on their plates
	{
		Look L = Home::New(Kind(K)).Done; Feats F; Must(P.Cups(Kind(K), L, F).Things.empty() || L.Of[size_t(Part::Lounge)] == 4, "a wall nobody chose"); for (size_t C = 0; C < ChoicesOf(Part::Lounge).size(); C++) if (std::string(ChoicesOf(Part::Lounge)[C].Id) == "trophies") L.Of[size_t(Part::Lounge)] = uint8_t(C); if (!Has(Kind(K), Part::Lounge)) continue; const auto Of = [&](const char* With) { int N = 0; for (const Thing& T : P.Cups(Kind(K), L, F).Things) N += T.Mesh.rfind(With, 0) == 0; return N; }; Must(Of("cup_plate") == 27 && Of("cup_") == 27 && Of("ink") > 300, "an empty wall", K, Of("cup_"), Of("ink"));
		for (int I = 0; I < int(Feat::Count); I++) for (int J = 0; J < 100; J++) F.Add(Feat(I), InfoOf(Feat(I)).How == Counts::Less ? 1 : 1e6, "gt3rs", 20819); Must(Of("cup_") == 54, "a full wall", K, Of("cup_")); const auto All_ = P.Cups(Kind(K), L, F).Things; for (const Thing& T : All_) Must(P.Meshes().count(T.Mesh) != 0, "a trophy that is missing: " + T.Mesh); std::vector<const Thing*> Cup; for (const Thing& T : All_) if (T.Mesh.rfind("cup_", 0) == 0 && T.Mesh != "cup_plate") Cup.push_back(&T); for (const Thing* A : Cup) for (const Thing* B : Cup) if (A < B) Must(std::hypot(std::hypot(A->At.X - B->At.X, A->At.Y - B->At.Y), A->At.Z - B->At.Z) > .55, "two trophies in one place");
		std::printf("a full wall: %zu things\n", All_.size());
	}
	int Fish = 0; double Worst = 0; for (const bool bWide : {false, true}) { Look L = Home::New(Kind::Glass).Done; for (size_t C = 0; C < ChoicesOf(Part::Feature).size(); C++) if (std::string(ChoicesOf(Part::Feature)[C].Id) == "aquarium") L.Of[size_t(Part::Feature)] = uint8_t(C); int N = 0; for (const Thing& T : P.Of(bWide ? Kind::Glass : Kind::Tower, Part::Feature, L, "").Things) if (IsFish(T.Mesh)) { Fish++; N++; Pose Was = Swims(T, N, 0); for (double C = 0; C < 60; C += .05) { const Pose Q = Swims(T, N, C); Worst = std::max(Worst, std::hypot(Q.X - T.At.X, Q.Y - T.At.Y)); Must(std::hypot(Q.X - Was.X, Q.Y - Was.Y) < .01, "a fish that jumps"); if (C > 0 && std::hypot(Q.X - Was.X, Q.Y - Was.Y) > .001) { const Vec Go{Q.X - Was.X, Q.Y - Was.Y, 0}; const Vec Nose = Q.Point({0, 1, 0}) - Vec{Q.X, Q.Y, Q.Z}; Must(Go.Unit().Dot(Nose.Unit()) > .6, "a fish swims forward", Go.Unit().Dot(Nose.Unit())); } Was = Q; } } } Must(Fish > 100 && Worst < .45, "fish", Fish, Worst);
	{ const auto T0 = std::chrono::steady_clock::now(); size_t N = 0; const Home H = Home::New(Kind::Glass); for (int I = 0; I < 50; I++) for (int Q = 0; Q < int(Part::Count); Q++) N += P.Of(Kind::Glass, Part(Q), H.Done, "x").Things.size(); std::printf("a whole house takes %.2f ms to put together, %zu things; %d fish\n", std::chrono::duration<double>(std::chrono::steady_clock::now() - T0).count() * 20, N / 50, Fish); }
	std::printf("%d checks, %d wrong\n", Checks, Wrong); return Wrong ? 1 : 0;
}
