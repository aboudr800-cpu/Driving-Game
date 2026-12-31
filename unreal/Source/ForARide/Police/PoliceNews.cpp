// What the host tells the other players' computers about the police.
#include <cstring>
#include "Chase.h"

namespace Ride
{
	namespace
	{
		struct Writer { uint8_t* At; void Put(int64_t V, int Bytes) { for (int I = 0; I < Bytes; I++) *At++ = uint8_t(uint64_t(V) >> (8 * I)); } void Num(double V, double Step, int Bytes) { const double Most = std::pow(2., 8 * Bytes - 1) - 1; Put(int64_t(std::isfinite(V) ? Clamp(std::round(V / Step), -Most, Most) : 0), Bytes); } };
		struct Taker { const uint8_t* At; int64_t Get(int Bytes) { uint64_t V = 0; for (int I = 0; I < Bytes; I++) V |= uint64_t(*At++) << (8 * I); return int64_t(V); } double Num(double Step, int Bytes) { int64_t V = Get(Bytes); if (V >> (8 * Bytes - 1)) V -= int64_t(1) << (8 * Bytes); return double(V) * Step; } };
		constexpr double Metres = .003, Speeds = .005, Turns = .001, Steers = .01, Whole15 = 32767; // the smallest steps that are sent: 3 mm (up to 25 km from the middle: the big map is 36 km wide), 5 mm/s, a thousandth and a hundredth of a radian
		constexpr uint8_t Mark = 0xB7;
	}
	// Id 2 bytes; kind 2 bits, job 3, siren 1, player 4 (15 for nobody) in 2 bytes; place 3 x 3; turning 6: the three smaller parts of the quaternion in 15 bits each and which one is left out; speed 3 x 2; steering 1; spin 2.
	void PoliceNow::Pack(uint8_t* To) const
	{
		Writer W{To}; W.Put(Id, 2); W.Put(int(Kind) | int(Job) << 2 | int(bSiren) << 5 | (Of < 0 ? 15 : Of) << 6, 2); for (const double V : {Pos.X, Pos.Y, Pos.Z}) W.Num(V, Metres, 3);
		const Quat U = Rot.Unit(); const std::array<double, 4> Q{U.X, U.Y, U.Z, U.W}; size_t Big = 0; for (size_t I = 1; I < 4; I++) if (std::abs(Q[I]) > std::abs(Q[Big])) Big = I;
		uint64_t Bits = Big; for (size_t I = 0, N = 0; I < 4; I++) if (I != Big) { const double V = Clamp((Q[Big] < 0 ? -Q[I] : Q[I]) * std::sqrt(2.) * .5 + .5, 0, 1); Bits |= uint64_t(std::round(V * Whole15)) << (2 + 15 * N++); }
		W.Put(int64_t(Bits), 6); for (const double V : {Vel.X, Vel.Y, Vel.Z}) W.Num(V, Speeds, 2); W.Num(Steer, Steers, 1); W.Num(Spin, Turns, 2);
	}
	void PoliceNow::Unpack(const uint8_t* From)
	{
		Taker T{From}; Id = int(T.Get(2)); const int F = int(T.Get(2)); Kind = PoliceKind(std::min(F & 3, 2)); Job = PoliceJob(std::min(F >> 2 & 7, 4)); bSiren = F >> 5 & 1; Of = F >> 6 & 15; if (Of >= MostPlayers) Of = -1;
		Pos.X = T.Num(Metres, 3); Pos.Y = T.Num(Metres, 3); Pos.Z = T.Num(Metres, 3); const uint64_t Bits = uint64_t(T.Get(6)); const size_t Big = Bits & 3; std::array<double, 4> Q{}; double Sum = 0; for (size_t I = 0, N = 0; I < 4; I++) if (I != Big) { Q[I] = (double(Bits >> (2 + 15 * N++) & 0x7FFF) / Whole15 - .5) * std::sqrt(2.); Sum += Q[I] * Q[I]; }
		Q[Big] = std::sqrt(std::max(0., 1 - Sum)); Rot = Quat{Q[0], Q[1], Q[2], Q[3]}.Unit(); Vel.X = T.Num(Speeds, 2); Vel.Y = T.Num(Speeds, 2); Vel.Z = T.Num(Speeds, 2); Steer = T.Num(Steers, 1); Spin = T.Num(Turns, 2);
	}
	void PoliceNow::Drift(double Dt) { const double T = Clamp(Dt, 0, .4), A = Spin * T; Rot = Quat::About({0, 1, 0}, A) * Rot; Pos += Quat::About({0, 1, 0}, A / 2).Turn(Vel) * T; Vel = Quat::About({0, 1, 0}, A).Turn(Vel); }

