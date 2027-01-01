#include "CarMixer.h"
#include <cstring>

namespace Ride
{
	bool Recording::Read(const uint8_t* B, size_t Size)
	{
		if (Size < 44 || std::memcmp(B, "RIFF", 4) || std::memcmp(B + 8, "WAVE", 4)) return false;
		for (size_t At = 12; At + 8 <= Size;)
		{
			uint32_t Long; std::memcpy(&Long, B + At + 4, 4); const uint8_t* D = B + At + 8; const size_t Has = std::min(size_t(Long), Size - At - 8);
			if (!std::memcmp(B + At, "fmt ", 4) && Has >= 16) { uint16_t Kind, Channels, Bits; uint32_t R; std::memcpy(&Kind, D, 2); std::memcpy(&Channels, D + 2, 2); std::memcpy(&R, D + 4, 4); std::memcpy(&Bits, D + 14, 2); if (Kind != 1 || Channels != 1 || Bits != 16) return false; Rate = double(R); }
			if (!std::memcmp(B + At, "data", 4)) { Data.resize(Has / 2); for (size_t K = 0; K < Data.size(); K++) { int16_t V; std::memcpy(&V, D + K * 2, 2); Data[K] = float(V) / 32768; } }
			At += 8 + size_t(Long) + (Long & 1);
		}
		return Data.size() > 3;
	}

	// The same filters a browser has, so that it sounds as it does there.
	void Biquad::LowPass(double Hz, double Rate) { const double W = 2 * Pi * Clamp(Hz, 20, Rate * .49) / Rate, C = std::cos(W), A = std::sin(W) / (2 * std::pow(10, 1. / 20)), N = 1 / (1 + A); B1 = (1 - C) * N; B0 = B2 = B1 / 2; A1 = -2 * C * N; A2 = (1 - A) * N; }
	void Biquad::BandPass(double Hz, double Sharp, double Rate) { const double W = 2 * Pi * Hz / Rate, C = std::cos(W), A = std::sin(W) / (2 * Sharp), N = 1 / (1 + A); B0 = A * N; B1 = 0; B2 = -A * N; A1 = -2 * C * N; A2 = (1 - A) * N; }
	void Biquad::Set(const Shelf& S, double Rate)
	{
		const double G = std::pow(10, S.Gain / 40), W = 2 * Pi * S.Hz / Rate, C = std::cos(W), Sn = std::sin(W); double N;
		if (S.Kind == Tilt::Peak) { const double A = Sn / (2 * S.Sharp); N = 1 + A / G; B0 = (1 + A * G) / N; B1 = -2 * C / N; B2 = (1 - A * G) / N; A1 = -2 * C / N; A2 = (1 - A / G) / N; return; }
		const double Z = S.Kind == Tilt::Low ? 1 : -1, Q = 2 * std::sqrt(G) * Sn / 2 * std::sqrt(2.); N = (G + 1) + Z * (G - 1) * C + Q; B0 = G * ((G + 1) - Z * (G - 1) * C + Q) / N; B1 = Z * 2 * G * ((G - 1) - Z * (G + 1) * C) / N; B2 = G * ((G + 1) - Z * (G - 1) * C - Q) / N; A1 = -Z * 2 * ((G - 1) + Z * (G + 1) * C) / N; A2 = ((G + 1) + Z * (G - 1) * C - Q) / N;
	}

	const Recording* CarMixer::Find(const std::string& Name, const std::function<bool(const std::string&, Recording&)>& Load)
	{
		for (const auto& [N, R] : Held) if (N == Name) return R.get();
		auto R = std::make_unique<Recording>(); const bool bFound = Load(Name, *R); if (!bFound) { Missing++; R->Data.assign(4, 0.f); } Held.push_back({Name, std::move(R)}); return Held.back().second.get();
	}

