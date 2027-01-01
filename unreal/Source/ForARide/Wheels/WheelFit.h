// The workshop's rules: what fits under each car, how far every setting goes and why, the ready-made setups, and the body kits. A copy of the browser game's wheelFit.js and setups.js, held against them by tools/unreal/match_wheels.mjs. Its tables are in Fit.inc.
#pragma once
#include <array>
#include <optional>
#include <string>
#include <vector>

namespace Ride
{
	enum class Tire { Street, Semi, Track, Drift, Drag, Slick }; // Slick: only from the dyno's parts, never on a card of the garage
	struct RimEnd { double Size = 20, Width = 10, Concave = .7, Spacing = 0, Camber = 0; Tire Kind = Tire::Street; double Stretch = 0; bool operator==(const RimEnd&) const = default; }; // inches, inches, 0 to 1, mm, degrees, 0 to 1
	struct RimSet { int Style = -1; std::array<RimEnd, 2> End; bool operator==(const RimSet&) const = default; }; // Style: which of RimStyles(), -1 for none in particular; front and rear
	struct FitWith { bool bWide = false, bLowered = false; int Kit = -1; bool operator==(const FitWith&) const = default; }; // the parts fitted that matter here; Kit: which of Kits()

	struct RimStyle { std::string Id, Name, Group; int Finish; double P, Deep; int Thick; double R0, R1, Inset; bool bMulti, bLock, bClosed; }; // bLock: held by a single nut. bClosed: a face with hardly any openings
	struct RimFinish { std::string Id, Name; int Color; double Metal, Rough, Coat, Haze; bool bTurned; double Pull, Grain, Candy, Flake; int Pocket, Cloth; }; // Pocket: the finish below the front of the face. Cloth: 1 woven carbon, 2 forged carbon
	struct BodyKit { std::string Id, Car, Name, Note; std::array<double, 2> Flare; double Arch[2][2]; double Room; std::array<double, 2> Spacers; double Nose, Mass, Width, Grip, DragArea, Downforce, RearDownforce; };
	const std::vector<RimStyle>& RimStyles(); const std::vector<RimFinish>& RimFinishes(); const std::vector<BodyKit>& Kits(); int StyleNamed(const std::string& Id);

	struct Limit { double Min = 0, Max = 0; const char* WhyMin = nullptr; const char* WhyMax = nullptr; };
	struct EndLimits { Limit Size, Width, Concave, Spacing, Camber, Stretch; };
	struct Corner // everything the shapes and the handling need to know about one wheel; metres and radians, z = 0 the middle of the rim, +z out of the car
	{
		double R = 0, TireWidth = 0, TireWall = 0; std::array<double, 4> Well{}; double RimR = 0, Size = 0, RimWidth = 0, Lip = 0, Face = 0, Depth = 0, Hub = 0, X = 0, Camber = 0, BrakeScale = 1, BrakeZ = 0;
		double ClearArch = 0, ClearInner = 0, ClearBrake = 0, ClearSteer = 0, Poke = 0, Gap = 0, Drop = 0, Lock = 0; std::vector<std::string> Notes; // ClearSteer and Lock: front only
	};

	int CarNr(const std::string& Id); // -1 when it is not one of ours
	std::array<double, 2> ArchOf(int Car, int End); // the opening a tire is seen in: how high above the road its middle lies at the factory's height, and its radius
	std::array<RimEnd, 2> StockEnds(int Car);
	RimSet CleanRims(int Car, const RimSet& Asked, const FitWith& With = {}); // only what can be built, as close as possible to what was asked
	Corner CornerOf(int Car, const RimSet* Rims, int End, const FitWith& With = {}); // Rims: null for the car as it came
	std::array<Corner, 2> OwnCorners(int Car); // the wheels the car came with, as they are drawn: how far they lean. Their models lie straight on the axle since tools/unreal/tires.py, or they would wobble as they turn
	EndLimits LimitsOf(int Car, const RimSet& Rims, int End, const FitWith& With = {});

	extern const char* const SetupNames[5]; extern const char* const SetupNotes[5];
	struct Setup { RimSet Rims; double Ride = 0; int Face = -1, Lip = -1, Barrel = -1, Bolts = -1; }; // Ride: mm above (+) or below (-) the factory's height; the finishes of its own rims, -1: as the style has them
	Limit RideLimits(int Car, const RimSet* Rims, const FitWith& With = {});
	RimSet Flush(int Car, RimSet Rims, int End, double Poke, const FitWith& With = {}); // moves the wheels of one end until the tire stands Poke mm past the arch, or as near as fits
	Setup ReadySetup(int Car, int Which, const RimSet* Keep = nullptr, const FitWith& With = {}); // Keep: the rims the player has; then only sizes, stance and tires change
	RimSet Fresh(int Car, int Style, const FitWith& With = {}); // how new rims go on a car: its own sizes, filling the arches
}
