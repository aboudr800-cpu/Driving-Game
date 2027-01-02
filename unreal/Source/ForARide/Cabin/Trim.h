// What a cabin is trimmed in: nine parts that each take a colour and a material, and ready sets that go together. Plain C++, tested by unreal/Tests/Trim.cpp. Which corner of a car belongs to which part: tools/unreal/cabin_zones.py; how the materials look: M_CarCabin in tools/unreal/unreal_cars.py.
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace Ride
{
	constexpr size_t TrimParts = 9; enum class TrimPart : uint8_t { Main, Insert, Dash, Wheel, Carpet, Roof, Inlay, Belts, Stitch };
	struct TrimName { std::string Name, Note; }; TrimName TrimNameOf(const std::string& Car, TrimPart P); bool HasTrim(const std::string& Car, TrimPart P); bool HasTrim(const std::string& Car); // some cars call a part something else, and some came without it
	// Weave: its picture T_Weave_<n>_M, -1 none; Tile: metres to one of it; Bump: how deep it feels; Tone: how much of its light and dark shows; Sheen: how much lighter it looks along its surface. Own: the colour it comes in, which the cards of other materials do not have
	struct Hide { const char* Name; int Weave; double Tile, Bump, Rough, Metal, Tone, Sheen; int Own; unsigned For; }; const std::vector<Hide>& Hides(); // For: a bit for each part it may cover
	std::vector<int> HidesFor(TrimPart P); bool bPainted(const std::string& Car, TrimPart P); // bare metal in the race car is painted, not covered
	struct Covered { int Ink = -1, Hide = 0; bool operator==(const Covered& O) const { return Ink < 0 ? O.Ink < 0 : Ink == O.Ink && Hide == O.Hide; } }; // Ink: as on a screen, -1: as the car came
	struct Trim
	{
		std::array<Covered, TrimParts> Of; bool operator==(const Trim&) const = default; bool Plain() const { for (const Covered& C : Of) if (C.Ink >= 0) return false; return true; }
		std::string Text() const; static Trim From(const std::string& T); // for the saved game and for friends; whatever comes in is made sound
	};
	struct TrimSet { const char *Id, *Name, *Note; std::array<Covered, TrimParts> Of; }; const std::vector<TrimSet>& TrimSets(); Trim Wearing(const std::string& Car, size_t Set); int SetOn(const std::string& Car, const Trim& T); // SetOn: the set it wears, -1 the car's own, -2 none of them
	const std::vector<uint32_t>& HideInks(); // the colours on the cards, from dark to light
	struct TrimNumbers { std::array<std::array<float, 4>, TrimParts> Tone{}, Feel{}, More{}; }; TrimNumbers NumbersOf(const std::string& Car, const Trim& T); // for the material: colour as light and whether it is on; weave, metres, depth, roughness; metal, tone, sheen
}
