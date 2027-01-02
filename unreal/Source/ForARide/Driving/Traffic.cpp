#include "Traffic.h"
#include <tuple>

namespace Ride
{
#include "Traffic.inc"
	namespace
	{
		constexpr double Reach = 1300, Most = 256, ThinkTime = .1, Fade = 60; // metres of road kept busy each way, most vehicles, seconds between decisions, metres they stay beyond
		double Wrap(double A) { return std::atan2(std::sin(A), std::cos(A)); }
		double Turning(const Driver& C) { const TrafficKind& K = Kinds[size_t(C.Kind)]; return K.Mass / 12 * (C.Length * C.Length + C.Width * C.Width) * 1.05; }
		Knocked Motion(const Driver& C) { return C.Off ? *C.Off : Knocked{-std::sin(C.Yaw) * C.V, -std::cos(C.Yaw) * C.V, 0, 0}; }
		const std::vector<Pair>& HullOf(size_t Shape)
		{
			static const std::vector<std::vector<Pair>> Made = [] { std::vector<std::vector<Pair>> R; for (const TrafficShape& S : Shapes) { std::vector<Pair> H = S.Half; for (size_t I = S.Half.size(); I-- > 0;) if (S.Half[I][0] > .001) H.push_back({-S.Half[I][0], S.Half[I][1]}); R.push_back(H); } return R; }(); return Made[Shape];
		}
		bool Within(const std::vector<Pair>& O, double X, double Z)
		{
			double Side = 0; for (size_t I = 0; I < O.size(); I++) { const Pair &P = O[I], &Q = O[(I + 1) % O.size()]; const double D = (Q[0] - P[0]) * (Z - P[1]) - (Q[1] - P[1]) * (X - P[0]); if (std::abs(D) < .01) continue; if (Side != 0 && D * Side < 0) return false; Side = D; } return true;
		}
	}
	const std::vector<TrafficKind>& Traffic::All() { return Kinds; }
	const std::vector<TrafficShape>& Traffic::Outlines() { return Shapes; }
	std::pair<double, double> Traffic::Rig() { return {CabAhead, TrailerAhead}; }

	Traffic::Traffic(const RideMap& W, std::function<double()> Random) : World(W), Rnd(std::move(Random))
	{
		if (!Rnd) { auto A = std::make_shared<uint32_t>(20261228u); Rnd = [A] { *A += 0x6D2B79F5u; uint32_t T = *A; T = (T ^ (T >> 15)) * (1 | T); T = (T + (T ^ (T >> 7)) * (61 | T)) ^ T; return double(T ^ (T >> 14)) / 4294967296.; }; }
		const RoadLine& R = W.Lines()[0]; const auto& P = W.Points(); for (int I = 0; I < R.Count; I++) { const RoadPoint &A = P[size_t(R.From + I)], &B = P[size_t(R.From + (I + 1) % R.Count)]; Length += std::hypot(double(B.X) - A.X, double(B.Y) - A.Y, double(B.Z) - A.Z); } Gap = Length / R.Count; // the file gives only about how far apart the points are
		 Lat = std::round(double(R.Lanes[1] ? R.Lanes[1] : R.Lanes[0]) * 1000) / 1000; Spans = {{0, Reach, true, "0"}};
	}
	std::unique_ptr<Traffic> Traffic::For(const RideMap& W, std::function<double()> Random) { return W.Divide() > 0 ? std::make_unique<Traffic>(W, std::move(Random)) : std::unique_ptr<Traffic>(new Backroad(W, std::move(Random))); }

	uint32_t Traffic::Pick(const Weighted& Table) { double Sum = 0; for (const auto& P : Table) Sum += P.second; double R = Rnd() * Sum; for (const auto& P : Table) if ((R -= P.second) <= 0) return P.first; return Table[0].first; }

	double Traffic::Far(double D) const { return D > Length / 2 ? D - Length : D < -Length / 2 ? D + Length : D; } // the short way round the loop
	double Traffic::Norm(double S) const { return std::fmod(std::fmod(S, Length) + Length, Length); }
	double Traffic::Mid(double, int Lane) const { return std::round(double(World.Lines()[0].Lanes[size_t(Lane)]) * 1000) / 1000; }
	double Traffic::Share(int Kind, int Lane, double) const { const TrafficKind& K = Kinds[size_t(Kind)]; return K.bSlow && Lane == 0 ? 0 : K.Share * (K.bSlow ? Lane == 2 ? 2.2 : .5 : 1); }
	double Traffic::Wish(int Lane, double) const { return Lane == 0 ? 36 : Lane == 1 ? 32.5 : 29; } // about 80, 73 and 65 mph
	bool Traffic::Crossing(const Seen& P) const { const auto& Pts = World.Points(); return std::abs(P.At) < 4.2 && Pts[size_t(std::floor(P.S / Gap)) % Pts.size()].bOpen; }
	bool Traffic::Sane(double L, double) const { return L > Mid(0, 0) - 2 && L < Mid(0, 2) + 3.5; }
	double Traffic::Spacing(const Span&) const { return 88 / std::max(Amount, .01); }

	// A point on the road: S metres round the loop, L metres right of the middle.
	OnRoadSpot Traffic::Spot(double S, double L) const
	{
		const auto& P = World.Points(); const double N = World.Lines()[0].Count, F = std::fmod(std::fmod(S / Gap, N) + N, N); const size_t I = size_t(std::floor(F)), J = (I + 1) % size_t(N); const double T = F - double(I); const RoadPoint &A = P[I], &B = P[J];
		double Dx = Mix(A.Dx, B.Dx, T), Dz = Mix(A.Dz, B.Dz, T); const double Len = std::hypot(Dx, Dz); Dx /= Len; Dz /= Len; const double Bank = Mix(A.Bank, B.Bank, T); return {Mix(A.X, B.X, T) - Dz * L, Mix(A.Y, B.Y, T) + L * Bank, Mix(A.Z, B.Z, T) + Dx * L, Dx, Dz, Bank, (double(B.Y) - double(A.Y)) / Gap};
	}

	Driver* Traffic::Add(int Side, int Lane, double S)
	{
		double Room = 0; for (const Span& P : Spans) Room += P.Half / Reach; if (double(List.size()) >= Most * Room) return nullptr;
		Weighted Table; for (size_t K = 0; K < Kinds.size(); K++) Table.push_back({uint32_t(K), Share(int(K), Lane, S)}); auto C = std::make_unique<Driver>(); C->Kind = int(Pick(Table)); const TrafficKind& K = Kinds[size_t(C->Kind)];
		C->Want = std::min(Wish(Lane, S) + (Rnd() - .5) * 5, K.bHeavy ? 27 : K.bSlow ? 29.5 : 99.); C->Length = K.Length; C->Width = K.Width; C->Side = Side; C->Lane = Lane; C->S = Norm(S); C->Lat = C->From = Mid(C->S, Lane); C->V = C->Want; C->Wait = Rnd() * 3; Rnd();
		static const Weighted Big = {Paints[0], {0x7d1012, 14}, {0x15305f, 14}, {0x0c0d0f, 8}}, Vans = {{0xf2f2ee, 6}, {0xa9adb1, 1}, {0x15305f, 1}}; C->Paint = K.bOwn ? Paints[0].first : Pick(K.bHeavy ? Big : std::string(K.Name) == "van" ? Vans : Paints); C->Load = Pick(Loads); C->Drift = Rnd() * 6; C->Id = Last = Last % 65535 + 1;
		Pose(*C); C->Px = C->X; C->Pz = C->Z; C->Pyaw = C->Yaw; List.push_back(std::move(C)); return List.back().get();
	}
	void Traffic::Pose(Driver& C) { const OnRoadSpot P = Spot(C.S, C.Lat * C.Side); C.X = P.X; C.Z = P.Z; C.Y = P.Y; C.Yaw = std::atan2(-P.Dx * C.Side, -P.Dz * C.Side) - C.Slip; }
	void Traffic::Leave(double X, double Z, double R) { std::erase_if(List, [&](const auto& C) { return std::hypot(C->X - X, C->Z - Z) <= R + C->Length / 2; }); }

