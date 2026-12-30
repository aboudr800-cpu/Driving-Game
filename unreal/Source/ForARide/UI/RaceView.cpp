#include "UI/RaceView.h"
#include <algorithm>
#include <cmath>
#include "Net/Race.h"

namespace Ride
{
	void RaceView::Draw(Sheet& S, const RaceWords& W, double Black, double Dt)
	{
		static const Ink White{1, 1, 1, 1}, Dark{.02, .024, .03, 1}, Orange{1, .42, .10, 1}, Green{.36, .92, .5, 1}; const double U = S.High / 100, Mid = S.Wide / 2; if (Black > 0) { S.Fade = 1; S.Box(0, 0, S.Wide, S.High, Ink{0, 0, 0, Clamp(Black, 0, 1)}); }
		Shown = W.Any() ? Clamp(Shown + Dt / .2, 0, 1) : 0; if (!W.Any()) { Big.clear(); return; } if (W.bBig && W.Head != Big) { Beep = W.Head == "Go" ? 2 : 1; Pop = 1; } Big = W.bBig ? W.Head : ""; Pop *= std::exp(-Dt * 7); const double In = Shown * Shown * (3 - 2 * Shown); double Left = 1e9, Under = 0; // where the words at the top begin and end
		// The count stands in the middle of the picture, where the eyes are; everything else at the top.
		if (W.bBig) { const double Size = (17 + 5 * Pop) * U; S.Fade = 1; S.Text(Face::Strong, Mid + .4 * U, 40.4 * U, Size, W.Head, Dark.Faded(.6), .5); S.Text(Face::Strong, Mid, 40 * U, Size, W.Head, W.Head == "Go" ? Green : White, .5); if (W.Rows.empty()) return; }
		else
		{
			const double Head = (W.bOver ? 5.2 : 4.2) * U; double Wide = std::max({Sheet::Width(Face::Strong, Head, W.Head), Sheet::Width(Face::Plain, 2.3 * U, W.Line), Sheet::Width(Face::Plain, 2 * U, W.Hint), 26 * U}) + 6 * U; const double High = (W.bOver ? 10.6 : 9.6) * U + (W.Bar >= 0 ? 1.4 * U : 0) + (W.Hint.empty() ? 0 : 3 * U), X = Mid - Wide / 2; Left = X; Under = 3 * U + High; double Y = (3 - (1 - In) * 4) * U; S.Fade = In;
			S.Box(X, Y, Wide, High, Dark.Faded(.62), 1 * U); S.Box(X, Y, .6 * U, High, W.bOver ? Green : Orange, .3 * U); Y += Head + .9 * U; S.Text(Face::Strong, Mid, Y, Head, W.Head, White, .5); Y += 3.1 * U; S.Text(Face::Plain, Mid, Y, 2.3 * U, W.Line, White.Faded(.88), .5); Y += 1.1 * U;
			if (W.Bar >= 0) { const double Bw = Wide - 5 * U; S.Box(X + 2.5 * U, Y, Bw, .7 * U, White.Faded(.18), .35 * U); S.Box(X + 2.5 * U, Y, std::max(.7 * U, Bw * Clamp(W.Bar, 0, 1)), .7 * U, Orange, .35 * U); Y += 1.4 * U; } if (!W.Hint.empty()) S.Text(Face::Plain, Mid, Y + 1.9 * U, 2 * U, W.Hint, Orange, .5);
		}
		// Who is where: at the upper left, in place of the list of friends.
		double Y = 5 * U; const double X = 4 * U; double Wide = 34 * U; for (const auto& R : W.Rows) Wide = std::max(Wide, (R.Place ? 5 : 2) * U + Sheet::Width(Face::Strong, 2.1 * U, R.Name) + Sheet::Width(Face::Plain, 1.9 * U, R.Text) + (R.More.empty() ? 0 : Sheet::Width(Face::Plain, 1.9 * U, R.More) + 2 * U) + 4 * U); S.Fade = In; if (X + Wide > Left - U) Y = Under + 1.5 * U; // long names on a narrow screen: under those words, not over them
		for (const auto& R : W.Rows)
		{
			S.Shade(X, Y, Wide, 4.1 * U, Dark.Faded(.66), Dark.Faded(.3), Dark.Faded(.66), Dark.Faded(.3)); if (R.bMe) S.Box(X, Y, .5 * U, 4.1 * U, Orange); double At = X + 1.5 * U; if (R.Place) { S.Text(Face::Strong, At + .8 * U, Y + 2.85 * U, 2.3 * U, std::to_string(R.Place), R.Place == 1 ? Orange : White.Faded(.7), .5); At += 2.9 * U; }
			S.Text(Face::Strong, At, Y + 2.8 * U, 2.1 * U, R.Name, White); double End = X + Wide - 1.2 * U; if (!R.More.empty()) End -= S.Text(Face::Plain, End, Y + 2.75 * U, 1.9 * U, R.More, White.Faded(.6), 1) + 2 * U; if (!R.Text.empty()) S.Text(Face::Plain, End, Y + 2.75 * U, 1.9 * U, R.Text, White.Faded(.88), 1); Y += 4.4 * U;
		}
		S.Fade = 1;
	}
}
