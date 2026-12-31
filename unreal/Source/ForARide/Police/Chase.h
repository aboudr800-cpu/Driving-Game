// The chase as a whole: which police cars there are, what they know between them, who does what, and how it ends. The browser game's src/police/chase.js, and with one player the same, step for step.
//
//   Patrol   one police car drives along with the traffic and looks for someone driving far too fast
//   Seen     someone has the player in sight; what one sees, all know (they have radios)
//   Search   nobody does; they look where the player may have gone
//   Lost, Caught   it is over
//
// Every police car is a CarPhysics driven by a PoliceDriver. Nothing here moves one in any other way once it is on the road. A car joins out of the players' sight,
// at the speed of the road, and one that has fallen hopelessly far behind drops out; how many may join in all is part of the level.
//
// Several players: the host runs one Chase for everybody. Each player has a state, a trail and clocks of their own, and every police car is after one of them. It changes to another
// one who is clearly closer, never leaving a player without a car. The level's number of cars is for all together, but there is one for every wanted player.
#pragma once
#include <unordered_map>
#include <memory>
#include <span>
#include "../Driving/Puppet.h"
#include "../Driving/Traffic.h"
#include "Driver.h"
#include "PoliceCars.h"

namespace Ride
{
	enum class Hunt : uint8_t { Off, Patrol, Seen, Search, Lost, Caught };
	enum class PoliceJob : uint8_t { Chase, Tail, Beside, Front, Out };
	enum class News : uint8_t { Patrol, Seen, Search, Lost, Caught, Call, Wreck }; // what Chase::Tell hears of

	struct Idea { int Id = 0, Strip = 0, I = 0, Way = 1; double V = 0, W = 0, F = 0, Rest = 0, Empty = 0; }; // a place where a player may be by now, and how likely that is
	struct Moment { double T = 0; Vec Pos, Vel, Fwd; };
	struct Knowledge { bool bAny = false; Stop Spot; double T = 0, X = 0, Y = 0, Z = 0, Vx = 0, Vz = 0, V = 0, Fx = 0, Fz = 0; int Way = 0; }; // Way 0: not known

	constexpr int MostPlayers = 10, MostUnits = 11, FewUnits = 6; // police cars at once, wrecks and all: with several wanted players, and with one

	// One player, as the police see them. Only the host has these.
	struct Wanted
	{
		int Id = -1; CarPhysics* Car = nullptr; Hunt State = Hunt::Off; Knowledge Know; std::vector<Moment> Past; std::vector<Crumb> Trail; std::vector<Idea> Ideas;
		double Since = 0, Hold = 0, Unseen = 0, Next = 0, Again = 0, Mood = 0; int Calls = 0, Came = 0; bool bProvoked = false; // Came: cars that joined in this chase
		double Hit = 0; Vec Pushed, Moved; double Spun = 0; // what police cars did to this car in the last step: how hard it was hit, and what that added to its speed, its place and its turning. For a player on another computer, that is what to send them
		bool Active() const { return State == Hunt::Seen || State == Hunt::Search; }
	};

	struct PoliceUnit
	{
		PoliceUnit(int Nr, PoliceKind K, const CarSpec& Spec, RoadNet& Roads, const Skill& Level, const std::function<double()>& Random) : Id(Nr), Kind(K), Car(Spec, Roads.World), Driver(Car, Roads, Level, Random) {}
		int Id; PoliceKind Kind; CarPhysics Car; PoliceDriver Driver; int Of = -1; PoliceJob Job = PoliceJob::Chase; bool bSees = false, bSiren = false, bOut = false; // Of: the seat of the player it is after, -1 for nobody
		double Seen = 0, Far = 0, Near = 1e9, Along = 0, Touched = 0, Knock = 0, Hurt = -1, Left = 0, Slow = 0, Ready = 0, Took = 0; int Side = 1, Idea = 0; std::optional<double> Press; enum { None, Push, Rest } Plan = None; // Near: metres to its player; Along: the same along the road, below 0 in front; Took: when it was given to this player
		std::array<double, size_t(MostPlayers)> NearTo{}; std::array<bool, size_t(MostPlayers)> SeesOf{};
	};

