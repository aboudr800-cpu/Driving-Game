// The figures of a car, and what each part or tune does to them. The cars themselves are in Cars.inc, written by tools/unreal/export_cars.mjs.
#pragma once
#include <array>
#include <optional>
#include <string>
#include <vector>

namespace Ride
{
	using Pair = std::array<double, 2>;
	struct Curve { std::vector<Pair> Points; double At(double X) const; };
	struct Swap { std::string Name; double Torque = 0, Redline = 0; Curve Pull; bool bDrift = false; };
	// What is on an axle now, next to what the car came with: 1 is as before, 0 nothing extra. Worked out in Wheels/Handling.cpp, which says what each one means.
	struct TireNow { double Lat = 1, Long = 1, Pull = 1, Slip = 1, Grab = 1, Slide = .84, Sharp = 1, Sense = 1, Relax = 1, Lag = 0, Trail = 1, Late = 1, Wet = 0, Dirt = 1, Outer = 1, Inner = 1, Even = 1, Thrust = 0, Tram = 0, Harsh = 1, Size = 1, Broad = 1, Inertia = 1, Mass = 0, Wide = 0; };
	struct SpringsNow { double Spring = 1, Bump = 1, Rebound = 1, Bar = 1, Height = 0, Toe = 0; bool operator==(const SpringsNow&) const = default; }; // one axle's suspension next to the car's own: springs, dampers pushed in and drawn out, anti-roll bar as so many times as firm; Height: metres higher; Toe: radians, front edges in (+) or out (-). The browser game does not have this; as it stands here nothing changes
	// What a car built for the drag strip has more than others (Tune/Engine fits it). As it stands here nothing changes; the browser game does not have it.
	struct StripNow { double Stall = 0; bool bByGear = false; std::array<double, 10> ByGear{}; double Nitrous = 0, NitrousFrom = 0, NitrousTo = 0, NitrousAfter = 0; double Hold = 1, Warm = 0, Lifts = 0, Bar = 0; }; // Stall: rpm at which it is held on the line and pulls away; ByGear: share of the engine's force in each gear; Nitrous: hp, between which revs, seconds after the start. Hold: how much better its rear tires pull once warm; Warm: how much a cold one loses; Lifts: 0 to 1, how freely the nose comes up; Bar: radians at which the wheelie bar touches
	struct KitWeight { double Width = 0, Grip = 1, Mass = 0, DragArea = 0, Downforce = 0, RearDownforce = 0, Nose = .1, Track = 0; bool bTurbos = false; }; // what a body kit does to a car. bTurbos: two big turbos on an engine that had none. Track: its spacers, for as long as no other rims are on

	struct Mods { int Engine = 0; bool bExhaust = false, bWing = false, bWide = false, bLowered = false, bWheels = false, bSplitter = false, bSkirts = false, bHood = false, bRoof = false; double Ride = 0; std::optional<KitWeight> Kit; }; // Ride: mm above (+) or below (-) the factory's height

	struct CarSpec
	{
		std::string Id, Name, Note, Heart, Voice; /* Heart: which engine was swapped in, empty its own; Voice: whose recordings it sounds like then (Tune/Engine) */ bool bPrize = false; // bPrize: only to be won, on the casino's big wheel
		double Mass = 0, Wheelbase = 0, Track = 0, FrontWeight = .5, CgHeight = 0, Length = 0, Width = 0, Height = 0, WheelRadius = 0;
		double Torque = 0; Curve Pull; double Idle = 0, Redline = 0; std::vector<double> Gears; double Reverse = 0, Final = 0, ShiftTime = 0, FrontDrive = 0, DiffLock = 0;
		double DragArea = 0, Downforce = 0, Grip = 0, RearGrip = 0, Ride = 0, Brake = 0, SteerLock = 0;
		double Nose = .1, Swing = 1.2, LoadSense = .1, Slide = 0, Bite = 0, WheelInertia = 1.6, RearDownforce = 0, Drop = 0;
		std::vector<double> Tuning; std::optional<Swap> Big; std::vector<int> Paints; Mods Usual; bool bTurbos = false; /* the turbo kit is on: it throws long flames */ std::array<double, 3> Eye{}, Hood{}; double Column = 0; // eyes at the wheel and over the hood, x right, y up, z back, from the ground between the axles; Column: how much higher the steering wheel is set, so that the dials show through it
		double SoundBright = 1, SoundWhistle = 0, SoundGain = 1, SoundLoud = 1, SoundPops = .4;
		std::array<TireNow, 2> Tires; std::array<SpringsNow, 2> Springs; StripNow Strip; std::array<double, 2> Tracks{}; double Scrub = 0; // front and rear; Tracks 0: as Track says
		std::vector<Pair> HalfOutline; // seen from above, front to back on the right: x, z from the middle between the axles

		std::vector<Pair> Hull() const; // the whole outline, from the centre of mass
		double Horsepower() const;
		CarSpec Fitted(const Mods& Parts) const;
	};

	const std::vector<CarSpec>& Cars();
	const CarSpec* FindCar(const std::string& Id); size_t CarsForAll(); // how many of the first cars anybody may drive: the prize cars come after them
}
