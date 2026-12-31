#include "UI/FootView.h"
#include <array>
#include <cmath>
#include <cstdio>
#include "Casino/Club.h"

namespace Ride
{
	static const Ink White{1, 1, 1, 1}, Dark{.02, .024, .03, 1}, Orange{1, .38, .16, 1}, Yellow{1, .82, .2, 1}; static double Soft(double T) { T = Clamp(T, 0, 1); return T * T * (3 - 2 * T); }

	void FootView::Draw(Sheet& S, const FootState& F, double Dt)
	{
		if (F.Big) { Dials(S, F, Dt); Note(S, F); return; }
		if (F.Held && F.Held->Taken != WasTaken) { Bump = F.Held->Taken > WasTaken ? 1 : 0; WasTaken = F.Held->Taken; } Bump = std::max(0.0, Bump - Dt / .45);
		if (F.Held && F.Held->Out()) { if (F.Held->Close() > .5) Finder(S, F); else if (!bSolid) Slab(S, F); }
		Words(S, F, Dt); Talk(S, F, Dt); Note(S, F);
	}

	// A few words low in the middle: the key, and what it does.
	void FootView::Words(Sheet& S, const FootState& F, double Dt)
	{
		const double U = S.High / 100, Size = 2.5 * U; Shown = Clamp(Shown + (F.Prompt.empty() && F.Also.empty() ? -1 : 1) * Dt / .18, 0, 1); if (!F.Prompt.empty() || !F.Also.empty()) Last = {{{F.Key, F.Prompt}, {F.AlsoKey, F.Also}}}; if (Shown <= 0) return; const double E = Soft(Shown); S.Fade = E;
		double Y = S.High - (17 + 1.5 * (E - 1)) * U; for (const auto& [K, T] : Last) if (!T.empty()) { const double Kw = Sheet::Width(Face::Strong, Size, K) + 1.7 * U, W = Kw + 1.2 * U + Sheet::Width(Face::Plain, Size, T) + 2 * U, X = S.Wide / 2 - W / 2; S.Box(X, Y, W, 5 * U, Dark.Faded(.62), .8 * U); S.Box(X + .7 * U, Y + .75 * U, Kw, 3.5 * U, White.Faded(.95), .5 * U); S.Text(Face::Strong, X + .7 * U + Kw / 2, Y + 3.4 * U, Size, K, Dark, .5); S.Text(Face::Plain, X + Kw + 1.9 * U, Y + 3.4 * U, Size, T, White); Y += 5.6 * U; }
		S.Fade = 1;
	}

	// A short list to choose from, just above the words at the bottom; what people say, as in a film; and the wallet, up on the right.
	void FootView::Talk(Sheet& S, const FootState& F, double Dt)
	{
		const double U = S.High / 100; Listed = Clamp(Listed + (F.Choices.empty() ? -1 : 1) * Dt / .16, 0, 1); if (!F.Choices.empty()) { if (Were.empty()) Mark = F.Chosen; Were = F.Choices; Mark += (F.Chosen - Mark) * (1 - std::exp(-Dt * 18)); } else if (Listed <= 0) Were.clear();
		if (Listed > 0 && !Were.empty())
		{
			const double E = Soft(Listed), Row = 4.6 * U, N = double(Were.size()); double W = 30 * U; for (const auto& [A, B] : Were) W = std::max(W, Sheet::Width(Face::Plain, 2.5 * U, A) + Sheet::Width(Face::Strong, 2.5 * U, B) + 9 * U);
			const double X = S.Wide / 2 - W / 2 + (1 - E) * 2 * U, Y = S.High - 21 * U - N * Row; S.Fade = E; S.Box(X, Y - .8 * U, W, N * Row + 1.6 * U, Dark.Faded(.66), 1.1 * U); S.Box(X + .8 * U, Y + Mark * Row + .2 * U, W - 1.6 * U, Row - .4 * U, White.Faded(.94), .7 * U); S.Box(X + .8 * U, Y + Mark * Row + .9 * U, .45 * U, Row - 1.8 * U, Orange, .2 * U);
			for (size_t I = 0; I < Were.size(); I++) { const double On = Clamp(1 - std::abs(double(I) - Mark), 0, 1); const Ink C{Mix(White.R, Dark.R, On), Mix(White.G, Dark.G, On), Mix(White.B, Dark.B, On), 1}; const double Yt = Y + double(I) * Row + 3.15 * U; S.Text(Face::Plain, X + 2.4 * U, Yt, 2.5 * U, Were[I].first, C); S.Text(Face::Strong, X + W - 2.2 * U, Yt, 2.5 * U, Were[I].second, C, 1); }
			S.Fade = 1;
		}
		double Y = S.High - 8.5 * U; for (size_t I = F.Spoken.size(); I-- > 0;) { const auto& [Who, Says] = F.Spoken[I]; const double Wn = Sheet::Width(Face::Strong, 2.3 * U, Who) + 1.2 * U, W = Wn + Sheet::Width(Face::Plain, 2.5 * U, Says), X = S.Wide / 2 - W / 2; S.Box(X - 1.4 * U, Y - 2.75 * U, W + 2.8 * U, 3.9 * U, Dark.Faded(.5), .6 * U); S.Text(Face::Strong, X, Y, 2.3 * U, Who, Yellow); S.Text(Face::Plain, X + Wn, Y, 2.5 * U, Says, White); Y -= 4.4 * U; }
		if (!F.Cash.empty()) { const double W = Sheet::Width(Face::Strong, 3 * U, F.Cash); S.Box(S.Wide - W - 8.2 * U, 5 * U, W + 4.2 * U, 5 * U, Dark.Faded(.55), .8 * U); S.Text(Face::Strong, S.Wide - 6.1 * U, 8.6 * U, 3 * U, F.Cash, {.62, .92, .58, 1}, 1); }
	}

