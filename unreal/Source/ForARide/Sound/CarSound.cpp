#include "CarSound.h"
#include "../Driving/RideMath.h"

namespace Ride
{
	namespace
	{
		// How a value glides towards its goal: K is the time to cover about two thirds of the way.
		void Glide(double& Now, double Goal, double Keep) { Now = Goal + (Now - Goal) * Keep; }
		double Next(int64_t& Seed) { Seed = Seed * 16807 % 2147483647; return double(Seed) / 2147483647; }
		constexpr double Beat = 1.0 / 120, BangLoud = 2.9;
	}

	const std::vector<CarClips>& Clips()
	{
		static const std::vector<CarClips> All = [] { std::vector<CarClips> L;
#include "Sounds.inc"
			for (const auto& [Id, Like] : {std::pair{"sp3", "svj"}, std::pair{"gt3r", "gt2rs"}}) for (size_t K = 0; K < L.size(); K++) if (L[K].Id == Like) { CarClips C = L[K]; C.Id = Id; L.push_back(C); break; } // the two prize cars borrow another V12 and another flat six until they have recordings of their own; a set with their name in Sounds.inc takes over, as the first one found counts
			return L; }();
		return All;
	}

	CarSound::CarSound(const CarSpec& InSpec, uint32_t InTurboSeed) : Spec(InSpec), TurboSeed(InTurboSeed)
	{
		for (const CarClips& C : Clips()) if (C.Id == (Spec.Voice.empty() ? Spec.Id : Spec.Voice)) Set = &C;
		if (!Set) return;
		for (const auto& View : Set->Loops) for (const auto& List : View) for (const LoopClip& L : List)
		{
			if (LoopCount == MaxLoops) return;
			const double Idle = Set->Scale[0] > 0 ? Set->Scale[1] : Spec.Idle;
			Voice& V = Voices[LoopCount]; V.Clip = &L.Name; V.Pitch = Idle / L.Rpm; V.Filter = 350; Goals[LoopCount++].Pitch = V.Pitch;
		}
		if (Set->Turbo > 0) Voices[SpoolVoice].Clip = &Set->Spool;
		static constexpr double Sharp[] = {6, 7, 3}; for (size_t K = 0; K < 3; K++) Calm[K].Sharp = Sharp[K];
	}

	double CarSound::Random() { return Next(Seed); }

	void CarSound::Update(double Dt, const EngineState& Car)
	{
		if (!Set) return;
		const double Step = Clamp(Dt, 0, .1), Fast = std::exp(-Dt / .018), Keep = std::exp(-Dt / .03), Cabin = std::exp(-Dt / .1), Open = Set->Airy + (1 - Set->Airy) * Car.Window, Shut = std::pow(Set->Sealed, 1 - Open), R = Car.Rpm / Spec.Redline; Clock += Dt;
		// First everything moves on towards the goals of the update before, then this one sets new goals.
		for (size_t I = 0; I < LoopCount; I++) { Glide(Voices[I].Pitch, Goals[I].Pitch, Fast); Glide(Voices[I].Gain, Goals[I].Gain, Keep); Glide(Voices[I].Filter, Goals[I].Filter, Keep); }
		for (size_t I = 0; I < 3; I++) { Glide(Calm[I].Hz, CalmGoals[I].Hz, Fast); Glide(Calm[I].Gain, CalmGoals[I].Gain, std::exp(-Dt / .08)); }
		Glide(OutsideFilter, OutsideGoal, Cabin); Glide(PipeFilter, PipeFilterGoal, Cabin); Glide(PipeGain, PipeGoal, std::exp(-Dt / .08));
		double At = Clock - Dt; size_t Done = 0;
		for (; Done < TurnCount && Turns[Done].At <= Clock; Done++) { const double Then = std::max(At, Turns[Done].At); Glide(Duck, Way.To, std::exp((At - Then) / Way.K)); At = Then; Way = Turns[Done]; }
		Glide(Duck, Way.To, std::exp((At - Clock) / Way.K)); for (size_t I = Done; I < TurnCount; I++) Turns[I - Done] = Turns[I]; TurnCount -= Done;
		for (size_t I = FirstShot; I < SpoolVoice; I++) Voices[I].bStart = false;

		OutsideGoal = Car.bInside ? 2600 * Shut * std::pow(5.4, Open) : 18000; PipeFilterGoal = Car.bInside ? 4200 * Shut * std::pow(4, Open) : 18000; PipeGoal = Car.bInside ? .95 + .15 * Open : 1;
		const double Push = std::max(Car.Throttle, Car.Blip * .7); Load += (Push - Load) * (1 - std::exp(-Step / (Push > Load ? .045 : .11)));
		Loops(Car, R);
		// The exhaust runs on its own clock of 120 steps a second, so it never depends on the screen's refresh rate.
		for (Tick += Step; Tick >= Beat; Tick -= Beat) Overrun(Car, R);
		if (Set->Turbo > 0) Turbo(Dt, Step, Car);
	}

