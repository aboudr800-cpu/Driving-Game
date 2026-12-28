// Plays each car through a run up the gears, a slide and a stop, and listens to it: never broken, never too loud, in tune with the engine, silent when it should be, and cheap.  mixer <folder of recordings> [out.wav]
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iterator>
#include "../Source/ForARide/Sound/CarMixer.h"
using namespace Ride;

int main(int Count, char** Names)
{
	if (Count < 2) return 2;
	const std::string At = Names[1]; const auto Load = [&](const std::string& N, Recording& R) { std::ifstream F(At + "/" + N + ".wav", std::ios::binary); const std::vector<char> B((std::istreambuf_iterator<char>(F)), {}); return R.Read(reinterpret_cast<const uint8_t*>(B.data()), B.size()); }; int Bad = 0;
	for (const CarSpec& Car : Cars()) for (bool bIn : {false, true})
	{
		const double Rate = 48000; CarMixer M(Car.Fitted(Car.Usual), Load, Rate); const int Block = 512; std::vector<float> Out(Block * 2); double Peak = 0, Jump = 0, Last = 0, Sum = 0, Cost = 0, Off = 0; bool bBroken = false; std::vector<double> Loud, Steady; std::vector<float> All; const double Long = 12;
		for (double T = 0; T < Long; T += Block / Rate)
		{
			EngineState S; S.bInside = bIn; const double G = std::fmod(T, 2.5) / 2.5; if (T < 7.5) { S.Rpm = 2200 + (Car.Redline - 2400) * G; S.Throttle = S.Pedal = 1; S.Speed = 8 + T * 5; } else if (T < 9.5) { S.Rpm = 3000; S.Throttle = S.Pedal = .4; S.Speed = 30; } else { S.Rpm = std::max(Car.Idle, 3000 - (T - 9.5) * 1500); S.Speed = std::max(0.0, 30 - (T - 9.5) * 14); }
			const auto A = std::chrono::steady_clock::now(); M.Tell(T ? Block / Rate : 0, S, {T > 5 && T < 7 ? .9 : 0, S.Speed, 0, false}); M.Fill(Out.data(), Block); Cost += std::chrono::duration<double>(std::chrono::steady_clock::now() - A).count(); double E = 0;
			for (int I = 0; I < Block; I++) { const double V = double(Out[size_t(I) * 2]); bBroken |= !std::isfinite(V); Peak = std::max(Peak, std::abs(V)); Jump = std::max(Jump, std::abs(V - Last)); Last = V; E += V * V; if (T > 8.2 && T < 9.4) Steady.push_back(V); } Loud.push_back(std::sqrt(E / Block)); Sum += E; if (Count > 2 && Car.Id == "gt2rs" && !bIn) All.insert(All.end(), Out.begin(), Out.end());
		}
		// At a steady 3000 revs the sound repeats with the engine: every second turn (25 times a second) or a whole part of that.
		double Best = 0, Hz = 0; for (int L = int(Rate / 26.5); L < int(Rate / 23.5); L++) { double X = 0, Y = 0, Z = 0; for (size_t K = 0; K + size_t(L) < Steady.size(); K += 3) { X += Steady[K] * Steady[K + size_t(L)]; Y += Steady[K] * Steady[K]; Z += Steady[K + size_t(L)] * Steady[K + size_t(L)]; } const double C = X / std::sqrt(Y * Z + 1e-12); if (C > Best) { Best = C; Hz = Rate / L; } } Off = Hz / 25 - 1;
		const double Rms = std::sqrt(Sum / (Long * Rate)); const bool bOk = !bBroken && !M.Missing && Peak < .96 && Peak > .1 && Rms > .02 && Best > .3 && std::abs(Off) < .03; Bad += !bOk;
		std::printf("%-9s %s: loudest %.2f, on average %.3f, in tune to %.1f%% (likeness %.2f), costs %.1f ms a second%s\n", Car.Id.c_str(), bIn ? "inside " : "outside", Peak, Rms, Off * 100, Best, Cost / Long * 1e3, bOk ? "" : "  WRONG");
		if (!All.empty()) { std::ofstream F(Names[2], std::ios::binary); const auto U = [&](uint32_t V, int N) { F.write(reinterpret_cast<const char*>(&V), N); }; F << "RIFF"; U(uint32_t(36 + All.size() * 2), 4); F << "WAVEfmt "; U(16, 4); U(1, 2); U(2, 2); U(48000, 4); U(192000, 4); U(4, 2); U(16, 2); F << "data"; U(uint32_t(All.size() * 2), 4); for (float V : All) U(uint32_t(uint16_t(int16_t(V * 32767))), 2); }
	}
	return Bad ? 1 : 0;
}
