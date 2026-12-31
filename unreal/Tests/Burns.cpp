// python3 -c "import json; [print(*l['at'], l['power'], l['far'], int(l['out']), int(l['kind'] == 'spot'), int(l['shadow'])) for l in json.load(open('unreal/Import/Casino/casino_parts.json'))['lamps']]" > lamps.txt
// g++ -std=c++20 -O2 -Iunreal/Source/ForARide unreal/Tests/Burns.cpp -o burns && ./burns lamps.txt
// The casino's lamps: a walk through the whole hall and past it outside. Never more shadows than allowed, no lamp dark that can be seen, none that flickers.
#include <cmath>
#include <cstdio>
#include <fstream>
#include "Casino/Burns.h"
using namespace Ride::Casino;

static int Checks = 0, Wrong = 0; static void Must(bool bGood, const char* What, double Is = 0) { Checks++; if (!bGood && Wrong++ < 24) std::printf("  WRONG %s: %g\n", What, Is); }
int main(int Many, char** Of)
{
	std::vector<Lamp_> All; std::ifstream In(Many > 1 ? Of[1] : "lamps.txt"); double Power, Far; int bOut, bSpot, bCan; for (Lamp_ L; In >> L.X >> L.Y >> L.Z >> Power >> Far >> bOut >> bSpot >> bCan;) { L.Power = Power; L.Reach = Far; L.bIn = !bOut; L.bFront = bOut && bSpot; L.bCan = bCan; All.push_back(L); } Must(All.size() > 100, "lamps", double(All.size()));
	const double Doors = 10.4; for (const int Most : {0, 3, 5, 99})
	{
		Burns_ Is; std::vector<bool> Was, On; int Turns = 0, Steps = 0, Shades = 0, Burning = 0; std::vector<int> Last(All.size(), -999); int Flickers = 0;
		for (double Way = 0; Way < 400; Way += .3, Steps++) // 1.5 m a second, five times a second
		{
			const double X = 13 * std::sin(Way * .11), Z = Way < 300 ? -3 + 12.5 * std::sin(Way * .07) : 11 + (Way - 300) * .9; const bool bIn = Z < Doors; Burn(All, X, 1.7, Z, bIn, bIn ? 0 : Z - Doors, Doors, Most, Is);
			int N = 0; for (size_t K = 0; K < All.size(); K++) { N += Is.Shade[K]; Must(!Is.Shade[K] || (All[K].bCan && Is.On[K]), "a shadow from a lamp that has none", double(K)); if (All[K].bIn && (bIn || Z - Doors < 45)) Must(Is.On[K], "a lamp in the hall is dark", double(K)); if (All[K].bFront) Must(Is.On[K] == !bIn, "the front", Z); Burning += Is.On[K]; if (!Was.empty() && Was[K] != Is.Shade[K]) { Turns++; Flickers += Steps - Last[K] < 5; Last[K] = Steps; } }
			Must(N <= Most, "too many shadows", N); Shades += N; Was = Is.Shade; On = Is.On;
		}
		Must(Flickers == 0, "a shadow that comes and goes within a second", Flickers); std::printf("  at most %2d shadows: %.1f of them, %.0f of %zu lamps burn, a change every %.1f s\n", Most, double(Shades) / Steps, double(Burning) / Steps, All.size(), Turns ? Steps * .2 / Turns : 0.);
	}
	Burns_ Is; Burn(All, 0, 1.7, -40, false, 24, Doors, 5, Is); for (size_t K = 0; K < All.size(); K++) if (All[K].bIn) Must(!Is.On[K], "seen through the back wall", double(K)); std::printf("%d checks, %d wrong\n", Checks, Wrong); return Wrong != 0;
}
