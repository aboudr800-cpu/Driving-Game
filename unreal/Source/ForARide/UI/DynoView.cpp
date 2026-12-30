#include "UI/DynoView.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include "Driving/RideMath.h"

namespace Ride
{
	using namespace Bay; static const Ink White{1, 1, 1, 1}, Dark{.02, .024, .03, 1}, Orange{1, .42, .10, 1}, Blue{.36, .72, 1, 1}, Red{1, .16, .12, 1}, Green{.36, .92, .5, 1};
	const std::vector<std::pair<const char*, Build>>& ReadyBuilds()
	{
		const auto Fit = [](std::initializer_list<std::pair<Slot, int>> P) { Build B; for (const auto& [K, N] : P) B.Parts[size_t(K)] = uint8_t(N); return B; };
		static const std::vector<std::pair<const char*, Build>> All = {{"As in the garage", Build()}, {"Street", Fit({{Slot::Cooler, 1}, {Slot::Exhaust, 1}, {Slot::Fuel, 1}, {Slot::Pump, 1}, {Slot::Cam, 1}})}, {"Big street", Fit({{Slot::Block, 1}, {Slot::Charger, 2}, {Slot::Cooler, 1}, {Slot::Exhaust, 1}, {Slot::Fuel, 1}, {Slot::Pump, 2}, {Slot::Cam, 1}, {Slot::Head, 1}})},
			{"Small tire", Fit({{Slot::Block, 2}, {Slot::Charger, 3}, {Slot::Cooler, 2}, {Slot::Exhaust, 2}, {Slot::Fuel, 2}, {Slot::Pump, 3}, {Slot::Cam, 2}, {Slot::Head, 2}, {Slot::Gearbox, 1}, {Slot::Weight, 2}})}, {"Pro mod", Fit({{Slot::Block, 3}, {Slot::Charger, 4}, {Slot::Cooler, 2}, {Slot::Exhaust, 2}, {Slot::Fuel, 3}, {Slot::Pump, 3}, {Slot::Cam, 3}, {Slot::Head, 2}, {Slot::Gearbox, 2}, {Slot::Weight, 3}, {Slot::Pistons, 1}})}}; return All;
	}
	static std::string Say(const char* As, double V) { char B[64]; std::snprintf(B, sizeof B, As, V); return B; } static std::string Sum(double V) { std::string S = Say("%.0f", V); for (int K = int(S.size()) - 3; K > 0; K -= 3) S.insert(size_t(K), ","); return S; }
	static std::string KeyOf(const CarSpec& S, const Build& B) { std::string K = S.Id; for (const uint8_t P : B.Parts) K += char('a' + P); return K; }

