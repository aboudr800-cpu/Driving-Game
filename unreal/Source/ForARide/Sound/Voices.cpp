#include "Sound/Voices.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#if defined(_MSC_VER)
#pragma warning(push, 0)
#elif defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wall"
#endif
#include "minimp3.h" // the working part of it is in Radio.cpp
#if defined(_MSC_VER)
#pragma warning(pop)
#elif defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

namespace Ride
{
	bool VoicePack::Read(const std::string& Index, std::vector<uint8_t> Sound)
	{
		Lines.clear(); By.clear(); Mp3 = std::move(Sound); for (size_t P = 0; P < Index.size();)
		{
			size_t E = Index.find('\n', P); if (E == std::string::npos) E = Index.size(); std::string Row = Index.substr(P, E - P); P = E + 1; if (!Row.empty() && Row.back() == '\r') Row.pop_back(); std::array<std::string, 5> F; size_t At = 0; bool bGood = true;
			for (std::string& S : F) { const size_t Q = Row.find(' ', At); if (Q == std::string::npos) { bGood = false; break; } S = Row.substr(At, Q - At); At = Q + 1; } if (!bGood) continue;
			Line L{F[0], F[1], Row.substr(At), size_t(std::strtoull(F[2].c_str(), nullptr, 10)), size_t(std::strtoull(F[3].c_str(), nullptr, 10)), std::strtod(F[4].c_str(), nullptr)}; if (L.Size > Mp3.size() || L.At > Mp3.size() - L.Size || !(L.Long > 0 && L.Long < 60)) continue; By[L.Who + " " + L.What].push_back(int(Lines.size())); Lines.push_back(std::move(L));
		}
		return Any();
	}
	std::shared_ptr<const VoicePack::Clip> VoicePack::Take(int Nr) const
	{
		if (Nr < 0 || size_t(Nr) >= Lines.size()) return nullptr; const Line& L = Lines[size_t(Nr)]; auto C = std::make_shared<Clip>(); auto D = std::make_unique<mp3dec_t>(); mp3dec_init(D.get()); size_t P = L.At; const size_t End = L.At + L.Size; std::array<mp3d_sample_t, MINIMP3_MAX_SAMPLES_PER_FRAME> S;
		while (P < End) { mp3dec_frame_info_t F; const int N = mp3dec_decode_frame(D.get(), Mp3.data() + P, int(End - P), S.data(), &F); if (F.frame_bytes <= 0) break; P += size_t(F.frame_bytes); if (N <= 0) continue; C->Rate = F.hz; for (int I = 0; I < N; I++) C->Data.push_back(float(S[size_t(I * F.channels)]) / 32768.f); }
		if (C->Data.empty()) return nullptr;
		// The mouth follows how loud it is, opens fast and closes a little slower.
		const size_t Step = size_t(C->Rate / 100); double Was = 0, Top = 0; for (size_t I = 0; I < C->Data.size(); I += Step) { double E = 0; const size_t To = std::min(C->Data.size(), I + Step); for (size_t K = I; K < To; K++) E += double(C->Data[K]) * double(C->Data[K]); E = std::sqrt(E / double(To - I)); Was += (E - Was) * (E > Was ? .45 : .22); Top = std::max(Top, Was); C->Open.push_back(float(Was)); }
		for (float& O : C->Open) O = float(std::pow(double(O) / std::max(Top, 1e-6), .7)); return C;
	}

