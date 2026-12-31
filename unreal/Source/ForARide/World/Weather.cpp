#include "World/Weather.h"
#include <array>
#include <cstring>

namespace Ride
{
	const WeatherAir& AirOf(WeatherKind K)
	{
		static const std::array<WeatherAir, size_t(WeatherKind::Many)> All{{{.32, 0, .000105, 0, 0, 2}, {.8, .82, .0002, 0, 0, 4}, {.7, .9, .011, 0, 0, 1}, {.9, .95, .0009, .6, 0, 5}, {1, 1, .0016, 1, 0, 11}, {.9, .93, .0021, 0, 1, 3}}}; return All[size_t(K) % All.size()];
	}
	const std::vector<std::string>& WeatherNames() { static const std::vector<std::string> N{"Changing", "Clear", "Cloudy", "Fog", "Rain", "Thunderstorm", "Snow"}; return N; }
	// What tends to follow what, so rain comes from clouds and not out of a blue sky.
	static const std::vector<WeatherKind>& NextOf(WeatherKind K)
	{
		using W = WeatherKind; static const std::array<std::vector<W>, size_t(W::Many)> All{{{W::Clear, W::Cloudy, W::Cloudy, W::Fog}, {W::Clear, W::Clear, W::Rain, W::Rain, W::Snow}, {W::Clear, W::Cloudy}, {W::Cloudy, W::Cloudy, W::Storm}, {W::Rain, W::Cloudy}, {W::Cloudy, W::Cloudy, W::Snow}}}; return All[size_t(K) % All.size()];
	}

	Vec SunAt(double Hour) { constexpr double Lat = 36 * Pi / 180, Dec = 10 * Pi / 180; const double H = (Hour - 12) * Pi / 12, C = std::cos(Dec); return {-C * std::sin(H), std::sin(Lat) * std::sin(Dec) + std::cos(Lat) * C * std::cos(H), -(std::cos(Lat) * std::sin(Dec) - std::sin(Lat) * C * std::cos(H))}; }
	Vec MoonAt(double Hour) { return SunAt(Hour + 11.2); } // highest near one at night
	std::string ClockText(double Hour) { const int M = int(std::floor(std::fmod(std::fmod(Hour, 24) + 24, 24) * 60 + 1e-6)) % 1440, H = M / 60, R = M % 60; return std::to_string(H % 12 ? H % 12 : 12) + (R < 10 ? ":0" : ":") + std::to_string(R) + (H < 12 ? " AM" : " PM"); }

	double Weather::Chance() { if (Random) return Random(); S.Dice += 0x9E3779B9u; uint32_t N = S.Dice; N = (N ^ (N >> 16)) * 0x21F0AAADu; N = (N ^ (N >> 15)) * 0x735A2D97u; return double(N ^ (N >> 15)) / 4294967296.0; } // whole numbers only: no two computers can disagree about them
	void Weather::Choose(int Choice, bool bAtOnce)
	{
		S.Choice = Choice >= 1 && Choice <= int(WeatherKind::Many) ? Choice : 0; if (S.Choice) S.Kind = WeatherKind(S.Choice - 1); else S.Left = 60 + Chance() * 180;
		S.bHurry = true; if (bAtOnce) { S.Now = S.Seen = AirOf(S.Kind); S.Wet = S.Now.Rain > 0 ? 1 : 0; S.White = S.Now.Snow > 0 ? 1 : 0; }
	}
	void Weather::Step(double Dt)
	{
		S.Time += Dt; if (S.Minutes > 0) S.Hour = std::fmod(S.Hour + Dt / 60 * 24 / S.Minutes, 24);
		if (!S.Choice && (S.Left -= Dt) <= 0) { const std::vector<WeatherKind>& N = NextOf(S.Kind); S.Kind = N[std::min(N.size() - 1, size_t(Chance() * double(N.size())))]; S.Left = 150 + Chance() * 270; S.bHurry = false; }
		const WeatherAir& Goal = AirOf(S.Kind); WeatherAir& N = S.Now; const double K = 1 - std::exp(-Dt / (S.bHurry ? 1.6 : 16)); for (double WeatherAir::* P : {&WeatherAir::Cloud, &WeatherAir::Gloom, &WeatherAir::Fog, &WeatherAir::Rain, &WeatherAir::Snow, &WeatherAir::Wind}) N.*P += (Goal.*P - N.*P) * K;
		// What the picture shows comes a little after that, so that a change does not begin with a jerk; and mist grows by so many times a second, as the eye judges it.
		WeatherAir& E = S.Seen; const double Slow = 1 - std::exp(-Dt / (S.bHurry ? .5 : 8)); for (double WeatherAir::* P : {&WeatherAir::Cloud, &WeatherAir::Gloom, &WeatherAir::Rain, &WeatherAir::Snow, &WeatherAir::Wind}) E.*P += (N.*P - E.*P) * Slow; E.Fog *= std::pow(N.Fog / E.Fog, Slow);
		// Roads get wet quickly and dry slowly. Snow settles, and rain washes it away.
		S.Wet = Clamp(S.Wet + (N.Rain > .08 ? N.Rain * Dt / 14 : -Dt / (S.bHurry ? 12 : 70)), 0, 1); S.White = Clamp(S.White + (N.Snow > .2 ? N.Snow * Dt / 28 : -Dt * (1 + N.Rain * 3) / (S.bHurry ? 12 : 90)), 0, 1);
	}
	void Weather::To(double Clock)
	{
		double Ahead = Clock - S.Began - double(S.Ticks) * Tick; if (!std::isfinite(Ahead) || Ahead < 0) { Rest = 0; return; } // a friend's idea of the host's clock may go back a little
		if (Ahead > 3 * 86400) { Begin(Clock); return; } while (Ahead >= Tick) { Step(Tick); S.Ticks++; Ahead = Clock - S.Began - double(S.Ticks) * Tick; } Rest = std::max(0., Ahead);
	}

