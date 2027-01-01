// A whole map to drive on: the canyon, the forest or the highway. Reads the files tools/unreal writes (see ride_map.mjs for what is in them).
// The road itself is worked out exactly, never from a mesh, so it is as smooth as the driving model expects. Several cars may ask at the same time.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <unordered_map>
#include "Circuit.h"
#include "Lands.h"
#include "RideGround.h"

namespace Ride
{
	enum class RoadKind : uint8_t { Ground, Tunnel, Bridge };

	struct RoadPoint { float X, Y, Z, Dx, Dz, Bank, Half, Left, Right; RoadKind Kind; uint8_t GuardLeft, GuardRight, bOpen; }; // open: the barrier in the middle has a gap from here to the next point
	struct RoadLine { int From, Count; bool bLoop; float Gap; std::array<float, 4> Lanes; bool bDivided = false, bOneWay = false, bQuiet = false; }; // lanes: from the centre line to the middle of each, the inner one first, 0 for none. Divided: with a barrier down its middle; one-way: along its points, as a ramp; quiet: closed to traffic and patrols, as a race track
	// A round yard and the road that runs into it meet in a curve, as real ones do. Metres outside both together, from the metres outside each.
	constexpr double Flare = 7; inline double Joined(double Yard, double Road) { const double H = Flare - (Yard > Road ? Yard - Road : Road - Yard), Least = Yard < Road ? Yard : Road; return H > 0 ? Least - H * H / (4 * Flare) : Least; }
	struct Pad { double X, Z, Dx, Dz, Height, Along, Deep, Side; bool bRound; }; // a round one has round ends: Deep to every side of a line along the road
	inline double YardLevel(double Yard, double Road, double Pad, double Flat) { return Mix(Flat, Pad, Smooth(0, Flare, Road) * Smooth(Flare, 0, Yard)); } // a yard's paving leaves a sloping road at the road's own height

	// Where a town stands: squares of so many metres, 1 where its streets and houses are. Nothing wild grows there, but for a strip along the road.
	struct TownGround { double X = 0, Z = 0, Cell = 46; int Wide = 0; std::vector<uint8_t> On; uint8_t Of(double Px, double Pz) const { const double I = std::floor((Px - X) / Cell), J = std::floor((Pz - Z) / Cell); if (!Wide || I < 0 || J < 0 || I >= Wide) return 0; const size_t K = size_t(J) * size_t(Wide) + size_t(I); return K < On.size() ? On[K] : uint8_t(0); }
		bool At(double Px, double Pz) const { return Of(Px, Pz) != 0; }
		// How high the paving stands over the land: 0 on a street, a kerb's height beside it. A square with 2 has a street down its middle, one with 4 a street across it.
		double Kerb(double Px, double Pz) const { const uint8_t K = Of(Px, Pz); if (!K) return 0; const auto Off = [this](double P, double From) { const double U = (P - From) / Cell; return std::abs(U - std::floor(U) - .5) * Cell; }; double Out = 9; if (K & 2) Out = std::min(Out, Off(Px, X) - Street); if (K & 4) Out = std::min(Out, Off(Pz, Z) - Street); return .15 * std::clamp(Out / .12, 0.0, 1.0); }
		bool Any(double X0, double Z0, double X1, double Z1) const { if (!Wide) return false; for (double A = X0; A <= X1 + Cell / 2; A += Cell / 2) for (double B = Z0; B <= Z1 + Cell / 2; B += Cell / 2) if (At(std::min(A, X1), std::min(B, Z1))) return true; return false; }
		static constexpr double Street = 6; // half its width
	};

	// What was built beside the road since the map was made (Homes/Place: drives, garages, the car elevators): paved ground of its own height, and walls. It outlives the map or takes itself off.
	// Where a road ends on another, or a ramp leaves the highway: paving fills the corner between the two in a curve. Most: how far along each of them it reaches.
	struct Fillet { int Main = 0, Side = 0, MainFrom = 0, MainMany = 0, SideFrom = 0, SideMany = 0; double Most = 12; bool bRamp = false; int Hand = 0; }; // Hand: on which side of the main road the other one lies, 1 is right
	struct CornerSpot { double Out = 1e9, Flat = 0, Fill = 0; int Main = -1; double Lat = 0, Along = 0; bool bRamp = false; }; // Out: metres outside the paving, negative on it, only right where there is a corner; Fill: how much of it there is here, in metres; Lat and Along: the place on the road that runs through
	struct BuiltHere { virtual ~BuiltHere() = default; virtual bool Level(double X, double Z, double& Height) const = 0; virtual void Walls(double X, double Z, double Reach, std::vector<Solid>& Out) const = 0; };

	class RideMap : public Ground
	{
	public:
		bool Read(const uint8_t* Bytes, size_t Size); // false when it is not such a file, or a piece of it is missing
		void SetSlick(double S) { Wetness = S; }
		void SetBuilt(const BuiltHere* B) { Added = B; }
		void SetHome(int PointIndex) { Home = PointIndex; }

