#include "People/Rig.h"
#include <algorithm>
#include <cmath>

namespace Ride
{
	static constexpr size_t N(Joint J) { return size_t(J); }
	const std::array<int, Joints>& Parents()
	{
		static const std::array<int, Joints> P = [] { std::array<int, Joints> R{}; const auto Hang = [&R](Joint J, Joint On_) { R[N(J)] = int(On_); }; using enum Joint; R[0] = -1; Hang(Spine1, Pelvis); Hang(Spine2, Spine1); Hang(Spine3, Spine2); Hang(Neck, Spine3); Hang(Head, Neck);
			for (const bool W : {false, true}) { Hang(On(ClavL, W), Spine3); for (int K = 1; K < 5; K++) Hang(On(Joint(int(ClavL) + K), W), On(Joint(int(ClavL) + K - 1), W)); for (int F = 0; F < 5; F++) for (int K = 0; K < 3; K++) Hang(On(Joint(int(T1L) + F * 3 + K), W), K ? On(Joint(int(T1L) + F * 3 + K - 1), W) : On(HandL, W)); Hang(On(ThighL, W), Pelvis); for (int K = 1; K < 4; K++) Hang(On(Joint(int(ThighL) + K), W), On(Joint(int(ThighL) + K - 1), W)); } return R; }(); return P;
	}
	const Body& Man() { static const Body M{{{
#include "People/Man.inc"
	}}}; return M; }
	const Body& Arms() { static const Body M{{{
#include "People/Arms.inc"
	}}}; return M; }

	static double Ease(double T) { T = Clamp(T, 0, 1); return T * T * (3 - 2 * T); }
	Quat About(const Vec& Axis, double Angle) { const Vec A = Axis.Unit() * std::sin(Angle / 2); return {A.X, A.Y, A.Z, std::cos(Angle / 2)}; }
	Quat SwingOver(const Vec& From, const Vec& To) { const Vec A = From.Unit(), C = To.Unit(), X = A.Cross(C); const double D = A.Dot(C); if (D < -.99999) return About(std::abs(A.X) < .9 ? A.Cross({1, 0, 0}) : A.Cross({0, 1, 0}), Pi); return Quat{X.X, X.Y, X.Z, 1 + D}.Unit(); }
	Quat Slerp(const Quat& A, const Quat& C, double T) { double D = A.X * C.X + A.Y * C.Y + A.Z * C.Z + A.W * C.W; const double S = D < 0 ? -1 : 1; D = std::min(1., D * S); const double W = std::acos(D), Q = std::sin(W), Ka = W < 1e-4 ? 1 - T : std::sin((1 - T) * W) / Q, Kb = (W < 1e-4 ? T : std::sin(T * W) / Q) * S; return Quat{A.X * Ka + C.X * Kb, A.Y * Ka + C.Y * Kb, A.Z * Ka + C.Z * Kb, A.W * Ka + C.W * Kb}.Unit(); }
	Quat Frame(const Vec& X_, const Vec& Y_)
	{
		const Vec X = X_.Unit(), Z = X.Cross(Y_).Unit(), Y = Z.Cross(X); const double T = X.X + Y.Y + Z.Z; Quat Q;
		if (T > 0) { const double S = std::sqrt(T + 1) * 2; Q = {(Y.Z - Z.Y) / S, (Z.X - X.Z) / S, (X.Y - Y.X) / S, S / 4}; }
		else if (X.X > Y.Y && X.X > Z.Z) { const double S = std::sqrt(1 + X.X - Y.Y - Z.Z) * 2; Q = {S / 4, (Y.X + X.Y) / S, (Z.X + X.Z) / S, (Y.Z - Z.Y) / S}; }
		else if (Y.Y > Z.Z) { const double S = std::sqrt(1 + Y.Y - X.X - Z.Z) * 2; Q = {(Y.X + X.Y) / S, S / 4, (Z.Y + Y.Z) / S, (Z.X - X.Z) / S}; }
		else { const double S = std::sqrt(1 + Z.Z - X.X - Y.Y) * 2; Q = {(Z.X + X.Z) / S, (Z.Y + Y.Z) / S, S / 4, (X.Y - Y.X) / S}; }
		return Q.Unit();
	}

