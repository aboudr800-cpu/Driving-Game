#include "Wire.h"
#include <cstring>

namespace Ride
{
	namespace
	{
		constexpr double Kmh = .005, Turns = .001, Metres = .002; constexpr size_t Piece = 1150; const std::string Letters = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
		void Way(Packer& P, const Quat& Q) { const Quat U = Q.Unit(); for (const double V : {U.X, U.Y, U.Z, U.W}) P.Num(V, 1 / 32767., 2); }
	}
	void Packer::Exact(double V) { uint64_t N; std::memcpy(&N, &V, 8); Whole(N, 8); }
	void Packer::Num(double V, double Step, int Bytes) { const double Most = std::pow(2., 8 * Bytes - 1) - 1; Whole(uint64_t(int64_t(std::isfinite(V) ? Clamp(std::round(V / Step), -Most, Most) : 0)), Bytes); }
	void Packer::Text(const std::string& T, size_t Most) { const size_t N = std::min(T.size(), Most); Whole(N, 2); B.insert(B.end(), T.begin(), T.begin() + ptrdiff_t(N)); }
	uint64_t Reader::Whole(int Bytes) { if (At + size_t(Bytes) > B.size()) { bGood = false; At = B.size(); return 0; } uint64_t V = 0; for (int I = 0; I < Bytes; I++) V |= uint64_t(B[At++]) << (8 * I); return V; }
	double Reader::Exact() { const uint64_t N = Whole(8); double V; std::memcpy(&V, &N, 8); if (!std::isfinite(V)) { bGood = false; return 0; } return V; }
	double Reader::Num(double Step, int Bytes) { int64_t V = int64_t(Whole(Bytes)); if (V >> (8 * Bytes - 1) & 1) V -= int64_t(1) << (8 * Bytes); return double(V) * Step; }
	std::string Reader::Text(size_t Most) { const size_t N = size_t(Whole(2)); if (N > Most || At + N > B.size()) { bGood = false; return {}; } std::string T(B.begin() + ptrdiff_t(At), B.begin() + ptrdiff_t(At + N)); At += N; return T; }

