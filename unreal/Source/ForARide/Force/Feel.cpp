#include "Force/Feel.h"
#include <cmath>
#include <cstring>

namespace Ride
{
	static constexpr double Reach = .039, Degree = Pi / 180; // Reach: metres; side force times this is what the front tyres can twist the steering with at most
	static double Rolled(double V) { return .15 / std::max(V, 13.0); } // seconds until a tyre has answered most of a turn of the wheel: it has to roll a little first. The driving model's own figure

	WheelBase BaseOf(const std::string& DeviceName, const std::string& Id)
	{
		std::string N = DeviceName; for (char& C : N) C = char(std::tolower(uint8_t(C))); const auto Has = [&](const char* W) { return N.find(W) != std::string::npos; };
		// The older Simagic bases do not tell which they are; the middle one is assumed, and the slider says how strong it really is.
		if (Has("simagic") || Has("alpha") || Id.rfind("3670:", 0) == 0 || Id.rfind("0483:0522", 0) == 0) return Has("evo") ? Has("sport") ? WheelBase{"Simagic Alpha EVO Sport", 9, BaseKind::Direct} : Has("pro") ? WheelBase{"Simagic Alpha EVO Pro", 18, BaseKind::Direct} : WheelBase{"Simagic Alpha EVO", 12, BaseKind::Direct} : Has("ultimate") ? WheelBase{"Simagic Alpha Ultimate", 23, BaseKind::Direct} : Has("mini") ? WheelBase{"Simagic Alpha Mini", 10, BaseKind::Direct} : WheelBase{"Simagic Alpha", 15, BaseKind::Direct};
		if (Has("moza")) return {DeviceName, Has("r21") ? 21.0 : Has("r16") ? 16.0 : Has("r12") ? 12.0 : Has("r5") ? 5.5 : Has("r3") ? 3.9 : 9.0, BaseKind::Direct};
		if (Has("simucube")) return {DeviceName, Has("ultimate") ? 32.0 : Has("sport") ? 17.0 : 25.0, BaseKind::Direct};
		if (Has("csl dd") || Has("gt dd") || Has("dd pro")) return {DeviceName, 8, BaseKind::Direct};
		if (Has("podium") || Has("clubsport dd")) return {DeviceName, 20, BaseKind::Direct};
		if (Has("asetek") || Has("cammus") || Has("vrs") || Has("direct")) return {DeviceName, 12, BaseKind::Direct};
		if (Has("g pro") || Has("pro racing")) return {DeviceName, 11, BaseKind::Direct};
		if (Has("t818") || Has("t598")) return {DeviceName, Has("t598") ? 5.0 : 10.0, BaseKind::Direct};
		if (Has("t300") || Has("t500") || Has("ts-") || Has("tx ") || Has("t-gt") || Has("t248") || Has("fanatec") || Has("clubsport") || Has("csl")) return {DeviceName, Has("t248") ? 3.5 : Has("clubsport") ? 8.0 : 4.5, BaseKind::Belt};
		return {DeviceName.empty() ? "Steering wheel" : DeviceName, Has("t150") || Has("tmx") || Has("t128") ? 2.0 : 2.3, BaseKind::Gears}; // Logitech G29, G920, G923 and the like
	}
	WheelTaste TasteFor(const WheelBase& B)
	{
		WheelTaste T; T.Most = B.Most; T.Nm = std::max(.5, B.Kind == BaseKind::Direct ? std::min(B.Most, 8 * std::min(1.0, B.Most / 12)) : B.Most); // a small motor needs all it has, a strong one some room above
		switch (B.Kind)
		{
		case BaseKind::Direct: T.Least = 0; T.Smooth = .05; T.Damp = .15; T.Rub = .1; T.Engine = .15; break; // its motor turns the rim itself: no push to get going, nothing to hide
		case BaseKind::Belt: T.Least = .03; T.Smooth = .08; T.Damp = .08; T.Rub = .03; T.Engine = .1; T.Road = 1.15; break;
		case BaseKind::Gears: T.Least = .08; T.Smooth = .12; T.Damp = .04; T.Rub = 0; T.Engine = 0; T.Road = 1.3; T.Slip = 1.2; T.Park = .6; break; // it brings friction of its own, and engine hum only rattles the gears
		}
		return T;
	}

