// What a house looks like: which models stand where, which materials they wear, which lamps burn and in what light, and everything that moves: leaves of doors, lifts, turntables, the elevator, the fish.
// Reads Data/home_parts.txt, which tools/unreal/houses/build_houses.py writes. Plain C++, no Unreal; tested by unreal/Tests/Dress.cpp.
// Places are in Unreal's axes but in metres, in the house's own measure: X is the plan's -z, Y its x, Z up.
#pragma once
#include <map>
#include <set>
#include "Homes/Place.h"

namespace Ride::Homes
{
	struct Pose { double X = 0, Y = 0, Z = 0, Qx = 0, Qy = 0, Qz = 0, Qw = 1, Sx = 1, Sy = 1, Sz = 1; Pose operator*(const Pose& In) const; Vec Point(const Vec& P) const; }; // A * B: B, which stands in A. Vec here: Unreal's X, Y, Z
	Pose Standing(double X, double Z, double Y, double Turn); // from the plan's measure: Turn as a car's or a wall's in the plan, 0 looks along +z

	struct Bulb { bool bSpot = false; Vec At, Way, Up; double Sx = 0, Sy = 0, Power = 0, Red = 1, Green = 1, Blue = 1, Angle = 170; }; // Up: along Sx
	struct Tone { double Red = 1, Green = 1, Blue = 1, Bright = 1; }; Tone ToneOf(const Glow& G); Tone PartyTone(double Clock, int Lamp, double Beat);                                          // what the light somebody has set does to every lamp and everything that glows
	struct Thing { std::string Mesh; Pose At; }; struct Set { std::vector<Thing> Things; std::vector<Bulb> Bulbs; };

	class Parts
	{
	public:
		bool Read(const std::string& Text); const std::set<std::string>& Meshes() const { return All; }                         // Meshes: every model there is, without SM_Ho before it
		Set Bare(Kind K) const; Set Of(Kind K, Part P, const Look& L, const std::string& Name, int Logo = 0) const;              // Bare: what is always there; Of: what is there because of one choice. Name: on the garage's wall; Logo: of the shop, left of it
		const std::string& Wears(const std::string& Slot, const Look& L) const;                                                // the material for a slot like @walls; any other slot wears what it is called
		Set Place(Kind K, int Nr, const Parked& Is, const std::string& Line, const std::string& Under) const;                    // what stands with a car: posts, ring, stage, the plate with its name and its figures
		Set Cups(Kind K, const Look& L, const Feats& Won) const;                                                                // what stands on the wall of trophies, if there is one: a plate at each of its 27 places, and whatever has been won
		std::vector<Thing> Moving(const Site& S, const Home* H) const;                                                         // the same things in the same order as long as nothing is chosen anew
		std::vector<Thing> Write(const std::string& Text, const std::string& Style, double High, double Most) const;             // letters side by side, middle at 0, along Y, read from the front; Most: how wide they may get

		std::set<std::string> Every() const { std::set<std::string> S; for (const auto& [K, V] : Skins) S.insert(V); return S; }     // Every: each material one can choose, to have them all in memory before they are asked for
	private:
		struct Group { bool bMesh = false; Set In; }; void Add(Set& To, const std::string& Group, const Pose& At) const; std::map<std::string, Group> Groups; std::map<std::string, std::string> Skins; struct Row { std::string Choice, Mesh; Pose At; }; std::map<std::pair<int, int>, std::vector<Row>> Rows; std::array<double, 128> Wide{}; std::set<std::string> All;
	};
	bool IsFish(const std::string& Mesh); Pose Swims(const Thing& Fish, int Nr, double Clock);                                  // where a fish is now: up and down its own bit of water, a shoal all together
}