	PoliceNews Chase::Now() const
	{
		PoliceNews N; std::array<int, size_t(MostPlayers)> Nr{}; for (size_t S = 0; S < Seats.size(); S++) { const Wanted& W = Seats[S]; Nr[S] = int(N.Players.size()); if (W.Id >= 0) N.Players.push_back({W.Id, W.State, Clamp(W.Hold / Level->Hold, 0, 1)}); }
		for (const auto& U : Units) { PoliceNow P; P.Id = U->Id & 0xFFFF; P.Kind = U->Kind; P.Job = U->bOut ? PoliceJob::Out : U->Job; P.bSiren = U->bSiren; P.Of = U->Of < 0 ? -1 : Nr[size_t(U->Of)]; P.Pos = U->Car.Pos; P.Vel = U->Car.Vel; P.Rot = U->Car.Rot; P.Steer = U->Car.Steer; P.Spin = U->Car.Ang.Y; N.Units.push_back(P); }
		return N;
	}
	void Chase::Hear(const PoliceNews& News, double Age)
	{
		std::erase_if(Units, [&News](const auto& U) { return std::none_of(News.Units.begin(), News.Units.end(), [&U](const PoliceNow& P) { return P.Id == U->Id && P.Kind == U->Kind; }); }); std::erase_if(Strings, [this](const auto& S) { return std::none_of(Units.begin(), Units.end(), [&S](const auto& U) { return U->Id == S.first; }); });
		for (const PoliceNow& P : News.Units)
		{
			auto At = std::find_if(Units.begin(), Units.end(), [&P](const auto& U) { return U->Id == P.Id; }); if (At == Units.end()) { Units.push_back(std::make_unique<PoliceUnit>(P.Id, P.Kind, PoliceCarOf(P.Kind).Spec, Roads, *Level, Rnd)); At = std::prev(Units.end()); }
			PoliceUnit& U = **At; U.Job = P.Job; U.bOut = P.Job == PoliceJob::Out; U.bSiren = P.bSiren; U.Of = P.Of; Puppet& S = Strings[P.Id]; const double Was = S.Vel.Dot(U.Car.Fwd); S.Take(U.Car, P.Pos, P.Rot, P.Vel, {0, P.Spin, 0}, Age, false); S.Steers = P.Steer;
			// What it does with its engine is guessed from how it moves: that is only heard, and from outside.
			CarPhysics& C = U.Car; const double V = std::max(0., P.Vel.Dot(C.Fwd)), Gains = (V - Was) * 10; int G = 1; while (G < int(C.S.Gears.size()) && Rpm(V / C.S.WheelRadius) * C.Ratio(G) > C.S.Redline * .86) G++; C.Gear = G; C.EngineRpm = Clamp(Rpm(V / C.S.WheelRadius) * C.Ratio(G), C.S.Idle, C.S.Redline); C.Throttle = C.Pedal = U.bOut ? 0 : Clamp(.35 + Gains * .4, .05, 1); for (double& W : S.Spins) W = P.Vel.Dot(C.Fwd) / C.S.WheelRadius;
		}
	}
	void Chase::Follow(double Dt) { Time += Dt; for (const auto& U : Units) Strings[U->Id].Step(U->Car, Dt); }
	// A mark, how many players and cars, then 4 bytes for each player (id, state, held) and the cars.
	void PoliceNews::Pack(std::vector<uint8_t>& To) const
	{
		const size_t P = std::min(Players.size(), size_t(MostPlayers)), U = std::min(Units.size(), size_t(MostUnits + 1)); To.assign(3 + P * 4 + U * PoliceNow::Bytes, 0); To[0] = Mark; To[1] = uint8_t(P); To[2] = uint8_t(U); Writer W{To.data() + 3};
		for (size_t I = 0; I < P; I++) { W.Put(Players[I].Id, 2); W.Put(int(Players[I].State), 1); W.Put(int(std::round(Players[I].Held * 255)), 1); }
		for (size_t I = 0; I < U; I++, W.At += PoliceNow::Bytes) Units[I].Pack(W.At);
	}
	bool PoliceNews::Unpack(std::span<const uint8_t> From)
	{
		if (From.size() < 3 || From[0] != Mark || From[1] > MostPlayers || From[2] > MostUnits + 1 || From.size() != 3 + size_t(From[1]) * 4 + size_t(From[2]) * PoliceNow::Bytes) return false;
		Taker T{From.data() + 3}; for (size_t I = 0; I < From[1]; I++) if (From[3 + I * 4 + 2] > uint8_t(Hunt::Caught)) return false;
		Players.clear(); Units.clear(); for (size_t I = 0; I < From[1]; I++) { HuntNow H; H.Id = int(T.Get(2)); H.State = Hunt(T.Get(1)); H.Held = double(T.Get(1)) / 255; Players.push_back(H); } for (size_t I = 0; I < From[2]; I++, T.At += PoliceNow::Bytes) { PoliceNow P; P.Unpack(T.At); Units.push_back(P); }
		return true;
	}
}