	std::vector<uint8_t> Weather::Pack() const
	{
		std::vector<uint8_t> B; const auto Put = [&B](const auto& V) { uint8_t R[sizeof V]; std::memcpy(R, &V, sizeof V); B.insert(B.end(), R, R + sizeof V); };
		for (const double V : {S.Hour, S.Minutes, S.Left, S.Wet, S.White, S.Time, S.Began, S.Now.Cloud, S.Now.Gloom, S.Now.Fog, S.Now.Rain, S.Now.Snow, S.Now.Wind, S.Seen.Cloud, S.Seen.Gloom, S.Seen.Fog, S.Seen.Rain, S.Seen.Snow, S.Seen.Wind}) Put(V); Put(S.Ticks); Put(S.Dice); Put(uint8_t(S.Choice)); Put(uint8_t(uint8_t(S.Kind) | (S.bHurry ? 128 : 0))); return B;
	}
	bool Weather::Unpack(std::span<const uint8_t> From)
	{
		constexpr size_t Long = 19 * 8 + 8 + 4 + 2; if (From.size() != Long) return false; State N; size_t At = 0; const auto Get = [&](auto& V) { std::memcpy(&V, From.data() + At, sizeof V); At += sizeof V; }; double D[19]; for (double& V : D) { Get(V); if (!std::isfinite(V)) return false; } uint8_t C, K; Get(N.Ticks); Get(N.Dice); Get(C); Get(K);
		if (C > uint8_t(WeatherKind::Many) || (K & 127) >= uint8_t(WeatherKind::Many) || N.Ticks < 0 || N.Ticks > int64_t(1) << 40) return false; // from the line: anybody may write anything there
		N.Hour = Clamp(D[0], 0, 24); N.Minutes = Clamp(D[1], 0, 1e5); N.Left = Clamp(D[2], 0, 1e4); N.Wet = Clamp(D[3], 0, 1); N.White = Clamp(D[4], 0, 1); N.Time = Clamp(D[5], 0, 1e9); N.Began = Clamp(D[6], -1e12, 1e12); const auto Air = [&D](int I) { return WeatherAir{Clamp(D[I], 0, 1), Clamp(D[I + 1], 0, 1), Clamp(D[I + 2], 1e-5, .02), Clamp(D[I + 3], 0, 1), Clamp(D[I + 4], 0, 1), Clamp(D[I + 5], 0, 40)}; }; N.Now = Air(7); N.Seen = Air(13); N.Choice = C; N.Kind = WeatherKind(K & 127); N.bHurry = (K & 128) != 0; S = N; Rest = 0; return true;
	}

	std::string Weather::Keep() const { static constexpr char Hex[] = "0123456789abcdef"; std::string T; for (const uint8_t B : Pack()) { T += Hex[B >> 4]; T += Hex[B & 15]; } return T; }
	bool Weather::Resume(const std::string& Kept)
	{
		if (Kept.empty() || Kept.size() % 2) return false; std::vector<uint8_t> B; const auto Of = [](char C) { return C >= '0' && C <= '9' ? C - '0' : C >= 'a' && C <= 'f' ? C - 'a' + 10 : -1; }; for (size_t I = 0; I < Kept.size(); I += 2) { const int H = Of(Kept[I]), L = Of(Kept[I + 1]); if (H < 0 || L < 0) return false; B.push_back(uint8_t(H * 16 + L)); } return Unpack(B);
	}
	std::vector<Weather::Spell> Weather::Ahead(int Many) const // chances are only taken when the weather changes, so the same dice tell what will come
	{
		std::vector<Spell> All; if (S.Choice || Random) return All; Weather W = *this; double In = S.Left; for (int I = 0; I < Many; I++) { const auto& N = NextOf(W.S.Kind); W.S.Kind = N[std::min(N.size() - 1, size_t(W.Chance() * double(N.size())))]; All.push_back({W.S.Kind, std::max(0., In)}); In += 150 + W.Chance() * 270; } return All;
	}
	std::string Weather::Soon() const
	{
		for (const Spell& N : Ahead(8)) if (N.Is != S.Kind) { const int Min = int(std::lround(N.In / 60)); const std::string What = N.Is == WeatherKind::Clear ? (S.Kind == WeatherKind::Cloudy ? "Sunny" : "Clearing up") : WeatherNames()[size_t(N.Is) + 1]; return What + (Min < 1 ? " soon" : " in " + std::to_string(Min) + " min"); } return {};
	}