	bool DynoView::Change(int Row, int By, const CarSpec& S, Build& B)
	{
		if (Row == 0) { bMap = !bMap; return false; } const Build Old = B; const auto Mapped = [&] { if (Build Bare = B; Bare.bMapped = false, Bare.Plain()) { const auto K = Kept.find(KeyOf(S, B)); B.bMapped = K != Kept.end(); if (B.bMapped) B.Is = K->second; return; } B.bMapped = true; const auto K = Kept.find(KeyOf(S, B)); B.Is = K != Kept.end() ? K->second : ShopMap(S, B); };
		if (B.bMapped) Kept[KeyOf(S, B)] = B.Is;
		if (!bMap)
		{
			if (Row == 1) { const auto& All = ReadyBuilds(); int At = -1; for (size_t K = 0; K < All.size(); K++) if (All[K].second.Parts == B.Parts) At = int(K); const int N = int(All.size()); B = All[size_t(At < 0 ? (By > 0 ? 0 : N - 1) : (At + By + N) % N)].second; Mapped(); return !(B == Old); }
			uint8_t& P = B.Parts[size_t(Row - 2)]; const int N = int(PartsFor(Slot(Row - 2)).size()), To = std::clamp(int(P) + By, 0, N - 1); if (To == P) return false; P = uint8_t(To); Mapped(); return true;
		}
		if (Row == 1) { B.Is = ShopMap(S, B); Build Bare = B; Bare.bMapped = false; B.bMapped = !Bare.Plain(); Kept.erase(KeyOf(S, B)); return !(B == Old); }
		if (!B.bMapped) { B.Is = ShopMap(S, B); B.bMapped = true; } const Motor M = MotorOf(S); if (Row < 2 + Bands) { double& V = B.Is.Spark[size_t(Row - 2)]; V = Clamp(std::round(V * 2) / 2 + By * .5, -5, 45); }
		else if (Row == 6) { if (M.How == Breath::Plain && !B.Has(Slot::Charger)) return false; B.Is.Boost = Clamp(std::round(B.Is.Boost * 20) / 20 + By * .05, 0, 5.5); } else if (Row == 7) B.Is.Mix = Clamp(std::round(B.Is.Mix * 100) / 100 + By * .01, .65, 1.05); else B.Is.Limit = Clamp(std::round(B.Is.Limit / 100) * 100 + By * 100, S.Redline * .7, S.Redline * 1.45); Kept[KeyOf(S, B)] = B.Is; return !(B == Old);
	}
	void DynoView::Pull(const CarSpec& S, const Build& B, const CarSpec& Drives)
	{
		if (Runs()) return; auto& Q = Shots[S.Id]; if (Q[0].bAny) Q[1] = Q[0]; Q[0].bAny = true; Q[0].Of = B; Run = 0; if (!B.Plain()) { Q[0].Is = Dyno(S, B); return; }
		Sheet_ O; for (double Rpm = std::max(1000., std::ceil(Drives.Idle / 250) * 250); Rpm <= Drives.Redline + 1; Rpm += 125) { Bay::Row R; R.Rpm = Rpm; R.Nm = Drives.Pull.At(Rpm) * Drives.Torque; R.Hp = R.Nm * Rpm / 7127; O.Rows.push_back(R); if (R.Hp > O.Hp) { O.Hp = R.Hp; O.HpAt = Rpm; } if (R.Nm > O.Nm) { O.Nm = R.Nm; O.NmAt = Rpm; } } O.Says = {"Runs clean"}; Q[0].Is = O; // only a tune from the garage: there is nothing in it to look at
	}
	double DynoView::Rpm() const { const auto Q = Shots.find(Car); if (!Runs() || Q == Shots.end() || Q->second[0].Is.Rows.empty()) return 0; const auto& R = Q->second[0].Is.Rows; return Mix(R.front().Rpm, R.back().Rpm, Run); }

