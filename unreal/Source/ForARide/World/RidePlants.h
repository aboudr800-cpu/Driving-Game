// Where everything stands that grows or lies beside the roads: the same every time, one square of 64 m at a time, and how much of it is drawn.
// Plain C++, tested by unreal/Tests/Plants.cpp. The rules began as grove() and litter() in src/digger.js and woods() in tools/unreal/map_view.py; the target pictures in tools/unreal/target set the edge of the forest.
#pragma once
#include "World/RideMesh.h"

namespace Ride
{
	enum class Plant : uint8_t { Old, Tree, Young, Fern, Rock, Log, Stump, Grass, Shrub, Needles, Twig, Pebbles, Count }; // Old: a tall trunk, bare for its lower third. Log: a fallen trunk. Needles, Twig and Pebbles: a patch, a fallen branch and a handful of stones
	constexpr size_t PlantKinds = size_t(Plant::Count);

	// Size in metres: the height of trees and ferns, the width of rocks, stumps and patches, the length of twigs and logs. Turn is about the upright. Nx and Nz lean its upright along the ground's own (all but trees). Pick chooses a model and a shade, 0 to 1; for needles, its first part is the thick patches of RideLitter and the rest the loose ones.
	struct Standing { float X, Y, Z, Turn, Size, Nx, Nz, Pick; };
	struct CellPlants { std::array<std::vector<Standing>, PlantKinds> Of; }; // each list in an order that thins evenly when only its beginning is drawn

	enum class Country : uint8_t { Forest, Canyon, Highway };
	struct Clearing { double X, Z, Radius; bool bTrees = false; }; // kept free, for places that are built

	class RidePlants
	{
	public:
		RidePlants(const RideMap& M, const RideMesh& S, Country C, std::vector<Clearing> Kept = {}) : Map(M), Shapes(S), Land(C), Free(std::move(Kept)) {}
		void Build(int I, int J, bool bSmall, CellPlants& Out) const; // without bSmall only Old and Tree, for squares far away. Several threads may build at the same time.
		double Woods(double X, double Z) const;                       // how much of a forest this is, 0 to 1, whatever the road does

		// How much is drawn. Reach: metres beyond which nothing of a kind is. Share: how much of a square's list, by its distance; Grow: how much larger the trees that are left are drawn to fill the gaps.
		static double Reach(Plant P); static double Share(Plant P, double Distance); static double Grow(Plant P, double Distance);
		struct Character { double Open, Thick, Gully, Stony; }; // what a stretch of forest is like, each 0 to 1: a glade, young trees close together, a ferny hollow, boulders. All 0: old trees and needles
		static Character Like(double X, double Z);
		static constexpr size_t MostTrees = 40000, MostSmall = 22000, MostLitter = 18000; // on the whole screen and behind it, for an RTX 3080 at 1440p with time to spare
		struct Near { double Distance; std::array<uint32_t, PlantKinds> Count; };
		static double Choose(std::vector<Near>& Cells); // turns what stands in each square into how many of each are drawn, never more than the limits; what it returns, times a distance, goes into Grow

	private:
		struct Spot { double X, Z, Luck, Want, Room; bool bOn; };
		Spot Try(Plant P, int64_t I, int64_t J) const; // the one place in this square of the kind's own grid where it may stand
		bool Taken(Plant P, int64_t I, int64_t J, const Spot& S) const; bool OnLine(Plant Q, int64_t I, int64_t J, const Spot& S) const;
		double NeedlePick(double X, double Z, double Wide, double Luck_) const;
		bool Barred(double X, double Z, double Wide) const; double Clear(double X, double Z) const;
		const RideMap& Map; const RideMesh& Shapes; Country Land; std::vector<Clearing> Free;
	};
}
