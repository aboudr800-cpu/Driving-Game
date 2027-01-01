#include "Cabin/CabinState.h"
#include <algorithm>
#include <cmath>

namespace Ride
{
	const std::array<NamedColor, 9> LedColors = {{{0xff3a28, "Red"}, {0xff7a1a, "Orange"}, {0xffe2bd, "Warm white"}, {0x8cff2a, "Lime"}, {0x19e0c8, "Aqua"}, {0x2f7bff, "Blue"}, {0x6a5cff, "Indigo"}, {0xb026ff, "Violet"}, {0xff3ca0, "Pink"}}}; const std::array<const char*, 4> LedModes = {"Steady", "Breathe", "Flow", "Music"};
	const char* LitName(Lit K) { static const char* const N[] = {"Dome light", "Left map light", "Right map light", "Hazard lights", "Ambient light", "Ambient color", "Ambient brightness", "Light mode", "Starlights", "Star brightness", "Twinkle"}; return N[size_t(K)]; }
	CabinLook CabinOf(const std::string& Id) { CabinLook L; if (Id == "m4") L.Led = 0x6a5cff; else if (Id == "trackhawk") L.Led = 0xff2a1a; else if (Id == "gtd") L.Led = 0x2f7bff; else if (Id == "mclaren") L.Led = 0xff7a1a; else if (Id == "svj") L.Led = 0x8cff2a; else if (Id == "huracan") { L.Led = 0xff7a1a; L.bStars = false; } else if (Id == "gt2rs") { L.Led = 0xffe2bd; L.bStars = false; } else if (Id == "nismo") { L.Led = 0xff3048; L.bStars = L.bLeds = false; } else if (Id == "nascar") { L.Led = 0xff1408; L.bLeds = false; } else if (Id == "sp3") { L.Led = 0xff3a28; L.bStars = false; } else if (Id == "gt3r") { L.Led = 0xff1408; L.bLeds = L.bStars = false; } return L; }
	bool CabinHas(const std::string& Id, Lit K)
	{
		static const char* const Known[] = {"m4", "trackhawk", "gtd", "rx7", "mclaren", "gt2rs", "svj", "nismo", "nascar", "huracan", "sp3", "gt3r"}; if (std::none_of(std::begin(Known), std::end(Known), [&](const char* N) { return Id == N; })) return false; if (Id == "nascar" || Id == "gt3r") return K == Lit::MapL || (Id == "gt3r" && (K == Lit::Dome || K == Lit::Hazard)) || K == Lit::Ambient || K == Lit::Color || K == Lit::Bright || K == Lit::Mode;
		switch (K) { case Lit::MapL: case Lit::MapR: return Id != "nismo"; case Lit::Stars: case Lit::StarBright: case Lit::Twinkle: return Id != "svj" && Id != "huracan" && Id != "sp3"; default: return true; }
	}
	double CabinState::Get(Lit K) const
	{
		if (int(K) < 4) return Has(K) && Lamps[size_t(K)]; if (!Look) return 0; switch (K) { case Lit::Ambient: return Look->bLeds; case Lit::Color: return Look->Led; case Lit::Bright: return Look->Bright; case Lit::Mode: return int(Look->Mode); case Lit::Stars: return Look->bStars; case Lit::StarBright: return Look->StarBright; default: return Look->bTwinkle; }
	}
	bool CabinState::Set(Lit K, double V)
	{
		if (!Has(K) || !Look || !std::isfinite(V)) return false; const CabinLook Was = *Look; const auto Lamp = Lamps; if (int(K) < 4) Lamps[size_t(K)] = V > 0; else switch (K) { case Lit::Ambient: Look->bLeds = V > 0; break; case Lit::Color: if (V >= 0 && V <= 0xffffff) Look->Led = uint32_t(V); break; case Lit::Bright: Look->Bright = Clamp(V, 0, 1); break; case Lit::Mode: if (V >= 0 && V < 4) Look->Mode = LedMode(int(V)); break; case Lit::Stars: Look->bStars = V > 0; break; case Lit::StarBright: Look->StarBright = Clamp(V, 0, 1); break; default: Look->bTwinkle = V > 0; }
		if (*Look == Was && Lamps == Lamp) return true; Version++; if (Changed) Changed(K); if ((K == Lit::Color || K == Lit::Bright || K == Lit::Mode) && !Look->bLeds && Look->Bright > 0) { Look->bLeds = true; Version++; if (Changed) Changed(Lit::Ambient); } return true; // choosing a colour with the lights off means they are wanted
	}
	bool CabinState::Next(Lit K)
	{
		const double V = Get(K); if (K == Lit::Color) { size_t I = 0; while (I < LedColors.size() && LedColors[I].Rgb != uint32_t(V)) I++; return Set(K, LedColors[I < LedColors.size() ? (I + 1) % LedColors.size() : 0].Rgb); } if (K == Lit::Bright || K == Lit::StarBright) { for (const double S : {.25, .5, .75, 1.}) if (S > V + .01) return Set(K, S); return Set(K, .25); } if (K == Lit::Mode) return Set(K, (int(V) + 1) % 4); return Set(K, V > 0 ? 0 : 1);
	}
	std::string CabinState::Say(Lit K) const { const double V = Get(K); if (K == Lit::Color) { for (const NamedColor& C : LedColors) if (C.Rgb == uint32_t(V)) return C.Name; return "My color"; } if (K == Lit::Mode) return LedModes[size_t(V)]; if (K == Lit::Bright || K == Lit::StarBright) return std::to_string(int(std::lround(V * 100))) + "%"; return V > 0 ? "On" : "Off"; }

