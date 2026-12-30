#include "Air.h"
#include <algorithm>
#include <cmath>

namespace Ride
{
	// Another pitch without a click: the filter goes on with what it holds.
	static void Keep(Biquad& B, const auto& Tune) { const Biquad Was = B; Tune(B); B.X1 = Was.X1; B.X2 = Was.X2; B.Y1 = Was.Y1; B.Y2 = Was.Y2; }
	AirSound::AirSound(double Rate, const WavLoader& Load) : Hz(Rate)
	{
		if (!City.Read(Load, "ambience_city", 26)) { Missing++; City = {}; } else { CityAt[0] = City.Start(.1); CityAt[1] = City.Start(.55); } // each ear its own part of it, so that the city lies all round
		if (!Folk.Read(Load, "ambience_casino", 48)) { Missing++; Folk = {}; } else { FolkAt[0] = Folk.Start(.1); FolkAt[1] = FolkAt[0] + .021 * Folk.Rate(); } // the same music for both ears, a little apart
		for (int E = 0; E < 2; E++) { Shut[E].LowPass(18000, Hz); Gusts[E].BandPass(260, .9, Hz); Rush[E].BandPass(500, .5, Hz); } Buffet.LowPass(78, Hz); Motor.BandPass(420, 3, Hz); Rubs.BandPass(500, .9, Hz);
	}
	void AirSound::Set(const AirNow& To) { const std::lock_guard<std::mutex> L(Door); Now = To; }
	void AirSound::Wipe(double Water, double Seconds) { const std::lock_guard<std::mutex> L(Door); Rub = {0, std::max(.2, Seconds / 2), .03 + .02 * (1 - Clamp(Water, 0, 1))}; }
	void AirSound::Add(float* Out, int Frames)
	{
		const std::lock_guard<std::mutex> L(Door); if (Folk.Ready() && (Club > 1e-4 || FolkIs > 1e-4)) for (int I = 0; I < Frames; I++) { FolkIs += (Club - FolkIs) / (.35 * Hz); for (int E = 0; E < 2; E++) Out[I * 2 + E] += float(double(Folk.Next(FolkAt[E], Folk.Rate() / Hz)) * FolkIs); }
		const Shell& S = Now.Car; const double Free = 1 - Clamp(S.Covered, 0, 1), V = Now.Speed, In = S.bInside ? 1 : 0; T += Frames / Hz;
		const double Want[5] = {Clamp(Now.Town, 0, 1) * Free * (S.bInside ? .7 : 1) * .5 * S.Gain(), std::max(0., Now.Gust - 3) * .012 * Free * (1 + .6 * std::sin(T * .7) * std::sin(T * .23)) * S.Gain(), In * std::min(.5, V * V / 8100 * .5) * 1.4 * S.Open, In * Now.Window * std::min(.85, V * V / 2025 * .7) * (1 + .35 * std::sin(T * 13) * std::sin(T * 3.1)), In * (Now.bWinding ? .09 : 0)};
		Top += (S.Top() - Top) * std::min(1., Frames / Hz / .1); const double Slow = 1 - std::exp(-1 / (.25 * Hz)), Quick = 1 - std::exp(-1 / (.05 * Hz)), Near = .5 + .5 * Clamp(Now.Side, -1, 1), Ear[2] = {1 - .55 * Near, 1 - .55 * (1 - Near)}; bool bAny = Rub.At >= 0; for (int K = 0; K < 5; K++) bAny = bAny || Want[K] > 1e-6 || Is[K] > 1e-6; if (!bAny) return;
		for (int E = 0; E < 2; E++) { Keep(Shut[E], [&](Biquad& B) { B.LowPass(Top, Hz); }); Keep(Rush[E], [&](Biquad& B) { B.BandPass(420 + V * 11, .5, Hz); }); }
		for (int I = 0; I < Frames; I++)
		{
			for (int K = 0; K < 5; K++) Is[K] += (Want[K] - Is[K]) * (K < 2 ? Slow : Quick); const double Shake = Is[3] > 1e-6 ? Buffet.Next(Noise()) * Is[3] * 2.6 : 0, Winds = Is[4] > 1e-6 ? Motor.Next(Noise()) * Is[4] : 0;
			for (int E = 0; E < 2; E++) { double O = City.Ready() && Is[0] > 1e-6 ? double(City.Next(CityAt[E], City.Rate() / Hz)) * Is[0] : 0; const double N = Noise(); O = Shut[E].Next(O + Gusts[E].Next(N) * Is[1]); Out[I * 2 + E] += float(O + Rush[E].Next(N) * Is[2] * Ear[E] + (Shake + Winds) * (.45 + .55 * Ear[E])); } // the window is beside one ear, but air that shakes a whole cabin shakes both
			if (Rub.At < 0) continue; const double U = Rub.At / Rub.Long; if (U >= 1) { Rub.At = -1; continue; } if (I % 64 == 0) Keep(Rubs, [&](Biquad& B) { B.BandPass(U < .5 ? 380 + 480 * U : 620 - 520 * (U - .5), .9, Hz); }); const double Up = 1 - std::abs(U * 2 - 1), Tick = Rub.At < .1 ? std::sin(2 * Pi * 74 * Rub.At) * .06 * std::min(1., Rub.At / .012) * std::exp(-std::max(0., Rub.At - .012) * 54) : 0, W = Rubs.Next(Noise()) * Rub.Loud * Up, Pan = (U - .5) * .5; Out[I * 2] += float(W * (1 - Pan) + Tick); Out[I * 2 + 1] += float(W * (1 + Pan) + Tick); Rub.At += 1 / Hz; // a thump where it turns round, then a soft rub across the glass
		}
	}
}
