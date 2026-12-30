#include "People/AtWheel.h"
#include <algorithm>
#include <cmath>

namespace Ride
{
	static constexpr double Deg = Pi / 180; static double Wrap(double A) { return std::atan2(std::sin(A), std::cos(A)); } static double Soft(double A, double B, double X) { X = Clamp((X - A) / (B - A), 0, 1); return X * X * (3 - 2 * X); } static double Go(double A, double B, double R, double Dt) { return A + (B - A) * (1 - std::exp(-Dt * R)); }
	const Seat* SeatOf(const std::string& Car)
	{
		static const std::vector<Seat> All = {
#include "People/Seats.inc"
#include "People/PrizeSeats.inc"
		}; for (const Seat& Q : All) if (Car == Q.Car) return &Q; return nullptr;
	}

	// ---- hands. They never leave the rim: both keep their place on it and the arms cross. When one nears the end of its reach it eases its grip and slides back along the rim while the other keeps steering. If both run out, the rim slips through their fingers.
	RimHands::RimHands(std::vector<double> SpokesAt, double HomeAt) : Home(HomeAt * Deg), Spokes(std::move(SpokesAt)), Low(-28 * Deg), High((HomeAt + 112) * Deg) { for (double& A : Spokes) A *= Deg; for (int K = 0; K < 2; K++) { Pair[size_t(K)].Side = K ? -1 : 1; Pair[size_t(K)].At = Pair[size_t(K)].On = (K ? -1 : 1) * Home; } }
	double RimHands::Clear(double On) const { double D = 9; for (const double A : Spokes) D = std::min(D, std::abs(Wrap(On - A))); return D; }
	double RimHands::Easy(const Hand& H) const { double Best = H.Side * Home, Cost = 9; for (int K = -6; K <= 6; K++) { const double At = H.Side * Home + K * 4 * Deg, C = std::abs(K) * .05 + std::max(0., 15 * Deg - Clear(At - Wheel_)) * 8; if (C < Cost) { Cost = C; Best = At; } } return Best; }
	bool RimHands::Free(const Hand& H, double Want, double& Out) const // the free place on the rim nearest to the wanted one: within reach, a good way from the other hand, and not past it
	{
		const double M = Mate(H).At, Lo = Low + 16 * Deg, Hi = High - 16 * Deg; const auto Turns = [M](double A) { return std::floor((A - M) / (2 * Pi)); };
		for (const double Least : {62., 48.}) for (int K = 0; K < 40; K++) for (const int W : {1, -1}) { const double Own = Clamp(Want, Lo, Hi) + W * K * 5 * Deg, To = H.Side * Own; if (Own >= Lo && Own <= Hi && std::abs(Wrap(To - M)) >= Least * Deg && Turns(To) == Turns(H.At)) { Out = To; return true; } }
		return false;
	}
	void RimHands::Slide(Hand& H, double Want, bool bBack) { double To; if (!Free(H, Want, To)) return; H.To = To; H.bMoves = true; H.Want = Want; H.bBack = bBack; H.Vel *= .5; }
	void RimHands::Update(double Wheel, double Dt)
	{
		const double By = Wheel - Wheel_, Speed = By / std::max(Dt, 1e-3); const bool bStraight = std::abs(Wheel) < .5 && std::abs(Speed) < 1.2; Wheel_ = Wheel;
		if (std::abs(By) > 2.5) { for (Hand& H : Pair) { const double Sd = H.Side; H = Hand(); H.Side = Sd; H.At = Sd * Home; H.On = H.At - Wheel; } return; }
		Calm = std::abs(Speed) < .25 ? Calm + Dt : 0; const double Edge = 12 * Deg;
		for (Hand& H : Pair)
		{
			const Hand& Other = Mate(H); double Slip = 0;
			if (H.bMoves) // along the rim: off gently, across, and gently to a stop
			{
				double To; H.To = Free(H, H.bBack ? Home + H.Side * Clamp(Wheel, -.5, .5) : H.Want, To) ? To : H.At; H.Hold = 0; const double W = H.bBack ? 8 : 10 + std::min(8., std::abs(Speed) * 1.1); const int N = std::max(1, int(std::ceil(Dt * 60))); const double T = Dt / N;
				for (int I = 0; I < N; I++) { H.Vel += ((H.To - H.At) * W * W - 2 * W * H.Vel) * T; H.Vel = Clamp(H.Vel, -10, 10); H.At += H.Vel * T; } H.At = H.Side * Clamp(H.At * H.Side, Low - .1, High + .1);
				if (std::abs(H.To - H.At) < 2.5 * Deg) { H.bMoves = H.bBack = false; H.Vel = 0; }
			}
			else
			{
				const double Own = H.At * H.Side, Out = By * H.Side, Room = Out > 0 ? High - Own : Own - Low, Goes = std::abs(By) < 1e-7 ? 1 : Clamp(Room / Edge, 0, 1); // slower and slower towards the end of its reach
				if (Room < Edge * .75 && std::abs(By) > 1e-5 && !Other.bMoves) Slide(H, Home + (Out > 0 ? -35 : 35) * Deg, false);
				else if (bStraight && !Other.bMoves && std::abs(Wrap(H.At - Wheel - H.Side * Home)) > .06) Slide(H, Home, true);
				else if (!bStraight && Calm > 1.5 && !Other.bMoves && std::abs(Own - Home) > 1.75) Slide(H, Easy(H) * H.Side, false); // the wheel is held turned: back to where the arm is at rest
				H.Hold = H.Hold > .995 ? 1 : Go(H.Hold, 1, 16, Dt); const double K = std::min(Goes, H.Hold); H.At += By * K; Slip = std::abs(Speed) * (1 - K);
			}
			H.On = H.At - Wheel; const double Pass = 1 - Soft(9 * Deg, 17 * Deg, Clear(H.On)); // fingers open to let a spoke through
			H.Lift = Go(H.Lift, H.bMoves ? std::max(.34, Pass) : Slip > .4 ? std::max(.26, Pass) : 0, 15, Dt);
		}
	}