	double Weather::Dark() const { return Smooth(.1, -.09, SunAt(S.Hour).Y); }
	double Weather::LampsOn() const { const double Y = SunAt(S.Hour).Y; return std::max(Smooth(.13, .02, Y), Smooth(.75, 1, S.Now.Gloom) * Smooth(.45, .2, Y)); }
	double Weather::BeamsOn() const { return std::max(LampsOn(), Smooth(.1, .4, std::max({S.Now.Rain, S.Now.Snow, S.Now.Fog * 120}))); }
	double Weather::Slick() const { return std::min(Mix(1, .8, S.Wet), Mix(1, .62, S.White)); }
	double Weather::Pace() const { return std::min({Mix(1, .88, S.Wet), Mix(1, .7, S.White), Mix(1, .72, Clamp((S.Now.Fog - .002) / .005, 0, 1))}); }

	// The sky's own light over the height of the sun, from tables of what is measured outdoors: at night a thousandth of a lux, 3 with the sun 6 degrees down, 15000 and more at noon. In powers of ten, drawn through smoothly.
	double DiffuseLux(double Degrees, double Gloom)
	{
		static constexpr double At[] = {-90, -18, -12, -6, -3, 0, 5, 15, 30, 65, 90}, Blue[] = {-3.05, -3.05, -2.1, .53, 1.7, 2.75, 3.55, 3.94, 4.07, 4.19, 4.22}, Grey[] = {-3.3, -3.3, -2.4, .2, 1.3, 2.4, 3.3, 3.75, 4.03, 4.28, 4.32}; constexpr int N = 11;
		const auto Read = [&](const double* V) { int I = 0; while (I < N - 2 && Degrees > At[I + 1]) I++; const auto Rise = [&](int K) { return (V[K + 1] - V[K]) / (At[K + 1] - At[K]); }; const auto Lean = [&](int K) { if (K <= 0 || K >= N - 1) return 0.; const double A = Rise(K - 1), B = Rise(K); return A * B <= 0 ? 0 : 2 * A * B / (A + B); }; const double L = At[I + 1] - At[I], T = Clamp((Degrees - At[I]) / L, 0, 1), T2 = T * T, T3 = T2 * T; return V[I] * (2 * T3 - 3 * T2 + 1) + V[I + 1] * (3 * T2 - 2 * T3) + L * (Lean(I) * (T3 - 2 * T2 + T) + Lean(I + 1) * (T3 - T2)); };
		return std::pow(10, Mix(Read(Blue), Read(Grey), Clamp(Gloom, 0, 1)));
	}