	double VoiceSound::Loud(double Far) { const double D = std::max(.8, Far); return Far > 22 ? 0 : 1.7 / (1 + D * D / 3.2) * std::min(1., (22 - Far) / 6); }
	void VoiceSound::Say(size_t Who, std::shared_ptr<const VoicePack::Clip> What) { if (Who >= Most || !What) return; const std::lock_guard<std::mutex> L(Door); Asks[Who].New = What; Asks[Who].bNew = true; Says[Who] = std::move(What); Heard_[Who] = 0; }
	void VoiceSound::Place(size_t Who, double Far, double Pan) { if (Who >= Most) return; const std::lock_guard<std::mutex> L(Door); Asks[Who].Far = Far; Asks[Who].Pan = std::clamp(Pan, -1., 1.); }
	void VoiceSound::Hush() { const std::lock_guard<std::mutex> L(Door); for (size_t K = 0; K < Most; K++) { Asks[K].New.reset(); Asks[K].bNew = true; Says[K].reset(); Heard_[K] = 0; } }
	bool VoiceSound::Talks(size_t Who) const { if (Who >= Most) return false; const std::lock_guard<std::mutex> L(Door); return Says[Who] != nullptr; }
	double VoiceSound::Mouth(size_t Who) const { if (Who >= Most) return 0; const std::lock_guard<std::mutex> L(Door); if (!Says[Who]) return 0; const auto& O = Says[Who]->Open; const size_t I = size_t(Heard_[Who] * 100); return I < O.size() ? double(O[I]) : 0; }

	void VoiceSound::Add(float* Out, int Frames)
	{
		std::array<Ask, Most> Now; bool bKnown = false; if (Door.try_lock()) // never waits for the game
		{
			bKnown = true; for (size_t K = 0; K < Most; K++) { if (Asks[K].bNew) { On[K].Is.swap(Asks[K].New); On[K].At = 0; Asks[K].bNew = false; } Now[K].Far = Asks[K].Far; Now[K].Pan = Asks[K].Pan; if (Says[K]) { if (On[K].Is == Says[K]) Heard_[K] = On[K].At / Says[K]->Rate; else if (!On[K].Is) Says[K].reset(); } } Door.unlock();
		}
		for (size_t K = 0; K < Most; K++)
		{
			One& V = On[K]; if (!V.Is && V.Rest <= 0) continue; const double Far = Now[K].Far, G = bKnown ? Loud(Far) : 0, Lt = bKnown ? G * std::sqrt(.5 * (1 - .8 * Now[K].Pan)) : V.L, Rt = bKnown ? G * std::sqrt(.5 * (1 + .8 * Now[K].Pan)) : V.R; if (bKnown) V.Dull = std::exp(-2 * 3.14159265 * (14000 / (1 + .16 * Far)) / Hz); // air and people take the bright part first
			const double Step = V.Is ? V.Is->Rate / Hz : 0, Dl = (Lt - V.L) / Frames, Dr = (Rt - V.R) / Frames; const size_t N = V.Is ? V.Is->Data.size() : 0; const size_t T1 = size_t(Hz * .013), T2 = size_t(Hz * .023), T3 = size_t(Hz * .037);
			for (int I = 0; I < Frames; I++)
			{
				double X = 0; if (V.Is) { const size_t A = size_t(V.At); if (A >= N) { V.Is.reset(); V.Rest = int(Hz * .08); } else { const double T = V.At - double(A); const auto S = [&](long long Q) { return Q < 0 || size_t(Q) >= N ? 0. : double(V.Is->Data[size_t(Q)]); }; const long long B = (long long)A; const double P0 = S(B - 1), P1 = S(B), P2 = S(B + 1), P3 = S(B + 2); X = P1 + .5 * T * (P2 - P0 + T * (2 * P0 - 5 * P1 + 4 * P2 - P3 + T * (3 * (P1 - P2) + P3 - P0))); V.At += Step; } } else if (V.Rest > 0) V.Rest--;
				V.Is1 = X + (V.Is1 - X) * V.Dull; const size_t M = V.Room.size(); V.Room[V.In] = float(V.Is1); const auto Back = [&](size_t D) { return double(V.Room[(V.In + M - std::min(D, M - 1)) % M]); }; const double A1 = Back(T1), A2 = Back(T2), A3 = Back(T3); V.In = (V.In + 1) % M; V.L += Dl; V.R += Dr; // the table, the wall, the ceiling: a little of the room
				const double Mid = V.Is1 * .92, Wide = .5 * (V.L + V.R); Out[I * 2] += float(V.L * Mid + Wide * (.20 * A1 + .10 * A3)); Out[I * 2 + 1] += float(V.R * Mid + Wide * (.16 * A2 + .10 * A3));
			}
		}
	}
}
