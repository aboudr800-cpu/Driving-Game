// The clock, the sun's path and the weather: hours that pass, clouds, fog, rain, thunderstorm and snow that come and go, roads that get wet and dry again; and what all that means for light, mist and camera, in the units a photographer would measure.
// Plain C++, no Unreal. Port of the browser game's src/weather.js, held against it by tools/unreal/match_weather.mjs; the rest is tested by unreal/Tests/Weather.cpp.
// Everybody in a room sees the same: it goes on in fixed steps of a tenth of a second from one clock, its chances come from one number, and the host's state (Pack) is all a friend needs to go on exactly as the host does.
#pragma once
#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <vector>
#include "Driving/RideMath.h"

namespace Ride
{
	enum class WeatherKind : uint8_t { Clear, Cloudy, Fog, Rain, Storm, Snow, Many };
	struct WeatherAir { double Cloud = .32, Gloom = 0, Fog = .000105, Rain = 0, Snow = 0, Wind = 2; }; // Cloud: share of blue sky covered. Gloom: how solid the grey above is. Fog: how thick. Rain, Snow: how hard it falls. Wind in m/s
	const WeatherAir& AirOf(WeatherKind K); Vec SunAt(double Hour); Vec MoonAt(double Hour); std::string ClockText(double Hour); // the way to the sun: east is +x, south +z; the moon is nearly full, so it comes up as the sun goes down; "3:07 PM"
	const std::vector<std::string>& WeatherNames();                                       // for the menu: "Changing" (it goes from one to the next by itself), then one for each WeatherKind
	double DiffuseLux(double Degrees, double Gloom);                                      // what the whole sky without the sun throws on level ground with the sun so high

	// Everything the picture needs at this moment, for Game/RideMood. Light as it is measured outdoors: lux, candela a square metre (nits), kelvin, and EV at ISO 100.
	struct SkyNow
	{
		double Hour = 12, Seconds = 0, Dark = 0; Vec SunWay{0, 1, 0}, MoonWay{0, -1, 0};                 // Seconds: on the weather's own clock, for clouds and flakes; Dark: 0 by day, 1 at night; the ways point at them
		double SunTop = 0, SunLux = 0, SunKelvin = 5800, SunSoft = .53, MoonTop = 0, MoonLux = 0;        // Top: above the air, where Unreal's own atmosphere takes over; Lux: what is left of it down here, straight at it; Soft: how wide the light is, degrees: clouds blur it
		double SkyLux = 0, Horizon = 0; Vec Tint{1, 1, 1}; double Meter = 15;                            // all of the sky on level ground; how bright it is low down, nits; its colour there; and what a light meter says, EV
		double EvLow = 12, EvHigh = 14, Saturation = 1, Contrast = 1, Highs = 1, Shadows = 1;            // between which limits the camera may set itself, and its look
		double Fog = .002, FogFall = .03; Vec Ember; double EmberTight = 10;                             // Unreal's density and height falloff; the mist's glow around a low sun, in parts of Horizon
		double Cover = .3, Gloom = 0, DriftX = 0, DriftZ = 0, Stars = 0, Turn = 0;                       // clouds and how far they have gone, metres; stars 0 to 1 and how far the sky has turned, degrees
		double Lamps = 0, Beams = 0, Posts = 0, Signs = 1;                                               // Lamps: street lamps on, 0 to 1; Beams: whether one drives with lights; Posts: how strong they burn, for ARideLamps; Signs: how much brighter signs are than on a dull day
		double Rain = 0, Snow = 0, Storm = 0, Wind = 2, Wet = 0, White = 0, Grip = 1, Pace = 1;          // Wet: the road, 0 to 1; White: snow lying; Grip: compared with a dry road; Pace: how much slower others drive
	};

	class Weather
	{
	public:
		explicit Weather(uint32_t Seed = 1) { S.Dice = Seed * 2654435761u + 12345; }
		static constexpr double Tick = .1;
		// Choice: 0 changing by itself, else 1 + WeatherKind. bAtOnce: without the slow build-up. Only the host calls these three; then Pack.
		void Choose(int Choice, bool bAtOnce); void SetHour(double Hour) { S.Hour = std::fmod(std::fmod(Hour, 24) + 24, 24); } void SetMinutes(double PerDay) { S.Minutes = std::max(0., PerDay); } // real minutes for a whole day, 0: the clock stands still
		void Begin(double Clock) { S.Began = Clock - double(S.Ticks) * Tick; Rest = 0; } void To(double Clock); // the clock says this now, from here on; and: go on until then. Alone: seconds driven. In a room: its host's clock
		void Step(double Dt);                                                                          // straight from weather.js; To does it in ticks
		std::vector<uint8_t> Pack() const; bool Unpack(std::span<const uint8_t> From);                 // the host's state, 166 bytes, to go on from
		std::string Keep() const; bool Resume(const std::string& Kept);                                // the same state as text, for the next evening or the next map; the clock is set with Begin
		struct Spell { WeatherKind Is; double In; }; std::vector<Spell> Ahead(int Many) const; std::string Soon() const; // what comes next and in how many real seconds, exactly; nothing when somebody has chosen the weather. Soon: the next that is different, for the phone: "Rain in 4 min"
		SkyNow Look() const;

		double Hour() const { return S.Hour; } double Minutes() const { return S.Minutes; } int Choice() const { return S.Choice; } WeatherKind Kind() const { return S.Kind; } const WeatherAir& Now() const { return S.Now; } double Wet() const { return S.Wet; } double White() const { return S.White; } double Left() const { return S.Left; }
		double Dark() const; double LampsOn() const; double BeamsOn() const; double Slick() const; double Pace() const; // as in weather.js
		std::function<double()> Random;                                                                // only for the comparison: where chances come from instead of its own number

	private:
		struct State { double Hour = 15, Minutes = 0, Left = 240, Wet = 0, White = 0, Time = 0, Began = 0; WeatherAir Now, Seen; int64_t Ticks = 0; uint32_t Dice = 1; int Choice = 1; WeatherKind Kind = WeatherKind::Clear; bool bHurry = false; } S; double Rest = 0;
		double Chance();
	};
}
