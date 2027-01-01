#include "Cabin/Cabin.h"
#include <algorithm>
#include <cmath>
#include <map>

namespace Ride
{
#include "Cabin/Places.inc"
	static const std::vector<CabinPlaces> PrizePlaces = {
#include "Cabin/PrizePlaces.inc"
	};
	const CabinPlaces* PlacesOf(const std::string& Car) { for (const auto* const L : {&AllPlaces, &PrizePlaces}) for (const CabinPlaces& P : *L) if (Car == P.Car) return &P; return nullptr; }
	std::optional<Lit> LitOf(const std::string& D) { static const std::map<std::string, Lit> M = {{"dome", Lit::Dome}, {"mapL", Lit::MapL}, {"mapR", Lit::MapR}, {"hazard", Lit::Hazard}, {"ambient", Lit::Ambient}, {"led", Lit::Color}, {"ledBright", Lit::Bright}, {"stars", Lit::Stars}}; const auto F = M.find(D); return F == M.end() ? std::nullopt : std::optional(F->second); }
	std::string KeyName(const std::string& Car, const std::string& D)
	{
		if (D.starts_with("color")) return LedColors[size_t(D[5] - '1')].Name; if (Car == "nascar" || Car == "gt3r") { static const std::map<std::string, const char*> R = {{"mapL", "Map light"}, {"ambient", "Glow under the dash"}, {"ledBright", "Glow brightness"}, {"music", "Radio"}}; if (const auto F = R.find(D); F != R.end()) return F->second; }
		static const std::map<std::string, const char*> W = {{"dome", "Dome light"}, {"mapL", "Left map light"}, {"mapR", "Right map light"}, {"ambient", "Ambient light"}, {"led", "Next color"}, {"ledBright", "Ambient brightness"}, {"stars", "Starlights"}, {"hazard", "Hazard lights"}, {"window", "Driver’s window"}, {"volume", "Volume"}, {"mute", "Mute"}, {"screen", "Screen off"}, {"home", "Screen home"}, {"music", "Music"}, {"wipers", "Wipers"}, {"doorL", "Left door"}, {"doorR", "Right door"}}; const auto F = W.find(D); return F == W.end() ? D : F->second;
	}
	bool OnScreen(const CabinPlaces& P, const Vec& From, const Vec& Way, double& AtX, double& AtY)
	{
		const Vec N = P.Across.Cross(P.Up); const double D = N.Dot(Way); if (std::abs(D) < 1e-12) return false; const double K = N.Dot(P.Screen - From) / D; if (!(K > 0)) return false; const Vec Q = From + Way * K - P.Screen; const double Uu = P.Across.Dot(P.Across), Vv = P.Up.Dot(P.Up), Uv = P.Across.Dot(P.Up), Pu = Q.Dot(P.Across), Pv = Q.Dot(P.Up), Z = Uu * Vv - Uv * Uv; AtX = (Pu * Vv - Pv * Uv) / Z; AtY = 1 - (Pv * Uu - Pu * Uv) / Z; return AtX >= 0 && AtX <= 1 && AtY >= 0 && AtY <= 1;
	}

