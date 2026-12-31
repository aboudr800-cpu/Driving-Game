// Checks the clock and the weather over whole days: nothing jumps, light is what it is outdoors, two computers with the same number see the same, and the snow and rain in the materials.  weather [table]
// With "play" it answers tools/unreal/match_weather.mjs instead.
#include <bit>
#include <cstdio>
#include <iostream>
#include <random>
#include "ShaderLike.h"
#include "World/Weather.h"
using namespace Ride;

static int Play()
{
	int N; std::cin >> N; Weather W; std::vector<double> Told; size_t At = 0; W.Random = [&] { return Told[At++]; };
	for (int I = 0; I < N; I++)
	{
		double Dt, Hour, Minutes; int Do, Choice, bOnce, M; std::cin >> Dt >> Do >> Choice >> bOnce >> Hour >> Minutes >> M; Told.assign(size_t(M), 0); At = 0; for (double& V : Told) std::cin >> V; if (Do) { W.SetHour(Hour); W.SetMinutes(Minutes); W.Choose(Choice, bOnce != 0); } W.Step(Dt); const Vec U = SunAt(W.Hour()); const WeatherAir& A = W.Now();
		std::printf("%.15g %.15g %.15g %.15g %.15g %.15g %.15g %.15g %.15g %.15g %.15g %.15g %.15g %.15g %.15g %.15g %.15g %d %s\n", W.Hour(), A.Cloud, A.Gloom, A.Fog, A.Rain, A.Snow, A.Wind, W.Wet(), W.White(), U.X, U.Y, U.Z, W.Dark(), W.LampsOn(), W.BeamsOn(), W.Slick(), W.Pace(), int(W.Kind()), ClockText(W.Hour()).c_str());
	}
	return 0;
}

