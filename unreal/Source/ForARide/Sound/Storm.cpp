#include "Storm.h"
#include <algorithm>
#include <cmath>

namespace Ride
{
	void Storm::Step(double Dt)
	{
		Light *= std::exp(-Dt * 7); Shown *= std::exp(-Dt * 5.5); for (double& A : Again) if ((A -= Dt) <= 0) { Light = std::max(Light, .8); Shown = std::max(Shown, .75); } std::erase_if(Again, [](double A) { return A <= 0; });
		for (Roll& R : Rolls) if ((R.Wait -= Dt) <= 0) Due.push_back({R.Away, R.Way}); std::erase_if(Rolls, [](const Roll& R) { return R.Wait <= 0; });
		if (Strength <= 0 || bLed || !Random || (Next -= Dt) > 0) return; Next = (5 + Random() * 16) / std::max(.05, Strength); const int Nr = 25 + int(Random() * 216); Strike(Nr * Unit, WayOf(Nr)); // 300 m to 2.9 km
	}
	// A bolt strikes along the same way two to four times within half a second: that is the flicker.
	void Storm::Strike(double Away, double Way)
	{
		const auto Dice = [this] { return Random ? Random() : .5; }; Light = Shown = 1; Again.clear(); double T = 0; for (int N = 1 + int(Dice() * 3); N > 0; N--) Again.push_back(T += .06 + Dice() * .13); Rolls.push_back({Away / 340, Away, Way}); if (Rolls.size() > 8) Rolls.erase(Rolls.begin());
		Last = Draw(Away, Way, Dice); if (OnStrike) OnStrike(Last);
	}
	// From the cloud down, bending at every step, with arms that branch off and end in the air.
	Bolt Storm::Draw(double Away, double Way, const std::function<double()>& Random)
	{
		Bolt B; B.Away = Away; B.Way = Way; const double High = 620 + Random() * 380; const auto Run = [&](auto&& Self, Vec At, Vec Goal, double Thick, int Deep) -> void
		{
			const double Long = (Goal - At).Length(); const int N = std::max(3, int(Long / 26)); Vec Off, P = At; for (int I = 1; I <= N; I++)
			{
				const double T = double(I) / N, Free = Deep ? 1 : std::sin(Pi * T); Off = Off * .82 + Vec{Random() - .5, (Random() - .5) * .35, Random() - .5} * (Long / N * .95); const Vec Q = At + (Goal - At) * T + Off * Free; B.Parts.push_back({P, Q}); B.Thick.push_back(Thick * (Deep ? 1 - .75 * T : 1));
				if (Deep < 2 && I < N - 1 && Random() < (Deep ? .10 : .20)) { const double A = Random() * 2 * Pi, L = Long * (.12 + .22 * Random()); Self(Self, Q, Q + Vec{std::cos(A) * L * .7, -L * (.5 + .4 * Random()), std::sin(A) * L * .7}, Thick * .42, Deep + 1); } P = Q;
			}
		};
		Run(Run, {(Random() - .5) * 260, High, (Random() - .5) * 260}, {}, 1.5, 0); for (auto& [A, C] : B.Parts) { A.Y = std::max(A.Y, 0.); C.Y = std::max(C.Y, 0.); } return B;
	}

	StormSound::StormSound(double Rate, const Loader& Load) : Hz(Rate)
	{
		static const char* const Names[] = {"near-0", "near-1", "near-2", "far-0", "far-1"}; for (size_t I = 0; I < Clips.size(); I++) if (!Load(std::string("thunder_") + Names[I], Clips[I])) Missing++;
		for (int C = 0; C < 2; C++) { Hiss[C].LowPass(2600, Hz); Roof[C].BandPass(620, .6, Hz); Tyre[C].BandPass(3200, .5, Hz); }
	}
	StormSound::Take StormSound::For(double Away, double Dice, int Before_)
	{
		static constexpr int Close[] = {0, 1, 2}, Far[] = {3, 4, 1}; int Of[3], N = 0; for (int I = 0; I < 3; I++) if (const int K = Away < 1100 ? Close[I] : Far[I]; K != Before_) Of[N++] = K;
		return {Of[std::clamp(int(Dice * N), 0, N - 1)], 1.1 / (1 + Away / 1100), std::max(350., 9000 * std::exp(-Away / 800))};
	}
	void StormSound::Set(double Rain, double Speed, bool bInside, double Covered)
	{
		const double Out = 1 - Clamp(Covered, 0, 1); const std::lock_guard<std::mutex> L(Door); Want[0] = Rain * Out * .028 * (bInside ? .45 : 1); Want[1] = bInside ? Rain * Out * (.045 + Speed * .0008) : 0; Want[2] = Rain * Out * std::min(.055, Speed * .0014) * (bInside ? .6 : 1);
	}
	void StormSound::Clap(double Away, double Pan, double Dice, double Covered)
	{
		const double Roof_ = Clamp(Covered, 0, 1); const std::lock_guard<std::mutex> L(Door); const Take T = For(Away, Dice, Before); const Recording& C = Clips[size_t(T.Clip)]; if (C.Data.empty()) return; Before = T.Clip; One& O = On[size_t(Turn)]; Turn = (Turn + 1) % int(On.size()); O = {}; O.Clip = T.Clip; O.Step = C.Rate / Hz * (.9 + std::fmod(Dice * 7.3, 1.) * .16); O.Loud = T.Loud * (1 - .62 * Roof_); O.Pan = Clamp(Pan, -1, 1); O.Low.LowPass(std::min(Mix(T.Top, std::min(T.Top, 260.), Roof_), Hz * .45), Hz);
	}
	void StormSound::Add(float* Out, int Frames)
	{
		const std::lock_guard<std::mutex> L(Door); const double Ease = 1 - std::exp(-1 / (.15 * Hz)); if (Want[0] + Want[1] + Want[2] + Is[0] + Is[1] + Is[2] > 1e-6) for (int I = 0; I < Frames; I++)
		{
			for (int K = 0; K < 3; K++) Is[K] += (Want[K] - Is[K]) * Ease; for (int C = 0; C < 2; C++) { Seed = Seed * 1664525u + 1013904223u; const double N = double(Seed >> 8) / 8388608 - 1; Out[I * 2 + C] += float((N - Hiss[C].Next(N)) * Is[0] + Roof[C].Next(N) * Is[1] + Tyre[C].Next(N) * Is[2]); } // left and right each their own rain, so that it is all round
		}
		for (One& O : On) if (O.Clip >= 0)
		{
			const auto& D = Clips[size_t(O.Clip)].Data; const double A = (O.Pan * .7 + 1) * Pi / 4, Lg = std::cos(A) * O.Loud * 1.41, Rg = std::sin(A) * O.Loud * 1.41; for (int I = 0; I < Frames; I++) { const size_t K = size_t(O.At); if (K + 1 >= D.size()) { O.Clip = -1; break; } const double V = O.Low.Next(Mix(double(D[K]), double(D[K + 1]), O.At - double(K))); Out[I * 2] += float(V * Lg); Out[I * 2 + 1] += float(V * Rg); O.At += O.Step; }
		}
	}
}