	Beat Feel::Step(const CarPhysics& C, const WheelTaste& T, double RimAngle, double Dt)
	{
		Beat B; const CarSpec& S = C.S; const double V = C.Vel.Length(), Moving = Clamp(V / 4, 0, 1); double On = 0, Loose = 0, Side = 0;
		// The front tyres twist the steering back towards the way they are going. The harder a corner, the heavier; braking puts weight on them and makes it heavier still; and as they begin to slide the twist fades, so the wheel goes light
		// just before the front lets go. Wings press the tyres down more and more with speed: most of that is taken out again, or a fast car would always be at the limit of the motor.
		const double Rest = S.Mass * Gravity * S.FrontWeight, Still = Rest + .75 * S.Downforce * V * V * S.FrontWeight, Scale = T.Nm * T.Align * Moving * (1 - .15 * Clamp((V - 22) / 40, 0, 1)) / Still / Reach;
		B.Twist = float(C.Column * Scale); B.Firm = float(std::max(0.0, C.ColumnFirm) * Scale * S.SteerLock / std::max(1.0, T.Turns / 2 * Degree));
		double Slide = 0, Slip = 0; for (const WheelState& W : C.Wheels) if (W.bFront && W.bGrounded) { On += .5; const double K = Clamp((std::abs(W.Skid) - 1.05) * 1.2, 0, 1); if (K > Slide) { Slide = K; Slip = std::abs(W.SideSlip) * V; } if (!W.bPaved) { Loose += .5; Side += Sign(W.X); } }
		// One front wheel going over a bump turns the rim a little, and both together shake it.
		const WheelState &L = C.Wheels[C.Wheels[0].X < 0 ? 0 : 1], &R = C.Wheels[C.Wheels[0].X < 0 ? 1 : 0]; const double Hits = Clamp((L.Jolt - R.Jolt) * .5, -1, 1) * .55; B.Bump = float(T.Nm * T.Road * (Hits * Clamp(V / 6, 0, 1) + Side * .07 * Clamp(V / 12, 0, 1)));
		// Blows: a crash twists the steering when it is the front of the car that is hit, a knock on the tail hardly reaches it; a gear going in; and the front coming down after a jump.
		double Blow = 0; const bool bNow = C.ShiftLeft > 0; if (bNow && !bShifting && !bNew) Blow += .12; bShifting = bNow;
		if (C.Hit > 1 && C.Hit != WasHit && !bNew) { const double To = C.Right.X * (C.Vel.X - WasVx) + C.Right.Z * (C.Vel.Z - WasVz); Blow += (To < 0 ? -1 : 1) * std::min(1.6, C.Hit / 6) * Clamp(.6 + .5 * C.HitAt, .2, 1); }
		if (On > 0) { if (Aloft > .12 && !bNew) Blow += std::min(.9, Aloft) * (L.Load > R.Load ? 1 : -1); Aloft = 0; } else Aloft += Dt;
		WasHit = C.Hit; WasVx = C.Vel.X; WasVz = C.Vel.Z; B.Blow = float(Blow * T.Nm * T.Kick);
		const double Rim_ = Clamp(RimAngle, -T.Turns / 2, T.Turns / 2) * Degree; if (bNew) Lagged = Rim_; Lagged += (Rim_ - Lagged) * (1 - std::exp(-Dt / Rolled(V))); B.Lagged = float(Lagged); bNew = false;
		B.V = float(V); B.Load = float(Clamp(C.FrontLoad / std::max(1.0, Rest), 0, 2)); B.Slide = float(Slide * On); B.Slip = float(Slip); B.Rev = float(C.EngineRpm / 60); B.Gas = float(C.Throttle); B.Loose = float(Loose); B.Lean = float(Side); B.bAntiLock = C.bAntiLock; B.bLimiter = C.Limiter > 0; B.Grip = float(Clamp(C.Slickness(), .3, 1)); return B;
	}
	RimWants Feel::Wants(const CarPhysics& C, const WheelTaste& T) const { RimWants O; O.Limit = std::min(T.Nm, T.Most); O.Damp = T.Damp; O.Rub = T.Rub; O.Smooth = T.Smooth; O.Low = T.Least * 3; O.Spring = T.Spring; O.Lock = T.Turns < T.Span ? T.Turns / 2 : 0; O.End = T.Span / 2; O.V = C.Vel.Length(); return O; }

