#include "Radio.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#if defined(_MSC_VER)
#pragma warning(push, 0)
#pragma warning(disable : 4244 4245 4267 4365 4456 4457 4458 4459 4701 4703 4706 4996)
#elif defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wall"
#pragma GCC diagnostic ignored "-Wextra"
#pragma GCC diagnostic ignored "-Wshadow"
#endif
#define MINIMP3_IMPLEMENTATION
#include "minimp3.h" // by lieff, public domain (CC0)
#if defined(_MSC_VER)
#pragma warning(pop)
#elif defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

namespace Ride
{
	// ---- out of a car
	CarStereo::CarStereo(double Rate) : Hz(Rate), Line(size_t(1) << 17, 0.f) { Floor.LowPass(42, Hz); Boom.Set({Tilt::Peak, 88, 7, 1.3}, Hz); Box.Set({Tilt::Peak, 420, -3.5, 1.1}, Hz); Ring.Set({Tilt::Peak, 1150, 4, 1.4}, Hz); Tune(); }
	void CarStereo::Set(const StereoAt& To) { Goal = To; }
	void CarStereo::Tune()
	{
		const double Open = Clamp(Goal.Open, 0, 1), K = .35; DoorNow += (260 + 260 * Open - DoorNow) * K; TopNow += (1500 + 6500 * Open - TopNow) * K; AirNow += (std::max(700., 15000 * std::exp(-Goal.Far / 45)) * (1 - .82 * Goal.Shut) - AirNow) * K; // a car whose windows are shut keeps the highs of the street out as well
		const auto Keep = [](Biquad& B, double F, double Rate) { const Biquad Was = B; B.LowPass(F, Rate); B.X1 = Was.X1; B.X2 = Was.X2; B.Y1 = Was.Y1; B.Y2 = Was.Y2; }; Keep(Door, DoorNow, Hz); Keep(Top, TopNow, Hz); Keep(Air, AirNow, Hz);
	}
	// A head 17.5 cm wide: the far ear hears it up to .66 thousandths of a second later, and without most of its highs; from behind both lose some.
	CarStereo::Way CarStereo::HeadFor(double Right, double Ahead)
	{
		const double L = std::max(1., std::hypot(Right, Ahead)), S = Right / L, F = Ahead / L, A = std::asin(Clamp(S, -1, 1)); Way W; W.Late = .0875 / 343 * (A + std::sin(A)); const double Behind = Clamp(-F, 0, 1);
		for (int E = 0; E < 2; E++) { const double To = E ? S : -S; W.High[E] = Clamp(.80 + .42 * To, .12, 1.2) * (1 - .34 * Behind) * (To < 0 ? 1 + .45 * To : 1); W.Gain[E] = 1 + .24 * To; } return W; // To: 1 for an ear that points at it
	}
	float CarStereo::Taken(double Back) const // so many samples ago, between them as smooth as it needs to be for a pitch that bends
	{
		const double P = double(At) - Back; const auto I = int64_t(std::floor(P)); const float F = float(P - double(I)); const size_t M = Line.size() - 1; const float A = Line[size_t(I - 1) & M], B = Line[size_t(I) & M], C = Line[size_t(I + 1) & M], D = Line[size_t(I + 2) & M]; const float C1 = .5f * (C - A), C2 = A - 2.5f * B + 2 * C - .5f * D, C3 = .5f * (D - A) + 1.5f * (B - C); return ((C3 * F + C2) * F + C1) * F + B;
	}
	void CarStereo::Add(const float* Mono, int Frames, float* Out)
	{
		const double Open = Clamp(Goal.Open, 0, 1), N = Clamp(1 - Goal.Far / Reach, 0, 1), Want = std::pow(Clamp(Goal.Loud, 0, 1.5), 1.4) * 1.5 * N * N / (1 + Goal.Far / 11) * (1 - .45 * Goal.Shut), GlassTo = (.07 + .93 * Open) * (.45 + .55 * Goal.Side), AroundTo = .10 + .38 * Clamp(Goal.Far / 60, 0, 1), LateTo = Clamp(Goal.Far / 343, 0, .9) * Hz; const Way W = HeadFor(Goal.Right, Goal.Ahead); if (Late < 0 || std::abs(LateTo - Late) > .06 * Hz) Late = LateTo;
		const double Slow = 1 - std::exp(-1 / (.05 * Hz)), Slower = 1 - std::exp(-1 / (.07 * Hz)), LowK = 1 - std::exp(-2 * Pi * 1100 / Hz), DullK = 1 - std::exp(-2 * Pi * 2100 / Hz); static constexpr double Taps[5][3] = {{.009, .5, .35}, {.017, .42, -.7}, {.029, .34, .8}, {.043, .27, -.45}, {.061, .2, .6}};
		for (int I = 0; I < Frames; I++)
		{
			if (Since++ % 256 == 0) Tune(); Loud += (Want - Loud) * Slow; Glass += (GlassTo - Glass) * Slow; Around += (AroundTo - Around) * Slow; Late += (LateTo - Late) * Slower;
			const double X0 = double(Mono[I]), X = Box.Next(Boom.Next(X0 - Floor.Next(X0))); Hp += (X - Hp) * (1 - std::exp(-2 * Pi * 230 / 48000.)); const double Y = Air.Next(Door.Next(X) + Top.Next(Ring.Next(X - Hp)) * Glass); Line[At & (Line.size() - 1)] = float(Y);
			for (int E = 0; E < 2; E++) { Lag[E] += ((E ? -W.Late : W.Late) / 2 * Hz - Lag[E]) * Slow; High[E] += (W.High[E] - High[E]) * Slow; Vol[E] += (W.Gain[E] - Vol[E]) * Slow; const double V = double(Taken(Late + Lag[E] + .0005 * Hz + 3)); Lp[E] += (V - Lp[E]) * LowK; Out[I * 2 + E] += float((Lp[E] + (V - Lp[E]) * High[E]) * Vol[E] * Loud); }
			double B[2]{}; for (const auto& T : Taps) { const double V = double(Taken(Late + T[0] * Hz + 3)) * T[1], P = (T[2] + 1) * Pi / 4; B[0] += V * std::cos(P); B[1] += V * std::sin(P); } Dull += ((B[0] + B[1]) * .5 - Dull) * DullK; const double Side = (B[1] - B[0]) * .5; for (int E = 0; E < 2; E++) Out[I * 2 + E] += float((Dull + (E ? Side : -Side) * .5) * Around * Loud); At++;
		}
	}

