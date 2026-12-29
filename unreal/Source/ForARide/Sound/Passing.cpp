#include "Passing.h"
#include <algorithm>
#include <cmath>

namespace Ride
{
	PassingSound::PassingSound(double Rate, const WavLoader& Load) : Hz(Rate)
	{
		if (!TyreClip.Read(Load, "ambience_tyres", 4)) { Missing++; TyreClip = {}; } if (!Truck.Read(Load, "ambience_diesel", 5.2046)) { Missing++; Truck = {}; } size_t N = 1024; while (double(N) < Hz * .75) N *= 2; for (One& O : All) O.Line.assign(N, 0.f); for (Biquad& B : Shut) B.LowPass(18000, Hz); // .75 s: 190 m and more
	}
	// A head 17.5 cm wide, as in Radio.cpp: the far ear hears it up to .66 thousandths of a second later and without most of its highs; from behind both lose some.
	PassingSound::HeadNow PassingSound::HeadFor(double Right, double Ahead)
	{
		const double L = std::max(1., std::hypot(Right, Ahead)), S = Right / L, F = Ahead / L, A = std::asin(Clamp(S, -1, 1)); HeadNow W; W.Late = .0875 / 343 * (A + std::sin(A)); const double Behind = Clamp(-F, 0, 1); for (int E = 0; E < 2; E++) { const double To = E ? S : -S; W.High[E] = Clamp(.80 + .42 * To, .12, 1.2) * (1 - .30 * Behind) * (To < 0 ? 1 + .45 * To : 1); W.Gain[E] = 1 + .34 * To; } return W;
	}
	void PassingSound::Set(const std::vector<PassingCar>& Cars, const Shell& Car)
	{
		std::vector<std::pair<double, const PassingCar*>> Near; for (const PassingCar& C : Cars) if (const double D = std::max(1.5, std::sqrt(C.Right * C.Right + C.Up * C.Up + C.Ahead * C.Ahead) - C.Length * .3); D < Reach && C.Loud > 0) Near.push_back({D, &C}); std::sort(Near.begin(), Near.end(), [](const auto& A, const auto& B) { return A.first < B.first; }); if (Near.size() > size_t(Most)) Near.resize(size_t(Most));
		const std::lock_guard<std::mutex> L(Door); Around = Car; for (One& O : All) if (O.bUsed && std::none_of(Near.begin(), Near.end(), [&O](const auto& N) { return N.second->Id == O.Id; })) O.bUsed = false;
		for (const auto& [D, C] : Near) { One* P = nullptr; for (One& O : All) if (O.bUsed && O.Id == C->Id) P = &O; if (!P) for (One& O : All) if (!O.bUsed && O.Vol < .002 && !P) P = &O; if (!P) continue; if (!P->bUsed) { P->bUsed = P->bNew = true; P->Id = C->Id; } P->At = *C; P->Far = D; } Now = int(Near.size());
	}
	void PassingSound::Horn(double Right, double Ahead, bool bHeavy, double Dice)
	{
		const double D = std::hypot(Right, Ahead); if (D > 120) return; const std::lock_guard<std::mutex> L(Door); Toot& T = Toots[size_t(NextToot)]; NextToot = (NextToot + 1) % int(Toots.size()); T = {}; T.At = -D / 343; T.Long = bHeavy ? .9 : .22 + Dice * .4; T.Loud = .16 / (1 + D / 14); T.Cut = (bHeavy ? 900 : 2600) / (1 + D / 90); const HeadNow W = HeadFor(Right, Ahead); T.Lag = W.Late * Hz; for (int E = 0; E < 2; E++) T.Gain[E] = W.Gain[E] * std::sqrt(W.High[E]);
		const double Mine = std::fmod(Dice * 7.7, 1.); if (bHeavy) { T.Tones = 3; T.Pitch[0] = 150; T.Pitch[1] = 188; T.Pitch[2] = 224; } else { T.Tones = 2; T.Pitch[0] = 408 + Mine * 30; T.Pitch[1] = 508 + Mine * 38; }
	}
	void PassingSound::Add(float* Out, int Frames)
	{
		const std::lock_guard<std::mutex> L(Door); bool bAny = false; Bus.assign(size_t(Frames) * 2, 0.f); const double Slow = 1 - std::exp(-1 / (.05 * Hz)), Soft = 1 - std::exp(-1 / (.03 * Hz)), LowK = 1 - std::exp(-2 * Pi * 1100 / Hz), DeepK = 1 - std::exp(-2 * Pi * 160 / Hz), SawK = 1 - std::exp(-2 * Pi * 320 / Hz);
		for (One& O : All)
		{
			if (!O.bUsed && O.Vol < 1e-5) { O.Vol = 0; continue; } bAny = true; const PassingCar& C = O.At; const double V = C.Speed, Big = C.bHeavy ? 1.9 : C.bSlow ? 1.35 : 1, D = O.Far, A = Clamp(C.Acc, -1, 1); const HeadNow W = HeadFor(C.Right, C.Ahead); const size_t Mask = O.Line.size() - 1;
			const double Vol = O.bUsed ? C.Loud * (1 + Around.Covered * .5) / (1 + std::pow(D / (9 + 5 * Around.Covered), 1.35)) * Clamp((Reach - D) / 30, 0, 1) : 0, Late = std::min(D / 343, .5) * Hz, Tyres = std::pow(V / 30, 1.6) * .5 * Big, Low = V / 30 * .55 * Big, Motor = (C.bHeavy ? .24 : .1) * (.5 + .5 * std::max(0., A)), Diesel = Truck.Ready() ? C.bHeavy ? .5 : C.bSlow ? .14 : 0 : 0, Pitch = (C.bHeavy ? 38 + V * 1.1 : 52 + V * 2.2) * (1 + .08 * A) / Hz;
			if (O.bNew) { O.bNew = false; std::fill(O.Line.begin(), O.Line.end(), 0.f); O.Late = O.LateSoft = Late; O.Vol = 0; O.Tyres = Tyres; O.Low = Low; O.Motor = Motor; O.Diesel = Diesel; O.Lag = W.Late * Hz; for (int E = 0; E < 2; E++) { O.High[E] = W.High[E]; O.Ear[E] = W.Gain[E]; } const double Dice = std::fmod(double(O.Id % 9973) * .61803, 1.); O.TyreAt = TyreClip.Ready() ? TyreClip.Start(Dice) : 0; O.DieselAt = Truck.Ready() ? Truck.Start(Dice) : 0; }
			const double Bright = Clamp((1600 + V * 130) * 14 / (14 + D), 350, 9000), TyreK = 1 - std::exp(-2 * Pi * Bright / Hz), TyreStep = TyreClip.Ready() ? TyreClip.Rate() / Hz * (.72 + V * .009) / std::sqrt(Big) : 0, DieselStep = Truck.Ready() ? Truck.Rate() / Hz * (C.bHeavy ? 1.15 : 1.7) * (1 + V * .013) * (1 + .06 * A) : 0, Road = 1.4 * .7 / std::max(1.5, D) / 343 * Hz;
			for (int I = 0; I < Frames; I++)
			{
				O.LateSoft += (Late - O.LateSoft) * Soft; O.Late += (O.LateSoft - O.Late) * Soft; O.Vol += (Vol - O.Vol) * Slow; O.Tyres += (Tyres - O.Tyres) * Slow; O.Low += (Low - O.Low) * Slow; O.Lag += (W.Late * Hz - O.Lag) * Slow; Seed = Seed * 1664525u + 1013904223u; const double N = double(Seed >> 8) / 8388608 - 1;
				O.Up += ((TyreClip.Ready() ? double(TyreClip.Next(O.TyreAt, TyreStep)) : N * .3) - O.Up) * TyreK; O.Up2 += (O.Up - O.Up2) * TyreK; O.Deep += (N - O.Deep) * DeepK; O.Deep2 += (O.Deep - O.Deep2) * DeepK; O.Phase += Pitch; if (O.Phase >= 1) O.Phase -= 1; O.Saw += (O.Phase * 2 - 1 - O.Saw) * SawK; O.Saw2 += (O.Saw - O.Saw2) * SawK; double X = O.Up2 * O.Tyres + O.Deep2 * O.Low * 1.3 + O.Saw2 * Motor; if (Diesel > 0) X += double(Truck.Next(O.DieselAt, DieselStep)) * Diesel;
				O.Line[O.Head & Mask] = float(X); const auto Read = [&O, Mask](double Back) { const double P = double(O.Head) + double(O.Line.size()) - Back; const auto K = size_t(P); const float F = float(P - double(K)), Q = O.Line[K & Mask]; return double(Q + (O.Line[(K + 1) & Mask] - Q) * F); };
				const double Again = Read(O.Late + 40 + Road) * .45; for (int E = 0; E < 2; E++) { O.High[E] += (W.High[E] - O.High[E]) * Slow; O.Ear[E] += (W.Gain[E] - O.Ear[E]) * Slow; const double Y = Read(O.Late + 40 + (E ? -O.Lag : O.Lag) * .5) + Again; O.Lp[E] += (Y - O.Lp[E]) * LowK; Bus[size_t(I * 2 + E)] += float((O.Lp[E] + (Y - O.Lp[E]) * O.High[E]) * O.Ear[E] * O.Vol); } O.Head++;
			}
		}
		for (Toot& T : Toots) if (T.Loud > 0)
		{
			bAny = true; const double K = 1 - std::exp(-2 * Pi * T.Cut / Hz); for (int I = 0; I < Frames; I++) { T.At += 1 / Hz; const double E = Clamp(T.At / .015, 0, 1) * Clamp((T.Long + .05 - T.At) / .05, 0, 1); if (T.At > T.Long + .06) { T.Loud = 0; break; } double X = 0; for (int N = 0; N < T.Tones; N++) { T.Phase[N] += T.Pitch[N] / Hz; if (T.Phase[N] >= 1) T.Phase[N] -= 1; X += T.Phase[N] * 2 - 1; } T.Low += (X * E * T.Loud - T.Low) * K; const size_t H = T.Head++; T.Line[H & 63] = float(T.Low); const auto Late = size_t(std::min(60., std::abs(T.Lag))); const double Far = double(T.Line[(H + 64 - Late) & 63]); Bus[size_t(I * 2)] += float((T.Lag > 0 ? Far : T.Low) * T.Gain[0]); Bus[size_t(I * 2 + 1)] += float((T.Lag > 0 ? T.Low : Far) * T.Gain[1]); }
		}
		if (!bAny) return; Top += (Around.Top() - Top) * std::min(1., Frames / Hz / .1); const double To = Around.Gain(); for (Biquad& B : Shut) { const Biquad Was = B; B.LowPass(Top, Hz); B.X1 = Was.X1; B.X2 = Was.X2; B.Y1 = Was.Y1; B.Y2 = Was.Y2; } for (int I = 0; I < Frames; I++) { Gain += (To - Gain) * Slow; for (int E = 0; E < 2; E++) Out[I * 2 + E] += float(Shut[E].Next(double(Bus[size_t(I * 2 + E)])) * Gain); } // what one's own shut windows leave of it
	}
}
