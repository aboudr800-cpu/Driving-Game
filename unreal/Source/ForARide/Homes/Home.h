// A player's own houses: which lot they stand on, how they are done up inside, which car stands where, and what friends may do there. Kept on the owner's computer, told to the room; only the lots are given out by the host, so that no two people have the same one.
// Plain C++, no Unreal; tested by unreal/Tests/Homes.cpp.
#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <vector>
#include "Homes/Feats.h"

namespace Ride::Homes
{
	using PeerId = uint64_t; // as in Net/Wire
	enum class Kind : uint8_t { Glass, Tower, Estate, Shop, Count }; const char* NameOf(Kind K); const char* IdOf(Kind K); // the glass house on the canyon's cliff, the penthouse in the city, the estate by the track, the custom car shop near the casino. New ones go to the end: friends are told their numbers
	inline bool Lives(Kind K) { return K != Kind::Shop; } double PriceOf(Kind K); double GarageOf(Kind K); // Lives: one lives there; PriceOf: what it costs, 0 for free; GarageOf: how high its cars stand

	// ---- what can be done up. New parts go to the end: the saved text names them, but friends are told their numbers.
	enum class Part : uint8_t { Walls, Floor, Ceiling, Feature, Counter, Wood, Sofa, Chairs, Rug, Curtains, Art, Fire, Plants, Front, Garden, Pool,   // the house
		GarageFloor, GarageWalls, GarageLights, GarageDoor, Bench, Lounge, Sign, Count };                                                            // the garage
	struct Choice { const char *Id, *Name; }; const char* NameOf(Part P); const char* IdOf(Part P); bool InGarage(Part P); bool Has(Kind K, Part P); // Has: a penthouse has no garden
	const std::vector<Choice>& ChoicesOf(Part P);
	struct Glow { double Warm = .5, Bright = .8; int Tint = -1; }; // Warm: 0 candle light to 1 daylight; Tint: a color round the wheel in degrees instead, -1 plain white

	// A complete look, to begin with or to go back to.
	struct Look { std::array<uint8_t, size_t(Part::Count)> Of{}; Glow House, Garage; }; struct Theme { const char *Id, *Name, *Says; Look Is; }; const std::vector<Theme>& Themes(); Look Surprise(const std::function<uint32_t()>& Luck); // Surprise: by chance, but only what goes together

	// ---- the garage
	enum class Stand : uint8_t { Floor, Lift, Turntable, Plinth, Count }; const char* NameOf(Stand S); // Lift: up in the air, with room for a second car below; Plinth: a low lit stage
	struct Spot { double X = 0, Z = 0, Yaw = 0; bool bCanLift = false, bCanTurn = false; }; const std::vector<Spot>& SpotsOf(Kind K); // metres, in the house's own measure (Homes/Place)
	struct Parked { std::string Car; Stand On = Stand::Floor; double Up = 0, Turn = 0; int Light = -1; bool bPlate = true, bHoodUp = false; std::string Under; }; // Car: which, nothing is an empty place; Up: the lift, 0 to 1; Turn: how fast a turntable goes, turns a minute; Light: color of its own lamp; bPlate: its name and figures on a small stand; Under: the car below on a lift

	// ---- friends
	enum class May : uint8_t { Visit = 1, Touch = 2, Drive = 4 }; // Touch: lights, lifts, music, doors; Drive: take a car out
	struct Rights { uint8_t All = uint8_t(May::Visit); std::map<PeerId, uint8_t> Of; bool Can(PeerId Who, May What) const; void Set(PeerId Who, May What, bool bYes); void SetAll(May What, bool bYes); uint8_t For(PeerId Who) const; }; // Of: only those who differ from All; whoever may not come in may do nothing

	// ---- the custom shop: its sign, who is there, and the car that is being worked on
	struct ShopLogo { const char* Name; }; const std::vector<ShopLogo>& Logos(); struct SignInk { const char* Name; uint32_t Is; }; const std::vector<SignInk>& SignInks(); // Logos: 0 is none, then as in tools/unreal/shop_logos.py
	inline bool bJob(const std::string& Car) { return Car.rfind("job-", 0) == 0; } inline std::string RealCar(const std::string& Car) { return bJob(Car) ? Car.substr(4) : Car; } // a customer's car stands in the garage as "job-svj", beside the player's own svj. RealCar: what it is
	struct Caller { uint32_t Seed = 0; std::string Who, Car, Wears; uint8_t Place = 255; bool bGirl = false, bDone = false; bool operator==(const Caller&) const = default; };                 // somebody who has come in. Place: where their car stands before the shop, 255 for nowhere; bDone: it is finished and about to be driven home

	struct Home
	{
		Kind Is = Kind::Glass; int Lot = 0; std::string Name; Look Done; std::vector<Parked> Garage; std::array<std::string, 6> Photos; Rights Friends; Feats Won; /* what its owner has done, in every house of theirs */ // Photos: the owner's own pictures from the phone or the photo view, in the frames
		int Logo = 1, LogoInk = 0; bool bFrames = true; std::vector<Caller> Callers; /* only for the shop. bFrames: its name round the license plates of the player's own cars; Callers: not kept, Customs/ says who they are */
		static Home New(Kind K); void Set(Part P, int Choice); void Wear(const Theme& T); bool Fits(int SpotNr, Stand S) const;
	};

	// Everything one player owns. One house of each kind; a car stands in one place only, wherever that is.
	class Estate
	{
	public:
		std::vector<Home> Mine; Feats Won; int Add(Feat F, double Is, const std::string& Car, int Today); /* onto the walls of trophies; how many new ones */ Home* Find(Kind K); const Home* Find(Kind K) const; Home* Buy(Kind K);                     // Buy: nothing if they have one of it already. All free for now
		struct Place { Kind Is; int Spot = 0; bool bUnder = false; }; std::optional<Place> Where(const std::string& Car) const; bool Put(const std::string& Car, Place To); bool Take(const std::string& Car); // Put: from wherever it stood; what stood there goes where this one came from
		int Free(Kind K) const; int Fill(Kind K, const std::vector<std::string>& Cars);                                     // Fill: the cars that stand nowhere yet, best places first; how many found one
		bool Raise(Kind K, int Spot, double To); bool Stands(Kind K, int Spot, Stand On); // Raise: never down on the car below; Stands: a lift with a car below stays a lift
		std::string Text() const; void Read(const std::string& From);
	};
	std::vector<uint8_t> Pack(const Home& H, PeerId For); struct Heard { Home Is; uint8_t MayDo = 0; }; std::optional<Heard> Unpack(std::span<const uint8_t> From); // what one friend is told: how it looks and what they may do, not what others may

	// The lots, given out by the host. Whoever had one keeps it; if somebody else in the room has the same, the house stands on the next free one for as long as both are here.
	class Lots
	{
	public:
		static constexpr int Each = 12; int Ask(PeerId Who, Kind K, int Like); void Left(PeerId Who); std::optional<PeerId> At(Kind K, int Lot) const; int Of(PeerId Who, Kind K) const; // Ask: the lot they get, -1 if there is none; Of: -1 for none
	private:
		std::array<std::array<PeerId, size_t(Each)>, size_t(Kind::Count)> Owner{}; // 0: nobody
	};
}
