// Turns a RideMap into triangles, one square of 64 m at a time: asphalt with its lean and crumbling edge, painted lines, the land, bridges, rails and tunnels.
// Plain C++, tested by unreal/Tests/Mesh.cpp. Every height comes from the same map the wheels feel. Squares next to each other share their border exactly, so they can be made in any order.
#pragma once
#include "Driving/RideMap.h"

namespace Ride
{
	enum class Skin : uint8_t { Asphalt, White, Yellow, Land, Paving, Concrete, Steel, Stone, Lining, Kerb, Gravel, Count };

	// U and V are metres: across and along the road on asphalt and paint (U is 0 in the middle), otherwise over the surface. Edge is how far outside the asphalt it is, at most 60, negative inside: for gravel, dirt and moss. On painted lines it goes from -1 on one side of the line to 1 on the other.
	// Kerbs: U from 0 beside the asphalt outwards, Edge how much rubber is on it. Gravel beds: Edge is metres in from their rim. On a race track Line and Dark say where on asphalt and paint the rubber lies: metres right of the middle, plus 100 where there are two lanes that far to both sides, and how much, 0 to 1.
	struct MeshPoint { float X, Y, Z, Nx, Ny, Nz, U, V, Edge, Line = 0, Dark = 0, Way = 0; }; // Way, on the asphalt and paint of a map with several sorts of road: how far right of the middle one drives, -1 on the highway with its three lanes a side
	struct MeshPart { std::vector<MeshPoint> Points; std::vector<uint32_t> Corners; }; // three corners a triangle, counter-clockwise seen from outside in the map's right-handed world
	struct CellMesh { std::array<size_t, 2> Filled{}; /* so many of the asphalt's and the white paint's triangles, the first ones, make the corners where roads meet */ std::array<MeshPart, size_t(Skin::Count)> Parts; size_t Triangles() const { size_t N = 0; for (const MeshPart& P : Parts) N += P.Corners.size() / 3; return N; } };

	// What a place has to do with the roads on it. Outside is metres past the paved width, negative on it.
	struct Beside { double Outside = 1e9, Flat = 0, Lat = 0; int Segment = -1, Line = -1; RoadKind Kind = RoadKind::Ground; };

	class RideMesh
	{
	public:
		static constexpr double Cell = 64;
		explicit RideMesh(const RideMap& Map);
		void Build(int I, int J, CellMesh& Out) const;     // the square from I * 64, J * 64. Several threads may build at the same time.
		bool HasRoad(int I, int J) const;                  // false: land alone, so squares may be put together further off
		void Range(int& From, int& To) const;              // I and J of the whole map: From up to but not including To

		double Ground(double X, double Z) const;           // the land as it is drawn: like RideMap::Sample beside the road, just under the asphalt at its edge, and as it lies under bridges and over tunnels
		double Drawn(double X, double Z) const;            // the height of the triangles themselves, which are coarser far from the road: for what stands on them
		double ToRoad(double X, double Z, double Most) const; // metres to the closest asphalt, or to the edge of paved yards; Most when it is further
		enum class Which : uint8_t { Any, NoBridge, Bridges };
		Beside At(double X, double Z, int NotLine = -1, Which Want = Which::Any, double Level = std::numeric_limits<double>::quiet_NaN()) const; // the road whose asphalt is closest, within a few metres; with a level, only roads at about that height
		double Rim(const Pad& P, double X, double Z) const; // the same without the curve in which a road joins it
		double ToYard(double X, double Z) const;            // metres to the closest round yard
		double YardAt(double X, double Z, const Pad** Found = nullptr) const; // metres outside the closest paved yard
		double PavedAt(double X, double Z) const { return std::min(YardAt(X, Z), Map.CornerAt(X, Z).Out); } // the same with the corners where roads meet

	private:
		struct Row { double X, Y, Z, Rx, Rz, Bank, Left, Right, Along; };
		struct Maker; struct V2 { double X, Z; };
		void Side(std::vector<V2>& P, int64_t X, int64_t Z, int64_t Dx, int64_t Dz, int64_t Nx, int64_t Nz, int64_t S) const;
		std::vector<V2> Around(int64_t X, int64_t Z, int64_t S) const;
		double Paved(int Point, double Side) const;
		bool Split(int64_t X, int64_t Z, int64_t S) const; // whether a square of land is cut in four, in quarters of a metre
		Beside One(int Segment, double X, double Z) const;
		Row RowAt(int Segment, double T) const;
		bool Hole(double X, double Z) const;               // no land here: the road, or a tunnel's opening

		const RideMap& Map; std::vector<int> LineOf; std::vector<int> Segments; // segments by their first point
		std::unordered_map<int64_t, std::vector<int>> Close, Wide; // segments within reach of a square of 16 m, points within reach of one of 64 m
		std::unordered_map<int64_t, std::vector<int>> Starts;      // segments that begin in each cell
		struct Mouth { double X, Z, Dx, Dz, Y, Half; }; std::unordered_map<int64_t, std::vector<Mouth>> Mouths; // where tunnels open, and the way out
		const Mouth* MouthAt(double X, double Z, double& On) const;
		double Natural(double X, double Z, double Outside) const;
		double Broad = 0; int StripLine = -1, PitLine = -1; // which roads are the drag strip and the pit lane, where there is a race track
	};
}
