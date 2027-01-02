// A sheet of shapes and lettering to lay over the picture: nothing but coloured triangles with soft edges, so it is sharp at any size and the same everywhere. Plain C++; RideOverlay hands it to Unreal.
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>
#include "../Driving/RideMath.h"

namespace Ride
{
	// A whole number on a display: it goes on only when the value has clearly left it, or it would flicker between two.
	struct Reading { double Is = 0; double Of(double V) { if (std::abs(V - Is) > .6) Is = std::round(V); return Is; } };
	struct Ink { double R = 1, G = 1, B = 1, A = 1; Ink Faded(double By) const { return {R, G, B, A * By}; } }; // as on a screen, 0 to 1
	struct Spot2 { double X = 0, Y = 0; };
	enum class Face : uint8_t { Dash, Plain, Strong, Medium };                                                      // Michroma, Barlow Condensed upright, slanted, and upright a little lighter

	class Sheet
	{
	public:
		struct Corner { float X, Y; uint8_t R, G, B, A; float U = .5f, V = .5f; };
		struct Run { int Picture; uint32_t End; };                                                              // triangles up to End are drawn with this picture, or with plain colour below 0
		std::vector<Corner> Corners; std::vector<uint32_t> Index; std::vector<Run> Runs; double Wide = 1920, High = 1080, Pixel = 1; double Fade = 1; bool bEven = false; /* all ten figures as wide as the widest, for a number that changes while one looks: a narrow 1 made a speed jump from side to side */ // Pixel: one dot of the screen in the sheet's own measure; Fade goes over everything drawn from then on

		void Clear(double W, double H, double Dot) { Corners.clear(); Index.clear(); Runs.clear(); Wide = W; High = H; Pixel = Dot; Fade = 1; }
		void Fill(const std::vector<Spot2>& Outline, const Ink& C) { Fill(Outline, C, C, 0, 1); }                  // must bulge outwards everywhere
		void Fill(const std::vector<Spot2>& Outline, const Ink& Top, const Ink& Bottom, double Y0, double Y1);     // one colour running into another
		void Band(Spot2 Mid, double From, double To, double R0, double R1, const Ink& C, const Ink* Outer = nullptr); // part of a ring; degrees from the left, clockwise
		void Line(const std::vector<Spot2>& P, double Width, const Ink& C, bool bClosed = false);
		void Box(double X, double Y, double W, double H, const Ink& C, double Round = 0, double Slant = 0);        // Slant: how far its top leans to the right
		double Text(Face F, double X, double Y, double Size, const std::string& S, const Ink& C, double Align = 0, double Stretch = 1, double Heavy = 0, double Lean = 0, double Apart = 0); // Y is the foot of the letters, Align 0 left, .5 middle, 1 right, Apart more room between them, in parts of their size; gives back the width
		void Shade(double X, double Y, double W, double H, const Ink& A, const Ink& B, const Ink& C, const Ink& D);  // one colour at each corner, running into one another: top left, top right, bottom left, bottom right
		void Picture(int Nr, double X, double Y, double W, double H, const Ink& C, Spot2 From = {0, 0}, Spot2 To = {1, 1}); // From and To: which part of it
		double LongOf(Face F, double Size, const std::string& S, double Stretch = 1, double Apart = 0) const; static double Width(Face F, double Size, const std::string& S, double Stretch = 1, double Apart = 0); void Clip(size_t From, double X, double Y, double W, double H); /* From: how long Index was when what is to be cut began; not for pictures */ void Finish(); // Finish: once, when all is drawn

	private:
		void Shape(int Nr, double X, double Y, double Size, const Ink& C, double Stretch, double Heavy, double Sk);
		uint32_t Put(double X, double Y, const Ink& C); void Soft(const std::vector<Spot2>& Ring, double Grow, const Ink& C, std::vector<uint32_t>& Inner);
	};
}
