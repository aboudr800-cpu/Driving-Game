#include "Foot/Steps.h"
#include <cmath>

namespace Ride
{
	void StepSound::Put(double Wait, double Lasts, double Rise, double Freq, double Q, double Gain, double Pan, bool bRing)
	{
		Burst B; B.Wait = Wait * Hz; B.Dies = std::exp(-1 / (Lasts * Hz)); B.Rise = 1 / std::max(1.0, Rise * Hz); B.Left = (Rise + Lasts * 7) * Hz; B.Gain = Gain; B.F = Freq; B.Q = Q; B.Pan = Pan; B.bRing = bRing; B.bOn = true;
		if (!bRing) { const double W = 2 * Pi * std::min(Freq, Hz * .45) / Hz, A = std::sin(W) / (2 * Q), N = 1 + A; B.B0 = A / N; B.A1 = -2 * std::cos(W) / N; B.A2 = (1 - A) / N; }
		if (New.size() < 400) New.push_back(B);
	}

	void StepSound::Tell(const Footfall& F, double Wet)
	{
		const std::lock_guard<std::mutex> G(Door); const double L = F.Loud * (.88 + .24 * Luck()), P = F.bLanding ? 0 : F.bLeft ? -.18 : .18, Roll = F.bLanding ? .012 : Mix(.095, .05, Clamp(F.Loud, 0, 1)); // from heel to toe
		const auto Grains = [&](int Many, double Over, double Low, double High, double Gain, double Lasts) { for (int I = 0; I < Many; I++) { const double At = Luck() * Luck() * Over; Put(At, Lasts * (.5 + Luck()), .0006, Low * std::pow(High / Low, Luck()), 1.2 + 2 * Luck(), Gain * (.35 + .65 * Luck()) * (1 - .6 * At / Over), P + (Luck() - .5) * .3); } };
		const bool bHard = F.On == Sole::Asphalt || F.On == Sole::Concrete || F.On == Sole::Metal; Put(0, .030, .003, bHard ? 105 + 20 * Luck() : 70 + 15 * Luck(), .9, L * (bHard ? .55 : .8), P * .4); // the weight coming down
		if (bHard)
		{
			const double Bright = F.On == Sole::Concrete ? 1.25 : F.On == Sole::Metal ? 1.5 : 1; Put(.001, .006, .0004, (1500 + 500 * Luck()) * Bright, 1.4, L * .75, P); Put(.002, .014, .001, (620 + 120 * Luck()) * Bright, 1.6, L * .5, P); Put(Roll, .008, .001, (2100 + 700 * Luck()) * Bright, 1.2, L * .32, P); Put(Roll + .006, .030, .010, 3900 + 900 * Luck(), .8, L * .10, P); Grains(5, .06, 2500, 6500, L * .10, .002); // heel, sole, toe, the scuff, and grit under it
			if (F.On == Sole::Metal) { Put(0, .16, .001, 410 + 30 * Luck(), 1, L * .10, P, true); Put(0, .11, .001, 970 + 60 * Luck(), 1, L * .05, P, true); }
			if (Wet > .05) { Put(.004, .035, .004, 1250, .7, L * .45 * Wet, P); Grains(int(16 * Wet), .16, 1800, 7000, L * .16 * Wet, .003); } // water pressed aside, and drops
		}
		else if (F.On == Sole::Gravel) { Grains(46, .17, 1100, 5200, L * .42, .0045); Put(Roll, .04, .012, 1700, .7, L * .25, P); }
		else if (F.On == Sole::Needles) { Grains(38, .20, 2600, 9000, L * .15 * (1 - .5 * Wet), .003); Put(.006, .055, .018, 900 - 250 * Wet, .6, L * .28, P); if (Luck() < .16) { Put(.02 + .05 * Luck(), .004, .0003, 1900 + 900 * Luck(), 3, L * .6, P); Put(.03, .010, .0004, 780, 2.5, L * .35, P); } } // now and then a twig
		else { Grains(18, .13, 900, 4200, L * .16, .004); Put(.004, .045, .012, 520 - 140 * Wet, .7, L * .42, P); if (Wet > .3) Put(Roll, .05, .02, 330, .8, L * .35 * Wet, P); }
		Put(-0.0 + .012, .07, .03, 3300, .5, L * .035, 0); // trousers
	}
	void StepSound::Tell(Little W)
	{
		const std::lock_guard<std::mutex> G(Door); switch (W)
		{
		case Little::Handle: Put(0, .010, .002, 900, 1, .06, -.2); Put(.05, .09, .04, 2600, .8, .025, -.2); break; // fingers on metal, and its spring
		case Little::DoorOpens: Put(0, .006, .0005, 1900, 2, .5, -.2); Put(.022, .010, .0005, 1150, 2.5, .55, -.2); Put(.026, .050, .002, 210, 1.2, .35, -.2); break; // the lock lets go: two teeth, and the panel answers
		case Little::DoorSwings: Put(0, .07, .012, 340, .7, .10, -.2); Put(.02, .55, .22, 520, .5, .035, -.25); break; // the seals come off, and air follows it
		case Little::DoorStops: Put(0, .035, .003, 120, 1, .30, -.2); Put(.004, .02, .001, 640, 2, .07, -.2); break;
		case Little::HandleBack: Put(0, .005, .0004, 2100, 2, .20, -.2); Put(.008, .012, .0006, 780, 2, .15, -.2); break;
		case Little::DoorShuts: Put(0, .055, .002, 78, .8, 1.5, -.2); Put(.001, .030, .001, 165, 1, .8, -.2); Put(.003, .012, .0005, 720, 1.4, .6, -.2); Put(.012, .007, .0005, 2300, 2, .28, -.2); Put(.006, .12, .01, 260, .7, .16, -.2); break; // heavy, with the latch right behind it
		case Little::Shutter: Put(0, .003, .0003, 3200, 1.6, .42, 0); Put(.055, .004, .0003, 2300, 1.6, .36, 0); Put(.057, .012, .001, 900, 1.2, .12, 0); break;
		case Little::Tick: Put(0, .018, .001, 1760, 1, .10, 0, true); break;
		default: Put(0, .06, .025, 2600, .5, .05, .2); Put(.35, .004, .0005, 1500, 1.5, .06, .1); break; // cloth, and it sits in the hand
		}
	}