	SkyNow Weather::Look() const
	{
		Weather W = *this; W.Random = nullptr; if (Rest > 0) W.Step(Rest); // the tick that is under way, so that nothing goes in steps
		W.S.Now = W.S.Seen; const State& Q = W.S; const WeatherAir& A = Q.Seen; SkyNow L; L.Hour = Q.Hour; L.Seconds = Q.Time; L.SunWay = SunAt(Q.Hour); L.MoonWay = MoonAt(Q.Hour); const double Y = L.SunWay.Y, Deg = std::asin(Clamp(Y, -1, 1)) * 180 / Pi, High = std::max(Deg, 0.), G = A.Gloom, Falls = std::max(A.Rain, A.Snow * .4);
		L.Dark = W.Dark(); const double Through = 1 - .985 * Smooth(.2, .95, G), AirMass = std::min(1 / (std::sin(High * Pi / 180) + .15 * std::pow(High + 3.885, -1.253)), 40.); const auto Left_ = [AirMass](double Thick) { return std::exp(-Thick * AirMass); };
		L.SunTop = 122000 * Through * Smooth(-18, -8, Deg); L.SunLux = 122000 * Through * Smooth(-.9, .6, Deg) * (.2126 * Left_(.11) + .7152 * Left_(.205) + .0722 * Left_(.40)); L.SunKelvin = Mix(1900, 5800, 1 - std::exp(-High / 11)); L.SunSoft = Mix(.53, 16, Smooth(.1, .9, G));
		// A full moon is a quarter of a lux. Eyes make far more of that than any screen can show, so it shines six times as bright here.
		const double MoonDeg = std::asin(Clamp(L.MoonWay.Y, -1, 1)) * 180 / Pi, Clouds = 1 - .92 * Smooth(.2, .95, G); L.MoonTop = 1.8 * Clouds * Smooth(-4, -11, Deg); L.MoonLux = L.MoonTop * Smooth(-1, 14, MoonDeg) * .85;
		L.SkyLux = DiffuseLux(Deg, G) * (1 - .5 * A.Rain) * (1 - .15 * A.Snow) * (1 + .25 * Q.White) + L.MoonLux * .12 + .012; L.Horizon = L.SkyLux / Pi * Mix(1.35, .85, G);
		const double Low = Smooth(-8, 0, Deg) * Smooth(16, 3, Deg) * (1 - .8 * G), Mist = Smooth(.002, .009, A.Fog); const auto Blend = [](const Vec& B, const Vec& C, double T) { return B * (1 - T) + C * T; };
		L.Tint = Blend(Blend(Blend({.80, .90, 1.05}, {.86, .91, .97}, std::max(G, Mist)), {1.08, .84, .66}, Low * .8), {.60, .74, 1.05}, L.Dark * .85); L.Ember = Vec{.055, .030, .013} * Low + Vec{.012, .011, .010} * ((1 - G) * (1 - Low) * (1 - L.Dark)); L.EmberTight = Mix(14, 9, Low);
		// The camera: a light meter's word, and how far it may go from there. At night it opens no further than a camera would, so that lamps are lamps and the dark stays dark.
		L.Meter = std::log2((L.SunLux * std::max(Y, 0.) + L.SkyLux + L.MoonLux * std::max(L.MoonWay.Y, 0.)) / 2.5); const auto Least = [](double Ev, double Floor) { return std::log2(std::pow(2, Ev) + std::pow(2, Floor)); }; const double Dull = Smooth(13, 6, L.Meter);
		L.EvLow = Least(L.Meter - Mix(3.4, 2.4, Dull), .5); /* by day the camera opens up under trees, or noon there looks like evening */ L.EvHigh = Least(L.Meter - Mix(.3, 1, Dull), 2.7); { const double Dusk = Smooth(10.5, 8, L.Meter) * Smooth(2.5, 6, L.Meter) * (1 - G), Flat = Smooth(.32, .10, Y) * Smooth(500, 9000, L.SunLux); L.EvLow += .9 * Dusk + .5 * Flat * (1 - Dusk); L.EvHigh += .55 * Dusk; } /* dusk should look like dusk; and a low sun, weak on the ground, still shines full on every wall and car that faces it */ const double Sunny = (1 - G) * Smooth(-2, 5, Deg); L.Saturation = Mix(Mix(.97, 1.03, Sunny), .82, .8 * A.Rain) - .12 * std::max(Mist, A.Snow); L.Contrast = Mix(1.05, 1.02, Sunny) - .04 * Mist; L.Highs = Mix(.88, .8, std::max(Sunny, L.Dark * .8)); L.Shadows = Mix(.68, .55, std::max(Sunny, L.Dark * .5)); /* the eye sees into a dark wood beside a bright road, a bare picture does not */
		// Mist: weather.js counts it with the square of the distance; this is the density that hides things as far away. Cool nights leave some in the valleys until the sun has eaten it.
		const double Dawn = Smooth(2.5, 5.5, Q.Hour) * Smooth(9.5, 6.8, Q.Hour) * (1 - G) * (1 - Q.White * .5); L.Fog = 17.3 * A.Fog + .001 + .011 * Dawn + .012 * Falls; L.FogFall = Mix(Mix(.03, .055, Dawn), .012, std::max(Mist, Falls));
		L.Cover = A.Cloud; L.Gloom = G; L.DriftX = Q.Time * 2.9; L.DriftZ = Q.Time * .95; L.Stars = Smooth(-5, -13, Deg) * (1 - Smooth(.1, .8, G)); L.Turn = Q.Hour * 15;
		const double Ev = (L.EvLow + L.EvHigh) / 2; L.Lamps = W.LampsOn(); L.Beams = W.BeamsOn(); L.Posts = L.Lamps * std::min(2.4, .4 * std::pow(2, (Ev - 1.8) * .55)); L.Signs = Clamp(std::pow(2, (Ev - 4.9) * .6), .4, 40);
		L.Rain = A.Rain; L.Snow = A.Snow; L.Storm = Smooth(.7, 1, A.Rain) * .8; L.Wind = A.Wind; L.Wet = Q.Wet; L.White = Q.White; L.Grip = W.Slick(); L.Pace = W.Pace(); return L;
	}
}