	// The closest one on the same side ahead of (Dir 1) or behind (Dir -1) a stretch of lane.
	std::optional<Traffic::Ahead> Traffic::Next(const Driver& C, double L, int Dir) const
	{
		double Best = 1e9; const Seen* Who = nullptr; for (const Seen* O : Near[C.Side > 0 ? 1 : 0])
		{
			if (O == &C) continue; const double D = Between(O->S, C.S) * C.Side * Dir; if (D <= -1 || D > 180) continue;
			if (std::abs(O->Lat - L) > (O->Width + C.Width) / 2 + .25 && !(O->Move < 1 && std::abs(Mid(O->S, O->Lane) - L) < 1.6)) continue; const double G = D - (O->Length + C.Length) / 2; if (G < Best) { Best = G; Who = O; }
		}
		if (!Who) return std::nullopt; return Ahead{Best, Who->V, Who};
	}
	// The usual car-following rule: aim for a wanted speed, but keep a time gap to whoever is ahead.
	double Traffic::Follow(const Driver& C, const std::optional<Ahead>& A) const
	{
		const TrafficKind& K = Kinds[size_t(C.Kind)]; const double Want = std::min(C.Want, Limit(C)) * Pace, Free = 1 - std::pow(C.V / std::max(Want, 1.), 4); if (!A) return K.Pull * Free;
		const double Dv = C.V - A->V, Keep = 2.5 + (bCareful && A->Who && A->Who->bPlayer ? std::max(0., 5 - A->V * .5) : 0) + std::max(0., C.V * (K.bHeavy ? 1.7 : 1.25) + C.V * Dv / (2 * std::sqrt(K.Pull * 2.6))); return Clamp(K.Pull * (Free - std::pow(Keep / std::max(A->Gap, .3), 2)), K.bHeavy ? -6 : -8.5, K.Pull);
	}
	// Room for a player squeezing past: how far to edge over inside the lane.
	double Traffic::Yield(const Driver& C) const
	{
		for (const Seen& P : Seats)
		{
			if (P.Side != C.Side || std::abs(Between(P.S, C.S)) > (P.Length + C.Length) / 2 + 14) continue; const double By = C.Lat - C.Shy - P.Lat, G = std::abs(By) - (P.Width + C.Width) / 2;
			if (G > -.35 && G < 1.2) return Sign(By) * std::min(Kinds[size_t(C.Kind)].bHeavy ? .3 : .5, 1.2 - G);
		}
		return 0;
	}

	void Traffic::Think(Driver& C)
	{
		C.Room = Yield(C); const double Own = Mid(C.S, C.Lane); const auto A = Next(C, C.Move < 1 ? Own : C.Lat, 1); C.Acc = Follow(C, A);
		if (C.Move < 1) { if (const auto B = Next(C, C.Lat, 1)) C.Acc = std::min(C.Acc, Follow(C, B)); return; }
		C.Wait -= ThinkTime; C.Signal = C.bHazard ? 2 : 0;
		// Change lanes when held up, or drift back out of the fast lane when it is free.
		const bool bHeld = A && A->Gap < 70 && A->V < C.Want - 2; int Best = -1; double Gain = .35;
		if (C.Wait <= 0)
		{
			C.Wait = .8 + Rnd(); const double V = C.V; for (const int L : {C.Lane - 1, C.Lane + 1})
			{
				if (L < 0 || L >= Lanes(C.S) || (L == 0 && Kinds[size_t(C.Kind)].bSlow)) continue; const bool bOuter = L > C.Lane; if (!bHeld && !(bOuter && C.Lane == 0 && Rnd() < .12)) continue;
				const auto F = Next(C, Mid(C.S, L), 1), B = Next(C, Mid(C.S, L), -1); if (F && F->Gap < 4 + V * .35 + std::max(0., V - F->V) * 2) continue; if (B && B->Gap < 5 + B->V * .35 + std::max(0., B->V - V) * 2.4) continue;
				const double G = bHeld ? Follow(C, F) - C.Acc : 1; if (G > Gain) { Gain = G; Best = L; }
			}
		}
		if (Best >= 0) { C.Signal = Best < C.Lane ? -1 : 1; C.Lane = Best; C.From = C.Lat; C.Move = -.25; C.Wait = 5 + Rnd() * 6; } // signal first, then move
		// Stuck behind a player who has stopped: a short honk.
		C.Stuck = A && A->Who->bPlayer && A->Gap < 14 && C.V < 3 && A->V < 3 ? C.Stuck + ThinkTime : 0; if (C.Stuck > 2.5 && (C.Honk -= ThinkTime) <= 0) { C.Honk = 4 + Rnd() * 8; Honks.push_back(C.Id); }
	}

	double Traffic::Step(double Dt, CarPhysics& Car, bool bTouch)
	{
		const RoadSpot Q = World.Road(Car.Pos.X, Car.Pos.Z, Car.Pos.Y); if (Q.Lat < 1e9) { At = Along(Q); Lat = Q.Lat; } Hit = 0;
		Silence += Dt; if (!bLed && (Wait -= Dt) <= 0)
		{
			Wait += ThinkTime; if (Wait < -ThinkTime) Wait = 0; for (auto& N : Near) N.clear(); for (const auto& C : List) Near[C->Side > 0 ? 1 : 0].push_back(C.get());
			Leaving.clear(); Leaving.reserve(List.size()); if (bCareful) for (const auto& C : List) if (C->Bend && C->Bend->Gone < C->Bend->Long * .75) { Seen O = *C; O.S = Norm(C->Bend->FromS + C->Bend->Gone * C->Bend->FromSide); O.Side = C->Bend->FromSide; O.Lat = Mid(O.S, 0); O.Width = 3; Leaving.push_back(O); Near[O.Side > 0 ? 1 : 0].push_back(&Leaving.back()); }
			Seats.clear(); Crossers.clear(); if (const auto P = Seat(Car, At, Lat)) Seats.push_back(*P); for (const auto* These : {&Friends, &Company}) for (const CarPhysics* O : *These) if (O && O != &Car && World.Road(O->Pos.X, O->Pos.Z, O->Pos.Y).Lat < 1e9) if (const auto P = Seat(*O, 0, 0)) Seats.push_back(*P); for (const Vec& W : OnFeet) if (const RoadSpot R = World.Road(W.X, W.Z, W.Y); R.Index >= 0 && std::abs(R.Lat) < double(World.Points()[size_t(R.Index)].Half) + .4 && !(R.Past > 1)) { Seen P; P.bPlayer = true; P.Side = R.Lat < 0 ? -1 : 1; P.S = Along(R); P.At = R.Lat; P.Lat = std::abs(R.Lat); P.Length = 1; P.Width = 1.5; Seats.push_back(P); }
			for (const Seen& P : Seats) if (std::abs(P.At) < Rail) Near[P.Side > 0 ? 1 : 0].push_back(&P); // everyone can see the player
			Crossers.reserve(Seats.size()); for (const Seen& P : Seats) if (Crossing(P)) { Seen O = P; O.Side = -P.Side; O.Lat = -P.Lat; O.V = 0; Crossers.push_back(O); Near[P.Side > 0 ? 0 : 1].push_back(&Crossers.back()); } // someone crossing over is seen from both sides
			for (const auto& C : List) if (!C->Off) Think(*C); Populate();
		}
		if (bLed) for (const auto& C : List) if (std::max(C->Old, Silence) > .35) { C->Acc *= std::max(0., 1 - Dt * 5); C->V = std::min(C->V, 42.); } // nothing said of it for a while: it holds its speed. It went on gathering speed for as long as the host was busy, to hundreds of miles an hour
		for (const auto& C : List) { C->Px = C->X; C->Pz = C->Z; C->Pyaw = C->Yaw; if (C->Off) Slide(*C, Dt); else Cruise(*C, Dt); if (bLed) Settle(*C, Dt); }
		if (bLed) std::erase_if(List, [](const auto& C) { return C->Old > 1.5; });
		if (bTouch) Contacts(Car); return Hit;
	}

	// A player as other drivers see one.
	std::optional<Seen> Traffic::Seat(const CarPhysics& Car, double KnownS, double KnownLat) const
	{
		const RoadSpot Q = World.Road(Car.Pos.X, Car.Pos.Z, Car.Pos.Y); Seen P; P.bPlayer = true; if (!(Q.Lat < 1e9)) { P.S = KnownS; P.At = KnownLat; P.Lat = 1e3; P.Side = KnownLat < 0 ? -1 : 1; return P; }
		const CarSpec& Spec = Car.S; P.Side = Q.Lat < 0 ? -1 : 1; const double Turn = std::abs(Car.Fwd.X * Q.Dz - Car.Fwd.Z * Q.Dx); P.S = Along(Q); P.At = Q.Lat; P.Lat = std::abs(Q.Lat); P.V = std::max(0., (Car.Vel.X * Q.Dx + Car.Vel.Z * Q.Dz) * P.Side); P.Length = Spec.Length * (1 - Turn) + Spec.Width * Turn; P.Width = Spec.Width * (1 - Turn) + Spec.Length * Turn; return P;
	}

