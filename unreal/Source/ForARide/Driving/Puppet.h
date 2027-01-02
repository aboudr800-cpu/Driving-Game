// A car that is really driven on another computer: a friend's, or for guests the police. It is put where it was last heard of, carried forward to now, and glides over what was guessed wrong instead of jumping.
// It moves an ordinary CarPhysics, so that whatever draws, hears or runs into a car needs to know nothing about it. The browser game's src/players.js.
#pragma once
#include "CarPhysics.h"

namespace Ride
{
	// How much of a picture's time the game goes on by. Alone, one that took very long may be cut short: nobody notices but the clock. With friends every second has to count: a computer that stutters once dropped a third of them, so its car stood at 180 on the dial and came along at 115. .4 is what Unreal itself cuts off at.
	constexpr double TimeThatCounts(double Seconds, bool bFriends) { return Seconds < 0 ? 0 : Seconds < (bFriends ? .4 : .1) ? Seconds : bFriends ? .4 : .1; }

	struct Puppet
	{
		Vec At, Off, Vel, Ang; Quat Way, Turn; double Quiet = 0; bool bHeard = false; std::array<double, 4> Drops{}, Spins{}; double Steers = 0; // Quiet: seconds since anything was heard

		static void Forward(Vec& P, Quat& Q, Vec& V, const Vec& W, double Dt) { if (Dt <= 0) return; if (const double L = W.Length(); L > .001) { Q = (Quat::About(W * (1 / L), L * Dt) * Q).Unit(); V = Quat::About({0, 1, 0}, W.Y * Dt).Turn(V); } P += V * Dt; } // along the arc it is on
		// What it said Age seconds ago. bJump: it was put somewhere else since.
		void Take(CarPhysics& C, Vec P, Quat Q, const Vec& V, const Vec& W, double Age, bool bJump)
		{
			Vel = V; Ang = W; Quiet = 0; Forward(P, Q, Vel, Ang, Clamp(Age, 0, .3)); const Vec D = C.Pos - P; if (bHeard && !bJump && D.Dot(D) < 400) { Off = D; Turn = (C.Rot * Quat{-Q.X, -Q.Y, -Q.Z, Q.W}).Unit(); if (Turn.W < 0) Turn = {-Turn.X, -Turn.Y, -Turn.Z, -Turn.W}; } else { Off = {}; Turn = {}; C.Pos = C.PrevPos = P; C.Rot = C.PrevRot = Q; }
			At = P; Way = Q; bHeard = true;
		}
		void Step(CarPhysics& C, double Dt)
		{
			if (!bHeard) return;
			C.PrevPos = C.Pos; C.PrevRot = C.Rot; Quiet += Dt; if (Quiet > .35) { const double K = std::exp(-Dt * 2.5); Vel *= K; Ang *= K; for (double& S : Spins) S *= K; C.Throttle = 0; for (WheelState& W : C.Wheels) W.Slide = 0; C.SlideSound = 0; } // nothing for a third of a second: it rolls to a stop
			Forward(At, Way, Vel, Ang, Dt); const double K = std::exp(-Dt * 8); Off *= K; Turn = Quat{Turn.X * K, Turn.Y * K, Turn.Z * K, 1 - (1 - Turn.W) * K}.Unit(); C.Pos = At + Off; C.Rot = (Turn * Way).Unit(); C.Vel = Vel; C.Ang = Ang; Vec Back; C.Rot.Axes(C.Right, C.Up, Back); C.Fwd = -Back;
			const double E = std::min(1., Dt * 14); C.WasFacing = C.Facing; C.Facing += (Steers - C.Facing) * E; C.Steer = C.Facing; for (size_t I = 0; I < 4; I++) { WheelState& W = C.Wheels[I]; W.PrevDrop = W.Drop; W.PrevSteer = W.Steer; W.Drop += (Drops[I] - W.Drop) * E; W.Steer = W.bFront ? C.Facing : 0; W.Omega = Spins[I]; W.Spin += W.Omega * Dt; W.Normal = C.Up; W.Contact = C.Pos + C.Right * W.X - C.Fwd * W.Z + C.Up * (W.Drop - C.S.CgHeight); }
		}
	};
}
