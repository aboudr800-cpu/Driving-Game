// Races at the park against whoever is there (Race/Rivals): one on one down the strip for money, and fields of three to seven others on the circuit for a purse. One stops where people line up, somebody comes over, and one says yes or waits for somebody else. Nothing is matched and nothing is evened out: some races are lost before they start, some are gifts, and one finds out by looking, listening and guessing.
// With friends in the room it is the same: one can race them down the strip for money, and whoever asks for a race on the circuit takes along everybody who says yes. The one who asked drives the strangers' cars and tells the others about them; everybody judges only their own car, by a clock they all share. Race/MeetNet has what they tell each other. Plain C++, no Unreal; tested by unreal/Tests/Meet.cpp. Game/RideTrack draws it.
#pragma once
#include <functional>
#include <map>
#include <memory>
#include "Net/Race.h"
#include "Police/Driver.h"
#include "Race/Chute.h"
#include "Race/Laps.h"
#include "Race/Racecraft.h"
#include "Race/Rivals.h"

namespace Ride
{
	class Meet
	{
	public:
		Meet(const RideMap& Map, TrackDay& Day, uint32_t Seed); ~Meet(); Meet(const Meet&) = delete; Meet& operator=(const Meet&) = delete;
		enum class Stage : uint8_t { Idle, Offer, Lining, Racing, Result, Dimming, Grid, Laps, Board, Asking, Asked, Joined }; /* Asking: friends have been asked; Asked: one of them asks; Joined: said yes, not everybody is there yet */ // Offer: somebody stands there and asks. Lining: on the way to the lights of the strip; Racing: until both are through; Result. Dimming: the picture goes dark while the grid is made; Grid: until the lights go out; Laps; Board: who came where
		struct Rider
		{
			uint32_t Nr = 0; Stranger Who; std::unique_ptr<CarPhysics> Car; Input In; bool bBrakes = false; Parachute Chute; PeerId Of = 0; uint32_t TheirNr = 0; Puppet Pull; double Metres = 0, Heard = 0, T = -1e18; /* Of: a friend whose computer drives it; the rest is what was last told */ // Nr: nobody else ever has the same
			std::unique_ptr<StripDriver> Strip; int Lane = 0; std::unique_ptr<Skill> How; std::unique_ptr<PoliceDriver> Round; std::unique_ptr<Racecraft> Craft; Racecraft::Around Near; int Rescued = 0; std::unique_ptr<LapClock> Clock; int Laps = 0; double Time = 0, Goes = 0, Stuck = 0, Gone = 0, BreaksAt = 0; bool bDone = false, bOut = false, bBroke = false; double Best = 0; // Time: when they came in; Goes: how late they let the brake go; Gone: seconds since nobody needs them any more
		};
		struct Event { std::string Name; Taste Who; int Others = 5, Laps = 3; double Entry = 0; std::array<double, 3> Purse{}; };
		struct Mate { PeerId Id = 0; std::string Name; int Slot = 0, Laps = 0; std::unique_ptr<LapClock> Clock; double Time = 0; bool bDone = false, bOut = false; }; // a friend in the race on the circuit
		// What the game gives and has to do.
		CarPhysics* Car = nullptr; bool bFree = false; double Cash = 0; std::function<void(double)> Pay; std::function<void(bool bStrip)> Wins; /* this player has just won one */ std::function<void(const Place&)> Put; std::function<void(const std::string&)> Tip; // Pay: so much more or, below 0, less in the player's pockets; Put: the player's car stands there now
		void Enter(Party* In); std::function<double()> Clock; void Before(); std::vector<Rider*> Shown() const; const std::vector<std::unique_ptr<Mate>>& With() const { return Mates; } // Enter: the room, or nothing; Clock: the one the room is told; Before: ahead of every step, who is in the other lane; Shown: every stranger's car there is, wherever it is driven
		bool Key(); void Next(); void Step(double Dt); void Quit(const std::string& Why = {}); // yes, true when there was something to say yes to; somebody else; after every step of the player's car
		RaceWords Says(const std::string& Yes, const std::string& Else, bool bMiles) const; Stage Now() const { return On; } bool Busy() const { return On == Stage::Racing || On == Stage::Dimming || On == Stage::Grid || On == Stage::Laps; } bool Held() const { return On == Stage::Dimming || (On == Stage::Grid && Since < 1.2); } // Busy: nothing else may put the car somewhere; Held: it stands on its brakes. Once the first light is on it no longer does, and one can leave too early
		std::vector<std::unique_ptr<Rider>> Riders; double Dark = 0; int Lights = 0; bool bGreen = false; int Beep = 0; const Event& What() const { return Is; } double Stake() const { return Bet; } const Stranger* Asks() const { return On == Stage::Offer && !bRound && !Foe ? &Guest : nullptr; } bool Round() const { return bRound; } int PlaceNow() const { return MyPlace; } double MyMetres() const { return Mine ? MyLaps * Mine->Length() + Mine->Metres() : 0; } // Lights: red ones over the circuit's start, 0 to 5; Beep: as RaceView's

