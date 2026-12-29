// How a police car flashes: four patterns that follow one another on its bar, module by module, and how bright each side of it is for the road, the trees and the paint around. The browser game's src/police/lightbar.js.
// Plain C++, no Unreal; held against the browser's by tools/unreal/match_police_lights.mjs.
#pragma once
#include <array>
#include <vector>
#include "PoliceCars.h"

namespace Ride
{
	struct Led { double X, Y, Z, Nx, Nz, Px; int K; bool bFront; double W, H; }; // from the ground midway between the axles, x right, y up, z back; the way it shines; its place along the bar from -1 to 1 and its number in the row; how large, 1 is .094 by .046 m
	const std::vector<Led>& LedsOf(PoliceKind K);
	struct Flash { double Level = 0; bool bWhite = false; }; Flash FlashOf(double T, double X, int K, bool bFront); // of the module at X, 0 to 1
	// One car's lights through time.
	struct LightBar
	{
		std::array<double, 2> Wash{}; std::vector<Flash> Now; // Wash: what the red (0) and the blue half do to everything around: it swells and fades instead of flickering
		void Step(PoliceKind K, double T, double Dt, bool bOn); static int Headlight(double T) { return int(T / .21) % 2; } // which headlight is lit, as they take turns
	};
}
