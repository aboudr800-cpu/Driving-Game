#include "CarPhysics.h"

namespace Ride
{
	static constexpr double DonutGrip = .08; // how much of their hold spinning rear tyres lose
	static constexpr double PeakLong = .11, PeakLat = .15;
	static constexpr double Sharp = .125;    // with a real steering wheel the tyres answer sooner
	static constexpr double Roll = .45;      // metres a tyre rolls before it pushes sideways with nearly all it has
	static constexpr double Trail = .036, Caster = .013, Scrub = .012; // metres: how far behind the steering axis the side force acts, and how far beside it the tyre stands
	static constexpr double Slow = 3;        // m/s: below this, slip is damped so a parked car stays still

	// Fraction of peak grip for a normalised slip (1 = peak). Falls off gently, so slides are catchable.
	static double TyreCurve(double R, double Slide, double Sharpness) { if (R < 1) return 1.5 * R - .5 * (R * R * R); const double Q = .45 * Sharpness * (R - 1); return Slide + (1 - Slide) / (1 + Q * Q); }
	// The small bumps of a real road, in metres: far too low to see, but a wheel's rim passes them on.
	static double Bumps(double X, double Z) { return (Noise(X / 1.3, Z / 1.3) - .5) * .003 + (Noise(X / 2.9 + 31, Z / 2.9) - .5) * .008 + (Noise(X / 8.3, Z / 8.3 + 17) - .5) * .016; }

	CarPhysics::CarPhysics(const CarSpec& Spec, const Ground& InWorld, const Tune& Settings) : Set(Settings), World(&InWorld) { SetSpec(Spec); PutAt(World->Spawn()); }

	void CarPhysics::SetSpec(const CarSpec& Spec)
	{
		Build(Spec); Taps = 0; TapWay = 1; Chosen = 0; Gear = 1; EngineRpm = S.Idle; bKey = true; Crank = Flared = 0; ShiftLeft = 0; SinceShift = 1; Steer = WheelGoing = Asked = Asking = 0; Throttle = 0; Pedal = 0;
		Demand = 0; LastGas = 0; Sport = 0; Blip = 0; PedalMoving = 0; Drifting = 0; Beta = 0; Hit = 0; Clutch = 0; Donut = 0; DonutTo = 0; Ring = 0; Revs = .3; TractionCut = 1; SlideSound = 0; GroundedWheels = 4; Column = 0; Air = 1; bAntiLock = false;
	}
	void CarPhysics::Refit(const CarSpec& Spec)
	{
		const WheelState Was[4] = {Wheels[0], Wheels[1], Wheels[2], Wheels[3]}; const double Higher = Spec.CgHeight - S.CgHeight; Build(Spec);
		for (int I = 0; I < 4; I++) { const WheelState New = Wheels[I]; WheelState& W = Wheels[I]; W = Was[I]; W.Omega = Was[I].Omega * Was[I].Radius / New.Radius; W.Tire = New.Tire; W.Radius = New.Radius; W.X = New.X; W.Z = New.Z; W.PrevComp.reset(); }
		const Vec Lift = Rot.Turn({0, Higher, 0}); Pos = Pos + Lift; PrevPos = PrevPos + Lift; // only its weight hangs a little higher or lower than before
	}

	void CarPhysics::Build(const CarSpec& Spec) // what follows from the car's data alone
	{
		S = Spec; Outline = S.Hull();
		const double Front = -S.Wheelbase * (1 - S.FrontWeight), Rear = S.Wheelbase * S.FrontWeight; const TireNow &Tf = S.Tires[0], &Tr = S.Tires[1];
		for (int I = 0; I < 4; I++) { WheelState W; const size_t E = size_t(I / 2); const double X = (S.Tracks[E] != 0 ? S.Tracks[E] : S.Track) / 2; W.Tire = S.Tires[E]; W.Radius = S.WheelRadius * W.Tire.Size; W.X = I & 1 ? X : -X; W.Z = I < 2 ? Front : Rear; W.bFront = I < 2; Wheels[I] = W; }
		Driven = S.WheelRadius * (Tr.Size + (Tf.Size - Tr.Size) * S.FrontDrive); Loose = Tr.Grab + (Tf.Grab - Tr.Grab) * S.FrontDrive; Beside = Scrub + S.Scrub;
		const double M = S.Mass / 12, L = S.Length, W = S.Width, H = S.Height;
		Inertia = {M * (H * H + L * L), M * (W * W + L * L) * 1.1, M * (W * W + H * H) * 1.3};
		Lazy = Inertia.Y; Keen = std::min(Lazy, S.Mass * (S.Wheelbase * S.Wheelbase) * S.FrontWeight * (1 - S.FrontWeight) * S.Swing); // about the upright axis: on a controller, and with a steering wheel
		// Braking moves weight onto the front wheels, so they get the bigger share: as much as lets them lock just before the rear ones do.
		const double Z = 1.05 * S.Grip * (Tf.Long + Tr.Long) / 2, F = S.FrontWeight + Z * S.CgHeight / S.Wheelbase, R = (1 - F) * S.RearGrip * (Tr.Long / Tf.Long); Bias = Clamp(F / (F + R) + .02, .55, .82);
		Travel = .2; Dive = Clamp((S.Nose - S.Drop) * .32 - .006, .004, .04); Squat = .07 - S.Drop * .5;
	}

	void CarPhysics::PutAt(const Place& P)
	{
		Pos = {P.X, World->Sample(P.X, P.Z).Height + S.CgHeight + .03, P.Z};
		Rot = Quat::Between({0, 1, 0}, World->Normal(P.X, P.Z)) * Quat::About({0, 1, 0}, P.Yaw);
		Vel = {}; Ang = {}; PrevPos = Pos; PrevRot = Rot;
		for (WheelState& W : Wheels) { W.Omega = 0; W.PrevComp.reset(); W.SideSlip = 0; }
		Column = 0; Air = 1; Gear = 1; Chosen = 0; Drifting = 0; Held = 0; Righting = Tipped = 0; Landing = Aloft = 0; Thrown = Leant = Flung = Leaned = Lifted = 0; Crossed = 9; WasOut = 0; Bend = 9; Moved.reset(); ShiftLeft = 0; Donut = Burnout = Neutral = 0; Revs = .3;
	}

	void CarPhysics::Launch(const Place& P, double V)
	{
		PutAt(P); Vel = Rot.Turn({0, 0, -V}); Pos.Y -= .03; PrevPos = Pos; for (WheelState& W : Wheels) W.Omega = V / W.Radius;
		if (V > 3 && !bManual) while (Gear < int(S.Gears.size()) && WheelRpm(Gear) > S.Redline * .55) Gear++;
	}

	void CarPhysics::Reset() { PutAt(World->Spawn(World->Road(Pos.X, Pos.Z, Pos.Y))); }

	// In an automatic it is a request, as in a real car: it takes the gear if the engine allows it, keeps it a while, and then goes back to choosing by itself.
	void CarPhysics::ShiftBy(int Way)
	{
		Taps++; TapWay = Way; const int Top = int(S.Gears.size()); int G = Gear + Way;
		if (!bManual) { if (Gear < 1 || G < 1 || G > Top || ShiftLeft > 0 || (Way > 0 && WheelRpm(G) < S.Idle * 1.15)) return; ShiftTo(G); if (Gear == G) Chosen = 6; return; }
		if (G == 0) G += Way > 0 ? 1 : -1; // reverse sits directly below first
		if (G < -1 || G > Top) return;
		ShiftTo(G, true);
	}