	// The lens buttons, the ring to press and the little picture of the last one, laid along the phone's lower end. Shared by the phone in the hand and the one before the eyes.
	static void Buttons(Sheet& S, const Phone& P, double X, double Y, double Long, double U, bool bDown, double Bump)
	{
		// Along: the way the buttons lie, X to the right when upright, down when the phone is held sideways.
		const auto At = [&](double Along, double Off) { return bDown ? Spot2{X + Off, Y + Along} : Spot2{X + Along, Y + Off}; }; static const char* const N[] = {".5", "1x", "2", "5"};
		if (!P.Selfie()) for (int I = 0; I < 4; I++) { const Spot2 C = At(Long / 2 + (I - 1.5) * 4.6 * U, 0); const bool bOn = I == P.Lens(); S.Band(C, 0, 360, 0, (bOn ? 2 : 1.6) * U, Dark.Faded(.55)); S.Text(Face::Strong, C.X, C.Y + .62 * U, (bOn ? 1.75 : 1.45) * U, N[I], bOn ? Yellow : White, .5); }
		else { const Spot2 C = At(Long / 2, 0); S.Text(Face::Strong, C.X, C.Y + .6 * U, 1.6 * U, "SELFIE", Yellow, .5); }
		const Spot2 R = At(Long / 2, 6.6 * U); const double Press = P.Flash() > 0 ? .84 : 1; S.Band(R, 0, 360, 3 * U, 3.35 * U, White); S.Band(R, 0, 360, 0, 2.7 * U * Press, P.Countdown() > 0 ? Orange : White);
		const Spot2 L = At(bDown ? Long * .86 : Long * .14, 6.6 * U); const double Big = (1.9 + .5 * Bump) * U; S.Box(L.X - Big, L.Y - Big, 2 * Big, 2 * Big, P.Taken ? White.Faded(.9) : White.Faded(.18), .5 * U); if (P.Taken) S.Text(Face::Strong, L.X, L.Y + .75 * U, 2 * U, std::to_string(P.Taken), Dark, .5);
		const Spot2 Q = At(bDown ? Long * .14 : Long * .86, 6.6 * U); S.Band(Q, 0, 360, 0, 1.9 * U, White.Faded(.18)); S.Line({{Q.X - .9 * U, Q.Y - .35 * U}, {Q.X + .7 * U, Q.Y - .35 * U}, {Q.X + .2 * U, Q.Y - .9 * U}}, .22 * U, White); S.Line({{Q.X + .9 * U, Q.Y + .35 * U}, {Q.X - .7 * U, Q.Y + .35 * U}, {Q.X - .2 * U, Q.Y + .9 * U}}, .22 * U, White); // turns it round
	}

