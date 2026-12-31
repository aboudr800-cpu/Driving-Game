// Where things sit on every car for the effects: lamps, exhaust pipes, hazard lights and the tubes of the underglow; and where a car stands in the picture. Measured on the models by the browser game (src/shapes.js, src/hazards.js, the sums of src/lights.js); tools/unreal/export_effects.mjs writes Spots.inc.
// Plain C++, no Unreal; tested by unreal/Tests/Effects.cpp. Metres on the car: x to the right, y above the ground, z backwards from the middle between the axles.
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>
#include "Driving/CarPhysics.h"

namespace Ride
{
	struct CarSpots { std::string Id; std::vector<Vec> Front, Rear, Tips, Hazard; Vec Blows{0, .06, 1}; bool bSingle = false, bHot = false; double Wild = 0; }; // the left and the right side are alike, but for a car whose pipes are bSingle. Hazard: front, rear, on the left. Blows: which way the pipes point. bHot: burns white and blue. Wild: how many sparks
	const CarSpots* FindSpots(const std::string& Id); // nullptr: a car nobody has measured
	const CarSpots* SpotsOf(const CarSpec& Car); // the same, for how it is fitted out: with turbos its pipes end elsewhere

	// A car as it is drawn: the spot on the ground in the middle between its axles, and how it is turned.
	struct CarFrame
	{
		Vec At; Quat Turn; Vec Of(const Vec& Spot) const { return At + Turn.Turn(Spot); } Vec Dir(const Vec& Way) const { return Turn.Turn(Way); } Vec In(const Vec& World) const { return Quat{-Turn.X, -Turn.Y, -Turn.Z, Turn.W}.Turn(World - At); }
		static CarFrame From(const CarPhysics& Car, double Between = 1); // between the driving model's last two steps
		static Quat Turned(const Vec& Right, const Vec& Up, const Vec& Back); // the turn that has these for its axes
	};

	// What a tyre does to the road at this moment.
	struct TyreSpot
	{
		Vec At, Normal{0, 1, 0}, Vel, Across{1, 0, 0}, Ahead{0, 0, -1}; double Slide = 0, Load = 1, Half = .13, Spin = 0, Slip = 0; bool bOn = false, bPaved = true, bFront = false; // Vel: of the car. Slide: 0 to 1; Load: next to what it carries standing; Half: half its width; Spin: how much faster than the road its surface runs, metres a second, below 0 when it is locked
		static TyreSpot From(const CarPhysics& Car, int Wheel, double Stands = 0); // Stands: how far from the middle this wheel is drawn, 0 where the driving model has it
	};

	// The hazard lights as they are seen from Eye. See: 0 when the car's own body hides one, 1 seen straight on.
	struct HazardLamp { Vec At, Out; double See = 0; };
	std::vector<HazardLamp> HazardLamps(const CarSpots& Car, const CarFrame& Where, const Vec& Eye);

	// Underglow: a tube of light round the underside, .2 m above the road, drawn in towards nose and tail. Four strips that shine down and outwards stand for it: they cannot reach the cabin or the car's own doors.
	struct GlowStrip { Vec At, Out; double Long = 1; }; // on the car; Out: which way it faces, seen from above
	std::array<GlowStrip, 4> GlowStrips(double Width, double Length); // right, left, nose, tail
	double GlowPower(double Far, double Dark); // fades from 150 to 200 m; brighter where it is dark, as the eye opens up
}
