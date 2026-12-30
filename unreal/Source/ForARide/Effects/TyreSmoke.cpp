#include "TyreSmoke.h"
#include <algorithm>
#include <cmath>

namespace Ride
{
	TyreSmoke::Bit& TyreSmoke::New(const Vec& At, const Vec& Vel, double Amount, double Early)
	{
		if (On.size() >= Most) { size_t Old = 0; double Best = -1; for (size_t I = 0; I < On.size(); I++) if (const double K = On[I].Age / On[I].Life; K > Best) { Best = K; Old = I; } On[Old] = On.back(); On.pop_back(); } // the one that is nearly gone makes room
		Bit B; B.At = At; B.Vel = Vel; B.Amount = Amount; B.Age = Early; B.Floor = At.Y; B.Roll = Random() * 2 * Pi; B.Turn = (Random() - .5) * .5; B.Seed = Random(); B.bMirror = Random() < .5; On.push_back(B); return On.back();
	}
	void TyreSmoke::Tyre(Heat& H, const TyreSpot& S, double Dt, double Wet, double Level)
	{
		const bool bJump = H.bWas && (S.At - H.Was).Length() > 6; const Vec From = H.bWas && !bJump ? H.Was : S.At; H.Was = S.At; H.bWas = true; const double Pace = S.Vel.Length(), Slides = S.bOn && S.bPaved ? S.Slide : 0; H.Hot = Clamp(H.Hot + Dt * (Slides > .3 ? Slides * .6 : -.4), 0, 1);
		const double Far = (S.At - Seen.At).Length(), Less = Ease * Clamp(1.4 - Far / 220, 0, 1); if (!S.bOn || Less <= 0 || Level <= 0) { H.Owed = 0; return; }
		if (Wet > .2 && Pace > 9 && S.bPaved) { H.OwedSpray += Dt * 16 * Wet * Less * (S.bFront ? .5 : 1); while (H.OwedSpray >= 1) { H.OwedSpray--; const double K = Random(); Bit& B = New(From + (S.At - From) * K + Vec{0, .12, 0}, S.Vel * .2 + Vec{(Random() - .5) * 1.6, .5 + Random() * .8, (Random() - .5) * 1.6}, .07 * Wet * std::min(1., Pace / 28) * S.Half / .15, Dt * (1 - K)); B.Kind = SmokeKind::Spray; B.Life = .8 + Random() * .5; B.Start = .5; B.Grow = 2.2; B.bWisp = true; } }
		if (!S.bPaved) { if (Pace > 5 && S.Slip > .5) { H.Owed += Dt * 13 * Less; while (H.Owed >= 1) { H.Owed--; const double K = Random(); Bit& B = New(From + (S.At - From) * K + Vec{0, .12, 0}, S.Vel * .18 + Vec{(Random() - .5) * 1.4, .4 + Random() * .7, (Random() - .5) * 1.4}, .26 * Level * std::min(1., S.Slip) * (1 - .85 * Clamp(Wet, 0, 1)), Dt * (1 - K)); B.Kind = SmokeKind::Dust; B.Life = 1.4 + Random() * 1.6; B.Start = .45; B.Grow = 1.15; B.Hot = .2; } } return; }
		if (S.Slide <= .12) { H.Owed = 0; return; }
		const double Hot = H.Hot, Thick = S.Slide * (.25 + .75 * Hot) * std::pow(Clamp(S.Load, .1, 1.8), .5); H.Owed += Dt * (7 + 24 * Thick) * std::min(1., Level * 1.4) * Less; // up to about thirty a second from each wheel
		while (H.Owed >= 1)
		{
			// Between where the wheel was in the last picture and where it is now, so that a fast car leaves a trail and not a string of beads.
			H.Owed--; const double K = Random(), Back = Clamp(S.Spin, -4, 26) * (.05 + .07 * Random()); const Vec Side = S.Across * ((Random() - .5) * (.7 + 1.1 * Hot)); Bit& B = New(From + (S.At - From) * K + Vec{0, .1 + .08 * Random(), 0} + S.Across * ((Random() - .5) * S.Half), S.Vel * (.14 + .1 * Random()) - S.Ahead * Back + Side + Vec{0, .12 + .3 * Random() + .25 * Hot, 0}, 0, Dt * (1 - K));
			B.Amount = (.055 + .64 * Thick) * Level * std::min(1., S.Slide * 1.6) * (1 - .75 * Clamp(Wet, 0, 1)) * (.75 + .5 * Random()) * (1 + .4 * (1 - Ease)); B.Hot = Hot; B.Life = .8 + 3.6 * Hot * Hot + (.6 + 1.2 * Hot) * Random(); B.Start = .3 + .25 * Random(); B.Grow = .75 + .95 * Hot + .35 * Random(); B.bWisp = Random() > .15 + .75 * Hot;
		}
	}
	void TyreSmoke::Spray(double& Owed, const Vec& At, const Vec& Vel, double Dt, double Wet, bool bHeavy)
	{
		if (Wet <= .2 || Vel.Length() <= 9 || (At - Seen.At).Length() > 90) { Owed = 0; return; } Owed += Dt * (bHeavy ? 20 : 10) * Wet * Ease; while (Owed >= 1) { Owed--; Bit& B = New(At + Vec{(Random() - .5) * 1.5, .15, (Random() - .5) * 1.5} - Vel * (Random() * Dt), Vel * .2 + Vec{(Random() - .5) * 1.5, .5 + Random() * .8, (Random() - .5) * 1.5}, (bHeavy ? .10 : .06) * Wet, 0); B.Kind = SmokeKind::Spray; B.Life = .9 + Random() * .5; B.Start = bHeavy ? .8 : .5; B.Grow = 2.2; B.bWisp = true; }
	}
	void TyreSmoke::Step(double Dt, const Vec& Wind, const std::vector<SmokeWake>& Cars)
	{
		Dt = std::min(Dt, .1); Clock += Dt; const double Haste = 1 + 1.5 * Clamp(Cover / Budget - 1, 0, 2); // more than the graphics card should have to draw: it all goes a little sooner
		for (Bit& B : On)
		{
			B.Age += Dt * Haste; const double High = std::max(0., B.At.Y - B.Floor); Vec Air = Wind * std::min(1., .35 + .22 * High); double Pull = 1.5;
			// Eddies of two sizes. Such a flow has no sources, so it folds the smoke instead of blowing holes into it.
			for (const auto& [Len, How] : {std::array<double, 2>{2.6, .42}, std::array<double, 2>{.9, .24}}) { const double T = Clock * .35 / Len + B.Seed * .7, X = B.At.X / Len, Y = B.At.Y / Len, Z = B.At.Z / Len; Air += Vec{std::sin(Z + T) + std::cos(Y * 1.1 - T), (std::sin(X - T) + std::cos(Z * 1.1 + T)) * .55, std::sin(Y + T) + std::cos(X * 1.1 + T)} * (How * (.4 + .6 * B.Hot)); }
			for (const SmokeWake& W : Cars)
			{
				const double V = W.Vel.Length(); if (std::abs(B.At.X - W.Car.At.X) > 16 || std::abs(B.At.Z - W.Car.At.Z) > 16) continue; const Vec P = W.Car.In(B.At); const double Hx = W.Width / 2, Hz = W.Length / 2; if (P.Y < -.5 || P.Y > W.Height + 1) continue;
				// Dragged along behind the car, in at the sides and up in the middle; and never through its body.
				if (V > 2 && P.Z > Hz * .7 && P.Z < Hz + 9 && std::abs(P.X) < Hx + 1.2) { const double Near = std::exp(-std::max(0., P.Z - Hz) / 3.5) * (1 - Smooth(Hx * .7, Hx + 1.2, std::abs(P.X))); Air += W.Vel * (.42 * Near) + W.Car.Dir({-Sign(P.X) * .05 * V * std::min(1., std::abs(P.X)), .055 * V, 0}) * Near; Pull += 2.5 * Near; }
				if (std::abs(P.X) < Hx + B.Size * .15 && std::abs(P.Z) < Hz && P.Y > .32 && P.Y < W.Height) { Air += W.Car.Dir({Sign(P.X) * 2.2, .3, 0}); Pull += 3; }
			}
			B.Vel += (Air - B.Vel) * (1 - std::exp(-Dt * Pull)); if (B.Kind == SmokeKind::Spray) B.Vel.Y -= 1.1 * Dt; else B.Vel.Y += Dt * (.15 + 1.1 * B.Hot) * Smooth(.5, 2.2, B.Age); B.At += B.Vel * Dt; B.Size = B.Start + B.Grow * std::sqrt(std::max(0., B.Age)); B.Roll += B.Turn * Dt * std::exp(-B.Age * .5);
			if (const double Low = B.Floor + B.Size * .27; B.At.Y < Low) { B.At.Y = Low; B.Vel.Y = std::max(0., B.Vel.Y); } // it lies on the road and spreads
		}
		std::erase_if(On, [](const Bit& B) { return B.Age >= B.Life; });
	}
	void TyreSmoke::Cards(const SmokeEye& Eye, std::vector<SmokeCard>& Out)
	{
		Seen = Eye; Out.clear(); double Sum = 0; for (const Bit& B : On)
		{
			const Vec To = B.At - Eye.At; const double Deep = To.Dot(Eye.Ahead), Far = To.Length(), U = B.Age / B.Life; if (Deep < -B.Size || Far > 320) continue; const double Near = Smooth(.4, 3, Far - B.Size * .25); if (Near <= 0) continue; // around the eye it thins out: one flies through it, not into it
			SmokeCard C; C.At = B.At; C.Size = B.Size; C.Roll = B.Roll; C.Seed = B.Seed; C.bWisp = B.bWisp; C.bMirror = B.bMirror; C.Kind = B.Kind; C.Far = Far; C.Picture = B.Kind == SmokeKind::Spray ? .5 + .45 * U : .02 + .97 * std::pow(U, .72); C.Broken = (B.Kind == SmokeKind::Spray ? .15 : 1) * Smooth(.15, 1, U) * (.55 + .35 * (1 - B.Hot));
			C.Thick = std::min(.92, B.Amount * std::min(1., B.Age / .07) * std::pow(1 - U, 1.25) * std::pow(B.Start / B.Size, .35) * 1.5) * Near; if (C.Thick < .006) continue; const double Wide = B.Size / (2 * std::max(.4, Deep) * Eye.Tan); C.Fills = std::min(1., Wide) * std::min(1., Wide * Eye.Aspect) * .6; Sum += C.Fills; Out.push_back(C); // about .6 of a card has smoke on it
		}
		Cover = Sum; const double Want = Clamp(Budget * .9 / std::max(Sum, .01), .15, 1); Ease += (Want - Ease) * .12; std::sort(Out.begin(), Out.end(), [](const SmokeCard& A, const SmokeCard& B) { return A.Far > B.Far; });
		// The picture may only be painted over so many times. What is hidden behind the smoke in front goes first, softly.
		double Drawn = 0; size_t First = 0; for (size_t I = Out.size(); I-- > 0;) { Out[I].Thick *= 1 - Smooth(Budget * .75, Budget, Drawn); if (Out[I].Thick < .006) { First = I + 1; break; } Drawn += Out[I].Fills; } Out.erase(Out.begin(), Out.begin() + ptrdiff_t(First)); Paint = Drawn;
	}
}
