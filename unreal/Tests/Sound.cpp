// Plays the drives match_sound.mjs wrote through CarSound: what every voice does goes to one file of plain doubles, the backfires and flutters to another.
#include <fstream>
#include "../Source/ForARide/Sound/CarSound.h"
using namespace Ride;

int main(int Count, char** Names)
{
	if (Count < 4) return 2;
	std::ifstream In(Names[1]); std::ofstream Out(Names[2], std::ios::binary), Shots(Names[3]); Shots.precision(17); int Runs; In >> Runs;
	const auto Put = [&](double X) { Out.write(reinterpret_cast<const char*>(&X), sizeof X); };
	for (int Run = 0; Run < Runs; Run++)
	{
		int Car, Exhaust, Inside, Frames; Mods M; In >> Car >> M.Engine >> Exhaust >> Inside; M.bExhaust = Exhaust;
		CarSound S(Cars()[size_t(Car)].Fitted(M)); In >> S.Taste.Long >> S.Taste.Hard >> Frames; Put(double(S.LoopCount));
		for (int F = 0; F < Frames; F++)
		{
			double Dt; EngineState E; E.bInside = Inside; In >> Dt >> E.Rpm >> E.Throttle >> E.Pedal >> E.Blip >> E.ShiftLeft >> E.Speed >> E.Window; S.Update(Dt, E);
			for (size_t I = 0; I < S.LoopCount; I++) { Put(S.Voices[I].Pitch); Put(S.Voices[I].Gain); Put(S.Voices[I].Filter); }
			for (const Tone& T : S.Blower) { Put(T.Hz); Put(T.Gain); }
			const Voice& Spool = S.Voices[S.SpoolVoice]; const double Flutter = S.Voices[S.FirstFlutter].Gain + S.Voices[S.FirstFlutter + 1].Gain;
			for (const double X : {S.OutsideFilter, S.PipeGain, S.PipeFilter, S.Duck, Spool.Pitch, Spool.Gain, Flutter}) Put(X);
			for (size_t I = S.FirstShot; I < S.SpoolVoice; I++) if (const Voice& V = S.Voices[I]; V.bStart) Shots << Run << ' ' << F << ' ' << *V.Clip << ' ' << V.Delay << ' ' << V.Pitch << ' ' << V.Gain << ' ' << V.Filter << '\n';
		}
	}
}