	CarNow CarNow::Of(const CarPhysics& C)
	{
		CarNow N; N.Pos = C.Pos; N.Vel = C.Vel; N.Ang = C.Ang; N.Rot = C.Rot; N.Steer = C.Facing; N.Rpm = C.EngineRpm; N.Throttle = C.Throttle; N.Pedal = C.Pedal; N.Blip = C.Blip; N.Gear = C.Gear; N.bAir = C.GroundedWheels == 0; for (size_t I = 0; I < 4; I++) { N.Drop[I] = C.Wheels[I].Drop; N.bOff |= C.Wheels[I].bGrounded && !C.Wheels[I].bPaved; }
		for (size_t A = 0; A < 2; A++) { const WheelState &L = C.Wheels[A * 2], &R = C.Wheels[A * 2 + 1]; N.Omega[A] = (L.Omega + R.Omega) / 2; N.Slide[A] = std::max(L.Slide, R.Slide); } return N;
	}
	std::vector<uint8_t> CarNow::Pack() const
	{
		Packer P(Mail::Car); P.Exact(T); P.Whole(Trip, 1); P.Whole(Jump, 1); P.Whole(Doors, 1); for (const double V : {Pos.X, Pos.Y, Pos.Z}) P.Num(V, Metres, 4); Way(P, Rot); for (const double V : {Vel.X, Vel.Y, Vel.Z}) P.Num(V, Kmh, 2); for (const double V : {Ang.X, Ang.Y, Ang.Z}) P.Num(V, Turns, 2);
		P.Num(Steer, .0001, 2); P.Whole(uint64_t(Clamp(Rpm, 0, 32000) * 2), 2); for (const double V : {Throttle, Pedal, Blip}) P.Part(V); P.Whole(uint64_t(std::clamp(Gear + 1, 0, 15)), 1); P.Whole(uint64_t(int(bBrake) | bLights << 1 | bAir << 2 | bOff << 3 | bTalks << 4 | bHorn << 5 | bRaces << 6 | bChute << 7), 1); for (const double V : Drop) P.Num(V, 1 / 500., 1); for (const double V : Omega) P.Num(V, 1 / 60., 2); for (const double V : Slide) P.Part(V); P.Part(Window); P.Whole(Lamps, 1); return P.B;
	}
	void Follow(CarPhysics& C, Puppet& P, const CarNow& N)
	{
		C.EngineRpm = N.Rpm; C.Throttle = N.Throttle; C.Pedal = N.Pedal; C.Blip = N.Blip; C.ShiftLeft = N.Gear != C.Gear ? .12 : 0; C.Gear = N.Gear; C.GroundedWheels = N.bAir ? 0 : 4; C.SlideSound = std::max(N.Slide[0], N.Slide[1]) * (N.bOff ? .2 : 1); P.Steers = N.Steer; for (size_t K = 0; K < 4; K++) { P.Drops[K] = N.Drop[K]; P.Spins[K] = N.Omega[K / 2]; WheelState& W = C.Wheels[K]; W.Slide = N.Slide[K / 2]; W.bGrounded = !N.bAir; W.bPaved = !N.bOff; }
	}
	std::optional<CarNow> CarNow::Read(std::span<const uint8_t> From)
	{
		Reader R(From); CarNow N; N.T = R.Exact(); N.Trip = uint8_t(R.Whole(1)); N.Jump = uint8_t(R.Whole(1)); N.Doors = uint8_t(R.Whole(1)); for (double* V : {&N.Pos.X, &N.Pos.Y, &N.Pos.Z}) *V = R.Num(Metres, 4); for (double* V : {&N.Rot.X, &N.Rot.Y, &N.Rot.Z, &N.Rot.W}) *V = R.Num(1 / 32767., 2); for (double* V : {&N.Vel.X, &N.Vel.Y, &N.Vel.Z}) *V = R.Num(Kmh, 2); for (double* V : {&N.Ang.X, &N.Ang.Y, &N.Ang.Z}) *V = R.Num(Turns, 2);
		N.Steer = R.Num(.0001, 2); N.Rpm = double(R.Whole(2)) / 2; for (double* V : {&N.Throttle, &N.Pedal, &N.Blip}) *V = R.Part(); N.Gear = int(R.Whole(1)) - 1; const auto F = R.Whole(1); N.bBrake = F & 1; N.bLights = F & 2; N.bAir = F & 4; N.bOff = F & 8; N.bTalks = F & 16; N.bHorn = F & 32; N.bRaces = F & 64; N.bChute = F & 128; for (double& V : N.Drop) V = R.Num(1 / 500., 1); for (double& V : N.Omega) V = R.Num(1 / 60., 2); for (double& V : N.Slide) V = R.Part(); N.Window = R.Part(); N.Lamps = uint8_t(R.Whole(1));
		const double L = N.Rot.X * N.Rot.X + N.Rot.Y * N.Rot.Y + N.Rot.Z * N.Rot.Z + N.Rot.W * N.Rot.W; if (!R.Done() || std::abs(N.Pos.X) > 1e5 || std::abs(N.Pos.Y) > 1e4 || std::abs(N.Pos.Z) > 1e5 || L < .9 || L > 1.1 || N.Gear > 12) return std::nullopt; N.Rot = N.Rot.Unit(); return N;
	}

