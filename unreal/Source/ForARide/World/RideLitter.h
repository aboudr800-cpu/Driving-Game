// Makes the small things that lie beside the road, every one a real shape: needle patches, twigs and handfuls of pebbles, for the places RidePlants gives them.
// Plain C++, tested by unreal/Tests/Litter.cpp. The same number always gives the same shape. Metres, y up, the ground at 0.
#pragma once
#include <cstdint>
#include <vector>
#include "Driving/RideMath.h"

namespace Ride
{
	struct LitterPoint { float X, Y, Z, Nx, Ny, Nz, U, V, R, G, B; }; // R, G, B: its own colour, linear light, before the material adds grain and damp
	struct LitterMesh { std::vector<LitterPoint> Points; std::vector<uint32_t> Corners; std::vector<uint32_t> Pieces; }; // triangles as in CellMesh; Pieces: the first point of each needle, flake, stick or stone

	constexpr int ThickPatches = 7, StrayPatches = 3, NeedlePatches = ThickPatches + StrayPatches, TwigShapes = 8, PebbleShapes = 6;
	LitterMesh MakeNeedles(int Nr);  // a patch 1 m wide; the first ThickPatches are the carpet, the others the loose ones that stray to the white line. Leaves are single sheets: their material has to be two-sided
	LitterMesh MakeTwig(int Nr);     // a fallen stick 1 m long
	LitterMesh MakePebbles(int Nr);  // a handful of stones, 1 m wide: it is drawn at a fifth to two fifths of that
}
