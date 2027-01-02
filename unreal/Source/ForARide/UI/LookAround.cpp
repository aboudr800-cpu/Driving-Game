#include "UI/LookAround.h"
#include <algorithm>
#include <cmath>

namespace Ride
{
	Push Thumb(double X, double Y, double Dead, double Full, double Bend)
	{
		const double R = std::hypot(X, Y); if (!(R > Dead)) return {}; const double To = std::pow(std::min(1., (R - Dead) / (Full - Dead)), Bend); return {X / R * To, Y / R * To};
	}
	static double Turned(double A) { return std::remainder(A, 360); }
	static double Glide(double Is, double To, double Rate, double Dt) { return Is + (To - Is) * (1 - std::exp(-Rate * Dt)); }

	void Orbit::Step(double Dt, const Hand& H, bool bInside, int Scene, double Speed, bool bFlip)
	{
		Dt = std::clamp(Dt, 0., .1); if (Scene != At || bInside != bWasIn) { const bool bJump = bInside != bWasIn || At < 0; At = Scene; bWasIn = bInside; WantYaw = WantPitch = 0; WantNear = 1; if (bJump) { Yaw = Pitch = 0; Near = 1; } else Yaw = Turned(Yaw); } // the short way home
		if (H.bHome) { WantYaw = WantPitch = 0; WantNear = 1; Yaw = Turned(Yaw); }
		const double Flip = bFlip ? -1 : 1, Turn = (bInside ? 115 : 150) * Speed, Nod = (bInside ? 80 : 85) * Speed, Drag = (bInside ? 1.1 : 2.2) * Speed;
		WantYaw += H.Stick.X * Turn * Dt + H.Dx * Drag; WantPitch += (H.Stick.Y * Nod * Dt + H.Dy * Drag * .7) * Flip; WantNear *= std::exp(-H.Zoom * 1.1 * Dt - H.Notches * .12);
		if (bInside) { WantYaw = std::clamp(WantYaw, -175., 175.); WantPitch = std::clamp(WantPitch, -75., 75.); WantNear = std::clamp(WantNear, .42, 1.25); } else { WantPitch = std::clamp(WantPitch, -60., 88.); WantNear = std::clamp(WantNear, .40, 1.7); }
		Yaw = Glide(Yaw, WantYaw, 13, Dt); Pitch = Glide(Pitch, WantPitch, 13, Dt); Near = Glide(Near, WantNear, 10, Dt); bAny = std::abs(Yaw) + std::abs(Pitch) + std::abs(Near - 1) * 50 > .05 || std::abs(WantYaw) + std::abs(WantPitch) > .05; if (!bAny) { Yaw = Pitch = 0; Near = 1; }
	}
	double Orbit::Clear(const double (&From)[3], const double (&Way)[3], double Far, const double (&Half)[3]) // where the line leaves the box, if the eye would still be in it
	{
		for (int K = 0; K < 3; K++) if (std::abs(From[K] + Way[K] * Far) >= Half[K]) return Far; // outside already
		double Out = 1e9; for (int K = 0; K < 3; K++) if (std::abs(Way[K]) > 1e-9) Out = std::min(Out, ((Way[K] > 0 ? Half[K] : -Half[K]) - From[K]) / Way[K]); return std::max(Far, Out > 1e8 ? Far : Out);
	}

	bool Glance::Step(double Dt, From F, const Push& Stick, bool bMouse, double Dx, double Dy, double Pace, double Speed, bool bFlip)
	{
		Dt = std::clamp(Dt, 0., .1); if (F != Was) { Was = F; Reset(); } const double Flip = bFlip ? -1 : 1; const bool bStick = Stick.X != 0 || Stick.Y != 0; const double Side = F == From::Seat ? 140 : F == From::Hood ? 110 : 1e9;
		if (bMouse) { bSticks = false; Rests = 0; Round += Dx * 2.2 * Speed; Tilt += Dy * 1.6 * Speed * Flip; }
		else if (F != From::Behind) { bSticks = bStick || bSticks; const double K = bStick ? 9 : 6; Round = Glide(Round, Stick.X * Side, K, Dt); Tilt = Glide(Tilt, Stick.Y * 38 * Flip, K, Dt); }
		else if (bStick) { bSticks = true; Rests = 0; Round += Stick.X * 170 * Speed * Dt; Tilt += Stick.Y * 75 * Speed * Flip * Dt; }
		else { Rests += Dt; const double Stays = bSticks ? 1.2 : 0; if (Rests > Stays && (Pace > 2 || !bSticks)) { Round = Turned(Round); const double K = bSticks ? 3.2 : 6; Round = Glide(Round, 0, K, Dt); Tilt = Glide(Tilt, 0, K, Dt); } }
		if (F != From::Behind) Round = std::clamp(Round, -Side, Side); else Round = Turned(Round); Tilt = std::clamp(Tilt, -60., 60.);
		if (!bMouse && !bStick && std::abs(Round) + std::abs(Tilt) < .05) { Round = Tilt = 0; return false; } return true;
	}
}