	// ---- The casino's page on the phone: the card, all in all, the best win and the favorite game.
	static std::string Sum(double V) { V = std::round(std::abs(V)); if (V >= 1e7) { const int K = V >= 1e12 ? 2 : V >= 1e9; const double Of = std::floor(V / std::array{1e5, 1e8, 1e11}[size_t(K)]) / 10; char L[40]; std::snprintf(L, sizeof L, Of == std::floor(Of) ? "$%.0f%c" : "$%.1f%c", Of, "MBT"[K]); return L; } std::string T = std::to_string((long long)V); for (int I = int(T.size()) - 3; I > 0; I -= 3) T.insert(size_t(I), ","); return "$" + T; }
	CasinoPage PageOf(double Played, const std::string& Tally)
	{
		using namespace Casino; CasinoPage P; class Tally T; T.Read(Tally); const auto A = T.All(); const Level L = LevelOf(Played); P.Level = int(L); P.Card = std::string(LevelName(L)) + (L == Level::Guest ? "" : " card"); const auto Signed = [](double V) { return (V < 0 ? "-" : V > 0 ? "+" : "") + Sum(V); };
		if (L == Level::Black) { P.Share = 1; P.Next = "The highest card there is"; P.Gives = LevelGives(L); } else { const double From = LevelFrom[size_t(L)], To = LevelFrom[size_t(L) + 1]; P.Share = Clamp((Played - From) / (To - From), 0, 1); P.Next = Sum(std::ceil(To - Played)) + " more in bets to " + LevelName(Level(int(L) + 1)); P.Gives = LevelGives(Level(int(L) + 1)); } if (!P.Gives.empty()) P.Gives[0] = char(std::toupper(P.Gives[0]));
		P.bPlayed = A.Times > 0 || A.Won > 0 || A.Lost > 0; P.bUp = A.Won >= A.Lost; P.Net = Signed(A.Won - A.Lost); P.Won = Sum(A.Won); P.Lost = Sum(A.Lost); if (const int B = T.BestAt(); B >= 0) { P.Best = Sum(A.Best); P.BestAt = Tally::Name(B); } if (const int F = T.Favorite(); F >= 0) { P.Favorite = Tally::Name(F); const std::string N = Sum(T.Is[size_t(F)].Times).substr(1); P.Times = N == "1" ? "Played once" : "Played " + N + " times"; }
		for (int K = 0; K < Tally::Games; K++) if (const auto& O = T.Is[size_t(K)]; O.Times > 0 || O.Won > 0 || O.Lost > 0) P.Rows.push_back({Tally::Name(K), Signed(O.Won - O.Lost), O.Times < 1 ? "" : O.Times < 2 ? "once" : Sum(O.Times).substr(1) + " times", O.Won >= O.Lost}); return P;
	}
	void FootView::Page(Sheet& S, const FootState& F, double X, double Y, double W, double H, double U)
	{
		using Fc = Ride::Face; const CasinoPage& P = F.Casino; const Ink Good{.56, .86, .60, 1}, Bad{.93, .55, .48, 1}, Pale = White.Faded(.62), Block{.105, .11, .12, 1}; const double L = X + 2 * U, R = X + W - 2 * U, Wide_ = R - L; const auto Fit = [](Fc A, double Size, const std::string& T, double Room) { return Size * std::min(1., Room / std::max(1., Sheet::Width(A, Size, T))); };
		S.Text(Fc::Strong, L, Y + 10.2 * U, 4 * U, "Casino", White);
		// The card itself, in its own metal.
		static const Ink Top[] = {{.20, .23, .27, 1}, {.80, .82, .85, 1}, {.88, .70, .36, 1}, {.13, .13, .14, 1}}, Low[] = {{.11, .13, .16, 1}, {.52, .55, .59, 1}, {.58, .41, .16, 1}, {.03, .03, .035, 1}}; const size_t Lv = size_t(std::clamp(P.Level, 0, 3)); const Ink On = Lv == 1 || Lv == 2 ? Ink{.07, .06, .05, 1} : White; const double Cy = Y + 12.4 * U, Ch = 15 * U, Rd = 1.4 * U; std::vector<Spot2> Ring; for (int Q = 0; Q < 4; Q++) for (int I = 0; I <= 8; I++) { const double A = (Q + I / 8.) * Pi / 2; Ring.push_back({(Q == 0 || Q == 3 ? R - Rd : L + Rd) + Rd * std::cos(A), (Q < 2 ? Cy + Ch - Rd : Cy + Rd) + Rd * std::sin(A)}); }
		S.Fill(Ring, Top[Lv], Low[Lv], Cy, Cy + Ch); if (Lv == 3) S.Line(Ring, .12 * U, Ink{.75, .62, .36, .8}, true); S.Text(Fc::Strong, L + 2 * U, Cy + 5.2 * U, 4 * U, P.Card, On); S.Text(Fc::Plain, L + 2 * U, Cy + 8.4 * U, Fit(Fc::Plain, 2.05 * U, P.Next, Wide_ - 4 * U), P.Next, On.Faded(.85)); S.Box(L + 2 * U, Cy + 11.4 * U, Wide_ - 4 * U, .9 * U, On.Faded(.22), .45 * U); if (P.Share > 0) S.Box(L + 2 * U, Cy + 11.4 * U, std::max(.9 * U, (Wide_ - 4 * U) * P.Share), .9 * U, On, .45 * U);
		if (!P.Gives.empty()) { const std::string G = (P.Level < 3 ? "Then: " : "") + P.Gives; S.Text(Fc::Plain, L, Cy + Ch + 2.7 * U, Fit(Fc::Plain, 1.9 * U, G, Wide_), G, Pale); } double Q = Cy + Ch + 4.6 * U;
		if (!P.bPlayed) { S.Box(L, Q, Wide_, 10 * U, Block, 1.2 * U); S.Text(Fc::Strong, X + W / 2, Q + 4.6 * U, 2.4 * U, "Nothing played yet", White, .5); S.Text(Fc::Plain, X + W / 2, Q + 7.4 * U, 1.9 * U, "Your wins and losses show up here", Pale, .5); }
		else
		{
			S.Box(L, Q, Wide_, 10.2 * U, Block, 1.2 * U); S.Text(Fc::Plain, L + 1.6 * U, Q + 2.9 * U, 1.9 * U, "All in all", Pale); S.Text(Fc::Strong, L + 1.6 * U, Q + 7.6 * U, Fit(Fc::Strong, 4.8 * U, P.Net, Wide_ * .56), P.Net, P.bUp ? Good : Bad); S.Text(Fc::Plain, R - 1.6 * U, Q + 2.6 * U, 1.7 * U, "Won", Pale, 1); S.Text(Fc::Strong, R - 1.6 * U, Q + 4.7 * U, 2 * U, P.Won, White, 1); S.Text(Fc::Plain, R - 1.6 * U, Q + 6.8 * U, 1.7 * U, "Lost", Pale, 1); S.Text(Fc::Strong, R - 1.6 * U, Q + 8.8 * U, 2 * U, P.Lost, White, 1); Q += 11 * U;
			const double Half = (Wide_ - .8 * U) / 2; for (int I = 0; I < 2; I++) { const double Bx = L + I * (Half + .8 * U); const std::string &A = I ? P.Favorite : P.Best, &B = I ? P.Times : P.BestAt; S.Box(Bx, Q, Half, 8.8 * U, Block, 1.2 * U); S.Text(Fc::Plain, Bx + 1.4 * U, Q + 2.6 * U, 1.7 * U, I ? "Favorite game" : "Biggest win", Pale); S.Text(Fc::Strong, Bx + 1.4 * U, Q + 5.5 * U, Fit(Fc::Strong, 2.7 * U, A.empty() ? "None yet" : A, Half - 2.8 * U), A.empty() ? "None yet" : A, White); S.Text(Fc::Plain, Bx + 1.4 * U, Q + 7.7 * U, Fit(Fc::Plain, 1.7 * U, B, Half - 2.8 * U), B, Pale); } Q += 9.9 * U;
			for (const CasinoPage::Row& O : P.Rows) { S.Text(Fc::Plain, L, Q + 1.9 * U, 2 * U, O.Game, White.Faded(.9)); S.Text(Fc::Strong, R, Q + 1.9 * U, 2 * U, O.Net, O.bUp ? Good : Bad, 1); S.Text(Fc::Plain, L + 18.5 * U, Q + 1.9 * U, 1.8 * U, O.Times, Pale, 1); Q += 2.75 * U; }
		}
		(void)H;
	}

