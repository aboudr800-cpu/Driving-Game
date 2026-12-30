// What everybody in the casino shares besides the tables: the slot machines and their pot, and the big wheel. The host draws what the reels show and keeps the pot; whoever turns the big wheel draws that by themselves, as it is their own day's try, and tells the others.
// Money as at the tables: a bet leaves the pocket first, a win gets there when the reels stand still; whoever loses the host takes back a bet it has not answered. The pot goes on with the next host as everybody saw it last. Plain C++, no Unreal; tested by unreal/Tests/Slots.cpp.
#pragma once
#include <functional>
#include <map>
#include <vector>
#include "Casino/Prize.h"
#include "Casino/Slots.h"
#include "Net/Party.h"

namespace Ride::Casino
{
	class GameFloor
	{
	public:
		GameFloor(size_t Machines, Luck Dice); ~GameFloor() { Enter(nullptr); } GameFloor(const GameFloor&) = delete; GameFloor& operator=(const GameFloor&) = delete;
		std::function<double()> Cash; std::function<void(double)> Purse; void Enter(Party* In); void Tick(double Dt); // as Net/Tables has them
		struct Machine { uint64_t Who = 0; Stop3 Was{}, Stop{}; Chips Bet = 0, Won = 0, Pot = 0; double T = 99; uint32_t Nr = 0; bool Runs() const { return T < SpinLong; } double Reel(int R) const { return ReelAt(R, Was[size_t(R)], Stop[size_t(R)], T); } }; // T: seconds since the button; Nr: goes up with every spin
		size_t Count() const { return All.size(); } const Machine& At(size_t K) const { return All[K]; } double Pot() const { return Pool; } void SetPot(double P); bool Ready() const { return Hosts() || bHeard; } uint64_t Me() const { return Room ? Room->Me() : 1; }

		bool Sit(size_t K); void Rise(); int Where() const { return Mine_; } bool Lost() const { return bLost; }   // Where: the machine one sits at, or -1. Lost: a friend was quicker, get up again
		bool Play(Chips Bet); bool Waits() const { return Out > 0; } Chips Mine() const;                          // false: not enough cash, or it still runs. Mine: money that is on its way, to be saved with the cash

		struct Wheel { uint64_t Who = 0; int Field = 0; double T = 99, From = 0; uint32_t Nr = 0; bool Runs() const { return T < TurnLong; } double At() const { return WheelAt(From, Field, T); } }; const Wheel& Fortune() const { return Big; }
		bool Turn(int Misses);                                                       // turns the big wheel; whether today's try is still there is for the caller to know. Won says what it was, once it stands
		std::function<void(int Field, Chips Sum)> Won; std::function<void(size_t K)> OnStop; // Won: the big wheel stands still after one's own turn, the money is in the pocket already; OnStop: a machine has just come to rest

	private:
		enum class Says : uint8_t { Hello, Sit, Rise, Play, Gone, All, Seat, Spun_, No, Turn, Closed }; bool Hosts() const { return !Room || Room->Host(); } void Heard(Friend& F, std::span<const uint8_t> What); void Post(Says What, uint64_t To, const std::function<void(Packer&)>& Rest = {}); void Seat(size_t K, uint64_t Who); bool Draw(size_t K, uint64_t Who, Chips Bet); void Show(size_t K, const Spun& S); void Start(uint64_t Who, int Field); void Refund(); void Shut(); void Lose(uint64_t Who); void Pay(size_t K);
		std::vector<Machine> All; Wheel Big; Luck Roll; double Pool = double(PotStart), Clock = 0, Asked = -9; Party* Room = nullptr; PeerId Boss = 0; bool bWasHost = true, bHeard = false, bLost = false; int Mine_ = -1; Chips Out = 0, Due = 0, BigDue = 0; // Out: a bet the host has not answered; Due: won, the reels still run
	};
}