	// Forced is the driver's own choice: any forward gear, at any speed, even one that overrevs the engine. Only reverse waits until the car has nearly stopped.
	void CarPhysics::ShiftTo(int G, bool bForced)
	{
		if ((G < 0 && Speed() > 2) || (!bForced && Gear < 0 && Speed() < -2)) return;
		if (!bForced && G > 0 && G < Gear && WheelRpm(G) > S.Redline * 1.03) return; // protects the engine
		if (G > 0 && G < Gear) Blip = 1;
		Flare = G < 0 || Gear < 0 ? 0 : Sign(Gear - G); bRose = Gear > 0 && G > Gear; Gear = G; ShiftLeft = S.ShiftTime; SinceShift = 0;
	}

	double CarPhysics::AxleOmega() const { const double F = S.FrontDrive; return (Wheels[0].Omega + Wheels[1].Omega) / 2 * F + (Wheels[2].Omega + Wheels[3].Omega) / 2 * (1 - F); }
	double CarPhysics::WheelRpm(int G) const { return AxleOmega() * Ratio(G) * 60 / (2 * Pi); }

	void CarPhysics::Step(const Input& In, double Dt)
	{
		PrevPos = Pos; PrevRot = Rot;
		for (WheelState& W : Wheels) { W.PrevDrop = W.Drop; W.PrevSteer = W.Steer; }
		WasFacing = Facing;
		Rot.Axes(Right, Up, Fwd); Fwd = -Fwd;
		const double VF = Vel.Dot(Fwd), VR = Vel.Dot(Right), V = Vel.Length(), YawRate = Ang.Dot(Up); // positive turns left
		Beta = V > 3 && (VF > 0 || Gear > 0) ? std::atan2(VR, VF) : 0; // past a right angle too, so a spin is still a slide
		// How far the tail itself slides. In the middle of the car even a clean tight turn looks like a slide, because the front is led round and the back only follows.
		Tail = V > 1.5 && (VF > 0 || Gear > 0) ? std::atan2(VR + YawRate * Wheels[2].Z, std::max(VF, VF < 0 ? VF : 1.5)) * std::min(1.0, (V - 1.5) / 2) : 0;
		Force = {0, -S.Mass * Gravity, 0}; Torque = {};
		const int Top = int(S.Gears.size());

		// Pedals. In automatic, brake doubles as reverse once stopped.
		double Gas = bKey && Crank <= 0 ? In.Throttle : 0, Brake = In.Brake;
		if (!bManual)
		{
			if (Gear > 0 && Brake > .1 && Gas < .1 && VF < .6) { Gear = -1; SinceShift = 0; }
			else if (Gear < 0 && Gas > .1 && VF > -.6) { Gear = 1; SinceShift = 0; }
			if (Gear < 0) std::swap(Gas, Brake);
		}
		const bool bHand = In.bHandbrake; const double Pull = In.Pull.value_or(bHand ? 1 : 0);
		// A real steering wheel turns the front wheels itself: Aid says how much the game may still help. Its clutch pedal and H-shifter count here too.
		const RealWheel* Real = In.Wheel ? &*In.Wheel : nullptr; const double Peak = Real ? Sharp : PeakLat; Inertia.Y = Real ? Keen : Lazy;
		const double Aid = Real ? Real->Catch : 1, Tcs = Real ? Real->TractionControl : 1, Abs = Real ? Real->AntiLock : 1; double Foot = In.Clutch;
		if (bManual && In.Gate)
		{
			const int G = *In.Gate;
			if (G && G != Gear && G <= Top && !(ShiftLeft > 0) && (!(Real && Real->bStrict) || Foot > .5)) ShiftTo(G, true);
			if (G != Gear) Foot = 1; // between two gears nothing is driven
		}
		// Burnout: both pedals held right down with the car standing. The front brakes hold it while the rear tyres spin and smoke.
		const bool bBoth = bAssists && Gas > .6 && Brake > .6 && !bHand && Gear > 0 && V < 7;
		Burnout = bBoth ? std::min(1.0, Burnout + Dt * 25) : std::max(0.0, Burnout - Dt * 8); const double Burn = Burnout; if (Burn > 0 && Gear > 1 && !bManual) Gear = 1;
		if (Gas < .02 && Brake < .02 && V < .5) Brake = V < .06 ? 1 : .3 * (1 - V); // hold on hills

		// Drift state: starts from the handbrake or a big slide, ends once the car is straight again.
		const double Ab = std::abs(Beta), Out = std::abs(Tail), Turned = std::abs(In.Steer);
		// A flick: the wheel held right over to one side, thrown right across to the other with the foot off the gas, and hard back on the gas while it is still there. The weight that swings over breaks the rear tyres loose.
		// All of it has to be meant: somebody who swerves through the traffic, or a computer at the wheel, never asks for this.
		const double Hard = Turned > .9 ? Sign(In.Steer) : 0; Thrown = std::max(0.0, Thrown - Dt); Crossed += Dt;
		if (Hard != 0 && Hard == Leant) Leaned += Dt;
		else if (Hard != 0) { Flung = Hard == -Leant && Leaned > .25 && Crossed < .3 ? Hard : 0; Leant = Hard; Leaned = 0; Lifted = 0; }
		if (Hard != 0) Crossed = 0; else if (Crossed > .3) Leant = Flung = 0;
		if (Gas < .1) Lifted += Dt;
		if (Flung != 0 && Leaned > .6) Flung = 0;
		if (Flung != 0 && Hard == Flung && Gas > .8 && Lifted > .15) { Flung = 0; if (bAssists && !Real && !bHand && V > 13 && V < 50 && Drifting < .3) Thrown = .9; }
		if (bAssists && V > 6 && ((bHand && Turned > .2) || (std::min(Ab, Out) > .24 && Gas > .3))) Drifting = std::min(1.0, Drifting + Dt * 6);
		else if (Thrown > 0 && Gas > .5 && V > 6) Drifting = std::min(1.0, Drifting + Dt * 6);
		else if (Ab < .1 || (Gas < .1 && !bHand) || V < 5) Drifting = std::max(0.0, Drifting - Dt * 2.5);
		// Donuts: a good push of gas with the wheel well turned, slow and in a low gear, breaks the rear tyres loose and swings the car round its nose.
		const double Lock = Sign(In.Steer); const bool bLow = Gear == 1 || Gear == 2;
		Floored = Gas > .85 && Turned > .85 && Brake < .1 ? Floored + Dt : 0; // held right down on full lock while rolling: that is asking for one too
		const bool bSpinning = bAssists && !bHand && bLow && Brake < .1 && Gas > (Donut > 0 ? .12 : .5) && Turned > (Donut > 0 ? .14 : .5) && (Donut > 0 ? V < 18 && Lock == DonutTo : V < (Ab > .35 ? 14 : Floored > .15 ? 14 : 6)) && (!Real || Real->bDonuts);
		if (bSpinning) { DonutTo = Lock; Donut = std::min(1.0, Donut + Dt * 1.3); Revs += (Gas - Revs) * std::min(1.0, Dt * 6); }
		else { Donut = std::max(0.0, Donut - Dt * (Brake > .1 ? 4 : 1.8)); if (!(Donut > 0)) Revs = .3; }
		// How far the wheel is turned sets the size of the circle: full lock spins the car almost on the spot, easing off opens it up into a wide ring.
		const double Ease = Clamp((.88 - Turned) / .6, 0, 1); Ring = Donut > 0 ? Ring + (Ease - Ring) * std::min(1.0, Dt * 2.5) : 0;
		// How hard the car's way really bends towards the inside of its slide. Against a barrier it does not bend at all, and then no slide is held: it would only grind the car to a stop and swing it round.
		const double Curls = Moved ? -Sign(Beta) * ((Vel.Z - Moved->Z) * Vel.X - (Vel.X - Moved->X) * Vel.Z) / std::max(V, 1.0) / Dt : 0; Moved = Vel;
		Bend = Drifting > 0 ? Bend + (Clamp(Curls, -20, 20) - Bend) * std::min(1.0, Dt * 4) : 9;
		const bool bDonut = Donut > 0; if (bDonut) Drifting = std::max(Drifting, Donut);
		const double Drift = Drifting, Realism = Set.Realism; // 0 arcade, 1 realistic

		// Steering: less lock at speed, plus automatic counter-steer towards where the car is moving.
		const double Mu = S.Grip * Set.Grip * World->Slick() * Mix(1, .82, Realism), Rainy = Clamp((1 - World->Slick()) / .2, 0, 1.5); const auto Holds = [Rainy](const TireNow& T) { return T.Lat * T.Outer * T.Even * (1 - T.Wet * Rainy); }; const double Ahead = Holds(S.Tires[0]), Behind = Holds(S.Tires[1]); // what each axle holds in a corner now: rain takes the most from tyres without grooves
		const double Rounds = Clamp(Bend / (Mu * Gravity) * 5 - .5, 0, 1); // 1 in a slide that really goes round, 0 against a barrier
		const double Limit = Mix(S.SteerLock, Clamp(std::atan(S.Wheelbase * (Mu * Ahead) * Gravity * 1.05 / std::max(V * V, 1.0)) + Peak * S.Tires[0].Slip * Mix(1.15, 1.5, Realism), 0, S.SteerLock), Real ? Real->Help : 1);
		// A real steering wheel is never argued with: what steers into the slide there is the pull of the front tyres on the rim.
		const double Counter = bAssists && (!Real || bDonut) ? Beta * (Mix(.45, .25, Realism) + .4 * Drift) * Set.Drift * (1 - Donut) * (Real ? 0 : 1) + Beta * 1.15 * Donut : 0;
		// Letting go of the wheel in a slide must not throw the car straight: with the gas on, the lock it was held at bleeds away over a moment.
		const double Snap = Set.Snap, Asks = In.Steer, Hangs = bAssists && !Real && !bDonut && Gas > .2 && Ab > .12 ? std::min(1.0, Drift * 2) : 0;
		Held = Hangs > 0 && Asks * Held >= 0 && std::abs(Asks) < std::abs(Held) ? Sign(Held) * std::max(std::abs(Asks), std::abs(Held) - Dt * Mix(12, .22 + 1.6 * std::pow(Snap, 1.5), Hangs)) : Asks; const double WheelTurn = Held;
		const double Target = Clamp(WheelTurn * Limit * (1 - Donut * std::min(1.0, Ab / .5)) + Counter, -S.SteerLock * 1.15, S.SteerLock * 1.15);
		// The front wheels get going gently, turn at a hand's pace and ease into place, instead of setting off and stopping dead. In a slide they are quicker, to catch it.
		const double Haste = Mix(1, 1.6, Drift) * Set.Steering; const auto Flow = [Haste, Dt](double& At, double To, double& Going, double Most) { Going += (Clamp((To - At) * 13 * Haste, -Most, Most) - Going) * (1 - std::exp(-Dt * 48 * Haste)); At += Going * Dt; };
		if (Real) { Steer += Clamp(Target - Steer, -14 * Dt, 14 * Dt); WheelGoing = 0; } else Flow(Steer, Target, WheelGoing, (Mix(3.4, 2, Realism) + 3 * Drift) * Set.Steering);
		// What is seen of it: the wheel in the car and the front tyres are shown the way the player steers.
		if (Real) { Asked = Asks; Asking = 0; } else Flow(Asked, Asks, Asking, 5 * Set.Steering);
		const double Own = Real ? 1 : Clamp(std::abs(Asked) * 6, 0, 1) * Clamp(std::max(Drift, (Ab - .06) * 8), 0, 1); Owned = Real ? 1 : Owned + (Own - Owned) * std::min(1.0, Dt * 14);
		Facing = Mix(Steer, Asked * S.SteerLock * (Real ? 1 : .75), Owned); if (Own > .9 && Facing * Asked < 0) Facing = 0;

		// Suspension.
		const double Stiff = 2 * Pi * S.Ride, K = S.Mass * (Stiff * Stiff) / 4 * Set.Stiffness, Damp = 2 * .42 * std::sqrt(K * S.Mass / 4), Down = S.Downforce * V * V;
		// Coming down from the air the dampers firm right up on the way back out, so the springs give the landing back slowly.
		Aloft = GroundedWheels == 0 ? Aloft + Dt : 0; if (Aloft > .08) Landing = 1; else if (GroundedWheels > 1) Landing = std::max(0.0, Landing - Dt / 1.1); const double Firm = std::min(1.0, Landing * 2);
		int Grounded = 0; double Deep = 0; const double Sag = Gravity / (Stiff * Stiff) / Set.Stiffness;
		for (WheelState& W : Wheels)
		{
			const Vec P = Pos + Right * W.X + Fwd * -W.Z; Surface G = World->Sample(P.X, P.Z, P.Y); W.Normal = World->Normal(P.X, P.Z, P.Y);
			const double Lean = std::max(.2, Up.Dot(W.Normal));
			if (Real) { W.Bump = Bumps(P.X, P.Z) * (G.bPaved ? 1 : 2.2) * W.Tire.Harsh; G.Height += W.Bump; }
			const double High = (P.Y - G.Height) * W.Normal.Y / Lean;
			const SpringsNow& Sp = S.Springs[W.bFront ? 0 : 1]; const double Kw = K * Sp.Spring, Rest = Sag / Sp.Spring, More = Rest - Sag + Sp.Height; // More: what this axle's setup adds to how far it is pressed in where the car stands
			W.bPaved = G.bPaved; W.Comp = S.CgHeight + Rest + Sp.Height - High; // measured from the centre of mass
			W.bGrounded = W.Comp > 0 && Up.Y > .1;
			if (!W.PrevComp) W.PrevComp = W.Comp;
			const double Cd = (W.Comp - *W.PrevComp) / Dt; W.PrevComp = W.Comp;
			W.Load = 0; W.Jolt = W.Side = W.Skid = 0; // what a steering wheel feels
			W.Drop = Clamp(W.Comp - Sag - More, -.12, .14);
			if (!W.bGrounded) continue;
			Grounded++; Deep += G.Loose * .25; W.Jolt = Clamp(Cd, -4, 4);
			const double Past = W.Comp - More, Stop = std::max(0.0, Past - Sp.Height - Travel) * K * (Cd < 0 ? 1.2 : 5); // bump stop: soft rubber, which swallows most of what it takes
			const double Low = std::max(0.0, Past - Sp.Height - Sag - (W.bFront ? Dive : Squat)) * K * 6 * (Cd < 0 ? 1 - .75 * Firm : 1); // a second, firmer spring stops the nose before it reaches the road, and the tail when a wing presses on it
			W.Load = std::max(0.0, Kw * W.Comp + Stop + Low + Damp * Clamp(Cd, -4, 4) * (Cd > 0 ? (.8 + .5 * Firm) * Sp.Bump : (1.1 + 2.4 * Firm) * Sp.Rebound));
			W.Contact = P + Up * -High;
		}
		for (int I = 0; I < 4; I += 2) // anti-roll bars
		{
			WheelState &A = Wheels[I], &B = Wheels[I + 1]; if (!A.bGrounded || !B.bGrounded) continue;
			const double T = Clamp((A.Comp - B.Comp) * K * .4 * S.Springs[size_t(I / 2)].Bar, -A.Load, B.Load); A.Load = std::max(0.0, A.Load + T); B.Load = std::max(0.0, B.Load - T);
		}
		GroundedWheels = Grounded;
		// As the nose gets light under power, the rear axle's links push the tail up instead of letting it squat, so the front wheels stay on the road at launch.
		const double Keep = .95 * Clamp(1.25 - (Wheels[0].Load + Wheels[1].Load) / (S.Mass * Gravity) * 5, 0, 1) * (1 - S.Strip.Lifts);
		if (S.Strip.Lifts > 0 && Grounded > 0) if (const double High = std::asin(Clamp(Fwd.Dot(Wheels[2].Normal), -1, 1)) - S.Strip.Bar; High > 0) Torque += Right * -(Inertia.X * (High * 420 + std::max(0.0, Ang.Dot(Right)) * 34)); // the wheelie bar, or the driver who breathes off the gas

		// Engine and gearbox.
		SinceShift += Dt; ShiftLeft = std::max(0.0, ShiftLeft - Dt);
		const double Geared = Ratio(Gear), Turning = std::max(0.0, WheelRpm(Gear)), Pulling = S.Idle + Gas * (std::max(S.Redline * .42, S.Strip.Stall) - S.Idle); // clutch slip when pulling away
		// The handbrake locks the driven wheels, so the clutch is dipped: the engine keeps nearly the revs it had and sags a little.
		Clutch = bHand && V > 2 ? 1 : std::max(0.0, Clutch - Dt * 3.5);
		const double Rolling = Clutch > 0 && Gear > 0 ? std::min(S.Redline * .97, V / Driven * Geared * 60 / (2 * Pi) * .88) * std::min(1.0, Clutch * 2) : 0;
		// Standing on the handbrake the clutch is right in: the car stays put and the pedal revs the engine freely, up to its limiter.
		const bool bParked = bHand && V < (Neutral > 0 ? 2.5 : 1.2), bOpen = bParked || Foot > .55; Neutral = bOpen ? 1 : std::max(0.0, Neutral - Dt * 2.5); if (Foot > .55) bPushed = true; else if (!(Neutral > 0)) bPushed = false;
		const double Free = std::max({Turning, Rolling, std::abs(Gear) == 1 ? Pulling : S.Idle});
		// Changing gear, the revs swing past the new speed before they settle: a stab upwards on the way down the gears, a dip on the way up.
		const double Swing = SinceShift < .42 && V > 3 ? 1 + (Flare > 0 ? .13 : -.1) * std::abs(Flare) * std::sin(Pi * SinceShift / .42) : 1, Most = S.Redline * (bManual && Turning > S.Redline * 1.03 ? 1.16 : 1.02);
		const double Turned_ = EngineRpm;
		if (bOpen)
		{
			const double Most_ = S.Strip.Stall > 0 && bParked ? S.Strip.Stall : S.Redline; /* held for the launch */ Limiter = EngineRpm > Most_ * .985 ? .06 : std::max(0.0, Limiter - Dt); const double To = Limiter > 0 ? S.Idle : S.Idle + std::pow(Gas, .8) * (Most_ * 1.04 - S.Idle);
			EngineRpm = std::max(S.Idle * .97, EngineRpm + (To - EngineRpm) * std::min(1.0, Dt * (To > EngineRpm ? 5.5 : Limiter > 0 ? 1.6 : 2.6)));
		}
		else EngineRpm += (std::min(std::max(S.Idle, Free * Swing), Most) - EngineRpm) * std::min(1.0, Dt * Mix(SinceShift < .3 ? 16 : 28, 5, Neutral));
		if (!bKey) EngineRpm = std::max(0., Turned_ - Dt * (500 + Turned_ * 2.2)); else if (Crank > 0) { Crank -= Dt; EngineRpm = Turned_ + (215 + 35 * std::sin(Crank * 46) - Turned_) * std::min(1., Dt * 12); } else if (Flared > 0) { Flared -= Dt; EngineRpm = Turned_ + (S.Idle * 1.75 - Turned_) * std::min(1., Dt * 7); } // off it runs out within a second; on, the starter turns it, it catches and swings up
		const double Cut = ShiftLeft > 0 || (Turning > S.Redline && !bOpen) || (bOpen && Limiter > 0) ? 0 : 1;
		double SlipMost = 0; for (const WheelState& W : Wheels) if (!W.bFront || S.FrontDrive > 0) SlipMost = std::max(SlipMost, W.SlipLong);
		if (bAssists) // traction control, relaxed while drifting
		{
			const double Allowed = PeakLong * Loose * (1.8 + 2.7 * Drift * Set.Drift) * (S.Strip.Warm > 0 ? 5 : 1); /* a drag car is not held back: too much power blows the tires off */ TractionCut = Clamp(1 - (SlipMost - Allowed) / (PeakLong * Loose * (2 + 3 * Drift)), .12, 1);
			// Going sideways the tyres hardly roll, so any wheelspin looks endless and would shut the engine down in the middle of a slide.
			// There it goes by how much faster than the car itself the wheels turn: the pedal keeps them spinning, and the car keeps its power.
			if (Drift > 0) { const double Spare = std::max(Allowed * V, 3 + 3 * Gas); TractionCut = Mix(TractionCut, Clamp((V + Spare + 2 - Turning / Geared * Pi / 30 * Driven) / 2, .12, 1), Drift); }
			// Spinning tyres take little torque to keep going, so a pedal alone would run to the limiter. Here it asks for a wheel speed.
			if (bDonut) TractionCut = Mix(TractionCut, Clamp((S.Redline * (.3 + .6 * Revs) - Turning) / (S.Redline * .09), 0, 1) / std::max(Gas, .3), Donut);
			// Slow, with a real steering wheel well turned and the pedal right down, the driver is asking for the tail to come round: it gets the power.
			const double Play = Real && !bDonut ? Clamp((std::abs(Asks) - .2) / .3, 0, 1) * Clamp((Gas - .55) / .3, 0, 1) * Clamp((20 - V) / 8, 0, 1) : 0; if (Play > 0) TractionCut = Mix(TractionCut, 1, Play);
			if (Tcs < 1 && !bDonut) TractionCut = Mix(1, TractionCut, Tcs);
		}
		else TractionCut = 1;
		if (Burn > 0) TractionCut = Mix(TractionCut, Clamp((S.Redline * (.25 + .6 * Gas) - Turning) / (S.Redline * .09), 0, 1), Burn);
		Throttle = Gas * Cut; Pedal = Gas;
		// Nitrous flows by itself while the pedal is right down, between the revs it was set to; the bottle fills up again while the car stands.
		double Shot = 0; bNitrous = false; if (S.Strip.Nitrous > 0) { FullFor = Gas > .95 && V > .6 ? FullFor + Dt : 0; if (V < .5) NitrousLeft = std::min(12.0, NitrousLeft + Dt * .6); bNitrous = FullFor > S.Strip.NitrousAfter && NitrousLeft > 0 && EngineRpm >= S.Strip.NitrousFrom && EngineRpm <= S.Strip.NitrousTo && Cut > 0; if (bNitrous) { NitrousLeft -= Dt; Shot = S.Strip.Nitrous * 7127 / EngineRpm; } }
		// A pedal held part way lets in only so much air: the faster the engine turns, the less it still pulls.
		const double Breath = Real && Gear > 0 ? Clamp(1 - (EngineRpm / S.Redline - .3 - .8 * Gas) / .22, 0, 1) : 1, Engine = (S.Pull.At(EngineRpm) * S.Torque * (S.Strip.bByGear && Gear > 0 ? S.Strip.ByGear[size_t(std::min(Gear, 10) - 1)] : 1) + Shot) * Gas * Breath * Cut * TractionCut * Set.Power;
		const double Braking = !(ShiftLeft > 0) && Turning > S.Idle * 1.2 ? S.Torque * .13 * std::min(2.0, Turning / S.Redline) * ((bManual && Turning > S.Redline * 1.03) || Gas < .02 ? 1 : std::max(0.0, 1 - Gas / .3) * (1 - Drift)) : 0; // too low a gear drags the car down, gas or not
		const double Bite = bPushed && !bOpen && !bHand ? Clamp((EngineRpm - Turning) / 3000, 0, 1) * S.Torque * Set.Power * Neutral : 0; // letting the clutch up on high revs hands the spin of the engine to the wheels
		const double Drive = bParked ? 0 : (Engine - Braking + Bite) * Geared * .9 * (1 - Foot);

		// Automatic: picks the one gear that suits the speed and pedal, and goes straight to it.
		// The pedal is followed quickly going down but let go slowly, so lifting briefly does not cause an upshift.
		Demand += (Gas - Demand) * std::min(1.0, Dt * (Gas > Demand ? 14 : .9)); PedalMoving = std::max(0.0, PedalMoving - Dt);
		if (Gas > LastGas + .004) PedalMoving = .05; // still being pressed: wait to see how far
		LastGas = Gas; Sport += (std::max(Gas, Brake) - Sport) * Dt * (std::max(Gas, Brake) > Sport ? .8 : .07); Blip = std::max(0.0, Blip - Dt * 6);
		Chosen = bManual || Turning > S.Redline * .985 || (Turning < S.Idle * 1.1 && Gear > 1) ? 0 : std::max(0.0, Chosen - Dt);
		if (!bManual && !(Chosen > 0) && Gear > 0 && !(ShiftLeft > 0) && Grounded > 1 && !(bHand && V > 3) && !bDonut && !(Burn > 0))
		{
			const double Want = std::max(Demand, Gas), OverGround = std::max(0.0, VF) / Driven * 60 / (2 * Pi); const bool bSlipping = Drift > .5 || SlipMost > .3; int G = Gear;
			if (Gas < .05)
			{
				// Slowing down: never change up. Hold the gear, then work down one at a time so the engine stays in its useful range.
				const double Hold = S.Redline * std::min(.72, .33 + .14 * Sport + .36 * Brake);
				if (Turning > S.Redline * .99 && G < Top && SinceShift > .4) G++;
				else if (G > 1 && SinceShift > S.ShiftTime + .16 && OverGround * Ratio(G - 1) < (G == 2 ? std::min(Hold, S.Redline * .3) : std::max(Hold, S.Redline * .25 * Ratio(G - 1) / Ratio(G)))) G--;
			}
			else
			{
				const double UpAt = S.Redline * (bSlipping ? .97 : .36 + .61 * std::pow(Want, 1.3)), DownTo = S.Redline * (.24 + .58 * std::pow(Want, 1.3));
				// Spinning tyres are no speed: as long as the next gear would leave the engine nothing to pull with, this one is held.
				const bool bCarries = G >= Top || V / Driven * 60 / (2 * Pi) * Ratio(G + 1) > S.Redline * .3 * std::min(1.0, Want * 1.4);
				if (Turning > (PedalMoving > 0 ? S.Redline * .97 : UpAt) && bCarries && G < Top && SinceShift > .4) { G++; if (Want < .4) while (G < Top && OverGround * Ratio(G) > UpAt) G++; } // cruising: skip gears too
				else if (!(PedalMoving > 0) && SinceShift > (bRose && Want > .8 && Drift < .1 ? 1.2 : .25)) while (G > 1 && OverGround * Ratio(G - 1) < DownTo) G--;
			}
			if (G != Gear) ShiftTo(G);
		}

		// Tyres.
		const double BrakeTotal = S.Brake * S.Mass * Gravity * S.WheelRadius * 1.15, ToFront = S.FrontDrive * (1 - .9 * Drift) * (1 - Burn); // all-wheel-drive cars send power rearwards in a drift
		const double RearHeavy = std::max(0.0, .45 - S.FrontWeight) * 2.5; // with the engine in the back, little rests on the front wheels that hold a burnout
		SlideSound = 0; double Twist = 0, Firmness = 0, Rubs = 0; bAntiLock = false; // newton metres about the front wheels' steering axes, pulling to the left when positive
		for (WheelState& W : Wheels) W.Omega0 = W.Omega; // so both sides of an axle see the same moment
		for (int I = 0; I < 4; I++)
		{
			WheelState& W = Wheels[I]; const WheelState& Mate = Wheels[I ^ 1]; const TireNow& T = W.Tire; const double R = W.Radius, Inward = -Sign(W.X), PL = PeakLong * T.Grab, PS = Peak * T.Slip; W.Steer = W.bFront ? Steer : 0; if (const double Toe = S.Springs[W.bFront ? 0 : 1].Toe; Toe != 0) W.Steer += Inward * Toe;
			const double Share = (W.bFront ? ToFront : 1 - ToFront) / 2; const double Pushed = Drive * Share + (Share != 0 ? (Mate.Omega0 - W.Omega0) * S.DiffLock * .2 : 0);
			double Stop = Brake * BrakeTotal * (W.bFront ? Bias : (1 - Bias) * (1 - Burn)) / 2 * std::max(1.0, T.Long); // stickier tyres come with pads to match
			if (Pull != 0 && !W.bFront) Stop += BrakeTotal * .8 * Pull; else if (bParked) Stop += BrakeTotal * .3;
			const double Spinning = S.WheelInertia * T.Inertia + Share * .06 * Geared * Geared; double Hardness = 0, Fx = 0;
			if (W.bGrounded && W.Load > 0)
			{
				Vec F = Fwd * std::cos(W.Steer) + Right * std::sin(W.Steer); F = (F + W.Normal * -F.Dot(W.Normal)).Unit(); const Vec Rs = F.Cross(W.Normal);
				const Vec At = Ang.Cross(W.Contact - Pos) + Vel; const double Vl = At.Dot(F), Vs = At.Dot(Rs), Ref = std::max(std::abs(Vl), Slow), Sl = (W.Omega * R - Vl) / Ref;
				W.SideSlip = Real ? W.SideSlip + (-Vs / Ref - W.SideSlip) * (1 - std::exp(-Dt * std::max(std::abs(Vl), 13.0) / (Roll * T.Relax))) : T.Lag != 0 ? W.SideSlip + (-Vs / Ref - W.SideSlip) * (1 - std::exp(-Dt * std::max(std::abs(Vl), 13.0) / (Roll * T.Lag))) : -Vs / Ref; const double Sy = W.SideSlip;
				// A leaning tyre rolls round like a cone and pushes the way it leans; on both sides that evens out, until one of them carries more. Leaning and wide tyres also climb the grooves of the road, which a steering wheel feels as tramlining.
				const double Rolls = Clamp(std::abs(Vl) / Slow - .3, 0, 1), Groove = Real && T.Tram != 0 ? T.Tram * Rolls * Clamp((Bumps(W.Contact.X + Rs.X * .12, W.Contact.Z + Rs.Z * .12) - Bumps(W.Contact.X - Rs.X * .12, W.Contact.Z - Rs.Z * .12)) / .24, -.02, .02) : 0, Leans = T.Thrust != 0 ? T.Thrust * Inward * Rolls + Groove : Groove;
				const double A = Sl / PL, B = (Sy + Leans) / PS, Rho = std::hypot(A, B);
				double Hold = Mu * (W.bPaved ? 1 : .62 * T.Dirt) * (1 - T.Wet * Rainy) * (W.bFront ? 1 + (.25 + RearHeavy) * Burn : Real ? 1 + (S.RearGrip - 1) * (1 - .8 * Clamp((std::abs(B) - 1) / 1.2, 0, 1)) : Mix(S.RearGrip, std::min(S.RearGrip, 1.04), Drift * Rounds * (1 - Donut))); // wide rear tyres are only better as long as they do not slide
				if (!W.bFront) Hold *= (1 - DonutGrip * Donut) * (1 - (.58 + RearHeavy) * Burn) * (1 - (bHand ? .24 * Pull : std::max(.1 * Drift * Aid, Thrown > 0 ? .3 * std::min(1.0, Thrown * 3) : 0.0)) * std::min(1.3, Set.Drift));
				if (!W.bFront && S.Bite != 0 && !bHand) Hold *= 1 + S.Bite * (Real ? Clamp(Sl / .04, .5, 1) * Clamp(1.4 - std::abs(B), 0, 1) : Clamp(1.2 - Turned * 4, 0, 1) * (1 - Brake)) * (1 - Drift) * (1 - Donut) * (1 - Burn);
				if ((!W.bFront || S.FrontDrive > 0) && S.Strip.Hold > 1 && W.bPaved && !bHand) { const double Cold = (TireHeat - 95) / 70, Sticks = World->Sticky(W.Contact.X, W.Contact.Z); Hold *= Mix(1, S.Strip.Hold * std::max(.55, 1 - S.Strip.Warm * Cold * Cold) * (.80 + .32 * Sticks) * (1 - .7 * Rainy), Clamp(1.4 - std::abs(B), 0, 1) * (1 - Burn)); }
				// The more weight a tyre carries, the less each kilogram of it holds. So weight that moves from one side to the other costs grip, and where it moves decides which end lets go.
				const double Still = S.Mass * Gravity * (W.bFront ? S.FrontWeight : 1 - S.FrontWeight) / 2, Full = W.Load / Still, Sense = Real ? Clamp((1 - S.LoadSense * T.Sense * (Full - 1)) * 1.03, .6, 1.25) : T.Even, Total = Hold * Sense * W.Load * TyreCurve(Rho, T.Slide, T.Sharp), N = Rho > 1e-6 ? Total / Rho : 0;
				// Up to its limit a tyre stretches further one way than the other; once it slides, it pushes straight against the slide.
				const double Past = Real ? Clamp((Rho - 1) / 2, 0, 1) : 0, Sm = std::hypot(Sl, Sy); double Ux = Rho > 1e-6 ? A / Rho : 0, Uy = Rho > 1e-6 ? B / Rho : 0;
				if (Past != 0 && Sm != 0) { Ux = Mix(Ux, Sl / Sm, Past); Uy = Mix(Uy, Sy / Sm, Past); const double L = std::hypot(Ux, Uy); Ux /= L; Uy /= L; }
				const double Tl = T.Long * (Sl > 0 ? 1 + (T.Pull - 1) * (W.bPaved ? std::max(0.0, 1 - Rainy) : 0) * Clamp(1.5 - std::abs(B), 0, 1) : 1); Fx = Total * Ux * Mix(1, 1.14, Realism * (1 - Past)) * Tl; const double Fy = Total * Uy * T.Lat * Mix(T.Inner, T.Outer, Clamp(.5 + B * Inward * 1.5, 0, 1)); // forwards and sideways a tyre holds differently, and leaning helps the outside one
				W.Side = Fy; W.Skid = B; if (!W.bFront) Rubs += std::abs(Fx * (W.Omega * R - Vl)) + std::abs(Fy * Vs) * .5;
				if (W.bFront) Twist += Fy * (Trail * (.3 + .7 * std::min(1.8, Full)) * T.Trail * std::max(0.0, 1 - std::sqrt(B * B + A * A * .5) / (1.15 * T.Late)) + Caster) + Sign(W.X) * (Fx * Beside + (S.Scrub != 0 ? S.Scrub * W.Load * W.Jolt * .12 : 0)) + (Groove != 0 ? Groove * W.Load * .9 : 0); // what the driver feels: the tyres twist the steering back towards the way they are going
				if (W.bFront && Real) // the same a hair further round: how stiffly the tyre pulls back, for the force loop of a real steering wheel (Force/)
				{
					const double B1 = B + .02, Rho1 = std::hypot(A, B1), Fy1 = Hold * Sense * W.Load * TyreCurve(Rho1, T.Slide, T.Sharp) / Rho1 * B1 * T.Lat * Mix(T.Inner, T.Outer, Clamp(.5 + B1 * Inward * 1.5, 0, 1));
					const auto Arm = [&](double X) { return Trail * (.3 + .7 * std::min(1.8, Full)) * T.Trail * std::max(0.0, 1 - std::sqrt(X * X + A * A * .5) / (1.15 * T.Late)) + Caster; }; Firmness += (Fy1 * Arm(B1) - Fy * Arm(B)) / .02 / PS;
				}
				Hardness = Rho > 1e-6 ? N * Tl / PL / Ref * R : 0; W.SlipLong = std::abs(Sl); W.Slip = Rho;
				W.Slide = Rho > 1.25 ? std::min(1.0, (Rho - 1.25) * .5) * std::min(1.0, std::hypot(Vs, W.Omega * R - Vl) / 4) : 0;
				// Side force acts part-way up to the centre of mass: visible body roll, but hard to flip.
				Apply(W.Normal * W.Load, W.Contact); Apply(F * Fx, !W.bFront && Fx > 0 ? W.Contact + Up * (S.CgHeight * Keep) : W.Contact); Apply(Rs * Fy, W.Contact + Up * (S.CgHeight * Mix(.3, .1, Realism)));
			}
			else { W.Slip = W.Slide = 0; W.SlipLong = 0; W.SideSlip = 0; }
			if (bAssists && Abs != 0 && Brake > 0 && !bHand && V > 4 && W.Omega * R < VF) { const double Off = Clamp(1 - (W.SlipLong - PL * .9) / (PL * .7), .12, 1); Stop *= Mix(1, Off, Abs); if (Off < .9) bAntiLock = true; }
			// Semi-implicit so the stiff tyre force stays stable at this step size.
			const double Eff = Spinning + Dt * Hardness * R; W.Omega += Dt * (Pushed - Fx * R) / Eff; const double D = Dt * Stop / Eff;
			W.Omega = std::abs(W.Omega) <= D ? 0 : W.Omega - Sign(W.Omega) * D; W.Spin += W.Omega * Dt; SlideSound = std::max(SlideSound, W.bPaved ? W.Slide : W.Slide * .2);
		}
		if (S.Strip.Warm > 0) TireHeat = Clamp(TireHeat + Dt * (Rubs * (1 + 5.5 * Burn) / 21000 - (TireHeat - 25) * .012), 25, 260); // a burnout of three seconds brings them to where they stick
		Column = -Twist; ColumnFirm = Firmness; FrontLoad = Wheels[0].Load * Wheels[0].bFront + Wheels[1].Load * Wheels[1].bFront;

		// Air drag and downforce.
		Force += Vel * (-.6 * S.DragArea * Draft * V - S.Mass * (.012 * (Grounded / 4.0) + .30 * Deep) * Gravity / std::max(V, 1.0));
		if (Tug.X != 0 || Tug.Y != 0 || Tug.Z != 0) Apply(Tug, TugAt);
		Air += (Grounded / 4.0 - Air) * std::min(1.0, Dt * 12); // over a crest it fades instead of being switched off
		if (Grounded) { const Vec Press = (Up + Vel * -(Up.Dot(Vel) / std::max(V * V, 1.0))).Unit(); /* square to the way the car goes: a tail that squats must not turn it into a push from behind */ Force += Press * (-Down * Air); if (S.RearDownforce != 0) Apply(Press * (-S.RearDownforce * V * V * Air), Pos + Fwd * -Wheels[2].Z); }

		// Stability help: calms unwanted spins, and stops a drift from turning into a spin-out.
		if (bDonut && Grounded > 1)
		{
			// More gas swings the tail further out and turns faster: a wide lazy circle on little gas, a tight spin on full.
			const double SideWay = -DonutTo, Swung = V > 1.5 ? std::atan2(VR * SideWay, VF) : 0, Pace = (3.4 + 1.4 * Revs) * Mix(1, 2.15, Ring), Size = std::max(2.5 * std::pow(5.6, Ring) * Mix(1.25, .95, Revs), V * V / 9.5);
			const double Whirl = Clamp(1.2 + 1.7 * Revs + 3 * (.4 + .4 * Revs - Swung), .3, 3.2) * Mix(.7, 1, std::min(1.0, Turned)), Round = Clamp(V / Size + 2.6 * (.5 + .3 * Revs - Swung), 0, 2.6);
			Torque += Up * (Clamp((SideWay * Mix(Whirl, Round, Ring) - YawRate) * 8, -6, 6) * Donut * Inertia.Y);
			if (V > Pace) Force += Vel * (-S.Mass * 5 * Donut * (1 - Pace / V)); // and keeps it from running wide
			else if (Ring > 0 && V > 2) Force += Vel * (S.Mass * std::min(4.0, (Pace - V) * 1.6) * Ring * Donut * std::min(1.0, Gas * 1.5) / V); // sideways tyres push little along a wide ring
			if (V > .5) // helps the path bend round with the car, so the circle keeps its size without stopping it
			{
				const Vec Across = Up.Cross(Vel).Unit(); const double Has = Force.Dot(Across) * SideWay / S.Mass, Tight = (4 + 1.6 * Revs) * std::min(1.0, V / 3);
				Force += Across * (SideWay * S.Mass * Mix(Tight, Clamp(V * V / Size - Has, -6, 9), Ring) * Donut);
			}
		}
		else if (bAssists && Grounded > 1 && V > 4)
		{
			const double Fastest = Mu * std::min(Ahead, Behind) * (Real ? std::min(1.0, S.RearGrip) * (Gravity + (Down + S.RearDownforce * V * V) / S.Mass) : Gravity) / V, Want = Clamp(-VF / S.Wheelbase * std::tan(WheelTurn * Limit), -Fastest, Fastest);
			double Over = std::abs(YawRate) > std::abs(Want) || YawRate * Want < 0 ? YawRate - Want : 0; if (Real) Over = Sign(Over) * std::max(0.0, std::abs(Over) - .05);
			double Help = -Over * (Mix(3.2, 1.3, Realism) * (1 - Drift) + Mix(.7, .45, Realism) * Drift) * Aid;
			// How far the tail may come out goes by how far the wheel is turned: a little lock is a small slide, not a spin.
			// The limit opens at once but closes slowly, so easing off in the middle of a slide lets the car come back by itself instead of being yanked straight.
			const double Allowed = Mix(.24 + .46 * std::min(1.0, std::abs(WheelTurn)), .5, Clamp((V - 20) / 10, 0, 1)) + S.Slide * std::min(1.0, .35 + std::abs(WheelTurn));
			Room = std::max(Allowed, Room.value_or(Allowed) - Dt * (.08 + .5 * Snap * Snap)); const double Past = std::min(Ab - *Room, .8);
			if (Past > 0) Help += (-Sign(Beta) * Past * Mix(16, 11, Realism) * Set.Drift - YawRate * 1.2 * std::min(1.0, Past / .12)) * Mix(Snap, std::min(1.0, Snap * 3), Clamp(Past / .3, 0, 1)) * Aid;
			// A slide goes to an angle and stays there: the stick says how far out, the gas keeps it alive, and what swings past is caught. It works on what the tyres do and never replaces them.
			const double Going = Drift * Set.Drift * std::min(1.0, Mu);
			if (!Real && Going > 0)
			{
				const double Side = Beta > 0 ? -1 : 1, Turn = std::max(0.0, WheelTurn * Side), Goal = (.72 * std::sqrt(Turn) + S.Slide * std::min(1.0, Turn * 2)) * Clamp(.3 + 1.1 * Gas, 0, 1) * Rounds, Rate = (Ab - WasOut) / Dt, Push = Clamp((Goal - Ab) * 16 - Clamp(Rate, -3, 3) * 5, -4, 4);
				Help += -Side * (bHand ? 0 : Push > 0 ? Push * Clamp((Gas - .12) / .25, 0, 1) * std::min(1.0, Turn * 5) : Push * (Gas > .2 ? 1 : .35)) * Going;
			}
			Torque += Up * (Help * Inertia.Y);
		}
		WasOut = Ab;
		if (Grounded == 0) { Torque += Up.Cross({0, 1, 0}) * (Inertia.X * 3); Torque += Ang * (-Inertia.X * .8); } // level out gently in the air

		// Two wheels lifted, after a barrier or a ridge: the car is caught and set down again instead of rolling right over.
		if (Grounded < 4 && Up.Y > .2)
		{
			const Vec N = Grounded ? World->Normal(Pos.X, Pos.Z) : Vec{0, 1, 0}; const double Lean = Up.Cross(N).Dot(Fwd), Far = std::abs(Lean) - .07;
			if (Far > 0) Torque += Fwd * (Inertia.Z * (Sign(Lean) * Far * 130 - Ang.Dot(Fwd) * std::min(9.0, Far * 90)));
		}
		BodyContact();

		// Integrate.
		Vel += Force * (Dt / S.Mass); AddSpin(Torque, Dt); RightItself(Dt); RailContact(In); Pos += Vel * Dt;
		const Quat Q = Quat{Ang.X * Dt / 2, Ang.Y * Dt / 2, Ang.Z * Dt / 2, 0} * Rot; Rot = Quat{Rot.X + Q.X, Rot.Y + Q.Y, Rot.Z + Q.Z, Rot.W + Q.W}.Unit();
	}

