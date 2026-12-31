#pragma once
#include <algorithm>
#include <cstddef>
#include <vector>

// Which lamps of the casino burn, and which of them throw shadows. The room has 154. All that can be seen burn, but those nobody sees do not; and a shadow is worked out anew with every picture as long as somebody moves in it, so only the few that matter most where one stands throw one.
namespace Ride::Casino
{
	struct Lamp_ { double X = 0, Y = 0, Z = 0, Power = 0, Reach = 0; bool bIn = true; /* inside the hall */ bool bFront = false; /* one of the spots along the outer wall */ bool bCan = false; /* made to throw a shadow */ };
	struct Burns_ { std::vector<bool> On, Shade; }; // carried from one time to the next, so that none flickers

	// X, Y, Z: the eye, in the house's measure. bIn: it is in the hall. Far: metres from the house. DoorsZ: where the hall ends. Most: how many shadows.
	inline void Burn(const std::vector<Lamp_>& All, double X, double Y, double Z, bool bIn, double Far, double DoorsZ, int Most, Burns_& Is)
	{
		Is.On.resize(All.size(), true); Is.Shade.resize(All.size(), false); struct By { double Much; size_t K; }; std::vector<By> Best;
		for (size_t K = 0; K < All.size(); K++)
		{
			const Lamp_& L = All[K]; const double Edge = Is.On[K] ? 3 : 0; // what burns keeps on a little longer
			Is.On[K] = L.bFront ? !bIn : !L.bIn || bIn || (Z > DoorsZ - 1 && Far < 45 + Edge); // the hall is only seen from in front, through its glass doors
			if (!L.bCan) continue; const double D = (L.X - X) * (L.X - X) + (L.Y - Y) * (L.Y - Y) + (L.Z - Z) * (L.Z - Z); if (Is.On[K] && D < (Is.Shade[K] ? 27 * 27 : 24 * 24)) Best.push_back({L.Power / (4 + D) * (Is.Shade[K] ? 1.35 : 1), K});
		}
		std::sort(Best.begin(), Best.end(), [](const By& A, const By& B) { return A.Much > B.Much || (A.Much == B.Much && A.K < B.K); }); std::fill(Is.Shade.begin(), Is.Shade.end(), false); for (size_t I = 0; I < Best.size() && int(I) < Most; I++) Is.Shade[Best[I].K] = true;
	}
}
