// The roads as a police driver sees them: strips to drive on, where they meet, the best line through every bend, and the way from here to there. The browser game's src/police/roads.js.
//
// A strip is a piece of road without anything in the way across it: on the highway each side of the middle barrier, elsewhere each road.
// Way is 1 along the road's points and -1 against them. Sideways places are given as R, metres to the right of the road's middle for someone driving that way.
#pragma once
#include <functional>
#include "../Driving/RideMap.h"

namespace Ride
{
	constexpr int MostPoints = 225; // points in a route: 450 m where they are 3 or 4 m apart (150 of them are used there), the same where they are 2 m apart

	struct OnRoute { int I = -1; double T = 0, S = 0, Dx = 0, Dz = 0, R = 0, Off = 0; }; // I is -1 until it was looked for once
	struct Crumb { double X = 0, Z = 0; };                                              // a place a car has been

	// The road ahead of one car: points a few metres apart, each with its direction, how far one may go to either side, and the best line.
	struct Route
	{
		using Row = std::array<double, size_t(MostPoints)>;
		Row X{}, Z{}, Dx{}, Dz{}, Lo{}, Hi{}, Line{}, Lane{}, S{}, K{}, Bank{}; std::array<int, size_t(MostPoints)> I{}; std::array<int, size_t(MostPoints)> Way{}; int N = 0, Most = 150, Span = 2; bool bEnd = false; double D = 0; // K: how sharply it bends; Span: over how many points to either side that is taken

		void Clear() { N = 0; bEnd = false; }
		bool Full() const { return N >= Most; }
		double Length() const { return N ? S[size_t(N - 1)] : 0; }
		bool Add(double Px, double Pz, double Ax, double Az, double Low, double High, double Best, double Mid, int Point = -1, int Going = 1, double Lean = 0);
		void Bend(); // right is positive. Taken over a few points, so that the small steps between them do not count as bends
		void Find(double Px, double Pz, OnRoute& Out, int From = 0, int To = -1) const; // the place on the route nearest to a point; From and To limit the search
		double At(const Row& List, double Along, int Hint = 0) const;
		int Index(double Along) const; // the last point that is not beyond that place
	};

	struct Stop { int Strip = -1, I = -1; double T = 0, Lat = std::numeric_limits<double>::infinity(), Dx = 0, Dz = 0; bool bOn = false; }; // a place on the roads; bOn is false beside the road, such as in a car park
	struct Junction { struct End { int Strip = 0, I = 0, Out = 0; }; End A, B; bool bBoth = false, bSlip = false; }; // where two strips meet: a place on each. Slip: where a ramp leaves the highway or joins it, which takes a longer way across. Out: the only way to go from there, 0 when there are two. The openings in the highway's middle barrier are the same thing
	struct Trip { double D = std::numeric_limits<double>::infinity(); int Way = 1; const Junction* Meet = nullptr; };
	using Chooser = std::function<int(const Junction&, const Junction::End&, int Strip, int Way)>; // what to do where roads meet when there is nowhere to go to: 0 straight on, or the way to go on the other strip

	struct Ribbon { int From, N; bool bLoop; int Side; bool bBig = false; double Gap = 0, Median = 0; bool bQuiet = false; }; // one strip; Side: which way its traffic goes, 0 where it goes both ways. Big: one half of a divided highway; quiet: closed to patrols

	class RoadNet
	{
	public:
		explicit RoadNet(const RideMap& World);

		void Spot(double X, double Z, Stop& Out, double Y = Anywhere) const;
		int Heading(const Stop& At, double X, double Z) const { return X * At.Dx + Z * At.Dz >= 0 ? 1 : -1; } // which way along the road's points something moves or faces
		double Lo(int Strip, int I, int Way) const { return Way > 0 ? Left(Strip, I) : -Right(Strip, I); } // how far one may go to the left and the right, out to whatever stands there. On soft ground beside the asphalt only a little
		double Hi(int Strip, int I, int Way) const { return Way > 0 ? Right(Strip, I) : -Left(Strip, I); }
		double Lane(int Strip, int I, int Way, double Near = NoLane) const; // the middle of the lane someone driving that way belongs in, nearest to where they are. Against the traffic it is the hard shoulder
		int Next(int I, int Way) const { return World.StepAlong(I, Way); }
		double Span(int Strip, int I, int J, int Way) const; // points from one place to another on the same strip; endless when it does not lead there
		// The shortest way over the roads: metres, which way to set off, and the meeting to turn at first (none when it is on this strip). Way is where the car faces: turning round costs as much as Turn metres.
		Trip Find(const Stop& A, const Stop& B, int Way, double Turn = 60);
		// Lays the route: from A the way the shortest trip to B goes, past B and on the way B is going, at least Far metres. Without B straight on. Taste is how much of the best line it wants (Skill::Line).
		void Lay(Route& Out, const Stop& A, int Way, const Stop* B, int BWay, double Far, double Taste, const Chooser& Choose);
		void Retrace(Route& Out, const std::vector<Crumb>& Trail, int K) const; // along places a car has been, for where there is no road

		bool Big(int Strip) const { return bHighway || (Strip >= 0 && Strips[size_t(Strip)].bBig); } double GapOf(int Strip) const { return bMixed && Strip >= 0 ? Strips[size_t(Strip)].Gap : Gap; }
		int SideOf(int Strip) const { return Strip < 0 ? 0 : Strips[size_t(Strip)].Side; } const std::vector<int>& MeetsOn(int Strip) const { return Ends[size_t(Strip)]; } // twice the number of the meeting, and one more for its end B
		const RideMap& World; bool bHighway, bMixed; /* highway: nothing else on the map; mixed: highway and small roads */ double Gap; std::vector<Junction> Meets; std::vector<Ribbon> Strips; std::vector<std::vector<float>> Lines; // Lines: the best line of every strip
		static constexpr double NoLane = 1e9;

	private:
		double Left(int Strip, int I) const; double Right(int Strip, int I) const; int StripOf(int I) const { if (bMixed) return FirstOf[size_t(World.LineOf(I))]; int K = 0; while (I >= Strips[size_t(K)].From + Strips[size_t(K)].N) K++; return K; }
		std::vector<float> Best(int Strip) const; bool Put(Route& Out, int Strip, int I, int Way, double Taste, double R) const;
		struct Going { int Strip, I, Way; }; Going Across(Route& Out, const Junction& Meet, int Strip, int Way, int Then) const;
		double Path(int Strip, int I, int J, int Way) const; void Join(); std::vector<std::vector<int>> Ends; std::vector<int> FirstOf; std::vector<double> Stand, LaneMid; std::vector<int> First, Head; std::vector<char> Done; int Most, Span_; // room for working out a trip
	};
}
