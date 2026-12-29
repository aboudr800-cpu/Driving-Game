// The cabins of all nine cars outside Unreal: can every button be found from the seat, does the light come on, do the mirrors show the road behind; and pictures of their dials.
//   g++ -std=c++20 -O2 -Iunreal/Source/ForARide unreal/Tests/Inside.cpp unreal/Source/ForARide/Cabin/*.cpp unreal/Source/ForARide/UI/Sheet.cpp unreal/Source/ForARide/Sound/Jukebox.cpp -o inside && ./inside <folder for the pictures>
#include <chrono>
#include <cstdio>
#include "Cabin/Cabin.h"
#include "Cabin/Dials.h"
#include "../../Tests/Raster.h"
using namespace Ride;
static int Wrong = 0, Checks = 0; static void Must(bool B, const std::string& What, double V = 0) { Checks++; if (!B && ++Wrong < 30) std::printf("  WRONG %s: %g\n", What.c_str(), V); }
int main(int N, char** V)
{
	size_t Most = 0; double Cost = 0; int Drawn = 0;
	for (const char* const Car : {"m4", "svj", "trackhawk", "mclaren", "gt2rs", "nismo", "rx7", "nascar", "gtd"})
	{
		const std::string Id = Car; const CabinPlaces* const P = PlacesOf(Id); Must(P != nullptr, Id); if (!P) continue; CabinHand H; H.Fit(P); CabinState L; CabinLook K = CabinOf(Id); L.Take(Id, K);
		for (size_t I = 0; I < P->Keys.size(); I++) { const Vec Way = (P->Keys[I].At - P->Eye).Unit(); const int F = H.Find(P->Eye, Way, .015); const bool bTurned = P->Keys[I].N.Dot(Way) > -.05; if (F != int(I)) std::printf("  %s: %s is %s\n", Car, P->Keys[I].Do, F < 0 ? bTurned ? "turned away from the eye" : "not found" : (std::string("behind ") + P->Keys[size_t(F)].Do).c_str()); Must(F == int(I) || bTurned, Id + " " + P->Keys[I].Do, F); Must(KeyName(Id, P->Keys[I].Do) != P->Keys[I].Do, "a name"); }
		double Sx, Sy; const Vec Mid = P->Screen + P->Across * .5 + P->Up * .5; Must(OnScreen(*P, P->Eye, (Mid - P->Eye).Unit(), Sx, Sy) && std::abs(Sx - .5) < 1e-6 && std::abs(Sy - .5) < 1e-6, Id + " screen", Sx); Must(P->Across.Cross(P->Up).Dot(P->Eye - Mid) > 0, Id + "'s screen faces the driver"); Must(P->Across.Length() > .1 && P->Across.Length() < .45 && P->Up.Length() > .05 && P->Up.Length() < .4, Id + " size of the screen", P->Up.Length());
		for (int M = 0; M < 3; M++) if (P->Mirrors[size_t(M)].Size.Length() > 0) { const MirrorSet Q = SetMirror(*P, M, P->Eye); const Vec In = (P->Mirrors[size_t(M)].At - P->Eye).Unit(), Out = In - Q.N * (2 * In.Dot(Q.N)); Must(Out.Z > .95, Id + " mirror", Out.Z); }
		CabinGlow G; G.Fit(P); for (int T = 0; T < 600; T++) { H.Over = T % 90 < 45 ? 0 : -1; if (T == 100) H.Press(0); if (T == 104) H.Release(); if (T == 200) L.Next(Lit::Dome); if (T == 300) L.Set(Lit::Mode, 2); G.Step(1 / 60., L, 0, .5, .8); H.Step(1 / 60., L, .8, T / 60.); if (T == 250 && L.Has(Lit::Dome)) Must(G.Lamps[0] > .9, Id + " dome light", G.Lamps[0]); for (const auto& Q : G.Strips) Must(std::isfinite(Q.Throw) && Q.Throw >= 0 && Q.Throw < 6 && Q.Tube < 2, Id + " strips", Q.Throw); } double Bright = 0; for (const auto& Q : G.Strips) Bright += Q.Throw; Must((Bright > 0) == K.bLeds, Id + " glows", Bright);
		Dials D; DialNow Now; Now.Rpm = 5200; Now.Redline = Id == "nismo" ? 9000 : Id == "nascar" ? 7600 : 7000; Now.Mph = 87; Now.Throttle = .8; Now.Gear = "3"; for (int T = 0; T < 60; T++) D.Step(Id, Now, .016); Must(!D.Step(Id, Now, 0), Id + " steady dials are not painted again"); Sheet S; const auto T0 = std::chrono::steady_clock::now(); D.Paint(S, Id, 1, Dials::Live_); S.Finish(); Cost += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - T0).count(); Drawn++; Most = std::max(Most, S.Index.size() / 3); if (N > 1) for (const bool bNight : {false, true}) // as the material puts them together: the print or its glow, the needles with their shadows, whatever changes on top
		{
			Sheet F; D.Paint(F, Id, 1, bNight ? Dials::Lit_ : Dials::Face_); if (Dials::Printed(Id)) { for (const Pointer& Nd : D.Needles) if (Nd.Tip > 0) for (int Pass = bNight ? 1 : 0; Pass < 2; Pass++) { const double Ox = Pass ? 0 : Nd.Tip * .03, Oy = Pass ? 0 : Nd.Tip * .055, C = std::cos(Nd.Angle), Sn = std::sin(Nd.Angle); const auto At = [&](double Along, double Aside) { return Spot2{Nd.X + Ox + C * Along - Sn * Aside, Nd.Y + Oy + Sn * Along + C * Aside}; }; const Ink I = Pass ? Ink{(Nd.Color >> 16 & 255) / 255., (Nd.Color >> 8 & 255) / 255., (Nd.Color & 255) / 255., 1} : Ink{0, 0, 0, .4}; F.Fill({At(-Nd.Tail, Nd.Wide * .7), At(Nd.Tip, Nd.Wide * .22), At(Nd.Tip, -Nd.Wide * .22), At(-Nd.Tail, -Nd.Wide * .7)}, I); F.Band({Nd.X + Ox, Nd.Y + Oy}, 0, 360, 0, Nd.Hub, Pass ? Ink{.05, .05, .055, 1} : Ink{0, 0, 0, .4}); } Sheet Q; D.Paint(Q, Id, 1, Dials::Live_); const auto Base = uint32_t(F.Corners.size()); F.Corners.insert(F.Corners.end(), Q.Corners.begin(), Q.Corners.end()); size_t Skip = 6 + 4 * 6; for (size_t I = Skip; I < Q.Index.size(); I++) F.Index.push_back(Q.Index[I] + Base); } else if (!bNight) D.Paint(F, Id, 1, Dials::Live_); else continue; F.Finish(); Save(F, std::string(V[1]) + "/dials_" + Id + (bNight ? "_night" : "") + ".ppm");
		}
	}
	PaddlePair Q; double Far = 0; for (int T = 0; T < 60; T++) { Q.Step(1 / 60., T < 5 ? 2 : 3, false, 0); Far = std::max(Far, Q.Pull[0]); } Must(Far > .8 && Q.Pull[0] < .05 && Q.bClicked, "a paddle is pulled", Far);
	std::printf("dials: at most %zu triangles, %.2f ms; %d checks, %d wrong\n", Most, Cost / Drawn, Checks, Wrong); return Wrong ? 1 : 0;
}