	void CabinHand::Fit(const CabinPlaces* Of) { P = Of; Keys.assign(P ? P->Keys.size() : 0, Key()); Over = Held = -1; }
	int CabinHand::Find(const Vec& Eye, const Vec& Way, double Reach, const std::function<bool(int, Vec&, Vec&)>& Moved) const
	{
		int Best = -1; double Least = 1; if (P) for (size_t K = 0; K < P->Keys.size(); K++) { const CabinKey& B = P->Keys[K]; Vec At = B.At, N = B.N; if (Moved && !Moved(int(K), At, N)) continue; if (N.Dot(Way) > -.05) continue; const double Along = (At - Eye).Dot(Way); if (Along < .05 || Along > 1.6) continue; const std::string D = B.Do; const double Keep = int(K) == Over ? .72 : 1, Wide = B.Wide > 0 ? B.Wide : D == "volume" ? .014 : D.starts_with("color") ? .008 : .009, Off = (At - Eye - Way * Along).Length() / std::max(Wide, std::min(Reach > .02 ? .026 : .02, Along * Reach)) * Keep; /* the one under the mouse is not lost by a hair */ if (Off < Least) { Least = Off; Best = int(K); } }
		return Best;
	}
	void CabinHand::Step(double Dt, const CabinState& S, double Dark, double Now)
	{
		if (!P) return; const std::string Car = P->Car; const double Back = BackLight(Dark); const std::array<double, 3> Print = Car == "nascar" || Car == "gt3r" ? std::array<double, 3>{1, .32, .03} : std::array<double, 3>{1, .81, .62}, Accent = Linear(0xff6a3a), Led = Linear(uint32_t(S.Get(Lit::Color)));
		for (size_t I = 0; I < Keys.size(); I++)
		{
			Key& K = Keys[I]; const CabinKey& B = P->Keys[I]; const std::string D = B.Do; const bool bPreset = D.starts_with("color"); const auto L = LitOf(D); const bool bOn = bPreset ? S.On(Lit::Ambient) && uint32_t(S.Get(Lit::Color)) == LedColors[size_t(D[5] - '1')].Rgb : L && *L != Lit::Color && *L != Lit::Bright && S.On(*L), bStays = (Car == "nascar" && (D == "mapL" || D == "ambient")) || (Car == "rx7" && (D == "mapL" || D == "mapR"));
			K.Hover = FadeTo(Fades::Key, K.Hover, Over == int(I) ? 1 : 0, Dt); K.T += Dt; const double LitNow = D == "hazard" && bOn ? .25 + 1.15 * HazardFlash(Now) : bOn ? 1 : 0, G = std::max({Back, LitNow * .95, K.Hover * (.35 + .65 * Back + .25 * Dark)}) + (K.Up < 0 || K.T - K.Up < .1 ? .5 : 0); // while the hazard lights flash, so does their button
			const std::array<double, 3> C = D == "hazard" ? std::array<double, 3>{1, 1, 1} : (LitNow > 0 && bPreset) || (D == "led" && Dark > .15 && S.On(Lit::Ambient)) ? Led : LitNow > 0 ? Accent : Print; for (size_t E = 0; E < 3; E++) K.Shine[E] = C[E] * G;
			if (!B.How) continue; if (bStays) { const double To = bOn ? 1 : 0, By = std::min(std::abs(To - K.Stay), Dt / .05); K.Stay += To > K.Stay ? By : -By; } if (B.How == 2) { K.Turned += (K.Want - K.Turned) * (1 - std::exp(-Dt * 20)); K.Move = K.Turned; } else K.Move = bStays ? K.Stay : PushNow(K.T, K.Up < 0 ? -1 : K.T - K.Up);
		}
		for (size_t I = 0; I < Keys.size(); I++) if (const int W = P->Keys[I].With; W >= 0 && size_t(W) < Keys.size() && Keys[I].Move > Keys[size_t(W)].Move) Keys[size_t(W)].Move = -Keys[I].Move; // two buttons that are the two ends of one rocker
	}
	CabinHand::Pose CabinHand::PoseOf(int I) const { const CabinKey& B = P->Keys[size_t(I)]; const double M = Keys[size_t(I)].Move, Tilt = (std::string(P->Car) == "nascar" ? 34 : 9) * Pi / 180; switch (B.How) { case 1: return {0, B.N * (-.0012 * M)}; case 2: return {-M * .42, {}}; case 3: return {Tilt * M, {}}; case 4: return {0, B.Axis * (.005 * M)}; default: return {}; } }

	void CabinGlow::Step(double Dt, const CabinState& S, double Speed, double Beat, double Dark)
	{
		if (!P || !S.Look) return; const CabinLook& L = *S.Look; const bool bLit = S.Has(Lit::Ambient) && L.bLeds && L.Bright > 0, bStars = S.Has(Lit::Stars) && L.bStars && L.StarBright > 0; const std::array<double, 3> Goal = Linear(L.Led); if (bFresh) { bFresh = false; Tint_ = Goal; Now[3] = bLit; Now[4] = bStars; } // what it starts with is there at once; later changes fade
		Time += Dt; const double Want[5] = {S.On(Lit::Dome) || bOpenDoor ? 1. : 0., double(S.On(Lit::MapL)), double(S.On(Lit::MapR)), double(bLit), double(bStars)}; for (int K = 0; K < 5; K++) Now[K] = FadeTo(Fades(K), Now[K], Want[K], Dt); for (size_t E = 0; E < 3; E++) Tint_[E] += (Goal[E] - Tint_[E]) * (1 - std::exp(-Dt * 9));
		std::optional<Hello> Hi; if (Wake >= 0) { Wake += Dt; Hi = Welcome(Wake); if (!Hi) Wake = -1; } if (Now[0] + Now[1] + Now[2] > 0) Quiet = HushTo(Quiet, Speed, Dt); else Quiet = std::abs(Speed) > 2.2 ? .45 : 1;
		// Lime or white light looks four times as bright as blue of the same strength, so what a strip throws goes by how bright its colour looks.
		const double Top = std::max({Tint_[0], Tint_[1], Tint_[2], .001}), Looks = (Tint_[0] * .2126 + Tint_[1] * .7152 + Tint_[2] * .0722) / Top, Base = Now[3] * L.Bright * P->LedPower, Throw = 1.92 * Base / std::sqrt(Top) / (.72 + 1.55 * Looks), Tube = Now[3] * (.16 + .5 * L.Bright) * 1.7; static constexpr double Nr[7] = {5, 6, 4, 2, 3, 0, 1};
		for (size_t K = 0; K < 7; K++) { const Glow M = ModeNow(L.Mode, Time, Nr[K], Beat); const bool bLow = Nr[K] < 2 || Nr[K] > 4; const double G = M.Level * (Hi ? bLow ? Hi->Low : Hi->High : 1); Strips[K].Tint = M.Hue != 0 || L.Mode == LedMode::Flow ? Turned(Tint_, M.Hue, L.Mode == LedMode::Flow) : Tint_; Strips[K].Tube = Tube * G; Strips[K].Throw = P->Leds[K].Strength > 0 ? Throw * G : 0; }
		for (size_t K = 0; K < 3; K++) Lamps[K] = P->Lamps[K].Power > 0 ? std::max(Now[K] * Quiet, K ? 0 : Hi ? Hi->Dome * Clamp(Dark * 2, 0, 1) : 0) : 0; Stars = std::pow(L.StarBright, 1.6) * (Now[4] > 0 ? 1 : 0); StarsUp = Now[4]; bTwinkle = L.bTwinkle;
	}