	// ---- Hands
	HandFrame PalmOf(const Body& B, bool W)
	{
		using enum Joint; const auto At = [&](Joint J) { return B.At[N(On(J, W))]; }; const Vec H = At(HandL), X = ((At(I1L) + At(M1L) + At(R1L) + At(P1L)) * .25 - H).Unit(); Vec Z = At(I1L) - At(P1L); Z = (Z - X * X.Dot(Z)).Unit(); const Vec Y = Z.Cross(X) * (W ? 1. : -1.); return {X, Y, Z}; // for the right hand X, Y, Z are a right-handed frame, for the left its mirror image
	}
	// Bend of each joint, found by closing the fingers of the bare arms round each thing until they touch (unreal/Tests/People.cpp measures how near they come).
	const Curl& Grasp(Holds What)
	{
		static const std::array<Curl, size_t(Holds::Count)> G = []
		{
			std::array<Curl, size_t(Holds::Count)> A{}; const auto Put = [&A](Holds H, std::array<std::array<double, 3>, 5> Bend, std::array<double, 5> Spread, double Oppose) { A[size_t(H)] = {Bend, Spread, Oppose}; };
			Put(Holds::Nothing, {{{.10, .05, .05}, {.10, .10, .05}, {.10, .10, .05}, {.12, .12, .06}, {.14, .12, .06}}}, {}, .1);
			Put(Holds::Relaxed, {{{.15, .20, .25}, {.35, .45, .25}, {.45, .55, .30}, {.52, .60, .32}, {.55, .60, .32}}}, {0, .02, 0, -.02, -.05}, .35);
			Put(Holds::Phone, {{{0.2, 0.8, 0.2}, {0.1, 1.05, 0.6}, {0.25, 1.1, 0.62}, {0.22, 1.12, 0.64}, {0.1, 1, 0.7}}}, {0, .10, .03, -.04, -.10}, 0.7);
			Put(Holds::Bottle, {{{-0.2, 0.12, 0.75}, {0.79, 0.91, 0.48}, {0.83, 0.96, 0.5}, {0.81, 0.93, 0.49}, {0.65, 0.75, 0.39}}}, {0, .06, .02, -.02, -.06}, 1.2);
			Put(Holds::Cigarette, {{{.10, .25, .20}, {.22, .28, .12}, {.30, .34, .14}, {.62, .80, .42}, {.72, .85, .45}}}, {0, .035, -.035, -.03, -.06}, .35);
			Put(Holds::Lighter, {{{0, 0.96, 0.3}, {1.2, 1.38, 0.72}, {1.18, 1.36, 0.71}, {1.23, 1.41, 0.74}, {1.3, 1.4, 0.8}}}, {0, .03, 0, -.02, -.05}, 1.2);
			Put(Holds::Pack, {{{-0.1, 0.72, 0.6}, {0.3, 1.2, 0.8}, {0.7, 1.25, 0.7}, {0.5, 1.25, 0.75}, {0.2, 1.2, 0.74}}}, {0, .06, .02, -.02, -.06}, 0.4);
			Put(Holds::Joint, {{{0.4, 0, 0}, {1.1, 0.5, 0.25}, {1, 0.75, 0.4}, {1.05, 0.95, 0.5}, {1.1, 1, 0.52}}}, {0, 0, 0, -.02, -.05}, 1.8);
			Put(Holds::Bill, {{{0.15, 0, 0.05}, {1, 0.45, 0.22}, {0.98, 0.5, 0.25}, {1, 0.8, 0.4}, {1.05, 0.9, 0.45}}}, {0, 0, 0, -.02, -.05}, 1.75);
			Put(Holds::Point, {{{.35, .60, .50}, {.05, .10, .05}, {1.25, 1.45, .75}, {1.30, 1.50, .78}, {1.30, 1.50, .78}}}, {}, .75);
			Put(Holds::Flat, {{{.05, .05, .05}, {.03, .05, .03}, {.03, .05, .03}, {.04, .05, .03}, {.05, .05, .03}}}, {0, .04, 0, -.04, -.08}, .05);
			Put(Holds::Handle, {{{-0.2, 0.72, 0.9}, {1.11, 1.28, 0.67}, {1.1, 1.27, 0.66}, {1.12, 1.29, 0.67}, {0.99, 1.14, 0.6}}}, {0, .02, 0, -.02, -.04}, 0.7);
			Put(Holds::Tumbler, {{{-0.2, 0.06, 0.62}, {0.72, 0.80, 0.42}, {0.76, 0.85, 0.44}, {0.75, 0.83, 0.43}, {0.66, 0.70, 0.35}}}, {0, .06, .02, -.02, -.06}, 1.2);
			Put(Holds::PhoneSide, {{{.05, .35, .30}, {.55, .75, .35}, {.60, .80, .40}, {.65, .85, .45}, {.70, .85, .45}}}, {0, .08, .03, -.02, -.06}, .55); return A;
		}(); return G[size_t(What)];
	}
	Curl Between(const Curl& A, const Curl& C, double T) { Curl R; for (size_t F = 0; F < 5; F++) { for (size_t K = 0; K < 3; K++) R.Bend[F][K] = Mix(A.Bend[F][K], C.Bend[F][K], T); R.Spread[F] = Mix(A.Spread[F], C.Spread[F], T); } R.Oppose = Mix(A.Oppose, C.Oppose, T); return R; }

