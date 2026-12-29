// The rubber that tyres leave on asphalt: a ribbon for each wheel, as wide as the tyre, darker the harder it slides and the more weight is on it, thin at both ends, with one shoulder darker where the car leans on it. Wet roads take next to none.
// Plain C++, no Unreal; tested by unreal/Tests/Effects.cpp. The browser game's src/effects.js laid one piece a picture; here straight pieces are drawn out as long as they fit, so that the same number of them reaches ten times as far.
#pragma once
#include <array>
#include <functional>
#include <vector>
#include "Spots.h"

namespace Ride
{
	struct SkidEdge { Vec L, R; double Along = 0, Half = .13, Dark = 0, Aside = 0, Lean = 0; Vec Middle() const { return (L + R) * .5; } }; // across a ribbon. Along: metres since it began; Dark: how much rubber, 0 to 1; Aside: 1 sliding sideways, 0 rolling or spinning; Lean: -1 to 1, which shoulder is pressed harder
	struct SkidPiece { SkidEdge A, B; };
	class Skids
	{
	public:
		static constexpr int Chunk = 256, Chunks = 24, Most = Chunk * Chunks; static constexpr double Lift = .012, Longest = 1.4; // pieces, in chunks that are drawn and forgotten together; metres over the road
		struct Trail { bool bOn = false; SkidEdge Last; int Piece = -1; unsigned Nr = 0; }; using Paved = std::function<bool(double X, double Z)>; // Trail: one for each wheel, kept by whoever owns the car
		void Lay(Trail& T, const TyreSpot& S, double Wet, const Paved& IsPaved); void Step(double Dt); void Clear();
		const std::vector<SkidPiece>& Of(int C) const { return All[size_t(C)].Pieces; } double Shows(int C) const; bool Changed(int C) { const bool B = All[size_t(C)].bNew; All[size_t(C)].bNew = false; return B; } // Shows: a chunk fades slowly with the minutes, and wholly while the last one before it fills up. Changed: since it was last asked
		static double Rubber(double Slide, double Load, double Wet); double Random();
	private:
		struct Block { std::vector<SkidPiece> Pieces; double Age = 0; unsigned Nr = 0; bool bNew = false; }; void Add(Trail& T, const SkidEdge& To); std::array<Block, size_t(Chunks)> All; int Now = 0; unsigned Count = 0; uint32_t Seed = 5;
	};
}