	CarMixer::CarMixer(const CarSpec& Spec, const std::function<bool(const std::string&, Recording&)>& Load, double InRate) : Sound(Spec), Rate(InRate)
	{
		for (const CarClips& C : Clips()) if (C.Id == (Spec.Voice.empty() ? Spec.Id : Spec.Voice)) Set = &C;
		if (!Set) return;
		for (int In : {0, 1}) { for (int Off : {0, 1}) for (const LoopClip& L : Set->Loops[In][Off]) Find(L.Name, Load); for (const Shelf& S : Set->Eq[In]) { Eq[In].emplace_back(); Eq[In].back().Set(S, Rate); } }
		for (const BangClip& B : Set->Bangs) Find(B.Name, Load);
		for (const std::string& B : Set->Booms) Find(B, Load);
		for (const std::string& B : {Set->Spool, Set->Flutter}) if (!B.empty()) Find(B, Load);
		Sound.Update(0, {}); Outside = 0; for (size_t K = 0; K < Sound.LoopCount; K++) { bool bOut = false; for (int Off : {0, 1}) for (const LoopClip& L : Set->Loops[0][Off]) bOut |= Sound.Voices[K].Clip && *Sound.Voices[K].Clip == L.Name; if (bOut && Outside == K) Outside = K + 1; }
		// Clips shared by both views stand in both lists; the first half is for outside.
		if (Outside == Sound.LoopCount) Outside = std::min(Outside, Set->Loops[0][0].size() + Set->Loops[0][1].size());
		OutsideLow.LowPass(18000, Rate); PipeLow.LowPass(18000, Rate); Squeal[0].BandPass(980, 7, Rate); Squeal[1].BandPass(1460, 9, Rate); for (int K : {0, 1}) { Roar[K].LowPass(420, Rate); Wind[K].LowPass(700, Rate); }
	}

	void CarMixer::Tell(double Dt, const EngineState& Car, const RoadNoise& R)
	{
		if (!Set) return;
		Sound.Update(Dt, Car); const std::lock_guard<std::mutex> Lock(Door); Road = R; bIn = Car.bInside; Open = Car.Window; Calm = Sound.Calm; Cabin = {Sound.OutsideFilter, Sound.PipeGain, Sound.PipeFilter, Sound.Duck};
		for (size_t K = 0; K < Told.size(); K++) { const bool bWaiting = Told[K].bStart; const Voice Before = Told[K]; Told[K] = Sound.Voices[K]; if (bWaiting && !Told[K].bStart) { Told[K].bStart = true; Told[K].Clip = Before.Clip; Told[K].Delay = Before.Delay; } } // a start that the sound card has not seen yet is not lost
	}

