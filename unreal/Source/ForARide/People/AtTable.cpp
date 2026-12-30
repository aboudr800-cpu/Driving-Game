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
	void Croupier::Step(double Dt)
	{
		T += Dt / .34; if (T >= 1) { At = To; if (!Todo.empty()) { From = At; To = Todo.front(); Todo.erase(Todo.begin()); T = 0; Rests = 0; } else Rests += Dt; } else { const double S = Soft_(T); At = From + (To - From) * S; At.Y += .06 * std::sin(Pi * S); }
		if (Rests > .5 && T >= 1 && Todo.empty()) { const Vec Home{.16, .96, -.38}; if ((At - Home).Length() > .03) { From = At; To = Home; T = 0; Rests = .51; } } On += ((Rests < .5 ? 1 : 0) - On) * (1 - std::exp(-Dt * 6));
	}
	void Croupier::Pose(Poser& P, double Time, const Vec& Look) const
	{
		using enum Joint; Stand(P, Time, .5); Vec G = At; const double Far = std::hypot(G.X - .17, G.Z), Most = .74; if (Far > Most) { G.X = .17 + (G.X - .17) * Most / Far; G.Z *= Most / Far; } G.Y = std::max(G.Y, .96); const double Bow = Clamp((std::min(Far, Most) - .36) / .38, 0, 1); // whoever reaches far bends with it
		P.Bend(Spine1, {1, 0, 0}, -.11 - .15 * Bow); P.Bend(Spine2, {1, 0, 0}, -.11 - .13 * Bow); P.Bend(Spine3, {0, 1, 0}, .22 * Bow - Clamp(G.X - .17, -.4, .4) * .5); P.Bend(Neck, {1, 0, 0}, .12 + .08 * Bow);
		Palm_(P, true, G + Vec{0, .035, .08}, {Clamp(G.X - .2, -.5, .5) * .8, -.22, -1}, {-.1, -1, 0}, {.6, -.6, .5}, Holds::Relaxed); Palm_(P, false, {-.17, .97, -.36 - .06 * Bow}, {.45, -.12, -.9}, {.1, -1, 0}, {-.9, -.6, .3}, Holds::Relaxed); LookAt(P, Look, .85, 1.1);
	}
}
