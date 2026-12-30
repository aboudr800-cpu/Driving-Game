#include "Foot/Doors.h"
#include <cmath>

namespace Ride
{
	static const CarDoors All[] = {
#include "Foot/DoorList.inc"
#include "Foot/PrizeDoors.inc"
	};
	const CarDoors* DoorsOf(std::string_view Car) { Car = Car.substr(0, Car.find('_')); for (const CarDoors& D : All) if (Car == D.Id) return &D; return nullptr; }

	static double Soft(double X) { X = Clamp(X, 0, 1); return X * X * (3 - 2 * X); }
	DoorState Moved(DoorState S, double Dt, double Time, std::vector<DoorSound>* Heard)
	{
		constexpr double Pop = .013, Seal = .035, Claw = .012, H0 = 1. / 240; const double Goal = S.bWant ? 1 : 0; const int N = std::max(1, int(std::ceil(Dt / Time / H0 - 1e-6))); const double H = Dt / Time / N; if (S.At == Goal && S.V == 0 && (!S.bWant || S.T > 1)) { S.T += Dt; return S; }
		const auto Say = [Heard](DoorSound W) { if (Heard) Heard->push_back(W); }; double &At = S.At, &V = S.V, &T = S.T;
		for (int I = 0; I < N; I++)
		{
			const double Was = T, Before = At; T += H; if (S.bWant)
			{
				if (At < Pop && Was == 0) Say(DoorSound::Latch);
				if (At < Pop) { if (T > .1) { V = Pop / .07; At = std::min(Pop, At + V * H); } else V = 0; if (At == Pop) { V = .1; Say(DoorSound::Swing); } continue; } // the seals push it out by a finger's breadth
				const double Left = 1 - At; if (Left > .1) V += (.98 * Soft(.18 + (T - .1) / .5) * std::min(1., .16 + std::pow(Left / .3, .8)) - V) * (1 - std::exp(-H * 8)); else V += (Left * 90 - V * 12.5) * H; // it weighs something, and the strap brakes it well before the end
				At += V * H; if (Before < .985 && At >= .985) Say(DoorSound::Stop); if (std::abs(1 - At) < 2e-4 && std::abs(V) < .004) { At = 1; V = 0; }
			}
			else if (At > 0)
			{
				if (At > Claw) { const double Air = At < .16 ? .55 + .45 * At / .16 : 1, Seal_ = At < Seal ? .72 : 1; V += (-1.32 * Soft(.12 + T / .42) * Air * Seal_ - V) * (1 - std::exp(-H * 9)); if (V > 0 && At > 1.01) V = 0; At += V * H; if (At <= Claw) { Say(DoorSound::Thud); V = -.16; } } // the air in the cabin has to get out: the last bit goes slower
				else { V = -.16; At = std::max(0., At + V * H); if (At == 0) V = 0; } // and the lock pulls it home
			}
			else V = 0;
		}
		return S;
	}

	static Vec Turned(const Vec& P, const Vec& Axis, double Angle) { const double C = std::cos(Angle), S = std::sin(Angle); return P * C + Axis.Cross(P) * S + Axis * (Axis.Dot(P) * (1 - C)); }
	Vec Carried(const DoorLeaf& L, double At, const Vec& P, bool bWay) { const Vec A = L.Axis * (1 / L.Axis.Length()); const double Angle = L.Open * Pi / 180 * At; return bWay ? Turned(P, A, Angle) : Turned(P - L.Hinge, A, Angle) + L.Hinge + L.Slide * At; }
	double StrapAngle(const DoorLeaf& L, double At) { const Vec A = L.StrapAxis * (1 / L.StrapAxis.Length()); const auto Flat = [&A](const Vec& V) { return V - A * A.Dot(V); }; const Vec U = Flat(L.Hole - L.Pin), W = Flat(Carried(L, At, L.Hole) - L.Pin); return std::atan2(U.Cross(W).Dot(A), U.Dot(W)); }

	void Doors::Open(int Side, bool bInside, double Most) { if (!Of) return; One& O = Is[size_t(Side)]; if (O.S.bWant || O.bAsked) return; if (O.S.At > 0) { O.S.bWant = true; O.S.T = 0; return; } O.bAsked = true; O.bInside = bInside; O.bLetGo = false; O.Pull = 0; O.Most = Clamp(Most, .2, 1); Heard.push_back({DoorSound::Handle, Side}); }
	void Doors::Shut(int Side) { One& O = Is[size_t(Side)]; O.bAsked = false; O.bLetGo = true; if (O.S.bWant) { O.S.bWant = false; O.S.T = 0; } }
	void Doors::Step(double Dt, double Speed)
	{
		if (!Of) return;
		std::vector<DoorSound> New; for (int K = 0; K < 2; K++)
		{
			One& O = Is[size_t(K)]; if (Speed > Away && (O.S.bWant || O.bAsked)) Shut(K); // driving off shuts them
			// The handle: a hand draws it in a sixth of a second against its spring, holds it until the door has come free of its lock, and it snaps back.
			if (O.bAsked) { O.Pull = std::min(1., O.Pull + Dt / .17); if (O.Pull >= 1) { O.bAsked = false; O.S.bWant = true; O.S.T = 0; } }
			else if (!O.bLetGo && O.S.At > .05) { O.bLetGo = true; Heard.push_back({DoorSound::Spring, K}); }
			if (O.bLetGo) O.Pull = std::max(0., O.Pull - Dt / .09);
			New.clear(); O.S = Moved(O.S, Dt, Of->Time, &New); for (const DoorSound W : New) Heard.push_back({W, K});
		}
		if (Heard.size() > 16) Heard.erase(Heard.begin(), Heard.begin() + 8);
	}
	double Doors::Pulled(int Side, bool bInside) const { const One& O = Is[size_t(Side)]; return O.bInside == bInside ? Soft(O.Pull) : 0; }

	uint8_t Doors::Pack() const { int N = 0; for (int K = 0; K < 2; K++) { const One& O = Is[size_t(K)]; N |= ((Wanted(K) ? 1 : 0) | (O.bInside ? 2 : 0) | (O.Most > .87 ? 0 : O.Most > .62 ? 4 : 8)) << (4 * K); } return uint8_t(N); }
	void Doors::Unpack(uint8_t N) { for (int K = 0; K < 2; K++) { const int B = N >> (4 * K) & 15; if (B & 1) Open(K, (B & 2) != 0, (B & 12) == 0 ? 1 : (B & 12) == 4 ? .75 : .5); else if (Wanted(K)) Shut(K); } }
}