	// Corners round what it is sharp on, thirds, and the countdown, over a picture.
	static void Marks(Sheet& S, const Phone& P, const FootState& F, double X, double Y, double W, double H, double U)
	{
		for (int I = 1; I < 3; I++) { S.Box(X + W * I / 3, Y, std::max(1.0, .08 * U), H, White.Faded(.22)); S.Box(X, Y + H * I / 3, W, std::max(1.0, .08 * U), White.Faded(.22)); }
		if (P.Look > 0) { const std::string N = Looks()[size_t(P.Look)].Name; const double Tw = Sheet::Width(Face::Strong, 1.5 * U, N) + 1.6 * U; S.Box(X + W / 2 - Tw / 2, Y + 1 * U, Tw, 2.5 * U, Dark.Faded(.5), 1.2 * U); S.Text(Face::Strong, X + W / 2, Y + 2.75 * U, 1.5 * U, N, White, .5); }
		if (P.Countdown() > 0) { const double T = P.Countdown() - std::floor(P.Countdown()); S.Text(Face::Strong, X + W / 2, Y + H / 2 + 3.6 * U, (9 + 3 * T) * U, std::to_string(int(std::ceil(P.Countdown()))), White.Faded(.55 + .45 * T), .5); }
		else if (!P.Selfie()) { const double R = 3.2 * U, L = 1 * U, Cx = X + W / 2, Cy = Y + H / 2; for (const int A : {-1, 1}) for (const int B : {-1, 1}) S.Line({{Cx + A * R, Cy + B * (R - L)}, {Cx + A * R, Cy + B * R}, {Cx + A * (R - L), Cy + B * R}}, .16 * U, Yellow.Faded(.85)); }
		if (F.bCasino && P.Close() < .5 && !(P.Countdown() > 0)) { const std::string T = "Casino"; const double Tw = Sheet::Width(Face::Plain, 1.7 * U, T) + 4.8 * U, Bx = X + W / 2 - Tw / 2, By = Y + H - 3.9 * U; S.Box(Bx, By, Tw, 2.9 * U, Dark.Faded(.6), 1.45 * U); S.Text(Face::Strong, Bx + 1.2 * U, By + 2.05 * U, 1.7 * U, "B", Yellow); S.Text(Face::Plain, Bx + 3.4 * U, By + 2.05 * U, 1.7 * U, T, White); }
		if (P.Flash() > .35) S.Box(X, Y, W, H, Ink{0, 0, 0, 1});
	}