	static double Soft(double A, double B, double X) { X = Clamp((X - A) / (B - A), 0, 1); return X * X * (3 - 2 * X); }
	double FadeTo(Fades K, double Now, double Want, double Dt) { static constexpr double T[][2] = {{.35, .9}, {.15, .15}, {.15, .15}, {.5, .5}, {1.2, .8}, {.08, .16}}; const auto& F = T[size_t(K)]; return Want > Now ? std::min(Want, Now + Dt / F[0]) : std::max(Want, Now - Dt / F[1]); }
	Glow ModeNow(LedMode M, double T, double N, double Beat)
	{
		if (M == LedMode::Breathe) return {.45 + .55 * std::pow(.5 - .5 * std::cos(T / 5.2 * Pi * 2), 1.3), 0}; if (M == LedMode::Flow) { const double H = std::fmod(T / 40 + N / 14, 1); return {1, H < 0 ? H + 1 : H}; } if (M == LedMode::Music) return {.55 + .45 * Beat, std::max(0., Beat - .6) / .4 * 24 / 360}; return {};
	}
	// Up within 50 ms, down within half a second, measured against the loudest of the last few seconds so that quiet songs count too. Never more than three pulses a second, and never below .55: it is no strobe.
	double BeatEar::Follow(double Bass, double Dt)
	{
		Most = std::max({Bass, Most * std::exp(-Dt / 6), .02}); if (Mean < 0) Mean = Bass; Mean += (Bass - Mean) * (1 - std::exp(-Dt / .9)); Since += Dt; const double Hit = Clamp((Bass - Mean * .85) / std::max(.02, Most - Mean * .85), 0, 1); if (Hit > Beat + .15 && Since > 1 / 3.) { Since = 0; Aim = Hit; } return Beat = Since < .05 ? Beat + (Aim - Beat) * std::min(1., Dt / std::max(.004, .05 - Since)) : Beat * std::exp(-Dt / .2);
	}
	double BeatEar::Rest(double Dt) { return Beat *= std::exp(-Dt / .2); } double CalmBeat(double T) { const double X = std::fmod(T * 96 / 60, 1); return .7 * Soft(0, .08, X) * std::exp(-std::max(0., X - .08) * 3.2); }
	static constexpr double FlashRate = 1.45; double HazardFlash(double T) { double X = std::fmod(T * FlashRate, 1); if (X < 0) X += 1; const double S = X / FlashRate, Half = .5 / FlashRate; return X < .5 ? Soft(0, .06, S) : 1 - Soft(0, .12, S - Half); } int HazardRelay(double T) { return int(std::floor(T * FlashRate * 2)); }
	double HushTo(double Now, double Speed, double Dt) { const double Want = std::abs(Speed) > 2.2 ? .45 : 1, By = std::min(std::abs(Want - Now), Dt * .55 / 3); return Want > Now ? Now + By : Now - By; } // above walking pace the lamps go down, so that they do not light up the windscreen
	std::optional<Hello> Welcome(double T) { if (!(T >= 0 && T < 4.6)) return std::nullopt; return Hello{Soft(0, .5, T), Soft(.3, .9, T), .6 * Soft(.1, .6, T) * (1 - Soft(2.1, 4.6, T))}; }
	double PushNow(double T, double Up) { return std::min(Soft(0, .045, T), Up < 0 ? 1 : 1 - Soft(0, .09, std::min(Up, T - .06))); } double BackLight(double Dark) { return .55 * Soft(.15, .5, Dark); }
	std::array<double, 3> Turned(std::array<double, 3> C, double By, bool bFull)
	{
		if (By == 0 && !bFull) return C; const auto [R, G, B] = C; const double Top = std::max({R, G, B}), Low = std::min({R, G, B}), D = Top - Low; double H = D < 1e-6 ? 0 : Top == R ? std::fmod((G - B) / D + 6, 6) : Top == G ? (B - R) / D + 2 : (R - G) / D + 4, S = Top > 0 ? D / Top : 0; if (bFull) S = std::max(S, .92); H = std::fmod(H / 6 + By, 1) * 6; const auto F = [&](double N) { const double K = std::fmod(N + H, 6); return Top * (1 - S * std::max(0., std::min({K, 4 - K, 1.}))); }; return {F(5), F(3), F(1)};
	}
	std::array<double, 3> Linear(uint32_t N) { const auto F = [](uint32_t V) { const double X = V / 255.; return X <= .04045 ? X / 12.92 : std::pow((X + .055) / 1.055, 2.4); }; return {F(N >> 16 & 255), F(N >> 8 & 255), F(N & 255)}; }
	uint32_t ToRgb(HueSat C) { const auto F = [&C](double N) { const double K = std::fmod(N + C.Hue * 6, 6); return uint32_t(std::floor(255 * (1 - C.Sat * std::max(0., std::min({K, 4 - K, 1.}))) + .5)); }; return F(5) << 16 | F(3) << 8 | F(1); }
	HueSat FromRgb(uint32_t N) { const double R = N >> 16 & 255, G = N >> 8 & 255, B = N & 255, M = std::max({R, G, B}), D = M - std::min({R, G, B}); return {D > 0 ? std::fmod((M == R ? (G - B) / D : M == G ? 2 + (B - R) / D : 4 + (R - G) / D) / 6 + 1, 1) : 0, M > 0 ? D / M : 0}; }

