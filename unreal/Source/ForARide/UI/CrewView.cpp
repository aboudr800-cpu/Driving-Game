#include "UI/CrewView.h"
#include <algorithm>
#include <cstdio>
#include "Driving/RideMath.h"

namespace Ride
{
	std::string CrewView::Far(double M, bool bMiles) { char B[24]; if (bMiles) { if (M < 160) std::snprintf(B, sizeof B, "%d ft", int(M * .3281) * 10); else std::snprintf(B, sizeof B, "%.1f mi", M / 1609.34); } else if (M < 950) std::snprintf(B, sizeof B, "%d m", int(M / 10) * 10); else std::snprintf(B, sizeof B, "%.1f km", M / 1000); return B; }
	void CrewView::Draw(Sheet& S, const CrewState& C, double Dt)
	{
		static const Ink White{1, 1, 1, 1}, Dark{.02, .024, .03, 1}, Orange{1, .42, .10, 1}; const double U = S.High / 100; const auto Paint = [](uint32_t N) { return Ink{float(N >> 16 & 255) / 255.f, float(N >> 8 & 255) / 255.f, float(N & 255) / 255.f, 1}; };
		if (C.bTags) for (const auto& F : C.Friends) if (F.bShown && F.Far > 3 && F.Far < 700)
		{
			const double K = Clamp(1.1 - F.Far / 500, .62, 1), Size = 2.1 * U * K, W = Sheet::Width(Face::Strong, Size, F.Name) + 2 * U * K, H = 3.1 * U * K, X = F.X * S.Wide - W / 2, Y = F.Y * S.High - H - 1.2 * U; S.Fade = Clamp((700 - F.Far) / 250, 0, 1) * (F.bTalks ? 1 : .85); if (X < -W || X > S.Wide || Y < 0 || Y > S.High) continue;
			S.Box(X, Y, W, H, Dark.Faded(.55), H * .28); S.Box(X + W * .5 - 1.1 * U * K, Y + H - .28 * U, 2.2 * U * K, .28 * U, F.bTalks ? Orange : Paint(F.Paint)); S.Text(Face::Strong, X + W / 2, Y + H * .70, Size, F.Name, White, .5);
		}
		S.Fade = 1; if (C.bQuiet) return; double Y = 5 * U; const double X = 4 * U; std::vector<const CrewState::Tag*> L; for (const auto& F : C.Friends) L.push_back(&F); std::sort(L.begin(), L.end(), [](const auto* A, const auto* B) { return A->Far < B->Far; });
		if (!C.bList) { L.clear(); Y += 24 * U; } for (const auto* F : L) { const std::string How = F->Far > 1e8 ? "on the way" : Far(F->Far, C.bMiles); const double W = 24 * U; S.Shade(X, Y, W, 3.7 * U, Dark.Faded(.55), Dark.Faded(0), Dark.Faded(.55), Dark.Faded(0)); S.Box(X, Y, .45 * U, 3.7 * U, F->bTalks ? Orange : Paint(F->Paint)); S.Text(Face::Strong, X + 1.4 * U, Y + 2.6 * U, 2 * U, F->Name, White); S.Text(Face::Plain, X + W - 1.5 * U, Y + 2.55 * U, 1.75 * U, How, White.Faded(.75), 1); Y += 4 * U; }
		Mike += ((C.bTalking ? 1 : 0) - Mike) * (1 - std::exp(-Dt * 14)); if (Mike > .02) { S.Fade = Mike; S.Box(X, Y + .6 * U, 3.7 * U, 3.7 * U, Orange, 1.85 * U); S.Box(X + 1.42 * U, Y + 1.3 * U, .86 * U, 1.35 * U, White, .43 * U); S.Line({{X + 1.05 * U, Y + 2.3 * U}, {X + 1.3 * U, Y + 2.95 * U}, {X + 1.85 * U, Y + 3.2 * U}, {X + 2.4 * U, Y + 2.95 * U}, {X + 2.65 * U, Y + 2.3 * U}}, .2 * U, White); S.Box(X + 1.75 * U, Y + 3.2 * U, .2 * U, .5 * U, White); S.Fade = 1; }
		if (!C.Tip.empty()) { Tip = C.Tip; Left = 4; } Left = std::max(0., Left - Dt); if (Left > 0) { S.Fade = std::min({1., Left / .4, (4 - Left) / .25 + .1}); const double W = Sheet::Width(Face::Plain, 2.2 * U, Tip) + 4 * U; S.Box((S.Wide - W) / 2, 22 * U, W, 4.2 * U, Dark.Faded(.6), 1 * U); S.Text(Face::Plain, S.Wide / 2, 24.85 * U, 2.2 * U, Tip, White, .5); S.Fade = 1; }
	}
}
