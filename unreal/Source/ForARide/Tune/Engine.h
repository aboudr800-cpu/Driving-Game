// The engine bay: parts that are really fitted, the engine computer's map, and the dyno that shows what comes of them. Power is never written down: it follows from how much air the engine gets, how well it burns and what it loses, so that two people with the same car and the same parts end up with different power, and whoever measures and tries again is faster.
// The same sums for every car, also for one that is added tomorrow: MotorOf guesses what is not in its table. As it came, an engine makes exactly what Cars.inc says. Plain C++, no Unreal; tested by unreal/Tests/Engine.cpp.
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>
#include "Driving/CarSpec.h"

namespace Ride::Bay
{
	enum class Breath : uint8_t { Plain, Turbo, Blower }; // how it gets its air as it came
	struct Motor { double Litres = 3; double Squeeze = 9.5; Breath How = Breath::Plain; double Boost = 0; double Strong = 0; std::string Says; }; // Litres: a rotary counts twice, as racing rules do. Squeeze: compression. Boost: bar over the air outside. Strong: newton metres that block and rods stand for long
	Motor MotorOf(const CarSpec& Stock);

	enum class Slot : uint8_t { Block, Pistons, Head, Cam, Charger, Cooler, Fuel, Pump, Exhaust, Nitrous, Gearbox, Converter, Tires, Chassis, Weight, Swap, Intake, Control, Clutch, Diff, Axles, Steer, Brakes, Aero, Many }; // saved by number: new ones go to the end, and so do new parts within one
	struct Part { const char* Name; const char* Does; double Price; double Mass = 0; }; // Mass: kg more or less than what it replaces
	const std::vector<Part>& PartsFor(Slot S); const char* NameOf(Slot S); int Steps(Slot S); bool Same(const CarSpec& Stock, Slot S, int N); // the first is always what the car came with. Steps: how many of the first ones run from mild to wild, for who builds by how far they went. Same: this part would change nothing, as the car has it already

	constexpr int Bands = 4; extern const std::array<double, Bands> BandAt;       // where on the rev counter each number of the ignition map stands, as a share of the red line; in between it runs evenly
	struct Map // what a laptop can change, in the numbers a tuner would see
	{
		std::array<double, Bands> Spark{}; double Mix = .85, Boost = 0, Limit = 7000; // Spark: degrees before the top at full throttle. Mix: lambda, 1 burns everything, less is richer. Boost: bar asked for. Limit: rpm
		std::array<double, 10> ByGear{1, 1, 1, 1, 1, 1, 1, 1, 1, 1};                // how much of the boost each gear gets
		double Pressure = 18, Bar = 12;                                              // of the rear drag tires, psi; degrees at which the wheelie bar touches
		double Launch = 0, NitrousFrom = 4000, NitrousTo = 9000, NitrousAfter = 0;   // rpm on the line, 0 none; between which revs nitrous flows, and how many seconds after the start
		std::array<double, Bands> Taper{1, 1, 1, 1}; double Gearing = 1, Pops = 0;    // how much of the boost at each of the four speeds; the last gear in the chain next to the car's own, more is shorter; 0 to 1, how much it pops when the foot comes off
		bool operator==(const Map&) const = default;
	};
	struct Build { std::array<uint8_t, size_t(Slot::Many)> Parts{}; Map Is; bool bMapped = false; int Has(Slot S) const { return Parts[size_t(S)]; } bool Plain() const { for (const uint8_t P : Parts) if (P) return false; return !bMapped; } double Price() const; bool operator==(const Build&) const = default; std::string Text() const; void Read(const std::string& From); }; // bMapped: the player has a map of their own; otherwise it runs FactoryMap
	Map FactoryMap(const CarSpec& Stock); enum class Care : uint8_t { Safe, Street, Race }; Map ShopMap(const CarSpec& Stock, const Build& B, Care How = Care::Safe); CarSpec Hearted(const CarSpec& Stock, const Build& B); /* the car with another engine in it, if one was swapped, and nothing else done: what the sums here start from */ // as it came; and what a careful shop puts in for these parts: safe, and far from the most

	// One row of the dyno's paper.
	struct Row { double Rpm = 0, Nm = 0, Hp = 0, Boost = 0, Spark = 0, Knock = 0, Mix = 0, Heat = 0, Fuel = 0, Load = 0; }; // Boost: really there. Knock: degrees over what the fuel stands; the computer takes them out again, and more. Mix: what it really runs, leaner when the pumps give up. Heat: of the air going in, degrees C. Fuel: share of what the pumps can do. Load: share of what block and rods stand
	struct Sheet_ { std::vector<Row> Rows; double Hp = 0, HpAt = 0, Nm = 0, NmAt = 0, Knock = 0, Load = 0, Fuel = 0, Heat = -99; std::vector<std::string> Says; }; // the most of everything; Says: what the person at the dyno would shout
	Row Pull(const CarSpec& Stock, const Motor& M, const Build& B, double Rpm, bool bNitrous = false); Sheet_ Dyno(const CarSpec& Stock, const Build& B, bool bNitrous = false);
	void Finish(CarSpec& S, const CarSpec& Stock, const Build& B); // once everything else is fitted: tires that go with that much power, and gears long enough for it
	CarSpec Fitted(const CarSpec& Stock, const Build& B, bool bNitrous = false); // the car with that engine in it: torque, curve, red line, weight, gears. Give it a car as Cars() has it, before anything else is fitted
}
