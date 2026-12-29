#include "Force/Rim.h"
#include <cmath>
#include <optional>
#include "Driving/RideMath.h"

namespace Ride
{
	static constexpr double TurnOf = Pi / 180;

	void Rim::Fresh() { Soft = 0; Rise = .6; Sent = 0; Ease = 1; Trust = 1; Shakes = 0; Swing = Peak = 0; Steady = 9; Clipped = 0; Wild = Stuck = Fast = 0; }
	void Rim::Calm() { Soft = 0; Rise = .6; Sent = 0; }
	void Rim::Hitch() { Soft = std::min(Soft, .4); Rise = 5; } // what was felt before is out of date, but the corner is still there

	// Whatever the wheel and its delays are like: a rim that shivers faster than hands can turn it is being shaken by the forces, so they back off until it stops. Hands go to and fro up to about three times a second;
	// this only counts swings shorter than any of those, and several in a row.
	double Rim::Calmed(double Dt, double Speed)
	{
		Swing += Dt; Steady += Dt; Peak = std::max(Peak, std::abs(Speed)); if (Steady > .5) Ease = std::min(1.0, Ease + Dt * .5);
		const double Now = Sign(Speed); if (Now != 0 && Now != To) { Shakes = Swing < .09 && Peak > 60 ? Shakes + 1 : 0; To = Now; Swing = Peak = 0; if (Shakes >= 5) { Ease = std::max(.5, Ease * .8); Steady = 0; } }
		return Ease;
	}

	double Rim::Update(double Dt, double Pull, double Angle, double Speed, const RimWants& O)
	{
		if (!(Dt > 0)) return Sent;
		Soft = std::min(1.0, Soft + Dt * Rise); Trust = std::min(1.0, Trust + Dt * .15); const double Limit = O.Limit, V = O.V, W = Speed * TurnOf * Clamp(std::abs(Speed) / 8, 0, 1), Moving = Clamp(V / 4, 0, 1); double F = Pull;
		// The weight on the front wheels wants to stand straight too (caster lifts the nose as they turn). It is small, and it is what keeps a fast car from weaving with the hands off. Further round it fades, so that it never hides tyres letting go.
		const double Nose = (2.6 * Clamp((V - 8) / 40, 0, 1) + 3.6 * Clamp((V - 45) / 35, 0, 1)) * std::min(1.5, Limit / 8); F -= Angle * TurnOf * std::exp(-((Angle / 40) * (Angle / 40))) * Nose;
		// Every force reaches the wheel a little late. Steadying that is too stiff for its lateness pushes a rim that has already turned back, and shakes it harder and harder. So the lateness sets the most it may be.
		// The stiffer the tyres pull for every degree the rim is turned, the more damping a given lateness asks for. What cannot be damped is taken off the pull instead.
		const double LateNow = Lag + O.Jank, Behind = std::max(Lag, O.Late), Firm = std::min(1.0, Limit / 3), Most = Clamp((.0125 + .006 * Moving) / (LateNow + .006), .05, .9), Need = (O.Stiff + Nose * 1.6) * (Behind + .008) * 1.15;
		const double B = std::min(Most * (.8 + .2 * O.Damp), std::max((.07 + .7 * O.Damp) * Firm, Need * (.85 + O.Damp))), Rub = 2.2 * O.Rub * (.35 + .65 * Moving) * Firm, Grab = std::min(Rub * 6, Most * .5), Fine = Clamp((.0125 + .006 * Moving) / (Lag + .006), .05, .9) * .9;
		F = F * (Need > Fine ? std::max(.6, Fine / Need) : 1) - Clamp(Angle / 450, -1, 1) * O.Spring * .9 * Limit;
		const double Past = O.Lock != 0 ? std::abs(Angle) - O.Lock : 0; if (Past > 0) F = -Sign(Angle) * Limit * Clamp(Past / 16 + .1, 0, 1) * (Angle * Speed < 0 ? .35 : 1); // the end of the steering, where the wheel itself has no stop there; on the way back it lets go, so nothing bounces
		F -= Clamp(W * B, -.6 * Limit, .6 * Limit) + Clamp(W * Grab, -Rub, Rub);
		const double Big = std::abs(F) / (Limit != 0 ? Limit : 1); Clipped += ((Big > 1 ? 1 : 0) - Clipped) * std::min(1.0, Dt * 1.5); F = Sign(F) * Limit * (Big < .8 || Past > 0 ? std::min(1.0, Big) : .8 + .2 * std::tanh((Big - .8) / .2)); // near the top it presses together instead of being cut off, so there is always something left to feel
		// The last safety: a rim that keeps speeding up against the force is being pushed the wrong way, and so is one that stays at the very end of what it can report. Then everything lets go, and strength comes back slowly.
		const double Fast_ = std::abs(Speed); Wild = Fast_ < 700 ? 0 : Fast_ > 950 && Fast_ > Fast + .2 && Sent * Speed < 0 ? Wild + Dt : Wild; Fast = Fast_; Stuck = O.End != 0 && std::abs(Angle) >= O.End * .995 && Fast_ < 5 && Sent * Angle < 0 ? Stuck + Dt : 0;
		if (Wild > .05 || Stuck > .3) { Trust = 0; Sent = 0; Wild = 0; Stuck = .3; return 0; }
		F *= Soft * Trust * Calmed(Dt, Speed); if (F * Speed > 0) F *= 1 - Clamp((std::abs(Speed) - 450) / 450, 0, 1); // never spins the rim up to where it could hurt a hand
		const double Step = (F - Sent) * (1 - std::exp(-Dt / (.0012 + .06 * O.Smooth * O.Smooth))); Sent += Clamp(Step, -1500 * Dt, 1500 * Dt); const double M = std::abs(Sent); return Sign(Sent) * std::min(Limit, M + O.Low * Soft * Clamp(M / .15, 0, 1) * (1 - M / (Limit != 0 ? Limit : 1)));
	}

