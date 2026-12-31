// Other people on the road: how they drive, change lanes, turn off, avoid each other and react to being hit.
// The browser game's src/traffic.js and src/backroad.js; tools/unreal/match_traffic.mjs holds the two against each other. World/RideTraffic draws it.
#pragma once
#include <functional>
#include <map>
#include <memory>
#include "CarPhysics.h"
#include "RideMap.h"

namespace Ride
{
	struct TrafficKind { const char* Name; double Share, Length, Width, Height, Mass, Pull; bool bSlow, bHeavy, bOwn, bRig; }; // own: it keeps its own colours; rig: a cab that pulls a trailer
	struct TrafficShape { const char* Name; std::vector<Pair> Half; std::vector<std::array<double, 3>> Front, Rear; };
	using Weighted = std::vector<std::pair<uint32_t, double>>;

	// What drivers see of each other, and of a player.
	struct Seen { bool bPlayer = false; double S = 0, At = 0, Lat = 0, V = 0, Move = 1, Length = 1, Width = 1; int Side = 1, Lane = 0; };
	struct Knocked { double Vx = 0, Vz = 0, W = 0, T = 0; };
	struct Swing { double X, Z, Fx, Fz, X1, Z1, Gx, Gz, Long, S, Gone, FromS = 0; int FromSide = 1; double Top = 6.5; }; // the curve from one road into another
	struct Driver : Seen
	{
		int Kind = 0, Id = 0, Signal = 0, Passed = -1, ForkAt = -1, SlipAt = -1, SlipPast = -1, ForkTurn = 0; bool bHazard = false, bForkOut = false; uint32_t Paint = 0, Load = 0; // signal: -1 left, 1 right, 2 both
		double From = 0, Want = 0, Acc = 0, Brake = 0, Wait = 0, Roll = 0, Stuck = 0, Honk = 0, Drift = 0, Slip = 0, Shy = 0, Room = 0;
		double X = 0, Y = 0, Z = 0, Yaw = 0, Px = 0, Pz = 0, Pyaw = 0; std::optional<Knocked> Off; std::optional<Swing> Bend;
		double Fs = 0, Fl = 0, Fx = 0, Fz = 0, Fy = 0, Mine = 0, Old = 0; bool bHeard = false; // while another computer runs the traffic: how far it still has to glide, how long it is ours because we hit it, how long nothing was said of it
	};
	// One vehicle as the host tells the others about it, and a knock somebody else's car gave one of the host's. Net/Wire packs them.
	struct Told { int Id = 0, Kind = 0, Side = 1, Lane = 0, Signal = 0; uint32_t Paint = 0, Load = 0; bool bHazard = false, bHonk = false, bBrake = false; double S = 0, Lat = 0, V = 0, Acc = 0, Move = 1, From = 0, Slip = 0; std::optional<Knocked> Off; double X = 0, Z = 0, Yaw = 0; };
	struct Blow { int Id = 0; double Jx = 0, Jz = 0, Ox = 0, Oz = 0; };
	struct OnRoadSpot { double X, Y, Z, Dx, Dz, Bank, Slope; };

	class Traffic
	{
	public:
		explicit Traffic(const RideMap& World, std::function<double()> Random = {}); virtual ~Traffic() = default;
		static std::unique_ptr<Traffic> For(const RideMap& World, std::function<double()> Random = {}); // the kind that suits the map: three lanes each way, or one
		static const std::vector<TrafficKind>& All(); static const std::vector<TrafficShape>& Outlines(); static std::pair<double, double> Rig(); // rig: how far the cab and the trailer are ahead of the middle

		static int PaintNr(uint32_t Colour); static uint32_t PaintAt(int Nr); static int LoadNr(uint32_t Colour); static uint32_t LoadAt(int Nr); // for messages
		double Step(double Dt, CarPhysics& Car, bool bTouch = true); // one step of the physics; how hard the player ran into someone, if it can
		std::vector<const CarPhysics*> Company; // police, friends and whoever else drives a real car, other than Car: everybody gives way to them and brakes behind them as for the player. They have to stay where they are until the next step
		std::vector<const CarPhysics*> Friends; // the same for other players: there is traffic around them too
		// Several players: the host's computer runs the traffic and tells the others; theirs move it on by the same rules and glide to what they hear.
		void Lead(bool bOn); bool Leads() const { return !bLed; } std::vector<Told> Near_(double X, double Z, double R) const; void Hear(const std::vector<Told>& News, double Age); void Struck(const Blow& B); std::vector<Blow> Blows; // Blows: what our own car did to the host's vehicles, until taken away
		std::vector<Vec> OnFeet; void Around(double X, double Z, double Far, std::vector<CarShape>& Out) const; // OnFeet: people who stand or walk about; drivers brake for them, wait and use the horn. Around: the cars close by, for whoever walks into them
		void Leave(double X, double Z, double R); // nobody within R metres, for a car that is put down there
		virtual OnRoadSpot Spot(double S, double Lat) const;
		bool bCareful = true; // what the browser game leaves out: nobody turns where somebody else is turning, and who turns off is still seen on the road they leave, and who waits behind the player leaves room for the camera
		double Amount = 1, Pace = 1; std::vector<std::unique_ptr<Driver>> List; std::vector<int> Honks; // the ids of those who just used the horn