	// ---- on its way: 4 bits for each sample, as telephones once did
	static constexpr int Steps[89] = {7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767};
	static int Go(int& Was, int& Step, int N) { const int S = Steps[Step]; int D = S >> 3; if (N & 1) D += S >> 2; if (N & 2) D += S >> 1; if (N & 4) D += S; Was = std::clamp(Was + (N & 8 ? -D : D), -32768, 32767); static constexpr int By[8] = {-1, -1, -1, -1, 2, 4, 6, 8}; Step = std::clamp(Step + By[N & 7], 0, 88); return Was; }
	void SongSender::Take(const float* Mono, int Many) { if (Wait.size() > size_t(SongPiece::Rate / 2)) Wait.clear(); Wait.insert(Wait.end(), Mono, Mono + Many); }
	bool SongSender::Next(std::vector<uint8_t>& Out)
	{
		if (Wait.size() < size_t(SongPiece::Many)) return false; Out.clear(); Out.reserve(size_t(SongPiece::Bytes)); Out.push_back(uint8_t(Nr)); Out.push_back(uint8_t(Nr >> 8)); Nr++; Out.push_back(uint8_t(Was)); Out.push_back(uint8_t(Was >> 8)); Out.push_back(uint8_t(Step)); int Held = 0;
		for (int I = 0; I < SongPiece::Many; I++) { const int V = int(std::lround(std::clamp(double(Wait[size_t(I)]), -1., 1.) * 32767)); int D = V - Was, N = 0, S = Steps[Step]; if (D < 0) { N = 8; D = -D; } if (D >= S) { N |= 4; D -= S; } if (D >= S >> 1) { N |= 2; D -= S >> 1; } if (D >= S >> 2) N |= 1; Go(Was, Step, N); if (I & 1) Out.push_back(uint8_t(Held | N << 4)); else Held = N; }
		Wait.erase(Wait.begin(), Wait.begin() + SongPiece::Many); return true;
	}
	void SongLine::Hear(std::span<const uint8_t> P)
	{
		if (P.size() != size_t(SongPiece::Bytes) || P[4] > 88) return; const auto Nr = uint16_t(P[0] | P[1] << 8); int Was = int16_t(uint16_t(P[2] | P[3] << 8)), Step = P[4]; Kept K; K.Nr = Nr; for (int I = 0; I < SongPiece::Many; I++) K.S[size_t(I)] = int16_t(Go(Was, Step, P[size_t(5 + I / 2)] >> (I & 1 ? 4 : 0) & 15));
		const std::lock_guard<std::mutex> L(Door); if (bRuns && int16_t(uint16_t(Nr - Want)) < 0 && int16_t(uint16_t(Nr - Want)) > -200) return; auto At_ = Wait.end(); while (At_ != Wait.begin() && int16_t(uint16_t(std::prev(At_)->Nr - Nr)) >= 0) { --At_; if (At_->Nr == Nr) return; } Wait.insert(At_, K); if (Wait.size() > 40) { Wait.erase(Wait.begin(), Wait.end() - 8); bRuns = false; }
	}
	void SongLine::Give(float* Mono, int Many, double Rate)
	{
		const std::lock_guard<std::mutex> L(Door); if (!bRuns && Wait.size() >= 7) { bRuns = true; Want = Wait.front().Nr; Holes = 0; Out.clear(); At = 0; } if (!bRuns) { std::fill(Mono, Mono + Many, 0.f); return; } // seven pieces in hand, .14 s: enough for a line that hesitates
		const double Go_ = SongPiece::Rate / Rate * (Wait.size() > 12 ? 1.01 : Wait.size() < 4 ? .992 : 1); // the other sound card runs a little faster or slower than this one
		while (double(Out.size()) < At + Many * Go_ + 2)
		{
			if (!Wait.empty() && Wait.front().Nr == Want) { Last = Wait.front().S; Wait.pop_front(); Holes = 0; Fade = 1; } else { if (++Holes > 12) { bRuns = false; std::fill(Mono, Mono + Many, 0.f); Wait.clear(); return; } Fade *= .55; } Want++; for (const int16_t V : Last) Out.push_back(float(double(V) / 32768 * Fade));
		}
		for (int I = 0; I < Many; I++) { const auto K = size_t(At); Mono[I] = float(Mix(double(Out[K]), double(Out[K + 1]), At - double(K))); At += Go_; } const auto Gone = size_t(At); Out.erase(Out.begin(), Out.begin() + ptrdiff_t(Gone)); At -= double(Gone);
	}