	// One police car as the other players' computers need it. 28 bytes each.
	struct PoliceNow
	{
		int Id = 0; PoliceKind Kind = PoliceKind::Charger; PoliceJob Job = PoliceJob::Chase; bool bSiren = false; int Of = -1; Vec Pos, Vel; Quat Rot; double Steer = 0, Spin = 0; // Of: which of PoliceNews::Players it is after, -1 for nobody; Spin: how fast it turns about the upright axis
		static constexpr size_t Bytes = 28; void Pack(uint8_t* To) const; void Unpack(const uint8_t* From);
		void Drift(double Dt); // where it will be a moment later, to draw it between two messages
	};
	struct HuntNow { int Id = 0; Hunt State = Hunt::Off; double Held = 0; }; // one player: how the chase stands, and how close to being caught, 0 to 1
	struct PoliceNews { std::vector<PoliceNow> Units; std::vector<HuntNow> Players; void Pack(std::vector<uint8_t>& To) const; bool Unpack(std::span<const uint8_t> From); }; // Unpack: false, and nothing changed, when it is not such a message

	class Chase
	{
	public:
		// Random gives numbers from 0 up to 1: the same ones make the same chase again.
		Chase(const RideMap& World, Traffic& Others, const std::string& Level = "medium", std::function<double()> Random = {});
		void SetLevel(const std::string& Id);

		// Who plays. The car has to stay where it is until Leave; for a player on another computer it is one that is put where they are before every step. Not from inside Tell or OnCrash. False when all seats are taken.
		bool Join(int Id, CarPhysics& Car); void Leave(int Id); Wanted* Find(int Id);

		void Begin(int Id);  // the chase after this player begins now, with one police car coming up behind
		void Patrol();       // one car drives along and looks for someone who is too fast
		void Clear();        // no more police
		void Step(double Dt = StepTime); // one physics step of everything that is police, after the players' cars and the traffic have moved

		bool Active() const; bool Active(int Id) const;
		PoliceNews Now() const; void Hear(const PoliceNews& News, double Age); void Follow(double Dt); // Hear and Follow in place of Step, on the computers of guests: the host's police, moved along between two messages. Units are theirs then, for drawing and hearing
		void Crowd(); // everyone on the road, as the drivers see them, into People

		bool bRoam = false, bNotice = true; // whether a new patrol comes when it is over; whether police that chase one player also go after another who is far too fast
		double Reach = 1;                    // how far they see: less at night and in fog
		std::function<void(News, int Id)> Tell; std::function<void(const PoliceUnit&, bool bWall, double Hard)> OnCrash; // Id: the player
		std::array<Wanted, size_t(MostPlayers)> Seats; std::vector<std::unique_ptr<PoliceUnit>> Units; std::vector<Person> People; double Time = 0;
		struct { int Hits = 0, Touches = 0, Wrecks = 0; double Worst = 0; } Log; int Made = 0;
		const Skill* Level; RoadNet Roads;

	private:
		struct SpotAt { int I = 0, Way = 1; double Lat = 0, V = 24; }; using Few = std::array<PoliceUnit*, size_t(MostUnits + 1)>;
		int Mine(const Wanted& W, Few& Out, bool bFit) const; int SeatOf(const Wanted& W) const { return int(&W - Seats.data()); } int Wants() const;
		std::optional<SpotAt> SpotFor(const Wanted& W, double From, double To, bool bHidden = true); PoliceUnit& Add(Wanted& W, const SpotAt& At); void Remove(const PoliceUnit* U); void Drop(const Wanted& W);
		void Enter(Wanted& W, Hunt State); void End(Wanted& W, Hunt State); void Start(Wanted& W); void Watch(Wanted& W); bool Gone(const PoliceUnit& U) const; bool Away(const PoliceUnit& U, const Wanted& W) const;
		bool Look(Wanted& W, bool bSure); void Think(); void Think(Wanted& W); void After(Wanted& W); void OnPatrol(Wanted& W); void Share(); void Give(PoliceUnit& U, int Seat); void Cruise(PoliceUnit& U, double Speed); void Halt(Wanted& W, PoliceUnit& U);
		void Bumps(PoliceUnit& U); void Crashed(PoliceUnit& U, bool bWall); void MakeWay(const Few& List, int N); void Jobs(Wanted& W); double Short(int Strip, double I, double J) const;
		void Pursue(Wanted& W, PoliceUnit& U, bool bPlayer = true); int Room(Wanted& W, PoliceUnit& U, int Way, double Tr, double Wide); void Flank(Wanted& W, PoliceUnit& U, double Ahead, double Tr, double Vt, double Wide, int Way, double V); void InFront(Wanted& W, PoliceUnit& U, double Ahead, double Tr); void Track(Wanted& W, PoliceUnit& U);
		void Imagine(Wanted& W); void Seek(Wanted& W);

		std::unordered_map<int, Puppet> Strings;
		const RideMap& World; Traffic& Cars; std::function<double()> Rnd; double Hand = 0, Wait = 0; int LastIdea = 0; std::vector<std::pair<int, double>> Moved; // Moved: which vehicles made way, and until when they are left alone
	};
}
