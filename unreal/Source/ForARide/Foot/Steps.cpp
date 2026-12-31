#include "Foot/Steps.h"
#include <algorithm>
#include <cmath>

namespace Ride
{
	const char* NameOf(Little W)
	{
		static constexpr const char* Is[] = {"dooropens", "doorshuts", "shutter", "tick", "phoneout", "handle", "handleback", "doorswings", "doorstops",
			"cap", "hiss", "gulp", "ahh", "glass", "smash", "lid", "lidshut", "spark", "flame", "draw", "blow", "cough", "paper", "tap", "drop", "stub", "burp", "fan",
			"slide", "chime", "suction", "clunk", "bottleout", "beep", "drawer", "keys", "bills", "coins", "rustle", "deal", "flip", "clack", "push", "knock", "roll", "ballin",
			"reel", "reelruns", "win", "winbig", "pin", "clap"}; static_assert(std::size(Is) == size_t(Little::Clap) + 1); return Is[size_t(W)];
	}
	const char* NameOf(Sole On) { static constexpr const char* Is[] = {"step_asphalt", "step_concrete", "step_needles", "step_dirt", "step_gravel", "step_metal", "step_tile"}; static_assert(std::size(Is) == size_t(Sole::Tile) + 1); return Is[size_t(On)]; }

	// ---- recordings
	bool StepSound::Fill(const std::string& Name, std::vector<float> D, double Rate, double Loud)
	{
		float Top = 0; for (const float X : D) Top = std::max(Top, std::abs(X)); if (!(Top > 1e-4f) || !(Rate > 1000)) return false;
		// An MP3 begins with some hundredths of a second of nothing: a click has to come when it is told.
		const auto Loud_ = [&](float Of) { return [Line = Top * Of](float X) { return std::abs(X) > Line; }; }; const auto A = std::find_if(D.begin(), D.end(), Loud_(.012f)); const auto B = std::find_if(D.rbegin(), D.rend(), Loud_(.002f)).base();
		const auto From = A - std::min<std::ptrdiff_t>(A - D.begin(), std::ptrdiff_t(Rate * .001)); auto T = std::make_shared<Take>(); T->Data.assign(From, B); T->Rate = Rate; T->Loud = Loud; const size_t N = T->Data.size(), Out = std::min(N / 2, size_t(Rate * .004)); for (size_t I = 0; I < Out; I++) T->Data[N - 1 - I] *= float(I) / float(Out); // and ends without a click
		const std::lock_guard<std::mutex> G(Door); Shelves[Name].All.push_back(std::move(T)); return true;
	}
	bool StepSound::Pick(const std::string& Name, double Loud, double Pan, double Pitch, double Top, double Wait) // the door is held
	{
		const auto I = Shelves.find(Name); if (I == Shelves.end()) return false; Shelf& S = I->second; const size_t N = S.All.size(); size_t K = std::min(N - 1, size_t(Luck() * double(N))); if (K == S.Last && N > 1) K = (K + 1 + std::min(N - 2, size_t(Luck() * double(N - 1)))) % N; S.Last = K;
		const auto& T = S.All[K]; const double G = T->Loud * Loud * (.88 + .24 * Luck()), P = Clamp(Pan, -1, 1); Spin One; One.Is = T; One.Wait = Wait * Hz; One.Step = T->Rate / Hz * Pitch * (.96 + .08 * Luck()); One.L = G * std::sqrt(1 - P); One.R = G * std::sqrt(1 + P); One.Dull = Top > Hz * .4 ? 1 : 1 - std::exp(-2 * Pi * Top / Hz); if (Next.size() < 60) Next.push_back(std::move(One)); return true;
	}
	void StepSound::Bang(double V, double Pan, bool bInside)
	{
		if (V < .5) return; const int64_t T = Now.load(); const double Since = double(T - BangAt) / Hz; if (Since < .12 || (Since < .5 && V < BangWas * 1.6)) return; BangAt = T; BangWas = V;
		const std::lock_guard<std::mutex> G(Door); const double Top = bInside ? 5200 : 20000, How = Clamp(V / 14, 0, 1); bool bReal = false;
		if (V > 4.5) { bReal = Pick("crash", .35 + .65 * How, Pan, 1.04 - .14 * How, Top); if (V > 9) Pick("smash", .5 * How, Pan * .5, 1, Top, .05); } // metal folds; hard enough, and glass goes with it
		bReal |= Pick("knock_metal", .30 + .70 * Clamp(V / 6, 0, 1), Pan, 1 - .25 * How, Top * .8); if (V > 2) Pick("knock_panel", .25 + .75 * Clamp(V / 9, 0, 1), Pan, .85, Top, .012); if (V > 6) Pick("bits", .3 + .5 * How, Pan, 1, Top, .16);
		Put(0, .07 + .06 * How, .002, 62, .8, .5 + 1.3 * How, Pan * .3); if (!bReal) { Put(.002, .05, .001, 240, 1, .4 + .9 * How, Pan); Put(.004, .03, .001, 1300, .8, .3 + .6 * How, Pan); } // the body feels it: too low for most recordings
	}
	void StepSound::Cone(double V, double Pan) { const std::lock_guard<std::mutex> G(Door); const double L = Clamp(V / 12, .2, 1); if (!Pick("cone", L, Pan, 1.05 - .1 * L)) { Put(0, .05, .002, 190, 1, .5 * L, Pan); Put(.002, .03, .001, 620, 1.2, .3 * L, Pan); } }

