// The doors by themselves: `doors play` reads "car dt" and then lines "want [n]" and answers where a door is, for tools/unreal/match_doors.mjs; without it, the handles and what is sent to friends.
#include <cstdio>
#include <iostream>
#include <string>
#include "Foot/Doors.h"
using namespace Ride;
int main(int Count, char**)
{
	if (Count > 1)
	{
		std::string Car; double Dt; int N; std::cin >> Car >> Dt >> N; const CarDoors* D = DoorsOf(Car); if (!D) return 2; DoorState S; std::vector<DoorSound> H;
		for (int I = 0; I < N; I++) { int Want; std::cin >> Want; if (bool(Want) != S.bWant) { S.bWant = Want; S.T = 0; } H.clear(); S = Moved(S, Dt, D->Time, &H); std::string Say; for (const DoorSound W : H) Say += "?lstd?"[int(W)]; const Vec A = Carried(D->Leaf[0], S.At, D->Leaf[0].Lever), B = Carried(D->Leaf[1], S.At, {0, 0, 1}, true); std::printf("%.17g %.17g %.17g %.17g %.17g %.17g %.17g %s\n", S.At, S.V, A.X, A.Y, A.Z, B.X, D->Leaf[1].bStrap ? StrapAngle(D->Leaf[1], S.At) : 0, Say.empty() ? "-" : Say.c_str()); }
		return 0;
	}
	int Bad = 0; const auto Must = [&Bad](bool bOk, const char* What, double A = 0) { if (!bOk) { Bad++; std::printf("  WRONG %s: %.3f\n", What, A); } };
	for (const char* Car : {"gt2rs", "svj", "mclaren_updraft", "gtd", "huracan"})
	{
		Doors D(DoorsOf(Car)), Far(DoorsOf(Car)); std::string Said; double Was = 0, Free = 0, Kick = 0, WasPull = 0, Late = 0; D.Open(0, false); for (int K = 0; K < 960; K++) { D.Step(1. / 240, 0); if (K % 16 == 0) Far.Unpack(D.Pack()); Far.Step(1. / 240, 0); Kick = std::max(Kick, std::abs(D.At(0) - Was)); if (D.At(0) > 0 && Free == 0) Free = K / 240.; Must(D.Pulled(0, true) == 0, "the inside handle stays"); Must(std::abs(D.Pulled(0, false) - WasPull) < .09, "the handle jumps", D.Pulled(0, false) - WasPull); WasPull = D.Pulled(0, false); Was = D.At(0); Late = std::max(Late, std::abs(D.At(0) - Far.At(0))); }
		for (const auto& [W, Side] : D.Heard) { Said += "hlstdr"[int(W)]; Must(Side == 0, "the wrong door"); } Must(Said == "hlsrt" || Said == "hlstr", Said.c_str()); Must(D.At(0) == 1 && D.At(1) == 0, "open", D.At(0)); Must(Free > .17 && Free < .5, "how soon it comes free", Free); Must(Late < .15, "a friend sees it late", Late);
		D.Heard.clear(); for (int K = 0; K < 960; K++) D.Step(1. / 240, K > 5 ? 3 : 0); Must(D.At(0) == 0 && !D.Wanted(0), "driving off shuts it"); Must(D.Heard.size() == 1 && D.Heard[0].first == DoorSound::Thud, "it falls shut"); D.Open(1, true, .5); for (int K = 0; K < 960; K++) D.Step(1. / 240, 0); Must(std::abs(D.At(1) - .5) < 1e-6, "no further than there is room", D.At(1)); std::printf("%s free after %.2f s; ", Car, Free);
	}
	Must(!DoorsOf("nascar"), "a stock car has none"); std::printf("%d wrong\n", Bad); return Bad ? 1 : 0;
}