	void StepSound::Add(float* Out, int Frames)
	{
		if (Door.try_lock()) { size_t At = 0; for (const Burst& B : New) { while (At < On.size() && On[At].bOn) At++; if (At == On.size()) break; On[At] = B; } New.clear(); Door.unlock(); } // never waits for the game
		for (Burst& B : On) if (B.bOn)
		{
			const double L = std::sqrt(.5 * (1 - B.Pan)), R = std::sqrt(.5 * (1 + B.Pan)); int I = 0; if (B.Wait > 0) { const int Skip = std::min(Frames, int(B.Wait)); B.Wait -= Skip; I = Skip; if (B.Wait < 1) B.Wait = 0; if (I == Frames) continue; }
			for (; I < Frames; I++)
			{
				if (B.Rise > 0) { B.Env += B.Rise; if (B.Env >= 1) { B.Env = 1; B.Rise = 0; } } else B.Env *= B.Dies;
				double X; if (B.bRing) { B.Turn += B.F / Hz; X = std::sin(B.Turn * 2 * Pi); } else { const double N = Noise() * 2.2, Y = B.B0 * N + B.Z1; B.Z1 = B.Z2 - B.A1 * Y; B.Z2 = -B.B0 * N - B.A2 * Y; X = Y * std::sqrt(B.Q) * 2; }
				X *= B.Env * B.Gain * .32; Out[I * 2] += float(X * L); Out[I * 2 + 1] += float(X * R); if (--B.Left <= 0) { B.bOn = false; break; }
			}
		}
	}
}
