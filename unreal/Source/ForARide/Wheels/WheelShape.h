// The shapes of one wheel for any settings: rim, bolts, brake and tire. A copy of the browser game's rimShape.js, rimKit.js and tireKit.js, held against them by tools/unreal/match_shapes.mjs.
// A style's face is drawn once for a 20 inch rim (unreal/Data/Rims/<id>.rim) and bent here, exactly, to any depth and size; everything else is turned on a lathe. Metres; the wheel turns about z, +z points out of the car, y up, z = 0 the middle of the rim.
#pragma once
#include "Wheels/WheelFit.h"
#include <cstddef>
#include <cstdint>
#include <memory>

namespace Ride
{
	// Cut: how far below the front of the face, mm. Light: how much of the surroundings the spot sees, 0 to 1. Tint, Metal, Rough, Coat: what small parts are made of; a Tint below 0 leaves it to the finish that was picked.
	struct WheelPoint { float X, Y, Z, Nx, Ny, Nz, U = 0, V = 0, Cut = 0, Light = 1, Tint[3] = {-1, 0, 0}, Metal = 0, Rough = 0, Coat = 0; };
	enum class WheelPart { Face, Lip, Barrel, Bits, Disc, Caliper, Side, Tread, Back, Many };
	struct WheelPiece { std::vector<WheelPoint> Points; std::vector<int32_t> Corners; };
	struct WheelMesh { std::array<WheelPiece, size_t(WheelPart::Many)> Of; WheelPiece& operator[](WheelPart P) { return Of[size_t(P)]; } const WheelPiece& operator[](WheelPart P) const { return Of[size_t(P)]; } size_t Triangles() const { size_t N = 0; for (const WheelPiece& P : Of) N += P.Corners.size() / 3; return N; } };

	class RimFace // a style, ready to be bent
	{
	public:
		bool Read(const uint8_t* Data, size_t Size); // a .rim
		double Depth = 0, P = 0, R0 = 0, R1 = 0, BoltsAt = 0, ClampAt = 0, ValveR = 0, ValveDeg = 0, Inset = 0, Valve = 0; bool bMulti = false, bLock = false, bSwept = false; int Bolts = 0, Clamps = 0; // Valve: the angle at which it sits, between two spokes
		void Bend(double ToDepth, double D, double FaceZ, WheelPiece& Out) const;
		double BackAt(double R, double ToDepth) const;
	private:
		std::vector<double> Back; double BackFrom = 0, BackStep = 1; std::vector<std::array<float, 6>> At; std::vector<std::array<float, 7>> Is; std::vector<int32_t> Faces; double Gap() const; // Is: radius, cos, sin, weight, its slope, cut, light
	};
	class Caliper { public: bool Read(const uint8_t* Data, size_t Size); WheelPiece Left, Right; };

	struct WheelLook { int Face = -1, Barrel = -1, Lip = -1, Bolts = -1; bool operator==(const WheelLook&) const = default; }; // finishes from RimFinishes(), -1: as the style has them
	struct WheelFinishes { int Face, Barrel, Lip, Bolts; }; WheelFinishes FinishesOf(int Style, const WheelLook& Look); // what is really put on. Lip -2: fresh from the lathe; Bolts -2: plain steel
	void Linear(int Color, float Out[3]);

	// The whole wheel. bRight: for the right side of the car, where whatever has a direction is a mirror image and whatever carries letters is not.
	void BuildWheel(const RimFace& Face, const Caliper* Brakes, int Style, const Corner& C, const RimEnd& End, const WheelLook& Look, bool bRear, bool bRight, WheelMesh& Out);
	std::string TireSize(Tire Kind, double R, double RimR, double Width); // as it is written on the wall
	struct TireKind { std::string Id, Brand; std::array<double, 5> Shape; double D, S; int P, N; std::vector<std::array<double, 2>> Skew; std::vector<std::array<double, 3>> Grooves; std::vector<std::array<double, 5>> Slots; std::array<double, 2> Cut; double L; std::vector<std::array<double, 4>> Bulge; std::vector<std::array<double, 2>> Stretchy; std::array<double, 3> Size; int Paint; };
	const std::vector<TireKind>& TireKinds(); const TireKind& ShapeOf(Tire Kind); // TireKinds: those of the garage's cards; ShapeOf: any, the slick among them
}