	void Traffic::Cruise(Driver& C, double Dt)
	{
		const bool bHeavy = Kinds[size_t(C.Kind)].bHeavy; C.Brake += ((C.Acc < -.9 || C.V < .3 ? 1 : 0) - C.Brake) * std::min(1., Dt * 12); C.V = std::max(0., C.V + C.Acc * Dt); C.S = Norm(C.S + C.V * C.Side * Dt); C.Roll += C.V * Dt; const double Was = C.Lat; double Slip = 0;
		if (C.Move < 1) { C.Move = std::min(1., C.Move + Dt / (bHeavy ? 5.5 : 3.6) * std::min(1., C.V / 6)); const double T = std::max(0., C.Move), E = T * T * T * (T * (T * 6 - 15) + 10); C.Shy = 0; const double To = C.From + (Mid(C.S, C.Lane) - C.From) * E; C.Lat = bLed ? C.Lat + Clamp((To - C.Lat) * Dt * 9, -3 * Dt, 3 * Dt) : To; if (C.Move >= 1) C.Signal = 0; }
		else if (!bLed) { const double Shy = C.Shy; C.Shy = Shy + Clamp(C.Room - Shy, -.8 * Dt, .8 * Dt) * std::min(1., C.V / 6); C.Lat += C.Shy - Shy + (Mid(C.S, C.Lane) + C.Shy + std::sin(C.Roll * .012 + C.Drift) * .13 - C.Lat) * Dt * .5; } // nobody holds a perfectly straight line, and nobody likes a car right beside them
		if (C.V > .5) Slip = std::atan2(C.Lat - Was, C.V * Dt); C.Slip += (Clamp(Slip, -.12, .12) - C.Slip) * std::min(1., Dt * 6); Pose(C);
	}

	// Knocked off course: slides on its tyres, then the driver steers back into a lane.
	void Traffic::Slide(Driver& C, double Dt)
	{
		if (C.Off->T < 0) { Knocked& M = *C.Off; const double A = M.W * Dt, Sn = std::sin(A), Cs = std::cos(A); C.X += M.Vx * Dt; C.Z += M.Vz * Dt; C.Yaw += A; const double Vx = M.Vx * Cs + M.Vz * Sn; M.Vz = M.Vz * Cs - M.Vx * Sn; M.Vx = Vx; C.Roll += C.V * Dt; if (const RoadSpot Q = World.Road(C.X, C.Z, C.Y); Q.Lat < 1e9) C.Y = Q.Height + Q.Lat * Q.Bank; return; } // another computer's, turning into another road
		const TrafficKind& K = Kinds[size_t(C.Kind)]; Knocked& M = *C.Off; M.T += Dt; const double Sn = std::sin(C.Yaw), Cs = std::cos(C.Yaw); double F = -(M.Vx * Sn + M.Vz * Cs), R = M.Vx * Cs - M.Vz * Sn; // forwards and to the right
		const RoadSpot Q = World.Road(C.X, C.Z, C.Y); const bool bRoad = Q.Lat < 1e9; const double Side = C.Side, L = bRoad ? Q.Lat * Side : 1e9, Head = std::atan2(-Q.Dx * Side, -Q.Dz * Side), Off = Wrap(C.Yaw - Head), Grip = 7.5 * Dt; if (bRoad) { C.S = Along(Q); C.Lat = Clamp(L, Median, Rail); }
		const bool bAwake = M.T > .7, bCalm = std::abs(Off) < .9; int Lane = 0; for (int I = 1; I < Lanes(C.S); I++) if (std::abs(Mid(C.S, I) - L) < std::abs(Mid(C.S, Lane) - L)) Lane = I; C.Lane = Lane;
		// Braking while startled or facing the wrong way; otherwise back up to a steady pace.
		const double Target = bAwake && bCalm ? std::min(C.Want, 22.) : 0, Push = Target > F ? K.Pull * 1.2 : -5; C.Brake = Push < 0 && std::abs(F) > .2 ? 1 : 0; F += Clamp(Target - F, -std::abs(Push) * Dt, std::abs(Push) * Dt); R -= Clamp(R, -Grip, Grip);
		const double Aim = bAwake && bCalm ? Clamp(-Off * 1.4 + Clamp((L - Mid(C.S, Lane)) * .12, -.35, .35), -.6, .6) : 0, Tight = std::min(.6, 5 / std::max(F, 1.)), Bend = Clamp(Aim, -Tight, Tight) * std::min(1., std::abs(F) / 4);
		M.W += Clamp(Bend - M.W, -5.5 * Dt, 5.5 * Dt); C.Yaw += M.W * Dt; M.Vx = -F * Sn + R * Cs; M.Vz = -F * Cs - R * Sn; C.X += M.Vx * Dt; C.Z += M.Vz * Dt; C.Roll += F * Dt; C.V = std::max(0., F); C.bHazard = !bCalm && M.T > 1.5; C.Signal = C.bHazard ? 2 : 0;
		// Barriers.
		const double Fs = std::sin(C.Yaw), Fc = std::cos(C.Yaw); for (int I = 0; I < 4; I++)
		{
			const double A = (I & 1 ? .5 : -.5) * C.Width, B = (I & 2 ? .5 : -.5) * C.Length, Ox = A * Fc - B * Fs, Oz = -A * Fs - B * Fc; Barrier H = World.RailAt(C.X + Ox, C.Z + Oz, C.Side, C.Y); if (World.DivideAt(Q.Index) > 0) if (const RoadSpot O = World.Road(C.X + Ox, C.Z + Oz, C.Y); O.Lat * Side <= Median) H = {Median - O.Lat * Side, -O.Dz * Side, O.Dx * Side}; // they never go through a gap in the middle
			if (H.Depth <= 0) continue; C.X += H.Nx * H.Depth * .5; C.Z += H.Nz * H.Depth * .5; const double Vx = M.Vx + M.W * Oz, Vz = M.Vz - M.W * Ox, Into = Vx * H.Nx + Vz * H.Nz; if (Into >= 0) continue;
			const double In = Turning(C), Arm = Oz * H.Nx - Ox * H.Nz, J = -Into * 1.1 / (1 / K.Mass + Arm * Arm / In); M.Vx += H.Nx * J / K.Mass; M.Vz += H.Nz * J / K.Mass; M.W += Arm * J / In;
		}
		if (bRoad && std::abs(Q.Lat) < Rail + 1) C.Y = Q.Height + Q.Lat * Q.Bank;
		if (bAwake && std::abs(Off) < .1 && std::abs(R) < .8 && std::abs(M.W) < .2 && Sane(L, C.S)) { C.Off.reset(); C.bHazard = false; C.From = C.Lat; C.Move = 0; C.Slip = -Off; C.Wait = 6; }
	}