	// Angular impulse through the body-space inertia.
	void CarPhysics::AddSpin(const Vec& T, double Scale) { Ang += Right * (T.Dot(Right) * Scale / Inertia.X); Ang += Up * (T.Dot(Up) * Scale / Inertia.Y); Ang += Fwd * (T.Dot(Fwd) * Scale / Inertia.Z); }

	// A car that has come to rest on its side, its roof or its nose rolls back onto its wheels by itself, the short way round.
	void CarPhysics::RightItself(double Dt)
	{
		if (!(Righting > 0) && !(GroundedWheels < 3 && bTouching && Vel.Length() < 8)) { Tipped = 0; return; }
		const Vec N = World->Normal(Pos.X, Pos.Z); const double Level = Up.Dot(N);
		if (!(Righting > 0)) { Tipped = Level < .75 && GroundedWheels < 3 && bTouching && Vel.Length() < 8 ? Tipped + Dt : 0; if (Tipped < .7) return; Righting = Dt; }
		Righting += Dt; if (Level > .93 || Righting > 5) { Ang *= .3; Righting = Tipped = 0; Landing = 1; return; }
		Vec Axis = Up.Cross(N); if (Axis.Length() < .15) Axis = Fwd; // flat on the roof either way is as short: over its side
		Axis = Axis.Unit() * (2.6 * std::min(1.0, Righting * 3) * Clamp((1 - Level) * 4, .35, 1)); const double A = std::min(1.0, Dt * 25); Ang += (Axis - Ang) * A;
		const double Calm = std::exp(-Dt * 3); Vel.X *= Calm; Vel.Z *= Calm; Vel.Y = std::min(Vel.Y, 2.5);
	}

