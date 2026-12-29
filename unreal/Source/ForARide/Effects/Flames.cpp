#include "Flames.h"
#include <algorithm>
#include <cmath>

namespace Ride
{
	void PipeEar::Hear(double Dt, const EngineState& Car, std::vector<PipeBang>& Out) { Sound.Update(Dt, Car); for (size_t I = 0; I < CarSound::Shots; I++) if (const Voice& V = Sound.Voices[CarSound::FirstShot + I]; V.bStart && V.Level > Least) Out.push_back(Of(V)); }
	void PipeFire::Bang(const CarSpots& Car, const PipeBang& B, const CarFrame& Where, const Vec& Vel)
	{
		for (const Vec& Tip : Car.Tips) for (const double S : {1., -1.})
		{
			if ((Car.bSingle && S < 0) || (!Car.bHot && Random() > .55 + B.Loud * .4)) continue; if (On.size() >= MostFlames) On.erase(On.begin()); // not every pipe spits every time
			Flame F; F.bHot = Car.bHot; F.Tip = {Tip.X * S, Tip.Y, Tip.Z}; F.Way = (Vec{Car.Blows.X * S, Car.Blows.Y, Car.Blows.Z} + Vec{Random() - .5, (Random() - .5) * .7, 0} * .16).Unit(); F.Loud = B.Loud * (.75 + Random() * .4); F.Life = F.bHot ? .09 + B.Long * .9 + Random() * .03 : .07 + .09 * B.Loud + Random() * .05; F.Seed = Random();
			for (size_t K = 0; K < F.Licks.size(); K++) F.Licks[K] = {K ? .008 + Random() * .03 : 0, (K ? .35 + .5 * Random() : .85 + .4 * Random()), (K ? .11 + .08 * Random() : .17 + .07 * Random()), (Random() - .5) * (K ? .9 : .3), Random() * (K ? .45 : .2), Random()};
			On.push_back(F); const Vec Out = Where.Dir(F.Way), From = Where.Of(F.Tip); for (int N = int(Car.Wild * F.Loud * F.Loud * (6 + 9 * Random())); N > 0 && Sparks.size() < MostSparks; N--) { const double Fast = 4 + 11 * Random(); Sparks.push_back({From, Vel * .92 + Out * Fast + Vec{Random() - .5, Random() * .8 - .25, Random() - .5} * (Fast * .45), 0, .18 + .5 * Random() * Random(), Random()}); }
		}
	}
	void PipeFire::Step(double Dt, const CarSpots&, const CarFrame& Where, const Vec& Vel, std::vector<FireCard>& Out, FireLight& Light)
	{
		Light = {}; Vec Sum; double Weight = 0, White = 0; const double Pace = Vel.Length(); const Vec Past = Pace > .5 ? Vel * (-1 / Pace) : Vec{}; // the air that rushes past
		for (Flame& F : On)
		{
			const double A = F.Age / F.Life; const Vec P = Where.Of(F.Tip); Vec D = Where.Dir(F.Way); double Power = 0;
			if (F.bHot) // a long jet that flickers for as long as the bang holds, a short bright one inside it, and balls of fire bursting off at the start
			{
				const double Flick = .8 + .2 * std::sin(F.Age * 190 + F.Seed * 40) * std::sin(F.Age * 83 + F.Seed * 9), Long = (.5 + .75 * F.Loud) * (.5 + .5 * std::min(1., F.Age / .02)) * Flick; if (A <= 1) { D = (D + Past * std::min(.4, Pace * .006)).Unit(); for (const auto& [L, S] : {std::array<double, 2>{1, F.Seed}, std::array<double, 2>{.62, std::fmod(F.Seed * 7.3, 1.)}}) Out.push_back({P, D * (Long * L), Long * L * .42, A, F.Loud, S, FireKind::Jet}); }
				for (int N = 0; N < 2; N++) { const double S = std::fmod(F.Seed * 97.3 + N * .618, 1.), G = (F.Age - N * .022) / .085; if (G <= 0 || G >= 1) continue; Vec C = P + D * ((.22 + N * .3 + G * .3) * (.5 + .6 * F.Loud)); C.Y += (S - .3) * .1; Out.push_back({C, {}, (.15 + .13 * std::sqrt(G)) * (.6 + .6 * F.Loud), G, F.Loud, S, FireKind::Ball}); }
				Power = Clamp((1 - A) * 2.5, 0, 1) * F.Loud * Flick; White += Power;
			}
			else
			{
				const double Whole = (.3 + .75 * F.Loud) * (.6 + .4 * std::min(1., F.Age / .025)); if (A <= 1) for (const Lick& L : F.Licks) { const double G = (F.Age - L.Late) / std::max(.02, F.Life - L.Late); if (G < 0 || G > 1) continue; const Vec Side = D.Cross({0, 1, 0}); Vec Go = D + Side * (L.Bend * (.4 + G)) + Vec{0, L.Rise * (.3 + G), 0} + Past * std::min(.9, Pace * .012); Go = Go.Unit() * (Whole * L.Long * (1 - .25 * G * G)); Out.push_back({P, Go, Go.Length() * L.Wide * 1.35, G, F.Loud, L.Seed, FireKind::Tongue}); }
				Power = Clamp(1 - A, 0, 1) * F.Loud * (.85 + .15 * std::sin(F.Age * 170 + F.Seed * 30));
			}
			if (!F.bShown) { F.bShown = true; Out.push_back({P + D * (.12 + .1 * F.Loud), {}, (.2 + .3 * F.Loud) * (.8 + .5 * F.Seed), 0, F.Loud, F.Seed, FireKind::Flash}); Power = std::max(Power, F.Loud) * 1.6; } // for one picture only, whatever the frame rate
			if (const double H = F.Age / .55; H < 1) Out.push_back({P + D * (.25 + H * .5) + Past * (H * std::min(1.2, Pace * .05)) + Vec{0, .1 + H * .35, 0}, {}, .28 + .35 * H, H, F.Loud * (1 - H), F.Seed, FireKind::Haze});
			Sum += (P + D * (.35 + .25 * F.Loud)) * Power; Weight += Power; F.Age += Dt;
		}
		for (Spark& S : Sparks) { const Vec Go = S.Vel - Vel * .5; Out.push_back({S.At, Go * .011, .0045, S.Age / S.Life, 1 - S.Age / S.Life, S.Seed, FireKind::Spark}); S.Age += Dt; S.Vel.Y -= Gravity * Dt; S.Vel *= std::exp(-Dt * 1.6); S.At += S.Vel * Dt; if (const Vec Q = Where.In(S.At); Q.Y < .02 && S.Vel.Y < 0) { S.At += Where.Dir({0, .02 - Q.Y, 0}); S.Vel.Y *= -.35; S.Vel.X *= .8; S.Vel.Z *= .8; } }
		std::erase_if(On, [](const Flame& F) { return F.Age > std::max(F.Life, .55); }); std::erase_if(Sparks, [](const Spark& S) { return S.Age >= S.Life; });
		if (Weight > 1e-4) { Light.At = Sum * (1 / Weight); const double W = White / Weight; Light.R = Mix(1, .55, W); Light.G = Mix(.5, .68, W); Light.B = Mix(.16, 1.1, W); Light.Power = std::min(2., Weight); }
	}
}
