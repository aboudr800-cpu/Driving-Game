#include "Echo.h"
#include <algorithm>
#include <cmath>

namespace Ride
{
	// ---- where the rocks are
	RockEars::RockEars() { for (int I = 0; I < Rays; I++) Walls[size_t(I)].Angle = double(I) / Rays * Pi * 2; }
	// Along the ground until it meets a slope that stands above the ear: tall and steep is best, a gentle hill gives next to nothing.
	RockFace RockEars::Find(const Heights& Land, const Vec& P, double Angle)
	{
		const double Dx = std::sin(Angle), Dz = -std::cos(Angle); const auto At = [&](double D) { return Land(P.X + Dx * D, P.Z + Dz * D); }; double Was = 5;
		for (double D = 5; D < Reach; D += std::max(3., D * .09))
		{
			if (At(D) > P.Y + 1.2) { double A = Was, B = D; for (int I = 0; I < 4; I++) { const double M = (A + B) / 2; if (At(M) > P.Y + 1.2) B = M; else A = M; } const double Run = 6 + B * .12, Up = At(B + Run) - P.Y - 1.2, Steep = Clamp((Up / Run - .35) / 1.1, 0, 1), Tall = std::min(1., std::max(0., At(B + Run * 2.5) - P.Y) / (6 + B * .22)); return {Angle, B, Steep * Tall}; } Was = D;
		}
		return {Angle, Reach, 0};
	}
	void RockEars::Look(const Heights& Land, const Vec& At, int Count) { for (int K = 0; K < Count; K++) { RockFace& W = Walls[size_t(Next)]; Next = (Next + 5) % Rays; W = Find(Land, At, W.Angle); } }
	// What comes back within a tenth of a second is not heard as an echo, it only thickens and dulls the engine: so the nearest walls answer softly, and every answer waits a moment longer than the plain distance.
	RockAnswer RockEars::Answer(const RockFace& W) { return {.12 + 2 * W.Far / 343, .36 * W.Back * std::min(1., W.Far / 28) / (1 + W.Far / 110), 9500 / (1 + W.Far / 260)}; }
	std::vector<int> RockEars::Pick(const std::array<RockFace, size_t(Rays)>& All)
	{
		std::array<int, size_t(Rays)> By; for (int I = 0; I < Rays; I++) By[size_t(I)] = I; std::stable_sort(By.begin(), By.end(), [&All](int A, int B) { return Answer(All[size_t(A)]).Level > Answer(All[size_t(B)]).Level; }); std::vector<int> Out; for (const int I : By) { const RockAnswer A = Answer(All[size_t(I)]); if (int(Out.size()) < Voices && A.Level > .02 && std::all_of(Out.begin(), Out.end(), [&](int J) { return std::abs(Answer(All[size_t(J)]).Delay - A.Delay) > Gap; })) Out.push_back(I); } return Out;
	}

	// ---- how it sounds
	void EchoTail::Open(double Rate, double Fade, double Dull, double Energy, double Wait)
	{
		static constexpr double Ms[8] = {29.7, 37.1, 41.1, 43.7, 53.3, 61.9, 71.3, 83.9}; for (size_t I = 0; I < 8; I++) { P[I] = {}; P[I].Line.assign(size_t(Ms[I] * Rate / 1000), 0.f); P[I].Gain = float(std::exp(-Fade * Ms[I] / 1000)); } K = 1 - std::exp(-2 * Pi * Dull / Rate); Before.assign(std::max(size_t(1), size_t(Wait * Rate)), 0.f); Head = 0; Hold = Rate * 4 / Fade;
		// As loud as it is meant to be, whatever the sound card's rate: one click goes in, and what comes out is added up.
		Size = 1; double Sum = 0; for (int I = 0; I < int(Rate * 3 / Fade); I++) { double L, R; Next(I ? 0 : 1, L, R); Sum += (L * L + R * R) / 2; } Size = std::sqrt(Energy / std::max(Sum, 1e-12)); for (Path& Q : P) { std::fill(Q.Line.begin(), Q.Line.end(), 0.f); Q.Low = 0; Q.At = 0; } std::fill(Before.begin(), Before.end(), 0.f); Left = 0;
	}
	void EchoTail::Next(double In, double& L, double& R)
	{
		if (std::abs(In) > 1e-6) Left = int(Hold); else if (Left > 0) Left--; float& B = Before[Head]; const double X = double(B); B = float(In); if (++Head >= Before.size()) Head = 0;
		double V[8], Sum = 0; for (size_t I = 0; I < 8; I++) { Path& Q = P[I]; Q.Low += (double(Q.Line[Q.At] * Q.Gain) - Q.Low) * K; V[I] = Q.Low; Sum += V[I]; } Sum *= .25; for (size_t I = 0; I < 8; I++) { Path& Q = P[I]; Q.Line[Q.At] = float(V[I] - Sum + (I & 1 ? -X : X)); if (++Q.At >= Q.Line.size()) Q.At = 0; } L = (V[0] + V[2] - V[4] + V[6]) * Size; R = (V[1] - V[3] + V[5] + V[7]) * Size;
	}