	// The player's car against everyone close, and knocked vehicles against each other.
	void Traffic::Contacts(CarPhysics& Car)
	{
		const CarSpec& Spec = Car.S; std::optional<Body> Me; for (const auto& P : List)
		{
			Driver& C = *P; const double R = (C.Length + Spec.Length) / 2 + 1; if (std::pow(C.X - Car.Pos.X, 2) + std::pow(C.Z - Car.Pos.Z, 2) < R * R && std::abs(Car.Pos.Y - C.Y) < Kinds[size_t(C.Kind)].Height + .6)
			{
				if (!Me) Me = Body{Car.Pos.X, Car.Pos.Z, std::atan2(-Car.Fwd.X, -Car.Fwd.Z), Spec.Width / 2, Spec.Length / 2, Spec.Hull()}; for (const Body& B : Bodies(C)) if (const auto H = Overlap(*Me, B)) { Bump(Car, C, *H); Me->X = Car.Pos.X; Me->Z = Car.Pos.Z; }
			}
			if (C.Off && C.Off->T >= 0) for (const auto& O : List) { if (O == P || (O->Off && O->X < C.X)) continue; const double D = (C.Length + O->Length) / 2; if (std::pow(C.X - O->X, 2) + std::pow(C.Z - O->Z, 2) > D * D) continue; for (const Body& B : Bodies(*O)) if (const auto H = Overlap(Body{C.X, C.Z, C.Yaw, C.Width / 2, C.Length / 2, HullOf(size_t(C.Kind))}, B)) Knock(C, *O, *H); }
		}
	}
	// What there is to run into: one body, or for a semi its cab and its trailer, each where it is drawn on a bend.
	std::vector<Traffic::Body> Traffic::Bodies(const Driver& C) const
	{
		if (!Kinds[size_t(C.Kind)].bRig) return {{C.X, C.Z, C.Yaw, C.Width / 2, C.Length / 2, HullOf(size_t(C.Kind))}}; std::vector<Body> Out;
		for (const auto& [Ahead_, Half, Shape] : {std::tuple{CabAhead, 3.6, size_t(C.Kind)}, std::tuple{TrailerAhead, 6.6, Shapes.size() - 1}}) { const OnRoadSpot P = Spot(C.S + Ahead_ * C.Side, C.Lat * C.Side); Out.push_back({P.X, P.Z, std::atan2(-P.Dx * C.Side, -P.Dz * C.Side) - C.Slip, C.Width / 2, Half, HullOf(Shape)}); }
		return Out;
	}
	void Traffic::Around(double X, double Z, double Far_, std::vector<CarShape>& Out) const
	{
		for (const auto& C : List) { if (std::abs(C->X - X) + std::abs(C->Z - Z) > Far_ + C->Length) continue; for (const Body& B : Bodies(*C)) { CarShape S; S.Fwd = {-std::sin(B.Yaw), 0, -std::cos(B.Yaw)}; S.Right = {std::cos(B.Yaw), 0, -std::sin(B.Yaw)}; S.Pos = {B.X, C->Y, B.Z}; S.Vel = C->Off ? Vec{C->Off->Vx, 0, C->Off->Vz} : S.Fwd * C->V; S.Low = -.3; S.Top = Kinds[size_t(C->Kind)].Height; S.Hull = B.Hull; Out.push_back(std::move(S)); } }
	}
	// H points from the player to the other vehicle.
	void Traffic::Bump(CarPhysics& Car, Driver& C, const Touch& H)
	{
		const Knocked M = Motion(C); const double I = Turning(C), Cm = Kinds[size_t(C.Kind)].Mass, Mm = Car.S.Mass, Iy = Car.TurningInertia(), Wy = Car.Ang.Y; double Ax = H.X - Car.Pos.X, Az = H.Z - Car.Pos.Z, Bx = H.X - C.X, Bz = H.Z - C.Z;
		const double Vx = Car.Vel.X + Wy * Az - (M.Vx + M.W * Bz), Vz = Car.Vel.Z - Wy * Ax - (M.Vz - M.W * Bx), Into = Vx * H.Nx + Vz * H.Nz, Part = Cm / (Cm + Mm);
		Car.Pos.X -= H.Nx * H.Depth * Part; Car.Pos.Z -= H.Nz * H.Depth * Part; if (C.Off) { C.X += H.Nx * H.Depth * (1 - Part); C.Z += H.Nz * H.Depth * (1 - Part); }
		if (Into <= 0) return; if (Into < 2.5) { const double K = .25 + .3 * Into; Ax *= K; Az *= K; Bx *= K; Bz *= K; } // a light brush leans on the other car instead of spinning both
		const double Ra = Az * H.Nx - Ax * H.Nz, Rb = Bz * H.Nx - Bx * H.Nz, Inv = 1 / Mm + Ra * Ra / Iy + 1 / Cm + Rb * Rb / I, J = Into * 1.15 / Inv; double Tx = Vx - Into * H.Nx, Tz = Vz - Into * H.Nz; const double L = std::hypot(Tx, Tz), F = L > .01 ? std::min(.22 * J, L * .3 / Inv) / L : 0; Tx = -Tx * F - H.Nx * J; Tz = -Tz * F - H.Nz * J; // what the player's car feels
		Car.Vel.X += Tx / Mm; Car.Vel.Z += Tz / Mm; Car.Ang.Y += (Az * Tx - Ax * Tz) / Iy; Car.Hit = std::max(Car.Hit, Into); Hit = std::max(Hit, Into); Shove(C, M, -Tx, -Tz, Bx, Bz, I);
		if (bLed) { C.Mine = .45; const auto B = std::find_if(Blows.begin(), Blows.end(), [&C](const Blow& O) { return O.Id == C.Id; }); if (B != Blows.end()) { B->Jx -= Tx; B->Jz -= Tz; } else Blows.push_back({C.Id, -Tx, -Tz, Bx, Bz}); }
	}
	void Traffic::Knock(Driver& A, Driver& B, const Touch& H)
	{
		const Knocked M = *A.Off, N = Motion(B); const double I = Turning(A), K = Turning(B), Am = Kinds[size_t(A.Kind)].Mass, Bm = Kinds[size_t(B.Kind)].Mass, Ax = H.X - A.X, Az = H.Z - A.Z, Bx = H.X - B.X, Bz = H.Z - B.Z, Vx = M.Vx + M.W * Az - N.Vx - N.W * Bz, Vz = M.Vz - M.W * Ax - N.Vz + N.W * Bx, Into = Vx * H.Nx + Vz * H.Nz, Part = Bm / (Am + Bm);
		A.X -= H.Nx * H.Depth * Part; A.Z -= H.Nz * H.Depth * Part; if (Into <= 0) return; const double Ra = Az * H.Nx - Ax * H.Nz, Rb = Bz * H.Nx - Bx * H.Nz, J = Into * 1.1 / (1 / Am + Ra * Ra / I + 1 / Bm + Rb * Rb / K); Shove(A, M, -H.Nx * J, -H.Nz * J, Ax, Az, I); Shove(B, N, H.Nx * J, H.Nz * J, Bx, Bz, K);
	}
	void Traffic::Shove(Driver& C, Knocked M, double Jx, double Jz, double Ox, double Oz, double I)
	{
		const TrafficKind& K = Kinds[size_t(C.Kind)]; if (K.bHeavy) { const OnRoadSpot P = Spot(C.S, 0); C.V = std::max(0., C.V + (Jx * P.Dx + Jz * P.Dz) * C.Side / K.Mass); return; } // a loaded semi barely notices
		M.Vx += Jx / K.Mass; M.Vz += Jz / K.Mass; M.W += (Oz * Jx - Ox * Jz) / I; if (!C.Off) { C.Move = 1; C.Signal = 0; } if (std::hypot(Jx, Jz) / K.Mass > .4) M.T = 0; C.Off = M;
	}