	// 19 bytes a vehicle, and 16 more for one that was knocked off its lane or is turning into another road.
	std::vector<std::vector<uint8_t>> PackRoad(const std::vector<Told>& List, double T, uint8_t Trip)
	{
		std::vector<std::vector<uint8_t>> Out; const auto Begin = [&] { Packer P(Mail::Road); P.Exact(T); P.Whole(Trip, 1); return P; }; Packer P = Begin(); bool bAny = false;
		for (const Told& C : List)
		{
			if (P.B.size() + 35 > Piece) { Out.push_back(std::move(P.B)); P = Begin(); } bAny = true; P.Whole(uint64_t(C.Id), 2); P.Whole(uint64_t(C.Kind | (C.Off ? 32 : 0) | (C.Off && C.Off->T < 0 ? 64 : 0) | (C.Side > 0 ? 128 : 0)), 1); P.Whole(uint64_t(C.Lane | (C.Signal + 1) << 2 | C.bHazard << 4 | C.bHonk << 5 | C.bBrake << 6), 1); P.Whole(uint64_t(Traffic::PaintNr(C.Paint) | Traffic::LoadNr(C.Load) << 4), 1);
			P.Num(C.S, .005, 4); P.Num(C.Lat, .001, 2); P.Whole(uint64_t(Clamp(C.V, 0, 130) * 500), 2); P.Num(C.Acc, 1 / 12., 1); P.Whole(uint64_t(std::lround(Clamp((C.Move + .25) * 200, 0, 250))), 1); P.Num(C.From, .001, 2); P.Num(C.Slip, 1 / 250., 1);
			if (C.Off) { P.Num(C.X, .005, 3); P.Num(C.Z, .005, 3); P.Num(std::remainder(C.Yaw, 2 * Pi), .0001, 2); P.Num(C.Off->Vx, 1 / 300., 2); P.Num(C.Off->Vz, 1 / 300., 2); P.Num(C.Off->W, 1 / 2000., 2); P.Whole(0, 2); }
		}
		if (bAny) Out.push_back(std::move(P.B)); return Out;
	}
	std::optional<RoadNews> ReadRoad(std::span<const uint8_t> From)
	{
		Reader R(From); RoadNews N; N.T = R.Exact(); N.Trip = uint8_t(R.Whole(1)); if (!R.bGood) return std::nullopt; while (R.At < From.size())
		{
			Told C; C.Id = int(R.Whole(2)); const int A = int(R.Whole(1)), B = int(R.Whole(1)), P = int(R.Whole(1)); C.Kind = A & 31; C.Side = A & 128 ? 1 : -1; C.Lane = B & 3; C.Signal = (B >> 2 & 3) - 1; C.bHazard = B & 16; C.bHonk = B & 32; C.bBrake = B & 64; C.Paint = Traffic::PaintAt(P & 15); C.Load = Traffic::LoadAt(P >> 4);
			C.S = R.Num(.005, 4); C.Lat = R.Num(.001, 2); C.V = double(R.Whole(2)) / 500; C.Acc = R.Num(1 / 12., 1); C.Move = double(R.Whole(1)) / 200 - .25; C.From = R.Num(.001, 2); C.Slip = R.Num(1 / 250., 1);
			if (A & 32) { C.X = R.Num(.005, 3); C.Z = R.Num(.005, 3); C.Yaw = R.Num(.0001, 2); Knocked K; K.Vx = R.Num(1 / 300., 2); K.Vz = R.Num(1 / 300., 2); K.W = R.Num(1 / 2000., 2); K.T = A & 64 ? -1 : 0; R.Whole(2); C.Off = K; }
			if (!R.bGood) break; if (C.Kind < int(Traffic::All().size()) && std::abs(C.Lat) < 20 && std::abs(C.S) < 1e7) N.List.push_back(C);
		}
		return N;
	}

	std::string NewCode(uint32_t Luck) { std::string S; for (int I = 0; I < 6; I++, Luck >>= 5) S += Letters[Luck & 31]; return S; }
	std::string CleanCode(const std::string& Typed) { std::string S; for (char C : Typed) { if (C >= 'a' && C <= 'z') C = char(C - 32); if (Letters.find(C) != std::string::npos && S.size() < 6) S += C; } return S; }
	std::string CleanName(const std::string& Typed)
	{
		std::string S; size_t N = 0; for (size_t I = 0; I < Typed.size() && N < 18;) { const unsigned char C = static_cast<unsigned char>(Typed[I]); const size_t L = C < 0x80 ? 1 : C >> 5 == 6 ? 2 : C >> 4 == 14 ? 3 : C >> 3 == 30 ? 4 : 0; if (!L || I + L > Typed.size()) { I++; continue; } if (C >= 32 && C != 127 && !(C == ' ' && (S.empty() || S.back() == ' '))) { S += Typed.substr(I, L); N++; } I += L; } while (!S.empty() && S.back() == ' ') S.pop_back(); return S;
	}
}