	// The phone in the hand: it comes up from below, turns upright or sideways, and shows what its camera sees.
	void FootView::Slab(Sheet& S, const FootState& F)
	{
		const Phone& P = *F.Held; const double U = S.High / 100, E = Soft(P.Raise()), A = P.Across(), Fade = Clamp(1 - P.Close() * 2.2, 0, 1); const bool bWide = A > .5; const double Squeeze = 1 - .06 * std::sin(Pi * A), Long = 74 * U * Squeeze, Short = 36 * U * Squeeze; if (Fade <= 0) return;
		const double W = bWide ? Long : Short, H = bWide ? Short : Long, X = bWide ? S.Wide / 2 - W / 2 + 12 * U : S.Wide * .60, Y = S.High - (H + 4 * U) * E + (1 - E) * 6 * U + std::sin(Pi * A) * 2 * U; S.Fade = Clamp(E * 3, 0, 1) * Fade; const double R = 4.4 * U;
		S.Box(X - 1.6 * U, Y - .6 * U, W + 3.2 * U, H + 3.6 * U, Ink{0, 0, 0, .22}, R + 1.6 * U); S.Box(X - .75 * U, Y - .75 * U, W + 1.5 * U, H + 1.5 * U, Ink{.36, .37, .39, 1}, R + .7 * U); S.Box(X - .55 * U, Y - .55 * U, W + 1.1 * U, H + 1.1 * U, Ink{.10, .105, .115, 1}, R + .5 * U); S.Box(X, Y, W, H, Ink{.012, .012, .014, 1}, R); // shadow, a metal edge, the frame, black glass
		if (P.Paged() && !bWide) { Page(S, F, X, Y, W, H, U); S.Box(X + W / 2 - 4 * U, Y + 1.5 * U, 8 * U, 2.3 * U, Ink{0, 0, 0, 1}, 1.15 * U); S.Text(Face::Strong, X + 4.6 * U, Y + 3.4 * U, 1.7 * U, F.Clock, White.Faded(.9)); S.Box(X + W / 2 - 6 * U, Y + H - 1.6 * U, 12 * U, .5 * U, White.Faded(.8), .25 * U); S.Fade = 1; return; }
		const double Shape = LiveShape(A), Pw = bWide ? (H - 1.6 * U) * Shape : W, Ph = bWide ? H - 1.6 * U : W / Shape, Px = bWide ? X + 10 * U : X, Py = bWide ? Y + .8 * U : Y + 11 * U; const Ink Lit{1, 1, 1, Clamp((P.Raise() - .3) * 3, 0, 1)};
		if (F.bLive) S.Picture(LivePicture, Px, Py, Pw, Ph, Lit, P.Selfie() ? Spot2{1, 0} : Spot2{0, 0}, P.Selfie() ? Spot2{0, 1} : Spot2{1, 1}); else S.Box(Px, Py, Pw, Ph, Ink{.16, .17, .19, Lit.A}); // a selfie shows as in a mirror
		Marks(S, P, F, Px, Py, Pw, Ph, U);
		if (bWide) { S.Band({X + 3.1 * U, Y + H / 2}, 0, 360, 0, .75 * U, Ink{.05, .055, .07, 1}); S.Text(Face::Strong, X + 5.4 * U, Y + 3.4 * U, 1.6 * U, F.Clock, White.Faded(.85), .5); if (P.bTimer) S.Text(Face::Strong, X + 5.4 * U, Y + H - 2.2 * U, 1.7 * U, "3s", Yellow, .5); if (P.Lit()) S.Text(Face::Strong, X + 5.4 * U, Y + H - 5 * U, 1.7 * U, "LIGHT", Yellow, .5); Buttons(S, P, Px + Pw + 3.2 * U, Y, H, U, true, Bump); }
		else { S.Box(X + W / 2 - 4 * U, Y + 1.5 * U, 8 * U, 2.3 * U, Ink{0, 0, 0, 1}, 1.15 * U); S.Text(Face::Strong, X + 4.6 * U, Y + 3.4 * U, 1.7 * U, F.Clock, White.Faded(.9)); S.Box(X + W - 7.4 * U, Y + 2.1 * U, 2.9 * U, 1.35 * U, White.Faded(.85), .4 * U); S.Text(Face::Plain, X + W / 2, Y + 8 * U, 1.7 * U, F.Place, White.Faded(.8), .5); if (P.bTimer) S.Text(Face::Strong, X + 3 * U, Y + 8 * U, 1.7 * U, "3s", Yellow); if (P.Lit()) S.Text(Face::Strong, X + W - 3 * U, Y + 8 * U, 1.7 * U, "LIGHT", Yellow, 1); Buttons(S, P, X, Py + Ph + 3.3 * U, W, U, false, Bump); S.Box(X + W / 2 - 6 * U, Y + H - 1.6 * U, 12 * U, .5 * U, White.Faded(.8), .25 * U); }
		S.Fade = 1;
	}