	void WheelPlayer::Fresh() { const double Lag = Hand.Lag; *this = WheelPlayer(); Hand.Lag = Lag; }
	void WheelPlayer::Calm() { Hand.Calm(); Stick = Shove = 0; Thud.X = Thud.V = 0; Struck = Got; }
	double WheelPlayer::Chance() { Seed ^= Seed << 13; Seed ^= Seed >> 17; Seed ^= Seed << 5; return double(Seed) / 4294967296.0; }

	void WheelPlayer::Hear(const Beat* Beats, size_t N, const RimWants& Wants, const WheelTaste& NewTaste, double Now)
	{
		if (Heard >= 0) { const double G = std::min(.05, Now - Heard); Gap = std::max(G, Gap + (G - Gap) * .04); if (Now - Heard > .15) Hand.Hitch(); } Heard = Now; O = Wants; Taste = NewTaste;
		for (size_t I = 0; I < N; I++) { Q[Got++ % Many] = Beats[I]; End += StepTime; } Count = size_t(std::min<uint64_t>(Got, Many)); if (End - Head > .1) { Head = End - Wait(); Struck = std::max(Struck, Got - std::min<uint64_t>(Got, uint64_t(Wait() / StepTime) + 1)); }
		if (N && !bAny) { bAny = true; Lagged = Beats[N - 1].Lagged; }
	}

	// The grain of a road, a place along it for every moment, so that it comes quicker the faster one drives. Waves far too quick for a rim fade away.
	double WheelPlayer::Grain(double Metres, double Speed, const std::array<double, 3>& Waves) const
	{
		double Sum = 0, Part = 1; for (const double L : Waves) { const double X = Metres / L, F = std::floor(X), U = X - F; const auto H = [&](double I) { uint32_t A = uint32_t(int64_t(I)) * 0x9E3779B9u + uint32_t(L * 1e4) * 0x85EBCA6Bu; A ^= A >> 15; A *= 0xC2B2AE35u; A ^= A >> 13; return double(A) / 2147483648.0 - 1; }; const double Hz = Speed / L / 2, Fade = 1 / (1 + std::pow(Hz / 70, 4)); Sum += Part * Fade * Mix(H(F), H(F + 1), U * U * (3 - 2 * U)); Part *= .7; }
		return Sum;
	}

	// All that is quicker than the car's own steps, in newton metres.
	double WheelPlayer::Texture(double Dt, const Beat& B)
	{
		const double V = B.V, Nm = Taste.Nm, On = Clamp(B.Load, 0, 1.4); Way += V * Dt; if (Way > 1e6) Way = 0;
		// Asphalt is a fine grain that grows with speed; soft ground is coarse and strong.
		static constexpr std::array<double, 3> Hard = {.9, .31, .13}, Soft = {1.7, .6, .23}; double Out = 0;
		Out += Nm * Taste.Road * std::min(1.0, On) * ((1 - B.Loose) * .013 * Clamp(V / 30, 0, 1.3) * Grain(Way, V, Hard) + B.Loose * .075 * Clamp(V / 9, 0, 1) * Grain(Way, V, Soft));
		// Tyres that scrub sideways hold, slip and catch again, faster and rougher the faster they slide.
		Wind += (Chance() * 2 - 1 - Wind) * std::min(1.0, Dt * 40); Phase = std::fmod(Phase + Dt * Clamp(9 + 4.5 * B.Slip, 9, 34) * (1 + .35 * Wind), 1.0); const double Saw = Phase < .72 ? Phase / .72 * 2 - 1 : 1 - (Phase - .72) / .28 * 2; Out += Nm * Taste.Slip * B.Slide * Clamp(V / 8, 0, 1) * std::min(1.0, On) * (.062 * Saw + .05 * Wind);
		// The anti-lock's valves: short knocks, some 15 a second.
		if (B.bAntiLock) { Valve = std::fmod(Valve + Dt * 15, 1.0); Out += Nm * Taste.Slip * .075 * (Valve < .3 ? std::sin(Valve / .3 * Pi) : -.35 * std::sin((Valve - .3) / .7 * Pi)); } else Valve = 0;
		// The engine: felt at idle, under load and at the limiter, drowned by the road at speed.
		if (Taste.Engine > 0 && B.Rev > 0) { Turn = std::fmod(Turn + Dt * std::min(55.0, double(B.Rev) * 1.5), 1.0); const double Cut = B.bLimiter ? .09 * (std::fmod(Head * 11, 1.0) < .5 ? 1 : .2) : 0; Out += Nm * Taste.Engine * std::sin(Turn * 2 * Pi) * (.022 + .05 * Clamp(B.Rev / 120, 0, 1) * B.Gas + Cut) * (1 - .6 * Clamp(V / 60, 0, 1)); }
		return Out;
	}