	// Stops the shell sinking into the ground after a hard landing or a roll.
	void CarPhysics::BodyContact()
	{
		bTouching = GroundedWheels > 0;
		for (int I = 0; I < 8; I++)
		{
			const Vec P = Pos + Right * ((I & 1 ? .5 : -.5) * S.Width * .9) + Fwd * ((I & 2 ? .5 : -.5) * S.Length * .92) + Up * (I & 4 ? S.Height - S.CgHeight : .16 - S.CgHeight);
			const double Depth = World->Sample(P.X, P.Z, Pos.Y).Height - P.Y; if (Depth <= 0) continue;
			bTouching = true; Vec At = Ang.Cross(P - Pos) + Vel; const double N = Clamp(Depth * S.Mass * 350 - At.Y * S.Mass * 6, 0, S.Mass * 60);
			At.Y = 0; const double L = At.Length(); At *= L > .01 ? -N * .35 / std::max(L, 1.0) : 0; At.Y = N; Apply(At, P);
		}
	}

	struct Touch { double Depth, Nx, Nz; Vec At; };

	// The end of a barrier at an opening: a post that may meet any part of the car.
	static std::optional<Touch> MeetPost(const CarPhysics& C, const std::optional<Post>& E)
	{
		if (!E) return std::nullopt;
		const Vec &F = C.Fwd, &R = C.Right; const double Fl = std::hypot(F.X, F.Z), Rl = std::hypot(R.X, R.Z); if (Fl < .5 || Rl < .5) return std::nullopt;
		const double Dx = E->X - C.Pos.X, Dz = E->Z - C.Pos.Z, A = (Dx * F.X + Dz * F.Z) / Fl, B = (Dx * R.X + Dz * R.Z) / Rl, Pa = C.S.Length / 2 + E->Radius - std::abs(A), Pb = C.S.Width / 2 + E->Radius - std::abs(B); if (Pa <= 0 || Pb <= 0) return std::nullopt;
		const Vec At{E->X, C.Pos.Y, E->Z}; if (Pa < Pb) return Touch{Pa, -Sign(A) * F.X / Fl, -Sign(A) * F.Z / Fl, At}; return Touch{Pb, -Sign(B) * R.X / Rl, -Sign(B) * R.Z / Rl, At};
	}