	// Fades between the loops either side of the current engine speed, and between pulling and slowing down.
	void CarSound::Loops(const EngineState& Car, double R)
	{
		const auto& S = Set->Scale; const double Open = Set->Airy + (1 - Set->Airy) * Car.Window, Rpm = S[0] > 0 ? std::max(200.0, S[1] + (Car.Rpm - S[0]) * (S[3] - S[1]) / (S[2] - S[0])) : Car.Rpm, On = Clamp(Load * 2.2, 0, 1);
		static constexpr double Times[] = {12, 30, 54}, Part[] = {.6, 1, 1}; if (Set->Calmer > 0) for (size_t K = 0; K < 3; K++) { CalmGoals[K].Hz = std::min(15000.0, Rpm / 60 * Times[K]); CalmGoals[K].Gain = -Part[K] * Set->Calmer * (1 - Open); } // a supercharger's whine follows the engine
		const double Alive = Clamp((Car.Rpm - 90) / std::max(100., Spec.Idle * .45), 0, 1); /* an engine that is off makes no sound */ size_t Nr = 0;
		for (const bool bSeat : {false, true}) for (const bool bOff : {false, true})
		{
			const std::vector<LoopClip>& L = Set->Loops[bSeat][bOff]; if (L.empty()) continue;
			const double Heard = Car.bInside ? bSeat ? 1 - .3 * Open : .55 * Open : bSeat ? 0 : 1;
			size_t Top = 0; while (Top + 1 < L.size() && L[Top].Rpm <= Rpm) Top++;
			const bool bPast = L[Top].Rpm <= Rpm; const size_t Low = bPast || !Top ? Top : Top - 1; const double X = Top == Low ? 1 : Clamp(std::log(Rpm / L[Low].Rpm) / std::log(L[Top].Rpm / L[Low].Rpm), 0, 1);
			for (size_t I = 0; I < L.size() && Nr < LoopCount; I++, Nr++)
			{
				const LoopClip& E = L[I]; Goal& G = Goals[Nr]; const double W = (I == Top ? X : I == Low ? 1 - X : 0) * (bOff ? 1 - On : On) * Heard;
				G.Pitch = Rpm / E.Rpm * Car.Bend;
				G.Gain = W * (Set->bRecorded ? 2.3 : 2.1) * (bOff ? .62 : .5 + .32 * Load) * (.95 + .4 * R) * Spec.SoundLoud * Alive;
				if (Set->bRecorded) G.Filter = bSeat ? (1500 + 1900 * Load) * std::pow(Set->Sealed, 1 - Open) + 9000 * Open : 16000;
				else G.Filter = std::max(Set->Clear > 0 && !bSeat ? 11000.0 : 0.0, std::min(20000.0, (bOff ? 2200 + 5200 * R : 900 + 3200 * R + 9000 * Load * (.35 + R)) * Spec.SoundBright));
			}
		}
	}

