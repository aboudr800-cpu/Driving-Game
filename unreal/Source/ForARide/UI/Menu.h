// The menu: big slanted lettering, a row of cards along the bottom, and the car itself standing free in the middle while the camera goes to whatever is being changed. Plain C++, tested by unreal/Tests/Hud.cpp.
// Left and right pick a card and it shows on the car at once; up and down change the row; the shoulder buttons change the page.
#pragma once
#include "Sheet.h"
#include "UI/DynoView.h"
#include "UI/HomeView.h"
#include "UI/TrackView.h"
#include "UI/Binds.h"
#include "Cabin/CabinState.h"
#include "Sound/Jukebox.h"
#include "Force/WheelRig.h"
#include "Wheels/Chassis.h"
#include "Wheels/Handling.h"
#include "Wheels/Rating.h"
#include "Wheels/WheelShape.h"
#include <functional>
#include <optional>

namespace Ride
{
	enum class Units : uint8_t { Miles, Kilometres }; enum class MapWhen : uint8_t { Auto, Always, Never };
	enum class Bench : uint8_t { Paint, Finish, Second, SecondFin, Stripes, StripeInk, Body, Parts, Rims, Metal, Tires, Stance, Fit, Calipers, Glass, HeadTint, TailTint, TailGlass, Glow, Inside, Plate, Many }; // the rows of the garage
	struct Look // what one car wears. Of: which card of paint, finish, rim finish, calipers, glass, second colour, its finish, stripes, their colour, underglow, colour of the cabin's accents, how smoked the headlights and the tail lights are (in SmokeSteps), red or clear tail lights. Parts: a bit for each Extra that is fitted. Mixed: colours the player mixed themselves for paint, second colour, stripes, underglow and cabin: hue in degrees, how full and how bright, 0 to 1. Rims: 0 its own wheels, else one more than its place in RimStyles(). Setup: the ready setup it stands on, -1 for the player's own. Ride: mm
	{
		std::array<int, 14> Of{0, 0, 0, 0, 0, 0, 0, 0, 4, 0, 0, 0, 0, 0}; std::array<std::array<double, 3>, 5> Mixed{{{210, .85, .45}, {0, 0, .08}, {30, .9, .95}, {280, .85, 1}, {15, .7, .45}}}; unsigned Parts = 0; int Kit = 0, Rims = 0, Setup = -1; double Ride = 0; std::array<RimEnd, 2> End; int Plate = 0; std::string Says = "RIDE 911"; /* the number plate: which of PlateStyles, and what is on it */ bool operator==(const Look&) const = default;
	};
	struct PlateStyle { const char* Name; uint32_t Ground, Ink, Words, Strip; }; const std::vector<PlateStyle>& PlateStyles(); // colours as on a screen; Strip: the band at the left, 0 for none. The last one is no plate at all
	std::string CleanPlate(const std::string& From); bool Plated(int Car); // what fits on a plate: eight of A to Z, 0 to 9, dash and space; and which cars have one
	struct PlateSigns { std::array<float, 8> Sign{}, At{}; float Pitch = 35; }; PlateSigns SignsOf(const Look& L); // which letter stands where, in mm from the left: 0 none, 1 A, 27 0, 37 the dash, as in tools/unreal/make_plate.py
	// The player as friends see them on foot and in their cars. Girl and guy each keep a look of their own, so that going back and forth loses nothing. What each number is called, and how many there are, is in PersonRows; which meshes and hair they stand for is in Game/RidePerson.
	struct Character { std::array<int, 9> Of{}; bool operator==(const Character&) const = default; enum Part : uint8_t { Face, Hair, HairInk, Beard /* or make-up */, Clothes, Top, Bottom, Shoes, Tall }; }; // Tall: 0 to 8, 4 as made
	struct Self { bool bGirl = false; std::array<Character, 2> Each; Self(); void Anybody(uint32_t Luck); /* somebody else for each number: nobody should meet their double because neither ever opened the page You */ const Character& Is() const { return Each[bGirl]; } Character& Is() { return Each[bGirl]; } bool operator==(const Self&) const = default; };
	struct PersonRow { const char* Name; std::vector<std::string> Says; std::vector<uint32_t> Inks; }; const std::vector<PersonRow>& PersonRows(bool bGirl); double TallOf(const Character& P); // one for each Part; Inks for those that are colours; TallOf: times as tall as made
	constexpr size_t CarsMost = 12; // as many as there are in Driving/CarSpec, the two prize cars at the end
	struct Choices // kept between games as Text
	{
		int Place = 0, Car = 4; std::array<int, 4> Skies{4, 4, 4, 4}; std::string Sky; int& Mood() { return Skies[size_t(Place) % 4]; } int Mood() const { return Skies[size_t(Place) % 4]; } // as in Menu::Moods: the living sky, with one clock and one weather for all maps and all friends, until the player says otherwise. Sky: how it stood, as Weather::Keep has it
		 std::array<Look, CarsMost> Looks; std::array<Chassis, CarsMost> Under; std::array<Bay::Build, CarsMost> Bays; std::array<DynoView::Shelf, CarsMost> Shelves; Homes::Estate Houses; /* Bays: the engine as it was built on the page Dyno; Shelves: builds the player keeps for later */ Units Measure = Units::Miles; MapWhen Map = MapWhen::Auto; int Graphics = 0; /* 0 best looks, 1 balanced, 2 fast: UI/Pace.h */ bool bPace = false; /* the small line with the frame rate */ double Gauge = 1, Volume = 1, Engines = 1, /* Engines: cars, one's own and friends', on top of Volume */ View = 70, Music = .6, Blur = 0; /* Blur: motion blur, 0 to 1: none, as the eye sees it, until the player wants some */ bool bGaugeInside = true; Self Me; int Police = 3, Talk = 1, Song = 0; std::array<CabinLook, CarsMost> Cabins; SoundSet Tone; Binds Hands; int Headlights = 0, Wiping = 0; bool bManual = false, bDriver = true; double Smoke = 1, Echo = 1, Crackle = 4, Bangs = 1, Hour = 15; int Weather = 0, Day = 3, Nearby = 1, Channel = 0, Race = 1; std::string News; /* Race: which of RaceKinds (Net/Race.h) the player asks for */ /* Nearby: the voice to cars close by, 0 off, 1 while its key is held, 2 always; Channel of the headset radio, from 0; News: the last update the player has read about. Hour, Weather, Day: for the living sky: the time it is, 0 changing by itself or 1 + WeatherKind, and which of the lengths of a day. Crackle: how long the exhaust goes on popping, seconds; Bangs: how hard, 0 to 2. */ /* Cabins: the lights inside each car; Hands: which key does what; Headlights: 0 by themselves, 1 on, 2 off; Wiping: as Ride::WiperMode; bDriver: one sees oneself at the wheel */ bool bBumps = true, bTags = true; // Talk: one's voice to friends: 0 off, 1 while the key is held, 2 always; bBumps: players can hit each other, as the host has it; bTags: names over their cars. Police: 0 none, 1 easy, 2 medium, 3 hard
		Choices(); // the GT2 RS begins in jet black, as in the target pictures
		std::string Text() const; void Read(const std::string& From);
	};
	extern const std::array<double, 5> DayLengths; std::string WornText(const Choices& C); // DayLengths: real minutes for a whole day, 0: it stands still
 // only the chosen car and what it wears: that is what friends have to know, and Read takes it
	struct CarCard { std::string Id, Name; std::vector<uint32_t> Paints; }; // what it can do is never written on it: that comes from the car as it stands, Menu::RatedNow
	const std::vector<CarCard>& CarCards();
	const std::vector<std::string>& PictureNames(); // the pictures the menu draws with, by number: tools/unreal/pictures/T_<name>.png, those of the page House in pictures/home/T_<name>.jpg