	void Poser::Rest() { S.At = B.At; S.Turn.fill({}); }
	void Poser::Carry(Joint From)
	{
		static const auto& Up = Parents(); const size_t F = N(From); std::array<bool, Joints> Under{}; Under[F] = true;
		for (size_t K = F + 1; K < Joints; K++) if (Up[K] >= 0 && Under[size_t(Up[K])]) { Under[K] = true; const size_t U = size_t(Up[K]); S.At[K] = S.Turn[U].Turn(B.At[K] - B.At[U]) + S.At[U]; }
	}
	void Poser::Set(Joint J, const Quat& T)
	{
		static const auto& Up = Parents(); const Quat By = (T * Back(S.Turn[N(J)])).Unit(); std::array<bool, Joints> Under{}; Under[N(J)] = true; S.Turn[N(J)] = T;
		for (size_t K = N(J) + 1; K < Joints; K++) if (Up[K] >= 0 && Under[size_t(Up[K])]) { Under[K] = true; S.Turn[K] = (By * S.Turn[K]).Unit(); const size_t U = size_t(Up[K]); S.At[K] = S.Turn[U].Turn(B.At[K] - B.At[U]) + S.At[U]; }
	}
	void Poser::Bend(Joint J, const Vec& Axis, double Angle) { Set(J, About(Axis, Angle) * S.Turn[N(J)]); }