	double WheelPlayer::Update(double Dt, double Now, double Angle, double Speed)
	{
		if (!bAny) return 0;
		const double Quiet = Now - Heard; if (Quiet > .4) { Calm(); Pull = Fine = Ahead = 0; bAny = false; return 0; } // nothing may go on pushing for a game that has stopped
		// The steps come in bunches, one for each picture. They are played one after the other, as they would have come, and the clock runs a little faster or slower to keep just enough in hand.
		Head = std::min(End, Head + Dt * (1 + Clamp((End - Head - Wait()) * 25, -.3, .3))); const double X = std::max(0.0, double(Count) - 1 - (End - Head) / StepTime); const size_t I = std::min(size_t(X), Count - 1), J = std::min(I + 1, Count - 1); const double U = X - double(I); const uint64_t First = Got - Count;
		const Beat &A = Q[(First + I) % Many], &Z = Q[(First + J) % Many]; Beat B = U < .5 ? A : Z; const auto Lerp = [U](float From, float To) { return float(Mix(From, To, std::min(1.0, U))); }; B.Twist = Lerp(A.Twist, Z.Twist); B.Bump = Lerp(A.Bump, Z.Bump); B.Firm = Lerp(A.Firm, Z.Firm); B.Lagged = Lerp(A.Lagged, Z.Lagged); B.V = Lerp(A.V, Z.V); B.Load = Lerp(A.Load, Z.Load); B.Slide = Lerp(A.Slide, Z.Slide); B.Slip = Lerp(A.Slip, Z.Slip);
		for (Struck = std::max(Struck, First); Struck < First + J + 1; Struck++) if (const double By = Q[Struck % Many].Blow; By != 0) { Shove += By * .5; Thud.Strike(By * .55); }
		const double Left = Clamp(1 - (Quiet - .07) / .13, 0, 1), V = B.V;
		// What was played is a picture old, but the rim has moved since. The tyres would have answered that by now, as stiffly as they pull at this moment; so that part comes at once. This is what makes the wheel feel joined to the road.
		const double Rim_ = Clamp(Angle, -Taste.Turns / 2, Taste.Turns / 2) * Degree; Lagged += (Rim_ - Lagged) * (1 - std::exp(-Dt / Rolled(V))); const double Room = .35 * Taste.Nm; Ahead = Room * std::tanh(-B.Firm * Taste.Quick * (Lagged - B.Lagged) / Room);
		// A tyre that does not roll is stuck to the road: turning it winds the rubber up until it scrubs round. That is the weight of a parked car, and it is gone at walking pace.
		const double Parked = Taste.Park * .34 * Taste.Nm * B.Load * B.Grip * (1 - .55 * B.Loose) * Smooth(2.6, .2, V), Winds = 16; Stick = Clamp(Stick + Speed * Dt, -Winds, Winds) * std::exp(-Dt * V * 3); const double Rubber = -Parked * Stick / Winds;
		Shove *= std::exp(-Dt * 9); const double Blow = Clamp(Shove + Thud.Update(Dt), -.6 * Taste.Nm, .6 * Taste.Nm);
		Pull = B.Twist; Fine = B.Bump + Texture(Dt, B) + Blow; RimWants Now_ = O; if (Left < 1) { Now_.Spring = 0; Now_.Stiff = 0; } else { Now_.Stiff = std::max(double(B.Firm), 1.43 * Taste.Nm * Taste.Align * Clamp(V / 4, 0, 1)) + Parked / (Winds * Degree); Now_.Late = Hand.Lag + Wait() + .004; }
		return Hand.Update(Dt, (Pull + Ahead + Rubber + Fine) * Left, Angle, Speed, Now_) * std::min(1.0, Left * 2);
	}
}
