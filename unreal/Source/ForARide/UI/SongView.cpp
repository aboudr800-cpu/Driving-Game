#include "UI/SongView.h"
#include <algorithm>
#include <cmath>
#include "Driving/RideMath.h"

namespace Ride
{
	void SongView::Draw(Sheet& S, double Dt)
	{
		Left = std::max(0., Left - Dt); In += ((Left > 0 ? 1 : 0) - In) * (1 - std::exp(-Dt * 9)); Shown += (Level - Shown) * (1 - std::exp(-Dt * 16)); if (bOn) Time += Dt; if (In < .01) return;
		static const Ink White{1, 1, 1, 1}, Dark{.02, .024, .03, 1}, Orange{1, .42, .10, 1}; const double U = S.High / 100, X = 4 * U - (1 - In) * 3 * U, Y = 80 * U, H = 9.4 * U, Wide = std::clamp(std::max(Sheet::Width(Face::Strong, 2.9 * U, Name), Sheet::Width(Face::Plain, 2.1 * U, By)) + 13 * U, 34 * U, 62 * U); const auto Fit = [&](Face F, double Size, const std::string& T) { return Size * std::min(1., (Wide - 13 * U) / std::max(1., Sheet::Width(F, Size, T))); };
		S.Fade = In; S.Shade(X, Y, Wide, H, Dark.Faded(.74), Dark.Faded(.12), Dark.Faded(.74), Dark.Faded(.12)); S.Box(X, Y, .45 * U, H, Orange);
		if (bOn) for (int K = 0; K < 4; K++) { const double Up = .22 + .78 * std::abs(std::sin(Time * (4.1 + K * 1.37) + K * 1.9) * std::sin(Time * (2.3 + K * .61) + K)), Bar = 4.6 * U * Up; S.Box(X + (2.5 + K * 1.35) * U, Y + 7 * U - Bar, .85 * U, Bar, Orange, .3 * U); } else for (int K = 0; K < 2; K++) S.Box(X + (3.1 + K * 2.1) * U, Y + 2.5 * U, 1.15 * U, 4.4 * U, White.Faded(.8), .3 * U);
		S.Text(Face::Strong, X + 9.6 * U, Y + (By.empty() ? 5.6 : 4.3) * U, Fit(Face::Strong, 2.9 * U, Name), Name, White); if (!By.empty()) S.Text(Face::Plain, X + 9.6 * U, Y + 7.2 * U, Fit(Face::Plain, 2.1 * U, By), By, White.Faded(.7));
		if (bLoud) { const double W = Wide - 9.6 * U - 2 * U, L = X + 9.6 * U; S.Box(L, Y + 8.25 * U, W, .4 * U, White.Faded(.2), .2 * U); S.Box(L, Y + 8.25 * U, std::max(.4 * U, W * Shown / 1.5), .4 * U, White, .2 * U); } S.Fade = 1;
	}
}
