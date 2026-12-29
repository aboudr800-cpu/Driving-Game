#include "Sound/VoiceAir.h"
#include <algorithm>
#include <cmath>

namespace Ride
{
	AirPath Carry(double Metres, double Open) { const double K = std::clamp(1 - Metres / VoiceReach, 0., 1.); return {K * K * (3 - 2 * K) / (1 + Metres / 14) * (.7 + 1.1 * Open), (750 + 3100 * K * K) * (.8 + 1.7 * Open)}; }
	VoiceAir::VoiceAir(double Rate) : Hz(Rate) { for (int K : {0, 1}) { Thin[K].LowPass(2900, Rate); Air[K].LowPass(6000, Rate); } Low[0].LowPass(380, Rate); }
	void VoiceAir::Run(const float* Mono, float* Out, int Frames)
	{
		VoiceAt To; { const std::lock_guard<std::mutex> L(Door); To = At; } const AirPath C = To.bNear && !To.bRadio ? Carry(To.Far, To.Open) : AirPath{}; Air[0].LowPass(std::min(C.Top, Hz * .45), Hz); Air[1].LowPass(std::min(C.Top * 1.3, Hz * .45), Hz); if (To.bRadio != bOver) { bOver = To.bRadio; Click = 1; }
		const double Wr = To.bRadio ? 1 : 0, Wn = std::min(1.6, C.Loud * 1.5), Side = std::clamp(To.Right, -1., 1.) * std::clamp(To.Far / 3, 0., 1.), K = 1 - std::exp(-1 / (.015 * Hz));
		for (int I = 0; I < Frames; I++)
		{
			const double X = double(Mono[I]); Radio += (Wr - Radio) * K; Near += (Wn - Near) * K; Pan += (Side - Pan) * K; Click *= std::exp(-1 / (.012 * Hz)); Seed = Seed * 1664525u + 1013904223u; const double Noise = double(Seed >> 8) / 8388608 - 1;
			const double Narrow = Thin[1].Next(Thin[0].Next(X - Low[0].Next(X))), Hot = std::tanh(Narrow * 3.2) * .55, R = Hot * Radio + Noise * Click * .10; const double A = Air[1].Next(Air[0].Next(X)) * Near, Turn = (Pan + 1) * Pi / 4; Out[I * 2] = float(R + A * std::cos(Turn) * 1.41421356); Out[I * 2 + 1] = float(R + A * std::sin(Turn) * 1.41421356);
		}
	}
}