	// ---- several players
	static int NrIn(const Weighted& W, uint32_t C) { for (size_t I = 0; I < W.size(); I++) if (W[I].first == C) return int(I); return 0; } static uint32_t AtIn(const Weighted& W, int I) { return W[size_t(I) < W.size() ? size_t(I) : 0].first; }
	int Traffic::PaintNr(uint32_t C) { return NrIn(Paints, C); } uint32_t Traffic::PaintAt(int N) { return AtIn(Paints, N); } int Traffic::LoadNr(uint32_t C) { return NrIn(Loads, C); } uint32_t Traffic::LoadAt(int N) { return AtIn(Loads, N); }
	// The stretches of a loop that need traffic: one around each player, joined where they meet.
	std::vector<Traffic::Span> Traffic::Around_() const
	{
		std::vector<double> C; for (const Seen& P : Seats) C.push_back(Norm(P.S)); std::sort(C.begin(), C.end()); if (C.empty()) return {{At, Reach, true, "0"}}; std::vector<Pair> Runs = {{C[0], C[0]}}; for (size_t I = 1; I < C.size(); I++) if (C[I] - Runs.back()[1] < 2 * Reach) Runs.back()[1] = C[I]; else Runs.push_back({C[I], C[I]});
		if (Runs.size() > 1 && Runs[0][0] + Length - Runs.back()[1] < 2 * Reach) { Runs.back()[1] = Runs[0][1] + Length; Runs.erase(Runs.begin()); } std::vector<Span> Out; for (size_t I = 0; I < Runs.size(); I++) Out.push_back({(Runs[I][0] + Runs[I][1]) / 2, (Runs[I][1] - Runs[I][0]) / 2 + Reach, true, std::to_string(I)}); return Out;
	}
	// Take over from a host who left, or hand over to one.
	void Traffic::Lead(bool bOn)
	{
		if (bLed == !bOn) return; bLed = !bOn; Blows.clear(); Edges.clear(); Silence = 0; Wait = 0; if (!bOn) { List.clear(); return; }
		for (const auto& C : List) { Last = std::max(Last, C->Id); C->Fs = C->Fl = C->Fx = C->Fz = C->Fy = C->Mine = C->Old = 0; C->ForkAt = -1; if (C->Off && C->Off->T < 0) C->Off->T = 0; }
	}
	std::vector<Told> Traffic::Near_(double X, double Z, double R) const
	{
		std::vector<Told> Out; for (const auto& P : List) { const Driver& C = *P; if (std::pow(C.X - X, 2) + std::pow(C.Z - Z, 2) > R * R) continue; Told N; N.Id = C.Id; N.Kind = C.Kind; N.Side = C.Side; N.Lane = C.Lane; N.Signal = C.Signal; N.Paint = C.Paint; N.Load = C.Load; N.bHazard = C.bHazard; N.bHonk = C.Honk > 3.6; N.bBrake = C.Brake > .5; N.S = C.S; N.Lat = C.Lat; N.V = C.V; N.Acc = C.Acc; N.Move = C.Move; N.From = C.From; N.Slip = C.Slip; N.X = C.X; N.Z = C.Z; N.Yaw = C.Yaw;
			if (C.Off) N.Off = C.Off; else if (C.Bend) { const double A = std::sin(C.Yaw), B = std::cos(C.Yaw), W = Wrap(C.Yaw - C.Pyaw) * 240; N.Off = Knocked{-A * C.V, -B * C.V, W, -1}; } Out.push_back(N); } // whoever turns from one road into another is told by place, as those who were knocked are; T below 0 says which
		return Out;
	}
	void Traffic::Let(Driver& C, const Told& N, double Age) { C.X = N.X + N.Off->Vx * Age; C.Z = N.Z + N.Off->Vz * Age; C.Yaw = N.Yaw + N.Off->W * Age; const double T = C.Off ? C.Off->T : .3; C.Off = N.Off; C.Off->T = N.Off->T < 0 ? -1 : std::max(0., T); C.Fs = C.Fl = 0; C.Bend.reset(); }
	// What the host said, Age seconds ago.
	void Traffic::Hear(const std::vector<Told>& News, double Age)
	{
		if (!bLed) return; Silence = 0; Age = Clamp(Age, 0, .4); for (const Told& N : News)
		{
			if (N.Kind < 0 || N.Kind >= int(Kinds.size())) continue; const TrafficKind& K = Kinds[size_t(N.Kind)]; if (N.Off && !(World.Road(N.X, N.Z).Lat < 1e9)) continue; // nowhere near the road: a garbled message
			auto Found = std::find_if(List.begin(), List.end(), [&N](const auto& O) { return O->Id == N.Id; }); Driver* C = Found == List.end() ? nullptr : Found->get(); if (N.bHonk && C && !C->bHeard) Honks.push_back(C->Id); if (C && C->Kind != N.Kind) { List.erase(Found); C = nullptr; }
			const double V = std::max(0., N.V + N.Acc * Age), S = N.S + (N.V + V) / 2 * Age * N.Side; const int Lane = std::min(N.Lane, Lanes(N.S) - 1);
			if (!C) { auto Made = std::make_unique<Driver>(); C = Made.get(); List.push_back(std::move(Made)); C->Id = N.Id; C->Kind = N.Kind; C->Length = K.Length; C->Width = K.Width; C->Paint = N.Paint; C->Load = N.Load; C->Drift = N.Id % 6; C->Want = std::max(N.V, 26.); C->Wait = 3; C->Side = N.Side; C->Lane = Lane; C->S = Norm(S); C->Lat = N.Lat; C->From = N.From; C->Move = N.Move; C->Slip = N.Slip; Pose(*C); if (N.Off) Let(*C, N, Age); C->Px = C->X; C->Pz = C->Z; C->Pyaw = C->Yaw; }
			C->bHeard = N.bHonk; C->Old = 0; if (C->Mine > 0) continue; // we have just hit it: our own picture is the newer one
			C->Signal = N.Signal; C->bHazard = N.bHazard; C->V = V; C->Acc = N.Acc; C->Lane = Lane; C->From = N.From; C->Side = N.Side;
			if (N.Off) { const double X = C->X, Z = C->Z, Yaw = C->Yaw; Let(*C, N, Age); if (std::pow(X - C->X, 2) + std::pow(Z - C->Z, 2) < 400) { C->Fx = C->X - X; C->Fz = C->Z - Z; C->Fy = Wrap(C->Yaw - Yaw); C->X = X; C->Z = Z; C->Yaw = Yaw; } C->S = Norm(N.S); C->Lat = N.Lat; continue; }
			if (C->Off) { const double X = C->X, Z = C->Z, Yaw = C->Yaw; C->Off.reset(); C->S = Norm(S); C->Lat = N.Lat; C->Slip = N.Slip; Pose(*C); C->Fs = C->Fl = 0; C->Fx = X - C->X; C->Fz = Z - C->Z; C->Fy = Wrap(Yaw - C->Yaw); if (std::hypot(C->Fx, C->Fz) > 12) C->Fx = C->Fz = C->Fy = 0; } // back in its lane: what is left between the two pictures fades
			const double E = Between(S, C->S); if (std::abs(E) > 25) { C->S = Norm(S); C->Lat = N.Lat; C->Fs = C->Fl = 0; Pose(*C); C->Px = C->X; C->Pz = C->Z; C->Pyaw = C->Yaw; } else C->Fs = E; C->Move = N.Move < 1 ? std::min(1., N.Move + Age / (K.bHeavy ? 5.5 : 3.6)) : 1; C->Fl = N.Move < 1 ? 0 : Clamp(N.Lat - C->Lat, -9, 9);
		}
	}
	// Glides to where the host has it, and forgets what the host no longer mentions. When the host goes silent everyone just drives on.
	void Traffic::Settle(Driver& C, double Dt)
	{
		const double K = std::min(1., Dt * 7); if (C.Off) { const double A = C.Fx * K, B = C.Fz * K, Y = C.Fy * K; C.X += A; C.Z += B; C.Yaw += Y; C.Fx -= A; C.Fz -= B; C.Fy -= Y; }
		else { const double Fastest = (4 + C.V * .2) * Dt, A = Clamp(C.Fs * K, -Fastest, Fastest), B = C.Fl * K; C.S = Norm(C.S + A); C.Lat += B; C.Fs -= A; C.Fl -= B; C.Fx -= C.Fx * K; C.Fz -= C.Fz * K; C.Fy -= C.Fy * K; if (std::abs(C.Fx) + std::abs(C.Fz) + std::abs(C.Fy) > 1e-3) { C.X += C.Fx; C.Z += C.Fz; C.Yaw += C.Fy; } }
		C.Mine = std::max(0., C.Mine - Dt); if (Silence < .6) C.Old += Dt;
	}
	// A friend's car hit one of ours.
	void Traffic::Struck(const Blow& B)
	{
		if (bLed || !std::isfinite(B.Jx + B.Jz + B.Ox + B.Oz)) return; for (const auto& C : List) if (C->Id == B.Id) { const double Most_ = Kinds[size_t(C->Kind)].Mass * 60, L = std::hypot(B.Jx, B.Jz), K = L > Most_ ? Most_ / L : 1, H = C->Length; Shove(*C, Motion(*C), B.Jx * K, B.Jz * K, Clamp(B.Ox, -H, H), Clamp(B.Oz, -H, H), Turning(*C)); return; }
	}

	// The stretch of road that needs traffic.
	std::vector<Traffic::Span> Traffic::Stretches() { return Friends.empty() ? std::vector<Span>{{Seats.empty() ? At : Seats[0].S, Reach, true, "0"}} : Around_(); }
	// Keeps every lane near the player filled to the chosen amount, adding and removing vehicles out of sight.
	void Traffic::Populate()
	{
		Spans = Stretches(); if (Amount <= 0) { std::erase_if(List, [&](const auto& C) { return std::none_of(Seats.begin(), Seats.end(), [&](const Seen& P) { return std::abs(Between(C->S, P.S)) < 260; }); }); return; }
		std::erase_if(List, [&](const auto& C) { return std::none_of(Spans.begin(), Spans.end(), [&](const Span& P) { return std::abs(Between(C->S, P.Mid)) < P.Half + Fade; }) || (C->bHazard && std::all_of(Seats.begin(), Seats.end(), [&](const Seen& P) { return std::abs(Between(C->S, P.S)) > 160; })); });
		for (const Span& P : Spans) Fill(P, Spacing(P));
	}
	void Traffic::Fill(const Span& P, double Every)
	{
		if (Every > 1e8) return; const double Half = P.Half; const auto IsClear = [&](int Side, double R) { return Hidden(P.Mid + R) && std::none_of(Seats.begin(), Seats.end(), [&](const Seen& Q) { return Q.Side == Side && std::abs(Between(Q.S, P.Mid) - R) < 55; }); };
		const auto Match = [&](Driver& C) { for (const auto& O : List) if (O.get() != &C && O->Side == C.Side && std::abs(Between(O->S, C.S)) < 90 && O->Lane == C.Lane) C.V = std::min(C.V, O->V + 2); };
		for (const int Side : {1, -1}) for (int Lane = 0; Lane < Lanes(P.Mid); Lane++)
		{
			double Lo = 1e9, Hi = -1e9; for (const auto& C : List) if (C->Side == Side && (C->Lane == Lane || std::abs(C->Lat - Mid(C->S, Lane)) < 2.4)) { const double R = Away(C->S, P.Mid); if (std::abs(R) > Half + Fade) continue; Lo = std::min(Lo, R - C->Length / 2); Hi = std::max(Hi, R + C->Length / 2); }
			const std::string Key = P.Key + "/" + std::to_string(Lane + Side * 4); auto Found = Edges.find(Key); if (Found == Edges.end()) { const double A = Space(Every), B = Space(Every); Found = Edges.emplace(Key, std::array<double, 2>{A, B}).first; } std::array<double, 2>& E = Found->second;
			if (Hi < Lo) { const double S = Space(Every); for (double R = -Half + S * Rnd(); R < Half; R += Space(Every) + 12) if (IsClear(Side, R)) Add(Side, Lane, P.Mid + R); continue; } // an empty lane: fill it from one end to the other, leaving room around the player
			while (Hi + E[1] < Half) { const double R = Hi + E[1] + 11; if (IsClear(Side, R)) { Driver* C = Add(Side, Lane, P.Mid + R); if (!C) break; Match(*C); Hi += E[1] + 11 + C->Length / 2; } else Hi += E[1] + 14; E[1] = Space(Every); }
			while (Lo - E[0] > -Half) { const double R = Lo - E[0] - 11; if (IsClear(Side, R)) { Driver* C = Add(Side, Lane, P.Mid + R); if (!C) break; Match(*C); Lo -= E[0] + 11 + C->Length / 2; } else Lo -= E[0] + 14; E[0] = Space(Every); }
		}
	}
	double Traffic::Space(double Mean) { return std::max(14., -std::log(1 - Rnd() * .95) * (Mean - 14)); } // bunches and gaps, like real traffic

