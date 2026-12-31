#include "UI/TrackView.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include "UI/Menu.h"

namespace Ride
{
	static const Ink White{1, 1, 1, 1}, Dark{.02, .024, .03, 1}, Orange{1, .42, .10, 1}, Green{.36, .92, .5, 1}, Red{1, .16, .12, 1}, Violet{.72, .45, 1, 1}, Amber{1, .66, .08, 1};
	static std::string CarName(const std::string& Id) { for (const CarCard& C : CarCards()) if (C.Id == Id) return C.Name; return Id; }
	static void Caps(Sheet& S, double X, double Y, double Size, std::string T, const Ink& C, double Align = 0) { for (char& Ch : T) if (Ch >= 'a' && Ch <= 'z') Ch = char(Ch - 32); S.Text(Face::Plain, X, Y, Size, T, C, Align, 1, 0, 0, .09); }
	static std::string Fast(double Mph, bool bKm) { char B[32]; std::snprintf(B, sizeof B, bKm ? "%.0f km/h" : "%.0f mph", bKm ? Mph * 1.60934 : Mph); return B; }
	static void Fitting(Sheet& S, Face F, double X, double Y, double Size, const std::string& T, const Ink& C, double Room, double Align = 0) { S.Text(F, X, Y, Size * std::min(1., Room / std::max(1., Sheet::Width(F, Size, T))), T, C, Align); }

	void TrackView::Fastest(Sheet& S, const Records& Board, Records::Of What, const std::string& Who, double X, double Y, double W, double H, double U, bool bKm, int Rows)
	{
		const std::vector<Best>& L = Board.List(What); S.Text(Face::Strong, X, Y + 3.2 * U, 4 * U, What == Records::Lap ? "Circuit" : "Quarter mile", White); Caps(S, X + W, Y + 3 * U, 1.5 * U, What == Records::Lap ? "Fastest laps" : "Fastest runs", White.Faded(.6), 1); const double Top = Y + 5.2 * U, High = std::min((H - 5.2 * U) / Rows, 5.6 * U); S.Box(X, Top - .1 * U, W, .16 * U, Orange);
		if (L.empty()) { S.Text(Face::Plain, X + 1.4 * U, Top + High * 1.1, 2.3 * U, What == Records::Lap ? "No lap yet. The first one stands at the top" : "No run yet. The first one stands at the top", White.Faded(.7)); return; }
		// The first few, and the player's own best one below them if it is further down.
		int Own = -1; for (size_t K = 0; K < L.size() && Own < 0; K++) if (!Who.empty() && L[K].Who == Who) Own = int(K); const int Shown = std::min(int(L.size()), Rows); for (int I = 0; I < Shown; I++)
		{
			const int K = I == Shown - 1 && Own >= Shown ? Own : I; const Best& B = L[size_t(K)]; const double Ry = Top + I * High, Mid = Ry + High * .66, Big = High * .46; const bool bMe = !Who.empty() && B.Who == Who; if (bMe) { S.Shade(X, Ry, W, High, Orange.Faded(.26), Orange.Faded(.04), Orange.Faded(.26), Orange.Faded(.04)); S.Box(X, Ry, .4 * U, High, Orange); }
			S.Text(Face::Strong, X + High * .55, Mid, Big * 1.05, std::to_string(K + 1), K == 0 ? Orange : White.Faded(.62), .5); const std::string T = LapText(B.Time); const double Right = X + W - 1 * U, Tw = Sheet::Width(Face::Strong, Big * 1.1, What == Records::Lap ? "2:22.222" : "10.222"); S.Text(Face::Strong, Right, Mid, Big * 1.1, T, White, 1); const double Gx = Right - Tw - 1.6 * U; const double Gw = Sheet::Width(Face::Plain, Big * .82, "+22.222"); const std::string Side = What == Records::Quarter ? Fast(B.Mph, bKm) : K ? GapText(B.Time - L[0].Time) : Fast(B.Mph, bKm); S.Text(Face::Plain, Gx, Mid, Big * .82, Side, White.Faded(.62), 1);
			const double Nx = X + High * 1.15, Room = Gx - Gw - 1.4 * U - Nx; Fitting(S, Face::Strong, Nx, Mid, Big, B.Who, White, Room * .46); Fitting(S, Face::Plain, Nx + Room * .5, Mid, Big * .9, CarName(B.Car), White.Faded(.8), Room * .5); S.Box(X, Ry + High - .04 * U, W, .07 * U, White.Faded(.12));
		}
	}
	void TrackView::Hoarding(Sheet& S, const Records& Board, bool bKm)
	{
		const double U = S.High / 62, W = (S.Wide - 9 * U) / 2; S.Box(0, 0, S.Wide, S.High, Ink{.012, .013, .016, 1}); S.Text(Face::Strong, 3 * U, 7 * U, 5.6 * U, "The times to beat", White); S.Box(3 * U, 9 * U, S.Wide - 6 * U, .3 * U, Orange); Fastest(S, Board, Records::Lap, "", 3 * U, 11.5 * U, W, 49 * U, U, bKm, 8); Fastest(S, Board, Records::Quarter, "", 6 * U + W, 11.5 * U, W, 49 * U, U, bKm, 8);
	}
	void TrackView::Timing(Sheet& S, const TimeSlip* T, bool bKm)
	{
		const double U = S.High / 50, Mid = S.Wide / 2; S.Box(0, 0, S.Wide, S.High, Ink{.012, .013, .016, 1}); if (!T || !T->bDone) { S.Text(Face::Strong, Mid, 24 * U, 15 * U, "For a Ride", White, .5); S.Text(Face::Strong, Mid, 39 * U, 11 * U, "Race Park", Orange, .5); return; }
		char B[24]; std::snprintf(B, sizeof B, "%.3f", T->Time); S.Text(Face::Strong, Mid, 25 * U, 25 * U, B, T->bRed ? Red : Amber, .5); S.Text(Face::Strong, Mid, 46 * U, 18 * U, Fast(T->Mph, bKm), White, .5);
	}
	void TrackView::Page(Sheet& S, const Records& Board, const std::string& Who, bool bKm, double Since)
	{
		const double U = S.High / 100, Side = 6 * U, W = std::min(80 * U, (S.Wide - Side * 2 - 5 * U) / 2), Was = S.Fade, Come = Clamp(Since / .25, 0, 1); S.Box(0, 0, S.Wide, S.High, Dark.Faded(.62)); S.Fade = Was * Come; Fastest(S, Board, Records::Lap, Who, Side, 16 * U, W, 74 * U, U, bKm, 12); Fastest(S, Board, Records::Quarter, Who, S.Wide - Side - W, 16 * U, W, 74 * U, U, bKm, 12); S.Fade = Was;
	}

