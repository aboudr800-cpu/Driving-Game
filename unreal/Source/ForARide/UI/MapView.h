// The whole map as a screen of its own: the land seen from above with the light from the north-west, water, heights, roads by kind, stations and the places worth a photograph, friends, police and oneself; closer and further away, and Enter to go to what the cursor holds.
// Plain C++, no Unreal; painted and tested by unreal/Tests/MapView.cpp. The browser game's src/map.js. Everything is triangles on a Sheet, no picture: the land comes in squares that are worked out a few at a time from the map's own heights, and are then kept.
#pragma once
#include <deque>
#include <optional>
#include <unordered_map>
#include "Driving/RideMap.h"
#include "UI/Sheet.h"

namespace Ride
{
	enum class MapSort : uint8_t { Gas, Photo, Food, Friend, Road };                                   // what a place is; Road: anywhere on a road
	struct MapPlace { std::string Name; MapSort Sort = MapSort::Gas; double X = 0, Z = 0; int Point = 0, Side = 1; std::optional<Place> Own; }; std::vector<MapPlace> PlacesOf(const std::string& MapName, const RideMap& Map); // Point, Side: for RideMap::OnRoad
	struct MapFriend { std::string Name; double X = 0, Z = 0, Yaw = 0; uint32_t Paint = 0x2f9bff; int Nr = 0; bool bTalks = false; };                                                                  // Nr as in Party
	struct MapState { double X = 0, Z = 0, Yaw = 0; std::vector<MapFriend> Friends; std::vector<std::array<double, 3>> Police; bool bFinish = false; double Fx = 0, Fz = 0; bool bPad = false, bMiles = true, bMayGo = true; std::string Why, Says; };  // Police: x, z, yaw of those that are after somebody; bMayGo: false while one may not be put elsewhere, and Why; Says: a few words for the upper right, such as the time and the weather

	class MapView
	{
	public:
		MapView(const RideMap& Of, const std::string& Name); bool bOpen = false; void Toggle(const MapState& M); void Warm(int Tiles = 2); // Warm: once a picture while driving, so that the land is there when the map is opened; it stops by itself
		enum class Key : uint8_t { Accept, Back, Closer, Further, Next, Last, Me }; enum class Asks : uint8_t { Nothing, Go, Closed }; Asks Take(Key K); // Next, Last: from place to place. Go: to Goal()
		Asks Mouse(double X, double Y, bool bDown, double Wheel); void Stick(double X, double Y, double In, double Dt); // once a picture: where the pointer is in the sheet's measure, whether the button is held, notches of the wheel (up is closer); or the left stick, right and down, and the right one, up is closer: then the cursor stays in the middle and the land moves
		struct Aim { MapSort Sort = MapSort::Gas; std::string Name; Place At; double X = 0, Z = 0; int Friend = 0; }; const std::optional<Aim>& Goal() const { return Held; } // Friend: put the car beside that one (Party::Beside); otherwise At is where it goes
		void Draw(Sheet& S, const MapState& M, double Dt); double Shown = 0; int Pending() const { return Wanting; } size_t Kept() const { return Tiles.size(); }
	private:
		struct Tile { std::vector<float> At; std::vector<uint32_t> Colour; std::vector<std::array<uint16_t, 3>> Threes; std::vector<std::array<float, 4>> Heights, Shore; uint32_t Used = 0; }; // At: x and z of each corner; Heights and Shore: short lines, from and to
		static int64_t KeyOf(int L, int I, int J) { return (int64_t(L) << 48) ^ (int64_t(uint32_t(I) & 0xFFFFFF) << 24) ^ int64_t(uint32_t(J) & 0xFFFFFF); } void Make(int L, int I, int J); void Land(Sheet& S, int L, int Most); void Roads(Sheet& S, double U); Ink Ground(double H, double Dx, double Dz, double X, double Z) const;
		Spot2 To(double X, double Z) const { return {Mid.X + (X - Cx) * Scale, Mid.Y + (Z - Cz) * Scale}; } void Hold(const std::optional<Aim>& What, bool bGlide); void Around(); void Zoom(double By, const Spot2* At); std::optional<Aim> Near(double X, double Z, double Reach) const; void Pin(Sheet& S, const MapPlace& P, Spot2 At, double R, double On) const; void Card(Sheet& S, const MapState& M, double U, double Dt);
		const RideMap& Map; std::string Name; std::vector<MapPlace> Places; std::vector<std::pair<std::string, int>> Names; std::vector<RideMap::Name> Areas; std::vector<MapFriend> Crew; double X0 = 0, X1 = 0, Z0 = 0, Z1 = 0, Miles = 0; std::unordered_map<int64_t, Tile> Tiles; std::deque<std::array<int, 3>> Ahead; int Wanting = 0; uint32_t Round = 0;
		Spot2 Mid{960, 540}; double Scale = .1, Fit = .1, Now_ = 1, Want = 1, Cx = 0, Cz = 0, Gx = 0, Gz = 0, Wide = 1920, High = 1080, Time = 0, Came = 1; bool bGlides = false, bMouse = false, bWas = false, bMoved = false; Spot2 Down, Pointer{-1, -1}; std::optional<Aim> Held, Over; struct Target { double X0, Y0, X1, Y1; } Button{0, 0, 0, 0}; double Mx = 0, Mz = 0; struct { bool bOn = false; Spot2 At; double X = 0, Z = 0; } Fixed;
	};
}