	static constexpr double Aim[3][3] = {{-.13, -.045, 1}, {0, -.035, 1}, {.17, -.045, 1}};
	MirrorSet SetMirror(const CabinPlaces& P, int I, const Vec& Eye)
	{
		const bool bFar = (I == 2) != (P.Eye.X > 0); const double Wide = I == 1 ? 1.15 : bFar ? 3.2 : 1.8; /* the one across the car is curved more, as real ones are */ const Vec To = Eye - P.Mirrors[size_t(I)].At, Out = Vec{Aim[I][0], Aim[I][1], Aim[I][2]}.Unit(); return {(To.Unit() + Out).Unit(), (Wide - 1) / 2 / std::max(.2, To.Length())}; // a curved glass shows more than a flat one
	}
	static Vec Bounced(const CabinPlaces& P, int I, const Vec& Eye, const Vec& On) { const MirrorSet M = SetMirror(P, I, P.Eye); const Vec N = (M.N + (On - P.Mirrors[size_t(I)].At) * M.Bend).Unit(), In = (On - Eye).Unit(); return In - N * (2 * In.Dot(N)); }
	MirrorShot ShotOf(const CabinPlaces& P, int I)
	{
		const MirrorAt& M = P.Mirrors[size_t(I)]; MirrorShot S; S.Way = Vec{Aim[I][0], Aim[I][1], Aim[I][2]}.Unit(); S.Right = S.Way.Cross({0, 1, 0}).Unit(); S.Up = S.Right.Cross(S.Way); S.At = M.At + S.Way * .06; double A = 0, T = 0;
		for (int K = 0; K < 32; K++) { const Vec Eye = P.Eye + Vec{K & 1 ? .1 : -.1, K & 2 ? .05 : -.05, K & 4 ? .04 : -.08}, On = M.At + Vec{(K & 8 ? .5 : -.5) * M.Size.X, (K & 16 ? .5 : -.5) * M.Size.Y, 0}, R = Bounced(P, I, Eye, On); const double F = std::max(.2, R.Dot(S.Way)); A = std::max(A, std::abs(R.Dot(S.Right)) / F); T = std::max(T, std::abs(R.Dot(S.Up)) / F); }
		S.Across = Clamp(std::max(A, T) * 1.05, .25, 1.4); S.High = int(Clamp(std::ceil(S.Wide * T * 1.05 / S.Across / 32) * 32, 192, S.Wide)); S.Tall = S.Across * S.High / S.Wide; return S;
	}
	bool MirrorShows(const CabinPlaces& P, int I, const Vec& Eye, const Vec& On, double& U, double& V) { const MirrorShot S = ShotOf(P, I); const Vec R = Bounced(P, I, Eye, On); const double F = R.Dot(S.Way); if (F < .05) return false; U = .5 + .5 * R.Dot(S.Right) / F / S.Across; V = .5 - .5 * R.Dot(S.Up) / F / S.Tall; return U >= 0 && U <= 1 && V >= 0 && V <= 1; }
	void PaddlePair::Step(double Dt, int Gear, bool bAsked, int Way)
	{
		const auto Tap_ = [this](int W) { Since[W > 0 ? 0 : 1] = 0; bClicked = true; }; if (Was != 99) { if (bAsked) Tap_(Way); else if (Gear != Was && Gear > 0 && Was > 0) Tap_(Gear - Was); } Was = Gear;
		const auto Soft = [](double A, double B, double X) { X = Clamp((X - A) / (B - A), 0, 1); return X * X * (3 - 2 * X); }; for (size_t I = 0; I < 2; I++) { Since[I] += Dt; const double T = Since[I], To = Soft(.09, .17, T) * (1 - Soft(.27, .4, T)); Pull[I] += std::max(-Dt * 14, std::min(Dt * 18, To - Pull[I])); }
	}
}
