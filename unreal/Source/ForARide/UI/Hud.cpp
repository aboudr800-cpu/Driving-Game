#include "Hud.h"

namespace Ride
{
	static const Ink White{1, 1, 1, 1}, Red{1, .078, .063, 1}, Dark{.043, .051, .063, 1}, Orange{1, .353, .176, 1};
	static std::string Whole(double V) { return std::to_string(int(std::lround(V))); }

	// ---- the gauge
	void Hud::Gauge(Sheet& S, double Right, double Bottom, double K, const HudState& H, Units U)
	{
		const double Ox = Right - 1560 * K, Oy = Bottom - 805 * K; const Spot2 M{Ox + 1026 * K, Oy + 668 * K}; const auto P = [&](double X, double Y) { return Spot2{Ox + X * K, Oy + Y * K}; }; const auto On = [&](double Deg, double R) { const double A = Deg * Pi / 180; return Spot2{M.X - std::cos(A) * R * K, M.Y - std::sin(A) * R * K}; };
		const auto Say = [&](double X, double Y, double Size, const std::string& T, const Ink& C, double Align, double Heavy, double Wide = 1) { const Spot2 At = P(X, Y); S.Text(Face::Dash, At.X, At.Y, Size * K, T, C, Align, Wide, Heavy * K, 13); };
		constexpr double From = -2, To = 172; const double Last = std::ceil(H.Redline / 1000 - .05), End = Last + .35, RedAt = H.Redline * .88 / 1000; const auto Deg = [&](double V) { return From + (To - From) * V / End; }; const double Needle = Deg(Clamp(H.Rpm / 1000, 0, End));
		const Ink In[4] = {Dark.Faded(.62), Dark.Faded(.5), Dark.Faded(.34), Dark.Faded(0)}; const double Rs[5] = {0, 300, 448, 515, 560}; for (int E = 0; E < 4; E++) S.Band(M, From, 182, Rs[E] * K, Rs[E + 1] * K, E ? In[E - 1] : In[0], &In[E]); // the shade behind it, darkest inside
		S.Fill({P(517, 700), P(1535, 700), P(1535, 790), P(560, 790), P(530, 755)}, Dark.Faded(.45));
		for (double V = 0; V < End - .001; V++) for (int Hot : {0, 1}) // the arc, white and then red; dim where the needle has not come
		{
			const double A = Hot ? std::max(V, RedAt) : V, B = Hot ? std::min(V + 1, End) : std::min({V + 1, End, RedAt}); if (B <= A) continue;
			const double A0 = Deg(A) + (A == V && V > 0 ? .5 : 0), B0 = Deg(B) - (B == V + 1 && B < End ? .5 : 0); const Ink C = Hot ? Red : White; S.Band(M, A0, B0, 459 * K, 493 * K, C.Faded(.34)); S.Band(M, A0, std::min(B0, Needle), 459 * K, 493 * K, C);
		}
		const auto Arc = [&](double A, double B, double R, double W, const Ink& C) { S.Band(M, A, B, (R - W / 2) * K, (R + W / 2) * K, C); }; Arc(From, Deg(RedAt), 511, 4, White); Arc(Deg(RedAt), To, 511, 6, Red); if (H.Rpm / 1000 > RedAt) Arc(Deg(RedAt), To, 502, 70, Red.Faded(.28));
		for (double V = 1; V <= Last; V++) { const Ink C = V > RedAt ? Red : White; S.Line({On(Deg(V), 470), On(Deg(V), 436)}, 4 * K, C); const Spot2 T = On(Deg(V), 392); S.Text(Face::Dash, T.X - 3 * K, T.Y + 17 * K, 46 * K, Whole(V), C, .5, 1, 1.6 * K, 13); }
		Say(1034, 372, 27, "RPM x1000", White, .5, .8); Say(1262, 643, 244, Whole(std::abs(H.Speed) * (U == Units::Miles ? 2.23694 : 3.6)), White, 1, 15, .8); Say(1284, 652, 44, U == Units::Miles ? "MPH" : "KM/H", White, 0, 2, U == Units::Miles ? 1 : .8);
		S.Fill({P(517, 693), P(1382, 693), P(1382, 698), P(517, 698)}, White); for (int E = 0; E < 8; E++) S.Fill({P(1382 + E * 19, 693), P(1401 + E * 19, 693), P(1401 + E * 19, 698), P(1382 + E * 19, 698)}, White.Faded(1 - (E + .5) / 8));
		S.Line({P(517, 698), P(521, 728), P(532, 752), P(544, 760), P(556, 763), P(1003, 763), P(1040, 727), P(1046, 723), P(1056, 721), P(1500, 721)}, 4 * K, White); S.Fill({P(1056, 723), P(1503, 723), P(1460, 790), P(1090, 790), P(1045, 727)}, Dark.Faded(.7)); Say(566, 742, 28, H.bManual ? "MANUAL" : "AUTO", White, 0, .8);
		// Fuel: a pump and ten bars.
		const int Left = int(std::ceil(Clamp(H.Fuel, 0, 1) * 10)); const Ink Fc = Left < 2 ? Ink{1, .165, .133, 1} : White; const auto Q = [&](double X, double Y) { return P(1101 + X, 733 + Y); }; S.Fill({Q(4, 3), Q(7, 0), Q(31, 0), Q(34, 3), Q(34, 6), Q(4, 6)}, Fc); S.Fill({Q(4, 6), Q(9, 6), Q(9, 20), Q(4, 20)}, Fc); S.Fill({Q(29, 6), Q(34, 6), Q(34, 20), Q(29, 20)}, Fc); S.Fill({Q(4, 20), Q(34, 20), Q(34, 45), Q(4, 45)}, Fc); S.Fill({Q(0, 45), Q(38, 45), Q(38, 50), Q(0, 50)}, Fc);
		S.Line({Q(35, 24), Q(39, 24), Q(43, 29), Q(43, 38), Q(47, 43), Q(51, 38), Q(51, 15), Q(41, 5)}, 4 * K, Fc); for (int I = 0; I < 10; I++) { const double X = 1190 + I * 28.5; S.Fill({P(X, 739), P(X + 20, 739), P(X + 5, 779), P(X - 15, 779)}, I >= Left ? White.Faded(.27) : Fc); }
		const std::vector<Spot2> Tile = {P(146, 778), P(268, 576), P(278, 565), P(290, 562), P(466, 562), P(482, 568), P(485, 586), P(417, 778)}; S.Fill(Tile, Dark.Faded(.8), Dark.Faded(.45), P(0, 562).Y, P(0, 778).Y); S.Line({Tile.begin(), Tile.end()}, 5 * K, White); Say(305, 613, 33, "GEAR", White, 0, 1.4); Say(318, 748, 142, H.Gear < 0 ? "R" : H.Gear ? std::to_string(H.Gear) : "N", White, .5, 9);
		S.Fill({On(Needle, 527), On(Needle + .55, 526), On(Needle + 1.18, 436), On(Needle, 429), On(Needle - 1.18, 436), On(Needle - .55, 526)}, White);
	}