	// ---- feet. A foot comes off one pedal, swings across and then presses the other, which takes it about a third of a second. The car itself answers at once.
	void PedalFeet::Update(double GasNow, double BrakeNow, bool bShifting, double Dt)
	{
		const auto Swing = [this, Dt](int K, double Is, double To, double W) { const int N = std::max(1, int(std::ceil(Dt * 90))); const double T = Dt / N; double Vel = V[K]; for (int I = 0; I < N; I++) { Vel += ((To - Is) * W * W - 2 * W * Vel) * T; Is += Vel * T; } V[K] = Vel; return Clamp(Is, 0, 1); }; // like a leg: it gets going, then slows down before it is there
		const bool bBoth = bLefty ? BrakeNow > .04 : GasNow > .08 && BrakeNow > .08; const double W = BrakeNow > .04 && !bBoth ? 1 : GasNow > .02 ? 0 : Want; Want = W; const bool bOff = W > .5 ? Gas < .12 : Brake < .12 || bBoth; // first off the pedal it is on
		Right = Swing(0, Right, bOff ? W : Right > .5 ? 1 : 0, 13); LeftBrake = Swing(1, LeftBrake, bBoth ? 1 : 0, 13); LeftClutch = Swing(2, LeftClutch, bClutch && bShifting && !bBoth ? 1 : 0, 24);
		Gas = Go(Gas, W > .5 ? 0 : GasNow * (1 - Soft(.08, .3, Right)), 13, Dt); Brake = Go(Brake, BrakeNow * std::max(W > .5 ? Soft(.72, .95, Right) : 0, Soft(.72, .95, LeftBrake)), 13, Dt); Clutch = Go(Clutch, bClutch && bShifting ? Soft(.4, .95, LeftClutch) : 0, 24, Dt);
	}