	// ---- one's own
	struct Radio::Reader { std::vector<uint8_t> B; size_t At = 0; mp3dec_t D; int Rate = 44100; };
	Radio::Radio(double Rate) : Cabin(Rate), R(std::make_unique<Reader>()), Hz(Rate), Street(Rate) { mp3dec_init(&R->D); Deep.LowPass(150, Rate); } Radio::~Radio() = default;
	Song SongFrom(const std::string& File)
	{
		std::string N = File.substr(0, File.rfind('.')); Song S; S.File = File; if (const size_t D = N.find(" - "); D != std::string::npos) { S.Artist = N.substr(0, D); S.Title = N.substr(D + 3); return S; } bool bNew = true; for (char& C : N) { if (C == '-' || C == '_') C = ' '; if (bNew && C >= 'a' && C <= 'z') C = char(C - 32); bNew = C == ' '; } S.Title = N; return S;
	}
	bool Radio::Load(std::vector<uint8_t> Mp3)
	{
		auto N = std::make_unique<Reader>(); mp3dec_init(&N->D); N->B = std::move(Mp3); if (N->B.size() > 10 && !std::memcmp(N->B.data(), "ID3", 3)) N->At = 10 + (size_t(N->B[6] & 127) << 21 | size_t(N->B[7] & 127) << 14 | size_t(N->B[8] & 127) << 7 | size_t(N->B[9] & 127)); // past the cover
		// Where each piece of it begins, so that one can jump about in it, and how long it is.
		std::vector<uint32_t> F; double Many = 0; int Each = 1152, Rate = 0; { size_t P = N->At; while (P + 4 < N->B.size() && F.size() < 200000) { mp3dec_frame_info_t I; const int K = mp3dec_decode_frame(&N->D, N->B.data() + P, int(std::min<size_t>(N->B.size() - P, 1 << 16)), nullptr, &I); if (I.frame_bytes <= 0) break; if (K > 0) { F.push_back(uint32_t(P)); Many += K; Each = K; Rate = I.hz; } P += size_t(I.frame_bytes); } mp3dec_init(&N->D); }
		const Tags Says = ReadTags(N->B); std::vector<uint8_t> Pic(N->B.begin() + ptrdiff_t(Says.PicAt), N->B.begin() + ptrdiff_t(Says.PicAt + Says.PicSize));
		const std::lock_guard<std::mutex> L(Door); Is = Says; Art = std::move(Pic); bTagged = true; R = std::move(N); Frames_ = std::move(F); PerFrame = Each; Long = Rate ? Many / Rate : 0; Pcm.clear(); At = 0; bEnded = false; Played = 0; return Decode();
	}
	void Radio::Seek(double To) { const std::lock_guard<std::mutex> L(Door); if (Frames_.empty()) return; const auto K = size_t(Clamp(To * R->Rate / PerFrame, 0, double(Frames_.size() - 1))); R->At = Frames_[K]; mp3dec_init(&R->D); Pcm.clear(); At = 0; bEnded = false; Played = double(K) * PerFrame / R->Rate; Decode(); }
	bool Radio::Decode()
	{
		if (Pcm.size() > 60000) { const size_t Gone = size_t(At) * 2; Pcm.erase(Pcm.begin(), Pcm.begin() + ptrdiff_t(std::min(Gone, Pcm.size()))); At -= double(Gone / 2); }
		mp3d_sample_t S[MINIMP3_MAX_SAMPLES_PER_FRAME]; while (R->At < R->B.size()) { mp3dec_frame_info_t F; const int N = mp3dec_decode_frame(&R->D, R->B.data() + R->At, int(std::min<size_t>(R->B.size() - R->At, 1 << 16)), S, &F); if (F.frame_bytes <= 0) break; R->At += size_t(F.frame_bytes); if (N <= 0) continue; R->Rate = F.hz; for (int I = 0; I < N; I++) for (int C = 0; C < 2; C++) Pcm.push_back(float(S[I * F.channels + (F.channels > 1 ? C : 0)]) / 32768.f); return true; }
		R->At = R->B.size(); return false;
	}
	void Radio::Set(bool bInside, const StereoAt& Out, double Slider_) { const std::lock_guard<std::mutex> L(Door); InGoal = bInside ? 1 : 0; Slide = Slider_; StereoAt O = Out; O.Loud = bOn ? Volume.load() : 0; Street.Set(O); }
	void Radio::Add(float* Out, int Frames)
	{
		const std::lock_guard<std::mutex> L(Door); if (R->B.empty() || (!bOn && Vol < 1e-4)) return; Mono.assign(size_t(Frames), 0.f); Inner.assign(size_t(Frames) * 2, 0.f); const double Go_ = R->Rate / Hz, K = 1 - std::exp(-1 / (.03 * Hz)), Kin = 1 - std::exp(-1 / (.25 * Hz)), Want = bOn ? std::pow(Clamp(Volume, 0, 1.5), 1.6) * .85 * Slide : 0, LowK = 1 - std::exp(-2 * Pi * 9000 / Hz);
		for (int I = 0; I < Frames; I++)
		{
			while (size_t(At) + 1 >= Pcm.size() / 2) if (!Decode()) { bEnded = true; goto Done; } const auto P = size_t(At); const double F = At - double(P), Lf = Mix(double(Pcm[P * 2]), double(Pcm[P * 2 + 2 < Pcm.size() ? P * 2 + 2 : P * 2]), F), Rt = Mix(double(Pcm[P * 2 + 1]), double(Pcm[P * 2 + 3 < Pcm.size() ? P * 2 + 3 : P * 2 + 1]), F); At += Go_; Vol += (Want - Vol) * K; In += (InGoal - In) * Kin;
			Inner[size_t(I) * 2] = float(Lf * Vol); Inner[size_t(I) * 2 + 1] = float(Rt * Vol); const double M = (Lf + Rt) * .5; { const double D = std::abs(Deep.Next(M)); LowNow += (D - LowNow) * (D > LowNow ? .01 : .0004); } Mono[size_t(I)] = float(M * (1 - In)); if (bSends && bOn) { SendLow += (M - SendLow) * LowK; Send += SongPiece::Rate / Hz; if (Send >= 1) { Send -= 1; Small.push_back(float(SendLow)); } }
		}
	Done:
		if (In > .001) { Cabin.Run(Inner.data(), Frames); for (int I = 0; I < Frames * 2; I++) Out[I] += float(double(Inner[size_t(I)]) * In); }
		Low = bOn ? Clamp(LowNow * 3.2, 0, 1) : 0; if (!bEnded) Played = Played + Frames / Hz; if (!Small.empty()) { Sends.Take(Small.data(), int(Small.size())); Small.clear(); } if (In < .999 && Street.Heard()) Street.Add(Mono.data(), Frames, Out);
	}