	EchoSound::EchoSound(double Rate) : Hz(Rate)
	{
		size_t N = 1024; while (double(N) < Hz * 5.3) N *= 2; Line.assign(N, 0.f); N = 1024; while (double(N) < Hz * .9) N *= 2; Slap.assign(N, 0.f); // the furthest wall answers after 2.6 s, and once more after twice that
		Hills.Open(Hz, 2.4, 3800, .152, .22); Hall.Open(Hz, 1.45, 3000, .279, .012); for (Biquad& B : Room) B.Set({Tilt::Peak, 170, 0, .6}, Hz);
		const auto Add = [this](double Ms, double Gain, double Apart) { Taps.push_back({{size_t(Ms * Hz / 1000), size_t((Ms + Apart) * Hz / 1000)}, float(Gain * .01245)}); }; for (const auto& [Ms, A] : {Pair{17, .9}, Pair{31, .7}, Pair{46, .62}, Pair{63, .5}, Pair{88, .4}, Pair{121, .3}}) Add(Ms, A * 3, 3.1); for (int I = 1; I < 18; I++) Add(I * 45.3, 2.9 * std::pow(.83, I) * (I & 1 ? 1 : -1), 6); // the last ones go from wall to wall, 15 m apart
	}
	void EchoSound::Set(const EchoNow& To) { const std::lock_guard<std::mutex> L(Door); Now = To; }
	void EchoSound::Tune(double Dt)
	{
		if ((PickIn -= Dt) <= 0) { PickIn = .5; Heard = RockEars::Pick(Now.Walls); }
		for (int I = 0; I < RockEars::Rays; I++)
		{
			// A wall that slides by moves its echo gently; a different wall is faded in at its own distance, never swept to it.
			One& O = On[size_t(I)]; const RockFace& W = Now.Walls[size_t(I)]; const RockAnswer A = RockEars::Answer(W); O.Lost -= Dt; if (O.Lost <= 0) { if (O.bMoves) { O.Delay = O.WantDelay = A.Delay; O.bMoves = false; } else if (std::abs(A.Delay - O.WantDelay) > .035) { O.bMoves = true; O.Lost = .16; } else if (A.Level > .001) O.WantDelay = A.Delay; }
			O.WantLevel = O.bMoves || std::find(Heard.begin(), Heard.end(), I) == Heard.end() ? 0 : A.Level; O.WantTone = A.Tone; O.WantPan = Clamp((std::sin(W.Angle) * Now.RightX - std::cos(W.Angle) * Now.RightZ) * .9, -.9, .9);
		}
	}
	void EchoSound::Run(float* S, int Frames)
	{
		const std::lock_guard<std::mutex> L(Door); const Shell& C = Now.Car; const double Cov = Clamp(C.Covered, 0, 1), In = C.bInside ? 1 : 0, Dt = Frames / Hz; Tune(Dt); double Any = 0; for (const RockFace& W : Now.Walls) Any += W.Back * std::min(1., W.Far / 40);
		const double WantOut = (1 - Cov) * (C.bInside ? .5 + .5 * C.Open : 1) * Now.Rock, WantWander = std::min(1., Any / RockEars::Rays) * .09, WantTunnel = Cov * (C.bInside ? .55 + .85 * C.Open : 1.45), WantBoom = Cov * (C.bInside ? 3 + 2 * C.Open : 5.5), WantLift = 1 + Cov * (.15 + .15 * C.Open * In + .2 * (1 - In)), Slow = 1 - std::exp(-1 / (.12 * Hz)), HpK = 1 - std::exp(-2 * Pi * 320 / Hz);
		const double Was = Boom; Boom += (WantBoom - Boom) * std::min(1., Dt / .12); if (std::abs(Was - Boom) > 1e-5) for (Biquad& B : Room) { const Biquad Had = B; B.Set({Tilt::Peak, 170, Boom, .6}, Hz); B.X1 = Had.X1; B.X2 = Had.X2; B.Y1 = Had.Y1; B.Y2 = Had.Y2; }
		struct Ray { One* O; double K, L, R, LevelK, DelayK, PanTo; }; std::vector<Ray> Rays; for (One& O : On) { if (O.Level < 1e-5 && O.WantLevel <= 0) { O.Level = 0; O.Tone = O.WantTone; O.Pan = O.WantPan; O.Delay = O.WantDelay; continue; } O.Tone += (O.WantTone - O.Tone) * std::min(1., Dt / .2); O.Pan += (O.WantPan - O.Pan) * std::min(1., Dt / .1); const double A = (O.Pan + 1) * Pi / 4; Rays.push_back({&O, 1 - std::exp(-2 * Pi * O.Tone / Hz), std::cos(A), std::sin(A), O.bMoves ? 1 - std::exp(-1 / (.035 * Hz)) : Slow, 1 - std::exp(-1 / (.3 * Hz)), O.WantDelay}); }
		const size_t M = Line.size() - 1, Ms = Slap.size() - 1; const auto Read = [this, M](double Back) { const double P = double(At) + double(Line.size()) - Back; const auto K = size_t(P); const float F = float(P - double(K)), Q = Line[K & M]; return double(Q + (Line[(K + 1) & M] - Q) * F); };
		for (int I = 0; I < Frames; I++)
		{
			double Lr[2] = {double(S[I * 2]), double(S[I * 2 + 1])}; if (Boom > .01) for (int E = 0; E < 2; E++) Lr[E] = Room[E].Next(Lr[E]); const double X = (Lr[0] + Lr[1]) * .5; Out += (WantOut - Out) * Slow; Wander += (WantWander - Wander) * Slow; Tunnel += (WantTunnel - Tunnel) * Slow; Lift += (WantLift - Lift) * Slow; for (double& V : Lr) V *= Lift;
			Hp += (X - Hp) * HpK; const double Thin = X - Hp; Hp2 += (Thin - Hp2) * HpK; const double High = (Thin - Hp2) * .7; Line[At & M] = float(High); Slap[At & Ms] = float(X); // the low end stays with the car, so that the echo never clouds it
			for (Ray& R : Rays) { One& O = *R.O; O.Level += (O.WantLevel - O.Level) * R.LevelK; O.Delay += (R.PanTo - O.Delay) * R.DelayK; const double A = Read(O.Delay * Hz) + .3 * O.Low[2]; O.Low[0] += (A - O.Low[0]) * R.K; O.Low[1] += (O.Low[0] - O.Low[1]) * R.K; O.Low[2] += (Read(std::min(O.Delay * 2, 5.25) * Hz) - O.Low[2]) * R.K; const double V = O.Low[1] * O.Level * Out; Lr[0] += V * R.L; Lr[1] += V * R.R; }
			if (Wander * Out > 1e-5 || !Hills.Quiet()) { double A, B; Hills.Next(Wander > 1e-5 ? High * Wander : 0, A, B); Lr[0] += A * Out; Lr[1] += B * Out; }
			if (Tunnel > 1e-4 || !Hall.Quiet()) { double A, B; Hall.Next(Tunnel > 1e-4 ? X * Tunnel : 0, A, B); if (Tunnel > 1e-4) for (const Tap& T : Taps) { A += double(Slap[(At - T.Late[0]) & Ms] * T.Gain) * Tunnel; B += double(Slap[(At - T.Late[1]) & Ms] * T.Gain) * Tunnel; } Lr[0] += A; Lr[1] += B; } At++; S[I * 2] = float(Lr[0]); S[I * 2 + 1] = float(Lr[1]);
		}
	}
}