	// ---- the whole body
	void AtWheel::Sit(const std::string& Car) { S = SeatOf(Car); if (!S) return; Hands = RimHands(S->Spokes, S->Home); Feet = PedalFeet(S->Clutch.bHas, Car == "nascar" || Car == "gt3r"); Look = 0; Near = {}; Since = {9, 9}; }
	bool AtWheel::Pose(Poser& P, const Now& N, double Dt, double Tall)
	{
		using enum Joint; if (!S) return false; const auto I = [](Joint J) { return size_t(J); }; const double K = 1 / Tall; Hands.Update(N.Turn, Dt); Feet.Update(N.Gas, N.Brake, N.bShifting, Dt); for (size_t H = 0; H < 2; H++) Since[H] = N.Paddle == (H ? 1 : -1) ? 0 : Since[H] + Dt; Look = Go(Look, Clamp(N.Turn * .16, -.3, .3), 5, Dt);
		// The trunk leans as the seat has it; through one's own eyes the shoulders stay behind and below the camera.
		P.Rest(); Vec Back_; if (N.bEyes) Back_ = {0, std::min(0., N.Eye.Y - .17 - S->Still[3].Y), std::max(0., N.Eye.Z + .07 - S->Still[3].Z)};
		{ static constexpr Joint To[5] = {Pelvis, Spine1, Spine3, Neck, Head}; P.S.At[0] = (S->Still[0] + Back_) * K; for (size_t J = 0; J < 5; J++) P.Set(To[J], S->Lean[J]); P.Set(Spine2, Slerp(S->Lean[1], S->Lean[2], .5)); P.Set(Pelvis, S->Lean[0]); P.Carry(Pelvis); }
		{ const Vec Want = ((S->Still[5] + S->Still[6]) * .5 + Back_) * K; const double Up = Clamp(Want.Y + .015 - P.S.At[I(ClavL)].Y, -.09, .09), Deep = Clamp(Want.Z - P.S.At[I(ClavL)].Z, -.08, .02); for (Vec& A : P.S.At) { A.Y += Up; A.Z += Deep; } } // somebody shorter or taller has the seat set so that the wheel is where it should be
		{ // and sits further forward, leaning back, until the knees stay bent with a foot on the pedals
			double Need = 0; for (const bool W : {false, true}) { const Vec Ankle = ((W ? S->Gas.Pad : S->Rest) + Vec{0, .03, .16 * S->Scale}) * K, Hip = P.S.At[I(On(ThighL, W))]; const double Leg = (P.B.At[I(On(ShinL, W))] - P.B.At[I(On(ThighL, W))]).Length() + (P.B.At[I(On(FootL, W))] - P.B.At[I(On(ShinL, W))]).Length(); Need = std::max(Need, (Ankle - Hip).Length() - Leg * .95); } Need = Clamp(Need, 0, .15); if (Need > 0) { for (Vec& A : P.S.At) A.Z -= Need; const double A = Need / .36; P.Bend(Spine1, {1, 0, 0}, A * .6); P.Bend(Spine2, {1, 0, 0}, A * .4); P.Bend(Neck, {1, 0, 0}, -A * .7); }
		}
		P.Bend(Spine3, {0, 0, 1}, Clamp(N.Turn * .02, -.05, .05)); P.Bend(Spine2, {1, 0, 0}, .006 * std::sin(N.Time * 1.25)); P.Bend(Neck, {0, 1, 0}, Look * .4); P.Bend(Head, {0, 1, 0}, Look * .6); // breathing, and a look into the bend

		// Leans forward and brings a shoulder along when a hand has to go further than the arm is long.
		const auto Wrist = [&](size_t H) { const RimHands::Hand& Q = Hands.Pair[H]; return (N.Hub + About(N.Axis.Unit(), Q.At - Q.Side * Hands.Home).Turn(S->Grips[H].Wrist)) * K; };
		{ double Need = 0; for (size_t H = 0; H < 2; H++) { const bool W = H == 1; const Vec From = P.S.At[I(On(UarmL, W))]; const double Arm = (P.B.At[I(On(FarmL, W))] - P.B.At[I(On(UarmL, W))]).Length() + (P.B.At[I(On(HandL, W))] - P.B.At[I(On(FarmL, W))]).Length(); Need = std::max(Need, (Wrist(H) - From).Length() - Arm * .955); } Lean = Go(Lean, Clamp(Need, 0, .22), 14, Dt); if (Lean > .001) { const double A = Lean / .42; P.Bend(Spine1, {1, 0, 0}, -A * .5); P.Bend(Spine2, {1, 0, 0}, -A * .5); P.Bend(Neck, {1, 0, 0}, A * .8); } }
		const Vec Ax = N.Axis.Unit(), High = (Vec{0, 1, 0} - Ax * Ax.Y).Unit(); const auto On_ = [this](double A) { const double X = std::fmod(std::fmod(A / Deg, 360) + 360, 360) / 5; const size_t J = size_t(X) % 72; const double T = X - std::floor(X); const auto &Q = S->Rim[J], &R = S->Rim[(J + 1) % 72]; return std::array{Q[0] + (R[0] - Q[0]) * T, Q[1] + (R[1] - Q[1]) * T}; }; Short = 0;
		for (size_t H = 0; H < 2; H++)
		{
			const RimHands::Hand& Q = Hands.Pair[H]; const GripAt& G = S->Grips[H]; const bool W = H == 1; const double Home = Q.Side * Hands.Home, By = Q.At - Home, Sg = W ? 1 : -1, Reach = Clamp(-By * Q.Side / 1.3, -1, 1); const Quat T = About(Ax, By); const auto Is = On_(Q.On), Was = On_(Home); // Reach: 1 when the hand is up and across, -1 down by the leg
			const Vec To = N.Hub + T.Turn(G.Wrist) + About(Ax, Q.At).Turn(High) * (Is[0] - Was[0] + Q.Lift * .003) + Ax * (Is[1] - Was[1] + Q.Lift * .004); const Joint Cl = On(ClavL, W); P.Bend(Cl, {0, 1, 0}, Q.Side * -.13 * Reach); P.Bend(Cl, {0, 0, 1}, Q.Side * -.09 * Reach);
			{ const Vec D = To * K - P.S.At[I(On(UarmL, W))], C0 = P.S.At[I(On(UarmL, W))] - P.S.At[I(Cl)]; const double Arm = (P.B.At[I(On(FarmL, W))] - P.B.At[I(On(UarmL, W))]).Length() + (P.B.At[I(On(HandL, W))] - P.B.At[I(On(FarmL, W))]).Length(), Off = Clamp((D.Length() - Arm * .93) / .2, 0, 1) * .5; if (Off > 0) { const Vec Axis = C0.Cross(D); if (Axis.Length() > 1e-6) P.Bend(Cl, Axis.Unit(), Off); } } // the shoulder follows the hand
			Short = std::max(Short, P.Reach(W, To * K, {T.Turn(G.X), T.Turn(G.Y), T.Turn(G.Z)}, {Sg * (.75 + .35 * Reach), -1 + .25 * Reach, .35}, .06));
			// Fingers round the rim; they open while the hand slides, and two of them go behind the paddle for a gear.
			Curl C; C.Oppose = .55; const bool bThere = Since[H] < .5 && !Q.bMoves && std::abs(Wrap(Q.On - Home)) < .3; Near[H] = Go(Near[H], bThere ? 1 : 0, bThere ? 38 : 14, Dt); const double Pull = Soft(0, .07, Since[H]) * (1 - Soft(.12, .3, Since[H])); static constexpr double Out[3] = {.30, .42, .30}, In[3] = {.42, .80, .45};
			for (size_t F = 0; F < 5; F++) for (size_t J = 0; J < 3; J++) { double A = S->Curl[F][J] * (1 - Q.Lift * (F ? .62 : .3)); if (F == 1 || F == 2) A += ((Out[J] + (In[J] - Out[J]) * Pull) - A) * Near[H]; C.Bend[F][J] = A; } P.Fingers(W, C);
		}

		// The feet: the heel stays down, the ankle does the pressing and the leg only follows a little.
		const auto Face = [](const PedalAt& Q, double Press) { const double Arm = std::hypot(Q.Pad.Y - Q.HingeY, Q.Pad.Z - Q.HingeZ), Far = (Q.HingeY > Q.Pad.Y ? 1 : -1) * .042 / std::max(.05, Arm); const Vec Hi{Q.Pad.X, Q.HingeY, Q.HingeZ}; return About({1, 0, 0}, Far * Press).Turn(Q.Pad - Hi) + Hi; }; const auto Move = [](const Vec& A, const Vec& B, double T) { Vec O = A + (B - A) * Soft(0, 1, T); O.Z += std::sin(Pi * T) * .035; return O; };
		const auto Foot = [&](bool W, const Vec& Ball, const Vec& Free)
		{
			const double Sg = W ? 1 : -1, Rise = std::asin(Clamp((Free.Y + .006 - S->Floor) / (.18 * S->Scale), 0, .85)); Quat G = About({0, 1, 0}, -Sg * 5 * Deg) * About({1, 0, 0}, Rise); const Vec Sole{.004 * Sg, -.105, -.15}; Vec Ankle = Free - G.Turn(Sole) * S->Scale + Vec{0, .006, .006}; const Vec Before = (Free - Ankle).Unit(); Ankle += (Ball - Free) * .18; G = SwingOver(Before, (Ball - Ankle).Unit()) * G; Balls[W ? 1 : 0] = Ball;
			P.Step(W, Ankle * K, G, {S->Knees[W ? 1 : 0] + Sg * .12, 1, -.2});
		};
		const Vec Stop = Face(S->Brake, Feet.Brake), Up = Face(S->Brake, 0); Foot(true, Move(Face(S->Gas, Feet.Gas), Stop, Feet.Right), Move(Face(S->Gas, 0), Up, Feet.Right)); Vec Left = S->Rest, Free = Left; if (Feet.LeftBrake > .004) { const Vec By{Feet.bLefty ? 0 : -.028, 0, 0}; Left = Move(S->Rest, Stop + By, Feet.LeftBrake); Free = Move(S->Rest, Up + By, Feet.LeftBrake); } else if (Feet.bClutch && Feet.LeftClutch > .004) { Left = Move(S->Rest, Face(S->Clutch, Feet.Clutch), Feet.LeftClutch); Free = Move(S->Rest, Face(S->Clutch, 0), Feet.LeftClutch); } Foot(false, Left, Free); return true;
	}
}
