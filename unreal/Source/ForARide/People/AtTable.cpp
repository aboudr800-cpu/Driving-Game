#include "People/AtTable.h"
#include <algorithm>
#include <cmath>

namespace Ride
{
	static constexpr size_t Nr_(Joint J) { return size_t(J); } static double Soft_(double T) { T = Clamp(T, 0, 1); return T * T * (3 - 2 * T); }
	static void Palm_(Poser& P, bool W, const Vec& At, const Vec& Fingers, const Vec& Palm, const Vec& Elbow, Holds H) { const double Sg = W ? 1 : -1; const Vec X = Fingers.Unit(); const Vec Y = (Palm - X * X.Dot(Palm)).Unit(); P.Reach(W, At, {X, Y, X.Cross(Y) * Sg}, Elbow); P.Fingers(W, Grasp(H)); }
	void SitAt(Poser& P, double Time, double Down)
	{
		using enum Joint; Stand(P, Time, .3); const Stance Up = P.S; P.Rest(); const double Hip = P.B.At[0].Y, D = Soft_(Down); P.S.At[0] = P.B.At[0] + Vec{0, .70 + .11 - Hip, .05}; P.Set(Pelvis, About({1, 0, 0}, -.02)); P.Carry(Pelvis);
		P.Bend(Spine1, {1, 0, 0}, -.17); P.Bend(Spine2, {1, 0, 0}, -.16 + .010 * std::sin(Time * 1.4)); P.Bend(Spine3, {1, 0, 0}, -.09); P.Bend(Neck, {1, 0, 0}, .26);
		for (const bool W : {false, true})
		{
			const double Sg = W ? 1 : -1; P.Step(W, {Sg * .10, .27 + P.B.At[Nr_(On(FootL, W))].Y, -.13}, About({1, 0, 0}, -.10), {Sg * .30, .5, -1}); // the soles on the chair's rail
			Palm_(P, W, {Sg * (.19 + .006 * std::sin(Time * .37 + Sg)), .985, -.46}, {-Sg * .5, -.10, -.85}, {-Sg * .15, -1, 0}, {Sg * .75, -1, .1}, Holds::Relaxed);
		}
		if (D < 1) Mingle(P, Up, D);
	}
	Frame3 Offered(const Poser& P) { const Vec W = P.S.At[Nr_(Joint::HandR)], E = P.S.At[Nr_(Joint::FarmR)]; Frame3 F; const Vec D = (W - E).Unit(); F.At = W + D * .095 + Vec{-.035, -.045, 0}; F.Up = {0, 1, 0}; F.Out = {0, 0, 1}; F.Right = {1, 0, 0}; return F; }
	Frame3 PoseIn(Poser& P, InRoom How, const Gait& G, double Down, double Time, double Cheer, const Vec& Look)
	{
		using enum Joint; const bool bLow = How == InRoom::Low, bSeat = How == InRoom::Slot || bLow, bWalks = G.Speed > .15; Frame3 Thing; Cheer = Soft_(Cheer);
		if (bSeat && bLow) { Stand(P, Time, .3); const Stance Up = P.S; SitLow(P, Time); if (Down < 1) Mingle(P, Up, Down); } else if (bSeat) SitAt(P, Time, Down); else if (bWalks) Walk(P, G, Time); else Stand(P, Time);
		const auto Over = [&P](const Stance& Was, double T) { if (T < 1) Mingle(P, Was, T); }; const double Free = 1 - Soft_((G.Speed - .1) / .5); // how much of the arms walking leaves them
		if (How == InRoom::Dice)
		{
			P.Bend(Spine1, {1, 0, 0}, -.13); P.Bend(Spine2, {1, 0, 0}, -.10); P.Bend(Neck, {1, 0, 0}, .10); for (const bool W : {false, true}) { const double Sg = W ? 1 : -1; Palm_(P, W, {Sg * (.23 + .008 * std::sin(Time * .31 + Sg)), 1.155, -.40}, {-Sg * .35, -.12, -.9}, {-Sg * .1, -1, 0}, {Sg * .8, -1, .2}, Holds::Relaxed); } // on the soft rail, 1.11 m high
		}
		else if (How == InRoom::Guard) { Palm_(P, true, {.075, .96, -.225}, {-.90, -.42, -.12}, {-.1, .1, 1}, {.9, -.5, .1}, Holds::Relaxed); Palm_(P, false, {-.075, .945, -.20}, {.90, -.42, -.14}, {.1, .1, 1}, {-.9, -.5, .1}, Holds::Relaxed); } // one hand over the other
		else if (How == InRoom::Slot && Down > .9) { const double T = std::fmod(Time, 5.2), Push = Soft_(T / .25) * (1 - Soft_((T - .35) / .5)); Palm_(P, true, {.19, .995 + .02 * Push, -.46 - .10 * Push}, {-.1, -.25, -.95}, {0, -1, 0}, {.75, -1, .1}, Push > .3 ? Holds::Point : Holds::Relaxed); } // one finger on the button now and then
		else if (How == InRoom::Glass)
		{
			// The glass before the chest, and every now and then to the lips.
			const double T = std::fmod(Time, 17.), Up = Soft_((T - 10) / 1.1) * (1 - Soft_((T - 13.2) / 1.2)); P.Bend(Neck, {1, 0, 0}, .16 * Up); const Vec Head = P.S.At[Nr_(Joint::Head)], Mouth = Head + Vec{0, .030, -.115}; const double Tilt = .95 * Up; Frame3 F; F.Up = Vec{-.06, std::cos(Tilt), std::sin(Tilt)}.Unit(); F.Out = Vec{-.55, -.5 * Up, .75}; F.Out = (F.Out - F.Up * F.Up.Dot(F.Out)).Unit(); F.Right = F.Up.Cross(F.Out);
			const Vec Low{.15 + .01 * std::sin(Time * .43), 1.09 + .008 * std::sin(Time * .61), -.31}, Edge = (Vec{0, -1, 0} + F.Up * F.Up.Y).Unit(), High = Mouth - Edge * (Up > .02 ? Glass::Wide : 0) - F.Up * Glass::Low; F.At = Low + (High - Low) * Up + Vec{0, 0, -.05 * std::sin(Pi * Up)}; const HandGoal H = HandOn(F, Holds::Tumbler, true); P.Reach(true, H.Wrist, H.F, H.Pole); P.Fingers(true, H.Fingers); Thing = F;
		}
		else if (How == InRoom::Tray) { const Vec At{-.235, 1.335 + .010 * std::sin(G.Phase * Pi) * (bWalks ? 1 : 0), -.27}; Palm_(P, false, At, {.10, .10, -1}, {0, 1, 0}, {-.9, -1, .1}, Holds::Flat); Thing.At = At + Vec{.02, .040, -.095}; if (Cheer > .01) { const Stance Was = P.S; P.Bend(Spine1, {1, 0, 0}, -.10); Frame3 F; F.At = {.20, 1.10, -.52}; F.Up = {0, 1, 0}; F.Out = Vec{-.55, 0, .75}.Unit(); F.Right = F.Up.Cross(F.Out); const HandGoal H = HandOn(F, Holds::Tumbler, true); P.Reach(true, H.Wrist, H.F, H.Pole); P.Fingers(true, H.Fingers); Palm_(P, false, At, {.10, .10, -1}, {0, 1, 0}, {-.9, -1, .1}, Holds::Flat); Over(Was, Cheer); } } // on the flat hand, at the shoulder; the other one holds out the glass
		if (Cheer > .01 && How != InRoom::Tray && How != InRoom::Guard && How != InRoom::Glass && Free > .5)
		{
			const Stance Was = P.S; const double Beat = std::abs(std::sin(Time * 8.6)), Apart = .012 + .085 * Beat, Y = (bLow ? P.S.At[Nr_(Spine3)].Y + .02 : bSeat ? 1.10 : 1.20); for (const bool W : {false, true}) { const double Sg = W ? 1 : -1; Palm_(P, W, {Sg * (Apart + .030), Y, -.33}, {-Sg * .10, .62, -.72}, {-Sg, 0, 0}, {Sg * .9, -.8, .1}, Holds::Flat); } Over(Was, Cheer);
		}
		LookAt(P, Look, .5 + .4 * Cheer, 1.15); return Thing;
	}
	void Croupier::Step(double Dt)
	{
		T += Dt / .34; if (T >= 1) { At = To; if (!Todo.empty()) { From = At; To = Todo.front(); Todo.erase(Todo.begin()); T = 0; Rests = 0; } else Rests += Dt; } else { const double S = Soft_(T); At = From + (To - From) * S; At.Y += .06 * std::sin(Pi * S); }
		if (Rests > .5 && T >= 1 && Todo.empty()) { const Vec Home{.16, .96, -.38}; if ((At - Home).Length() > .03) { From = At; To = Home; T = 0; Rests = .51; } } On += ((Rests < .5 ? 1 : 0) - On) * (1 - std::exp(-Dt * 6));
	}
	void Croupier::Pose(Poser& P, double Time, const Vec& Look) const
	{
		using enum Joint; Stand(P, Time, .5); Vec G = At; const double Far = std::hypot(G.X - .17, G.Z), Most = .74; if (Far > Most) { G.X = .17 + (G.X - .17) * Most / Far; G.Z *= Most / Far; } if (bRail) G.Y = std::max(G.Y, .985 + .185 * Soft_((G.Z + .56) / .12)); G.Y = std::max(G.Y, .96); const double Bow = Clamp((std::min(Far, Most) - .36) / .38, 0, 1); // whoever reaches far bends with it
		P.Bend(Spine1, {1, 0, 0}, -.11 - .15 * Bow); P.Bend(Spine2, {1, 0, 0}, -.11 - .13 * Bow); P.Bend(Spine3, {0, 1, 0}, .22 * Bow - Clamp(G.X - .17, -.4, .4) * .5); P.Bend(Neck, {1, 0, 0}, .12 + .08 * Bow);
		Palm_(P, true, G + Vec{0, .035, .08}, {Clamp(G.X - .2, -.5, .5) * .8, -.22, -1}, {-.1, -1, 0}, {.6, -.6, .5}, Holds::Relaxed); Palm_(P, false, {-.17, bRail ? 1.155 : .97, -.36 - .06 * Bow}, {.45, -.12, -.9}, {.1, -1, 0}, {-.9, -.6, .3}, Holds::Relaxed); LookAt(P, Look, .85, 1.1);
	}
}