	private:
		friend struct MeetMail; Party* Room = nullptr; std::vector<std::unique_ptr<Mate>> Mates; std::vector<std::unique_ptr<Rider>> Theirs; struct Wish { PeerId Of = 0; uint32_t Nr = 0, Seed = 0; Taste Who; }; std::vector<Wish> Wishes; std::vector<std::pair<PeerId, std::string>> Yes_; PeerId Foe = 0, Caller = 0; std::string FoeName, FoeCar; int Rung = 2, Number = 0; double Until = 0, GreenClock = 0, TreeAt = 0, CastAt = -9, MoveAt = -9, PaidAt = 0; bool bTogether = false, bAfter = false, bToldSlip = false, bToldRed = false; std::vector<PeerId> Answered; std::vector<int> Slots; uint64_t CastSum = 0; // Wishes: strangers somebody has told of, made one at a time; Foe: the friend one runs against; bTogether: friends are in this race; bAfter: the own race is over, but others still need the cars this computer drives
		double Time() const { return Clock ? Clock() : 0; } Friend* Pal(PeerId Id) const; Friend* Beside() const; void Hear(Friend& F, std::span<const uint8_t> What); void Tell(double Dt); void Far(double Dt); void AskAll(); void SetOff(); void Dare(); void Against(PeerId Id, double Stake, int N); void Out_(bool bQuit); void Off_(const std::string& Why); bool Still_() const; bool May() const; void Duel(double Dt); void Post(const std::vector<uint8_t>& B, PeerId To = 0); Rider* Of_(PeerId Id, uint32_t N) const;
		struct Standing { const Rider* Who = nullptr; const Mate* With = nullptr; bool bMe = false; int Laps = 0; double Metres = 0, Time = 0; bool bDone = false, bOut = false; }; std::vector<Standing> Order() const; int Where() const; void Ask(bool bFriend = true); void Come(); void Judge(const DragRace& R); void Line(); Stranger Match(); void Around(double Dt); void Steer(Rider& R, double Dt); void Neighbours(); void Rescue(Rider& R); void Finish(); void Clear(); Place Slot(int K) const; void Pays(int Cars); std::string Money(double V) const;
		const RideMap& Map; TrackDay& Day; RoadNet Roads; Luck Dice; Stage On = Stage::Idle; Stranger Guest; Event Is; bool bRound = false; double Bet = 0, T = 0, Since = 0, Still = 0, Again = 0, Won = 0, Penalty = 0, GreenAt = 0; int Nr = 0, MyLaps = 0, MyPlace = 0, Tick = 0, Count = 0; double MyTime = 0; Vec From; std::unique_ptr<LapClock> Mine; std::vector<Person> People; std::string Head, Text, Hint; bool bWin = false, bTold = false, bRematch = false; uint32_t Numbers = 1; const RoadLine* Ring = nullptr;
	};
}
