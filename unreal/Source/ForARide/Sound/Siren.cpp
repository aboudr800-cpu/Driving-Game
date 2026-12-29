#include "Sound/Siren.h"
#include <algorithm>

namespace Ride
{
	static constexpr double Two = 6.283185307179586;
	double SirenPitch(double T, bool bYelp) { const double P = std::fmod(bYelp ? T * 3.1 : T * .24, 1.), Up = bYelp ? .55 : .38, X = P < Up ? P / Up : 1 - (P - Up) / (1 - Up); return 560 + 880 * (X * X * (3 - 2 * X)); }

	void Sirens::Tune(One& S)
	{
		S.bTuned = true; { const double W = Two * 1500 / Hz, A = std::sin(W) / (2 * .7), D = 1 + A; S.Horn.B0 = A / D; S.Horn.B1 = 0; S.Horn.B2 = -A / D; S.Horn.A1 = -2 * std::cos(W) / D; S.Horn.A2 = (1 - A) / D; } // the horn: a band about 1500 Hz
		{ const double G = std::pow(10., 5. / 40), W = Two * 2600 / Hz, A = std::sin(W) / 2, D = 1 + A / G; S.Body.B0 = (1 + A * G) / D; S.Body.B1 = -2 * std::cos(W) / D; S.Body.B2 = (1 - A * G) / D; S.Body.A1 = S.Body.B1; S.Body.A2 = (1 - A / G) / D; } // and 5 dB more at 2600
	}
	void Sirens::Set(const SirenAt* All, int Count, double Dt)
	{
		const std::lock_guard<std::mutex> Lock(Door); for (One& S : On) if (S.Id >= 0) { bool bThere = false; for (int K = 0; K < Count; K++) bThere |= All[K].Id == S.Id; if (!bThere) { S.Want = 0; if (S.Gain < 1e-4) S.Id = -1; } }
		for (int K = 0; K < Count; K++)
		{
			const SirenAt& A = All[K]; One* S = nullptr; for (One& O : On) if (O.Id == A.Id) S = &O; if (!S && A.bOn) for (One& O : On) if (O.Id < 0) { O = One(); O.Id = A.Id; O.Far = A.Far; O.Phase = std::fmod(A.Id * 1.618, 4.); S = &O; break; } if (!S) continue; if (!S->bTuned) Tune(*S);
			if (Dt > 0) { S->Pull += (std::clamp((S->Far - A.Far) / Dt, -90., 90.) - S->Pull) * std::min(1., Dt * 6); S->Phase += Dt; } S->Far = A.Far; const double Bend = std::clamp(340 / (340 - S->Pull), .78, 1.35); // higher as it comes, lower as it goes
			S->Aim = SirenPitch(S->Phase, A.bYelp) * Bend; S->Want = A.bOn ? .5 / (1 + std::pow(std::max(0., A.Far - 4) / 22, 1.25)) * (1 + A.Covered * .6) : 0; S->Dull = 900 + 9000 / (1 + A.Far / 60); S->WantPan = std::clamp(A.Pan, -.8, .8);
		}
	}
	void Sirens::Add(float* Out, int Frames)
	{
		const std::lock_guard<std::mutex> Lock(Door); const double Glide = 1 - std::exp(-1 / (.012 * Hz)), Swell = 1 - std::exp(-1 / (.05 * Hz));
		for (One& S : On)
		{
			if (S.Id < 0 || (S.Want <= 0 && S.Gain < 1e-5)) continue; const double Soft = 1 - std::exp(-Two * std::min(S.Dull, Hz * .45) / Hz);
			for (int I = 0; I < Frames; I++)
			{
				S.Pitch += (S.Aim - S.Pitch) * Glide; S.Gain += (S.Want - S.Gain) * Swell; S.Pan += (S.WantPan - S.Pan) * Swell; double X = 0;
				for (size_t K = 0; K < 2; K++) { const double Step = S.Pitch * (K ? 1.004 : 1) / Hz; double& P = S.Turn[K]; P += Step; P -= std::floor(P); const auto Edge = [Step](double Q) { if (Q < Step) { Q /= Step; return Q + Q - Q * Q - 1; } if (Q > 1 - Step) { Q = (Q - 1) / Step; return Q * Q + Q + Q + 1; } return 0.; }; X += K ? ((P < .5 ? 1 : -1) + Edge(P) - Edge(std::fmod(P + .5, 1.))) * .28 : (2 * P - 1 - Edge(P)) * .4; } // a saw and a square, their corners rounded so that nothing whistles
				S.Low += (S.Body.Run(S.Horn.Run(X)) - S.Low) * Soft; const double A = (S.Pan + 1) * Two / 8, V = S.Low * S.Gain; Out[I * 2] += float(V * std::cos(A)); Out[I * 2 + 1] += float(V * std::sin(A));
			}
		}
	}
}
