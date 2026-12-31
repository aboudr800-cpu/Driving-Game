#include "Sight.h"

namespace Ride
{
	// How high the ground is there, for the eye. In a highway tunnel the map keeps the ground level for some metres behind the wall; there it is the mountain that counts.
	static double High(const RideMap& World, double X, double Z, double Y)
	{
		const Surface G = World.Sample(X, Z, Y); if (G.bPaved || !(World.Divide() > 0)) return G.Height;
		const RoadSpot Q = World.Road(X, Z); return Q.Index >= 0 && World.Points()[size_t(Q.Index)].Kind == RoadKind::Tunnel ? std::max(G.Height, World.Land(X, Z)) : G.Height;
	}
	bool ClearLine(const RideMap& World, const Vec& A, const Vec& B)
	{
		const double D = std::hypot(B.X - A.X, B.Z - A.Z); const int N = int(std::min(26., std::ceil(D / 13)));
		for (int K = 1; K < N; K++) { const double T = double(K) / N; const double Y = A.Y + (B.Y - A.Y) * T; if (High(World, A.X + (B.X - A.X) * T, A.Z + (B.Z - A.Z) * T, Y) > Y) return false; }
		return true;
	}
	bool Sees(const RideMap& World, const CarPhysics& Car, const Skill& Level, const Vec& At, double Reach)
	{
		const double Dx = At.X - Car.Pos.X, Dz = At.Z - Car.Pos.Z, D = std::hypot(Dx, Dz); if (D < 18) return true; if (D > Level.Sight * Reach) return false; // very close by, everything is noticed
		if ((Dx * Car.Fwd.X + Dz * Car.Fwd.Z) / D < std::cos(std::min(3.14, Level.Side)) && D > 45) return false;
		return ClearLine(World, {Car.Pos.X, Car.Pos.Y + .75, Car.Pos.Z}, {At.X, At.Y + .6, At.Z});
	}
}