	// Whether two vehicles on the ground overlap: how deep, which way (from A to B) and where they touch.
	std::optional<Traffic::Touch> Traffic::Overlap(const Body& A, const Body& B)
	{
		const double R = std::hypot(A.Hw, A.Hl) + std::hypot(B.Hw, B.Hl) + 1; if (std::pow(A.X - B.X, 2) + std::pow(A.Z - B.Z, 2) > R * R) return std::nullopt;
		const auto Placed = [](const Body& O) { const double S = std::sin(O.Yaw), C = std::cos(O.Yaw); std::vector<Pair> P = O.Hull; for (Pair& Q : P) Q = {O.X + Q[0] * C + Q[1] * S, O.Z - Q[0] * S + Q[1] * C}; return P; }; const std::vector<Pair> P = Placed(A), Q = Placed(B); double Depth = 1e9, Nx = 0, Nz = 0;
		for (const auto* O : {&P, &Q}) for (size_t I = 0; I < O->size(); I++)
		{
			const Pair &U = (*O)[I], &V = (*O)[(I + 1) % O->size()]; double X = V[1] - U[1], Z = U[0] - V[0]; const double L = std::hypot(X, Z); if (L < 1e-4) continue; X /= L; Z /= L; double A0 = 1e9, A1 = -1e9, B0 = 1e9, B1 = -1e9;
			for (const Pair& W : P) { const double D = W[0] * X + W[1] * Z; A0 = std::min(A0, D); A1 = std::max(A1, D); } for (const Pair& W : Q) { const double D = W[0] * X + W[1] * Z; B0 = std::min(B0, D); B1 = std::max(B1, D); }
			const double On = A1 - B0, Back = B1 - A0; if (On <= 0 || Back <= 0) return std::nullopt; if (On < Depth) { Depth = On; Nx = X; Nz = Z; } if (Back < Depth) { Depth = Back; Nx = -X; Nz = -Z; }
		}
		// They touch where A reaches furthest towards B and B towards A, averaged over whatever lies flat against the other.
		double X = 0, Z = 0; int N = 0; for (const auto& [U, V] : {std::pair{&P, &Q}, std::pair{&Q, &P}}) for (const Pair& W : *U) if (Within(*V, W[0], W[1])) { X += W[0]; Z += W[1]; N++; }
		if (!N) for (const auto& [O, S] : {std::pair{&P, 1.}, std::pair{&Q, -1.}}) { double Best = -1e9; Pair Top{}; for (const Pair& W : *O) { const double D = (W[0] * Nx + W[1] * Nz) * S; if (D > Best) { Best = D; Top = W; } } X += Top[0]; Z += Top[1]; N++; }
		return Touch{Depth, Nx, Nz, X / N, Z / N};
	}

	// ---- two-lane roads
	namespace { constexpr double Hold = 11, Out = 15; } // metres before a turn where drivers wait; metres past it where they are straight again

