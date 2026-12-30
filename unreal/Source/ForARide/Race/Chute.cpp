#include "Race/Chute.h"
#include <algorithm>
#include <cmath>

namespace Ride
{
	bool HasChute(const CarSpec& S) { return S.Strip.Warm >= .295; } // what only the big slicks need (Tune/Engine)
	double TailOf(const CarSpec& S) { double T = S.HalfOutline.empty() ? S.Length / 2 : 0; for (const Pair& P : S.HalfOutline) T = std::max(T, P[1]); return T; }
	bool Parachute::Throw(double Speed) { if (Out() || Speed < 11) return false; Now = Is::Thrown; Age = Open = Far = Low = Calm = 0; Heard = 1; return true; }
	void Parachute::Cut() { if (Out() && Now != Is::Falling) { Now = Is::Falling; Calm = 0; } }
	void Parachute::Step(double Dt, const CarPhysics& C, double Ground)
	{
		Pull = {}; const Vec Back = C.Fwd * -1.; Hook = C.Pos + Back * (TailOf(C.S) - C.S.Wheelbase * (C.S.FrontWeight - .5)) + C.Up * (.50 - C.S.CgHeight); const bool bElsewhere = (Hook - Was).Length() > 20; Was = Hook; if (Out() && bElsewhere && Age > 0) { Now = Is::Packed; Open = Far = Low = 0; } /* the car was put somewhere else */ if (!Out()) { Way = Back; return; } Age += Dt; const double V = C.Vel.Length();
		// It streams the way the air goes, and gets there the quicker the faster the car is; a little swing keeps it alive, and its weight draws it down when it is slow.
		Swing += Dt; const Vec Wind = V > 1 ? C.Vel * (-1 / V) : Way; const double Loose = .045 * Open; Vec To = Wind + Vec{std::sin(Swing * 3.1) * Loose, std::sin(Swing * 4.3 + 1) * Loose * .7 - std::min(.9, 26 / std::max(8., V * V)) * (Now == Is::Falling ? 1.5 : 1), std::cos(Swing * 2.6) * Loose}; Way = (Way + (To.Unit() - Way) * std::min(1., Dt * std::max(1.2, V / 7))).Unit();
		switch (Now)
		{
		case Is::Thrown: Far = std::min(1., Far + Dt * (2 + V / 14)); if (Far >= 1) { Now = Is::Filling; Age = 0; } break; // the spring throws the small one, and that draws the bag out
		case Is::Filling: { const double Fast = std::clamp(V / 45, .35, 1.4), T = Age * Fast / .42; Open = T < 1 ? T * T * (1.14 * (3 - 2 * T)) : 1.14 - .14 * std::min(1., (T - 1) * 2.5); if (T > .75 && Heard == 0 && Low == 0) { Heard = 2; Low = 1e-9; } if (T > 1.4) { Now = Is::Full; Low = 0; } break; }
		case Is::Full: Low = 0; Open += (std::clamp(V / 13, .15, 1.) - Open) * std::min(1., Dt * 3); if (V < 5) { Now = Is::Falling; Calm = 0; } break;
		case Is::Falling: Calm += Dt; Open += (.16 - Open) * std::min(1., Dt * 2.6); Low = std::min(1., Low + Dt * .8); if (Calm > 2.2 && V < 14) Far = std::max(0., Far - Dt * .9); else if (Calm > 2.2) Far = std::max(0., Far - Dt * 2); if (Far <= 0) { Now = Is::Packed; Open = 0; Low = 0; } break; // drawn in and packed again
		default: break;
		}
		Breath = Open * (1 + .035 * std::sin(Swing * 17) + .02 * std::sin(Swing * 29 + 2)); const double Least = Ground + .25 + Open * Radius * .92, Is_ = Hook.Y + Way.Y * (Line + Cords) * Far; if (Is_ < Least && Far > .2) { const double Y = std::clamp((Least - Hook.Y) / ((Line + Cords) * Far), -.95, .95), Flat = std::hypot(Way.X, Way.Z), K = Flat > 1e-6 ? std::sqrt(1 - Y * Y) / Flat : 0; if (K > 0) Way = {Way.X * K, Y, Way.Z * K}; } // it rides on the road, never in it
		if (Open > .01 && V > 1) Pull = Way * (.6 * Area * Breath * Breath * V * V);
	}
}
