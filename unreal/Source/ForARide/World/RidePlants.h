// Where everything stands that grows or lies beside the roads: the same every time, one square of 64 m at a time, and how much of it is drawn.
// Plain C++, tested by unreal/Tests/Plants.cpp. The rules began as grove() and litter() in src/digger.js and woods() in tools/unreal/map_view.py; the target pictures in tools/unreal/target set the edge of the forest.
#pragma once
#include "World/RideMesh.h"

namespace Ride
{
	enum class Plant : uint8_t { Old, Tree, Young, Fern, Rock, Log, Stump, Grass, Shrub, Needles, Twig, Pebbles, Count }; // Old: a tall trunk, bare for its lower third. Log: a fallen trunk. Needles, Twig and Pebbles: a patch, a fallen branch and a handful of stones
	constexpr size_t PlantKinds = size_t(Plant::Count);

	// Size in metres: the height of trees and ferns, the width of rocks, stumps and patches, the length of twigs and logs. Turn is about the upright. Nx and Nz lean its upright along the ground's own (all but trees). Pick chooses a model and a shade, 0 to 1; for needles, its first part is the thick patches of RideLitter and the rest the loose ones. On the big map it is 1 to 2 for what grows in the canyon.
	struct Standing { float X, Y, Z, Turn, Size, Nx, Nz, Pick; };
	struct CellPlants { std::array<std::vector<Standing>, PlantKinds> Of; std::array<uint32_t, PlantKinds> Kept{}; }; // Kept: so many at the beginning are seen from afar and always stand there, see Stay; each list in an order that thins evenly when only its beginning is drawn

	enum class Country : uint8_t { Forest, Canyon, Highway, World }; // World: the big map, where every place has its own of the first three (Driving/Lands.h)
	inline Country CountryOf(const std::string& Map) { return Map == "forest" ? Country::Forest : Map == "canyon" ? Country::Canyon : Map == "world" ? Country::World : Country::Highway; }
	struct Clearing { double X, Z, Radius; bool bTrees = false; }; // kept free, for places that are built

	struct Plot { double X, Z, Yaw, Round = 0; std::array<double, 4> Lot{}; std::vector<std::array<double, 4>> Built; }; // a player's house: in its own measure x0, x1, z0, z1 of the lot, where only needles lie, and of rooms, floors and drives, where nothing grows at all; Round: as far as the lot reaches

	class RidePlants
	{
	public:
		RidePlants(const RideMap& M, const RideMesh& S, Country C, std::vector<Clearing> Kept = {}) : Map(M), Shapes(S), Land(C), Free(std::move(Kept)) {} void Keep(std::vector<Plot> Houses) { Plots = std::move(Houses); } // before the first Build
		void Build(int I, int J, bool bSmall, CellPlants& Out) const; // without bSmall only Old and Tree, for squares far away. Several threads may build at the same time.
		bool Mixed() const { return Land == Country::World; } double Dry(double X, double Z) const { return Mixed() ? Map.Regions().Dry(X, Z) : 0; }
		Country Here(double X, double Z) const;                       // the country of a place; where two meet they reach into each other
		double Woods(double X, double Z) const;                       // how much of a forest this is, 0 to 1, whatever the road does

		// How much is drawn. Reach: metres beyond which nothing of a kind is. Share: how much of a square's list, by its distance; Grow: how much larger the trees that are left are drawn to fill the gaps.
		static double Reach(Plant P); static double Share(Plant P, double Distance); static double Grow(Plant P, double Distance);
		struct Character { double Open, Thick, Gully, Stony; }; // what a stretch of forest is like, each 0 to 1: a glade, young trees close together, a ferny hollow, boulders. All 0: old trees and needles
		static Character Like(double X, double Z);
		static constexpr size_t MostTrees = 40000, MostSmall = 22000, MostLitter = 18000; // on the whole screen and behind it, for an RTX 3080 at 1440p with time to spare
		double Stay() const { return Land == Country::Canyon ? 3000 : Land == Country::Highway || Land == Country::World ? 2800 : 2200; } static double Stays(double Distance, double Stay); // Trees nobody can hide stand there all the way out to Stay metres and grow over its last 400, where they are a few dots high: all of the canyon's, and elsewhere those along a road or alone in a field. Only woods are thinned, behind their own first rows
		struct Near { double Distance; std::array<uint32_t, PlantKinds> Count; };
		static size_t Group(size_t Kind) { return Kind < size_t(Plant::Young) ? 0 : Kind < size_t(Plant::Needles) ? 1 : 2; }
		static std::array<double, 3> Tight(const std::vector<Near>& Cells, std::array<double, 3> Last, double Trees = double(MostTrees)); double Room() const { return Land == Country::Forest ? 55000 : 75000; } // how much further away than it is everything of a group counts, so that no more than the limits is drawn; stays what it was as long as it does
		static double Drawn(Plant P, double Distance); // the share that stands there at all, those that are still growing too
		static double Stands(uint32_t N, uint32_t Count, double Luck, double Share); // how big the N-th of a square's plants is where Share of them is wanted: 0 not there, 1 whole. It hangs on nothing else, so nothing comes, goes or jumps because of its neighbours, and each grows slowly on the way there

	private:
		struct Spot { double X, Z, Luck, Want, Room; bool bOn; };
		Spot Try(Plant P, int64_t I, int64_t J) const; // the one place in this square of the kind's own grid where it may stand
		bool Taken(Plant P, int64_t I, int64_t J, const Spot& S) const; bool OnLine(Plant Q, int64_t I, int64_t J, const Spot& S) const;
		double NeedlePick(double X, double Z, double Wide, double Luck_) const;
		double WoodsOf(Country C, double X, double Z, double H, double Gx, double Gz) const; bool Barred(double X, double Z, double Wide) const; double Clear(double X, double Z) const;
		const RideMap& Map; const RideMesh& Shapes; Country Land; std::vector<Clearing> Free; std::vector<Plot> Plots;
	};
}