	double Poser::Limb(Joint A_, Joint J_, Joint E_, const Vec& To, const Vec& Pole, double Give)
	{
		const size_t A = N(A_), J = N(J_), E = N(E_); const Vec Ra = B.At[A], Rj = B.At[J], Re = B.At[E]; double L1 = (Rj - Ra).Length(), L2 = (Re - Rj).Length(); const Vec From = S.At[A]; Vec D = To - From; double L = D.Length(), Short = 0; const double Most = (L1 + L2) * .999;
		if (L > Most) { const double Longer = std::min(L / Most, 1 + Give); L1 *= Longer; L2 *= Longer; Short = std::max(0., L - Most * Longer); L = std::min(L, Most * Longer); } L = std::max(L, std::abs(L1 - L2) * 1.02 + 1e-4); D = D.Unit();
		const double X = (L1 * L1 - L2 * L2 + L * L) / (2 * L), H = std::sqrt(std::max(0., L1 * L1 - X * X)); Vec Up_ = Pole - D * D.Dot(Pole); Up_ = Up_.Length() > 1e-6 ? Up_.Unit() : (std::abs(D.Y) < .9 ? Vec{0, 1, 0} - D * D.Y : Vec{1, 0, 0} - D * D.X).Unit();
		// The plane of the bend goes along too, so that nothing twists: at rest it is the one the joint would bend in.
		const double Way = A_ == Joint::ThighL || A_ == Joint::ThighR ? 1 : -1; const Vec Line = (Re - Ra).Unit(); const Vec Across = D.Cross(Up_).Unit(); const Vec R1 = (Rj - Ra).Unit(), R2 = (Re - Rj).Unit(), Flat = Line.Cross(Vec{0, 0, -Way}).Unit(); // the elbow points back and lets the arm come forward, the knee points forward and lets the shin go back, whichever way the arms are held out at rest
		const double Side = Clamp((Rj - Ra).Dot(Flat), -H, H); // no knee lies straight between hip and ankle: seen from the front it stays as far to the side as this body has it, or the legs are bowed
		const Vec Knee = From + D * X + Up_ * std::sqrt(std::max(0., H * H - Side * Side)) + Across * Side, End = From + D * L;
		const auto Lay = [&](const Vec& Rest_, const Vec& Now) { const Vec Fr = (Flat - Rest_ * Rest_.Dot(Flat)).Unit(), Fn = (Across - Now * Now.Dot(Across)).Unit(); return (Frame(Now, Fn) * Back(Frame(Rest_, Fr))).Unit(); };
		S.Turn[A] = Lay(R1, (Knee - From).Unit()); S.At[J] = Knee; S.Turn[J] = Lay(R2, (End - Knee).Unit()); S.At[E] = End; return Short;
	}
	double Poser::Reach(bool W, const Vec& Wrist, const HandFrame& F, const Vec& Pole, double Give)
	{
		using enum Joint; const Joint C = On(ClavL, W), U = On(UarmL, W), Fo = On(FarmL, W), T = On(TwistL, W), H = On(HandL, W);
		// The shoulder helps a little: up and forward towards what is far or high.
		{ const Vec D = Wrist - S.At[N(U)]; const double Far = Clamp((D.Length() - .42) / .25, 0, 1), Up_ = Clamp(D.Unit().Y, 0, 1), Fwd = Clamp(-D.Unit().Z, 0, 1), Sg = W ? 1 : -1; Bend(C, {0, 0, 1}, Sg * .22 * Up_ * (.4 + .6 * Far)); Bend(C, {0, 1, 0}, Sg * .16 * Fwd * Far); }
		const double Short = Limb(U, Fo, H, Wrist, Pole, Give); const HandFrame R = PalmOf(B, W); const double Sg = W ? 1 : -1; const Quat Hand = (Frame(F.X, F.Z.Cross(F.X) * Sg) * Back(Frame(R.X, R.Z.Cross(R.X) * Sg))).Unit(); // the way the maker's palm goes to the asked one
		// Most of the hand's roll happens in the lower half of the forearm.
		const Vec Along = (B.At[N(H)] - B.At[N(Fo)]).Unit(); const Quat Rel = Back(S.Turn[N(Fo)]) * Hand; double Roll = 2 * std::atan2(Rel.X * Along.X + Rel.Y * Along.Y + Rel.Z * Along.Z, Rel.W); Roll = std::remainder(Roll, 2 * Pi); const double Part = (B.At[N(T)] - B.At[N(Fo)]).Length() / (B.At[N(H)] - B.At[N(Fo)]).Length();
		S.Turn[N(T)] = (S.Turn[N(Fo)] * About(Along, Roll * .75)).Unit(); S.At[N(T)] = S.At[N(Fo)] + (S.At[N(H)] - S.At[N(Fo)]) * Part; const Vec Keep = S.At[N(H)]; S.Turn[N(H)] = Hand; for (int K = int(T1L); K <= int(P3L); K++) S.Turn[N(On(Joint(K), W))] = Hand; S.At[N(H)] = Keep; Carry(H); return Short;
	}
	void Poser::Fingers(bool W, const Curl& C)
	{
		using enum Joint; const HandFrame R = PalmOf(B, W); const Quat H = S.Turn[N(On(HandL, W))]; const double Sg = W ? 1 : -1;
		for (int F = 0; F < 5; F++)
		{
			const Joint J1 = On(Joint(int(T1L) + F * 3), W); const Vec A = B.At[N(J1)], E = B.At[N(J1) + 2], Along = (E - A).Unit(); Vec Axis; Quat Q;
			if (F) { Axis = Along.Cross(R.Y); Q = About(R.Y, Sg * C.Spread[size_t(F)]); } // fingers bend into the palm
			else { const Vec To = (R.X * .30 + R.Y * 1.0 + R.Z * .12).Unit(); Q = Slerp({}, SwingOver(Along, To), C.Oppose * .55); const Vec Now = Q.Turn(Along); Axis = Now.Cross(R.Y * (-.75 * C.Oppose) - R.Z * (1 - .45 * C.Oppose) + R.X * .35).Unit(); } // the thumb first stands out from the palm, then bends round towards the fingertips
			Quat T = H * Q; for (int K = 0; K < 3; K++) { T = (H * About(Axis, C.Bend[size_t(F)][size_t(K)]) * Back(H) * T).Unit(); S.Turn[N(J1) + size_t(K)] = T; }
		}
		Carry(On(HandL, W));
	}
	double Poser::Step(bool W, const Vec& Ankle, const Quat& Foot, const Vec& Knee) { using enum Joint; const double Short = Limb(On(ThighL, W), On(ShinL, W), On(FootL, W), Ankle, Knee, .02); S.Turn[N(On(FootL, W))] = S.Turn[N(On(ToeL, W))] = Foot; Carry(On(FootL, W)); return Short; }
	Vec Poser::Tip(bool W, int F) const { const size_t J = N(On(Joint(int(Joint::T1L) + F * 3 + 2), W)); const Vec Last = B.At[J] - B.At[J - 1]; return S.At[J] + S.Turn[J].Turn(Last * (F ? .85 : .9)); }
	HandFrame Poser::Hand(bool W) const { const HandFrame R = PalmOf(B, W); const Quat& Q = S.Turn[N(On(Joint::HandL, W))]; return {Q.Turn(R.X), Q.Turn(R.Y), Q.Turn(R.Z)}; }
	Vec Poser::InHand(bool W, const Vec& L) const { const HandFrame F = Hand(W); return S.At[N(On(Joint::HandL, W))] + F.X * L.X + F.Y * L.Y + F.Z * L.Z; }