	// ---- made from noise and rings
	void StepSound::Put(double Wait, double Lasts, double Rise, double Freq, double Q, double Gain, double Pan, bool bRing)
	{
		Burst B; B.Wait = Wait * Hz; B.Dies = std::exp(-1 / (Lasts * Hz)); B.Rise = 1 / std::max(1.0, Rise * Hz); B.Left = (Rise + Lasts * 7) * Hz; B.Gain = Gain; B.F = Freq; B.Q = Q; B.Pan = Pan; B.bRing = bRing; B.bOn = true;
		if (!bRing) { const double W = 2 * Pi * std::min(Freq, Hz * .45) / Hz, A = std::sin(W) / (2 * Q), N = 1 + A; B.B0 = A / N; B.A1 = -2 * std::cos(W) / N; B.A2 = (1 - A) / N; }
		if (New.size() < 400) New.push_back(B);
	}

	void StepSound::Tell(const Footfall& F, double Wet)
	{
		const std::lock_guard<std::mutex> G(Door); const double L = F.Loud * (.88 + .24 * Luck()), P = F.bLanding ? 0 : F.bLeft ? -.18 : .18, Roll = F.bLanding ? .012 : Mix(.095, .05, Clamp(F.Loud, 0, 1)); // from heel to toe
		if (Takes(NameOf(F.On))) // a soft step is a duller one; a landing is both feet
		{
			const double How = Clamp(F.Loud, 0, 1); Pick(NameOf(F.On), .30 + .95 * How * L / std::max(F.Loud, .01), P, F.bLanding ? .88 : 1.02 - .04 * How, 2600 + 16000 * How * How); if (F.bLanding) Pick(NameOf(F.On), .8, .2, .92, 9000, .014); if (Luck() < .5) Pick("cloth", .10 + .15 * How, 0, 1, 20000, .02);
			if (F.On == Sole::Metal) Pick("step_ring", .3 + .5 * How, P, .9); if (F.On == Sole::Needles && Luck() < .10) Pick("twig", .3 + .4 * How, P); if (Wet > .05 && !Pick("step_wet", Wet * (.4 + .5 * How), P)) for (int I = 0; I < int(16 * Wet); I++) { const double At = Luck() * Luck() * .16; Put(At, .003 * (.5 + Luck()), .0006, 1800 * std::pow(3.9, Luck()), 1.2 + 2 * Luck(), L * .16 * Wet, P); }
			return;
		}
		const auto Grains = [&](int Many, double Over, double Low, double High, double Gain, double Lasts) { for (int I = 0; I < Many; I++) { const double At = Luck() * Luck() * Over; Put(At, Lasts * (.5 + Luck()), .0006, Low * std::pow(High / Low, Luck()), 1.2 + 2 * Luck(), Gain * (.35 + .65 * Luck()) * (1 - .6 * At / Over), P + (Luck() - .5) * .3); } };
		const bool bHard = F.On == Sole::Asphalt || F.On == Sole::Concrete || F.On == Sole::Metal || F.On == Sole::Tile; Put(0, .030, .003, bHard ? 105 + 20 * Luck() : 70 + 15 * Luck(), .9, L * (bHard ? .55 : .8), P * .4); // the weight coming down
		if (bHard)
		{
			const double Bright = F.On == Sole::Concrete ? 1.25 : F.On == Sole::Metal ? 1.5 : F.On == Sole::Tile ? 1.4 : 1; if (F.On == Sole::Tile) { Put(.002, .09, .001, 240 + 20 * Luck(), .8, L * .10, P, true); if (Luck() < .10 + .3 * Wet) Put(Roll, .09, .02, 1900 + 500 * Luck(), 14, L * .12, P); } // a hard floor in a room, and now and then a squeak
			Put(.001, .006, .0004, (1500 + 500 * Luck()) * Bright, 1.4, L * .75, P); Put(.002, .014, .001, (620 + 120 * Luck()) * Bright, 1.6, L * .5, P); Put(Roll, .008, .001, (2100 + 700 * Luck()) * Bright, 1.2, L * .32, P); Put(Roll + .006, .030, .010, 3900 + 900 * Luck(), .8, L * .10, P); Grains(5, .06, 2500, 6500, L * .10, .002); // heel, sole, toe, the scuff, and grit under it
			if (F.On == Sole::Metal) { Put(0, .16, .001, 410 + 30 * Luck(), 1, L * .10, P, true); Put(0, .11, .001, 970 + 60 * Luck(), 1, L * .05, P, true); }
			if (Wet > .05) { Put(.004, .035, .004, 1250, .7, L * .45 * Wet, P); Grains(int(16 * Wet), .16, 1800, 7000, L * .16 * Wet, .003); } // water pressed aside, and drops
		}
		else if (F.On == Sole::Gravel) { Grains(46, .17, 1100, 5200, L * .42, .0045); Put(Roll, .04, .012, 1700, .7, L * .25, P); }
		else if (F.On == Sole::Needles) { Grains(38, .20, 2600, 9000, L * .15 * (1 - .5 * Wet), .003); Put(.006, .055, .018, 900 - 250 * Wet, .6, L * .28, P); if (Luck() < .16) { Put(.02 + .05 * Luck(), .004, .0003, 1900 + 900 * Luck(), 3, L * .6, P); Put(.03, .010, .0004, 780, 2.5, L * .35, P); } } // now and then a twig
		else { Grains(18, .13, 900, 4200, L * .16, .004); Put(.004, .045, .012, 520 - 140 * Wet, .7, L * .42, P); if (Wet > .3) Put(Roll, .05, .02, 330, .8, L * .35 * Wet, P); }
		Put(-0.0 + .012, .07, .03, 3300, .5, L * .035, 0); // trousers
	}
	void StepSound::Tell(Little W, double Loud, double Aside)
	{
		const std::lock_guard<std::mutex> G(Door); if (Pick(NameOf(W), Loud, Aside)) return; const size_t First = New.size(); switch (W)
		{
		case Little::Handle: Put(0, .010, .002, 900, 1, .06, -.2); Put(.05, .09, .04, 2600, .8, .025, -.2); break; // fingers on metal, and its spring
		case Little::DoorOpens: Put(0, .006, .0005, 1900, 2, .5, -.2); Put(.022, .010, .0005, 1150, 2.5, .55, -.2); Put(.026, .050, .002, 210, 1.2, .35, -.2); break; // the lock lets go: two teeth, and the panel answers
		case Little::DoorSwings: Put(0, .07, .012, 340, .7, .10, -.2); Put(.02, .55, .22, 520, .5, .035, -.25); break; // the seals come off, and air follows it
		case Little::DoorStops: Put(0, .035, .003, 120, 1, .30, -.2); Put(.004, .02, .001, 640, 2, .07, -.2); break;
		// ---- a drink and a smoke
		case Little::Cap: Put(0, .10, .03, 3300, 2, .05); Put(.10, .006, .0004, 2600, 2, .5); Put(.104, .03, .001, 5200, 1.2, .22); break;
		case Little::Hiss: Put(0, .16, .004, 6200, .7, .30); Put(.02, .5, .05, 7600, .8, .06); for (int I = 0; I < 14; I++) Put(.1 + .9 * Luck(), .012, .001, 2200 + 2600 * Luck(), 9, .02); break;
		case Little::Gulp: Put(0, .035, .010, 310, 5, .5, 0, true); Put(.05, .045, .012, 205, 5, .55, 0, true); Put(.07, .07, .02, 520, 2.2, .20); break;
		case Little::Ahh: Put(0, .30, .06, 1050, 1.2, .13); Put(.02, .26, .07, 2400, 1.6, .05); break;
		case Little::Glass: Put(0, .16, .0005, 2350, 1, .16, 0, true); Put(0, .11, .0005, 3870, 1, .10, 0, true); Put(0, .08, .0005, 6100, 1, .06, 0, true); Put(0, .006, .0004, 1700, 1.4, .4); break;
		case Little::Smash: Put(0, .02, .0005, 1900, .8, .9); Put(.002, .09, .002, 4200, .6, .6); for (int I = 0; I < 34; I++) { const double T = Luck() * Luck() * .7; Put(T, .04 + .05 * Luck(), .0005, 2600 + 6200 * Luck(), 1, .11 * (1 - T), Luck() - .5, true); } break;
		case Little::Lid: Put(0, .004, .0003, 2400, 2, .5); Put(.012, .05, .0004, 3150, 1, .22, 0, true); Put(.013, .035, .0004, 5250, 1, .10, 0, true); break; // that click everybody knows
		case Little::LidShut: Put(0, .006, .0004, 1500, 1.6, .55); Put(.001, .03, .0004, 2250, 1, .20, 0, true); break;
		case Little::Spark: for (int I = 0; I < 9; I++) Put(I * .006, .004, .0004, 4200 + 1800 * Luck(), 1.4, .16); Put(.02, .03, .004, 6900, .8, .14); break;
		case Little::Flame: Put(0, .12, .02, 420, .7, .22); Put(.05, .5, .15, 260, .7, .05); break;
		case Little::Draw: Put(0, .55, .16, 1500, .8, .06); for (int I = 0; I < 26; I++) Put(.08 + .8 * Luck(), .003, .0003, 3500 + 4200 * Luck(), 2, .05); break; // air, and paper that crackles
		case Little::Blow: Put(0, .50, .10, 1250, .7, .10); Put(.05, .45, .12, 3100, .8, .04); break;
		case Little::Cough: for (int I = 0; I < 3; I++) { const double T = I * .27 + .03 * Luck(); Put(T, .05, .004, 620, 1.4, .55); Put(T + .004, .07, .008, 1350, 1.5, .28); Put(T, .06, .004, 170, 3, .35, 0, true); } break;
		case Little::Paper: for (int I = 0; I < 18; I++) Put(.30 * Luck(), .008, .001, 2600 + 4000 * Luck(), 1.4, .07); break;
		case Little::Tap: Put(0, .007, .0006, 900, 1.6, .16); break;
		case Little::Drop: Put(0, .03, .0004, 4600, 1, .10, 0, true); Put(.09, .025, .0004, 4900, 1, .05, 0, true); Put(.15, .02, .0004, 5100, 1, .03, 0, true); break;
		case Little::Stub: for (int I = 0; I < 3; I++) Put(I * .09, .05, .015, 1500 + 500 * Luck(), .8, .22); break;
		case Little::Burp: for (int I = 0; I < 15; I++) Put(I * .024 + .006 * Luck(), .022, .003, 135 - I * 2.5, 3, .30 * (1 - I / 22.), 0, true); break;
		case Little::Fan: for (int I = 0; I < 26; I++) { const double T = .15 + .9 * I / 26.; Put(T, .010, .001, 3100 + 1500 * Luck(), 1.1, .10); Put(T + .004, .012, .002, 1250 + 300 * Luck(), 1.4, .07); } break; // paper over paper, quick
		// ---- the shop
		case Little::Slide: Put(0, .5, .10, 330, .7, .10); Put(.05, .5, .12, 1700, .7, .035); Put(.62, .03, .003, 150, 1, .22); break;
		case Little::Chime: Put(0, .55, .002, 1318.5, 1, .11, 0, true); Put(0, .30, .002, 2637, 1, .03, 0, true); Put(.34, .75, .002, 1046.5, 1, .12, 0, true); Put(.34, .4, .002, 2093, 1, .03, 0, true); break;
		case Little::Suction: Put(0, .035, .004, 480, .9, .35); Put(.02, .22, .05, 2400, .6, .06); break;
		case Little::Clunk: Put(0, .045, .002, 120, .9, .6); Put(.002, .02, .001, 520, 1.2, .3); for (int I = 0; I < 5; I++) Put(.01 + .05 * Luck(), .05, .0005, 2300 + 1500 * Luck(), 1, .025, 0, true); break; // and the bottles behind it answer
		case Little::BottleOut: Put(0, .05, .0005, 2500, 1, .07, 0, true); Put(.05, .06, .0005, 3300, 1, .05, 0, true); Put(0, .03, .004, 900, 1, .10); break;
		case Little::Beep: Put(0, .085, .002, 2093, 1, .10, 0, true); Put(0, .06, .002, 4186, 1, .02, 0, true); break;
		case Little::Drawer: Put(0, .02, .001, 760, 1.2, .35); Put(.02, .14, .02, 420, .8, .20); Put(.17, .03, .002, 260, 1, .35); Put(.02, .18, .001, 2900, 1, .05, 0, true); break;
		case Little::Keys: Put(0, .005, .0004, 2100, 2, .16); Put(.03, .05, .001, 1760, 1, .05, 0, true); break;
		case Little::Bills: for (int I = 0; I < 5; I++) { Put(I * .10, .035, .008, 3600, .7, .10); Put(I * .10 + .02, .01, .001, 1400, 1.4, .07); } break;
		case Little::Coins: for (int I = 0; I < 7; I++) Put(.04 * I + .03 * Luck(), .06, .0004, 4100 + 3200 * Luck(), 1, .07, 0, true); break;
		case Little::Rustle: for (int I = 0; I < 24; I++) Put(.45 * Luck(), .010, .001, 3000 + 5000 * Luck(), 1.2, .05); break;
		case Little::HandleBack: Put(0, .005, .0004, 2100, 2, .20, -.2); Put(.008, .012, .0006, 780, 2, .15, -.2); break;
		case Little::DoorShuts: Put(0, .055, .002, 78, .8, 1.5, -.2); Put(.001, .030, .001, 165, 1, .8, -.2); Put(.003, .012, .0005, 720, 1.4, .6, -.2); Put(.012, .007, .0005, 2300, 2, .28, -.2); Put(.006, .12, .01, 260, .7, .16, -.2); break; // heavy, with the latch right behind it
		case Little::Shutter: Put(0, .003, .0003, 3200, 1.6, .42, 0); Put(.055, .004, .0003, 2300, 1.6, .36, 0); Put(.057, .012, .001, 900, 1.2, .12, 0); break;
		case Little::Tick: Put(0, .018, .001, 1760, 1, .10, 0, true); break;
		// ---- a table of the casino
		case Little::Deal: Put(0, .075, .018, 3400, .7, .11); Put(.004, .05, .012, 1500, .8, .05); Put(.085, .008, .0006, 1150, 1.6, .16); break; // off the shoe, over the cloth, and down
		case Little::Flip: Put(0, .010, .001, 2900, 1.2, .14); Put(.05, .012, .0006, 1900, 1.4, .24); Put(.052, .03, .004, 4200, .8, .05); break;
		case Little::Clack: for (int I = 0; I < 3; I++) { const double T = I * .045 + .02 * Luck(), F = 2550 + 700 * Luck(); Put(T, .016, .0004, F, 1, .13 - .03 * I, 0, true); Put(T, .010, .0004, F * 1.9, 1, .07 - .015 * I, 0, true); Put(T, .005, .0004, 1250, 1.6, .22); } break; // clay on clay
		case Little::Push: Put(0, .22, .05, 1250, .7, .09); for (int I = 0; I < 9; I++) Put(.02 + .22 * Luck(), .011, .0004, 2500 + 1400 * Luck(), 1, .05, 0, true); break;
		case Little::Knock: for (int I = 0; I < 2; I++) { Put(I * .13, .030, .0008, 165, 1.1, .32); Put(I * .13, .010, .0006, 700, 1.5, .12); } break; // knuckles on the padded wood
		case Little::Roll: Put(0, .13, .05, 1650, 2.2, .055); Put(.02, .12, .05, 760, 1.6, .05); break; // a tenth of a second of ivory in a wooden bowl; told again as long as it runs
		case Little::BallIn: for (int I = 0; I < 9; I++) { const double T = .62 * (1 - std::pow(.72, I)); Put(T, .012, .0004, 2100 + 900 * Luck(), 1, .20 * std::pow(.84, I), 0, true); Put(T, .008, .0005, 950, 1.5, .24 * std::pow(.84, I)); } break; // hops from pocket to pocket
		// ---- a slot machine, and the big wheel
		case Little::Reel: Put(0, .026, .0008, 205, 1.1, .38); Put(.001, .010, .0005, 980, 1.6, .26); Put(.012, .03, .0006, 2350, 1, .03, 0, true); break; // a reel falls into its place
		case Little::ReelRuns: for (int I = 0; I < 4; I++) Put(I * .025, .005, .0004, 1450 + 250 * Luck(), 1.8, .06); break; // a tenth of a second; told again as long as they run
		case Little::Win: { constexpr double Of[] = {1046.5, 1318.5, 1568, 2093}; for (int I = 0; I < 4; I++) { Put(I * .095, .20, .002, Of[I], 1, .085, 0, true); Put(I * .095, .09, .001, Of[I] * 2, 1, .025, 0, true); } break; }
		case Little::WinBig: { constexpr double Of[] = {1046.5, 1318.5, 1568, 2093, 1568, 2093, 2637, 3136}; for (int I = 0; I < 24; I++) { const double F = Of[I % 8] * (I > 15 ? 1.12246 : 1); Put(I * .10, .24, .002, F, 1, .09, (I % 2 - .5) * .5, true); Put(I * .10, .10, .001, F * 2, 1, .025, 0, true); } for (int I = 0; I < 40; I++) Put(.3 + 2.2 * Luck(), .05, .0004, 4100 + 3200 * Luck(), 1, .045, Luck() - .5, true); break; }
		case Little::Clap: { const double F = 1050 + 500 * Luck(); Put(0, .012, .0005, F, .9, .55); Put(.001, .028, .0008, F * .62, 1.1, .30); Put(.0005, .006, .0003, 3400 + 900 * Luck(), .8, .22); Put(.012, .07, .004, F * 1.3, .6, .05); break; } // two hands, and a little of the room
		case Little::Pin: Put(0, .007, .0004, 1250, 1.4, .30); Put(.001, .03, .0006, 410, 2, .12, 0, true); break; // leather over a brass pin
		default: Put(0, .06, .025, 2600, .5, .05, .2); Put(.35, .004, .0005, 1500, 1.5, .06, .1); break; // cloth, and it sits in the hand
		}
		if (Loud != 1 || Aside != 0) for (size_t K = First; K < New.size(); K++) { New[K].Gain *= Loud; New[K].Pan = Clamp(New[K].Pan + Aside, -1, 1); }
	}