		Surface Sample(double X, double Z, double Y = Anywhere) const override;
		Vec Normal(double X, double Z, double Y = Anywhere) const override;
		double Slick() const override { return Wetness; }
		RoadSpot Road(double X, double Z, double Y = Anywhere) const override;
		std::optional<int> Side(double X, double Z, double Y = Anywhere) const override; // 0 where the middle is open
		bool Clear(const RoadSpot& On, double Out, double Reach) const override;
		Barrier RailAt(double X, double Z, std::optional<int> Side, double Y = Anywhere) const override;
		std::optional<Post> Stub(double X, double Z, double Y = Anywhere) const override;
		bool Solids(double X, double Z, double Reach, std::vector<Solid>& Out, double Y = Anywhere) const override; bool OwnSolids(double X, double Z, double Reach, std::vector<Solid>& Out, double Y = Anywhere) const; // OwnSolids: without what was built since, whose walls people meet storey by storey
		Place Spawn() const override { return OnRoad(Home, 1); }
		Place Spawn(const RoadSpot& At) const override { return At.Index < 0 ? Spawn() : OnRoad(At.Index, At.Lat < 0 ? -2 : 2); }
		Place OnRoad(int Point, int Lane) const; // 1 is the lane next to the middle, 2 the one outside it if there is one; below 0 drives the other way

		double Land(double X, double Z) const;   // the ground with the roads cut into it
		int StepAlong(int Point, int By) const;
		const std::vector<RoadPoint>& Points() const { return Pts; }
		const std::vector<RoadLine>& Lines() const { return Roads; }
		const std::vector<Pad>& Pads() const { return Yards; }
		double Yard(const Pad& P, double X, double Z) const; // metres outside its paving, negative inside
		double Size() const { return Wide; }
		const TownGround& Town() const { return Streets; }
		bool ReadLands(const uint8_t* Bytes, size_t Size) { return Where.Read(Bytes, Size); } const Lands& Regions() const { return Where; } // which country is where, on the big map only
		// What the map screen calls things, on the big map only, whose list tools/world/regions.py writes (<map>.names): a road by its line, everything else by where it is.
		struct Name { std::string Kind, Is; double X = 0, Z = 0; int Line = -1; }; void ReadNames(const std::string& Text); const std::vector<Name>& Called() const { return Said; }
		// A place to race, where the map has one (tools/unreal/race_park.py): the middle of the drag strip's start line, and the road point where a lap of the circuit begins, -1 without one.
		const std::optional<Place>& DragLine() const { return Strip; } int LapLine() const { return Lap; } Place LaneOf(int Nr) const { Place P = Strip.value_or(Place()); const double Out = Nr ? 4.6 : -4.6; P.X += std::cos(P.Yaw) * Out; P.Z -= std::sin(P.Yaw) * Out; return P; } // LaneOf: 0 on the left, 1 on the right
		double Sticky(double X, double Z) const override;
		// The circuit's own things: nothing on a map without one. Lay gives how much kerb (0 to 1) and gravel there is under a place beside the circuit, which must come from Road().
		struct Laid { double Kerb = 0, Bed = 0, Along = 0; }; Laid Lay(const RoadSpot& Q) const; const TrackSpot* TrackAt(int Point) const { const int I = Lap < 0 ? -1 : Point - Roads[Of[size_t(Lap)]].From; return I < 0 || size_t(I) >= Track.size() ? nullptr : &Track[size_t(I)]; }
		CornerSpot CornerAt(double X, double Z) const; double HaltAt(int Line, bool bEnd) const { return size_t(Line) < Halts.size() ? double(Halts[size_t(Line)][bEnd]) : 0; } // HaltAt: how far before a road's first or last point its stop line lies, 0 without one
		double Divide() const { return bMixed ? 0 : Middle; } // half the width of the barrier in the middle, 0 without one or where only some of the roads have one
		double DivideAt(int Point) const { return Point >= 0 && Roads[Of[size_t(Point)]].bDivided ? Middle : 0; } bool Mixed() const { return bMixed; } int LineOf(int Point) const { return int(Of[size_t(Point)]); } // a mixed map: a highway, ramps and small roads together
		static bool Stands(uint8_t Guard) { return Guard >= 1 && Guard <= 5; } // a rail or a wall, not an open edge

	private:
		std::vector<Name> Said; Lands Where; template <class F> void EachThing(double X, double Z, double Far, F&& Do) const;
		void Fit(double X, double Z, int Nearest, RoadSpot& Out) const; std::optional<RoadSpot> OnBridge(const std::vector<int>& List, double X, double Z, double Y) const;
		const Pad* PadNear(double X, double Z) const; void FindCorners();

		std::vector<RoadPoint> Pts; std::vector<RoadLine> Roads; std::vector<uint16_t> Of; std::vector<Solid> Things; std::vector<Pad> Yards; TownGround Streets; std::unordered_map<int64_t, std::vector<int>> Walls; // which things stand in each square of 64 m
		std::vector<uint16_t> Coarse, Fine; std::vector<float> TileLow; std::unordered_map<int64_t, int> Tiles; std::unordered_map<int64_t, std::vector<int>> Near;
		double Wide = 0, Low = 0, Rise = 0, TileSize = 64, Middle = 0, Wetness = 1; std::vector<TrackSpot> Track; int CoarseN = 0, Squares = 64, Home = 0, Lap = -1; bool bMixed = false; std::unordered_map<int64_t, bool> Bridged; /* squares where one road crosses another on a bridge */ std::optional<Place> Strip; std::vector<Fillet> Corners; std::unordered_map<int64_t, std::vector<int>> CornersIn; std::vector<std::array<float, 2>> Halts; const BuiltHere* Added = nullptr;
	};
}
