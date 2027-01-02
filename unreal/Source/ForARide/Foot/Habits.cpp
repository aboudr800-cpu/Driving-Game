#include "Foot/Habits.h"
#include "Foot/Camera.h"
#include <cstring>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace Ride
{
	static double Ease(double T) { T = Clamp(T, 0, 1); return T * T * T * (T * (T * 6 - 15) + 10); }
	const std::array<Beer, 6>& Beers() { static const std::array<Beer, 6> B = {{{"Corona", "Extra", .046, 2.79}, {"Heineken", "Lager", .050, 2.99}, {"Bud", "Light", .042, 1.99}, {"Whisky", "on the rocks", .055, 14}, {"Old", "Fashioned", .060, 16}, {"Negroni", "over ice", .058, 15}}}; return B; }

	std::string Pockets::Text() const { char L[200]; std::snprintf(L, sizeof L, "cash %.2f bank %.2f cigarettes %d joints %d lighter %d beers", Cash, Bank, Cigarettes, Joints, int(bLighter)); std::string S = L; for (const Bottle& B : Beer_) { std::snprintf(L, sizeof L, " %d:%.3f:%d", B.Brand, B.Left, int(B.bOpen)); S += L; } if (WheelDay || Pot > 0) { std::snprintf(L, sizeof L, " casino %d %d %.2f", WheelDay, Misses, Pot); S += L; } if (Played > 0) { std::snprintf(L, sizeof L, " played %.0f", Played); S += L; } for (size_t K = 0; K < Cars.size(); K++) S += (K ? "," : " owns ") + Cars[K]; if (!Tally.empty()) S += " tally " + Tally; if (!Wins.empty()) S += " wins " + Wins; /* the last: names are in it */ return S; }
	void Pockets::Read(const std::string& All) { const size_t End = All.find(" wins "); const std::string From = All.substr(0, End); double C, K; int N, J, L; if (std::sscanf(From.c_str(), "cash %lf bank %lf cigarettes %d joints %d lighter %d", &C, &K, &N, &J, &L) != 5 || !std::isfinite(C + K)) return; Cash = Clamp(C, 0, 1e15); Bank = Clamp(K, 0, 1e15); Wins = End == std::string::npos ? "" : All.substr(End + 6); Played = 0; Tally.clear(); Cars.clear(); if (const size_t P = From.find(" owns "); P != std::string::npos) for (size_t A = P + 6; A < From.size() && From[A] != ' ';) { const size_t E = std::min(From.find_first_of(", ", A), From.size()); if (const std::string Id = From.substr(A, E - A); !Id.empty() && !Owns(Id)) Cars.push_back(Id); A = E + (E < From.size() && From[E] == ','); } if (const size_t P = From.find(" tally "); P != std::string::npos) Tally = From.substr(P + 7, From.find(' ', P + 7) - P - 7); if (const size_t P = From.find(" played "); P != std::string::npos) if (double V = 0; std::sscanf(From.c_str() + P + 8, "%lf", &V) == 1 && std::isfinite(V)) Played = Clamp(V, 0, 1e15); /* no limit but what a number can hold to the cent */ Cigarettes = std::clamp(N, 0, 400); Joints = std::clamp(J, 0, 50); bLighter = L != 0; if (const size_t Kept = From.find("casino "); Kept != std::string::npos) { int A = 0, B = 0; double V = 0; if (std::sscanf(From.c_str() + Kept + 7, "%d %d %lf", &A, &B, &V) == 3 && std::isfinite(V)) { WheelDay = A; Misses = std::clamp(B, 0, 1000); Pot = Clamp(V, 0, 1e15); } } Beer_.clear(); size_t At = From.find("beers"); if (At == std::string::npos) return; const char* P = From.c_str() + At + 5; int B, O, Used; double Q; while (int(Beer_.size()) < Room && std::sscanf(P, " %d:%lf:%d%n", &B, &Q, &O, &Used) == 3) { Beer_.push_back({std::clamp(B, 0, int(Beers().size()) - 1), Clamp(Q, 0, 1), O != 0, true}); P += Used; } }

	Frame3 Between(const Frame3& A, const Frame3& B, double T) { const Quat Q = Slerp(Frame(A.Right, A.Up), Frame(B.Right, B.Up), T); return {A.At + (B.At - A.At) * T, Q.Turn({1, 0, 0}), Q.Turn({0, 1, 0}), Q.Turn({0, 0, 1})}; }
	static Frame3 Along(const Vec& At, const Vec& Up, const Vec& Out) { Frame3 F; F.At = At; F.Up = Up.Unit(); F.Out = (Out - F.Up * F.Up.Dot(Out)).Unit(); F.Right = F.Up.Cross(F.Out); return F; }

	// ---- Hands on things. How each lies in a hand: its At, Up and Out in the hand's own frame.
	struct Lies { Vec At, Up, Out, Pole; };
	static const Lies& LiesIn(Holds H)
	{
		static const Lies Bottle{{.083, .044, -.085}, {0, 0, 1}, {-.6, .8, 0}, {.55, -1, .35}}, Phone{{.088, .022, .004}, {.56, 0, .83}, {0, 1, 0}, {.6, -1, .3}}, Smoke{{.118, .032, .029}, {0, -1, 0}, {0, 0, 1}, {.75, -1, .25}}, Lighter{{.073, .027, .010}, {0, 0, 1}, {0, 1, 0}, {.6, -1, .3}}, Pack{{.085, .020, -.050}, {0, 0, 1}, {0, 1, 0}, {.6, -1, .3}}, Cap{{.094, .090, .044}, {-.25, -1, 0}, {0, 0, 1}, {.8, -.6, .3}}, Handle{{.075, .030, 0}, {0, 0, 1}, {0, 1, 0}, {.7, -1, .3}}, Bill{{.095, .092, .044}, {0, 1, 0}, {0, 0, 1}, {.6, -1, .3}}, Tumbler{{.086, .049, -.046}, {0, 0, 1}, {-.6, .8, 0}, {.55, -1, .35}};
		switch (H) { case Holds::Phone: return Phone; case Holds::Cigarette: return Smoke; case Holds::Lighter: return Lighter; case Holds::Pack: return Pack; case Holds::Joint: return Cap; case Holds::Handle: return Handle; case Holds::Bill: return Bill; case Holds::Tumbler: return Tumbler; default: return Bottle; }
	}
	static HandGoal Between(const HandGoal& A, const HandGoal& B, double T, bool W) { const double Sg = W ? 1 : -1; const Quat Q = Slerp(Frame(A.F.X, A.F.Z.Cross(A.F.X) * Sg), Frame(B.F.X, B.F.Z.Cross(B.F.X) * Sg), T); HandGoal G = B; G.Wrist = A.Wrist + (B.Wrist - A.Wrist) * T; G.F.X = Q.Turn({1, 0, 0}); G.F.Y = Q.Turn({0, 1, 0}); G.F.Z = Q.Turn({0, 0, 1}) * Sg; G.Pole = A.Pole + (B.Pole - A.Pole) * T; G.Fingers = Between(A.Fingers, B.Fingers, T); return G; }
	static HandGoal HandBy(const Frame3& Thing, const Lies& L, Holds What, bool W); static const Lies Pull{{.092, .094, .044}, {-.15, -1, 0}, {0, 0, 1}, {.9, -.5, .3}}; // two fingers that draw something up
	HandGoal HandOn(const Frame3& Thing, Holds What, bool W) { return HandBy(Thing, LiesIn(What), What, W); }
	HandGoal HandBy(const Frame3& Thing, const Lies& L, Holds What, bool W)
	{
		// The hand's frame is the thing's, turned back by how the thing lies in it; the left hand is the mirror image of the right one.
		const double Sg = W ? 1 : -1; const Vec Lu = L.Up.Unit(), Lo = (L.Out - Lu * Lu.Dot(L.Out)).Unit(), Lr = Lu.Cross(Lo); const auto Back_ = [&](const Vec& V) { return Thing.Right * (Lr.Dot(V) * Sg) + Thing.Up * Lu.Dot(V) + Thing.Out * Lo.Dot(V); };
		HandGoal G; G.bOn = true; G.F = {Back_({1, 0, 0}), Back_({0, 1, 0}), Back_({0, 0, 1})}; G.Wrist = Thing.At - G.F.X * L.At.X - G.F.Y * L.At.Y - G.F.Z * L.At.Z; G.Pole = {Sg * L.Pole.X, L.Pole.Y, L.Pole.Z}; G.Fingers = Grasp(What); return G;
	}
	std::array<double, 32> Trial = {.086, .098, .014, .72, .6, -1, .3, .05, .2, .2, .20, .45, .25, .55, 0, 0, 1, -1, .097, .036, .004, .45, -.30, .30, .45, .15, .35, .10, .5};
	HandGoal SelfieArm()
	{
		HandGoal G; G.bOn = true; G.Wrist = {.34, -.10, -.37}; const Vec X = Vec{.14, .12, -.42}.Unit(), N = X.Cross({0, 1, 0}).Unit(); G.F = {X, N.Cross(X) * -1., N}; G.Pole = {.5, -1, .3}; G.Fingers = Grasp(Holds::Phone); return G;
	}
	void HandsOnPhone(const Frame3& Phone, double Sideways, HandGoal& Left, HandGoal& Right)
	{
		// Sideways the top of the phone is to the left: the right hand has its lower end, the left one, a mirror image, its upper.
		const auto& V = Trial; const Lies Side{{V[0], V[1], V[2]}, {0, 1, 0}, {-std::sin(V[3]), 0, std::cos(V[3])}, {V[4], V[5], V[6]}}; Frame3 Turned = Phone; Turned.Up = Phone.Up * -1.; Turned.Right = Phone.Right * -1.;
		const double T = Clamp(Sideways, 0, 1); const Lies Upright{{V[18], V[19], V[20]}, {std::sin(V[21]), 0, std::cos(V[21])}, {0, 1, 0}, {.6, -1, .3}}; HandGoal One = HandBy(Phone, Upright, Holds::Phone, true); One.Fingers.Bend[0] = {V[25], V[26], V[27]}; for (size_t F = 1; F < 5; F++) One.Fingers.Bend[F] = {V[22] + .04 * double(F), V[23], V[24]}; One.Fingers.Oppose = V[28]; HandGoal R = HandBy(Phone, Side, Holds::PhoneSide, true), L = HandBy(Turned, Side, Holds::PhoneSide, false); for (HandGoal* G : {&R, &L}) { G->Fingers.Bend[0] = {V[7], V[8], V[9]}; for (size_t F = 1; F < 5; F++) G->Fingers.Bend[F] = {V[10] + .05 * double(F), V[11], V[12]}; G->Fingers.Oppose = V[13]; }
		Right = T <= 0 ? One : Between(One, R, T, true); if (T > 0 && !Left.bOn) { Left = L; Left.Wrist += Vec{-.10, -.34, .06} * (1 - T); }
	}
	Vec EyesOf(const Body& B) { const Vec A = B.At[size_t(Joint::UarmL)], C = B.At[size_t(Joint::UarmR)]; return {(A.X + C.X) / 2, (A.Y + C.Y) / 2 + .25, (A.Z + C.Z) / 2 - .115}; }
	Frame3 ToBody(const Body& B, double Pitch) { const double Q = Pitch * .72; Frame3 F; F.At = EyesOf(B); F.Up = {0, std::cos(Q), std::sin(Q)}; F.Out = {0, -std::sin(Q), std::cos(Q)}; return F; } // looking up or down the shoulders come along by a good quarter
	double ArmsOf(Poser& P, const HandGoal& L, const HandGoal& R, double Pitch)
	{
		P.Rest(); const Frame3 F = ToBody(P.B, Pitch); const auto Way = [&F](const Vec& V) { return F.Right * V.X + F.Up * V.Y + F.Out * V.Z; }; double Short = 0;
		for (const bool W : {false, true})
		{
			const HandGoal& G = W ? R : L; const double Sg = W ? 1 : -1; if (!G.bOn) { const Vec X{0, -1, -.1}, Y{-Sg, 0, 0}; P.Reach(W, P.B.At[size_t(On(Joint::UarmL, W))] + Vec{Sg * .08, -.52, .05}, {X.Unit(), Y, X.Unit().Cross(Y) * Sg}, {Sg * .3, 0, 1}); P.Fingers(W, Grasp(Holds::Relaxed)); continue; }
			Short = std::max(Short, P.Reach(W, F.Of(G.Wrist), {Way(G.F.X), Way(G.F.Y), Way(G.F.Z)}, Way(G.Pole), .06)); P.Fingers(W, G.Fingers);
		}
		return Short;
	}

	// ---- What is in the bottle
	namespace Glass
	{
		double Inside(double H, bool bTumbler) { if (bTumbler) return H < 0 || H > Low ? 0 : H < .012 ? 0 : .0300 + .0050 * (H - .012) / .080; const auto S = [](double A, double B, double X) { X = Clamp((X - A) / (B - A), 0, 1); return X * X * (3 - 2 * X); }; if (H < 0 || H > Tall) return 0; return H < .006 ? .024 + .0045 * std::sqrt(H / .006) : Mix(Mix(.0285, .0135, S(.128, .186, H)), .0105, S(.186, .222, H)); }
		static double Under(double D, double Tilt, bool b) // how much of the glass lies below the plane
		{
			const double C = std::cos(Tilt), S = std::max(1e-6, std::sin(Tilt)); const double Up = b ? Low : Tall; double V = 0; for (int I = 0; I < 76; I++) { const double H = (I + .5) * Up / 76, R = Inside(H, b); if (R <= 0) continue; const double X = Clamp((D - H * C) / (S * R), -1, 1); V += R * R * (std::acos(-X) + X * std::sqrt(std::max(0., 1 - X * X))); } return V;
		}
		static double Full(bool b) { static const double V = Under(.186, 0, false), W = Under(.062, 0, true); return b ? W : V; } // up to the neck; two thirds of a tumbler, the ice with it
		double Plane(double Left, double Tilt, bool b) { double A = -.25, B = .25; const double V = Full(b) * Clamp(Left, 0, 1); for (int I = 0; I < 30; I++) { const double M = (A + B) / 2; (Under(M, Tilt, b) < V ? A : B) = M; } return (A + B) / 2; }
		double Pours(double Left, bool b)
		{
			const auto Make = [](bool c) { std::array<double, 65> R{}; const double Up = c ? Low : Tall, Rim = c ? Wide : Lip; for (size_t K = 0; K < 65; K++) { double A = .2, B = 2.6; for (int I = 0; I < 22; I++) { const double M = (A + B) / 2; (Plane(double(K) / 64, M, c) < Up * std::cos(M) - Rim * std::sin(M) ? A : B) = M; } R[K] = (A + B) / 2; } return R; }; static const std::array<double, 65> Of[2] = {Make(false), Make(true)}; const std::array<double, 65>& At = Of[b];
			const double X = Clamp(Left, 0, 1) * 64; const size_t K = std::min<size_t>(63, size_t(X)); return Mix(At[K], At[K + 1], X - double(K));
		}
	}

	// ---- Smoke
	void Smoke::Add(const Vec& At, const Vec& Vel, double Life, double Size, double Grow, double Thick) { if (Puffs.size() >= Most) Puffs.erase(Puffs.begin(), Puffs.begin() + 8); Puff P; P.At = At; P.Vel = Vel; P.Life = Life * (.8 + .4 * Rnd()); P.Size = Size * (.8 + .4 * Rnd()); P.Grow = Grow * (.75 + .5 * Rnd()); P.Thick = Thick; P.Turn = Rnd() * 6.28; Puffs.push_back(P); }
	void Smoke::Step(double Dt, const Vec& Wind)
	{
		Time += Dt; for (Puff& P : Puffs)
		{
			// Warm air rises straight at first and then breaks into curls; whatever speed it had is lost to the still air around it.
			P.Age += Dt; const double K = P.Age / P.Life, Curl_ = .05 + .22 * std::min(1., P.Age * 1.1); const Vec Q = P.At * 5.; const Vec C{std::sin(Q.Y * 1.7 + Time * 1.3) + std::sin(Q.Z * 1.1 - Time * .7), .35 * std::sin(Q.X * 1.9 + Time), std::sin(Q.Y * 1.3 - Time * 1.1) + std::sin(Q.X * 1.6 + Time * .9)}; const Vec Want = Wind * std::min(1., .25 + P.Age) + Vec{0, .20 * (1 - .6 * K), 0} + C * (Curl_ * .16); P.Vel += (Want - P.Vel) * (1 - std::exp(-Dt * 3.2)); P.At += P.Vel * Dt; P.Size += P.Grow * Dt * (1 - .5 * K); P.Turn += Dt * .3;
		}
		std::erase_if(Puffs, [](const Puff& P) { return P.Age >= P.Life; });
	}
	double Smoke::Shows(const Puff& P) { const double K = P.Age / P.Life; return P.Thick * std::min(1., K * 9 + .25) * (1 - K) * (1 - K); }

	// ---- Poses, in the eyes' own measure
	static const Vec Lips{.004, -.050, -.062}; // a little higher and further out than they are, so that one sees what one does
	static Frame3 BeerLow() { return Along({.165, -.300, -.40}, {-.13, 1, .02}, {-.5, 0, .85}); }
	static Frame3 BeerAway() { return Along({.30, -.80, -.16}, {.1, 1, 0}, {-.5, 0, .85}); }
	static Frame3 BeerUp(double Tilt) { const Vec Up{-.13, std::cos(Tilt), std::sin(Tilt)}; const Vec U = Up.Unit(); return Along(Lips + Vec{0, 0, -.004} - U * (Glass::Tall - .004), U, {-.5, -.6, .3}); } // the bottle's mouth at the lips
	static Frame3 TumblerUp(double Tilt) { const Vec U = Vec{-.10, std::cos(Tilt), std::sin(Tilt)}.Unit(), Edge = (Vec{0, -1, 0} + U * U.Y).Unit(); return Along(Lips + Vec{0, .002, 0} - Edge * (Glass::Wide - .002) - U * Glass::Low, U, {-.2, -.9, .3}); } // the lowest of its rim at the lips
	static Frame3 SmokeLow() { return Along({.135, -.188, -.330}, {-.50, .28, -1}, {0, 1, 0}); }
	static Frame3 SmokeAway() { return Along({.28, -.78, -.12}, {-.1, -.6, -.8}, {0, 1, 0}); }
	static Frame3 SmokeUp() { return Along(Lips + Vec{.002, 0, .006}, {.05, -.16, -1}, {.25, 1, 0}); }
	static Frame3 PackLow() { return Along({-.050, -.195, -.320}, {.14, .94, -.30}, {.16, .28, .9}); } static Frame3 PackAway() { return Along({-.28, -.80, -.12}, {0, 1, -.2}, {0, 0, 1}); }
	static Frame3 FireLow() { return Along({-.26, -.72, -.14}, {0, 1, -.1}, {.4, 0, 1}); }
	static Frame3 FireUp(double Length) { const Vec Tip = SmokeUp().Of({0, Length, 0}); return Along(Tip + Vec{-.012, -.062, -.004}, {.10, 1, .02}, {.35, 0, 1}); } // the flame just under the tip

	Frame3 BodyIn(const Frame3& E, const Body& B, double Pitch) { const Frame3 F = ToBody(B, Pitch); const auto W = [&](const Vec& V) { return E.Right * F.Right.Dot(V) + E.Up * F.Up.Dot(V) + E.Out * F.Out.Dot(V); }; return {E.At - W(F.At), W({1, 0, 0}), W({0, 1, 0}), W({0, 0, 1})}; }
	Frame3 InWorld(const Gaze& G, const Frame3& F)
	{
		const Vec Fwd = WayOf(G.Yaw, G.Pitch), R0{std::cos(G.Yaw), 0, -std::sin(G.Yaw)}, U0 = R0.Cross(Fwd); const Vec R = R0 * std::cos(G.Roll) - U0 * std::sin(G.Roll), U = U0 * std::cos(G.Roll) + R0 * std::sin(G.Roll); const auto W = [&](const Vec& V) { return R * V.X + U * V.Y - Fwd * V.Z; }; return {G.At + W(F.At), W(F.Right), W(F.Up), W(F.Out)};
	}
	static Frame3 InEyes(const Gaze& G, const Frame3& W) { const Frame3 E = InWorld(G, Frame3{}); const auto In = [&E](const Vec& V) { return Vec{E.Right.Dot(V), E.Up.Dot(V), E.Out.Dot(V)}; }; return {In(W.At - E.At), In(W.Right), In(W.Up), In(W.Out)}; } // the other way round
	Frame3 Ledge::Stands() const { const Vec R{std::cos(Yaw), 0, -std::sin(Yaw)}, O{std::sin(Yaw), 0, std::cos(Yaw)}; return Along(Glass, {0, 1, 0}, O * .85 - R * .5); }
	Frame3 Ledge::Rests() const { const Vec R{std::cos(Yaw), 0, -std::sin(Yaw)}, O{std::sin(Yaw), 0, std::cos(Yaw)}, In_ = (R * -.45 - O * .89).Unit(); return Along(Ash - In_ * (TrayR + .014) + Vec{0, TrayH + .0045, 0}, In_ - Vec{0, .10, 0}, {0, 1, 0}); } // its lips' end towards the hand, the ember over the bowl
	void Habits::Clears() { if (!On.bGlass || Has.Beer_.empty() || Has.Beer_.front().Left > .02) return; Has.Beer_.erase(Has.Beer_.begin()); Empties++; On.bGlass = false; Heard.push_back(HabitSound::Glass); }
	void Habits::Served(int Brand) { if (On.bGlass && !Has.Beer_.empty()) { Has.Beer_.erase(Has.Beer_.begin()); On.bGlass = false; } const Bottle B{Brand, 1., true, true}; if (Item == 1 && !Has.Beer_.empty()) Has.Beer_.insert(Has.Beer_.begin() + 1, B); else Has.Beer_.insert(Has.Beer_.begin(), B); if (int(Has.Beer_.size()) > Pockets::Room) Has.Beer_.pop_back(); }
	void Habits::AtTable(double Dt, const Gaze& Eyes)
	{
		if (!Table.bOn) { if (On.bGlass || On.bSmokes || On.Butts) On = Laid(); return; } // the glass goes along in the hand, the cigarette stays behind in the tray
		if (!On.bSmokes) return; On.Tobacco -= .000085 * Dt; On.Ash = std::min(.016, On.Ash + .000068 * Dt); const Frame3 F = Table.Rests(); ToRest += Dt * 16; while (ToRest > 1) { ToRest -= 1; if ((F.At - Eyes.At).Length() < 12) Air.Add(F.Of({0, .022 + On.Tobacco + On.Ash, 0}), {0, .15, 0}, 2.6, .0026, .022, .17); } if (On.Tobacco < .004) { On.bSmokes = false; On.Butts = std::min(6, On.Butts + 1); } // forgotten, it goes out by itself
	}
	void Habits::Leave(Dropped::Kinds K, const Gaze& G, const Frame3& F, const Vec& Vel, const Vec& Spin) { const Frame3 W = InWorld(G, F); if (Lying.size() >= 30) Lying.erase(Lying.begin()); Dropped D; D.Kind = K; D.Brand = S.Brand; D.At = W.At; D.Vel = Vel; D.Spin = Spin; D.Turn = Frame(W.Right, W.Up); D.bGlows = K == Dropped::Butt || K == Dropped::Roach; Lying.push_back(D); }
	// ---- for friends
	namespace { struct Bytes { std::vector<uint8_t> B; void N(int V) { B.push_back(uint8_t(V)); } void F(double V) { const float X = float(V); uint8_t Q[4]; std::memcpy(Q, &X, 4); B.insert(B.end(), Q, Q + 4); } }; struct Back2 { std::span<const uint8_t> B; size_t At = 0; bool bGood = true; int N() { if (At >= B.size()) { bGood = false; return 0; } return B[At++]; } double F() { if (At + 4 > B.size()) { bGood = false; return 0; } float X; std::memcpy(&X, B.data() + At, 4); At += 4; if (!std::isfinite(X) || std::abs(X) > 1.1e9f) { bGood = false; return 0; } return double(X); } }; }
	std::vector<uint8_t> Habits::Share(bool bUse) const
	{
		const Bottle* const O = Item == 1 && !Has.Beer_.empty() ? &Has.Beer_.front() : nullptr; Bytes P; P.N(int(Is)); P.N(Item); P.N(Style | Tries << 1); P.N(int(bLit) | bDrinks << 1 | bFailed << 2 | bStub << 3 | bPutAway << 4 | bUse << 5 | (O && O->bOpen) << 6 | (Aside > .5) << 7); P.N(S.Brand); P.N(std::min(Has.Hundreds(), 255)); P.N(Threw);
		for (const double V : {T, Time, Catch, Lit, Tilted, O ? O->Left : 0, S.Tobacco, S.Ash, Drag, Lungs, Blown, BlowFor, Gulp}) P.F(V); const bool bFresh = Threw && Flung.Age > 0 && Time - Flung.Age < 2; P.N(bFresh); if (bFresh) { P.N(Flung.Brand); for (const Vec& V : {Flung.At, Flung.Vel, Flung.Spin}) for (const double X : {V.X, V.Y, V.Z}) P.F(X); }
		if (Table.bOn) { P.N(int(On.bGlass) | On.bSmokes << 1 | On.bJoint << 2 | On.Butts << 3); P.N(On.Brand); for (const double V : {On.Left, On.Tobacco, On.Ash, Table.Yaw, Table.Glass.X, Table.Glass.Y, Table.Glass.Z, Table.Ash.X, Table.Ash.Y, Table.Ash.Z}) P.F(V); } return P.B; // only at a table: what stands there
	}
	bool Habits::Follow(std::span<const uint8_t> From)
	{
		Back2 P{From}; const int NowIs = P.N(), It = P.N(), St = P.N(), Fl = P.N(), Br = P.N(), Hu = P.N(), Th = P.N(); double V[13]; for (double& X : V) X = P.F(); const bool bFresh = P.N() == 1; Dropped D; if (bFresh) { D.Brand = std::min(P.N(), 5); for (Vec* X : {&D.At, &D.Vel, &D.Spin}) for (double* Y : {&X->X, &X->Y, &X->Z}) *Y = P.F(); } Laid Is_; Ledge At_; if (P.bGood && P.At < From.size()) { const int F_ = P.N(); Is_.bGlass = F_ & 1; Is_.bSmokes = F_ & 2; Is_.bJoint = F_ & 4; Is_.Butts = std::min(F_ >> 3, 6); Is_.Brand = std::min(P.N(), 5); Is_.Left = Clamp(P.F(), 0, 1); Is_.Tobacco = Clamp(P.F(), 0, .08); Is_.Ash = Clamp(P.F(), 0, .016); At_.bOn = true; for (double* Y : {&At_.Yaw, &At_.Glass.X, &At_.Glass.Y, &At_.Glass.Z, &At_.Ash.X, &At_.Ash.Y, &At_.Ash.Z}) *Y = P.F(); } if (!P.bGood || P.At != From.size() || NowIs > int(Doing_::Sets) || It > 4 || Br > 5 || (It == 0) != (NowIs == 0)) return false;
		On = Is_; Table = At_; if (bMirror && uint8_t(Th) != Threw && bFresh) { if (Lying.size() >= 30) Lying.erase(Lying.begin()); Lying.push_back(D); } bMirror = true; Threw = uint8_t(Th); const bool bNew = Doing_(NowIs) != Is || It != Item || std::abs(V[0] - T) > .18; Is = Doing_(NowIs); Item = It; Style = St & 1; Tries = St >> 1 & 15; bLit = Fl & 1; bDrinks = Fl & 2; bFailed = Fl & 4; bStub = Fl & 8; bPutAway = Fl & 16; bUses = Fl & 32; Aside = Fl & 128 ? 1 : 0;
		if (bNew) { T = V[0]; Gulp = V[12]; Blown = V[10]; BlowFor = V[11]; } if (std::abs(Time - V[1]) > .3) Time = V[1]; Catch = V[2]; Lit = V[3]; if (bNew) Tilted = Clamp(V[4], 0, 3); S.Brand = Br; Has.Cash = Hu * 100.; Has.Cigarettes = Has.Joints = 1; Has.bLighter = true; Has.Beer_.clear(); if (It == 1) Has.Beer_.push_back({Br, Clamp(V[5], 0, 1), (Fl & 64) != 0, true}); S.Tobacco = Clamp(V[6], 0, .08); S.Ash = Clamp(V[7], 0, .016); Drag = Clamp(V[8], 0, 1); Lungs = Clamp(V[9], 0, 5); return true;
	}
	Frame3 EyesIn(const Poser& P, double Pitch) { const size_t K = size_t(Joint::Spine3); const Quat& Q = P.S.Turn[K]; Frame3 F; F.At = Q.Turn(EyesOf(P.B) - P.B.At[K]) + P.S.At[K]; F.Right = {1, 0, 0}; F.Up = {0, std::cos(Pitch), std::sin(Pitch)}; F.Out = {0, -std::sin(Pitch), std::cos(Pitch)}; return F; } // the eyes go where the chest goes, but look level
	Frame3 FaceIn(const Poser& P, const Vec& Mouth, double Pitch, double Tall)
	{
		const Quat& Q = P.S.Turn[size_t(Joint::Head)]; const Vec Is = P.S.Of(P.B, Joint::Head, Mouth), Way = Q.Turn({0, 0, -1}); const double Yaw = std::atan2(-Way.X, -Way.Z), C = std::cos(Yaw), S = std::sin(Yaw), Cp = std::cos(Pitch), Sp = std::sin(Pitch);
		Frame3 F; F.Right = {C, 0, -S}; F.Up = {S * Sp, Cp, C * Sp}; F.Out = {S * Cp, -Sp, C * Cp}; const Vec L = Lips * (1 / Tall); F.At = Is - F.Right * L.X - F.Up * L.Y - F.Out * L.Z; return F;
	}
	double Habits::AtLips() const
	{
		double D = 9; if (Item == 1 && S.bBottle) D = ((InTumbler(S.Brand) ? S.Bottle.Of({0, Glass::Low, 0}) : S.Bottle.Of({0, Glass::Tall - .004, 0})) - Lips).Length() - (InTumbler(S.Brand) ? Glass::Wide : 0); else if (bSmoke() && S.bCigarette) D = (S.Cigarette.At - Lips).Length(); return 1 - Ease((D - .02) / .22);
	}
	void ArmsUp(Poser& P, const HandGoal& L, const HandGoal& R, const Frame3& E)
	{
		const auto Way = [&E](const Vec& V) { return E.Right * V.X + E.Up * V.Y + E.Out * V.Z; }; for (const bool W : {false, true}) { const HandGoal& G = W ? R : L; if (!G.bOn) continue; P.Reach(W, E.Of(G.Wrist), {Way(G.F.X), Way(G.F.Y), Way(G.F.Z)}, Way(G.Pole), .06); P.Fingers(W, G.Fingers); }
	}
	Gaze GazeOf(const Frame3& B, const Frame3& E, double Tall)
	{
		const auto W = [&B](const Vec& V) { return B.Right * V.X + B.Up * V.Y + B.Out * V.Z; }; const Vec Fwd = W(E.Out) * -1., Rt = W(E.Right); Gaze G; G.At = B.Of(E.At * Tall); G.Yaw = std::atan2(-Fwd.X, -Fwd.Z); G.Pitch = std::asin(Clamp(Fwd.Y, -1, 1)); const Vec R0{std::cos(G.Yaw), 0, -std::sin(G.Yaw)}, U0 = R0.Cross(Fwd); G.Roll = std::atan2(-Rt.Dot(U0), Rt.Dot(R0)); return G;
	}
	void Habits::Fall(double Dt, const std::function<double(double, double)>& Ground)
	{
		for (size_t I = 0; I < Lying.size(); I++)
		{
			Dropped& D = Lying[I]; D.Age += Dt; if (D.bGlows && D.Age > 40) D.bGlows = false; if (D.bLies) continue;
			const double R = D.Kind == Dropped::Bottle_ ? .031 : D.Kind == Dropped::Cap ? .006 : .004; D.Vel.Y -= 9.81 * Dt; D.At += D.Vel * Dt; if (const double W = D.Spin.Length(); W > 1e-3) D.Turn = (About(D.Spin, W * Dt) * D.Turn).Unit();
			const double H = Ground(D.At.X, D.At.Z) + R; if (D.At.Y > H) continue;
			const double Hard = -D.Vel.Y + .35 * std::hypot(D.Vel.X, D.Vel.Z); D.At.Y = H; if (D.Kind == Dropped::Bottle_ && Hard > 5.2) { Heard.push_back(HabitSound::Smash); Lying.erase(Lying.begin() + std::ptrdiff_t(I--)); continue; } // glass on a road
			if (D.Kind == Dropped::Bottle_ && Hard > .7) Heard.push_back(HabitSound::Glass); else if (D.Kind == Dropped::Cap && Hard > .8) Heard.push_back(HabitSound::Drop);
			D.Vel = {D.Vel.X * .55, std::max(0., -D.Vel.Y * .30), D.Vel.Z * .55}; const Vec U = D.Turn.Turn({0, 1, 0}); D.Turn = (Slerp({}, SwingOver(U, Vec{U.X, 0, U.Z}.Length() > .05 ? Vec{U.X, 0, U.Z} : Vec{1, 0, 0}), .6) * D.Turn).Unit(); D.Spin = Vec{D.Vel.Z / R, 0, -D.Vel.X / R} * .5; // it comes to lie on its side, and rolls on a little
			if (D.Vel.Length() < .12) { D.bLies = true; D.Vel = D.Spin = {}; D.Turn = (SwingOver(D.Turn.Turn({0, 1, 0}), Vec{U.X, 0, U.Z}.Length() > .05 ? Vec{U.X, 0, U.Z} : Vec{1, 0, 0}) * D.Turn).Unit(); }
		}
	}

	void Habits::Step(const HabitInput& In, const Gaze& Eyes, const Vec& Moving, const std::function<double(double, double)>& Ground, const Vec& Wind, double Dt)
	{
		using enum Doing_; T += Dt; Time += Dt; Sees = Eyes; AtTable(Dt, Eyes); Aside += ((In.bAside ? 1 : 0) - Aside) * (1 - std::exp(-Dt * 8)); const bool bHand = Aside < .3; const Vec Wrist = Moving + WayOf(Eyes.Yaw, 0) * .3; const auto Say = [this](HabitSound W) { Heard.push_back(W); };
		Beer const* const Kind = Item == 1 && !Has.Beer_.empty() ? &Beers()[size_t(Has.Beer_.front().Brand)] : nullptr; Bottle* const B = Item == 1 && !Has.Beer_.empty() ? &Has.Beer_.front() : nullptr;
		// Alcohol takes its time to arrive, and leaves slowly; the other thing is quicker both ways.
		{ const double In_ = std::min(Belly, Dt / 45.); Belly -= In_; Drunk = Clamp(Drunk + In_ - Dt / 1500, 0, 1); High = Clamp(High - Dt / 420, 0, 1); if (Burps > 0) { Burps -= Dt; if (Burps <= 0) Say(HabitSound::Burp); } }
		switch (Is)
		{
		case Nothing:
			S = Seen(); Item = 0; if (!bHand) break;
			if (Table.bOn && (In.bDrink || In.bPuff))
			{
				if (In.bDrink && On.bGlass && On.Left <= .02 && Has.Beer_.size() > 1) Clears(); if (In.bDrink && !Has.Beer_.empty() && !(On.bGlass && On.Left <= .02)) { if (!On.bGlass) std::stable_sort(Has.Beer_.begin(), Has.Beer_.end(), [](const Bottle& X, const Bottle& Y) { return X.bOpen > Y.bOpen; }); Item = 1; S.Brand = Has.Beer_.front().Brand; To(On.bGlass ? Fetches : Takes); }
				else if (In.bPuff && On.bSmokes) { Item = On.bJoint ? 3 : 2; S.Tobacco = On.Tobacco; S.Ash = On.Ash; bLit = true; Drag = 0; To(Fetches); } else if (In.bPuff && Has.bLighter && Has.Cigarettes + Has.Joints > 0) { Item = Has.Cigarettes > 0 ? 2 : 3; S.Tobacco = Item == 2 ? .060 : .078; S.Ash = 0; bLit = false; To(Packs); if (Item == 2) Say(HabitSound::Paper); } break;
			}
			if (In.bBeer && !Has.Beer_.empty()) { std::stable_sort(Has.Beer_.begin(), Has.Beer_.end(), [](const Bottle& X, const Bottle& Y) { return X.bOpen > Y.bOpen; }); Item = 1; S.Brand = Has.Beer_.front().Brand; To(Takes); } // the opened one first
			else if (In.bSmoke && Has.Cigarettes > 0 && Has.bLighter) { Item = 2; S.Tobacco = .060; S.Ash = 0; bLit = false; To(Packs); Say(HabitSound::Paper); }
			else if (In.bMoney && Has.Hundreds() > 0) { Item = 4; Style = 0; bPutAway = false; To(Fans); }
			else if (In.bJoint && Has.Joints > 0 && Has.bLighter) { Item = 3; S.Tobacco = .078; S.Ash = 0; bLit = false; To(Packs); }
			break;
		// ---- beer
		case Takes: if (T >= .62) { if (B && !B->bOpen) To(Uncaps); else To(Holds); } break;
		case Uncaps: if (T >= .62 && T - Dt < .62) Say(HabitSound::Cap); if (T >= .70 && T - Dt < .70) { Say(HabitSound::Hiss); if (B) B->bOpen = true; S.Foam = 1; } if (T >= 1.02 && T - Dt < 1.02) Leave(Dropped::Cap, Eyes, S.Cap, Wrist + Vec{-.6 * std::cos(Eyes.Yaw), .7, .6 * std::sin(Eyes.Yaw)}, {9, 14, 3}); if (T >= 1.45) To(Holds); break;
		case Holds:
			if (!B) { Is = Nothing; break; } if (!bHand) break;
			if (Table.bOn) { if (Wants(In) && B->Left > .02) { bDrinks = false; Gulp = 0; Was = Tilted; To(Lifts); } else if (T > .45) To(Sets); break; }
			if (In.bThrow) { Leave(Dropped::Bottle_, Eyes, S.Bottle, Moving + WayOf(Eyes.Yaw, Eyes.Pitch + .22) * 9.5, InWorld(Eyes, S.Bottle).Right * -11); Flung = Lying.back(); Flung.Age = Time; Threw = uint8_t(Threw % 250 + 1); Empties += B->Left < .06; Has.Beer_.erase(Has.Beer_.begin()); Is = Nothing; break; }
			if (In.bUse && B->Left > .02) { bDrinks = false; Gulp = 0; Was = Tilted; To(Lifts); } else if (In.bBeer) { if (B->Left > .02) { To(Drops); bStub = false; } else { Leave(Dropped::Bottle_, Eyes, S.Bottle, Wrist, {1.5, 0, 1}); Flung = Lying.back(); Flung.Age = Time; Threw = uint8_t(Threw % 250 + 1); Empties++; Has.Beer_.erase(Has.Beer_.begin()); Is = Nothing; } }
			break;
		case Lifts: if (T >= .62) To(Drinks); break;
		case Drinks:
		{
			Gulp += Dt; if (Gulp > .30 && Gulp - Dt <= .30) { Say(HabitSound::Gulp); Sips++; } const double Sip = std::min(B ? B->Left : 0, Dt * (B && InTumbler(B->Brand) ? .125 : .062) / .55); if (B && Gulp > .12 && Gulp < .67) { B->Left -= Sip; Belly += Sip * Kind->Strong * 3.6; } // four strong ones make a merry evening
			if (Gulp > .74) { Gulp = 0; if (!Wants(In) || !B || B->Left < .02) { To(Lowers); if (B && B->Left < .03) B->Left = 0; if (Rnd() < .5) Burps = 2 + 3 * Rnd(); } } break;
		}
		case Lowers: if (T >= .35 && T - Dt < .35 && Rnd() < .45) Say(HabitSound::Ahh); if (T >= .70) To(Holds); break;
		// ---- smoke: out of the pack, between the lips, and a flame to it
		case Packs: if (Item == 2 && T >= .50 && T - Dt < .50) Say(HabitSound::Paper); if (T >= (Item == 2 ? 1.75 : .95)) { To(Lights); Tries = 0; bFailed = Rnd() < .38; Catch = .78; if (Item == 2) Has.Cigarettes--; else Has.Joints--; } break;
		case Lights:
			if (T >= .42 && T - Dt < .42) Say(HabitSound::Lid);
			if (T >= Catch && T - Dt < Catch) { Say(HabitSound::Spark); Tries++; if (bFailed && Tries < 3) { Catch += .42; bFailed = Rnd() < .35; } else { Lit = Catch; Say(HabitSound::Flame); Catch = 1e9; } }
			if (Catch > 1e8 && T > Lit + .35 && !bLit) { bLit = true; Say(HabitSound::Draw); } if (bLit) { Drag = std::min(1., Drag + Dt / 1.1); Lungs += Dt; }
			if (bLit && T > Lit + 1.68) { Say(HabitSound::LidShut); BlowFor = 0; To(Lowers); Is = Smokes; T = -.75; Up_ = 1; Drag = 0; Blown = -.55; BlowFor = .9; Drags++; } break;
		case Smokes:
			if (!bHand && T > 0) { T = .01; break; } if (T > 0 && Wants(In) && bLit && S.Tobacco > .004) { To(Draws); break; } if (Table.bOn && T > .3) { if (T > 1e3) S.Ash = 0; To(Sets); break; }
			if ((In.bThrow || (Item == 2 ? In.bSmoke : In.bJoint)) && T > 0) { To(Drops); bStub = true; break; }
			if (S.Tobacco < .004 && T > 0) { To(Drops); bStub = true; break; } if (S.Ash > .009 && T > .4 && T < 1e3) { T = 1e3; Say(HabitSound::Tap); } if (T > 1e3 + .22 && S.Ash > .002) { const Frame3 W = InWorld(Eyes, S.Cigarette); Air.Add(W.Of({0, .022 + S.Tobacco, 0}), {0, -.3, 0}, .5, .004, .01, .5); S.Ash = 0; } if (T > 1e3 + .5) T = .5; break; // a tap of the finger
		case Draws:
			if (T >= .48) { if (T - Dt < .48) { Say(HabitSound::Draw); Lungs = 0; } Drag = std::min(1., Drag + Dt / .22); Lungs += Dt; if ((!Wants(In) && T > 1.25) || Lungs > 3.2 || S.Tobacco < .003) { To(Smokes); T = -.62; Drags++; Drag = 0; Blown = Item == 3 ? -1.35 : -.42; BlowFor = .55 + Lungs * .75; if (Item == 3) { High = Clamp(High + .055 * Lungs, 0, 1); if (Lungs > 2.3 && Rnd() < .7) { Blown = -.25; Say(HabitSound::Cough); } } } }
			break;
		case Fans: // once more for the whole arm, once more to put it away; it stays for the phone in the other hand until one has shown off enough
			if (!bPutAway && T >= .62 && T - Dt < .62) Say(HabitSound::Fan); if (Style == 1 && !bPutAway && T >= 1.15 && T - Dt < 1.15) Say(HabitSound::Fan); if (In.bMoney && !bPutAway && T > (Style ? 2.6 : 2.3)) { bPutAway = true; T = 0; Say(HabitSound::Fan); }
			if (bPutAway && T > 1.2) { if (Style == 0 && Has.Hundreds() >= 20) { Style = 1; bPutAway = false; T = 0; } else Is = Nothing; } break;
		// ---- at a table: the hand goes to what stands there and lifts it off; and sets it down and lets go
		case Fetches: if (!Table.bOn) { Is = Nothing; break; } if (T >= .45 && T - Dt < .45) { if (Item == 1) { On.bGlass = false; Say(HabitSound::Drop); } else On.bSmokes = false; } if (T >= 1.0) { Gulp = 0; bDrinks = false; Was = Tilted; To(Item == 1 ? B && B->Left > .02 ? Lifts : Holds : Draws); } break;
		case Sets:
			if (!Table.bOn) { if (T < .6) { To(Item == 1 ? Holds : Smokes); } else Is = Nothing; break; }
			if (T >= .6 && T - Dt < .6) { if (Item == 1 && B) { On.bGlass = true; On.Brand = B->Brand; On.Left = B->Left; Say(HabitSound::Glass); } else if (Item != 1) { On.bJoint = Item == 3; On.Tobacco = S.Tobacco; On.Ash = S.Ash > .007 ? 0 : S.Ash; if (S.Ash > .007) Say(HabitSound::Tap); if (S.Tobacco < .004) { On.bSmokes = false; On.Butts = std::min(6, On.Butts + 1); Say(HabitSound::Stub); } else On.bSmokes = true; } }
			if (T >= 1.05) Is = Nothing; break;
		case Drops: if (bStub) { if (T >= .35 && T - Dt < .35) { Leave(Item == 3 ? Dropped::Roach : Dropped::Butt, Eyes, S.Cigarette, Wrist + Vec{0, .4, 0}, {6, 2, 9}); S.bCigarette = false; } if (T >= .95) { Say(HabitSound::Stub); if (!Lying.empty()) Lying.back().bGlows = false; Is = Nothing; } } else if (T >= .5) Is = Nothing; break;
		}
		// What burns, burns: faster while somebody draws on it.
		const bool bGone = Is == Sets && T >= .6, bYet = Is == Fetches && T < .45; if (bSmoke() && bLit && Is != Drops && !bGone && !bYet) { const double Fast = (Drag > .3 ? .0042 : .000085) * (Item == 3 ? .8 : 1), Eat = std::min(S.Tobacco, Fast * Dt); S.Tobacco -= Eat; S.Ash = std::min(.016, S.Ash + Eat * .8); } S.Ember += ((bSmoke() && bLit ? Drag > .3 ? 1 : .22 + .04 * std::sin(Time * 2.1) : 0) - S.Ember) * (1 - std::exp(-Dt * (Drag > .3 ? 7 : 2.2))); if (!bLit) S.Ember = 0;
		if (Is == Nothing) { S = Seen(); Item = 0; bLit = false; } else Pose(Dt, Eyes.Pitch);
		// Smoke: a thread from the tip, and a cloud from the mouth.
		if (bSmoke() && bLit && S.bCigarette && !bGone && !bYet) { ToSmoke += Dt * (Drag > .3 ? 6 : 26); const Frame3 W = InWorld(Eyes, S.Cigarette); while (ToSmoke > 1) { ToSmoke -= 1; Air.Add(W.Of({0, .022 + S.Tobacco + S.Ash, 0}), Moving * .4 + Vec{0, .16, 0}, 2.6, .0028, .024, .21); } }
		if (Blown < BlowFor && BlowFor > 0) { const double Was_ = Blown; Blown += Dt; if (Was_ < 0 && Blown >= 0) Say(HabitSound::Blow); if (Blown > 0) { const Vec Way = WayOf(Eyes.Yaw, Eyes.Pitch - .22), Mouth = InWorld(Eyes, Along(Lips + Vec{0, 0, -.02}, {0, 1, 0}, {0, 0, 1})).At; const double K = Blown / BlowFor; for (int I = 0; I < (std::fmod(Time * 90, 1.) < 90 * Dt ? 1 : 0); I++) Air.Add(Mouth, Moving + Way * (1.7 * (1 - .55 * K)) + Vec{(Rnd() - .5) * .34, (Rnd() - .5) * .30, (Rnd() - .5) * .34}, Item == 3 ? 3.4 : 2.7, .016, .15, (Item == 3 ? .40 : .28) * (1 - .5 * K)); if (Blown >= BlowFor) BlowFor = 0; } }
		Air.Step(Dt, Wind); Fall(Dt, Ground);
	}

	void Habits::Pose(double Dt, double Pitch)
	{
		using enum Doing_; const double Breath = std::sin(Time * 1.5) * .0035, Bob = std::sin(Time * .8) * .002; const auto Live = [&](Frame3 F) { F.At.Y += Breath; F.At.X += Bob; return F; }; S.bBottle = S.bCap = S.bPack = S.bLighter = false; S.Left = S.Right = {}; S.Money.clear(); S.Foam = std::max(0., S.Foam - Dt / 7);
		if (Item == 1)
		{
			const Bottle& B = Has.Beer_.front(); S.bBottle = true; S.Level = B.Left; S.Brand = B.Brand; const bool bLow = InTumbler(B.Brand); const auto Set = [bLow](Frame3 F) { if (bLow) F.At += F.Up * .039; return F; }; /* the hand is where a bottle would have it */ const double Need = Glass::Pours(std::max(.03, B.Left), bLow) + .10, Back_ = Clamp((Need - .85) * .42, .06, .5); // the emptier, the further the head goes back
			Up_ = Is == Lifts ? Ease(T / .62) : Is == Drinks ? 1 : Is == Lowers ? 1 - Ease(T / .70) : 0; S.Pitch = Back_ * Up_; Tilted += (Need - Tilted) * (1 - std::exp(-Dt * 9)); const double Tilt = Clamp(Tilted - Pitch, .3, 2.5); // Pitch is the view's own, and holds the head's share already
			const Frame3 Low_ = Set(BeerLow()), Gone_ = Set(BeerAway()); Frame3 F = Live(Low_); if (Is == Takes) F = Between(Gone_, Low_, Ease(T / .6)); else if (Is == Uncaps) F = Between(BeerLow(), Along({.045, -.262, -.345}, {-.05, 1, .10}, {-.3, 0, .9}), Ease(T / .35) * (1 - Ease((T - 1.0) / .45))); else if (Is == Drops) F = Between(Low_, Gone_, Ease(T / .5)); const bool bReach = Is == Fetches || Is == Sets; if (bReach) { const Frame3 There_ = InEyes(Sees, Table.Stands()); F = Between(Low_, There_, Is == Sets ? Ease(T / .6) : 1 - Ease((T - .45) / .5)); }
			if (Up_ > 0) { // up in a bow, so that it never comes through the chin: the mouth of the bottle leads
				const Frame3 M = Set(Along({.075, -.235, -.235}, {-.12, .92, .36}, {-.5, -.3, .5})), U = bLow ? TumblerUp(Tilt) : BeerUp(Tilt); F = Between(Low_, Between(M, U, Up_), Up_); }
			if (Aside > .001) F = Between(F, Gone_, Ease(Aside)); S.Bottle = F; S.Right = HandOn(F, bLow ? Holds::Tumbler : Holds::Bottle, true); if (bReach) { const double Off = Is == Sets ? Ease((T - .6) / .42) : 1 - Ease(T / .42); S.Right = Between(S.Right, HandOn(SmokeAway(), Holds::Cigarette, true), Off, true); if (Is == Sets ? T >= .6 : T < .45) S.bBottle = false; } /* it stands there, and the hand is empty */ S.Tilt = std::acos(Clamp(F.Up.Y * std::cos(Pitch) - F.Up.Z * std::sin(Pitch), -1, 1));
			if (Is == Uncaps)
			{
				S.bCap = !B.bOpen || T < 1.02; Frame3 C = F; C.At = F.Of({0, Glass::Tall - .004, 0}); const double Off = Ease((T - .62) / .25), Turn_ = -1.1 * Ease((T - .36) / .3); C.Right = F.Right * std::cos(Turn_) + F.Out * std::sin(Turn_); C.Out = C.Right.Cross(C.Up); C.At += (F.Up * .06 + Vec{-.05, .02, .02}) * Off; S.Cap = C;
				const Frame3 Way = Along({-.22, -.62, -.2}, {.2, 1, 0}, {0, 0, 1}); Frame3 H = C; H = Along(C.At, F.Up * 1 + Vec{0, 0, .1}, C.Out); H = Between(Way, H, Ease(T / .34)); if (T > 1.02) H = Between(H, Way, Ease((T - 1.02) / .4)); S.Left = HandBy(H, LiesIn(Holds::Joint), Holds::Bill, false); S.Left.Fingers = Between(Grasp(Holds::Relaxed), Grasp(Holds::Bill), Ease((T - .1) / .22) * (1 - Ease((T - 1.0) / .12)));
			}
			return;
		}
		if (Item == 4) { Spread(); return; }
		// ---- cigarette or joint
		S.bCigarette = true; S.bJoint = Item == 3; const double Whole = Item == 3 ? .100 : .083; Frame3 C = Live(SmokeLow()); double Fingers_ = 1; bool bLipsHold = false;
		if (Is == Packs && Item == 2)
		{
			// The left hand shows the pack; one is drawn out of it and goes to the lips; the pack goes away.
			S.bPack = T < 1.7; const Frame3 P = Between(PackAway(), PackLow(), Ease(T / .5) * (1 - Ease((T - 1.15) / .5))); S.Pack = P; S.Pulled = .055 * Ease((T - .62) / .38); const Frame3 In_ = Along(P.Of({.0231, .0190 + S.Pulled, .0176}), P.Up, P.Out); // the one that stands out
			const Frame3 Out_ = Along(In_.Of({0, .083, 0}), P.Up * -1., P.Out * -1.); Frame3 G = Out_; if (T > .98) { const Frame3 Mid = Along({.05, -.17, -.24}, {.1, -.3, -1}, {.4, .9, 0}); const double K = Ease((T - .98) / .72); G = Between(Between(Out_, Mid, K), Between(Mid, SmokeUp(), K), K); }
			C = G; S.Left = HandOn(P, Holds::Pack, false); const Frame3 End = Along(In_.Of({0, .078, 0}), P.Up, P.Out); const HandGoal Pinch = HandBy(End, Pull, Holds::Joint, true), Away_ = HandOn(SmokeAway(), Holds::Cigarette, true); S.Right = T < .98 ? Between(Away_, Pinch, Ease((T - .08) / .52), true) : Between(HandBy(Along(G.Of({0, .005, 0}), G.Up * -1., G.Out * -1.), Pull, Holds::Joint, true), HandOn(G, Holds::Cigarette, true), Ease((T - 1.15) / .5), true); if (T < .98) S.Right.Fingers = Between(Grasp(Holds::Relaxed), Grasp(Holds::Joint), Ease((T - .3) / .28)); S.bCigarette = T > .98; S.Cigarette = C; S.Lid = 0; return;
		}
		if (Is == Packs) C = Between(SmokeAway(), SmokeUp(), Ease(T / .9));
		else if (Is == Lights)
		{
			bLipsHold = true; C = SmokeUp(); S.bLighter = true; const double End = bLit ? Ease((T - Lit - 1.12) / .55) : 0; const Frame3 Fire = FireUp(Whole); S.Lighter = Between(FireLow(), Fire, Ease(T / .55) * (1 - End)); S.Lid = Ease((T - .40) / .14) * (1 - Ease((T - Lit - 1.28) / .14) * (Catch > 1e8 ? 1 : 0)); const double Since = Catch > 1e8 ? T - Lit : T - (Catch - .42); S.Wheel = (Tries + Ease((T - Catch + .12) / .12)) * 2.2; S.Flame = Catch > 1e8 ? Clamp(Since / .10, 0, 1) * (1 - Ease((T - Lit - 1.22) / .10)) : Tries && Since < .06 ? .15 : 0;
			S.Left = HandOn(S.Lighter, Holds::Lighter, false); const double Thumb = T > Catch - .15 && T < Catch + .05 ? 1 - std::abs(T - Catch + .05) / .10 : Catch > 1e8 ? .8 : 0; S.Left.Fingers.Bend[0][1] += .35 * Clamp(Thumb, 0, 1); S.Left.Fingers.Oppose += .15 * Clamp(Thumb, 0, 1);
			S.Right = HandOn(Between(SmokeUp(), SmokeLow(), Ease(T / .55) * (1 - Ease((T - Lit - .75) / .5) * (Catch > 1e8 ? 1 : 0))), Holds::Cigarette, true); // the right hand leaves it to the lips and comes back for it
			S.Pitch = -.10 * Ease(T / .5) * (1 - End);
		}
		else if (Is == Smokes) { Up_ = T < 0 ? Ease(-T / .75) : 0; C = Between(Live(SmokeLow()), SmokeUp(), Up_); if (T > 1e3) C.At.Y -= .012 * std::sin(Pi * Clamp((T - 1e3) / .3, 0, 1)); }
		else if (Is == Fetches || Is == Sets) { const Frame3 There_ = InEyes(Sees, Table.Rests()); Up_ = 0; C = Between(Live(SmokeLow()), There_, Is == Sets ? Ease(T / .6) : 1 - Ease((T - .45) / .5)); }
		else if (Is == Draws) { Up_ = Ease(T / .48); C = Between(Live(SmokeLow()), SmokeUp(), Up_); }
		else if (Is == Drops) { const double K = Ease(T / .35); C = Between(SmokeLow(), Along({.18, -.21, -.42}, {-.2, -.3, -1}, {0, 1, 0}), K); if (T > .35) { C = Between(C, SmokeAway(), Ease((T - .35) / .5)); S.bCigarette = false; Fingers_ = 1 - Ease((T - .3) / .15); } }
		if (Aside > .001 && !bLipsHold) C = Between(C, SmokeAway(), Ease(Aside));
		S.Cigarette = C; if (!bLipsHold) { S.Right = HandOn(C, Holds::Cigarette, true); S.Right.Fingers = Between(Grasp(Holds::Relaxed), S.Right.Fingers, Fingers_); } if (Is == Fetches || Is == Sets) { S.Right = Between(S.Right, HandOn(SmokeAway(), Holds::Cigarette, true), Is == Sets ? Ease((T - .6) / .42) : 1 - Ease(T / .42), true); if (Is == Sets ? T >= .6 : T < .45) S.bCigarette = false; }
	}

	// ---- Showing off. Two ways: a fan in the hand, notes all round the thumb; and a whole pile laid up the forearm, on edge, one against the other.
	static double Dice(int K, int Which) { uint32_t N = uint32_t(K) * 2654435761u ^ uint32_t(Which) * 40503u * 65537u; N ^= N >> 15; N *= 2246822519u; N ^= N >> 13; return double(N & 0xffffff) / 16777216. * 2 - 1; }
	void Habits::Spread()
	{
		const double In_ = bPutAway ? 1 - Ease((T - .55) / .6) : Ease(T / .65); const Vec Sway{0, .0035 * std::sin(Time * 1.5), .002 * std::sin(Time * .8)}; 
		HandGoal Down; Down.bOn = true; Down.Wrist = {-.25, -.78, -.15}; Down.F.X = Vec{.3, -.6, -.7}.Unit(); Down.F.Y = Vec{.9, .3, .1}; Down.F.Y = (Down.F.Y - Down.F.X * Down.F.X.Dot(Down.F.Y)).Unit(); Down.F.Z = Down.F.Y.Cross(Down.F.X); Down.Pole = {-.6, -1, .3}; Down.Fingers = Grasp(Holds::Relaxed); const HandGoal Low = HandOn(SmokeAway(), Holds::Cigarette, true);
		if (Style == 0)
		{
			// Held by the thumb in front and two fingers behind. They open one after the other, the left one on top, not quite evenly, and no two at the same length.
			const int N = std::min(26, std::max(1, Has.Hundreds())), Small = N > 8 ? 3 : 0, All = N + Small; const Vec P = Vec{-.012, -.080, -.300} + Sway; HandGoal Up; Up.bOn = true; Up.F.X = Vec{.10, .20, -1}.Unit(); Vec Y{.34, .94, .16}; Up.F.Y = (Y - Up.F.X * Up.F.X.Dot(Y)).Unit(); Up.F.Z = Up.F.Y.Cross(Up.F.X); Up.Fingers = Grasp(Holds::Joint); for (int J = 0; J < 3; J++) { Up.Fingers.Bend[1][J] *= .62; Up.Fingers.Bend[2][J] *= .70; Up.Fingers.Bend[3][J] *= .42; Up.Fingers.Bend[4][J] *= .30; } Up.Wrist = P - Up.F.X * .092 - Up.F.Y * .080 - Up.F.Z * .044; Up.Pole = {-.55, -1, .35}; S.Left = Between(Down, Up, In_, false);
			const Vec Pin = S.Left.Wrist + S.Left.F.X * .092 + S.Left.F.Y * .080 + S.Left.F.Z * .044, Out = (S.Left.F.X * -1.).Unit(), Side = Out.Cross(S.Left.F.Y) * -1., Top = Side.Cross(Out) * -1.; const double Wide = std::min(3.75, .10 + .155 * All), Mid = .62;
			for (int K = 0; K < All; K++)
			{
				const double Q = All > 1 ? double(K) / (All - 1) : .5, Late = bPutAway ? Ease((.62 - T) / .55) : Ease((T - .62 - .38 * Q) / .62), Angle = Mid + ((.5 - Q) * Wide + Dice(K, 1) * .030) * Late + Dice(K, 2) * .012, Far = .0610 + (Dice(K, 3) * .0065 + .004) * Late; const Vec Dir = Side * std::cos(Angle + Pi / 2 - Mid) + Top * std::sin(Angle + Pi / 2 - Mid); const double Lift = .055 + .035 * Dice(K, 4) + .010 * std::sin(Time * 2.1 + K * .7);
				Note M; const Vec Flat = Out.Cross(Dir); M.F.Right = Dir; M.F.Out = (Out * std::cos(Lift) + Flat * std::sin(Lift)).Unit(); M.F.Up = M.F.Out.Cross(M.F.Right).Unit(); M.F.At = Pin + Dir * Far - Out * (.00036 * K - .0065); M.Bend = uint8_t((K * 7 + 3) % 3); M.Worth = K >= N ? 20 : 100; S.Money.push_back(M); // a few twenties at the end of it
			}
			const double Sweep = Ease((T - .55) / 1.05); if (!bPutAway && T < 2.3) { const double A = Pi / 2 + Wide * (.12 - .62 * Sweep); const Vec Dir = Side * std::cos(A) + Top * std::sin(A); HandGoal Fan_; Fan_.bOn = true; Fan_.F.X = Vec{-.80, .42, -.30}; Fan_.F.X = (Fan_.F.X - Out * (Fan_.F.X.Dot(Out) + .12)).Unit(); Fan_.F.Y = (Out * -1. - Fan_.F.X * Fan_.F.X.Dot(Out * -1.)).Unit(); Fan_.F.Z = Fan_.F.X.Cross(Fan_.F.Y); Fan_.Fingers = Between(Grasp(Holds::Relaxed), Grasp(Holds::Flat), .45); Fan_.Pole = {.7, -1, .25}; Fan_.Wrist = Pin + Dir * .092 + Out * .040 - Fan_.F.X * .150; S.Right = Between(Low, Fan_, Ease((T - .1) / .45) * (1 - Ease((T - 1.65) / .55)), true); } // the other hand brushes them round
		}
		else
		{
// The arm is held out across the view. Every note lies over it crosswise, bent down at both ends by its own weight, a few millimetres further up the arm than the one before and on top of it, so that they make one sleeve from the fingers to the elbow. The other hand pushes them there and lets go.
			const int N = std::min(Pockets::Pile, std::max(1, Has.Hundreds())); HandGoal Up; Up.bOn = true; Up.F.X = Vec{.90, .10, -.42}.Unit(); const Vec Y{-.10, .84, .53}; Up.F.Y = (Y - Up.F.X * Up.F.X.Dot(Y)).Unit(); Up.F.Z = Up.F.Y.Cross(Up.F.X); Up.Wrist = Vec{.085, -.095, -.425} + Sway; Up.Pole = (Up.Wrist - Up.F.X * .344 - Vec{-.19, -.25, .115}).Unit() /* the forearm goes on where the hand points */; Up.Fingers = Between(Grasp(Holds::Relaxed), Grasp(Holds::Flat), .7); S.Left = Between(Down, Up, In_, false);
			const Vec Fwd = S.Left.F.X, Top = S.Left.F.Y, Side = Fwd.Cross(Top); const double Step_ = std::min(.0055, .362 / std::max(1, N)), Long = Step_ * N, Front = Long * (bPutAway ? 1 - Ease((T - .02) / .62) : Ease((T - .62) / 1.35)); const auto Skin = [](double Q) { return Q < .10 ? .030 + .004 * Q / .10 : .034 + .024 * std::min(1., (Q - .10) / .24); }; const Vec First = S.Left.Wrist + Fwd * .115;
			for (int K = 0; K < N; K++)
			{
				const double Want = K * Step_, Go = std::min(Want, Front), Waits = std::max(0., Want - Front) / Step_, Under = std::min(26., K * 1.), Slow = Go * 15; const bool bOut = Dice(K, 5) > .80; // those still waiting lie one on the other below the hand; some stick out
				const double Tip = .085 + .035 * std::min(1., Go / .06) + .012 * std::sin(Slow * 1.7 + 1) + (bOut ? .055 * (Dice(K, 6) * .5 + .5) : .006 * Dice(K, 1)), Tw = .045 * std::sin(Slow) + Dice(K, 2) * (bOut ? .085 : .022), Roll = .05 * std::sin(Slow * 1.3 + 2) + .012 * Dice(K, 7) + .004 * std::sin(Time * 1.7 + K * .21), Off = .005 * std::sin(Slow * 1.9) + Dice(K, 3) * (bOut ? .011 : .0035);
				Note M; const Vec Along_ = (Fwd * std::cos(Tip) + Top * std::sin(Tip)).Unit(), Out0 = (Top * std::cos(Tip) - Fwd * std::sin(Tip)).Unit(), R1 = Side * std::cos(Roll) + Out0 * std::sin(Roll), Out1 = (Out0 * std::cos(Roll) - Side * std::sin(Roll)).Unit(), R2 = (R1 * std::cos(Tw) + Along_ * std::sin(Tw)).Unit(); const bool bTurned = Dice(K, 4) > .35; // most with the same end towards the eyes
				M.F.Out = Out1; M.F.Right = R2 * (bTurned ? -1. : 1.); M.F.Up = M.F.Out.Cross(M.F.Right).Unit(); M.F.At = First - Fwd * Go + Top * (Skin(Go) + .00030 * Under + .00011 * Waits) + Side * Off; M.Bend = uint8_t(3 + (K * 5 + (Dice(K, 8) > .3 ? 1 : 0)) % 3); M.bBack = Dice(K, 9) > .45; M.Worth = 100; S.Money.push_back(M);
			}
			const double Push = bPutAway ? 0 : Ease((T - .12) / .45) * (1 - Ease((T - 2.05) / .6)) * (1 - Aside); if (Push > 0) { const double Q = std::min(Long, Front + .012), Press = .0025 * std::sin(Time * 2.3); HandGoal Hand_; Hand_.bOn = true; const Vec Along_ = Vec{-.80, .12, -.50}; Hand_.F.X = (Along_ - Top * (Along_.Dot(Top) + .16)).Unit(); Hand_.F.Y = (Top * -1. - Hand_.F.X * Hand_.F.X.Dot(Top * -1.)).Unit(); Hand_.F.Z = Hand_.F.X.Cross(Hand_.F.Y); Hand_.Fingers = Between(Grasp(Holds::Relaxed), Grasp(Holds::Flat), .55); Hand_.Pole = {.8, -1, .2}; Hand_.Wrist = First - Fwd * Q + Top * (Skin(Q) + .036 + Press) - Hand_.F.X * .120; S.Right = Between(Low, Hand_, Push, true); }
		}
	}

	Habits::Daze Habits::Head() const
	{
		Daze D; const double A = Clamp((Drunk - .06) / .94, 0, 1), H = High, W = Time; D.Sway = .055 * A; D.Yaw = A * (.030 * std::sin(W * .62) + .018 * std::sin(W * 1.13 + 1)); D.Pitch = A * .018 * std::sin(W * .81 + 2) + H * .004 * std::sin(W * .5); D.Roll = A * (.055 * std::sin(W * .47) + .02 * std::sin(W * .93 + .5)) + H * .010 * std::sin(W * .31);
		D.Wide = 3.2 * A * std::sin(W * .7) + 2.6 * H * std::sin(W * .42); D.Soft = Clamp(.85 * A * A + .30 * H, 0, 1); D.Colour = 1 + .28 * H - .22 * A * A; D.Warm = .5 * H; D.Echo = Clamp(.55 * A * A + .35 * H, 0, .8); D.Late = .16 * A + .07 * H; return D;
	}
}
