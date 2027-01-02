// What the eye sees of a wheel that turns fast: its spokes run into one another. The front of the wheel is looked at once from outside and laid out as a strip, once round the wheel along U, from the hub to the lip along V; the material (M_RimSpin) smears that strip by as much as the wheel turns while an eye takes in one moment. So a slow wheel is hardly smeared, a fast one is a sheet one can see the brakes through, thick where there is much metal and thin where there is little, and no spokes ever seem to stand still or run backwards.
#pragma once
#include "Wheels/WheelShape.h"
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace Ride
{
	struct WheelBlur
	{
		static constexpr int Round = 512, Rows = 64; double R0 = 0, R1 = 0; // from this radius to that, metres
		std::array<float, size_t(Rows)> Z{}, Rough{}; // where the sheet lies along the axle, and how unevenly the metal faces there
		std::vector<uint8_t> Color, Is; // four bytes a spot, both times how much of it is metal and not gap. Color: sRGB, and how much; Is: which way it faces, round and outwards, how rough, how metallic
		bool Read(const uint8_t* Data, size_t Size); // a .spin of tools/unreal/wheel_spins.py: the wheels cars come with
		// The strip smeared by .02, .04 ... .32 of a turn and by a whole one, each below the last, for the material to go between; and that three times, for the flanks of the spokes that face one way round, for what faces outwards, and for the other flanks. One sheet for all of them would be dull: it is the flanks that catch the light. How much of each there is counts what the ones before it have hidden, so that laid one behind the other they are as thick as the metal is.
		// Twice Wide * High * 4 bytes, blue first as Unreal wants it. Where the metal faces, how rough and how metallic it is are those of the metal alone, not thinned by the gaps, and what differs too much to be one way of facing has gone into the roughness.
		static constexpr int Sides = 3, Steps = 6, Wide = Round / 4, High = Sides * Steps * Rows; static double StepArc(int Step) { return Step == Steps - 1 ? 1 : .02 * (1 << Step); }
		void Smeared(std::vector<uint8_t>& Colors, std::vector<uint8_t>& Kinds) const;
		explicit operator bool() const { return R1 > R0 && Color.size() == size_t(Round * Rows * 4) && Is.size() == Color.size(); }

		// How far a wheel turns while the eye takes in one moment, in turns; and how much of the sheet is there: it comes in over the sharp spokes, and once it is whole they are taken away.
		static double Arc(double Omega) { const double A = (Omega < 0 ? -Omega : Omega) * Moment / 6.283185307179586; return A > 1 ? 1 : A; }
		static double Shows(double Arc_) { const double K = Clamp((Arc_ - .06) / .08, 0, 1); /* from a good 9 mph on, whole at 22: below that the eye follows each spoke, and no picture shows them jump */ return K * K * (3 - 2 * K); }
		static constexpr double Moment = .03; // seconds
	private:
		static double Clamp(double X, double A, double B) { return X < A ? A : X > B ? B : X; }
	};
	WheelBlur BlurOf(const WheelMesh& M, int Style, const WheelLook& Look, double LipR); // of a wheel from the workshop: what of its face and its bolts can be seen from outside
}