	// Unburnt fuel popping in a hot exhaust, after pulling hard. It goes off in a burst when the gas is let go and on every change down, then crackles on while the car slows.
	void CarSound::Overrun(const EngineState& Car, double R)
	{
		const double Pedal = Car.Pedal, V = Car.Speed, Race = Spec.SoundPops, Long = Taste.Long, Hard = Taste.Hard, Gap = 1 / (.4 + .6 * Hard); const bool bOff = Pedal < .06;
		const auto Bang = [&](double Level) { const double Late = Random() * Beat; Pop(Late, Clamp(Level * (.5 + .5 * Hard), 0, 1.15)); };
		// A race exhaust also cracks on a change up under power, as the spark is cut for an instant.
		const bool bShifting = Car.ShiftLeft > 0; if (bShifting && !bLastShift && Race == 1 && Hard > 0 && Pedal > .6 && R > .5 && !(Car.Blip > .5) && Random() < .25 + .5 * Hard) Bang(.45 + .4 * Random());
		bLastShift = bShifting; const double Slowing = Clamp((LastV < 0 ? V : LastV) - V, 0, .5) / Beat; LastV = V; Slow += (Slowing - Slow) * .06;
		if (Pedal > .5 && R > .35) Heat = std::min(1.0, Heat + Beat * 1.3); else Heat = std::max(0.0, Heat - Beat * (bOff ? .68 / Long : .1));
		Since = bOff ? Since + Beat : 0;
		const bool bLifted = bOff && Press > .45; Press = bOff ? 0 : std::max(Pedal, Press - Beat * 3);
		const bool bShiftedDown = Car.Blip > .3 && Car.Blip > LastBlip + .2; LastBlip = Car.Blip;
		// Every change down on the move gives a pop or two as the revs jump, hot exhaust or not, on the gas or off it.
		if (bShiftedDown && V > 5 && Hard > 0) { Down = 1; if (Random() < .3 + .3 * Race * Hard) Down++; if (R > .55 && Random() < .35 * Hard) Down++; DownWait = .045 + Random() * .03; }
		if (Down > 0 && (DownWait -= Beat) <= 0) { Down--; DownWait = .07 + Random() * .07; if (R > .16) { Bang((.42 + .26 * Random() + .16 * Clamp(R, 0, 1)) * (.8 + .2 * Race)); Wait = std::max(Wait, .06); } }
		if (!bOff || R < (Long > 5 ? .2 : .26) || Heat < .04 || Since > Long || Hard <= 0) { Wait = .07 + Random() * .06; Burst = 0; return; }
		if (bLifted && R > .4) { Burst = int(std::floor((1 + Random() * 3 * R) * (.4 + .6 * Race) * Clamp(.6 + Long / 10, .6, 1.8) * Hard + .5)); Wait = .05 + Random() * .06; }
		if (bShiftedDown && Heat > .3) { Burst = std::max(Burst, 1 + int(std::floor(Random() * 2.6 * Race * Hard))); Wait = std::min(Wait, .02); Since = std::min(Since, Long * .4); }
		if ((Wait -= Beat) > 0) return;
		const double Big = Random();
		if (Burst > 0) { Burst--; Bang((.5 + .5 * Big) * (.55 + .45 * Heat) * (.35 + .65 * Race)); Wait = (.035 + Random() * .08) * std::sqrt(Gap); return; }
		const double Force = std::sqrt(1 - Since / Long) * Heat * Clamp(.06 + Slow / 6, 0, 1) * Clamp((R - .2) * 1.7, 0, 1) * Race * (.5 + .5 * Hard);
		Bang((.22 + .78 * std::pow(Big, 2.2)) * (.25 + .75 * Force) * (.4 + .6 * Race));
		// Pops come in loose clusters with gaps between them, like a real overrun.
		Wait = Random() < .2 + .6 * Force ? .035 + Random() * .075 : (.12 + Random() * .3) / (.15 + 1.6 * Force) * Gap;
	}

	void CarSound::Pop(double Delay, double Level)
	{
		const std::vector<BangClip>& B = Set->Bangs; const double When = Clock + Delay; int I;
		if (Set->Booms.empty()) // one of the car's own, just as recorded; the next waits for the last bang but rings over its tail
		{
			if (When < Busy) return;
			I = int(std::floor(Clamp(Level + (Random() - .5) * .34, 0, 1) * double(B.size() - 1) + .5)); if (I == LastPop) I = I ? I - 1 : 1; LastPop = I;
			const BangClip& C = B[size_t(I)]; Shot(C.Name, Delay, .97 + Random() * .06, Set->BangLoud * (.25 + .75 * Level), 20000, Level, C.Length); Busy = When + C.Length + .02;
			MakeWay(When, 1 - .55 * std::min(1.0, Level + .2), .004, When + C.Length, .07); return;
		}
		// A common one, pitched for the car's pipes; quiet ones are duller, loud ones have a boom under them.
		if (Level > .4) MakeWay(When, 1 - .72 * std::min(1.0, Level), .003, When + .1, .08);
		const double Dull = 1300 + Level * 10000; I = int(std::floor(Random() * double(B.size()))); if (I == LastPop) I = I ? I - 1 : 1; LastPop = I;
		Shot(B[size_t(I)].Name, Delay, .9 * (.92 + Random() * .16), BangLoud * std::pow(Level, .9) * 1.05, Dull, Level, 0);
		if (Level > .3) { const std::string& Boom = Set->Booms[size_t(Random() * double(Set->Booms.size()))]; Shot(Boom, Delay, 1.1 * (.92 + Random() * .16), BangLoud * .5 * (Level - .2), Dull, 0, 0); }
	}