	static bool Apart_(const RideMap& W, size_t I) { const RoadLine& L = W.Lines()[size_t(W.LineOf(int(I)))]; return L.bDivided || L.bOneWay || L.bQuiet; } // nobody turns off onto these where they happen to lie close
	Backroad::Backroad(const RideMap& W, std::function<double()> Random) : Traffic(W, std::move(Random))
	{
		const auto& P = W.Points(); const auto& R = W.Lines(); Length = R[0].bLoop ? Long(0) : Apart; // where no road is a loop there is no other way round
		// How fast a sensible driver takes each point of the road, slowing down in time for the bend.
		Fast.resize(P.size()); for (const RoadLine& L : R) for (int I = L.From; I < L.From + L.Count; I++) { const RoadPoint &A = P[size_t(W.StepAlong(I, -4))], &B = P[size_t(W.StepAlong(I, 4))]; const double Bend = std::abs(std::atan2(double(A.Dx) * B.Dz - double(A.Dz) * B.Dx, double(A.Dx) * B.Dx + double(A.Dz) * B.Dz)) / (8 * double(L.Gap)); Fast[size_t(I)] = float(std::min(L.bDivided ? 99. : L.bOneWay ? 22. : W.Mixed() && !L.bLoop && P[size_t(I)].Half > 4.9f ? 22. : L.bLoop ? 24.5 : 17.5, std::sqrt(3.1 / std::max(Bend, 1e-4)))); }
		for (const RoadLine& L : R) for (const int D : {1, -1}) for (int K = 0; K < L.Count * (L.bLoop ? 2 : 1); K++) { const int I = D > 0 ? L.From + K % L.Count : L.From + L.Count - 1 - K % L.Count, Q = W.StepAlong(I, -D); if (Q != I) Fast[size_t(I)] = std::min(Fast[size_t(I)], float(std::sqrt(double(Fast[size_t(Q)]) * Fast[size_t(Q)] + 2 * 1.7 * double(L.Gap)))); }
		// Where a road ends against another one, they meet.
		Tips.assign(R.size(), {false, false}); for (int K = 0; K < int(R.size()); K++) if (!R[size_t(K)].bLoop && !R[size_t(K)].bQuiet) for (const int End : {0, 1})
		{
			const RoadLine& L = R[size_t(K)]; const int Tip = End ? L.From + L.Count - 1 : L.From, Way_ = End ? -1 : 1; const RoadPoint& T = P[size_t(Tip)]; double Best = 9 * 9; int At_ = -1; for (size_t I = 0; I < P.size(); I++) { if ((int(I) >= L.From && int(I) < L.From + L.Count) || (W.Mixed() && Apart_(W, I))) continue; const double D = std::pow(double(P[I].X) - T.X, 2) + std::pow(double(P[I].Z) - T.Z, 2); if (D < Best) { Best = D; At_ = int(I); } }
			if (At_ < 0 && L.bOneWay && !R[0].bOneWay) // it begins or ends beside the highway
			{
				double Least = 1e18; int Hw = 0; for (int I = 0; I < R[0].Count; I++) if (const double D = std::pow(double(P[size_t(I)].X) - T.X, 2) + std::pow(double(P[size_t(I)].Z) - T.Z, 2); D < Least) { Least = D; Hw = I; }
				if (R[0].bDivided && Least < 900) Slips.push_back({K, Hw * double(R[0].Gap), T.Dx * P[size_t(Hw)].Dx + T.Dz * P[size_t(Hw)].Dz > 0 ? 1 : -1, End == 0}); continue;
			}
			if (At_ < 0) { if (W.Mixed()) Tips[size_t(K)][size_t(End)] = true; continue; } int Main = 0; while (At_ >= R[size_t(Main)].From + R[size_t(Main)].Count) Main++; const RoadPoint &M = P[size_t(At_)], &Q = P[size_t(W.StepAlong(Tip, 6 * Way_))]; const double Right = -(double(Q.X) - M.X) * M.Dz + (double(Q.Z) - M.Z) * M.Dx;
			Meets.push_back({Main, K, Base(Main) + (At_ - R[size_t(Main)].From) * double(R[size_t(Main)].Gap), Base(K) + (End ? Long(K) : 0), Right > 0 ? 1 : -1, Way_});
		}
	}
	double Backroad::Long(int K) const { const RoadLine& L = World.Lines()[size_t(K)]; return double(L.Gap) * (L.bLoop ? L.Count : L.Count - 1); }
	int Backroad::Way(double S) const { return std::clamp(int(std::floor((S + 5000) / Apart)), 0, int(World.Lines().size()) - 1); }
	Backroad::Where Backroad::Point(double S) const { const int K = Way(S); const RoadLine& L = World.Lines()[size_t(K)]; const double F = (S - Base(K)) / double(L.Gap); const int I = int(std::floor(F)); return {&L, K, F, L.bLoop ? L.From + ((I % L.Count) + L.Count) % L.Count : L.From + std::clamp(I, 0, L.Count - 2)}; }
	double Backroad::Limit(const Driver& C) const { const double V = double(Fast[size_t(Point(C.S).I)]); return C.Bend ? std::min(V, C.Bend->Top) : V * (Kinds[size_t(C.Kind)].bHeavy ? .85 : 1); }
	double Backroad::Far(double D) const { if (std::abs(D) > Apart / 2) return Sign(D) * 1e6; return D > Length / 2 ? D - Length : D < -Length / 2 ? D + Length : D; } // other roads are out of sight
	double Backroad::Between(double A, double B) const { const int K = Way(A); if (K != Way(B)) return Sign(A - B) * 1e6; const double D = A - B; if (!World.Lines()[size_t(K)].bLoop) return D; const double L = Long(K); return D > L / 2 ? D - L : D < -L / 2 ? D + L : D; }
	double Backroad::Away(double S, double M) const { if (World.Mixed()) return Between(Norm(S), Norm(M)); const auto& R = World.Lines(); return Far(R[size_t(Way(S))].bLoop && R[size_t(Way(std::fmod(M, Apart)))].bLoop && M < Apart / 2 ? std::fmod(std::fmod(S - M, Length) + Length, Length) : S - M); }
	double Backroad::Norm(double S) const { const int K = Way(S); return World.Lines()[size_t(K)].bLoop ? std::fmod(std::fmod(S, Long(K)) + Long(K), Long(K)) : Clamp(S, Base(K), Base(K) + Long(K)); }
	double Backroad::Along(const RoadSpot& Q) const { const auto& R = World.Lines(); const int K = Q.Index < 0 ? 0 : World.LineOf(Q.Index); return Base(K) + (Q.Index - R[size_t(K)].From + Q.T) * double(R[size_t(K)].Gap); }
	double Backroad::Mid(double S, int Lane) const { const RoadLine& L = World.Lines()[size_t(Way(S))]; return std::round(double(L.Lanes[size_t(L.bDivided ? std::clamp(Lane, 0, 2) : 0)]) * 1000) / 1000; }
	int Backroad::Lanes(double S) const { return Highway(S) ? 3 : 1; }
	bool Backroad::Crossing(const Seen& P) const { return Highway(P.S) ? std::abs(P.At) < 4.2 && World.Points()[size_t(Point(P.S).I)].bOpen : std::abs(P.At) < 1.4; }
	bool Backroad::Sane(double L, double S) const { return Highway(S) ? L > Mid(S, 0) - 2 && L < Mid(S, 2) + 3.5 : L > (World.Lines()[size_t(Way(S))].bOneWay ? -1.5 : .3) && L < 5.5; }
	double Backroad::Share(int Kind, int Lane, double S) const { if (Highway(S)) return Traffic::Share(Kind, Lane, S); const TrafficKind& K = Kinds[size_t(Kind)]; const std::string N = K.Name; return K.bRig || (K.bHeavy && !World.Lines()[size_t(Way(S))].bLoop) ? 0 : K.Share * (K.bSlow ? .6 : N == "sport" || N == "coupe" || N == "offroad" || N == "pickup" ? 1.8 : 1); }
	double Backroad::Wish(int Lane, double S) const { return Highway(S) ? Traffic::Wish(Lane, S) : World.Mixed() && double(World.Points()[size_t(World.Lines()[size_t(Way(S))].From)].Half) > 4.9 ? 21 : World.Lines()[size_t(Way(S))].bLoop ? 23.5 : 17; }
	double Backroad::Spacing(const Span& P) const { return Highway(P.Mid) ? Traffic::Spacing(P) : World.Lines()[size_t(Way(P.Mid))].bOneWay ? 1e9 : (P.bLoop ? 230 : 380) / std::max(Amount, .01); }
	bool Backroad::Hidden(double S) const { if (Fresh > 0) return true; const OnRoadSpot P = Spot(S, 0); return std::all_of(Seats.begin(), Seats.end(), [&](const Seen& O) { const OnRoadSpot Q = Spot(O.S, 0); return std::hypot(P.X - Q.X, P.Z - Q.Z) > 480; }); }