	// The car's outline against a solid box: the shortest way out, and the point where they meet. Nothing when they are apart.
	static std::optional<Touch> MeetBox(const CarPhysics& C, const std::vector<Pair>& Shape, const Solid& O)
	{
		const Vec &F = C.Fwd, &R = C.Right; const double Fl = std::hypot(F.X, F.Z), Rl = std::hypot(R.X, R.Z); if (Fl < .5 || Rl < .5) return std::nullopt;
		const double X0 = C.Pos.X - O.X, Z0 = C.Pos.Z - O.Z; std::vector<Pair> Car; for (const Pair& H : Shape) Car.push_back({X0 + R.X * H[0] - F.X * H[1], Z0 + R.Z * H[0] - F.Z * H[1]});
		Pair Box[4]; int N = 0; for (double P : {1.0, -1.0}) for (double Q : {1.0, -1.0}) Box[N++] = {O.Ux * O.A * P - O.Uz * O.B * Q, O.Uz * O.A * P + O.Ux * O.B * Q};
		const double Axes[4][2] = {{O.Ux, O.Uz}, {-O.Uz, O.Ux}, {F.X / Fl, F.Z / Fl}, {R.X / Rl, R.Z / Rl}}; std::optional<Touch> Best;
		for (int K = 0; K < 4; K++) for (double E : {1.0, -1.0}) // out along the axis
		{
			const double X = Axes[K][0] * E, Z = Axes[K][1] * E; Pair Low = Car[0], High = Box[0];
			for (const Pair& P : Car) if (P[0] * X + P[1] * Z < Low[0] * X + Low[1] * Z) Low = P;
			for (const Pair& P : Box) if (P[0] * X + P[1] * Z > High[0] * X + High[1] * Z) High = P;
			const double Depth = (High[0] - Low[0]) * X + (High[1] - Low[1]) * Z; if (Depth <= 0) return std::nullopt;
			if (!Best || Depth < Best->Depth - 1e-4) { const Pair& At = K > 1 ? High : Low; Best = Touch{Depth, X, Z, {At[0] + O.X, C.Pos.Y, At[1] + O.Z}}; }
		}
		return Best;
	}