	void RimTrack::See(double NewAngle, double Now)
	{
		const double Dt = At < 0 ? 0 : Now - At; if (Dt >= .1 || At < 0) Speed = 0; else if (Dt > 0) Speed += ((NewAngle - Angle) / std::max(.001, Dt) - Speed) * (1 - std::exp(-Dt * 160)); Angle = NewAngle; At = std::max(Now, At);
	}
	void RimTrack::Rest(double Now, double Dt) { if (At >= 0 && Now - At > .012) Speed *= std::exp(-Dt * 60); }

	// The pulses, to one side and the other in turn, in steps of .04 seconds. They are uneven on purpose: with even ones, a push that comes late feels just like a push the wrong way. A free wheel ends where it began.
	static constexpr int Pulses[] = {2, 4, 1, 2, 3, 3, 5, 1, 3, 5, 1}; static constexpr double Look = .032, Enough = 5; // Enough: the seconds after which real forces come on, whatever the check has found
	static double Pulse(double T) { int I = 0; for (const int P : Pulses) { if ((T -= P * .04) < 0) return I % 2 ? -1 : 1; I++; } return 0; }

	void WheelGuard::Fresh() { bKnown = false; Doubt = Stuck = 0; Left = 4; T = Spent = Wild = 0; Log.clear(); for (Sums& S : All) S = {}; bAny = false; Push = 1; }

	// A wheel that was checked before is only doubted if it still speeds up while the game pushes against it: that is what forces the wrong way round look like, and no flick of the hands does.
	bool WheelGuard::Update(double Dt, double Speed, double Most, const std::function<void()>& Turned, double Gap, double Force, double Angle, double End, double& Send)
	{
		Send = 0;
		if (!Left)
		{
			const double Quick = std::abs(Speed); const bool bUp = Quick > Fast + 1 && (Force * Speed <= 0 || !bKnown); Wild = Quick < 700 ? 0 : Quick > 950 && bUp ? Wild + Dt : Wild; Fast = Quick;
			const bool bEnd = End != 0 && std::abs(Angle) >= End * .995; Stuck = bEnd && Quick < 5 && Force * Angle < 0 ? Stuck + Dt : 0; if (Wild > .06 || Stuck > .3) Doubt = .3;
			if (!(Doubt > 0)) return false;
			Wild = Stuck = 0; if (bEnd || Quick > 200) Doubt = .3; else Doubt -= Dt;
			if (Doubt > 0) return true;
			Fresh();
		}
		// A game hiccups now and then. Only the moments right around one are left out of the judging; the check itself goes on, and never holds the forces back for long.
		if ((Spent += Gap) > Enough) { Left = 0; bSure = false; Lag = .05; return false; }
		if (Gap > .15) { T = 0; Log.clear(); return true; } // a real freeze, such as a car loading
		T += Gap; const double Beat = Pulse(T); Log.push_back({T, Speed, Angle, Beat * std::min(.3 * Most, Push) / Push}); if (Beat != 0) { Send = Beat * std::min(.3, Push / Most); return true; } // about 1 newton metre, more only if nothing moved
		const Verdict J = Judge(); if (J.bSeen && std::abs(J.Mean) < 60) Push = std::min(Push * 1.35, std::max(2.0, Most * .12));
		T = 0; Log.clear(); bSure = std::abs(J.Mean) >= 6 && J.bSure; if (!bSure) { if (J.bSeen) Left--; return Left != 0; }
		Left = 0; bKnown = true; Lag = std::max(Shortest, J.Lag); if (J.Mean < 0) Turned(); return true;
	}

