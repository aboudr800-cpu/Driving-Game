#include "UI/MoneyView.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include "Money/Skills.h"

namespace Ride
{
	void MoneyView::Draw(Sheet& S, const Skills& M, double Cash, double Dt)
	{
		static const Ink White{1, 1, 1, 1}, Dark{.02, .024, .03, 1}, Orange{1, .42, .10, 1}, Green{.36, .92, .5, 1}, Red{1, .16, .12, 1}; const double U = S.High / 100, R = S.Wide - 4 * U; const auto Soft = [Dt](double Fast) { return 1 - std::exp(-Dt * Fast); };
		const double Runs = M.bDrifts && M.DriftFor > .8 ? M.DriftWorth : 0, Pot = M.Pot + Runs; const bool bPot = Pot >= 1, bPaid = !bPot && M.PaidAge < 3.4 && M.PaidAge < M.LostAge, bLost = !bPot && M.LostAge < 2.6 && !bPaid; In += ((bPot || bPaid || bLost ? 1 : 0) - In) * Soft(11); Shown += (Pot - Shown) * Soft(bPot ? 14 : 99); if (Now < 0) Now = Cash; Now += (Cash - Now) * Soft(5); if (std::abs(Cash - Now) < 1) Now = Cash;
		if (M.Times > Was + .01) Jolt = 1; Was = M.Times; Jolt *= std::exp(-Dt * 7); if (In < .01) return; S.Fade = In; const double Y = 5 * U, Slide = (1 - In) * 4 * U;
		const auto Back = [&](double Wide, double High) { S.Shade(R - Wide + Slide, Y, Wide + 4 * U, High, Dark.Faded(0), Dark.Faded(.62), Dark.Faded(0), Dark.Faded(.62)); };
		if (bPot)
		{
			char T[16]; std::snprintf(T, sizeof T, "x%.1f", M.Times); const std::string Sum = Dollars(Shown); const double Big = 6.2 * U, Mul = (3.6 + Jolt * .9) * U, Wt = Sheet::Width(Face::Strong, Mul, T); Back(40 * U, 9.6 * U);
			S.Text(Face::Strong, R + Slide, Y + 6.3 * U, Mul, T, Orange, 1); S.Text(Face::Strong, R - Wt - 1.2 * U + Slide, Y + 6.3 * U, Big, Sum, White, 1);
			const double Wide = 26 * U, Left = std::clamp(1 - M.Still / M.Is.Calm, 0., 1.); S.Box(R - Wide + Slide, Y + 7.9 * U, Wide, .45 * U, White.Faded(.18), .2 * U); S.Box(R - Wide * Left + Slide, Y + 7.9 * U, Wide * Left, .45 * U, Orange, .2 * U); // runs out towards the edge: then it is safe
			double At = Y + 12.6 * U; const auto Row = [&](const std::string& What, double Worth, double Fade) { S.Fade = In * Fade; const std::string W = "+" + Dollars(Worth); S.Text(Face::Strong, R + Slide, At, 2.5 * U, W, White, 1); S.Text(Face::Plain, R - Sheet::Width(Face::Strong, 2.5 * U, W) - 1.2 * U + Slide, At, 2.5 * U, What, White.Faded(.82), 1); At += 3.3 * U; };
			if (Runs > 0) { char D[32]; std::snprintf(D, sizeof D, "Drift  %.0f\xC2\xB0", M.Angle); Row(D, Runs, 1); } for (const Skill_& L : M.Lines) Row(L.What, L.Worth, std::clamp((4 - L.Age) / .8, 0., 1.));
		}
		else if (bPaid) { Back(40 * U, 14 * U); S.Text(Face::Strong, R + Slide, Y + 6.3 * U, 6.2 * U, "+" + Dollars(M.Paid), Green, 1); S.Text(Face::Plain, R + Slide, Y + 9.6 * U, 2.5 * U, M.PaidFor, White.Faded(.86), 1); S.Text(Face::Plain, R + Slide, Y + 12.6 * U, 2.3 * U, "Cash  " + Dollars(Now), White.Faded(.62), 1); }
		else { Back(40 * U, 10.6 * U); S.Text(Face::Strong, R + Slide, Y + 6.3 * U, 6.2 * U, "-" + Dollars(M.Lost), Red, 1); S.Text(Face::Plain, R + Slide, Y + 9.6 * U, 2.5 * U, "Lost", White.Faded(.86), 1); }
		S.Fade = 1;
	}
}