	// What the cards of the garage do to a car's materials. Colours as on a screen.
	struct Coat { double Metal = 0, Rough = .35, Varnish = 1; };
	enum class Extra : uint8_t { Exhaust, Wing, Wide, Wheels, Splitter, Skirts, Hood, Roof, Many }; struct ExtraInfo { const char* Name; const char* Note; const char* Mesh; }; const ExtraInfo& InfoOf(Extra E); std::vector<Extra> ExtrasFor(int Car); bool Has(const Choices& C, int Car, Extra E); // Mesh: what its own mesh is called, SM_<car>_<Mesh>, if it has one. Has: fitted, and not in the way of a body kit
	struct Panel { std::vector<std::array<double, 2>> Edge; double Low = 0; }; struct Sheets { Vec Shell; Panel Hood, Roof; }; const Sheets& SheetsOf(int Car); // where a car's hood and roof are, seen from above: how far out from the middle at each distance along the car, and how high at least; Shell: where the model's own middle lies in the measure of its meshes
	struct Dress { Ink Paint, Rim, Caliper; Coat Finish, Metal; bool bRim = false, bCaliper = false; double Tint = -1, HeadSmoke = 0, TailSmoke = 0; bool bClearTail = false; int Kind = 1; bool bSecond = false; Ink Second; int SecondKind = 0; int Stripes = 0; Ink Stripe; bool bHood = false, bRoof = false, bGlow = false, bInside = false; Ink Glow, Inside; }; // bRim, bCaliper: other than built; Tint below 0: as built. Kind: the finish by its number in Shaders/RidePaint.ush, 1 gloss to 12 metal flake, 0 as built; Stripes: 0 none, 1 two, 2 one wide, 3 along the sills; bHood, bRoof: in bare carbon
	Dress Worn(const Choices& C, int Car);
	std::optional<RimSet> RimsOf(const Choices& C, int Car); std::optional<RimSet> ShoesOf(const Choices& C, int Car); /* RimsOf: the wheels from the garage; ShoesOf: what is on the car to look at, also drag tires from the page Dyno */ FitWith WithOf(const Choices& C, int Car); WheelLook MetalOf(const Choices& C, int Car); // nothing: its own wheels
	CarSpec SpecOf(const Choices& C, int Car); // the figures it drives with, everything fitted

