#include "CarSpeakers.h"
#include <algorithm>
#include <cmath>

namespace Ride
{
	static constexpr double Full = 3; // bass can lift loud music past full scale, so the curve of the strain reaches to three times that instead of cutting it off hard
	const SpeakerSet& SpeakersOf(const std::string& Id)
	{
		static const SpeakerSet All[] = {{"m4", 5, 58, 28, 170, 2.5, .9, -3.5, .1, .34, 0, false, -1.7}, {"svj", 3, 72, 42, 210, 3, 1, -3, .15, .28, .6, false, -.7}, {"trackhawk", 8, 50, 24, 150, 2, .8, -4, .12, .42, 0, false, -2.4}, {"mclaren", 3, 70, 42, 200, 3, 1, -3, .12, .36, 0, false, -1.3}, {"gt2rs", 3.5, 66, 40, 190, 3, 1, -3.5, .14, .38, 0, false, -1.4}, {"nismo", 3, 78, 52, 230, 4, 1.1, -6, .25, .36, 0, true, -1.4}, {"rx7", 7, 56, 32, 180, 3, .9, -3.5, .2, .38, 0, true, -2.6}, {"nascar", 0, 90, 190, 950, 6, .8, -9, .8, .5, .7, false, 1}, {"gtd", 6, 55, 30, 170, 2.5, .9, -3.5, .12, .36, 0, false, -1.9}, {"huracan", 3, 70, 42, 205, 3, 1, -3, .13, .37, 0, false, -1.3}, {"sp3", 3, 70, 42, 210, 3, 1, -3, .15, .30, .1, false, -1}, {"gt3r", 0, 90, 190, 950, 6, .8, -9, .8, .5, .3, false, 1}}; for (const SpeakerSet& S : All) if (Id == S.Id) return S; return All[0];
	}
	SpeakerTune SpeakerTune::For(const SpeakerSet& S, bool bInside, double Open, double K)
	{
		const double Air = std::max(Open, S.Airy), Out = bInside ? 0 : K; SpeakerTune T; T.Floor = 10 * std::pow(S.Floor / 10, K); T.Sub = K * (S.Sub - (bInside ? 2 * Air : 0)); T.Body = K * S.BodyGain; T.Top = K * S.Top; T.Room = K * S.Room * (bInside ? 1 - .5 * Air : .15); T.Drive = K * S.Drive; T.Door = 20000 * std::pow(420 * std::pow(13., Air) / 20000, Out); T.Across = Out * .5; T.Near = bInside ? K * .9 : 0; T.Late = bInside ? K * .0006 : 0; T.Level = std::pow(10, K * S.Trim / 20) * Mix(1, .38 + .37 * Air, Out); return T;
	}

