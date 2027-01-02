// Whose house stands where, and what friends see of it: the host gives out the lots, every owner tells the others how theirs is done up, which cars stand in it, which doors are open and where the lift is; whoever may do so asks the owner's computer to raise a lift, open the garage or lend a car.
// Works the same alone, without a room. Plain C++, no Unreal; tested by unreal/Tests/Neighbors.cpp.
#pragma once
#include "Homes/Place.h"
#include "Net/Party.h"

namespace Ride::Homes
{
	class Neighbors
	{
	public:
		Neighbors(Estate& Mine) : Own(Mine) {} ~Neighbors() { Enter(nullptr); } Neighbors(const Neighbors&) = delete; Neighbors& operator=(const Neighbors&) = delete;
		void Enter(Party* In); void SetPlaces(Places* On); // another room; the houses of the map one is on, nothing while it loads
		std::function<std::string(const std::string& Car)> WearsOf; std::function<void(const std::string&)> Tip; std::function<void()> Changed, OnSong; std::function<bool(double Cost, bool bReally)> Pays;                          // how one of the player's own cars is done up, as Party::Tell has it; a line for the player; the player's own houses have changed and want saving; the next song, at a party of the player's own; Pays: whether the player has that much, and takes it away if bReally
		struct Drive { std::string Car, Wears; Vec At; double Yaw = 0; PeerId Of = 0; }; std::function<void(const Drive&)> OnDrive; std::function<void(int Nr)> OnDesk; /* the shop's customers want something, as in Site::Does::Desk */                                          // get into this car, which stands there. Of: whose it is, 0 for one's own

		struct Person { PeerId Id = 0; Vec At; double Speed = 0; bool bCar = false; }; void Tick(const std::vector<Person>& All, double Clock, double Dt);                       // everybody, the player too; Clock: the room's, which is the same for all
		void Do(Site& At, const Site::Offer& O); bool Buy(Site& At); void Driving(const std::string& Car, PeerId Of); bool Park(const std::string& Car, const Vec& Where);       // Driving: which car the player has now, nothing for none; Park: leave one's own car where it stands, if that is a free place of one's own
		struct House { Heard Is; std::map<std::string, std::string> Wears; std::vector<std::string> Out; Wanted Want; bool bWant = false; }; const House* Of(PeerId Who, Kind K) const; std::string WearsAt(const Site& S, const std::string& Car) const; std::vector<std::pair<PeerId, Kind>> Theirs() const; // what friends have told
		PeerId Me() const { return Room ? Room->Me() : 1; } int LotOf(PeerId Who, Kind K) const { return Table.Of(Who, K); } bool Host() const { return !Room || Room->Host(); } const Site* Party_(PeerId Of) const; void Ends(); // Party_: where somebody has one now; Ends: the player's own

	private:
		enum class Says : uint8_t { Hello, Ask, Table, House, Want, Please, Yes, No, Back }; void Post(Says What, PeerId To, const std::function<void(Packer&)>& Rest = {}); void Listen(Friend& F, std::span<const uint8_t> What); void Tell(PeerId To, Kind K); std::vector<uint8_t> Now(const Home& H, PeerId For) const; void TellTable(PeerId To); void Bind(); void Grant(Kind K, int Like, PeerId Who); void Lend(PeerId To, Kind K, int Nr); void Serve(Site& S, const Site::Offer& O, PeerId Who);
		std::vector<std::string> Gone() const; Estate& Own; Places* Here = nullptr; Party* Room = nullptr; Lots Table; PeerId Boss = 0; bool bWasHost = true, bTable = false; double Gone_ = 0; double Time = 0, Asked = -9, Told = -9; std::string Car; PeerId CarOf = 0; std::map<std::string, PeerId> Lent; std::map<std::pair<PeerId, uint8_t>, House> Friends_; std::map<std::pair<PeerId, uint8_t>, std::vector<uint8_t>> Sent; mutable std::map<std::string, StoodStill> Looks_; std::map<uint8_t, Wanted> SentWant; std::map<PeerId, bool> Met_;
	};
}