	void FootView::Face(Sheet& S, const FootState& F, double Bump_, bool bSideways)
	{
		const Phone& P = *F.Held; const double W = S.Wide, H = S.High, U = (bSideways ? H : W) / 36, Shape = LiveShape(bSideways ? 1 : 0); S.Fade = 1; S.Box(0, 0, W, H, Ink{0, 0, 0, 1}); if (P.Raise() < .2) return;
		if (P.Paged() && !bSideways) { Page(S, F, 0, 0, W, H, U); S.Box(W / 2 - 5.6 * U, 1.4 * U, 11.2 * U, 3.3 * U, Ink{0, 0, 0, 1}, 1.65 * U); S.Text(Ride::Face::Strong, 5.6 * U, 4 * U, 2 * U, F.Clock, White.Faded(.92), .5); S.Box(W - 7.8 * U, 2.35 * U, 3.3 * U, 1.6 * U, White.Faded(.9), .45 * U); S.Box(W / 2 - 6.5 * U, H - 1.5 * U, 13 * U, .55 * U, White.Faded(.85), .27 * U); return; }
		const double Pw = bSideways ? H * Shape : W, Ph = bSideways ? H : W / Shape, Px = bSideways ? 11 * U : 0, Py = bSideways ? 0 : 11.5 * U; if (F.bLive) S.Picture(LivePicture, Px, Py, Pw, Ph, Ink{1, 1, 1, 1}, P.Selfie() ? Spot2{1, 0} : Spot2{0, 0}, P.Selfie() ? Spot2{0, 1} : Spot2{1, 1}); Marks(S, P, F, Px, Py, Pw, Ph, U);
		if (bSideways) { S.Box(1.4 * U, H / 2 - 5.6 * U, 3.3 * U, 11.2 * U, Ink{0, 0, 0, 1}, 1.65 * U); S.Text(Ride::Face::Strong, 7.6 * U, 3.6 * U, 1.9 * U, F.Clock, White.Faded(.9), .5); if (P.bTimer) S.Text(Ride::Face::Strong, 7.6 * U, H - 2.4 * U, 1.9 * U, "3s", Yellow, .5); if (P.Lit()) S.Text(Ride::Face::Strong, 7.6 * U, H - 5.4 * U, 1.6 * U, "LIGHT", Yellow, .5); Buttons(S, P, Px + Pw + 3.6 * U, 0, H, U * 1.12, true, Bump_); }
		else { S.Box(W / 2 - 5.6 * U, 1.4 * U, 11.2 * U, 3.3 * U, Ink{0, 0, 0, 1}, 1.65 * U); S.Text(Ride::Face::Strong, 5.6 * U, 4 * U, 2 * U, F.Clock, White.Faded(.92), .5); S.Box(W - 7.8 * U, 2.35 * U, 3.3 * U, 1.6 * U, White.Faded(.9), .45 * U); S.Text(Ride::Face::Plain, W / 2, 8.8 * U, 1.9 * U, F.Place, White.Faded(.85), .5); if (P.bTimer) S.Text(Ride::Face::Strong, 3 * U, 8.8 * U, 1.9 * U, "3s", Yellow); if (P.Lit()) S.Text(Ride::Face::Strong, W - 3 * U, 8.8 * U, 1.6 * U, "LIGHT", Yellow, 1); Buttons(S, P, 0, Py + Ph + 3.9 * U, W, U * 1.12, false, Bump_); S.Box(W / 2 - 6.5 * U, H - 1.5 * U, 13 * U, .55 * U, White.Faded(.85), .27 * U); }
	}

