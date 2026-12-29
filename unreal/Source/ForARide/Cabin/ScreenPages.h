// What stands where on the car's touchscreen: every page, for every shape of screen, seen from the seat or leaning in. Only places, sizes, words and what a press does; Cabin/ScreenPaint draws it, Cabin/Dash carries out the presses.
// Everything is measured in points. From the seat one point is one pixel of a 1080p picture, so 16 points of text arrive as 16 pixels in every car, however small its screen: there is simply room for less. Leaning in, the same pages get far more points to stand on, and show more.
// A copy of the browser game's src/screenPages.js; tools/unreal/match_cabin.mjs holds the two against each other.
#pragma once
#include <map>
#include "Cabin/CabinState.h"

namespace Ride
{
	struct ScreenShape { const char* Car; double Wide, High, PadX, PadY, Seat; }; const ScreenShape& ScreenOf(const std::string& Car); constexpr double ScreenNear = 1.9; // drawing units, how much of them the frame covers at each side, and how many make one pixel from the seat; and in a point when leaning in
	struct Deed { std::string What, On = {}; double Value = 0; bool operator==(const Deed&) const = default; }; // for example {"page", "music"}, {"set", "Color", 0xff3a28}, {"go", "", 1}
	struct Slide { double X = 0, W = 0, Min = 0, Max = 1, Step = 0, V = 0, By = 0; };
	struct Tap { std::string Key; double X, Y, W, H; Deed Does; bool bSlides = false, bRow = false; Slide S; };
	struct Piece_
	{
		enum Kind : uint8_t { Box, Text, Icon, In, Out, Tile, Row, Slider, Switch, Clock, Cover, Name, Words, Beat, Dot, Pane, Clip, End, Bar, Say } T = Box;
		double X = 0, Y = 0, W = 0, H = 0, R = 0, Px = 0, Small = 0, K = 0, From = 0, At = 0, Max = 0; std::string S, Sub, Col, Line, Key; int Align = 0, Heavy = 500, Lines = 0; bool bOn = false, bHot = false, bThin = false, bEven = false, bDim = false, bUp = false, bDown = false; int64_t Rgb = -2, Mine = -1; // Align: 0 left, 1 middle, 2 right. Rgb: -1 the picker's ring of all colours. Lines: 0 as many as fit
		bool operator==(const Piece_&) const = default;
	};
	struct Knob_ { double V = 0, Min = 0, Max = 1, Step = .1, Base = 0; };
	struct ScreenSong { std::string Title, Artist; bool bOn = false, bBad = false, bGroup = false; };
	struct ScreenNow // everything the pages show, as plain values
	{
		double W = 400, H = 200, Scroll = 0; bool bLean = false, bRight = false, bVideo = false, bListing = false, bIdle = false; std::string Page = "home", Hover, Clock = "9:41", Half = "PM", Says; const CabinState* Lights = nullptr; std::optional<HueSat> Picker; int HalfNow = 0;
		struct Music_ { std::string Title = "Nothing playing", Artist, Source = "radio", Tab = "radio", Note; bool bPlays = false, bShuffle = false, bTube = false, bLive = false; double Time = 0, Length = 0; int Volume = 40; std::optional<ScreenSong> Inside; std::vector<ScreenSong> List; } M;
		std::map<std::string, Knob_> Knobs; double Window = 0; bool bFixed = false; struct Car_ { std::string Wipers = "Auto", Headlights = "Auto", Gearbox = "Automatic"; double Fuel = 1, Miles = 0, Top = 0; } Car;
	};
	struct Area { double X = 0, Y = 0, W = 0, H = 0; };
	struct ScreenSheet { std::vector<Piece_> Items; std::vector<Tap> Taps; double Body = 13; std::optional<Area> Rail, Video; struct List_ { Area At; double Max = 0, Row = 1; int Skip = 0, Many = 0; }; std::optional<List_> List; }; // Rail: where the pages stand, beside the row of symbols
	ScreenSheet LayOut(const ScreenNow& Now); const Tap* NextTap(const std::vector<Tap>& All, const Tap* From, int Dx, int Dy); // the next button in a direction, for a cross of buttons
	extern const std::array<const char*, 5> ScreenRail; struct TonePreset { const char* Name; std::array<double, 4> Of; }; extern const std::array<TonePreset, 6> TonePresets; extern const std::array<const char*, 4> ToneNames; // bass, mids, treble, sub
}