	using Column = std::vector<double>;
	static double Along(const Column& A, const Column& B) { double S = 0; for (size_t I = 0; I < A.size(); I++) S += A[I] * B[I]; return S; }
	static std::optional<std::vector<double>> Solve(std::vector<std::vector<double>> M)
	{
		const size_t N = M.size(); for (size_t I = 0; I < N; I++) { if (!(M[I][I] > 0)) return std::nullopt; for (size_t J = I + 1; J < N; J++) { const double K = M[J][I] / M[I][I]; for (size_t C = I; C <= N; C++) M[J][C] -= K * M[I][C]; } }
		for (size_t I = N; I-- > 0;) { for (size_t C = I + 1; C < N; C++) M[I][N] -= M[I][C] * M[C][N]; M[I][N] /= M[I][I]; }
		std::vector<double> X; for (const auto& R : M) X.push_back(R[N]); return X;
	}

	// Which way the forces push, and how late. The rim speeds up with the push, and hands pull it back the further it is moved and the faster it goes. All three are fitted together, at every delay, once for forces the right way
	// round and once for the wrong way: what hands do then cannot pass for a push. It is certain when one way round explains what the rim did far better than the other.
	WheelGuard::Verdict WheelGuard::Judge()
	{
		const size_t N = Log.size(); const bool bEnough = N > 30; if (bEnough)
		{
			bAny = true; std::vector<Column> Plain; // where the hands are going meanwhile is slow, so what a slow curve through each column explains is taken out first
			for (int K = 0; K < 8; K++) { Column C(N); for (size_t I = 0; I < N; I++) C[I] = std::pow(2 * Log[I].T / T - 1, K); for (const Column& Q : Plain) { const double D = Along(C, Q); for (size_t I = 0; I < N; I++) C[I] -= D * Q[I]; } const double M = std::sqrt(Along(C, C)); if (M > 1e-6) { for (double& X : C) X /= M; Plain.push_back(std::move(C)); } }
			const auto Clean = [&](Column C) { for (const Column& Q : Plain) { const double D = Along(C, Q); for (size_t I = 0; I < N; I++) C[I] -= D * Q[I]; } return C; };
			const auto Over = [&](const Column& C) { Column O(N, 0.0); double Sum = 0; for (size_t I = 1; I < N; I++) O[I] = Sum += (C[I] + C[I - 1]) / 2 * (Log[I].T - Log[I - 1].T); return O; }; // what adds up over time
			Column X(N); for (size_t I = 0; I < N; I++) X[I] = Log[I].X - Log[0].X; const Column Angle = Clean(X), Slow = Over(X), Stiff = Clean(Over(Slow)), Drag = Clean(Slow); Column Total(N); double Sum = 0; for (size_t I = 0; I < N; I++) { Total[I] = Sum; if (I + 1 < N) Sum += Log[I].Push * (Log[I + 1].T - Log[I].T); }
			for (int K = 0; K < Delays; K++)
			{
				size_t A = 0; const double Late = K * .004; Column P(N, 0.0); for (size_t I = 0; I < N; I++) { const double At = Log[I].T - Late; if (At <= 0) continue; while (A + 2 < N && Log[A + 1].T <= At) A++; P[I] = Total[A] + Log[A].Push * (At - Log[A].T); }
				const Column Pushed = Clean(Over(P)); const Column* const Col[] = {&Pushed, &Stiff, &Drag, &Angle}; for (size_t I = 0; I < 4; I++) for (size_t J = 0; J < 4; J++) All[size_t(K)][I][J] += Along(*Col[I], *Col[J]);
			}
		}
		struct Fit { double Left, Gain, Lag; }; std::optional<Fit> Best[2]; if (bAny) for (int K = 0; K < Delays; K++) for (const std::vector<size_t>& Use : {std::vector<size_t>{0}, {0, 1}, {0, 2}, {0, 1, 2}})
		{
			const Sums& M = All[size_t(K)]; std::vector<std::vector<double>> R; for (const size_t I : Use) { R.emplace_back(); for (const size_t J : Use) R.back().push_back(M[I][J]); R.back().push_back(M[I][3]); }
			const auto X = Solve(R); if (!X) continue;
			bool bOdd = false; for (size_t Q = 1; Q < X->size(); Q++) bOdd |= (*X)[Q] > 0;
			if (bOdd) continue;
			double Rest = M[3][3]; for (size_t Q = 0; Q < Use.size(); Q++) Rest -= (*X)[Q] * M[Use[Q]][3];
			auto& W = Best[(*X)[0] < 0 ? 1 : 0]; if (!W || Rest < W->Left) W = Fit{Rest, (*X)[0], K * .004};
		}
		const double Whole = bAny ? All[0][3][3] : 0; if (Whole == 0 || (!Best[0] && !Best[1])) return {0, .05, false, bEnough};
		const bool bRight = !Best[1] || (Best[0] && Best[0]->Left < Best[1]->Left); const Fit& Top = *Best[bRight ? 0 : 1]; const auto& Other = Best[bRight ? 1 : 0]; const double Rest = std::max(Top.Left, Whole * 1e-4);
		return {Top.Gain * 2 * Look * Push, Top.Lag, Rest < Whole * .5 && (Other ? Other->Left : Whole) > Rest * 1.7, true};
	}
}