	// Eyes close to the screen: the whole view is the picture, with black at its sides where it is narrower.
	void FootView::Finder(Sheet& S, const FootState& F)
	{
		const Phone& P = *F.Held; const double U = S.High / 100, Shape = LiveShape(P.Across()), W = std::min(S.Wide, S.High * Shape), X = (S.Wide - W) / 2, On = Clamp(P.Close() * 2 - 1, 0, 1); S.Fade = On; if (X > .5) { S.Box(0, 0, X, S.High, Ink{0, 0, 0, 1}); S.Box(X + W, 0, X, S.High, Ink{0, 0, 0, 1}); }
		Marks(S, P, F, X, 0, W, S.High, U * 1.3); const double Bx = std::min(S.Wide - 13 * U, X + W + 3 * U); Buttons(S, P, Bx, S.High * .5 - 20 * U, 40 * U, U * 1.15, true, Bump); S.Text(Face::Strong, std::max(4 * U, X - 8 * U), 7 * U, 2.4 * U, F.Clock, White.Faded(.85), .5); if (P.bTimer) S.Text(Face::Strong, std::max(4 * U, X - 8 * U), 12 * U, 2.2 * U, "3s", Yellow, .5); S.Fade = 1;
	}

	void FootView::Dials(Sheet& S, const FootState& F, double Dt)
	{
		const PhotoCamera& C = *F.Big; const double U = S.High / 100, Shape = Shapes()[size_t(C.Now.Shape)].Wide; if (Shape > 0) // what will not be in the picture is dark
		{
			const double Ws = S.Wide / S.High; if (Shape < Ws) { const double W = S.High * Shape, X = (S.Wide - W) / 2; S.Box(0, 0, X, S.High, Ink{0, 0, 0, .86}); S.Box(X + W, 0, X, S.High, Ink{0, 0, 0, .86}); } else { const double H = S.Wide / Shape, Y = (S.High - H) / 2; if (Y > .5) { S.Box(0, 0, S.Wide, Y, Ink{0, 0, 0, .86}); S.Box(0, Y + H, S.Wide, Y, Ink{0, 0, 0, .86}); } }
		}
		if (!F.bPanel) return;
		const double Pw = Shape > 0 ? std::min(S.Wide, S.High * Shape) : S.Wide, Ph = Shape > 0 ? std::min(S.High, S.Wide / Shape) : S.High, Px = (S.Wide - Pw) / 2, Py = (S.High - Ph) / 2; if (C.bLines) for (int I = 1; I < 3; I++) { S.Box(Px + Pw * I / 3, Py, std::max(1.0, .08 * U), Ph, White.Faded(.2)); S.Box(Px, Py + Ph * I / 3, Pw, std::max(1.0, .08 * U), White.Faded(.2)); }
		const double R = 2.6 * U; for (const int A : {-1, 1}) for (const int B : {-1, 1}) S.Line({{S.Wide / 2 + A * R, S.High / 2 + B * (R - .8 * U)}, {S.Wide / 2 + A * R, S.High / 2 + B * R}, {S.Wide / 2 + A * (R - .8 * U), S.High / 2 + B * R}}, .14 * U, C.bAuto ? Yellow.Faded(.8) : White.Faded(.6));
		// The dials down the right side, as on the back of a camera: the one that is on stands out.
		const int Many = int(Dial::Count); const double Row = 5.6 * U, Wide_ = 40 * U, X = S.Wide - Wide_ - 5 * U, Y = S.High / 2 - Many * Row / 2; Slid += (double(C.On) - Slid) * (1 - std::exp(-Dt * 16)); const Ink None = Dark.Faded(0), Side = Dark.Faded(.72); S.Shade(X - 14 * U, 0, 14 * U, S.High, None, Side, None, Side); S.Shade(X, 0, S.Wide - X, S.High, Side, Side, Side, Side);
		S.Shade(X, Y + Slid * Row, Wide_, Row, White.Faded(.16), White.Faded(.03), White.Faded(.16), White.Faded(.03)); S.Box(X, Y + Slid * Row, .4 * U, Row, Orange);
		for (int I = 0; I < Many; I++) { const bool bOn = I == int(C.On); const double Ty = Y + I * Row + 3.6 * U; S.Text(Face::Plain, X + 2 * U, Ty, 2.15 * U, C.NameOn(Dial(I)), White.Faded(bOn ? 1 : .62)); const std::string V = C.Value(Dial(I)); const double Size = 2.15 * U * std::min(1.0, 24 * U / std::max(1.0, Sheet::Width(Face::Strong, 2.15 * U, V))); S.Text(Face::Strong, X + Wide_ - .8 * U, Ty, Size, V, White.Faded(bOn ? 1 : .8), 1); }
		const double Hy = S.High - 3.4 * U; double Kx = 5 * U; for (const auto& [K, What] : {std::pair{"WASD", "Move"}, {"Q E", "Down, up"}, {"Arrows", "Dials"}, {"Wheel", "Zoom"}, {"O", "Round the car"}, {"H", "Hide this"}, {"Enter", "Take the picture"}, {"P", "Done"}}) { const double Wa = Sheet::Width(Face::Strong, 1.6 * U, K) + 1.1 * U; S.Box(Kx, Hy - 1.75 * U, Wa, 2.35 * U, White.Faded(.2), .35 * U); S.Text(Face::Strong, Kx + .55 * U, Hy, 1.6 * U, K, White.Faded(.95)); Kx += Wa + .8 * U; Kx += S.Text(Face::Plain, Kx, Hy, 1.75 * U, What, White.Faded(.75)) + 2.2 * U; }
	}

	void FootView::Note(Sheet& S, const FootState& F)
	{
		if (F.Saved.empty() || F.SinceSaved > 3.6) return;
		const double U = S.High / 100, E = Soft(F.SinceSaved / .3) * (1 - Soft((F.SinceSaved - 3) / .6)), Size = 1.9 * U, W = Sheet::Width(Face::Plain, Size, F.Saved) + 13 * U, X = 5 * U - (1 - E) * 4 * U, Y = 6 * U; S.Fade = E; S.Box(X, Y, W, 5 * U, Dark.Faded(.7), .7 * U); S.Box(X, Y, .45 * U, 5 * U, Orange); S.Text(Face::Strong, X + 1.8 * U, Y + 3.2 * U, Size, "Saved", White); S.Text(Face::Plain, X + 8 * U, Y + 3.2 * U, Size, F.Saved, White.Faded(.85)); S.Fade = 1;
	}
}
