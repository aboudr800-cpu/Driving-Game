// The touchscreen under somebody's hand: worked with the mouse, a controller or the buttons of a steering wheel, from the seat or leaning in, and painted again only when something on it has changed. Plain C++, no Unreal; tested by unreal/Tests/Dash.cpp. Game/RideCabin lays it on the glass. A copy of what the browser game's src/dash.js does.
#pragma once
#include "Cabin/ScreenPaint.h"
#include "Sound/Jukebox.h"

namespace Ride
{
	struct SoundSet { double Bass = 0, Mids = 0, Treble = 0, Sub = 0, Balance = 0, Speakers = 1, SpeedLoud = 0; double& Of(const std::string& Id); bool operator==(const SoundSet&) const = default; }; // how the car's stereo is set; kept with the other choices
	class Dash
	{
	public:
		Jukebox* Music = nullptr; CabinState* Lights = nullptr; PowerWindow* Window = nullptr; SoundSet* Tone = nullptr; ScreenNow::Car_ Car; bool bLive = false; int Cover = -1; std::function<void(const std::string&)> Do; std::function<void(const std::string&)> Add; std::function<void()> Kept; // Do: "wipers", "headlights", "gearbox"; Add: a song of one's own or a link is wanted. bLive: the video shows. Cover: a picture of what is playing
		void Fit(const std::string& Id, bool bDriverRight); void Lean(bool bNear); bool Leaning() const { return bLean; } void SetPage(const std::string& To); const std::string& Page() const { return Page_; } void Sleep() { SetPage(Page_ == "off" ? "home" : "off"); } void Tell(const std::string& What) { Says = What; SaidAt = At; bNew = true; } void Went(double Speed, double Dt) { Car.Miles += Speed * Dt / 1609.34; Car.Top = std::max(Car.Top, Speed * 2.23694); }
		// The mouse, in the drawing units of the picture inside the frame; nothing when it is not on the screen. True when it points at something.
		bool Point(const Spot2* P); void Press(const Spot2& P); void Release(); void Wheel(int By); void Move(int Dx, int Dy); void Choose(); bool Back(); // the cross of a controller or wheel moves a ring from button to button. Back: false when there is nothing left to go back from
		bool Step(double Now, const std::string& Clock, const std::string& Half, bool bNight); void Paint(Sheet& S, double Scale); // seconds. Step: true when it has to be painted again
		void Run(const Act& What, double V = 0); const ScreenShape& Shape() const { return *Is; } const ScreenSheet& Sheet_() const { return Laid; } const std::string& Ringed() const { return Ring; } double Units() const { return bLean ? ScreenNear : Is->Seat; }
	private:
		ScreenNow Now_() const; const Tap* Under(const Spot2& P) const; const Tap* Named(const std::string& Key) const; void SlideTo(const Tap& T, double X); void Nudge(const Tap& T, int By); void RowPressed(int I); bool TubeOn() const; bool IsOn(int I) const; const Track* Inside() const; std::vector<Track> Listing() const;
		const ScreenShape* Is = &ScreenOf("m4"); ScreenSheet Laid; std::vector<Piece_> Painted; std::string Page_ = "home", Hover, Ring, Pressed, Says, Clock_ = "9:41", Half_ = "PM", PaintedAs; bool bLean = false, bListing = false, bNew = true, bRight = false, bNight_ = false, bGrip = false, bPull = false, bMoved = false, bFollow = false; Tap Held{"", 0, 0, 0, 0, {}, false, false, {}}; Spot2 Mouse{-1, -1}; std::optional<HueSat> Picker; int HalfNow = 0, Followed = -1; double At = 0, Touched = -99, PressedAt = -99, SaidAt = -99, Scroll = 0, Goal = 0, PullY = 0, PullAt = 0, TurnAt = -99, TurnWay = 0; uint32_t Known = 0, SeenLights = 0;
	};
}
