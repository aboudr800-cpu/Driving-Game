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
	struct Mods { int Engine = 0; bool bExhaust = false, bWing = false, bWide = false, bLowered = false, bWheels = false, bSplitter = false, bSkirts = false, bHood = false, bRoof = false; };

	struct CarSpec
	{
		std::string Id, Name, Note;
		double Mass = 0, Wheelbase = 0, Track = 0, FrontWeight = .5, CgHeight = 0, Length = 0, Width = 0, Height = 0, WheelRadius = 0;
		double Torque = 0; Curve Pull; double Idle = 0, Redline = 0; std::vector<double> Gears; double Reverse = 0, Final = 0, ShiftTime = 0, FrontDrive = 0, DiffLock = 0;
		double DragArea = 0, Downforce = 0, Grip = 0, RearGrip = 0, Ride = 0, Brake = 0, SteerLock = 0;
		double Nose = .1, Swing = 1.2, LoadSense = .1, Slide = 0, Bite = 0, WheelInertia = 1.6, RearDownforce = 0, Drop = 0;
		std::vector<double> Tuning; std::optional<Swap> Big; std::vector<int> Paints; Mods Usual; std::array<double, 3> Eye{};
		double SoundBright = 1, SoundWhistle = 0, SoundGain = 1, SoundLoud = 1, SoundPops = .4;
		std::vector<Pair> HalfOutline; // seen from above, front to back on the right: x, z from the middle between the axles

		std::vector<Pair> Hull() const; // the whole outline, from the centre of mass
		double Horsepower() const;
		CarSpec Fitted(const Mods& Parts) const;
	};

	const std::vector<CarSpec>& Cars();
	const CarSpec* FindCar(const std::string& Id);
}