	// ---- the map
	RoadMap::RoadMap(const RideMap& M) : Map(M)
	{
		const auto& P = M.Points(); for (const RoadLine& R : M.Lines()) if (!R.bLoop) for (int I : {R.From, R.From + R.Count - 1}) { bool bNew = true; for (const Spot2& Q : Meetings) bNew &= std::hypot(Q.X - double(P[size_t(I)].X), Q.Y - double(P[size_t(I)].Z)) > 25; if (bNew) Meetings.push_back({double(P[size_t(I)].X), double(P[size_t(I)].Z)}); }
	}
	double RoadMap::ToMeeting(double X, double Z) const { double D = 1e9; for (const Spot2& M : Meetings) D = std::min(D, std::hypot(M.X - X, M.Y - Z)); return D; }

	void RoadMap::Draw(Sheet& S, Spot2 Mid, double Radius, double Metres, const HudState& H) const
	{
		const double K = Radius / Metres, C = std::cos(H.Yaw), Sn = std::sin(H.Yaw), In = Radius - S.Pixel * 3; const auto To = [&](const RoadPoint& P) { const double X = double(P.X) - H.X, Z = double(P.Z) - H.Z; return Spot2{(X * C - Z * Sn) * K, (X * Sn + Z * C) * K}; }; // the way the car points is up
		S.Band(Mid, 0, 360, 0, Radius, Dark.Faded(.42)); S.Band(Mid, 0, 360, Radius - 2.2 * S.Pixel, Radius, White.Faded(.75)); std::vector<Spot2> Run; double Width = 9; const auto Flush = [&] { if (Run.size() > 1) S.Line(Run, std::max(Width * K, Radius * .028), White); Run.clear(); };
		for (const RoadLine& R : Map.Lines()) // only what lies within the circle, cut off exactly at its edge
		{
			Width = Map.Divide() > 0 || R.bDivided ? 30 : 9; const int Step = std::max(1, int(6 / double(R.Gap))); bool bHas = false; Spot2 Old; for (int I = 0; I <= R.Count - (R.bLoop ? 0 : 1); I += Step)
			{
				const Spot2 Now = To(Map.Points()[size_t(R.From + I % R.Count)]); const bool bOn = std::hypot(Now.X, Now.Y) < In; if (bHas) { const bool bWas = std::hypot(Old.X, Old.Y) < In; if (bOn != bWas) { double A = 0, B = 1; for (int N = 0; N < 18; N++) { const double T = (A + B) / 2; if ((std::hypot(Mix(Old.X, Now.X, T), Mix(Old.Y, Now.Y, T)) < In) == bWas) A = T; else B = T; } const Spot2 E{Mid.X + Mix(Old.X, Now.X, A), Mid.Y + Mix(Old.Y, Now.Y, A)}; Run.push_back(E); if (!bOn) Flush(); } }
				if (bOn) Run.push_back({Mid.X + Now.X, Mid.Y + Now.Y});
				Old = Now; bHas = true; if (const double Away = (std::hypot(Now.X, Now.Y) - Radius) / K - 30; Away > 60) { I = std::max(I, std::min(I + int(Away / (double(R.Gap) * 1.2) / Step) * Step, R.Count - 1 - Step)); bHas = false; } // nothing of it can be in the circle before that
			}
			Flush();
		}
		for (const auto& P : H.Police) { const double X = P[0] - H.X, Z = P[1] - H.Z; Spot2 At{(X * C - Z * Sn) * K, (X * Sn + Z * C) * K}; const double Far = std::hypot(At.X, At.Y); if (Far > In * .93) { if (Far > In * 4) continue; At.X *= In * .93 / Far; At.Y *= In * .93 / Far; } S.Band({Mid.X + At.X, Mid.Y + At.Y}, 0, 360, 0, Radius * .085, White); S.Band({Mid.X + At.X, Mid.Y + At.Y}, 0, 360, 0, Radius * .064, std::fmod(H.Time, .5) < .25 ? Ink{1, .23, .19, 1} : Ink{.23, .48, 1, 1}); } // a police car close by, at the rim when it is further off
		for (const HudMate& P : H.Mates) // friends: an arrow the way their car points, on the rim however far off they are
		{
			const double X = P.X - H.X, Z = P.Z - H.Z; Spot2 At{(X * C - Z * Sn) * K, (X * Sn + Z * C) * K}; const double Far = std::hypot(At.X, At.Y); const bool bRim = Far > In * .88; double Turn = H.Yaw - P.Yaw; if (bRim) { At.X *= In * .88 / Far; At.Y *= In * .88 / Far; Turn = std::atan2(At.X, -At.Y); }
			const double Q = Radius * (bRim ? .085 : .105), Cs = std::cos(Turn), Si = std::sin(Turn); const auto At_ = [&](double Sx, double Sy) { return Spot2{Mid.X + At.X + (Sx * Cs - Sy * Si) * Q, Mid.Y + At.Y + (Sx * Si + Sy * Cs) * Q}; }; const Ink I{double(P.Paint >> 16 & 255) / 255, double(P.Paint >> 8 & 255) / 255, double(P.Paint & 255) / 255, 1};
			S.Line({At_(0, -1.25), At_(1, 1), At_(0, .5), At_(-1, 1)}, S.Pixel * 4.5, White, true); S.Fill({At_(0, -1.25), At_(1, 1), At_(0, .5)}, I); S.Fill({At_(0, -1.25), At_(0, .5), At_(-1, 1)}, I);
		}
		if (H.bFinish) { const double X = H.Fx - H.X, Z = H.Fz - H.Z, Fu = Radius * .085; Spot2 At{(X * C - Z * Sn) * K, (X * Sn + Z * C) * K}; if (const double Far = std::hypot(At.X, At.Y); Far > In * .84) { At.X *= In * .84 / Far; At.Y *= In * .84 / Far; } At.X += Mid.X; At.Y += Mid.Y; S.Line({{At.X, At.Y}, {At.X, At.Y - 3 * Fu}}, .42 * Fu, White); for (int Q = 0; Q < 8; Q++) S.Box(At.X + Q % 4 * .72 * Fu, At.Y - (3 - Q / 4 * .72) * Fu, .74 * Fu, .74 * Fu, (Q + Q / 4) % 2 ? Dark : White); } // the finish of a race, at the rim while it is further off
		const double A = Radius * .11; S.Line({{Mid.X, Mid.Y - A * 1.25}, {Mid.X + A, Mid.Y + A}, {Mid.X, Mid.Y + A * .5}, {Mid.X - A, Mid.Y + A}}, S.Pixel * 4, Dark, true); S.Fill({{Mid.X, Mid.Y - A * 1.25}, {Mid.X + A, Mid.Y + A}, {Mid.X, Mid.Y + A * .5}}, Orange); S.Fill({{Mid.X, Mid.Y - A * 1.25}, {Mid.X, Mid.Y + A * .5}, {Mid.X - A, Mid.Y + A}}, Orange);
		const double N = Radius * .86; const Spot2 No{Mid.X + Sn * N, Mid.Y - C * N}; S.Text(Face::Strong, No.X, No.Y + Radius * .06, Radius * .17, "N", White.Faded(.9), .5);
	}