	// ---- Whole bodies
	static void ArmDown(Poser& P, bool W, double Fwd, double Out, double Bent)
	{
		using enum Joint; const double Sg = W ? 1 : -1, L = (P.B.At[N(FarmL)] - P.B.At[N(UarmL)]).Length() + (P.B.At[N(HandL)] - P.B.At[N(FarmL)]).Length(); const Vec Sh = P.S.At[N(On(UarmL, W))]; const double Up_ = 1 - .5 * (1 - std::cos(Bent)); const Quat Chest = P.S.Turn[N(Spine3)];
		const Vec D = Vec{Sg * std::sin(Out), -std::cos(Out) * std::cos(Fwd), -std::sin(Fwd)}; const Vec X = Vec{Sg * -.05, -std::cos(Fwd + Bent * .5), -std::sin(Fwd + Bent * .5)}.Unit(); Vec Y = Vec{-Sg, 0, 0}; Y = (Y - X * X.Dot(Y)).Unit(); const Vec Z = X.Cross(Y) * Sg; P.Reach(W, Sh + Chest.Turn(D) * (L * Up_), {X, Y, Z}, {Sg * .25, -.1, 1}); P.Fingers(W, Grasp(Holds::Relaxed)); // thumbs forward, palms to the thighs
	}
	static void Hips(Poser& P, const Vec& By, double Yaw, double Pitch, double Roll) { P.S.At[0] = P.B.At[0] + By; P.Set(Joint::Pelvis, About({0, 1, 0}, Yaw) * About({1, 0, 0}, Pitch) * About({0, 0, 1}, Roll)); }
	void Stand(Poser& P, double T, double Sway)
	{
		// The weight goes from one leg to the other: the one that carries is all but straight, the hip above it higher, and the other knee gives. Feet under the hips, one a little ahead, toes a little out.
		using enum Joint; P.Rest(); const double Shift = std::sin(T * .23) * .6 + std::sin(T * .11 + 1) * .4, Breath = std::sin(T * 1.45); Vec By{Shift * .028 * Sway, 0, 0}; std::array<Vec, 2> Ankle; std::array<double, 2> Out;
		const auto Lay = [&] { Hips(P, By, Shift * .04 * Sway, 0, -Shift * .035 * Sway); }; Lay(); double Drop = 1;
		for (const bool W : {false, true})
		{
			const double Sg = W ? 1 : -1; const Vec Hip = P.B.At[N(On(ThighL, W))], Knee = P.B.At[N(On(ShinL, W))], Foot = P.B.At[N(On(FootL, W))], Toe = P.B.At[N(On(ToeL, W))] - Foot; Vec& A = Ankle[W]; A = {Sg * (std::abs(P.B.At[N(On(ThighL, W))].X) * .92 + .004), Foot.Y, Foot.Z + (W ? -.045 : .02)};
			Out[W] = (W ? .20 : .12) - std::atan2(Sg * Toe.X, -Toe.Z); const Vec Is = P.S.At[N(On(ThighL, W))]; const double Long = ((Knee - Hip).Length() + (Foot - Knee).Length()) * .9965, X = A.X - Is.X, Z = A.Z - Is.Z; Drop = std::min(Drop, A.Y + std::sqrt(Long * Long - X * X - Z * Z) - Is.Y); // as high as the shorter way lets the hips be
		}
		By.Y = Drop; Lay(); P.Bend(Spine2, {0, 0, 1}, Shift * .03 * Sway); P.Bend(Spine3, {1, 0, 0}, .02 + Breath * .010); P.Bend(Neck, {1, 0, 0}, -.02 - Breath * .006);
		for (const bool W : {false, true}) { const double Sg = W ? 1 : -1; P.Step(W, Ankle[W], About({0, 1, 0}, -Sg * Out[W]), {Sg * (W ? .18 : .11), 0, -1}); ArmDown(P, W, .06 + .015 * std::sin(T * .6 + Sg), .075 + .004 * Breath, .28 + .03 * std::sin(T * .31 + Sg)); }
	}
	void Walk(Poser& P, const Gait& G, double T)
	{
		using enum Joint; if (G.Speed < .12 && G.Low < .02) { Stand(P, T); return; }
		P.Rest(); const double V = G.Speed, Run = Ease((V - 2.4) / 1.6), On_ = Ease(V / .8), Long = std::min(1.75, .4 + .245 * V), Hip = P.B.At[N(ThighL)].Y, Down = .46 * G.Low; // a step is as long as the walker's own
		const double Q = G.Phase * Pi, Bob = -std::cos(2 * Q); Hips(P, {std::sin(Q) * .022 * On_ * (1 - Run * .5), -.02 - Down + Bob * Mix(.016, .035, Run) * On_ - .03 * Run, .02 * G.Low}, std::sin(Q + Pi / 2) * Mix(.09, .16, Run) * On_, -Mix(.03, .16, Run) * On_ - .38 * G.Low - G.Lean, std::sin(Q) * -.045 * On_);
		P.Bend(Spine2, {0, 1, 0}, std::sin(Q + Pi / 2) * -Mix(.12, .24, Run) * On_); P.Bend(Spine3, {0, 1, 0}, std::sin(Q + Pi / 2) * -Mix(.06, .12, Run) * On_); P.Bend(Spine2, {1, 0, 0}, -.20 * G.Low); P.Bend(Neck, {1, 0, 0}, Mix(.03, .14, Run) * On_ + .45 * G.Low);
		for (const bool W : {false, true})
		{
			// Each foot stands for a little over half of two steps while the body passes over it, then swings to the front again. Phase whole: a foot comes down; even ones are the right foot's.
			const double Sg = W ? 1 : -1; double C = std::fmod(G.Phase + (W ? 0 : 1), 2) / 2; if (C < 0) C += 1; const double Stay = Mix(.60, .36, Run), Half = Long * Stay, Back_ = std::max(0., .5 - Stay) * 0; double Z, Up_ = 0, Pitch = 0; (void)Back_;
			if (C < Stay) { const double K = C / Stay; Z = Mix(-Half, Half, K); Pitch = K < .18 ? Mix(.28, 0, K / .18) * (1 - Run) : K > .62 ? -Mix(0, .75, Ease((K - .62) / .38)) : 0; Up_ = K > .62 ? .105 * Ease((K - .62) / .38) : 0; } // heel first, over it, and off with the toes
			else { const double K = (C - Stay) / (1 - Stay), E = Ease(K); Z = Mix(Half, -Half, E); Up_ = Mix(.105, 0, Ease(K * 1.3)) + std::sin(Pi * K) * Mix(.055, .24, Run); Pitch = Mix(-.75, .28 * (1 - Run), Ease(K * 1.15)); }
			Vec A = P.B.At[N(On(FootL, W))]; A.X = Mix(A.X, Sg * .045, .6 * On_) ; A.Y += Up_ * On_; A.Z += Z * On_; (void)Hip; P.Step(W, A, About({0, 1, 0}, -Sg * .08) * About({1, 0, 0}, Pitch * On_), {Sg * .06, 0, -1});
			const double Swing_ = std::cos(Q + (W ? 0 : Pi)); ArmDown(P, W, Mix(.05, .72, Run) - Swing_ * Mix(.34, .55, Run) * On_, Mix(.09, .16, Run), Mix(.30 + .16 * (1 - Swing_) * .5, 1.75, Run)); // arms swing against the legs
		}
	}
	void LeanOn(Poser& P, double T)
	{
		using enum Joint; P.Rest(); Hips(P, {0, -.05, .10}, .05, -.16, 0); P.Bend(Spine2, {1, 0, 0}, .20); P.Bend(Spine3, {1, 0, 0}, .10 + .010 * std::sin(T * 1.4)); P.Bend(Neck, {1, 0, 0}, -.18);
		{ Vec A = P.B.At[N(FootR)]; A.X += .03; A.Z -= .20; P.Step(true, A, About({0, 1, 0}, -.18), {.1, 0, -1}); } { Vec A = P.B.At[N(FootL)]; A.Y += .36; A.Z += .17; P.Step(false, A, About({1, 0, 0}, -.95), {-.15, .2, -1}); } // the left sole flat against the wall
		for (const bool W : {false, true}) ArmDown(P, W, W ? .18 : .10, .13, W ? .75 : .5);
	}
	void SitLow(Poser& P, double T)
	{
		using enum Joint; P.Rest(); const double Hip = P.B.At[0].Y; Hips(P, {0, .42 + .10 - Hip, .12}, .06, .22, 0); P.Bend(Spine1, {1, 0, 0}, -.22); P.Bend(Spine2, {1, 0, 0}, -.30); P.Bend(Spine3, {1, 0, 0}, -.24 + .012 * std::sin(T * 1.4)); P.Bend(Neck, {1, 0, 0}, .34); // elbows on the knees
		for (const bool W : {false, true}) { const double Sg = W ? 1 : -1; Vec A = P.B.At[N(On(FootL, W))]; A.X += Sg * .09; A.Z -= W ? .44 : .34; P.Step(W, A, About({0, 1, 0}, -Sg * .22), {Sg * .28, .4, -1}); const Vec Knee = P.S.At[N(On(ShinL, W))]; const Vec X = Vec{-Sg * .45, -.35, -.8}.Unit(); Vec Y = Vec{-Sg * .3, -.9, .2}; Y = (Y - X * X.Dot(Y)).Unit(); P.Reach(W, Knee + Vec{-Sg * .03, .10, -.16}, {X, Y, X.Cross(Y) * Sg}, {Sg * .5, -.6, .5}); P.Fingers(W, Grasp(Holds::Relaxed)); }
	}
	void SitIn(Poser& P, double T)
	{
		using enum Joint; P.Rest(); const double Hip = P.B.At[0].Y; Hips(P, {0, .34 - Hip, 0}, 0, .38, 0); P.Bend(Spine1, {1, 0, 0}, -.06); P.Bend(Spine2, {1, 0, 0}, -.05 + .010 * std::sin(T * 1.3)); P.Bend(Neck, {1, 0, 0}, -.18); P.Bend(Head, {1, 0, 0}, -.12);
		for (const bool W : {false, true}) { const double Sg = W ? 1 : -1; P.Step(W, {Sg * .13, .08, -.60}, About({1, 0, 0}, .45), {Sg * .14, .6, -1}); const Vec Knee = P.S.At[N(On(ShinL, W))], Hip_ = P.S.At[N(On(ThighL, W))]; const Vec X = Vec{-Sg * .22, .05, -1}.Unit(); Vec Y = {0, -1, 0}; Y = (Y - X * X.Dot(Y)).Unit(); P.Reach(W, Hip_ + (Knee - Hip_) * .52 + Vec{Sg * .02, .105, 0}, {X, Y, X.Cross(Y) * Sg}, {Sg * .8, -.5, .5}); P.Fingers(W, Grasp(Holds::Relaxed)); }
	}
	void Mingle(Poser& P, const Stance& Was, double T) { static const auto& Up = Parents(); T = Ease(T); for (size_t K = 0; K < Joints; K++) P.S.Turn[K] = Slerp(Was.Turn[K], P.S.Turn[K], T); P.S.At[0] = Was.At[0] + (P.S.At[0] - Was.At[0]) * T; for (size_t K = 1; K < Joints; K++) { const size_t U = size_t(Up[K]); P.S.At[K] = P.S.Turn[U].Turn(P.B.At[K] - P.B.At[U]) + P.S.At[U]; } }
	void LookAt(Poser& P, const Vec& To, double How, double Most)
	{
		using enum Joint; const Vec D = To - P.S.At[N(Head)] - Vec{0, .08, 0}; const Vec Is = P.S.Turn[N(Head)].Turn({0, 0, -1}); const double Yaw = Clamp(std::remainder(std::atan2(-D.X, -D.Z) - std::atan2(-Is.X, -Is.Z), 2 * Pi), -Most, Most) * How, Pitch = Clamp(std::atan2(D.Y, std::hypot(D.X, D.Z)) - std::asin(Clamp(Is.Y, -1, 1)), -.7, .6) * How;
		for (const auto& [J, K] : {std::pair{Spine3, .18}, std::pair{Neck, .34}, std::pair{Head, .48}}) { P.Bend(J, {0, 1, 0}, Yaw * K); const Vec F = P.S.Turn[N(J)].Turn({0, 0, -1}); P.Bend(J, Vec{-F.Z, 0, F.X}, Pitch * K); }
	}
}