	void TrackView::Lap(Sheet& S, const LapClock& L, double In)
	{
		const double U = S.High / 100, Mid = S.Wide / 2, W = 58 * U, X = Mid - W / 2, Y = (2.6 - (1 - In) * 5) * U; S.Fade = In; S.Shade(X - 6 * U, Y, 6 * U, 10.4 * U, Dark.Faded(0), Dark.Faded(.66), Dark.Faded(0), Dark.Faded(.66)); S.Shade(X + W, Y, 6 * U, 10.4 * U, Dark.Faded(.66), Dark.Faded(0), Dark.Faded(.66), Dark.Faded(0)); S.Box(X, Y, W, 10.4 * U, Dark.Faded(.66));
		const bool bLost = L.Is != LapClock::Why::Fine; S.Text(Face::Strong, Mid, Y + 5.7 * U, 5.6 * U, L.bLap ? LapText(L.Time).substr(0, LapText(L.Time).size() - 2) : "Out lap", bLost ? White.Faded(.5) : White, .5); // tenths while it runs: more cannot be read
		Caps(S, X, Y + 2.6 * U, 1.35 * U, "Last", White.Faded(.55)); S.Text(Face::Strong, X, Y + 5.6 * U, 2.6 * U, L.Last ? LapText(L.Last->Time) : "\xE2\x80\x93", L.Last && L.Last->Is != LapClock::Why::Fine ? White.Faded(.5) : White); Caps(S, X + W, Y + 2.6 * U, 1.35 * U, "Best", White.Faded(.55), 1); S.Text(Face::Strong, X + W, Y + 5.6 * U, 2.6 * U, L.Fastest ? LapText(L.Fastest) : "\xE2\x80\x93", L.Fastest ? Violet : White, 1);
		const double Each = W / 3; for (int K = 0; K < 3; K++) { const double Px = X + K * Each, Pw = Each - 1 * U; const bool bDone = L.bLap && K < L.Part, bNow = L.bLap && K == L.Part; const double T = L.Parts[size_t(K)], B = L.BestParts[size_t(K)]; const Ink C = !bDone ? White.Faded(bNow ? .5 : .16) : !B || T < B ? Violet : T < B + .5 ? Green : Amber; S.Box(Px, Y + 7 * U, Pw, .45 * U, C, .2 * U); if (bDone) S.Text(Face::Plain, Px + Pw / 2, Y + 9.6 * U, 1.8 * U, LapText(T) + (B ? "  " + GapText(T - B) : ""), C, .5); }
		if (bLost && L.bLap) { const std::string T = L.Is == LapClock::Why::Off ? "Off the track: this lap does not count" : L.Is == LapClock::Why::Pits ? "Through the pits: this lap does not count" : "This lap does not count"; const double Tw = Sheet::Width(Face::Plain, 2 * U, T) + 4 * U; S.Box(Mid - Tw / 2, Y + 11.2 * U, Tw, 3.2 * U, Red.Faded(.8), .4 * U); S.Text(Face::Plain, Mid, Y + 13.5 * U, 2 * U, T, White, .5); }
		else if (const auto A = L.Ahead()) { const double T = Clamp(*A / 2, -1, 1), Bw = 17 * U; const Ink C = *A < 0 ? Green : Red; S.Box(Mid - Bw, Y + 11.2 * U, Bw * 2, .5 * U, Dark.Faded(.6), .25 * U); S.Box(T < 0 ? Mid : Mid - Bw * T, Y + 11.2 * U, std::max(.3 * U, std::abs(T) * Bw), .5 * U, C, .25 * U); S.Text(Face::Strong, Mid, Y + 14.4 * U, 2.5 * U, GapText(*A).substr(0, GapText(*A).size() - 1), C, .5); } // in front of the own fastest lap to the right and green, behind it to the left and red
		S.Fade = 1;
	}
	void TrackView::Strip(Sheet& S, const TrackDay& D, bool bKm, double In)
	{
		const double U = S.High / 100, Mid = S.Wide / 2, Y = (3 - (1 - In) * 5) * U; const DragRace& R = *D.Run; const DragRace::Lane& L = R.Lanes[0]; const TimeSlip& T = L.Slip; S.Fade = In;
		// The tree lying down: the two small lamps of the beams, three ambers, green and red.
		const double W = 50 * U, X = Mid - W / 2; const auto Lamp = [&](double Px, double Ro, const Ink& C, bool bOn) { S.Box(Px - Ro, Y + 4 * U - Ro, Ro * 2, Ro * 2, bOn ? C : White.Faded(.10), Ro); if (bOn) S.Box(Px - Ro * 1.5, Y + 4 * U - Ro * 1.5, Ro * 3, Ro * 3, C.Faded(.22), Ro * 1.5); }; const auto A = R.Ambers(); const bool bGoes = R.Is == DragRace::Phase::Racing || R.Is == DragRace::Phase::Over;
		S.Box(X, Y, W, 8 * U, Dark.Faded(.72), 1 * U); Lamp(X + 5 * U, .9 * U, White, L.bPre); Lamp(X + 9 * U, .9 * U, White, L.bStaged); for (int K = 0; K < 3; K++) Lamp(X + (17 + K * 6.5) * U, 2.2 * U, Amber, A[size_t(K)]); Lamp(X + 38 * U, 2.2 * U, Green, bGoes && !T.bRed && R.Since < 4); Lamp(X + 45 * U, 2.2 * U, Red, T.bRed);
		std::string Says; if (R.Is == DragRace::Phase::Staging) Says = L.bStaged ? "Hold it there" : L.bPre ? "A few inches more" : L.Front > .3 ? "Too far: back up a little" : L.Front > -6 ? "Creep into the beams" : "Roll up to the line"; else if (T.bRed && R.Is == DragRace::Phase::Racing) Says = "Red light: too early"; if (!Says.empty()) { S.Text(Face::Plain, Mid + .2 * U, Y + 11.4 * U, 2.5 * U, Says, Dark.Faded(.7), .5); S.Text(Face::Plain, Mid, Y + 11.2 * U, 2.5 * U, Says, White, .5); }
		if (!bGoes || T.Reaction == 0) { S.Fade = 1; return; }
		// The slip, filled in line by line as the car passes the clocks.
		const double Px = 4 * U, Pw = 34 * U; /* the slip */ double Py = 24 * U; const auto Num = [](double V, int Digits) { char B[24]; std::snprintf(B, sizeof B, "%.*f", Digits, V); return std::string(B); }; S.Box(Px, Py - 5.2 * U, Pw, 35.4 * U, Dark.Faded(.72), .8 * U); S.Box(Px, Py - 5.2 * U, .5 * U, 35.4 * U, Orange, .25 * U); S.Text(Face::Strong, Px + 2.2 * U, Py - 1.4 * U, 3 * U, "Time slip", White); Caps(S, Px + Pw - 1.6 * U, Py - 1.5 * U, 1.35 * U, D.Lane ? "Right lane" : "Left lane", White.Faded(.55), 1); Py += 2.6 * U;
		const auto Row = [&](const char* What, const std::string& V, bool bBig = false) { const double Size = (bBig ? 3.4 : 2.2) * U; if (bBig) Py += .7 * U; S.Text(Face::Plain, Px + 2.2 * U, Py, 2.1 * U, What, White.Faded(.72)); S.Text(Face::Strong, Px + Pw - 1.6 * U, Py, Size, V, bBig ? Orange : White, 1); Py += 3.3 * U; }; const auto At = [&](double V) { return V > 0 ? Num(V, 3) : std::string("\xE2\x80\x93"); };
		Row("Reaction", (T.Reaction < 0 ? "\xE2\x80\x93" : "") + Num(std::abs(T.Reaction), 3)); Row("60 ft", At(T.Sixty)); Row("330 ft", At(T.At330)); Row("1/8 mile", At(T.Eighth)); Row("Speed there", T.EighthMph > 0 ? Fast(T.EighthMph, bKm) : "\xE2\x80\x93"); Row("1000 ft", At(T.At1000)); Row("1/4 mile", At(T.Time), T.bDone); Row("Speed", T.bDone ? Fast(T.Mph, bKm) : "\xE2\x80\x93", T.bDone); S.Fade = 1;
	}