	void Hud::Draw(Sheet& S, const HudState& H, const Choices& C, const RoadMap* Roads, double Dt)
	{
		const double Edge = S.High * .0185, K = std::min(S.Wide * .26, S.High * .462) / 1430 * C.Gauge; if (Rpm_ < 0) { Rpm_ = H.Rpm; Speed_ = H.Speed; } Rpm_ += (H.Rpm - Rpm_) * (1 - std::exp(-Dt * 32)); Speed_ += (H.Speed - Speed_) * (1 - std::exp(-Dt * 18));
		if (!H.bInside || C.bGaugeInside) { const double In = C.Measure == Units::Miles ? 2.23694 : 3.6; HudState Q = H; Q.Rpm = Rpm_; Q.Speed = Says_.Of(std::abs(Speed_) * In) / In; S.bEven = true; Gauge(S, S.Wide - Edge, S.High - S.High * .013, K, Q, C.Measure); S.bEven = false; } // as large and where it is in the browser game
		bool bMate = false; for (const HudMate& M : H.Mates) bMate |= std::hypot(M.X - H.X, M.Z - H.Z) < 3000; const bool bMap = Roads && (C.Map == MapWhen::Always || (C.Map == MapWhen::Auto && (H.Time < 10 || !H.Police.empty() || bMate || Roads->ToMeeting(H.X, H.Z) < 260))); MapShown = Clamp(MapShown + (bMap ? 1 : -1) * Dt / .5, 0, 1); if (Roads && MapShown > 0) { const double R = S.High * .105; S.Fade = MapShown; Roads->Draw(S, {Edge + R, S.High - Edge - R}, R, 260, H); S.Fade = 1; }
		const double Help = Clamp(H.Time / .4, 0, 1) * Clamp((9 - H.Time) / 1.2, 0, 1); if (Help <= 0) return;
		S.Fade = Help; const std::vector<std::pair<const char*, const char*>> Keys = H.bPad ? std::vector<std::pair<const char*, const char*>>{{"RT LT", "Drive"}, {"A", "Handbrake"}, {"Y", "View"}, {"Menu", "Menu"}} : std::vector<std::pair<const char*, const char*>>{{"W A S D", "Drive"}, {"Space", "Handbrake"}, {"C", "View"}, {"L", "Lights"}, {"P", "Photo"}, {"Esc", "Menu"}};
		const double Size = S.High * .021, Gap = Size * 1.3; double W = -Gap; for (const auto& [A, B] : Keys) W += Sheet::Width(Face::Strong, Size, A) + Size * .9 + Sheet::Width(Face::Plain, Size, B) + Gap; double X = (S.Wide - W) / 2; const double Y = S.High * .115; // high up, where nothing else is
		for (const auto& [A, B] : Keys) { const double Wa = Sheet::Width(Face::Strong, Size, A); S.Box(X, Y - Size * .98, Wa + Size * .5, Size * 1.32, Dark.Faded(.62), Size * .18); S.Text(Face::Strong, X + Size * .25, Y, Size, A, White); X += Wa + Size * .75; X += S.Text(Face::Plain, X, Y, Size, B, White, 0, 1) + Size * .15 + Gap; }
		S.Fade = 1;
	}
}