	OnRoadSpot Backroad::Spot(double S, double L) const
	{
		const Where W = Point(S); const auto& P = World.Points(); const RoadPoint &A = P[size_t(W.I)], &B = P[size_t(World.StepAlong(W.I, 1))]; const double T = W.R->bLoop ? W.F - std::floor(W.F) : W.F - (W.I - W.R->From), U = Clamp(T, 0, 1);
		double Dx = Mix(A.Dx, B.Dx, U), Dz = Mix(A.Dz, B.Dz, U); const double Len = std::hypot(Dx, Dz); Dx /= Len; Dz /= Len; const double Bank = Mix(A.Bank, B.Bank, U); return {Mix(A.X, B.X, T) - Dz * L, Mix(A.Y, B.Y, U) + L * Bank, Mix(A.Z, B.Z, T) + Dx * L, Dx, Dz, Bank, (double(B.Y) - double(A.Y)) / double(W.R->Gap)};
	}
	// While turning into another road a car follows a curve between the two; to everyone else it is already on the new one.
	void Backroad::Pose(Driver& C)
	{
		Traffic::Pose(C); if (!C.Bend) return; const Swing& B = *C.Bend; const double U = Clamp(B.Gone / B.Long, 0, 1); if (U >= 1) { C.Bend.reset(); C.Signal = 0; return; }
		const double U2 = U * U, U3 = U2 * U, H0 = 2 * U3 - 3 * U2 + 1, H1 = U3 - 2 * U2 + U, H2 = 3 * U2 - 2 * U3, H3 = U3 - U2, D0 = 6 * U2 - 6 * U, D1 = 3 * U2 - 4 * U + 1, D3 = 3 * U2 - 2 * U, K = B.Long;
		C.X = H0 * B.X + H1 * B.Fx * K + H2 * B.X1 + H3 * B.Gx * K; C.Z = H0 * B.Z + H1 * B.Fz * K + H2 * B.Z1 + H3 * B.Gz * K; C.Yaw = std::atan2(-(D0 * (B.X - B.X1) + D1 * B.Fx * K + D3 * B.Gx * K), -(D0 * (B.Z - B.Z1) + D1 * B.Fz * K + D3 * B.Gz * K));
	}
	double Backroad::Close(double S, double D) const { const int K = Way(S); return World.Lines()[size_t(K)].bLoop ? S + D : Clamp(S + D, Base(K), Base(K) + Long(K)); }
	void Backroad::Cruise(Driver& C, double Dt) { if (!C.Bend) { Traffic::Cruise(C, Dt); return; } C.Bend->Gone += C.V * Dt; const Swing B = *C.Bend; Traffic::Cruise(C, Dt); if (C.Bend) C.S = Norm(Close(B.S, -C.Side * (B.Long - B.Gone))); }
	// Starts such a curve, ending at S on the other road, on side Side.
	void Backroad::SwingTo(Driver& C, double S, int Side, int Lane, double Top)
	{
		const OnRoadSpot P = Spot(S, Mid(S, Lane) * Side); const double L = std::hypot(P.X - C.X, P.Z - C.Z) * 1.12; C.Bend = Swing{C.X, C.Z, -std::sin(C.Yaw), -std::cos(C.Yaw), P.X, P.Z, P.Dx * Side, P.Dz * Side, L, S, 0, C.S, C.Side, Top};
		C.Side = Side; C.S = Norm(Close(S, -Side * L)); C.Lane = Lane; C.Lat = C.From = Mid(S, Lane); C.Move = 1; C.Shy = 0; C.ForkAt = C.SlipAt = -1; C.Slip = 0; C.Want = Wish(Lane, S) + (Rnd() - .5) * 5;
	}
	void Backroad::Shove(Driver& C, Knocked M, double Jx, double Jz, double Ox, double Oz, double I) { C.Bend.reset(); Traffic::Shove(C, M, Jx, Jz, Ox, Oz, I); }
	// Is there time to pull out? Looks along the main road, towards whoever comes on side Side.
	bool Backroad::Open(const Meet& M, int Side, double Room) const { for (const Seen* O : Near[Side > 0 ? 1 : 0]) { const double D = Between(O->S, M.SMain) * Side; if (D > 9 || D < -160) continue; if (D > -10 || -D / std::max(O->V, 1.) < Room) return false; } return true; }
	// Onto the highway and off it. A driver decides once for every way off whether to take it, and at the end of a ramp slips in where there is room.
	bool Backroad::Slipping(Driver& C)
	{
		const int Road = Way(C.S); const RoadLine& L = World.Lines()[size_t(Road)];
		if (L.bDivided)
		{
			if (C.Lane != 2 || C.Move < 1 || Kinds[size_t(C.Kind)].bRig) { C.SlipAt = -1; return true; } for (int I = 0; I < int(Slips.size()); I++)
			{
				const Slip_& M = Slips[size_t(I)]; if (!M.bOff || M.Dir != C.Side) continue; const double D = Between(M.S, C.S) * C.Side; if (D < -20 || D > 330) continue; if (C.SlipPast != I) { C.SlipPast = I; C.SlipAt = Rnd() < .2 ? I : -1; }
				if (C.SlipAt == I) { C.Signal = 1; C.Wait = std::max(C.Wait, 1.); const double V = std::sqrt(22. * 22 + 2 * 1.5 * std::max(0., D)); if (C.V > V) C.Acc = std::min(C.Acc, -1.8); if (D < 4) SwingTo(C, Base(M.Ramp) + 62, 1, 0, 24); }
			}
			return true;
		}
		if (!L.bOneWay) return false;
		for (const Slip_& M : Slips) if (M.Ramp == Road && !M.bOff)
		{
			const double D = Base(Road) + Long(Road) - C.S, To = Norm(M.S + M.Dir * 60.); if (D > 60) return true; C.Signal = -1; if (D > 14) return true; // it comes in from the right
			bool bRoom = true; for (const Seen* O : Near[M.Dir > 0 ? 1 : 0]) { const double G = Between(O->S, To) * M.Dir; if (std::abs(O->Lat - Mid(To, 2)) < 2.6 && G > -14 - std::max(0., O->V - C.V) * 3.2 && G < 12 + std::max(0., C.V - O->V) * 2) { bRoom = false; break; } }
			if (bRoom) SwingTo(C, To, M.Dir, 2, 32); else C.Acc = std::min(C.Acc, Follow(C, Ahead{std::max(.3, D), 0, nullptr})); return true;
		}
		return false;
	}
	bool Backroad::Forced(const Driver& C, int Road) const { for (const Meet& M : Meets) if (M.Main == Road && World.Lines()[size_t(M.Side)].bOneWay && M.Way > 0 && Tips[size_t(Road)][size_t(C.Side > 0)] && std::abs((C.Side > 0 ? Base(Road) + Long(Road) : Base(Road)) - M.SMain) < 40) { const double D = (M.SMain - C.S) * C.Side; if (D > -20 && D < 200) return true; } return false; } // the road ends at the highway: the ramp is the only way on
	void Backroad::Think(Driver& C)
	{
		Traffic::Think(C); if (C.Bend || C.Off) return; const int Road = Way(C.S); const bool bHeavy = Kinds[size_t(C.Kind)].bHeavy; if (World.Mixed())
		{
			if (Slipping(C)) return; const double End = C.Side > 0 ? Base(Road) + Long(Road) - C.S : C.S - Base(Road); // where a road simply ends one turns round
			if (Tips[size_t(Road)][size_t(C.Side > 0)] && End < 34 && !Forced(C, Road)) { if (End > 20) C.Acc = std::min(C.Acc, C.V > 6 ? -2.4 : C.Acc); else SwingTo(C, C.S - C.Side * 5, -C.Side); return; }
		}
		if (C.ForkAt < 0) for (int I = 0; I < int(Meets.size()); I++) // a choice at every place where roads meet, made once
		{
			const Meet& M = Meets[size_t(I)]; if (M.Side == Road) { const double D = (M.SSide - C.S) * C.Side; if (D > 0 && D < 110) { C.ForkAt = I; C.bForkOut = true; C.ForkTurn = Rnd() < .5 ? 1 : -1; } } // 1 is right
			else if (M.Main == Road && C.Passed != I) { const double D = Between(M.SMain, C.S) * C.Side; if (D > 20 && D < 95) { C.Passed = I; const RoadLine& To = World.Lines()[size_t(M.Side)]; const bool bAgainst = To.bOneWay && M.Way < 0; if (!bAgainst && ((!bHeavy && Rnd() < (To.bOneWay ? .4 : .24)) || (To.bOneWay && Forced(C, Road)))) { C.ForkAt = I; C.bForkOut = false; } } }
		}
		if (C.ForkAt < 0) return; const Meet& M = Meets[size_t(C.ForkAt)]; const bool bOut = C.bForkOut; const double D = (bOut ? (M.SSide - C.S) * C.Side : Between(M.SMain, C.S) * C.Side) - Hold - C.Length / 2 - (bOut ? 0 : -3); if (D < -14) { C.ForkAt = -1; return; }
		// Which side of the new road it will drive on, and whether that means crossing oncoming traffic.
		const int Side = bOut ? C.ForkTurn * M.Hand : M.Way; const bool bLeft = bOut ? C.ForkTurn < 0 : M.Hand * C.Side < 0, bTaken = bCareful && std::any_of(List.begin(), List.end(), [&](const auto& O) { return O.get() != &C && O->Bend && std::hypot(O->X - C.X, O->Z - C.Z) < 30; }), bGo = !bTaken && (bOut ? Open(M, Side) && (!bLeft || Open(M, -Side)) : !bLeft || Open(M, -C.Side, 5)); C.Signal = bLeft ? -1 : 1;
		if (D < 3.2 && bGo) { SwingTo(C, bOut ? M.SMain + Side * Out : M.SSide + M.Way * (Out + 2), Side); return; }
		if (D < 3.2 || !bGo) C.Acc = std::min(C.Acc, Follow(C, Ahead{std::max(.3, D + 2.2), 0, nullptr})); else if (const double V = std::sqrt(36 + 2 * 1.8 * std::max(0., D)); C.V > V) C.Acc = std::min(C.Acc, -2.4);
		if (bOut && C.V < .2) C.Stuck = 0;
	}
	// Every stretch of any road within reach of the player, as the crow flies.
	std::vector<Traffic::Span> Backroad::Stretches()
	{
		std::vector<OnRoadSpot> At_; for (const Seen& P : Seats) At_.push_back(Spot(P.S, 0)); if (Fresh > 0) Fresh--; for (size_t I = 0; I < At_.size(); I++) if (I < Before.size() && std::hypot(Before[I].X - At_[I].X, Before[I].Z - At_[I].Z) > 150) Fresh = 2; Before = At_; std::vector<Span> All_; const auto& P = World.Points();
		for (int K = 0; K < int(World.Lines().size()); K++)
		{
			const RoadLine& R = World.Lines()[size_t(K)]; const int N = (R.Count + 15) / 16; std::vector<bool> Hits(static_cast<size_t>(N)); bool bAny = false, bAll = true;
			for (int I = 0; I < N; I++) { const RoadPoint& Q = P[size_t(std::min(R.From + I * 16, R.From + R.Count - 1))]; const bool b = std::any_of(At_.begin(), At_.end(), [&](const OnRoadSpot& O) { return std::pow(Q.X - O.X, 2) + std::pow(Q.Z - O.Z, 2) < Reach * Reach; }); Hits[size_t(I)] = b; bAny |= b; bAll &= b; }
			if (!bAny || R.bQuiet) continue; if (R.bLoop && bAll) { All_.push_back({0, Long(K) / 2, true, "0/0"}); continue; } int From = 0, A = -1, B = -1; if (R.bLoop && Hits[0]) for (int I = 0; I < N; I++) if (!Hits[size_t(I)]) From = I + 1;
			const auto End = [&] { if (A < 0) return; double Lo = A * 16 * double(R.Gap), Hi = B * 16 * double(R.Gap); if (!R.bLoop) { const double Edge = R.bOneWay ? 0. : 30.; Lo = std::max(Lo, Edge); Hi = std::min(Hi, Long(K) - Edge); } if (Hi - Lo > 40) All_.push_back({Base(K) + (Lo + Hi) / 2, (Hi - Lo) / 2, R.bLoop, std::to_string(K) + "/" + std::to_string(std::lround((Lo + Hi) / 2 / 4000))}); A = -1; };
			for (int I = From; I < From + N; I++) { if (Hits[size_t(I % N)] && (R.bLoop || I < N)) { if (A < 0) A = I; B = I; } else End(); } End();
		}
		if (All_.empty()) All_.push_back({At, 10, true, "-"}); return All_;
	}
}
