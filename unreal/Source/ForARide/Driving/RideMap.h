// A whole map to drive on: the canyon, the forest or the highway. Reads the files tools/unreal writes (see ride_map.mjs for what is in them).
// The road itself is worked out exactly, never from a mesh, so it is as smooth as the driving model expects. Several cars may ask at the same time.
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <unordered_map>
#include "RideGround.h"

namespace Ride
{
	enum class RoadKind : uint8_t { Ground, Tunnel, Bridge };

	struct RoadPoint { float X, Y, Z, Dx, Dz, Bank, Half, Left, Right; RoadKind Kind; uint8_t GuardLeft, GuardRight, bOpen; }; // open: the barrier in the middle has a gap from here to the next point
	struct RoadLine { int From, Count; bool bLoop; float Gap; std::array<float, 4> Lanes; }; // lanes: from the centre line to the middle of each, the inner one first, 0 for none
	// A round yard and the road that runs into it meet in a curve, as real ones do. Metres outside both together, from the metres outside each.
	constexpr double Flare = 7; inline double Joined(double Yard, double Road) { const double H = Flare - (Yard > Road ? Yard - Road : Road - Yard), Least = Yard < Road ? Yard : Road; return H > 0 ? Least - H * H / (4 * Flare) : Least; }
	struct Pad { double X, Z, Dx, Dz, Height, Along, Deep, Side; bool bRound; }; // a round one has round ends: Deep to every side of a line along the road
	inline double YardLevel(double Yard, double Road, double Pad, double Flat) { return Mix(Flat, Pad, Smooth(0, Flare, Road) * Smooth(Flare, 0, Yard)); } // a yard's paving leaves a sloping road at the road's own height

	class RideMap : public Ground
	{
	public:
		bool Read(const uint8_t* Bytes, size_t Size); // false when it is not such a file, or a piece of it is missing
		void SetSlick(double S) { Wetness = S; }
		void SetHome(int PointIndex) { Home = PointIndex; }

		Surface Sample(double X, double Z) const override;
		Vec Normal(double X, double Z) const override;
		double Slick() const override { return Wetness; }
		RoadSpot Road(double X, double Z) const override;
		std::optional<int> Side(double X, double Z) const override; // 0 where the middle is open
		bool Clear(const RoadSpot& On, double Out, double Reach) const override;
		Barrier RailAt(double X, double Z, std::optional<int> Side) const override;
		std::optional<Post> Stub(double X, double Z) const override;
		bool Solids(double X, double Z, double Reach, std::vector<Solid>& Out) const override;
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
		double Divide() const { return Middle; } // half the width of the barrier in the middle, 0 without one

	private:
		void Fit(double X, double Z, int Nearest, RoadSpot& Out) const;
		const Pad* PadNear(double X, double Z) const;

		std::vector<RoadPoint> Pts; std::vector<RoadLine> Roads; std::vector<uint16_t> Of; std::vector<Solid> Things; std::vector<Pad> Yards;
		std::vector<uint16_t> Coarse, Fine; std::vector<float> TileLow; std::unordered_map<int64_t, int> Tiles; std::unordered_map<int64_t, std::vector<int>> Near;
		double Wide = 0, Low = 0, Rise = 0, TileSize = 64, Middle = 0, Wetness = 1; int CoarseN = 0, Squares = 64, Home = 0;
	};
}
