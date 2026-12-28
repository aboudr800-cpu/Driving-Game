// A whole map to drive on: the canyon, the forest or the highway. Reads the files tools/unreal writes (see ride_map.mjs for what is in them).
// The road itself is worked out exactly, never from a mesh, so it is as smooth as the driving model expects. Several cars may ask at the same time.
#pragma once
#include <cstdint>
#include <string>
#include <unordered_map>
#include "RideGround.h"

namespace Ride
{
	enum class RoadKind : uint8_t { Ground, Tunnel, Bridge };

	struct RoadPoint { float X, Y, Z, Dx, Dz, Bank, Half, Left, Right; RoadKind Kind; uint8_t GuardLeft, GuardRight, Spare; };
	struct RoadLine { int From, Count; bool bLoop; float Gap; };
	struct Pad { double X, Z, Dx, Dz, Height, Along, Deep, Side; };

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
		std::optional<int> Side(double X, double Z) const override { return Road(X, Z).Lat < 0 ? -1 : 1; }
		bool Clear(const RoadSpot& On, double Out, double Reach) const override;
		Barrier RailAt(double X, double Z, std::optional<int> Side) const override;
		bool Solids(double X, double Z, double Reach, std::vector<Solid>& Out) const override;
		Place Spawn() const override { return OnRoad(Home, 1); }
		Place Spawn(const RoadSpot& At) const override { return At.Index < 0 ? Spawn() : OnRoad(At.Index, At.Lat < 0 ? -1 : 1); }
		Place OnRoad(int Point, int Way) const; // in the right-hand lane; -1 drives the other way

		double Land(double X, double Z) const;   // the ground with the roads cut into it
		int StepAlong(int Point, int By) const;
		const std::vector<RoadPoint>& Points() const { return Pts; }
		const std::vector<RoadLine>& Lines() const { return Roads; }
		const std::vector<Pad>& Pads() const { return Yards; }
		double Size() const { return Wide; }

	private:
		void Fit(double X, double Z, int Nearest, RoadSpot& Out) const;
		double Yard(const Pad& P, double X, double Z) const; // metres outside its paving, negative inside
		const Pad* PadNear(double X, double Z) const;

		std::vector<RoadPoint> Pts; std::vector<RoadLine> Roads; std::vector<uint16_t> Of; std::vector<Solid> Things; std::vector<Pad> Yards;
		std::vector<uint16_t> Coarse, Fine; std::vector<float> TileLow; std::unordered_map<int64_t, int> Tiles; std::unordered_map<int64_t, std::vector<int>> Near;
		double Wide = 0, Low = 0, Rise = 0, TileSize = 64, Wetness = 1; int CoarseN = 0, Squares = 64, Home = 0;
	};
}
