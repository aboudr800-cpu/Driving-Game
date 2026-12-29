// Paints the car's touchscreen: what Cabin/ScreenPages has laid out, in the car maker's own type, colours, symbols and covers, as triangles on a UI/Sheet. Plain C++, no Unreal. A copy of the browser game's src/screenDraw.js; unreal/Tests/Screen.cpp makes pictures of it.
#pragma once
#include "Cabin/ScreenPages.h"
#include "UI/Sheet.h"

namespace Ride
{
	struct ScreenInks { Ink InkIs, Dim, Card, Rim, Field, Over, Rail, Dark, Black, Top, Low, Go, GoBright, OnGo, Lit, LitLine, Row; const Ink& Named(const std::string& N) const; }; ScreenInks InksFor(uint32_t Hot, uint32_t Bright, uint32_t On, bool bNight); // Hot and Bright: the colour the player gave to the menu; On: what reads best on top of it
	constexpr uint32_t DashHot = 0xff6a3a, DashBright = 0xff875f, DashOn = 0x1a0b06;
	struct ScreenArt { ScreenInks Inks; std::string Pressed, Ring, Title; int Cover = -1; double Beat = 0, Hue = 0; }; // Pressed: the button under a finger; Ring: the one marked by a controller; Cover: the picture of what is playing, or -1: one is painted from its name
	void PaintScreen(Sheet& S, const ScreenSheet& What, const ScreenArt& Art, double Left, double Top, double Zoom); // onto a sheet that has been cleared; Left, Top: where the pages begin; Zoom: points to dots
	void PaintIcon(Sheet& S, const std::string& Kind, double X, double Y, double R, const Ink& C); void PaintCover(Sheet& S, const std::string& Name, double X, double Y, double W, double H); Ink HueInk(double Degrees, double Sat, double Light, double A = 1); // a cover for a song that came without one: always the same for the same song, and no two alike
}