	void DynoView::Draw(Sheet& S, const CarSpec& Stock, const Build& B, const std::string& Name, const std::string& Tune, bool bKm, int Row, double Since, double Dt, const std::function<void(double, double, double, double, int, int)>& Target)
	{
		if (Car != Stock.Id) { Car = Stock.Id; Run = 1; } Run = std::min(1., Run + Dt / 4.2); const double U = S.High / 100, X = 6 * U, W = 62 * U, Rx = 84 * U, Rw = S.Wide - Rx - 6 * U; const Ink None = Dark.Faded(0), Low = Dark.Faded(.82); S.Shade(0, 0, 70 * U, S.High, Low, Low, Low, Low); S.Shade(70 * U, 0, 10 * U, S.High, Low, None, Low, None); S.Shade(Rx - 13 * U, 0, 10 * U, S.High, None, Low, None, Low); S.Shade(Rx - 3 * U, 0, S.Wide - Rx + 3 * U, S.High, Low, Low, Low, Low);
		const auto Caps = [&](double Cx, double Cy, double Size, std::string T, const Ink& C, double Align = 0) { for (char& Ch : T) if (Ch >= 'a' && Ch <= 'z') Ch = char(Ch - 32); S.Text(Face::Plain, Cx, Cy, Size, T, C, Align, 1, 0, 0, .09); }; const Motor M = MotorOf(Stock);
		Caps(X, 16.2 * U, 1.5 * U, M.Says, White.Faded(.6)); S.Text(Face::Strong, X, 20.4 * U, 3.9 * U, Name, White); if (B.Price() > 0) { Caps(X + W, 16.2 * U, 1.5 * U, "This build", White.Faded(.6), 1); S.Text(Face::Strong, X + W, 20.4 * U, 3.1 * U, "$" + Sum(B.Price()), White, 1); }
		// The rows.
		const int N = Rows(); const double High = std::min(6.4, 63. / N) * U; std::string Help; const Map Is = B.bMapped ? B.Is : ShopMap(Stock, B); const bool bPlain = B.Plain(); static const char* const At[] = {"Ignition, low revs", "Ignition, middle", "Ignition, high", "Ignition, red line"};
		for (int I = 0; I < N; I++)
		{
			const bool bOn = I == Row; const double Y = 23.5 * U + I * High, Come = Clamp((Since - I * .015) / .25, 0, 1), Ease = 1 - (1 - Come) * (1 - Come), Px = X - (1 - Ease) * 4 * U, Mid = Y + High * .64, Big = std::min(2.45 * U, High * .5); S.Fade *= std::max(Ease, 1e-6); if (bOn) { S.Shade(Px, Y, W, High, White.Faded(.17), White.Faded(.04), White.Faded(.17), White.Faded(.04)); S.Box(Px, Y, .45 * U, High, Orange); }
			std::string Left, V; double Share = -1; if (I == 0) for (int K = 0; K < 2; K++) { const double Bx = Px + 2.2 * U + K * 17 * U; const bool bHere = bMap == (K == 1); S.Box(Bx, Y + High * .16, 16 * U, High * .68, bHere ? Orange.Faded(.95) : White.Faded(.12), .5 * U); S.Text(Face::Strong, Bx + 8 * U, Mid, Big * .9, K ? "Map" : "Parts", bHere ? Dark : White.Faded(.8), .5); }
			else if (!bMap && I == 1) { Left = "Ready build"; V = "Your own"; for (const auto& [Called, Of] : ReadyBuilds()) if (Of.Parts == B.Parts) V = Called; if (bOn) Help = bPlain ? "The tune from the garage: " + Tune : "The shop has put a safe map in. Now make it yours"; }
			else if (!bMap) { const Slot K = Slot(I - 2); const Part& P = PartsFor(K)[size_t(B.Has(K))]; Left = NameOf(K); V = P.Name; Share = PartsFor(K).size() > 1 ? double(B.Has(K)) / double(PartsFor(K).size() - 1) : 0; if (bOn) Help = std::string(P.Does) + (P.Price > 0 ? (*P.Does ? ".  $" : "$") + Sum(P.Price) : *P.Does ? "" : "What the car came with"); }
			else if (I == 1) { Left = "The shop's map"; V = bPlain ? "In use" : "Put it back"; if (bOn) Help = "Safe, and far from the most: a place to start from"; }
			else if (I < 6) { const double T = Is.Spark[size_t(I - 2)]; Left = At[I - 2]; V = Say("%.1f\xC2\xB0", T); Share = (T + 5) / 50; if (bOn) Help = "Earlier gives more, until it knocks: around " + Sum(std::round(BandAt[size_t(I - 2)] * Stock.Redline / 100) * 100) + " rpm"; }
			else if (I == 6) { Left = "Boost"; V = M.How == Breath::Plain && !B.Has(Slot::Charger) ? "None" : Say("%.2f bar", Is.Boost); Share = Is.Boost / 5.5; if (bOn) Help = "More air. It needs fuel, cooler air, less ignition, and rods that stand it"; } else if (I == 7) { Left = "Mixture"; V = Say("%.2f", Is.Mix); Share = (Is.Mix - .65) / .4; if (bOn) Help = "Lambda. Somewhere near .86 is the most; richer is cooler and knocks later"; } else { Left = "Rev limit"; V = Sum(Is.Limit) + " rpm"; Share = (Is.Limit / Stock.Redline - .7) / .75; if (bOn) Help = "Higher helps only if there is still power up there, and the valves follow"; }
			if (I) { S.Text(Face::Plain, Px + 2.2 * U, Mid, Big, Left, White.Faded(bOn ? 1 : .74)); const double Vx = Px + W - 17 * U; S.Text(Face::Strong, Vx, Mid - (Share >= 0 ? High * .07 : 0), Big, V, White.Faded(bOn ? 1 : .88), .5); if (Share >= 0) { const double Lw = 14 * U; S.Box(Vx - Lw / 2, Y + High * .82, Lw, .28 * U, White.Faded(.16), .14 * U); S.Box(Vx - Lw / 2, Y + High * .82, std::max(.3 * U, Lw * Clamp(Share, 0, 1)), .28 * U, Orange.Faded(bOn ? 1 : .6), .14 * U); }
				const Ink A = White.Faded(bOn ? .95 : .25); const double La = Px + W - 32 * U, Ra = Px + W - 1.4 * U, My = Y + High / 2; S.Line({{La + .7 * U, My - .95 * U}, {La - .25 * U, My}, {La + .7 * U, My + .95 * U}}, .3 * U, A); S.Line({{Ra - .7 * U, My - .95 * U}, {Ra + .25 * U, My}, {Ra - .7 * U, My + .95 * U}}, .3 * U, A); }
			S.Box(Px, Y + High - .04 * U, W, .07 * U, White.Faded(.12)); S.Fade /= std::max(Ease, 1e-6); if (I == 0) { Target(X, Y, X + W, Y + High, I, 1); continue; } Target(X, Y, X + W, Y + High, I, 0); Target(X + W - 34 * U, Y, X + W - 17 * U, Y + High, I, -1); Target(X + W - 17 * U, Y, X + W, Y + High, I, 1);
		}
		S.Text(Face::Plain, X, 90.2 * U, 1.95 * U * std::min(1., 62 * U / std::max(1., Sheet::Width(Face::Plain, 1.95 * U, Help))), Help, White.Faded(.8));

		// The rollers' paper.
		const auto Q = Shots.find(Stock.Id); const Shot* const New = Q != Shots.end() && Q->second[0].bAny ? &Q->second[0] : nullptr; const Shot* const Was = New && Q->second[1].bAny ? &Q->second[1] : nullptr; const double Gy = 27.5 * U, Gh = 38 * U; const double Force = bKm ? 1 : .73756; const char* const Per = bKm ? "Nm" : "lb-ft"; S.Box(Rx, Gy, Rw, Gh, White.Faded(.05), .5 * U);
		double Want = 400; for (const Shot* P : {New, Was}) if (P) Want = std::max({Want, P->Is.Hp, P->Is.Nm * Force}); Want *= 1.12; Top += (Want - Top) * (1 - std::exp(-Dt * 8)); double Lo = 1000, Hi = std::max(Stock.Redline, 7000.); if (New && !New->Is.Rows.empty()) Hi = std::max(Hi, New->Is.Rows.back().Rpm); if (Was && !Was->Is.Rows.empty()) Hi = std::max(Hi, Was->Is.Rows.back().Rpm); const auto Px = [&](double Rpm) { return Rx + 1 * U + (Rw - 2 * U) * (Rpm - Lo) / (Hi - Lo); }; const auto Py = [&](double V) { return Gy + Gh - (Gh - 1 * U) * Clamp(V / Top, 0, 1); };
		const double Each = Top > 2600 ? 1000 : Top > 1300 ? 500 : Top > 650 ? 200 : 100; for (double V = Each; V < Top; V += Each) { S.Box(Rx, Py(V) - .04 * U, Rw, .08 * U, White.Faded(.12)); S.Text(Face::Plain, Rx + .7 * U, Py(V) - .5 * U, 1.35 * U, Sum(V), White.Faded(.42)); } for (double R = 2000; R < Hi; R += 1000) { S.Box(Px(R) - .04 * U, Gy, .08 * U, Gh, White.Faded(.07)); S.Text(Face::Plain, Px(R), Gy + Gh + 2 * U, 1.35 * U, Sum(R / 1000), White.Faded(.5), .5); }
		if (New)
		{
			const auto& Rows_ = New->Is.Rows; const double Till = Mix(Rows_.front().Rpm, Rows_.back().Rpm, Run); for (const Bay::Row& R : Rows_) if (R.Knock > .4 && R.Rpm <= Till) S.Box(Px(R.Rpm) - .5 * (Px(R.Rpm + 125) - Px(R.Rpm)), Gy, Px(R.Rpm + 125) - Px(R.Rpm) + .5, Gh, Red.Faded(std::min(.34, .1 + R.Knock * .04))); // where it knocks
			const auto Line = [&](const std::vector<Bay::Row>& Of, bool bForce, const Ink& C, double Wide, double End) { std::vector<Spot2> P; for (const Bay::Row& R : Of) if (R.Rpm <= End) P.push_back({Px(R.Rpm), Py(bForce ? R.Nm * Force : R.Hp)}); if (P.size() > 1) S.Line(P, Wide, C); return P.empty() ? Spot2{Px(Lo), Py(0)} : P.back(); }; if (Was) { Line(Was->Is.Rows, true, Blue.Faded(.30), .26 * U, 1e9); Line(Was->Is.Rows, false, Orange.Faded(.34), .26 * U, 1e9); }
			const Spot2 A = Line(Rows_, true, Blue, .42 * U, Till), Z = Line(Rows_, false, Orange, .5 * U, Till); if (Runs()) for (const auto& [P, C] : {std::pair{A, Blue}, {Z, Orange}}) S.Box(P.X - .7 * U, P.Y - .7 * U, 1.4 * U, 1.4 * U, C, .7 * U);
			else { const double Hx = Px(New->Is.HpAt), Hy = Py(New->Is.Hp); S.Box(Hx - .6 * U, Hy - .6 * U, 1.2 * U, 1.2 * U, White, .6 * U); }
			double Hp = 0, Nm = 0; for (const Bay::Row& R : Rows_) if (R.Rpm <= Till) { Hp = std::max(Hp, R.Hp); Nm = std::max(Nm, R.Nm); } const auto Figure = [&](double Fx, const std::string& V, const char* Unit, double At_, const Ink& C, double Before, double Now) { S.Text(Face::Strong, Fx, 22.6 * U, 6.4 * U, V, White); const double Vw = Sheet::Width(Face::Strong, 6.4 * U, V); S.Text(Face::Plain, Fx + Vw + .9 * U, 22.6 * U, 2.2 * U, Unit, C); if (!Runs()) { S.Text(Face::Plain, Fx, 25.8 * U, 1.75 * U, "at " + Sum(At_) + " rpm", White.Faded(.6)); if (Was && std::abs(Now - Before) >= 1) S.Text(Face::Strong, Fx + 13.5 * U, 25.8 * U, 1.75 * U, (Now > Before ? "+" : "-") + Sum(std::abs(Now - Before)), Now > Before ? Green : Red); } };
			Figure(Rx, Sum(Hp), "hp", New->Is.HpAt, Orange, Was ? Was->Is.Hp : 0, New->Is.Hp); Figure(Rx + std::min(36 * U, Rw * .5), Sum(Nm * Force), Per, New->Is.NmAt, Blue, Was ? Was->Is.Nm * Force : 0, New->Is.Nm * Force);
			// What to look at besides the power.
			const double By = Gy + Gh + 6.6 * U, Gw = Rw / 4; if (!Runs() && !New->Of.Plain()) { const auto Gauge = [&](int K, const char* Called, double Share, const std::string& V) { const double Bx = Rx + K * Gw; Caps(Bx, By, 1.25 * U, Called, White.Faded(.58)); S.Text(Face::Strong, Bx, By + 3.5 * U, 2.7 * U, V, Share > 1 ? Red : White); S.Box(Bx, By + 4.6 * U, Gw - 3 * U, .4 * U, White.Faded(.16), .2 * U); S.Box(Bx, By + 4.6 * U, std::max(.4 * U, (Gw - 3 * U) * Clamp(Share, 0, 1)), .4 * U, Share > 1 ? Red : Share > .9 ? Orange : Green, .2 * U); }; double Bar = 0; for (const Bay::Row& R : Rows_) Bar = std::max(Bar, R.Boost); Gauge(0, "Load on the rods", New->Is.Load, Say("%.0f%%", New->Is.Load * 100)); Gauge(1, "Fuel pumps", New->Is.Fuel, Say("%.0f%%", New->Is.Fuel * 100)); Gauge(2, "Air going in", New->Is.Heat / 85, Say("%.0f\xC2\xB0", New->Is.Heat)); Gauge(3, "Boost reached", Bar / std::max(.01, (New->Of.bMapped ? New->Of.Is.Boost : 1) * 1.0001), Say("%.2f bar", Bar)); }
			if (!Runs()) { double Ty = Gy + Gh + 15.4 * U; for (const std::string& T : New->Is.Says) { const bool bGood = T == "Runs clean"; S.Box(Rx, Ty - 1.35 * U, .9 * U, .9 * U, bGood ? Green : Red, .45 * U); S.Text(Face::Plain, Rx + 1.8 * U, Ty - .2 * U, 1.9 * U * std::min(1., (Rw - 2 * U) / std::max(1., Sheet::Width(Face::Plain, 1.9 * U, T))), T, White.Faded(.9)); if ((Ty += 2.9 * U) > 91 * U) break; } }
		}
		else { S.Text(Face::Strong, Rx, 22.6 * U, 4.4 * U, "Not measured yet", White.Faded(.9)); }
		if (!Runs() && (!New || !(New->Of == B))) { const std::string T = New ? "Changed since this pull" : "Press Enter for a pull"; const double Tw = Sheet::Width(Face::Strong, 1.9 * U, T) + 3 * U; S.Box(Rx + Rw / 2 - Tw / 2, Gy + Gh / 2 - 2 * U, Tw, 3.8 * U, Dark.Faded(.78), .6 * U); S.Text(Face::Strong, Rx + Rw / 2, Gy + Gh / 2 + .6 * U, 1.9 * U, T, Orange, .5); } Target(Rx, Gy, Rx + Rw, Gy + Gh, Row, 9);
	}
}
