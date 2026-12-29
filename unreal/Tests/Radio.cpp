// Music out of a car that goes by, on its way to a friend, and out of a file; outside Unreal.
//   g++ -std=c++20 -O2 -Iunreal/Source/ForARide unreal/Tests/Radio.cpp unreal/Source/ForARide/Sound/{Radio,CarMixer,CarSound}.cpp unreal/Source/ForARide/Driving/{CarSpec,RideMath}.cpp -o radio && ./radio some.mp3 [out.wav]
#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include "Sound/Radio.h"
using namespace Ride;
static int Wrong = 0, Checks = 0; static void Must(bool B, const char* What, double V = 0) { Checks++; if (!B) { Wrong++; std::printf("  WRONG %s: %g\n", What, V); } }
static constexpr double Hz = 48000; using Ears = std::vector<float>;
static double Rms(const Ears& X, int C, double A, double B) { double S = 0; int N = 0; for (auto I = size_t(A * Hz); I < size_t(B * Hz); I++, N++) S += double(X[I * 2 + size_t(C)]) * double(X[I * 2 + size_t(C)]); return std::sqrt(S / N); }
static double Pitch(const Ears& X, int C, double A, double B) { double First = -1, Last = 0; int N = -1; for (auto I = size_t(A * Hz) + 1; I < size_t(B * Hz); I++) { const float P = X[(I - 1) * 2 + size_t(C)], Q = X[I * 2 + size_t(C)]; if (P <= 0 && Q > 0) { const double T = double(I) - 1 + double(-P / (Q - P)); if (First < 0) First = T; Last = T; N++; } } return N * Hz / (Last - First); }
static double Alike(const Ears& X, double A, double B) { double S = 0, P = 0, Q = 0; for (auto I = size_t(A * Hz); I < size_t(B * Hz); I++) { const double L = X[I * 2], R = X[I * 2 + 1]; S += L * R; P += L * L; Q += R * R; } return S / std::sqrt(P * Q); }
template <class F> static Ears Pass(F&& Source, double Open, double Seconds = 9) // a car comes from ahead at 18 m/s and goes by 3.6 m to the right
{
	CarStereo S(Hz); Ears Out(size_t(Seconds * Hz) * 2); std::vector<float> M(800); size_t I = 0; for (; (I + 1) * 800 <= size_t(Seconds * Hz); I++) { const double T = double(I) / 60, Z = (T - Seconds / 2) * 18, D = std::hypot(3.6, Z); S.Set({3.6, -Z, D, Open, 3.6 / D, .6, 0}); Source(M.data(), 800); S.Add(M.data(), 800, Out.data() + I * 1600); } return Out;
}
int main(int C, char** V)
{
	double Ph = 0; const auto Tone = [&Ph](double F) { return [&Ph, F](float* M, int N) { for (int I = 0; I < N; I++) { M[I] = float(.3 * std::sin(Ph)); Ph += 2 * Pi * F / Hz; } }; }; { const Ears X = Pass(Tone(200), 1); const double A = Pitch(X, 1, 2, 3), B = Pitch(X, 1, 6, 7); std::printf("200 Hz comes as %.1f and leaves as %.1f\n", A, B); Must(std::abs(A - 200 * 343 / (343 - 17.8)) < 1 && std::abs(B - 200 * 343 / (343 + 17.8)) < 1, "the pitch bends", A); }
	{ const Ears H = Pass(Tone(3000), 1), L = Pass(Tone(100), 1), Sh = Pass(Tone(3000), 0); const double Hi = 20 * std::log10(Rms(H, 1, 4.4, 4.7) / Rms(H, 0, 4.4, 4.7)), Lo = 20 * std::log10(Rms(L, 1, 4.4, 4.7) / Rms(L, 0, 4.4, 4.7)), Win = 20 * std::log10(Rms(H, 1, 4.4, 4.7) / Rms(Sh, 1, 4.4, 4.7)); std::printf("beside: right ear %.1f dB more of the highs, %.1f dB of the bass; windows keep %.0f dB of the highs in\n", Hi, Lo, Win); Must(Hi > 6 && Lo > 1 && Lo < 7, "which side", Hi); Must(Win > 12, "windows", Win); Must(Rms(H, 1, 4.3, 4.7) > 12 * Rms(H, 1, .2, .6), "loud when near"); }
	{ CarStereo S(Hz); S.Set({0, 5, 200, 1, 1, 1, 0}); std::vector<float> M(4800, .5f); Ears O(9600); for (int K = 0; K < 20; K++) S.Add(M.data(), 4800, O.data()); std::fill(O.begin(), O.end(), 0.f); S.Add(M.data(), 4800, O.data()); Must(Rms(O, 0, 0, .1) < 1e-5, "nothing from 200 m"); }
	// Over a line that loses 6 of 100 pieces and mixes them up, between two sound cards that do not run alike.
	{
		SongSender S; SongLine L; uint32_t Seed = 4; const auto Luck = [&Seed] { Seed = Seed * 1664525u + 1013904223u; return Seed / 4294967296.; }; struct Bag { double At; std::vector<uint8_t> B; }; std::vector<Bag> Way; std::vector<float> M(400), O(800), Got; double T = 0, P = 0; int Bytes = 0, Late = 0; for (int K = 0; K < 60 * 30; K++, T += 1 / 60.) { for (float& X : M) { X = float(.4 * std::sin(P) + .2 * std::sin(P * 3.1)); P += 2 * Pi * 330 / 24012; } S.Take(M.data(), 400); std::vector<uint8_t> B; while (S.Next(B)) { Bytes += int(B.size()); if (Luck() > .06) Way.push_back({T + .04 + Luck() * .05, B}); } for (size_t I = 0; I < Way.size();) if (Way[I].At <= T) { L.Hear(Way[I].B); Way.erase(Way.begin() + ptrdiff_t(I)); } else I++; L.Give(O.data(), 800, Hz); if (T > 2) { if (!L.Plays()) Late++; Got.insert(Got.end(), O.begin(), O.end()); } }
		double E = 0; for (float X : Got) E += double(X) * X; E = std::sqrt(E / double(Got.size())); std::printf("on its way: %.1f kB/s, silent %d of 1680 pictures, loudness %.3f of %.3f\n", Bytes / 30000., Late, E, std::sqrt(.08 + .02)); Must(!Late && std::abs(E - .316) < .03, "arrives whole", E); for (int K = 0; K < 20000; K++) { std::vector<uint8_t> X(K % 3 ? size_t(SongPiece::Bytes) : size_t(Luck() * 300)); for (uint8_t& b : X) b = uint8_t(Luck() * 256); L.Hear(X); if (K % 7 == 0) L.Give(O.data(), 800, Hz); }
	}
	if (C > 1)
	{
		std::ifstream F(V[1], std::ios::binary); std::vector<uint8_t> B((std::istreambuf_iterator<char>(F)), {}); Radio R(Hz); Must(R.Load(B), "an mp3"); R.bOn = true; R.bSends = true; Ears O(1600), Whole; int Pieces = 0; const auto From = std::chrono::steady_clock::now(); for (int K = 0; K < 60 * 20; K++) { R.Set(K < 600, {3, 2, 3.6, .3, 1, 0, 0}, 1); std::fill(O.begin(), O.end(), 0.f); R.Add(O.data(), 800); Whole.insert(Whole.end(), O.begin(), O.end()); std::vector<uint8_t> P; while (R.Piece(P)) Pieces++; } const double Ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - From).count() / 20;
		std::printf("a song: in the car %.3f, ears alike %.2f; beside it %.3f, alike %.2f; %d pieces in 20 s; %.1f ms of work a second\n", Rms(Whole, 0, 5, 9), Alike(Whole, 5, 9), Rms(Whole, 1, 15, 19), Alike(Whole, 15, 19), Pieces, Ms); Must(Rms(Whole, 0, 5, 9) > .02 && Rms(Whole, 1, 15, 19) > .01 && std::abs(Pieces - 1000) < 5, "plays", Pieces); Must(Ms < 40, "is quick", Ms);
		if (C > 2) { Radio Q(Hz); Q.Load(B); std::vector<float> St(size_t(Hz * 50) * 2), M; Q.bOn = true; Q.Volume = 1; for (int K = 0; K < 3000; K++) { Q.Set(true, {}, 1.2); Q.Add(St.data() + K * 1600, 800); } for (size_t I = size_t(Hz * 40); I < St.size() / 2; I++) M.push_back((St[I * 2] + St[I * 2 + 1]) / 2); size_t At = 0; const Ears X = Pass([&](float* O2, int N) { for (int I = 0; I < N; I++) O2[I] = M[At++]; }, 1); std::ofstream W(V[2], std::ios::binary); const auto Put = [&W](uint32_t N, int By) { for (int I = 0; I < By; I++) W.put(char(N >> (8 * I))); }; const auto Bytes = uint32_t(X.size() * 2); W << "RIFF"; Put(36 + Bytes, 4); W << "WAVEfmt "; Put(16, 4); Put(1, 2); Put(2, 2); Put(48000, 4); Put(192000, 4); Put(4, 2); Put(16, 2); W << "data"; Put(Bytes, 4); double Pk = 0; for (float S : X) { Pk = std::max(Pk, std::abs(double(S))); Put(uint32_t(uint16_t(int16_t(std::clamp(double(S), -1., 1.) * 32767))), 2); } std::printf("written, peak %.2f, ears alike %.2f\n", Pk, Alike(X, 1, 3)); }
	}
	Must(SongFrom("we-drove-all-night.mp3").Title == "We Drove All Night" && SongFrom("Joth - Funked Up.mp3").Artist == "Joth", "names"); std::printf("%d checks, %d wrong\n", Checks, Wrong); return Wrong ? 1 : 0;
}