	static void HighPass(Biquad& B, double Hz, double Rate) { const double W = 2 * Pi * Clamp(Hz, 5, Rate * .49) / Rate, C = std::cos(W), A = std::sin(W) / (2 * std::pow(10, -3. / 20)), N = 1 / (1 + A); B.B0 = B.B2 = (1 + C) / 2 * N; B.B1 = -(1 + C) * N; B.A1 = -2 * C * N; B.A2 = (1 - A) * N; }
	static void Smoothest(Biquad& B, double Hz, double Rate) { const double W = 2 * Pi * Clamp(Hz, 20, Rate * .45) / Rate, C = std::cos(W), A = std::sin(W) / (2 * std::pow(10, -3. / 20)), N = 1 / (1 + A); B.B1 = (1 - C) * N; B.B0 = B.B2 = B.B1 / 2; B.A1 = -2 * C * N; B.A2 = (1 - A) * N; }
	CarSpeakers::CarSpeakers(double Rate) : Hz(Rate)
	{
		// The first bounces inside a car: a handful within 25 thousandths of a second, softer and duller each time, different for each ear.
		static constexpr double Of[2][6][2] = {{{2.3, .7}, {4.1, -.5}, {6.7, .42}, {9.8, .3}, {13.9, -.24}, {19.5, .17}}, {{2.9, .66}, {4.8, .48}, {7.4, -.4}, {11.2, .3}, {15.1, .22}, {22.3, -.15}}};
		for (size_t E = 0; E < 2; E++) for (size_t I = 0; I < 6; I++) { const double Ms = Of[E][I][0], W = Hz * (.00005 + Ms * .000012), V = W * W / 2, K = (std::sqrt(1 + 4 * V) - 1) / (2 * V), Slow = (1 - K) / K; Bounces[E][I] = {std::max(1., Ms / 1000 * Hz - 2 * Slow), Of[E][I][1], K}; } // two small low passes blur a bounce as much as the browser's bell does; they hold it up a little, so it is read that much sooner
	}
	void CarSpeakers::Set(const SpeakersNow& To) { const std::lock_guard<std::mutex> L(Door); Now = To; const SpeakerSet& S = SpeakersOf(To.Id); Want = SpeakerTune::For(S, To.bInside, Clamp(To.Open, 0, 1), Clamp(To.Strength, 0, 1)); DeepHz = S.Deep; BodyHz = S.BodyHz; BodySharp = S.BodySharp; NearSide = S.bRight ? 1 : 0; bChanged = true; }
	double CarSpeakers::Shape(double X) const { const double P = Clamp(X / Full * .5 + .5, 0, 1) * double(Curve.size() - 2); const auto K = size_t(P); return Mix(double(Curve[K]), double(Curve[K + 1]), P - double(K)); }
	void CarSpeakers::Tune(bool bAtOnce)
	{
		const double K = bAtOnce ? 1 : .12; double Moved = 0; const auto To = [&Moved, K](double& V, double W) { Moved += std::abs(W - V) / (1 + std::abs(W)); V += (W - V) * K; }; To(Is.Floor, Want.Floor); To(Is.Sub, Want.Sub); To(Is.Body, Want.Body); To(Is.Top, Want.Top); To(Is.Room, Want.Room); To(Is.Drive, Want.Drive); To(Is.Door, Want.Door); To(Is.Across, Want.Across); To(Is.Near, Want.Near); To(Is.Late, Want.Late); To(Is.Level, Want.Level); To(Deep, DeepHz); const CabinTone& T = Now.Tone; const double Goal[4] = {T.Sub, T.Bass, T.Mids, T.Treble}; for (int I = 0; I < 4; I++) To(Eq[I], Goal[I]); To(Pan, Clamp(T.Balance, -1, 1)); To(Loud, 1 + T.SpeedLoud * std::min(1., Now.Speed / 70)); if (Moved < 1e-4) bChanged = false;
		for (Ear& E : Ears)
		{
			const auto Keep = [](Biquad& B, const auto& How) { const Biquad Was = B; How(B); B.X1 = Was.X1; B.X2 = Was.X2; B.Y1 = Was.Y1; B.Y2 = Was.Y2; }; Keep(E.Floor, [this](Biquad& B) { HighPass(B, Is.Floor, Hz); }); Keep(E.Sub, [this](Biquad& B) { B.Set({Tilt::Peak, Deep, Is.Sub, .8}, Hz); }); Keep(E.Body, [this](Biquad& B) { B.Set({Tilt::Peak, BodyHz, Is.Body, BodySharp}, Hz); }); Keep(E.Top, [this](Biquad& B) { B.Set({Tilt::High, 4200, Is.Top, .7}, Hz); }); Keep(E.Door, [this](Biquad& B) { Smoothest(B, Is.Door, Hz); });
			Keep(E.Tones[0], [this](Biquad& B) { B.Set({Tilt::Peak, 45, Eq[0], .9}, Hz); }); Keep(E.Tones[1], [this](Biquad& B) { B.Set({Tilt::Low, 150, Eq[1], .7}, Hz); }); Keep(E.Tones[2], [this](Biquad& B) { B.Set({Tilt::Peak, 900, Eq[2], .6}, Hz); }); Keep(E.Tones[3], [this](Biquad& B) { B.Set({Tilt::High, 4500, Eq[3], .7}, Hz); });
		}
		if (Curve.empty() || std::abs(CurveOf - Is.Drive) > .002) { CurveOf = Is.Drive; Curve.resize(2050); const double D = CurveOf, G = 1 + D * 3; for (size_t I = 0; I < Curve.size(); I++) { const double X = (double(I) / 2048 * 2 - 1) * Full; Curve[I] = float(D < .01 ? X : std::tanh(X * G + D * .12) / G - std::tanh(D * .12) / G); } }
		bIdle = !bChanged && Want.Room == 0 && Want.Sub == 0 && Want.Top == 0 && Want.Drive == 0 && T.Sub == 0 && T.Bass == 0 && T.Mids == 0 && T.Treble == 0 && T.Balance == 0; // nothing to do: at strength 0 the music comes through untouched
	}
	void CarSpeakers::Run(float* S, int Frames)
	{
		const std::lock_guard<std::mutex> L(Door); for (int From = 0; From < Frames; From += 128)
		{
			if (bChanged || bFirst) Tune(bFirst); bFirst = false; const int To = std::min(Frames, From + 128); if (bIdle) { for (int I = From * 2; I < To * 2; I++) S[I] = float(double(S[I]) * Loud); continue; }
			double Own[2], Other = Is.Across; for (int E = 0; E < 2; E++) Own[E] = std::pow(10, (E == NearSide ? Is.Near : -Is.Near) / 40) * (1 - Is.Across); const double Late = Is.Late * Hz, A = (Pan <= 0 ? Pan + 1 : Pan) * Pi / 2, Pl = std::cos(A), Pr = std::sin(A); constexpr size_t M = 4095; const bool bStrains = CurveOf >= .01; const double Out = Is.Level;
			for (int I = From; I < To; I++)
			{
				double V[2]; for (size_t E = 0; E < 2; E++) { Ear& Q = Ears[E]; const double X = Q.Top.Next(Q.Body.Next(Q.Sub.Next(Q.Floor.Next(double(S[size_t(I) * 2 + E]))))); Q.Line[At & M] = float(bStrains ? Shape(X) : X); const double P = double(At) + 4096 - (int(E) == NearSide ? 0 : Late); const auto K = size_t(P); V[E] = Mix(double(Q.Line[K & M]), double(Q.Line[(K + 1) & M]), P - double(K)); if (int(E) == NearSide || Late < 1e-6) V[E] = double(Q.Line[At & M]); }
				const double J[2] = {V[0] * Own[0] + V[1] * Other, V[1] * Own[1] + V[0] * Other}; double Y[2]; for (size_t E = 0; E < 2; E++) { Ear& Q = Ears[E]; double B = 0; for (size_t N = 0; N < 6; N++) { const Bounce& W = Bounces[E][N]; double* Low = Q.Low[N]; const float X = Q.Line[(At + 4096 - size_t(W.Back)) & M]; Low[0] += (double(X) - Low[0]) * W.K; Low[1] += (Low[0] - Low[1]) * W.K; B += Low[1] * W.Gain; } Y[E] = Q.Door.Next(J[E] + B * Is.Room * (Own[E] + Other)) * Out; for (Biquad& T : Q.Tones) Y[E] = T.Next(Y[E]); }
				if (Pan < 0) { Y[0] += Y[1] * Pl; Y[1] *= Pr; } else if (Pan > 0) { Y[1] += Y[0] * Pr; Y[0] *= Pl; } S[I * 2] = float(Y[0] * Loud); S[I * 2 + 1] = float(Y[1] * Loud); At++;
			}
		}
	}
}