	std::shared_ptr<Radios::Other> Radios::Of(uint64_t Who) { const std::lock_guard<std::mutex> L(Door); for (const auto& [Id, O] : All) if (Id == Who) return O; All.push_back({Who, std::make_shared<Other>(Hz)}); return All.back().second; }
	void Radios::Forget(uint64_t Who) { const std::lock_guard<std::mutex> L(Door); std::erase_if(All, [Who](const auto& O) { return O.first == Who; }); }
	void Radios::Add(float* Out, int Frames)
	{
		Mine.Add(Out, Frames); std::vector<std::shared_ptr<Other>> Now; { const std::lock_guard<std::mutex> L(Door); for (const auto& [Id, O] : All) Now.push_back(O); } Mono.resize(size_t(Frames));
		for (const auto& O : Now) { double To = 0; { const std::lock_guard<std::mutex> L(O->Door); To = O->In; if (O->bNew) { O->bNew = false; O->Car.Set(O->At); } } O->Line.Give(Mono.data(), Frames, Hz); for (int I = 0; I < Frames; I++) { const double D = std::abs(O->Deep.Next(double(Mono[size_t(I)]))); O->LowNow += (D - O->LowNow) * (D > O->LowNow ? .01 : .0004); } O->Low = Clamp(O->LowNow * 3.2, 0, 1); if (O->Car.Heard()) O->Car.Add(Mono.data(), Frames, Out); if (To > 0 || O->WasIn > 1e-4) for (int I = 0; I < Frames; I++) { O->WasIn += (To - O->WasIn) * .0005; const float V = float(double(Mono[size_t(I)]) * O->WasIn); Out[I * 2] += V; Out[I * 2 + 1] += V; } }
	}
}