	void CarSound::Shot(const std::string& Clip, double Delay, double Pitch, double Gain, double Filter, double Level, double Length)
	{
		Voices[FirstShot + NextShot] = {&Clip, Pitch, Gain, Filter, true, Delay, Level, Length}; NextShot = (NextShot + 1) % Shots;
	}

	void CarSound::MakeWay(double From, double To, double K, double Until, double Back)
	{
		if (TurnCount + 2 > Turns.size()) return;
		for (const Turn& T : {Turn{From, To, K}, Turn{Until, 1, Back}}) { size_t I = TurnCount++; for (; I && Turns[I - 1].At > T.At; I--) Turns[I] = Turns[I - 1]; Turns[I] = T; }
	}

	// The turbo climbs with the revs, after a moment to get going, and flutters when the gas shuts on it.
	void CarSound::Turbo(double Dt, double Step, const EngineState& Car)
	{
		Voice& Spool = Voices[SpoolVoice]; Glide(TurboOut, TurboGoal, std::exp(-Dt / .05)); Glide(Whistle, WhistleGoal, std::exp(-Dt / .035)); Glide(Spool.Pitch, SpoolGoal, std::exp(-Dt / .03)); Spool.Gain = TurboOut * Whistle;
		for (size_t I = 0; I < 2; I++)
		{
			Voice& F = Voices[FirstFlutter + I]; if (!F.Clip) continue;
			if (FlutterK[I] > 0) { FlutterGain[I] *= std::exp(-Dt / FlutterK[I]); if ((FlutterLeft[I] -= Dt) <= 0) { F.Clip = nullptr; FlutterGain[I] = 0; } }
			F.Gain = FlutterGain[I] * TurboOut;
		}
		const double Gas = Car.ShiftLeft > 0 ? 0 : Car.Pedal, Aim = Clamp(Gas, 0, 1) * std::pow(Clamp((Car.Rpm / Spec.Redline - .12) / .88, 0, 1), .7); // the foot, so the limiter's quick cuts do not count
		if (Gas > .5) bArmed = true;
		const double Vent = bArmed && Gas < .25 && Spin > .4 ? Spin : 0; if (Gas < .25) bArmed = false;
		Spin += (Aim - Spin) * (1 - std::exp(-Step / (Aim > Spin ? .3 : .22)));
		TurboGoal = Set->Turbo * (Car.bInside ? .85 + .15 * (Set->Airy + (1 - Set->Airy) * Car.Window) : 1); SpoolGoal = (2200 + 5400 * Spin) / 5000 * Car.Bend; WhistleGoal = Gas < .25 ? 0 : std::pow(Spin, 1.7); // off the gas the flutter has a whistle of its own
		if (Gas > .4) Hush(.09); // back on the gas the air has somewhere to go again
		if (Vent <= 0) return; // the last flutter may ring on in the other voice
		Hush(.02); const size_t I = FlutterGain[1] < FlutterGain[0] ? 1 : 0; Fluttering = int(I); FlutterK[I] = 0; FlutterGain[I] = .45 + .55 * Vent;
		Voices[FirstFlutter + I] = {&Set->Flutter, Car.Bend * (.98 + .04 * Next(TurboSeed)), FlutterGain[I] * TurboOut, 20000, true, 0, 0, 0};
	}

	void CarSound::Hush(double K) { if (Fluttering < 0) return; FlutterK[size_t(Fluttering)] = K; FlutterLeft[size_t(Fluttering)] = K * 7; Fluttering = -1; }
}
