#include "UI/FeltView.h"
#include <algorithm>
#include <cmath>

namespace Ride
{
	static const Ink FvWhite{.95f, .94f, .91f, 1}, FvGold{.93f, .76f, .42f, 1}, FvDark{.03f, .03f, .035f, 1};
	// One line of what a key does: the key in a small frame, and the words behind it. Gives back how wide it is.
	static double KeyLine(Sheet& S, double X, double Y, double U, const std::string& Key, const std::string& Says, bool bDraw, bool bFirst)
	{
		const double K = Sheet::Width(Face::Medium, 1.7 * U, Key), Box = std::max(2.7 * U, K + 1.3 * U), All = Box + .8 * U + Sheet::Width(Face::Medium, 2.2 * U, Says); if (!bDraw) return All;
		S.Box(X, Y - 1.95 * U, Box, 2.6 * U, (bFirst ? FvWhite : FvWhite.Faded(.22)), .5 * U); S.Text(Face::Medium, X + Box / 2, Y - .05 * U, 1.7 * U, Key, bFirst ? FvDark : FvWhite, .5); S.Text(Face::Medium, X + Box + .8 * U, Y, 2.2 * U, Says, FvWhite.Faded(bFirst ? 1 : .85)); return All;
	}
	void FeltView::Draw(Sheet& S, const FeltState& F, double Dt)
	{
		const double U = std::min(S.High / 100, S.Wide / 122); S.Fade = 1;
		std::vector<const FeltState::Word*> W; for (const auto& O : F.Words) W.push_back(&O); std::sort(W.begin(), W.end(), [](const auto* A, const auto* B) { return A->Far > B->Far; });
		for (const auto* O : W) { const double Size = std::clamp(2.5 / std::max(.4, O->Far), 1.45, 2.3) * U, Wide = Sheet::Width(Face::Medium, Size, O->Text) + 1.2 * Size, X = O->X * S.Wide, Y = O->Y * S.High, A = std::clamp((7 - O->Far) / 2, 0., 1.) * (O->bMine || O->bGood ? 1 : .85); if (A <= 0) continue; S.Box(X - Wide / 2, Y - 1.02 * Size, Wide, 1.42 * Size, FvDark.Faded(.62 * A), .3 * Size); S.Text(Face::Medium, X, Y, Size, O->Text, (O->bGood ? FvGold : FvWhite).Faded(A), .5); }
		const bool bAny = !F.Main.empty() || !F.Other.empty() || !F.Use.empty(); On += ((bAny ? 1 : 0) - On) * (1 - std::exp(-Dt * 18)); if (bAny) { const double Tx = F.X * S.Wide, Ty = F.Y * S.High; if (Was.empty() || std::hypot(Tx - Px, Ty - Py) > 40 * U) { Px = Tx; Py = Ty; } else { const double T = 1 - std::exp(-Dt * 16); Px += (Tx - Px) * T; Py += (Ty - Py) * T; } Was = F.Main + F.Other + F.Use; } else Was.clear();
		if (!F.Shout.empty()) // over the middle of the picture, gliding in, for six seconds
		{
			const double In = std::clamp(F.ShoutAt / .35, 0., 1.), A = std::clamp((6.6 - F.ShoutAt) / .6, 0., 1.) * In * (2 - In), Wide = Sheet::Width(Face::Medium, 3.4 * U, F.Shout) + 6 * U, X = S.Wide / 2, Y = S.High * .15 - 2 * U * (1 - In) * (1 - In); if (A > 0) { S.Box(X - Wide / 2, Y - 3.9 * U, Wide, 6 * U, FvDark.Faded(.78 * A), .9 * U); S.Box(X - Wide / 2 + 2 * U, Y + 1.35 * U, Wide - 4 * U, .14 * U, FvGold.Faded(.85 * A)); S.Text(Face::Medium, X, Y, 3.4 * U, F.Shout, FvWhite.Faded(A), .5); }
		}
		if (F.bSits)
		{
			S.Band({S.Wide / 2, S.High / 2}, 0, 360, 0, .28 * U, FvWhite.Faded(bAny ? .95 : .45)); // where the eyes are
			if (bAny)
			{
				std::vector<std::pair<std::string, std::string>> L; if (!F.Main.empty()) L.push_back({F.bPad ? "RT" : "Click", F.Main}); if (!F.Other.empty()) L.push_back({F.bPad ? "LT" : "Right click", F.Other}); if (!F.Use.empty()) L.push_back({F.bPad ? "X" : "F", F.Use});
				double Most = 0; for (const auto& [K, T] : L) Most = std::max(Most, KeyLine(S, 0, 0, U, K, T, false, false)); const double H = double(L.size()) * 3.5 * U + 1.6 * U, Beside = [&] { double At = 0; if (L.size() > 1) for (const auto& O : F.Words) if (const double Wx = O.X * S.Wide, Wy = O.Y * S.High; O.bMine && std::abs(Wx - Px) < 14 * U && Wy < Py && Wy > Py - 30 * U) At = Wx + 9.5 * U; return At; }() /* next to one's own cards, not on them */, X = std::clamp(Beside > 0 ? Beside : Px - Most / 2 - 1.4 * U, 2 * U, S.Wide - Most - 4.8 * U), Y = std::clamp(Beside > 0 ? Py - H / 2 : Py + 4.2 * U, 4 * U, S.High - H - 9 * U); S.Fade = On; S.Box(X, Y, Most + 2.8 * U, H, FvDark.Faded(.72), .9 * U); for (size_t I = 0; I < L.size(); I++) KeyLine(S, X + 1.4 * U, Y + 3.3 * U + double(I) * 3.5 * U, U, L[I].first, L[I].second, true, !I); S.Fade = 1;
			}
			const double Y = S.High - 4.2 * U; S.Shade(0, S.High - 12 * U, S.Wide, 12 * U, FvDark.Faded(0), FvDark.Faded(0), FvDark.Faded(.55), FvDark.Faded(.55)); double X = 5 * U; if (!F.Stack.empty()) { X += S.Text(Face::Medium, X, Y, 3.3 * U, F.Stack, FvWhite) + 1.1 * U; X += S.Text(Face::Plain, X, Y, 2 * U, F.Of, FvWhite.Faded(.7)) + 3.2 * U; } if (!F.Chip.empty()) KeyLine(S, X, Y - .1 * U, U, F.bPad ? "LB RB" : "Wheel", F.Chip, true, false);
			double Dy = Y - 4.2 * U; for (size_t I = F.Desk.size(); I-- > 0; Dy -= 3.3 * U) KeyLine(S, S.Wide - 5 * U - KeyLine(S, 0, 0, U, F.Desk[I].first, F.Desk[I].second, false, false), Dy, U, F.Desk[I].first, F.Desk[I].second, true, false);
			if (!F.Left.empty()) S.Text(Face::Plain, S.Wide / 2, Y, 2.1 * U, F.Left, FvWhite.Faded(.8), .5); if (!F.Up.empty()) { const std::string K = F.bPad ? "B" : "Space"; KeyLine(S, S.Wide - 5 * U - KeyLine(S, 0, 0, U, K, F.Up, false, false), Y - .1 * U, U, K, F.Up, true, false); }
		}
		if (!F.Choices.empty())
		{
			const double Wide = 36 * U, X = F.bSits ? S.Wide - Wide - 4 * U : S.Wide / 2 - Wide / 2, H = double(F.Choices.size()) * 3.8 * U + 2 * U, Mid = X + Wide / 2; double Y = S.High * (F.bSits ? .26 : .60); /* at a table beside the cards, not on them */ if (!F.Card.empty()) { const double T = Sheet::Width(Face::Medium, 2.1 * U, F.Card) + 2.8 * U; S.Box(S.Wide / 2 - T / 2, Y - 4.6 * U, T, 3.6 * U, FvDark.Faded(.66), .9 * U); S.Text(Face::Medium, S.Wide / 2, Y - 2.1 * U, 2.1 * U, F.Card, FvGold, .5); } S.Box(X, Y, Wide, H, FvDark.Faded(.76), .9 * U); Y += 1 * U; for (size_t I = 0; I < F.Choices.size(); I++, Y += 3.8 * U) { const bool bOn = int(I) == F.Chosen; if (bOn) S.Box(X + .8 * U, Y + .2 * U, Wide - 1.6 * U, 3.4 * U, FvWhite.Faded(.94), .5 * U); const Ink C = bOn ? FvDark : FvWhite; S.Text(Face::Medium, X + 2.2 * U, Y + 2.7 * U, 2.3 * U, F.Choices[I].first, C); S.Text(Face::Medium, X + Wide - 2.2 * U, Y + 2.7 * U, 2.3 * U, F.Choices[I].second, C.Faded(.75), 1); }
			const std::string K = F.bPad ? "X" : "F"; KeyLine(S, Mid - KeyLine(S, 0, 0, U, K, F.Prompt, false, false) / 2, Y + 4.4 * U, U, K, F.Prompt, true, true);
		}
		else if (F.bSits) {}
		else if (!F.Prompt.empty() && F.bTells) { const double Wide = Sheet::Width(Face::Medium, 2.2 * U, F.Prompt), Y = S.High * .72; S.Box(S.Wide / 2 - Wide / 2 - 1.4 * U, Y - 3.2 * U, Wide + 2.8 * U, 5 * U, FvDark.Faded(.66), .9 * U); S.Text(Face::Medium, S.Wide / 2, Y, 2.2 * U, F.Prompt, FvWhite, .5); }
		else if (!F.Prompt.empty()) { const std::string K = F.bPad ? "X" : "F"; const double Wide = KeyLine(S, 0, 0, U, K, F.Prompt, false, false), X = S.Wide / 2 - Wide / 2, Y = S.High * .72; S.Box(X - 1.4 * U, Y - 3.2 * U, Wide + 2.8 * U, 5 * U, FvDark.Faded(.66), .9 * U); KeyLine(S, X, Y, U, K, F.Prompt, true, true); }
		// As in a film, but smaller: it is there for the length of the words and a moment longer.
		if (const double A = std::clamp(F.SaidAt / .12, 0., 1.) * std::clamp((F.SaidFor + .7 - F.SaidAt) / .25, 0., 1.); !F.Says.empty() && A > 0)
		{
			const double Z = 2.2 * U, Wn = Sheet::Width(Face::Medium, Z, F.Speaker) + 1.1 * U, Wide = Wn + Sheet::Width(Face::Plain, Z, F.Says), X = S.Wide / 2 - Wide / 2, Y = S.High - (F.bSits ? 9 : 4.4) * U; S.Fade = A; S.Box(X - 1.3 * U, Y - 2.45 * U, Wide + 2.6 * U, 3.5 * U, FvDark.Faded(.58), .7 * U); S.Text(Face::Medium, X, Y, Z, F.Speaker, FvGold); S.Text(Face::Plain, X + Wn, Y, Z, F.Says, FvWhite); S.Fade = 1;
		}
	}
}
