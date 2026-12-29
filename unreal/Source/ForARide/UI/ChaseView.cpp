#include "UI/ChaseView.h"
#include <cmath>

namespace Ride
{
	void ChaseView::Draw(Sheet& S, const ChaseState& C, double Dt)
	{
		static const Ink White{1, 1, 1, 1}, Dark{.02, .024, .03, 1}, Red{1, .16, .12, 1}, Blue{.18, .42, 1, 1}, Amber{1, .72, .2, 1}, Green{.36, .92, .5, 1}, Black{0, 0, 0, 1};
		const double U = S.High / 100; Time += Dt; Shown = Clamp(Shown + (C.Head.empty() ? -1 : 1) * Dt / .22, 0, 1); if (!C.Head.empty()) Last = C; Bar += (C.Bar - Bar) * (1 - std::exp(-Dt * 14)); const double E = Shown * Shown * (3 - 2 * Shown);
		if (C.Dark > 0) { S.Fade = 1; S.Box(0, 0, S.Wide, S.High, Black.Faded(Clamp(C.Dark, 0, 1))); }
		if (E > 0 && !Last.Head.empty())
		{
			const bool bBig = Last.How >= 2; const double Size = (bBig ? 6.4 : 3.3) * U, W = std::max(Sheet::Width(Face::Strong, Size, Last.Head), Sheet::Width(Face::Plain, 2.2 * U, Last.Line)) + 9 * U, Hi = (bBig ? 13.5 : 8.6) * U, X = S.Wide / 2 - W / 2, Y = ((bBig ? 15 : 3.2) - (1 - E) * 4) * U; S.Fade = E;
			const Ink Edge = Last.How == 2 ? Green : Last.How == 3 ? Red : Amber; S.Box(X, Y, W, Hi, Dark.Faded(.62), 1 * U);
			// While they see one, its two ends flash the way the bars on their roofs do: from side to side, softly enough not to be in the way.
			if (Last.How == 0) { const double T = std::fmod(Time, .84), L = T < .42 ? .35 + .65 * std::abs(std::cos(T * 15)) : .18, R = T >= .42 ? .35 + .65 * std::abs(std::cos(T * 15)) : .18; S.Box(X, Y, .7 * U, Hi, Red.Faded(L), .35 * U); S.Box(X + W - .7 * U, Y, .7 * U, Hi, Blue.Faded(R), .35 * U); } else S.Box(X, Y, .7 * U, Hi, Edge, .35 * U);
			S.Text(Face::Strong, S.Wide / 2, Y + (bBig ? 7.6 : 4.3) * U, Size, Last.Head, Last.How == 3 ? Red : White, .5); S.Text(Face::Plain, S.Wide / 2, Y + (bBig ? 11.3 : 7) * U, 2.2 * U, Last.Line, White.Faded(.86), .5);
			if (Bar > .004 && Last.How < 2) { const double Bw = W - 3 * U, By = Y + Hi + .6 * U; S.Box(X + 1.5 * U, By, Bw, .8 * U, Dark.Faded(.6), .4 * U); S.Box(X + 1.5 * U, By, std::max(.8 * U, Bw * Clamp(Bar, 0, 1)), .8 * U, Last.How == 0 ? Red : Amber, .4 * U); }
			S.Fade = 1;
		}
		if (!C.Tip.empty()) { Tip = C.Tip; Tipped = 3.2; } if (Tipped > 0) { Tipped -= Dt; S.Fade = Clamp(std::min(Tipped / .5, (3.2 - Tipped) / .2), 0, 1); const double W = Sheet::Width(Face::Plain, 2.3 * U, Tip); S.Box(S.Wide / 2 - W / 2 - 1.6 * U, 14.5 * U, W + 3.2 * U, 4 * U, Dark.Faded(.55), .7 * U); S.Text(Face::Plain, S.Wide / 2, 17.3 * U, 2.3 * U, Tip, White, .5); S.Fade = 1; }
	}
}