	protected:
		struct Span { double Mid, Half; bool bLoop; std::string Key; };
		struct Ahead { double Gap, V; const Seen* Who; };
		struct Body { double X, Z, Yaw, Hw, Hl; std::vector<Pair> Hull; };
		struct Touch { double Depth, Nx, Nz, X, Z; };

		virtual double Far(double D) const; virtual double Between(double A, double B) const { return Far(A - B); } /* how far A is past B, the short way */ virtual double Away(double S, double Mid) const { return Far(Norm(S - Mid)); } virtual double Norm(double S) const; virtual double Along(const RoadSpot& Q) const { return (Q.Index + Q.T) * Gap; }
		virtual double Mid(double S, int Lane) const; virtual int Lanes(double) const { return 3; } virtual double Share(int Kind, int Lane, double S) const; virtual double Wish(int Lane, double S) const; virtual double Limit(const Driver&) const { return 99; }
		virtual bool Crossing(const Seen& P) const; virtual bool Sane(double Lat, double S) const; virtual double Spacing(const Span& P) const; virtual bool Hidden(double) const { return true; } virtual std::vector<Span> Stretches();
		virtual void Pose(Driver& C); virtual void Think(Driver& C); virtual void Cruise(Driver& C, double Dt); virtual void Shove(Driver& C, Knocked M, double Jx, double Jz, double Ox, double Oz, double I);

		uint32_t Pick(const Weighted& Table); Driver* Add(int Side, int Lane, double S); std::optional<Ahead> Next(const Driver& C, double Lat, int Dir) const; double Follow(const Driver& C, const std::optional<Ahead>& A) const; double Yield(const Driver& C) const;
		std::optional<Seen> Seat(const CarPhysics& Car, double KnownS, double KnownLat) const; void Slide(Driver& C, double Dt); void Contacts(CarPhysics& Car); std::vector<Body> Bodies(const Driver& C) const; void Bump(CarPhysics& Car, Driver& C, const Touch& H); void Knock(Driver& A, Driver& B, const Touch& H);
		void Populate(); void Fill(const Span& P, double Every); double Space(double Mean); static std::optional<Touch> Overlap(const Body& A, const Body& B);

		void Let(Driver& C, const Told& N, double Age); void Settle(Driver& C, double Dt); std::vector<Span> Around_() const; bool bLed = false; double Silence = 0;
		const RideMap& World; std::function<double()> Rnd; double Gap = 4, Length = 0, At = 0, Lat = 0, Wait = 0, Hit = 0; int Last = 0; std::vector<Span> Spans; std::vector<Seen> Seats, Crossers; std::vector<Seen> Leaving; std::vector<const Seen*> Near[2]; std::map<std::string, std::array<double, 2>> Edges;
	};

	// The canyon's and the forest's two-lane roads: one lane each way, slower through bends, and drivers who turn off where roads meet.
	class Backroad : public Traffic
	{
	public:
		explicit Backroad(const RideMap& World, std::function<double()> Random = {});
		OnRoadSpot Spot(double S, double Lat) const override;

	protected:
		struct Meet { int Main, Side; double SMain, SSide; int Hand, Way; };
		struct Slip_ { int Ramp; double S; int Dir; bool bOff; }; // where a ramp leaves the highway or joins it
		struct Where { const RoadLine* R; int Line; double F; int I; };
		static constexpr double Apart = 100000; // keeps places on different roads far from each other when distances are measured
		int Way(double S) const; double Base(int Line) const { return Line * Apart; } double Long(int Line) const; Where Point(double S) const; double Close(double S, double D) const; void SwingTo(Driver& C, double S, int Side, int Lane = 0, double Top = 6.5); bool Highway(double S) const { return World.Mixed() && World.Lines()[size_t(Way(S))].bDivided; } bool Slipping(Driver& C); bool Forced(const Driver& C, int Road) const; bool Open(const Meet& M, int Side, double Room = 4.6) const;

		double Far(double D) const override; double Between(double A, double B) const override; double Away(double S, double Mid) const override; double Norm(double S) const override; double Along(const RoadSpot& Q) const override;
		double Mid(double S, int Lane) const override; int Lanes(double S) const override; double Share(int Kind, int Lane, double S) const override; double Wish(int Lane, double S) const override; double Limit(const Driver& C) const override;
		bool Crossing(const Seen& P) const override; bool Sane(double L, double S) const override; double Spacing(const Span& P) const override; bool Hidden(double S) const override; std::vector<Span> Stretches() override;
		void Pose(Driver& C) override; void Think(Driver& C) override; void Cruise(Driver& C, double Dt) override; void Shove(Driver& C, Knocked M, double Jx, double Jz, double Ox, double Oz, double I) override;

		std::vector<float> Fast; std::vector<Meet> Meets; std::vector<Slip_> Slips; std::vector<std::array<bool, 2>> Tips; /* roads that simply end: at their first point, at their last */ int Fresh = 2; std::vector<OnRoadSpot> Before;
	};
}