	void CarPhysics::RailContact(const Input& In)
	{
		const std::optional<int> SideOf = World->Side(Pos.X, Pos.Z, Pos.Y); const RoadSpot On = World->Road(Pos.X, Pos.Z, Pos.Y); if (World->Clear(On, std::abs(On.Lat), S.Length * .6)) return; // nowhere near either barrier
		// The car's real outline, seen from above; of its front half and its back half, the point that is furthest in.
		std::vector<Solid> Boxes; const std::optional<int> Way = World->Solids(Pos.X, Pos.Z, S.Length * .6, Boxes, Pos.Y) ? std::nullopt : SideOf; double Deepest[2] = {0, 0}; const Pair* Furthest[2] = {nullptr, nullptr};
		for (const Pair& H : Outline) { const Vec P = Pos + Right * H[0] + Fwd * -H[1]; const int K = H[1] < 0 ? 0 : 1; const double Depth = World->RailAt(P.X, P.Z, Way, Pos.Y).Depth; if (Depth > Deepest[K]) { Deepest[K] = Depth; Furthest[K] = &H; } }
		for (int I = 0; I < 3 + int(Boxes.size()); I++)
		{
			std::optional<Touch> C;
			if (I < 2) { if (!Furthest[I]) continue; const Pair& H = *Furthest[I]; const Vec P = Pos + Right * H[0] + Fwd * -H[1]; const Barrier B = World->RailAt(P.X, P.Z, Way, Pos.Y); C = Touch{B.Depth, B.Nx, B.Nz, P}; }
			else C = I < 3 ? MeetPost(*this, World->Stub(Pos.X, Pos.Z, Pos.Y)) : MeetBox(*this, Outline, Boxes[size_t(I - 3)]);
			if (!C || C->Depth == 0) continue;
			const Vec N{C->Nx, 0, C->Nz}, R = C->At - Pos, V = Ang.Cross(R) + Vel; const double Into = V.Dot(N);
			Pos += N * (C->Depth * .5); if (Into >= 0) continue;
			// Steering away swings the other end of the car into the barrier, and that knock would turn it straight back, over and over: the car stays stuck to the wall.
			// So the more the wheel is turned away, the more such a knock only moves the car clear, without turning it, and nothing scrapes.
			// With the nose (or, in reverse, the tail) pushed into it, the car swings round whichever way the wheel is turned, as long as the pedal is down.
			const bool bBack = Gear < 0; const double Press = Clamp(((bBack ? 1 : -1) * Fwd.Dot(N) - (Right.Dot(N) * In.Steer > -.02 ? .3 : .8)) * 6, 0, 1) * ((bBack ? In.Brake : In.Throttle) > .1 && I == (bBack ? 1 : 0) && Vel.Length() < 9 ? 1 : 0) * std::min(1.0, std::abs(In.Steer) * 2);
			if (Press != 0 && bAssists) { const double Now = Ang.Dot(Up), Want = -Sign(In.Steer) * (bBack ? -1 : 1) * 2 * Press; if (std::abs(Now) < std::abs(Want) || Now * Want < 0) Ang += Up * Clamp(Want - Now, -9 * StepTime, 9 * StepTime); }
			const double Away = std::max(Press, Clamp(Right.Dot(N) * In.Steer * 3, 0, 1)), TurnBy = R.Cross(N).Dot(Up), Letting = (TurnBy * In.Steer > 0) == (Vel.Dot(Fwd) > -.5) ? Away : 0;
			const double Arm = (R.Cross(N) * (1 - Letting)).Dot(Up), Inv = 1 / S.Mass + Arm * Arm / Inertia.Y, J = -Into * 1.12 / Inv;
			if (-Into > Hit) { Hit = -Into; HitAt = (C->At - Pos).Dot(Fwd) / (S.Length / 2); } // 1 at the nose, -1 at the tail
			Vec Scrape = V + N * -Into; Scrape.Y = 0; const double L = Scrape.Length(); if (L > .1) Scrape *= -std::min(.1 * J * (1 - Away), L * S.Mass * .2) / L; else Scrape = {};
			Scrape += N * J; Vel += Scrape * (1 / S.Mass); Ang += Up * (R.Cross(Scrape).Dot(Up) * (1 - Letting) / Inertia.Y);
		}
	}
}