	void CarMixer::Fill(float* Out, int Frames)
	{
		std::fill(Out, Out + Frames * 2, 0.f); if (!Set || Frames <= 0) return;
		std::array<Voice, CarSound::MaxVoices> V; std::array<Hum, 3> Bl; std::array<double, 4> Cb; RoadNoise Rd; bool bSits; double Gap; { const std::lock_guard<std::mutex> Lock(Door); bSits = bIn; Gap = Open; V = Told; Bl = Calm; Cb = Cabin; Rd = Road; for (Voice& T : Told) T.bStart = false; }
		OutsideLow.LowPass(Cb[0], Rate); PipeLow.LowPass(Cb[2], Rate); static thread_local std::vector<double> Bus[4]; for (auto& B : Bus) B.assign(size_t(Frames), 0.0); // outside, seat, pipes, straight through
		const double Each = 1.0 / Frames; for (size_t K = 0; K < V.size(); K++)
		{
			const Voice& T = V[K]; Playing& P = Voices[K]; if (!T.Clip) continue;
			const bool bLoop = K < CarSound::FirstShot || K == CarSound::SpoolVoice, bShot = !bLoop; if (bShot ? T.bStart : !P.From) { P.From = nullptr; for (const auto& [N, R] : Held) if (N == *T.Clip) P.From = R.get(); P.At = 0; P.bOn = P.From != nullptr; P.Wait = T.Delay * Rate; P.Gain = bShot ? T.Gain : 0; P.Pitch = T.Pitch; P.Hz = T.Filter; P.Low = Biquad(); P.Low.LowPass(P.Hz, Rate); }
			if (!P.bOn) continue;
			const std::vector<float>& D = P.From->Data; const double Long = double(D.size()), Step = P.From->Rate / Rate, G0 = P.Gain, P0 = P.Pitch;
			if (G0 < 1e-5 && T.Gain < 1e-5) { P.Pitch = T.Pitch; P.Gain = T.Gain; if (bLoop) P.At = std::fmod(P.At + Frames * Step * (P0 + T.Pitch) / 2, Long); else if (T.Gain <= 0) P.bOn = false; continue; } // silent: it only has to stay in step
			if (std::abs(T.Filter - P.Hz) > 1) { P.Hz = T.Filter; P.Low.LowPass(P.Hz, Rate); }
			const bool bDull = P.Hz < Rate * .4; std::vector<double>& To = Bus[K < Outside ? 0 : K < CarSound::FirstShot ? 1 : K < CarSound::FirstFlutter ? 2 : 0];
			for (int I = 0; I < Frames; I++)
			{
				if (P.Wait > 0) { P.Wait--; continue; } const size_t A = size_t(P.At), B = A + 1 < D.size() ? A + 1 : bLoop ? 0 : A; const double F = P.At - double(A); double S = double(D[A]) + (double(D[B]) - double(D[A])) * F; if (bDull) S = P.Low.Next(S); To[size_t(I)] += S * (G0 + (T.Gain - G0) * I * Each);
				P.At += Step * (P0 + (T.Pitch - P0) * I * Each); if (P.At >= Long) { if (bLoop) P.At -= Long; else { P.bOn = false; break; } }
			}
			P.Gain = T.Gain; P.Pitch = T.Pitch;
		}
		const bool bCalm = Set->Calmer > 0; if (bCalm) for (size_t H = 0; H < 3; H++) Softer[H].Set({Tilt::Peak, Clamp(Bl[H].Hz, 20, Rate * .45), Bl[H].Gain, Bl[H].Sharp}, Rate);
		// Tyres and road: the first simple version, not the browser game's. Wind: a deep rush that swells and sinks in gusts, with hardly any hiss in it; the faster and the more open the car, the louder and brighter.
		Blown += Frames / Rate; const double Gust = 1 + .22 * std::sin(Blown * .83) * std::sin(Blown * .37 + 1) + .14 * std::sin(Blown * 2.3 + 2 * std::sin(Blown * .6)), Top = (bSits ? 150 + Rd.Speed * 4.4 + Gap * (180 + Rd.Speed * 5) : 190 + Rd.Speed * 7) * (.9 + .2 * Gust), Blows = std::min(.62, std::pow(Rd.Speed / 90, 2) * .9) * (bSits ? .55 + 1.3 * Gap : 1) * Gust;
		const double Fast = Clamp(Rd.Speed / 60, 0, 1.4), Goal[3] = {Rd.bAir ? 0 : Clamp((Rd.Slide - .25) * 1.1, 0, 1) * Clamp(Rd.Speed / 6, 0, 1) * Mix(.30, .06, Rd.Wet), Rd.bAir ? 0 : std::pow(Fast, .8) * Mix(.16, .24, Rd.Wet), Blows}; for (int K : {0, 1}) { Roar[K].LowPass(260 + 900 * Fast + 2400 * Rd.Wet, Rate); Wind[K].LowPass(Top, Rate); Softly[K].LowPass(Top * 1.5, Rate); }
		for (int I = 0; I < Frames; I++)
		{
			for (size_t K = 0; K < 3; K++) Beside[K] += (Goal[K] - Beside[K]) * .0004;
			Duck += (Cb[3] - Duck) * .002; Pipe += (Cb[1] - Pipe) * .002; double O = Bus[0][size_t(I)], Se = Bus[1][size_t(I)]; for (Biquad& E : Eq[0]) O = E.Next(O);
			if (bCalm) for (Biquad& E : Softer) Se = E.Next(Se);
			for (Biquad& E : Eq[1]) Se = E.Next(Se);
			const double N0 = Noise(), N1 = Noise(), Skid = (Squeal[0].Next(N0) * 3 + Squeal[1].Next(N1) * 1.6) * Beside[0]; O = OutsideLow.Next(O + Skid); const double Mid = (O + Se) * Duck + PipeLow.Next(Bus[2][size_t(I)]) * Pipe; double Lr[2]; for (int Z : {0, 1}) Lr[Z] = Mid + Roar[Z].Next(Z ? N0 : N1) * 2.2 * Beside[1] + Softly[Z].Next(Wind[Z].Next(Z ? N1 : N0)) * Beside[2];
			// Held under the loudest a sound card can play: pressed down gently when loud, rounded off at the very top.
			const double Now = std::max(std::abs(Lr[0]), std::abs(Lr[1])) * .5; Loud += (Now - Loud) * (Now > Loud ? .01 : .00006); const double Press = Loud > .5 ? std::pow(.5 / Loud, .75) : 1; for (int Z : {0, 1}) Out[I * 2 + Z] = float(std::tanh(Lr[Z] * .5 * Press * 1.1) * .95);
		}
	}
}