	void TrackView::Draw(Sheet& S, const TrackDay& D, const Records& Board, const std::string& Who, bool bKm, double Dt, bool bRace)
	{
		const auto Ease = [Dt](double& V, bool bOn, double Fast_) { V = Clamp(V + (bOn ? Dt : -Dt) * Fast_, 0, 1); return V * V * (3 - 2 * V); }; const double U = S.High / 100, Mid = S.Wide / 2; const bool bRun = D.Run != nullptr && !bRace, bLap = !bRun && !bRace && D.Laps.On && (D.Laps.bLap || D.Laps.Laps); const TrackDay::News& N = D.Latest;
		if (const double A = Ease(LapIn, bLap, 5); A > 0) Lap(S, D.Laps, A); if (const double A = Ease(RunIn, bRun, 5); A > 0 && bRun) Strip(S, D, bKm, A);
		// What the last lap or run was worth.
		if (const double A = Ease(NewsIn, N.Age < 6 && !bRace, 4); A > 0)
		{
			const bool bTop = N.Place == 1, bLaps = N.What == Records::Lap; const std::string Head = LapText(N.Is.Time), Line = !N.bCounts ? "Does not count" : bTop ? (bLaps ? "Track record" : "Strip record") : N.Place ? "Number " + std::to_string(N.Place) + " on the board" : N.Gap > 0 ? GapText(N.Gap) + " to your best" : "As fast as your best"; const Ink C = !N.bCounts ? Red : bTop ? Violet : N.Place ? Green : White; const double Y = 25 * U, W = std::max({Sheet::Width(Face::Strong, 7 * U, Head), Sheet::Width(Face::Plain, 2.8 * U, Line), 34 * U}) + 8 * U; S.Fade = A;
			S.Shade(Mid - W / 2, Y, W / 2, 13.4 * U, Dark.Faded(.2), Dark.Faded(.8), Dark.Faded(.2), Dark.Faded(.8)); S.Shade(Mid, Y, W / 2, 13.4 * U, Dark.Faded(.8), Dark.Faded(.2), Dark.Faded(.8), Dark.Faded(.2)); S.Box(Mid - W / 2, Y, W, .4 * U, C); S.Text(Face::Strong, Mid, Y + 7.4 * U, 7 * U, Head, White, .5); S.Text(Face::Plain, Mid, Y + 11.4 * U, 2.8 * U, Line, C, .5); S.Fade = 1;
		}
		// Standing somewhere at the park: the board, on the right.
		const bool bQuiet = D.Still > 2.5 && !(bRun && D.Run->Is != DragRace::Phase::Over); if (const double A = Ease(ListIn, bQuiet, 3); A > 0) { const double W = 62 * U, X = S.Wide - W - 4 * U + (1 - A) * 5 * U, Y = 18 * U, H = 43 * U; S.Fade = A; S.Box(X - 2 * U, Y - 2 * U, W + 4 * U, H + 2 * U, Dark.Faded(.72), 1 * U); Fastest(S, Board, D.Laps.On ? Records::Lap : Records::Quarter, Who, X, Y, W, H - 1 * U, U, bKm, 7); S.Fade = 1; }
	}
}