	enum class Press : uint8_t { Up, Down, Left, Right, Accept, Back, NextPage, LastPage };
	enum class Focus : uint8_t { Whole, Side, Wheel, Glass, Low, Person, Head, Rear, Plate, Nose, Tail }; // where the camera should look
	// The room one plays in, for the page Friends. Whoever connects the computers fills it in; Typed is what the player types: the code of somebody's room.
	struct RoomView { struct Who { int Nr = 0; std::string Name, Far; uint32_t Paint = 0x888888; bool bHost = false, bTalks = false; uint64_t Id = 0; }; bool bOpen = false, bHost = true, bInvites = false; std::string Code, Says, Mine = "You"; uint32_t Paint = 0x888888; std::vector<Who> Friends; };
	class Menu
	{
	public:
		enum Page { Drive, Cars, Garage, House, Dyno, Suspension, Times, You, Crew, Settings, Binding, Desk, Pages }; int At = Drive, Row = 0; bool bOpen = false; double Shown = 0;
		std::vector<std::string> Places{"Forest"}, Moods{"Damp"}; // what there is to choose from
		enum class Asks : uint8_t { Nothing, Go, Car, Look, Wheels, Body, Mood, Place, Setting, Force, Learn, Skip, Check, Springs, Room, Join, Invite, Leave, Visit, Person, Control, Home, Bench, Blur }; /* Blur: only how much motion blur there is, while its slider is pulled; */ /* Bench: a car that stands in the player's garage has been changed, not the one they drive; Did says what */ // what the game has to do about it. Force: a slider of the steering wheel; Learn, Skip: set up its pedals and buttons, go on to the next; Check: find out again which way it pushes; Springs: only the suspension is set otherwise; Room, Join, Invite, Leave: open one's own, go into the one whose code was typed, ask a friend in, leave; Visit: to the friend who is Chosen_; Person: the player looks different now; Control: a key has another job
		Asks Take(Press P, Choices& C); Asks Point(double X, double Y, bool bClick, Choices& C); Asks Slide(double X, Choices& C); Asks Slide_(double X, Choices& C); bool Let() { const bool Was_ = Held.bIs; Held.bIs = false; return Was_; } /* Slide: the mouse moves on with its button down after it took hold of a slider; Let: the button is up */ void Open() { bOpen = true; OnBench = -1; } void Work(int Car, bool bHigh); bool Works() const { return bOpen && OnBench >= 0; } int WorksOn() const { return OnBench; } Asks Did = Asks::Nothing; /* Work: opens only the pages that change a car, for one that stands at home; bHigh: it is up on a lift, so begin below */ // the mouse, in the sheet's measure
		void Draw(Sheet& S, const Choices& C, double Dt); Focus Where() const; Bench On() const { return Bench(Row); }
		int Rows() const, Count(const Choices& C) const, Chosen(const Choices& C) const;
		WheelTaste* Wheel = nullptr; bool bWheel = false; std::string WheelSays, WheelAsks, PadSays; // the page of the steering wheel: its sliders, whether there is one, how it is, and what setting up asks for right now
		const std::vector<std::array<float, 3>>* Trace = nullptr; std::string Doing; // the page of the suspension: what the shaker does to the car just now (Wheels/Chassis.h)
		RoomView Lobby; std::string Typed; int Chosen_ = 0; bool bPlate() const { return bOpen && At == Garage && On() == Bench::Plate; } bool bTypes() const { return bPlate() || (bOpen && ((At == Crew && !Lobby.bOpen && Row == 1) || (At == House && Mine.bNames))); } Asks Type(char K, Choices& C); // bTypes: letters are part of a code or of the number plate now, not keys of the menu; 8 takes the last one back
		std::array<std::array<bool, 9>, 2> Without{}; bool Gone(int R, const Choices& C) const; // rows of the page You that nobody could be given anything for: left out, for guys and for girls (Game/RidePerson knows); and rows of the garage that do nothing for the car: the Porsche from the casino wears a picture all over, no paint
		int Column = 0; bool bListens = false; bool Caught(const std::string& Key, Choices& C); // the page of the keys: key or controller button, and whether the next one pressed becomes the new one. Caught: this one was
		std::function<bool(int Car)> Shut; bool IsShut(int Car) const { return Shut && Shut(Car); } // the prize cars of the casino, as long as the player has not won them: one sees them among the cars, but cannot take them
		const Rated& RatedNow(const Choices& C, int Car) const; // class and figures of a car as it is built now: for the menu, and for whoever is asked to race
		DynoView Rollers; std::string KitOf; /* the page Dyno, and for which car and body kit it knows what the kit adds */ HomeView Mine; uint32_t Dice = 0; /* the page House, and its chance: begins with the clock, unless somebody sets it */ const Records* Board = nullptr; std::string Who; /* the page Times: the fastest at the race park, and which name is the player's */ int Dial = 0, Ends = 0, Piece = 0; bool bHold = false; // the workshop's dials: which one, front and rear together (0), front (1) or rear (2), and whether left and right turn it
	private:
		mutable std::string Pads_; // the first row of the controls, with the controller that was found
		int OnBench = -1; bool Shows(int P) const { return OnBench < 0 || P == Garage || P == Dyno || P == Suspension; } Asks Take_(Press P, Choices& C); Asks Point_(double X, double Y, bool bClick, Choices& C); void Draw_(Sheet& S, const Choices& C, double Dt); template<class F> Asks Lend(Choices& C, const F& Do);
		enum class RoomJob : uint8_t { Open, Join, Friend, Invite, Bumps, Talk, Channel, Nearby, Tags, Race, Leave }; struct RoomRow { RoomJob What; int Nr = 0; }; std::vector<RoomRow> RoomRows() const; Asks InRoom(int By, bool bEnter, Choices& C); Asks Mirror(int By, Choices& C); void Portrait(Sheet& S, const Choices& C); void Party_(Sheet& S, const Choices& C);
		struct Judged { Bay::Build Built; Look Of; int Car = -1; Figures Now, Was; std::array<double, 5> Bars{}, Marks{}; std::array<Corner, 2> At; std::array<EndLimits, 2> Can; Limit Low; Rated Can_, Had; }; mutable Judged Seen; struct Weighed { bool bAny = false; Bay::Build Built; Look Of; Chassis Under; Rated Is; }; mutable std::array<Weighed, CarsMost> Scales; const Judged& Judge(const Choices& C) const; std::array<double, 5> Slid{};
		Asks Turned(int Which, int By, Choices& C); Asks Swap(int Nr, Choices& C); int Channel = 0; bool bMixes(const Choices& C) const; Asks Mix_(int Which, double To, Choices& C); void Mixer(Sheet& S, const Choices& C); void Worded(Sheet& S, const Choices& C, int Nr, double X, double Y, double W, double H, double Foot, double On) const; double RowsAt = 0; void Verdict(Sheet& S, const Choices& C, double Dt); void Title(Sheet& S, const Choices& C) const; void Dialed(Sheet& S, const Choices& C, int Nr, double X, double Foot, double On);
		struct { bool bIs = false; double X0 = 0, X1 = 1; } Held; struct Target { double X0, Y0, X1, Y1; int Page, Row, Card; }; std::vector<Target> Targets; double Eased = 0, Since = 9; int Was = -1; std::array<double, 5> Bars{}; double Tab = 0;
		void Card(Sheet& S, const Choices& C, int Nr, double X, double Foot, double On) const; Spot2 CardSize() const; Asks Set(int Nr, Choices& C); void Go(int To); void Facts(Sheet& S, const Choices& C, double Dt); void Options(Sheet& S, const Choices& C); Asks Sprung(int By, Choices& C); Asks Engine_(int By, Choices& C); Asks Home_(int By, Choices& C); void Tell(const Choices& C); bool bPlain() const { return At >= House && At < Pages; } /* a page of its own, without cards along the foot */ void Underneath(Sheet& S, const Choices& C, double Dt); struct Shape { std::vector<double> Force, Rise; }; std::array<Shape, 2> Eases; double Tips = 0; TrackView Fast;
	};
}
