#include "People/AtRace.h"
#include <algorithm>
#include <cmath>

namespace Ride
{
	static constexpr size_t Nr_(Joint J) { return size_t(J); }
	static void Palm_(Poser& P, bool W, const Vec& At, const Vec& Fingers, const Vec& Palm, const Vec& Elbow, Holds H) { const double Sg = W ? 1 : -1; const Vec X = Fingers.Unit(); const Vec Y = (Palm - X * X.Dot(Palm)).Unit(); P.Reach(W, At, {X, Y, X.Cross(Y) * Sg}, Elbow); P.Fingers(W, Grasp(H)); }
	static void Bench_(Poser& P, double T, bool bHands) // upright on the bench, the soles on the step before it, the hands on the thighs
	{
		using enum Joint; P.Rest(); P.S.At[0] = P.B.At[0] + Vec{0, .43 + .095 - P.B.At[0].Y, .12}; P.Set(Pelvis, About({1, 0, 0}, .04)); P.Carry(Pelvis); P.Bend(Spine1, {1, 0, 0}, -.12); P.Bend(Spine2, {1, 0, 0}, -.16 + .010 * std::sin(T * 1.4)); P.Bend(Spine3, {1, 0, 0}, -.10); P.Bend(Neck, {1, 0, 0}, .20);
		for (const bool W : {false, true})
		{
			const double Sg = W ? 1 : -1; P.Step(W, {Sg * (.13 + .02 * std::sin(T * .7)), P.B.At[Nr_(On(FootL, W))].Y, -.30 - (W ? .05 : 0) * std::sin(T)}, About({0, 1, 0}, -Sg * .18), {Sg * .24, .5, -1}); if (!bHands) continue;
			const Vec Knee = P.S.At[Nr_(On(ShinL, W))]; Palm_(P, W, Knee + Vec{-Sg * .02, .085, .19}, {-Sg * .25, -.10, -1}, {0, -1, .05}, {Sg * .9, -.5, .35}, Holds::Relaxed);
		}
	}
	Frame3 PoseWatching(Poser& P, Watching How, double T, bool bAlive, const Vec& Look)
	{
		using enum Joint; Frame3 Thing; const int Kind = int(std::fmod(std::abs(T) * .37, 3)); // people do not all sit and stand alike
		if (How == Watching::Sits) { if (Kind == 1) SitLow(P, T); else Bench_(P, T, true); }
		else if (How == Watching::ClapsShut || How == Watching::ClapsOpen)
		{
			Bench_(P, T, false); const double Apart = bAlive ? .012 + .10 * std::abs(std::sin(T * 8.2)) : How == Watching::ClapsOpen ? .115 : .012, Y = P.S.At[Nr_(Spine3)].Y + .04;
			for (const bool W : {false, true}) { const double Sg = W ? 1 : -1; Palm_(P, W, {Sg * (Apart + .030), Y, P.S.At[Nr_(Spine3)].Z - .33}, {-Sg * .10, .62, -.72}, {-Sg, 0, 0}, {Sg * .9, -.8, .1}, Holds::Flat); }
		}
		else
		{
			Stand(P, T, bAlive ? 1 : .8); const Vec Chest = P.S.At[Nr_(Spine3)];
			if (How == Watching::ArmsUp || How == Watching::ArmsDown)
			{
				const double Up = bAlive ? .5 + .5 * std::sin(T * 7.4) : How == Watching::ArmsUp ? 1 : 0; P.Bend(Spine3, {1, 0, 0}, .07); const Vec Top = P.S.At[Nr_(Head)];
				for (const bool W : {false, true}) { const double Sg = W ? 1 : -1, Q = Kind == 2 && !W ? .25 : 1; if (Kind == 0 && !W) { Palm_(P, W, Chest + Vec{-.10, .06, -.30}, {.5, .75, -.4}, {.8, 0, .5}, {-.9, -.6, .2}, Holds::Flat); continue; } /* one arm up, the other before the chest */ Palm_(P, W, {Top.X + Sg * (.27 + .05 * Up), Top.Y + (.06 + .20 * Up) * Q + (1 - Q) * -.10, Top.Z - .13 - .06 * (1 - Up)}, {Sg * .10, 1, -.12}, {-Sg * .35, .05, -1}, {Sg * 1, -.35, -.1}, Kind == 1 ? Holds::Handle : Holds::Flat); }
			}
			else if (How == Watching::Films)
			{
				LookAt(P, Look, .8); const Vec Eye = P.S.At[Nr_(Head)] + Vec{0, .07, -.09}; Thing.At = Eye + Vec{.03, -.05 + .006 * std::sin(T * .9), -.34}; const Vec To = (Eye - Thing.At).Unit(); Thing.Out = To; Thing.Right = Vec{0, 1, 0}.Cross(To).Unit(); Thing.Up = To.Cross(Thing.Right);
				const HandGoal H = HandOn(Thing, Holds::Phone, true); P.Reach(true, H.Wrist, H.F, H.Pole); P.Fingers(true, H.Fingers); return Thing;
			}
			else if (How == Watching::Works || Kind == 1) // arms folded: each hand on the other's upper arm
			{
				Palm_(P, false, Chest + Vec{.045, -.075, -.245}, {.95, .02, .10}, {.05, -.10, 1}, {-1, -.75, .05}, Holds::Relaxed); Palm_(P, true, Chest + Vec{-.045, -.045, -.285}, {-.95, .08, .12}, {.05, -.10, 1}, {1, -.75, .05}, Holds::Relaxed);
			}
			else if (Kind == 2) for (const bool W : {false, true}) { const double Sg = W ? 1 : -1; const Vec Hip = P.S.At[Nr_(On(ThighL, W))]; Palm_(P, W, Hip + Vec{Sg * .125, .075, .045}, {-Sg * .25, -.62, -.72}, {-Sg, 0, 0}, {Sg, .15, .75}, Holds::Relaxed); } // hands on the hips
		}
		LookAt(P, Look, .75, 1.1); return Thing;
	}
}