	void PowerWindow::Press() { Held = 0; if (bMoves) { bMoves = false; return; } Way = At < .02 ? 1 : At > .98 ? -1 : -Way; bMoves = true; } void PowerWindow::Set(double To) { Goal = To; Way = To > At ? 1 : -1; bMoves = std::abs(To - At) > .01; }
	void PowerWindow::Step(double Dt, bool bDown) { if (bDown) Held += Dt; else { if (Held > .35 && bMoves) bMoves = false; Held = 0; } if (!bMoves) { Goal = -1; return; } const double End = Goal >= 0 ? Goal : Way > 0 ? 1 : 0, By = std::min(std::abs(End - At), Dt / 2.6); At += End > At ? By : -By; if (At == End) bMoves = false; }

	const char* WiperName(WiperMode M) { static const char* const N[] = {"Auto", "Off", "Slow", "Fast"}; return N[size_t(M)]; }
	void Wipers::Step(double Dt, double Falling, bool bSnows, double Speed)
	{
		Drops += Dt * (.35 * Falling + .5 * Falling * Falling); /* in the heaviest rain a stroke of the wipers stays ahead of the new drops */ Water = Clamp(Water + (Falling > .02 ? Falling * Dt / 5 : -Dt * (1 + Speed / 15) / 30), 0, 1); Snow += ((bSnows ? 1 : 0) - Snow) * (1 - std::exp(-Dt)); Need += ((Falling > .03 ? 1 : 0) - Need) * (1 - std::exp(-Dt / 1.2)); const bool bAuto = Mode == WiperMode::Auto, bOn = Mode == WiperMode::Off ? false : bAuto ? Need > .35 : true;
		if (!bMoves) { Wait -= Dt; if (!bOn || Wait > 0) return; bMoves = true; At = 0; Last = Began; Began = Drops; Strokes++; Length = Mode == WiperMode::Fast || (bAuto && Falling > .8 && !bSnows) ? .95 : 1.3; return; }
		const bool bOut = At < Length / 2; At += Dt; if (bOut && At >= Length / 2) Strokes++; if (At >= Length) { bMoves = false; At = 0; Ended = Drops; Wait = Mode == WiperMode::Slow ? 2 : bAuto ? bSnows ? 1.6 : Clamp(.75 - Falling, 0, 1) * 2 : 0; }
	}
	double Wipers::Wiped(double A) const
	{
		const double Up = std::acos(1 - 2 * A) / (2 * Pi), Down = 1 - Up; if (!bMoves) return Began + (Ended - Began) * Down; const double K = At / Length; const auto Now = [&](double T) { return Began + (Drops - Began) * T / std::max(K, 1e-6); }; return K > Down ? Now(Down) : K > Up ? Now(Up) : Last + (Ended - Last) * Down;
	}
}