int main(int Count, char** Names)
{
	if (Count > 1 && std::string(Names[1]) == "play") return Play();
	int Bad = 0; const auto Need = [&Bad](bool b, const char* What) { if (!b) { Bad++; std::printf("  WRONG: %s\n", What); } }; const auto At = [](double Hour, WeatherKind K) { Weather W; W.SetHour(Hour); W.Choose(1 + int(K), true); return W.Look(); };
	if (Count > 1) for (int K = 0; K < int(WeatherKind::Many); K++) for (const double H : {0., 5.2, 5.8, 6.5, 9., 12., 17.5, 18.5, 19.2, 21.}) { const SkyNow L = At(H, WeatherKind(K)); std::printf("%-12s %8s sun %7.0f top %7.0f %5.0fK moon %.2f sky %8.3f lx horizon %8.3f EV %5.1f [%5.1f %5.1f] fog %.4f lamps %.2f posts %.2f signs %5.2f stars %.2f dark %.2f\n", WeatherNames()[size_t(K) + 1].c_str(), ClockText(H).c_str(), L.SunLux, L.SunTop, L.SunKelvin, L.MoonLux, L.SkyLux, L.Horizon, L.Meter, L.EvLow, L.EvHigh, L.Fog, L.Lamps, L.Posts, L.Signs, L.Stars, L.Dark); }

	// ---- light as it is outdoors
	const SkyNow Noon = At(12, WeatherKind::Clear), Dull = At(12, WeatherKind::Cloudy), Late = At(17.6, WeatherKind::Clear), Down = At(18.55, WeatherKind::Clear), Night = At(1, WeatherKind::Clear), Black = At(1, WeatherKind::Storm), Wild = At(12, WeatherKind::Storm);
	Need(Noon.SunLux > 85000 && Noon.SunLux < 115000 && Noon.SkyLux > 12000 && Noon.SkyLux < 22000 && std::abs(Noon.Meter - 15.3) < .4, "noon in the sun"); Need(Dull.SunLux < 11000 && Dull.SkyLux > 12000 && Dull.Meter > 12 && Dull.Meter < 14, "noon under clouds"); Need(Wild.Meter < Dull.Meter - .4, "a storm is darker"); Need(Late.SunLux > 15000 && Late.SunLux < 60000 && Late.SunKelvin < 4600, "late light"); Need(Down.SunLux < 3000 && Down.Meter > 5 && Down.Meter < 9.5, "sundown");
	Need(Night.Meter < 1 && Night.EvLow > 0 && Night.EvHigh < 4 && Night.MoonLux > .8 && Night.Stars == 1 && Night.Dark == 1 && Night.Lamps == 1, "a moonlit night"); Need(Black.MoonLux < Night.MoonLux * .15 && Black.Stars < .01, "no moon through a storm"); Need(Noon.Lamps == 0 && Noon.Stars == 0 && Noon.Dark == 0 && Noon.MoonTop == 0, "day"); Need(ClockText(0) == "12:00 AM" && ClockText(13.05) == "1:03 PM" && ClockText(23.9999999999) == "12:00 AM", "the clock's words");
	for (double D = -90; D < 89.9; D += .1) for (const double G : {0., .5, 1.}) if (DiffuseLux(D + .1, G) < DiffuseLux(D, G) * .99999) { Need(false, "the sky gets darker as the sun climbs"); D = 99; break; }

	// ---- nothing jumps: a day of 24 minutes at 60 pictures a second, the weather going from one to the next
	Weather W(77); W.SetMinutes(24); W.Choose(0, true); W.SetHour(0); W.Begin(0); SkyNow Was = W.Look(); struct Worst { const char* Name; double Most = 0, When = 0; }; std::vector<Worst> Most; int Seen = 0; double T = 0, Slowest = 0, Fastest = 0;
	for (int I = 1; I < 24 * 60 * 60 * 3; I++)
	{
		T += 1 / 60.; W.To(T); const SkyNow L = W.Look(); Seen |= 1 << int(W.Kind()); const auto Ratio = [](double A, double B, double Least) { return std::abs(std::log2((A + Least) / (B + Least))); }; size_t K = 0; const auto See = [&](const char* Name, double Moved) { if (Most.size() <= K) Most.push_back({Name}); if (Moved > Most[K].Most) { Most[K].Most = Moved; Most[K].When = L.Hour; } K++; };
		See("sun, stops", Ratio(L.SunTop, Was.SunTop, 1000)); See("sun down here, stops", Ratio(L.SunLux, Was.SunLux, 400)); See("moon, lux", std::abs(L.MoonLux - Was.MoonLux)); See("sky, stops", Ratio(L.SkyLux, Was.SkyLux, 0)); See("lower limit, EV", std::abs(L.EvLow - Was.EvLow)); See("upper limit, EV", std::abs(L.EvHigh - Was.EvHigh)); See("fog, parts", Ratio(L.Fog, Was.Fog, 0)); See("way to the sun", (L.SunWay - Was.SunWay).Length()); See("tint", (L.Tint - Was.Tint).Length());
		See("ember", (L.Ember - Was.Ember).Length() * 10); See("wet", std::abs(L.Wet - Was.Wet)); See("white", std::abs(L.White - Was.White)); See("grip", std::abs(L.Grip - Was.Grip)); See("lamps", std::abs(L.Lamps - Was.Lamps)); See("posts", std::abs(L.Posts - Was.Posts)); See("signs, stops", Ratio(L.Signs, Was.Signs, 0)); See("colour and contrast", std::abs(L.Saturation - Was.Saturation) + std::abs(L.Contrast - Was.Contrast) + std::abs(L.Highs - Was.Highs) + std::abs(L.Shadows - Was.Shadows)); See("rain, snow, stars", std::abs(L.Rain - Was.Rain) + std::abs(L.Snow - Was.Snow) + std::abs(L.Stars - Was.Stars) + std::abs(L.Storm - Was.Storm));
		const double Go = std::fmod(L.Hour - Was.Hour + 24, 24) * 60; Slowest = I == 1 ? Go : std::min(Slowest, Go); Fastest = std::max(Fastest, Go); const double Values[] = {L.SunTop, L.SunLux, L.MoonLux, L.SkyLux, L.EvLow, L.EvHigh, L.Fog, L.Grip, L.Posts}; for (const double V : Values) if (!std::isfinite(V) || V < 0) { Need(false, "a number that is none"); I = 1 << 30; break; } if (I == 1 << 30) break; Was = L;
	}
	for (const Worst& X : Most) if (X.Most > .035) { Bad++; std::printf("  JUMPS: %s by %.3f in one picture at %s\n", X.Name, X.Most, ClockText(X.When).c_str()); } Need(std::popcount(unsigned(Seen)) >= 4, "it hardly changes by itself"); Need(std::abs(Slowest - 1 / 60.) < 1e-6 && std::abs(Fastest - 1 / 60.) < 1e-6, "the clock does not run evenly");

	// ---- the same everywhere: a slow computer, a fast one, and one that comes in late with what the host sends
	Weather A(5), B(5); for (Weather* X : {&A, &B}) { X->SetMinutes(48); X->Choose(0, true); X->Begin(1000.25); } std::mt19937 Rnd(3); double Ta = 1000.25, Tb = 1000.25; for (int I = 0; I < 90000; I++) A.To(Ta += .001 + double(Rnd() % 100) * .0009); while (Tb < Ta) B.To(Tb = std::min(Ta, Tb + 1 / 144.)); const auto Same = [](const Weather& P, const Weather& Q) { return P.Pack() == Q.Pack() && std::abs(P.Look().SkyLux - Q.Look().SkyLux) < 1e-9 * P.Look().SkyLux + 1e-12; }; Need(Same(A, B), "two computers see two skies");
	Weather C(99); const std::vector<uint8_t> Sent = A.Pack(); Need(Sent.size() == 166 && C.Unpack(Sent), "the host's state is not taken"); for (int I = 0; I < 30000; I++) { Ta += .05; A.To(Ta); if (I % 3 == 0) C.To(Ta - .02); } C.To(Ta); Need(Same(A, C), "a late comer sees another sky"); C.To(Ta - 5); Need(C.Pack() == A.Pack(), "going back"); std::vector<uint8_t> Junk = Sent; Junk.pop_back(); Need(!C.Unpack(Junk), "too short"); int Took = 0; for (int I = 0; I < 20000; I++) { Junk = Sent; for (int K = 0; K < 6; K++) Junk[Rnd() % Junk.size()] = uint8_t(Rnd()); Weather D; if (D.Unpack(Junk)) { Took++; D.To(D.Hour() + 3); const SkyNow L = D.Look(); if (!std::isfinite(L.EvLow) || !std::isfinite(L.Fog) || L.Grip < .5) { Need(false, "nonsense from the line gets through"); break; } } } Need(Took > 100, "nothing at all was taken");

	// ---- snow and rain in the materials: without snow nothing is different at all, with much of it the ground is white and level places first
	{
		using namespace Surface; const auto R = [&](double Lo = 0, double Hi = 1) { return float(Lo + (Hi - Lo) * double(Rnd()) / 4294967296.0); }; int Moved = 0, Out = 0; double White = 0, Wall = 0, Track = 0, Middle = 0; constexpr int N = 40000;
		for (int I = 0; I < N; I++)
		{
			const float3 C0(R(0, .5), R(0, .5), R(0, .5)), N0 = normalize(float3(R(-.4, .4), R(-.4, .4), 1)); const float4 M(R(), R(), R(), R()); const float Ro = R(.05, 1), Sp = R(0, .5), Sh = R(); float3 Nr = N0; float Rr = Ro, Sr = Sp, Hr = Sh; const auto Again = [&] { Nr = N0; Rr = Ro; Sr = Sp; Hr = Sh; }; const auto Same3 = [](float3 X, float3 Y) { return X.x == Y.x && X.y == Y.y && X.z == Y.z; };
			float3 Cr = Lying(C0, 0, R(), R(), M, Nr, Rr, Sr, Hr); Moved += !Same3(Cr, C0) || !Same3(Nr, N0) || Rr != Ro || Sr != Sp || Hr != Sh; Again(); Cr = Trodden(C0, 0, R(-9, 9), R(-3, .2), 1.85f, 0, 1, R(), M, Nr, Rr, Sr, Hr); Moved += !Same3(Cr, C0) || !Same3(Nr, N0) || Rr != Ro || Sr != Sp || Hr != Sh;
			const auto Fine = [&] { Out += !(Cr.x >= 0 && Cr.y >= 0 && Cr.z >= 0 && Cr.x < 1 && Cr.y < 1 && Cr.z < 1 && Rr >= .04f && Rr <= 1 && Sr >= 0 && Sr <= .51f && Hr >= 0 && Hr <= 1.001f && std::abs(Nr.x * Nr.x + Nr.y * Nr.y + Nr.z * Nr.z - 1) < 1e-3f); }; Again(); Cr = Lying(C0, 1, .97f, R(), M, Nr, Rr, Sr, Hr); Fine(); White += double(Grey(Cr)) / N; Again(); Cr = Lying(C0, 1, .3f, R(), M, Nr, Rr, Sr, Hr); Fine(); Wall += double(Grey(Cr)) / N; Again(); Cr = Lying(C0, R(), R(), R(), M, Nr, Rr, Sr, Hr); Fine();
			Again(); Cr = Trodden(float3(.03f, .03f, .03f), 1, 1.85f + .78f, -1, 1.85f, 0, 1, R(), M, Nr, Rr, Sr, Hr); Fine(); Track += double(Grey(Cr)) / N; Again(); Cr = Trodden(float3(.03f, .03f, .03f), 1, 1.85f, -1, 1.85f, 0, 1, R(), M, Nr, Rr, Sr, Hr); Fine(); Middle += double(Grey(Cr)) / N;
		}
		Need(!Moved, "without snow something is different"); Need(!Out, "snow out of range"); Need(White > .55 && Wall < .35 && Middle > Track * 1.8, "where the snow lies"); std::printf("snow: level ground %.2f bright, walls %.2f; on the road %.2f between the wheels, %.2f in their tracks\n", White, Wall, Middle, Track);
	}
	// ---- what comes next is known, and a sky goes on where it was left
	{
		int Seen = 0; for (uint32_t Seed = 1; Seed <= 12; Seed++)
		{
			Weather W(Seed); W.SetMinutes(48); W.SetHour(9); W.Choose(0, true); W.Begin(0); W.To(700 + Seed * 37); const auto Next = W.Ahead(4); Need(Next.size() == 4, "a forecast"); const double T0 = 700 + Seed * 37; double T = T0; WeatherKind Was = W.Kind(); std::vector<Weather::Spell> Real; for (const auto& N : Next) if (N.Is != Was) { Real.push_back(N); Was = N.Is; } Was = W.Kind();
			Weather B; Need(B.Resume(W.Keep()) && B.Keep() == W.Keep() && B.Hour() == W.Hour(), "kept as text"); B.Begin(50); B.To(150); Weather C = W; C.To(T0 + 100); Need(std::abs(B.Hour() - C.Hour()) < .01 && B.Kind() == C.Kind() && std::abs(B.Wet() - C.Wet()) < .01, "another evening goes on from there");
			for (const auto& N : Real) { while (W.Kind() == Was && T < T0 + 3000) W.To(T += .5); Need(W.Kind() == N.Is && std::abs(T - T0 - N.In) < 2, "the forecast was wrong"); Was = W.Kind(); Seen++; } if (Seed < 4) std::printf("%s, then: %s\n", WeatherNames()[size_t(B.Kind()) + 1].c_str(), B.Soon().c_str());
		}
		Need(Seen > 20, "it changes"); Weather W; W.Choose(4, true); Need(W.Ahead(3).empty() && W.Soon().empty(), "no forecast for chosen weather"); Need(!W.Resume("") && !W.Resume("zz") && !W.Resume(std::string(332, 'f')), "nonsense is no sky");
	}
	std::printf("%d wrong\n", Bad); return Bad ? 1 : 0;
}