	void StepSound::Add(float* Out, int Frames)
	{
		if (Door.try_lock()) { size_t At = 0; for (const Burst& B : New) { while (At < On.size() && On[At].bOn) At++; if (At == On.size()) break; On[At] = B; } New.clear();
			for (Spin& N : Next) { auto P = std::find_if(Play.begin(), Play.end(), [](const Spin& S) { return !S.Is; }); if (P == Play.end()) P = std::max_element(Play.begin(), Play.end(), [](const Spin& A, const Spin& B) { return A.At / double(A.Is->Data.size()) < B.At / double(B.Is->Data.size()); }); *P = std::move(N); } Next.clear(); Door.unlock(); } // never waits for the game; the one that is nearest its end makes room
		Now += Frames; for (Spin& S : Play) if (S.Is)
		{
			int I = 0; if (S.Wait > 0) { I = std::min(Frames, int(S.Wait) + 1); S.Wait -= I; } const std::vector<float>& D = S.Is->Data;
			for (; I < Frames; I++)
			{
				const size_t K = size_t(S.At); if (K + 1 >= D.size()) { S.Is.reset(); break; } const double U = S.At - double(K), A = double(K ? D[K - 1] : 0.f), B = double(D[K]), C = double(D[K + 1]), E = double(K + 2 < D.size() ? D[K + 2] : 0.f);
				const double X = B + .5 * U * (C - A + U * (2 * A - 5 * B + 4 * C - E + U * (3 * (B - C) + E - A))); S.Was += (X - S.Was) * S.Dull; Out[I * 2] += float(S.Was * S.L); Out[I * 2 + 1] += float(S.Was * S.R); S.At += S.Step;
			}
		}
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
