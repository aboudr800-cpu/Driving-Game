#include "Driver.h"

namespace Ride
{
	static constexpr double Crash = 8; // what running into something costs, in seconds
	// Two comparisons below leave out the last digits: the browser game's sums are the same there but for rounding, and every computer would plan another way.

	PoliceDriver::PoliceDriver(CarPhysics& C, RoadNet& N, const Skill& L, std::function<double()> Random) : Level(&L), Car(C), Roads(N), World(N.World), Rnd(std::move(Random))
	{
		// What the car can do, from its data sheet.
		const CarSpec& Q = Car.S; Mu = Q.Grip * Car.Set.Grip * (1 - .18 * Car.Set.Realism) * std::min(Q.Tires[0].Lat * Q.Tires[0].Outer, Q.Tires[1].Lat * Q.Tires[1].Outer); Watts = Q.Horsepower() * 745.7 * Car.Set.Power * .82; Hl = Q.Length / 2; Hw = Q.Width / 2;
	}
	// The fastest a bend of this sharpness can be taken with this share of the hold.
	double PoliceDriver::Fast(double Bend, double Share, double Lean) const
	{
		const CarSpec& Q = Car.S; const double K = std::abs(Bend), H = .94 * Mu * World.Slick() * Share, A = H * Gravity + Lean * Sign(-Bend) * Gravity, B = H * .8 * (Q.Downforce + Q.RearDownforce * .5) / Q.Mass, Left = K - B; return Left > 1e-5 ? std::min(120., std::sqrt(std::max(A, 1.) / Left)) : 120;
	}

	// Puts everyone who matters on the route, as places and speeds along and across it.
	void PoliceDriver::Watch(const std::vector<Person>& List)
	{
		const double Far = Reach + 30; OnRoute O; Count = 0; if (Ahead.N < 3) return;
		for (const Person& C : List)
		{
			if (C.Who && (C.Who == Aim.Skip || C.Who == &Car)) continue;
			const double Dx = C.X - Car.Pos.X, Dz = C.Z - Car.Pos.Z; if (Dx * Dx + Dz * Dz > Far * Far || Count >= int(Seen.size()) || std::abs(C.Y - Car.Pos.Y) > 12 + std::hypot(Dx, Dz) * .15) continue;
			Ahead.Find(C.X, C.Z, O); if (std::abs(O.R) > 30 || O.Off > 30 || (O.I == Ahead.N - 2 && O.T >= 1 && O.Off > 12)) continue;
			Other& E = Seen[size_t(Count++)]; const double Across = std::abs(C.Fx * O.Dz - C.Fz * O.Dx), L = C.Length / 2, W = C.Width / 2;
			E.S = O.S; E.R = O.R; E.Vs = C.Vx * O.Dx + C.Vz * O.Dz; E.Vr = C.Vx * -O.Dz + C.Vz * O.Dx + (C.Blink ? C.Blink * (C.Fx * O.Dx + C.Fz * O.Dz) : 0); if (std::abs(E.Vr) < .25) E.Vr = 0;
			E.Hl = L + (W - L) * Across; E.Hw = W + (L - W) * Across; E.bSoft = C.bSoft; if (C.Who && !C.bSoft) E.Hw += .3;
		}
	}

	void PoliceDriver::Plan(const std::vector<Person>& List)
	{
		const double Speed = Car.Vel.Length(); const Vec& F = Car.Fwd; Reach = Clamp(Speed * Level->Look * 1.1 + (Roads.Big(Here.Strip) ? 55 : 130), 100, 440);
		// Where the last plan wanted it to be right now. The new one goes on from there, not from where the car is: otherwise every small drift off the line would be taken for the line.
		bool bOff = false; double Off = 0, Lean = 0; if (Ahead.N > 3 && !bTurning && !(Back > 0) && On.I >= 0) { Ahead.Find(Car.Pos.X, Car.Pos.Z, On, std::max(0, On.I - 3), std::min(Ahead.N - 1, On.I + 14)); const size_t I = size_t(std::min(On.I, Ahead.N - 2)); bOff = true; Off = On.R - Mix(R[I], R[I + 1], On.T); Lean = (R[I + 1] - R[I]) / std::max(.5, Ahead.S[I + 1] - Ahead.S[I]); }
		const int Was = Ahead.Way[size_t(std::min(std::max(On.I, 0), MostPoints - 1))];
		Roads.Spot(Car.Pos.X, Car.Pos.Z, Here, Car.Pos.Y); const Vec& Moving = Car.Speed() > 3 ? Car.Vel : F; const int Way = Here.bOn ? Roads.Heading(Here, Moving.X, Moving.Z) : 1;
		if (Aim.Trail) Roads.Retrace(Ahead, *Aim.Trail, Aim.From); else if (Here.I >= 0) SetOut(Way, Speed); else Ahead.Clear();
		bLost = Ahead.N < 3; if (bLost) return;
		Ahead.Find(Car.Pos.X, Car.Pos.Z, On); S0_ = On.S; Turn = std::atan2(On.Dx * F.Z - On.Dz * F.X, On.Dx * F.X + On.Dz * F.Z); bAimed = true;
		Watch(List); const double Slope = Clamp(std::tan(Clamp(Speed > 3 ? std::atan2(On.Dx * Car.Vel.Z - On.Dz * Car.Vel.X, On.Dx * Car.Vel.X + On.Dz * Car.Vel.Z) : Turn, -1, 1)), -.6, .6);
		const bool bKeep = bOff && std::abs(Off) < .7 && std::abs(Lean - Slope) < .08 && Ahead.Way[size_t(On.I)] == Was; Search(On.S, bKeep ? On.R - Off : On.R, bKeep ? Lean : Slope, Speed); Profile(Speed);
	}

	// Lays the route. When the way there leads back, it first goes on the way it is going, slower and slower, until there is a gap in the traffic to turn round in.
	void PoliceDriver::SetOut(int Way, double Speed)
	{
		const Stop* To = Aim.bTo ? &Aim.To : nullptr; int Go = Aim.Way ? Aim.Way : To ? Roads.Find(Here, *To, Way, 60).Way : Way; Slow = 1e3; const bool bBold = Level->Gates > 5;
		if (Go != Way && !bTurning && Speed > 3 && (Speed > (bBold ? 17 : 9) || !Gap(Speed))) { Slow = bBold ? 13 : 7; Wish += Level->Think; if (Wish < Waits) { Go = Way; To = nullptr; } } else Wish = 0;
		const bool bThere = Go == Way || !To ? !Aim.Way || Go == Aim.Way : !Aim.Way; Roads.Lay(Ahead, Here, Go, bThere ? To : nullptr, Aim.ToWay, Reach, Level->Line, Aim.Choose);
	}
	// Whether nobody is about to arrive where it wants to turn, from either side.
	bool PoliceDriver::Gap(double) const
	{
		for (int Q = 0; Q < Count; Q++) { const Other& O = Seen[size_t(Q)]; const double D = O.S - On.S, Near = O.Hl + Hl + 5; if (O.bSoft) continue; if (std::abs(D) < Near + 4 || (D < 0 && O.Vs > 2 && -D - Near < O.Vs * 2.6) || (D > 0 && O.Vs < -2 && D - Near < -O.Vs * 2.6)) return false; }
		return true;
	}

	// How fast each point of the route can be passed when it is driven along `Along`: slow enough for its bend, and early enough on the brakes.
	void PoliceDriver::Speeds(const Route::Row& Along)
	{
		const Route& Q = Ahead; const int N = Q.N, W = Q.Span + (Q.Span + 1) / 2; const double Share = Level->Grip * Judge; for (size_t I = 0; I < size_t(N); I++) { Px[I] = Q.X[I] - Q.Dz[I] * Along[I]; Pz[I] = Q.Z[I] + Q.Dx[I] * Along[I]; }
		for (int I = 0; I < N; I++)
		{
			const size_t A = size_t(std::max(0, I - W)), B = size_t(std::min(N - 1, I + W)), M = size_t(I); double K = 0;
			if (M > A && B > M) { const double Ux = Px[M] - Px[A], Uz = Pz[M] - Pz[A], Wx = Px[B] - Px[M], Wz = Pz[B] - Pz[M], L = std::hypot(Ux, Uz) + std::hypot(Wx, Wz); K = 2 * std::atan2(Ux * Wz - Uz * Wx, Ux * Wx + Uz * Wz) / std::max(L, 1.); } Bent[M] = K;
		}
		for (size_t I = 0; I < size_t(N); I++) Cap[I] = std::min({Aim.Cap, Slow, Fast(std::max(std::abs(Bent[I]), .8 * std::abs(Bent[I ? I - 1 : 0])) * Sign(Bent[I] != 0 ? Bent[I] : 1), Share, Q.Bank[I])});
		if (Q.bEnd) { const double Last = Aim.Trail ? Aim.Cap : 0; for (int I = N - 1; I >= 0 && Q.S[size_t(N - 1)] - Q.S[size_t(I)] < 6; I--) Cap[size_t(I)] = std::min(Cap[size_t(I)], Last); }
		Brakes();
	}
	void PoliceDriver::Brakes()
	{
		const double Share = std::min(.97, Level->Grip * Judge + .04); for (int K = Ahead.N - 2; K >= 0; K--) { const size_t I = size_t(K); const double U = Cap[I + 1], Side = std::min(1., U * U * std::abs(Bent[I]) / std::max(1., Hold(U) * Share)), A = Stopping(U) * Share * std::sqrt(std::max(.08, 1 - Side * Side)); Cap[I] = std::min(Cap[I], std::sqrt(U * U + 2 * A * (Ahead.S[I + 1] - Ahead.S[I]))); }
	}

	// Tries ways through: a few gates across the road ahead, close together at first and then further apart, each with places from edge to edge. From gate to gate every place remembers its cheapest way there,
	// counted in seconds: time lost, the danger of coming close, and a little for swerving about. So it finds the gap behind the gap.
	void PoliceDriver::Search(double S0, double R0, double Slope0, double V0)
	{
		const Route& Q = Ahead; const Skill& L_ = *Level; const int Gates = std::min(L_.Gates, Deep); const double End = Q.Length(), Far = Clamp(V0 * L_.Look, 7. * Gates, 60. * Gates), Keep = Hw + .3 + L_.Margin * .5, Share = L_.Grip;
		for (size_t I = 0; I < size_t(Q.N); I++) Fair[I] = Clamp(Q.Line[I], Q.Lo[I] + Keep, Q.Hi[I] - Keep);
		Speeds(Fair); int N = 0, Hint = 0;
		for (int K = 0; K < Gates; K++)
		{
			const size_t Kz = size_t(K); const double S = S0 + Far * std::pow(double(K + 1) / Gates, 1.4), L = S - (K ? Gs[Kz - 1] : S0); if (S > End) break;
			Gs[Kz] = S; while (Hint < Q.N - 2 && Q.S[size_t(Hint + 1)] < S) Hint++;
			double Lo = Q.At(Q.Lo, S, Hint) + Keep, Hi = Q.At(Q.Hi, S, Hint) - Keep; const double Line = Q.At(Q.Line, S, Hint); if (Lo > Hi) Lo = Hi = (Lo + Hi) / 2;
			// Only places it can get to by then. Without this the nearest gates would offer nothing but going straight on, and every move would be put off for ever.
			const double Middle = Clamp(R0 + Slope0 * (S - S0), Lo, Hi), T0 = (S - S0) / std::max(V0, 6.), Can = .5 * Hold(V0) * Share * (T0 * T0) + .25; Lo = std::max(Lo, Middle - Can); Hi = std::min(Hi, Middle + Can); const int M = Hi - Lo < .1 ? 1 : int(Clamp(2 + std::ceil((Hi - Lo) / 1.5), 5, 10)); int C = 0;
			double* Row = &Gr[Kz * size_t(Wide)]; for (int J = 0; J < M; J++) Row[C++] = M == 1 ? (Lo + Hi) / 2 : Mix(Lo, Hi, double(J) / (M - 1));
			Row[C++] = Clamp(Line, std::min(Lo, Hi), std::max(Lo, Hi)); if (Aim.R) Row[C++] = Clamp(*Aim.R, std::min(Lo, Hi), std::max(Lo, Hi));
			// And right beside whoever will be about there by then: a gap is seldom exactly where the even places are.
			const double T = (S - S0) / std::max(8., V0); for (int P = 0; P < Count && C < Wide; P++)
			{
				const Other& O = Seen[size_t(P)]; if (std::abs(O.S + O.Vs * T - S) > 22 + L * .4) continue;
				for (const int E : {-1, 1}) { const double Rs = O.R + E * (O.Hw + Hw + .45 + L_.Margin * .3); if (Rs < Lo || Rs > Hi || C >= Wide) continue; bool bFresh = true; for (int J = 0; J < C; J++) if (std::abs(Row[J] - Rs) < .3) bFresh = false; if (bFresh) Row[C++] = Rs; }
			}
			Gn[Kz] = C; N++;
		}
		int Win = -1; double Least = 1e18;
		// The path before, moved to where it now lies on the new route: changing one's mind has to be worth it.
		const double Gone = Old.N ? std::hypot(Car.Pos.X - Old.X, Car.Pos.Z - Old.Z) - S0 : 0; const auto Kept = [&](double S) { S += Gone; size_t K = 0; while (K + 1 < size_t(Old.N) && Old.S[K] < S) K++; return K && Old.S[K] > S ? Mix(Old.R[K - 1], Old.R[K], (S - Old.S[K - 1]) / (Old.S[K] - Old.S[K - 1])) : Old.R[K]; };
		for (int K = 0; K < N; K++)
		{
			const double S1 = Gs[size_t(K)], Sa = K ? Gs[size_t(K - 1)] : S0, L = S1 - Sa, Top = Cap[size_t(Q.Index(S1))], Bend = Sharp(Sa, S1), Line = Q.At(Q.Line, S1), Lane = Q.At(Q.Lane, S1), Before = Old.N ? Kept(S1) : 0; int Near = 0;
			for (int P = 0; P < Count; P++) { const Other& O = Seen[size_t(P)]; const double T0 = (Sa - S0) / std::max(V0 * 1.25, 8.), T1 = (S1 - S0) / std::max(4., V0 * .45), A = O.S + std::min(O.Vs * T0, O.Vs * T1) - O.Hl - Hl - 6, B = O.S + std::max(O.Vs * T0, O.Vs * T1) + O.Hl + Hl + 4; if (B > Sa && A < S1) Close[size_t(Near++)] = P; } // those that can be met between two gates
			for (int J = 0; J < Gn[size_t(K)]; J++)
			{
				const size_t B = size_t(K * Wide + J); const double Rb = Gr[B]; Gcost[B] = 1e18;
				for (int I = 0; I < (K ? Gn[size_t(K - 1)] : 1); I++)
				{
					const size_t A = K ? size_t((K - 1) * Wide + I) : 0; const double C0 = K ? Gcost[A] : 0; if (C0 >= Gcost[B]) continue;
					const double Ra = K ? Gr[A] : R0, Ta = K ? Gt[A] : 0, Va = K ? Gv[A] : V0, Sl = K ? Gslope[A] : Slope0, D = Rb - Ra, Swerve = (D / L - Sl) * Va, Miss = Aim.R ? (Rb - *Aim.R) * (Rb - *Aim.R) : 0;
					double Cost = C0 + Swerve * Swerve * .012 + (Rb - Line) * (Rb - Line) * (.0012 + std::abs(Bend) * 1.6 * L_.Line) * L / 20 + (Miss != 0 ? Aim.Pull * 3 / Gates * Miss / (1 + Miss / 20) : 0) + (Old.N ? .006 * std::min(16., (Rb - Before) * (Rb - Before)) : 0);
					if (L_.Line < .3) Cost += .004 * (Rb - Lane) * (Rb - Lane);
					if (Lane > 0 && Rb < 0 && !Roads.Big(Here.Strip)) Cost += (.05 + .25 * (1 - L_.Line)) * std::min(1., -Rb); // the other side of a two-way road
					if (Roads.Big(Here.Strip) && Lane > 0 && !(Aim.R && (*Aim.R > 11.2 || *Aim.R < 2.4))) { const double Out = std::max(2.3 - std::abs(Rb), std::abs(Rb) - 11.3); if (Out > 0) Cost += std::min(1., Out) * (.55 + .5 * (1 - L_.Line)) * L / std::max(V0, 14.); } // the hard shoulder is for getting past when there is no other way, not for driving on; unless whoever they are after is on it
					LegOf G{Sa, L, Ra, D, Ta, Va, Top, Bend, (D / L - Sl) * (K ? 1.25 : 1.6) / L, 0, 0, 0, false}; Leg(G, Near, false); double Vb = G.Vb, Tb = G.Tb; const double One = G.Cost; double Extra = One;
					if (G.bCrash) { Leg(G, Near, true); if (G.Cost < One) { Extra = G.Cost; Vb = G.Vb; Tb = G.Tb; } } // no way through at full speed: perhaps on the brakes
					Cost += Extra; Cost += Tb - Ta;
					if (K == N - 1) { Cost += std::max(0., Top - Vb) * .035; for (int P = 0; P < Count; P++) { const Other& O = Seen[size_t(P)]; if (O.Vs > -3 || std::abs(Rb - O.R) > O.Hw + Hw + .4) continue; const double Left = O.S + O.Vs * Tb - S1; if (Left > 0 && Left < 100) Cost += 3 * (1 - Left / 130); } }
					if (Cost < Gcost[B]) { Gcost[B] = Cost; Gt[B] = Tb; Gv[B] = Vb; Gslope[B] = D / L; Gfrom[B] = I; }
				}
				if (K == N - 1 && Gcost[B] < Least) { Least = Gcost[B]; Win = J; }
			}
		}
		// Back from the best place at the last gate to the first, and a smooth line through them.
		std::array<double, 12> Pr{}, Ps{}, Pm{}; Ps[0] = S0; Pr[0] = R0; if (Win < 0) { for (size_t I = 0; I < size_t(Q.N); I++) R[I] = Clamp(R0, Q.Lo[I] + Keep, Q.Hi[I] - Keep); Old.N = 0; return; }
		for (int K = N - 1, J = Win; K >= 0; K--) { const size_t A = size_t(K * Wide + J); Ps[size_t(K + 1)] = Gs[size_t(K)]; Pr[size_t(K + 1)] = Gr[A]; J = Gfrom[A]; }
		const size_t Nz = size_t(N); Pm[0] = Slope0; for (size_t K = 1; K < Nz; K++) { const double A = (Pr[K] - Pr[K - 1]) / (Ps[K] - Ps[K - 1]), B = (Pr[K + 1] - Pr[K]) / (Ps[K + 1] - Ps[K]); Pm[K] = A * B > 1e-12 ? (A + B) / 2 : 0; } Pm[Nz] = 0;
		for (size_t I = 0, K = 0; I < size_t(Q.N); I++)
		{
			const double S = Q.S[I]; if (S <= S0) { R[I] = R0 + Slope0 * (S - S0); continue; }
			if (S >= Ps[Nz]) { const double U = std::min(1., (S - Ps[Nz]) / (Far * .3)); R[I] = Mix(Pr[Nz], Clamp(Q.Line[I], Q.Lo[I] + Keep, Q.Hi[I] - Keep), U * U * (3 - 2 * U)); continue; }
			while (K < Nz - 1 && Ps[K + 1] < S) K++;
			const double L = Ps[K + 1] - Ps[K], U = (S - Ps[K]) / L, U2 = U * U, U3 = U2 * U; R[I] = (2 * U3 - 3 * U2 + 1) * Pr[K] + (U3 - 2 * U2 + U) * Pm[K] * L + (3 * U2 - 2 * U3) * Pr[K + 1] + (U3 - U2) * Pm[K + 1] * L;
		}
		Old.N = N; for (size_t K = 0; K < Nz; K++) { Old.S[K] = Ps[K + 1] - S0; Old.R[K] = Pr[K + 1]; } Old.X = Car.Pos.X; Old.Z = Car.Pos.Z;
	}

	// From one gate to the next: how fast one arrives, when, and what it costs besides time. bSlow tries it on the brakes.
	void PoliceDriver::Leg(LegOf& G, int Near, bool bSlow) const
	{
		const double Sa = G.Sa, L = G.L, Va = G.Va, Ta = G.Ta, S1 = Sa + L, Brake = Stopping(Va); double Cost = 0, Vb = bSlow ? std::sqrt(std::max(4., Va * Va - 1.3 * Brake * L)) : std::min(G.Top, std::sqrt(Va * Va + 2 * std::max(0., Pull(Va)) * Level->Push * L)); if (Vb < Va) Vb = std::max(Vb, std::sqrt(std::max(0., Va * Va - 2 * Brake * L)));
		const double Vm = std::min(Va, G.Top + 4), Need = Vm * Vm * std::abs(G.Bend * .9 + G.Steer), Room = std::max(Hold(Va) * Level->Grip, Vm * Vm * std::abs(G.Bend) * .9); if (Need > Room * (1 + 1e-9)) { const double Over = Need / Room - 1; Cost += Over * 1.6 + (Over > 1.5 ? 4 : 0); Vb = std::min(Vb, Va * std::max(.6, std::sqrt(Room / Need))); }
		double Tb = Ta + L / std::max(1., (Va + Vb) / 2); G.bCrash = false;
		for (int P = 0; P < Near; P++)
		{
			const Other& O = Seen[size_t(Close[size_t(P)])]; bool bHit = false; double By = 9;
			for (int E = 1; E <= 5; E++) { const double U = E / 5., T = Mix(Ta, Tb, U), Rr = G.Ra + G.D * U * U * (3 - 2 * U), Ds = std::abs(Sa + L * U - O.S - O.Vs * T) - O.Hl - Hl, Dr = std::abs(Rr - O.R - O.Vr * std::min(T, 1.2)) - O.Hw - Hw; if (Ds < .8 + std::abs(Va - O.Vs) * .06) { if (Dr < .22) bHit = true; else if (Dr < By) By = Dr; } }
			if (bHit) // behind it, at its speed, if there is room to slow down; otherwise that is a crash
			{
				const double Gap_ = O.S + O.Vs * Ta - Sa - O.Hl - Hl, Vo = std::max(0., O.Vs), Bad = (Crash + std::abs(Va - O.Vs) * .05) * (O.bSoft ? .3 : 1);
				if (O.Vs > -1 && Gap_ > -1) { const double A = (Va * Va - Vo * Vo) / (2 * std::max(.5, Gap_ - 1.5 + Vo * .2)); if (A > Brake * .85) { Cost += Bad; G.bCrash = true; } else Cost += .25; Vb = std::min(Vb, std::max(Vo, 1.5)); Tb = std::max(Tb, Vo > 1 ? (S1 + Hl + O.Hl + 2 + .15 * Vo - O.S) / Vo : Tb + 3); } else { Cost += Bad; G.bCrash = true; }
			}
			else // the closer it is to another car, the less faster than that one it dares to be
			{
				if (By < Level->Margin + .4) Cost += (1 - By / (Level->Margin + .4)) * (.12 + .012 * std::abs(Va - O.Vs));
				const double Most = O.Vs + Nerve(By); if (O.Vs > -1 && !O.bSoft && Vb > Most) Vb = std::max(Most, std::min(Vb, Va - 1.2 * Brake * L / std::max(Va, 5.)));
			}
		}
		G.Vb = Vb; G.Tb = Tb; G.Cost = Cost;
	}
	double PoliceDriver::Sharp(double A, double B) const { double K = 0; for (int I = Ahead.Index(A); I < Ahead.N && Ahead.S[size_t(I)] <= B; I++) if (std::abs(Ahead.K[size_t(I)]) > std::abs(K)) K = Ahead.K[size_t(I)]; return K; }

	// The speed all along the chosen way, also behind whoever is in it.
	void PoliceDriver::Profile(double V0)
	{
		const Route& Q = Ahead; Speeds(R); const int I0 = std::max(0, Q.Index(S0_)); double T = 0, U = V0; bool bSqueezed = false;
		for (size_t I = size_t(I0 + 1); I < size_t(Q.N); I++)
		{
			const double Ds = Q.S[I] - std::max(S0_, Q.S[I - 1]); U = std::min(Cap[I], std::sqrt(U * U + 2 * std::max(0., Pull(U)) * Ds)); T += Ds / std::max(1.5, U); if (T > 5) break;
			bool bDone = false; for (int P = 0; P < Count; P++)
			{
				const Other& O = Seen[size_t(P)]; if (O.bSoft || O.S < S0_ || (O.S - S0_ < (O.Hl + Hl) * .75 && std::abs(O.R - On.R) > (O.Hw + Hw) * .8)) continue;
				const double Gap_ = O.S + O.Vs * T - Q.S[I] - O.Hl - Hl, Side = std::abs(O.R + O.Vr * std::min(T, 1.2) - R[I]), By = Side - O.Hw - Hw; if (O.Vs > -1 && Gap_ < 1 && Gap_ > -2 * (O.Hl + Hl) && By > .15) { const double Most = O.Vs + Nerve(By); if (Most < Cap[I]) { Cap[I] = Most; bSqueezed = true; } }
				if (Gap_ > .6 + U * .1 || Gap_ < -O.Hl - Hl - 2 || Side > O.Hw + Hw + (O.Vs < -3 ? -.05 : .15)) continue;
				const double Vo = std::max(0., O.Vs), From = Q.S[I] - (Vo > 4 ? 1 : 2.4) - Vo * .15; for (size_t J = size_t(I0); J < size_t(Q.N); J++) if (Q.S[J] >= From) Cap[J] = std::min(Cap[J], Vo + std::max(0., Gap_) * .5);
				bDone = true; break;
			}
			if (bDone) { bSqueezed = true; break; }
		}
		if (bSqueezed) Brakes();
		V = Cap;
	}

	// Wheel and pedals.
	const Input& PoliceDriver::Drive(double Dt, const std::vector<Person>& List)
	{
		Input& St = State; const Route& Q = Ahead;
		// Judgement wanders: a good driver is nearly always right, a poor one brakes too late now and then.
		if ((Lap -= Dt) <= 0) { Lap = 1.5 + Rnd() * 3; Judging = 1 + (Rnd() * 2 - .8) * Level->Slip; } Judge += (Judging - Judge) * std::min(1., Dt * 1.5);
		if ((Wait -= Dt) <= 0) { Wait += Level->Think * (Q.N ? 1 : .3 + Rnd()); if (Wait < 0) Wait = 0; Plan(List); }
		const double Speed = Car.Vel.Length(); if (bLost) { St.Steer = 0; St.Throttle = 0; St.Brake = Car.Speed() > .5 ? .5 : 0; St.bHandbrake = Speed < 1; return St; }
		const Vec &F = Car.Fwd, &Ry = Car.Right; Q.Find(Car.Pos.X, Car.Pos.Z, On, std::max(0, std::max(On.I, 0) - 3), std::min(Q.N - 1, std::max(On.I, 0) + 14)); Turn = std::atan2(On.Dx * F.Z - On.Dz * F.X, On.Dx * F.X + On.Dz * F.Z); bAimed = true; St.bHandbrake = false;
		if (Aim.Back != 0 && std::abs(Turn) < .7 && Car.Speed() < 2) // backwards along the road to someone standing behind, as far as there is room
		{
			const double Lean = Clamp((On.R - Aim.R.value_or(0)) * .1, -.25, .25), Room = Aim.Back - std::max(0., -Car.Speed()) * .8; St.Steer = Clamp((Turn - Lean) * 2, -1, 1); St.Throttle = 0; St.Brake = Room > .5 && !Blocked(-Car.S.Length / 2 - 1.5) ? Car.Speed() < -Clamp(Room * .8, 1, 6) ? 0 : .7 : 0; if (St.Brake == 0 && Car.Speed() < -.5) St.Throttle = .5;
			if (Room <= .5 && Speed < 1) St.bHandbrake = true;
			Away = 0; return St;
		}
		if (Free(Dt, Speed)) return St;
		const double L = Clamp(3.2 + Speed * .3, 4.5, 26), S = On.S + L; const size_t I = size_t(Q.Index(S)); const double U = Clamp((S - Q.S[I]) / std::max(.5, Q.S[I + 1] - Q.S[I]), 0, 1.5), U1 = std::min(1., U), Rr = Mix(R[I], R[I + 1], U1), X = Mix(Q.X[I], Q.X[I + 1], U) - Mix(Q.Dz[I], Q.Dz[I + 1], U1) * Rr - Car.Pos.X, Z = Mix(Q.Z[I], Q.Z[I + 1], U) + Mix(Q.Dx[I], Q.Dx[I + 1], U1) * Rr - Car.Pos.Z;
		// From where it is on to where it wants to be along a circle; going sideways a little, it goes by the way it moves, not by where the nose points.
		const double Side = X * Ry.X + Z * Ry.Z, Front = X * F.X + Z * F.Z, Slide = Speed > 5 ? Clamp(Car.Beta, -.3, .3) : 0, Angle = std::atan2(Side, Front) - Slide * .5, Bend = 2 * std::sin(Clamp(Angle, -1.4, 1.4)) / std::max(3., std::hypot(X, Z)); Wheel(Bend, Speed);
		const double Near = std::max(3., Speed * .22); const int J = Q.Index(On.S + Near); Want = Mix(V[size_t(J)], V[size_t(std::min(Q.N - 1, J + 1))], .5); const double Ease = (Want * Want - Speed * Speed) / (2 * Near), A = Want < 4 && Speed > Want + .4 ? std::min(Ease, -2 - (Speed - Want) * 2.2) : Ease, Used = Clamp(Speed * Speed * std::abs(Bend) / Hold(Speed), 0, 1);
		if (A >= -.6) { const double P = Pull(Speed); St.Throttle = Clamp(A / std::max(1., P) + .12, 0, 1) * Level->Push * (A < 0 ? .3 : 1) * std::min(1., 1.25 - Used * Used * .75); if (A > P) St.Throttle = Level->Push * std::min(1., 1.3 - Used * Used * .7); St.Brake = 0; if (std::abs(Car.Beta) > .16 && Speed > 8) St.Throttle *= .35; }
		else { St.Throttle = 0; St.Brake = Clamp(-A / Stopping(Speed), .05, 1); if (Car.Gear < 0) { St.Brake = 0; St.Throttle = .4; } }
		if (Want < .4 && Speed < .8) { St.Throttle = 0; St.Brake = 0; St.bHandbrake = true; }
		return St;
	}
	// The wheel, as a share of the lock the car allows at this speed, so that it goes round a bend of this sharpness. What is missing is made up by how fast the car really turns.
	void PoliceDriver::Wheel(double Bend, double Speed)
	{
		const CarSpec& Q = Car.S; const double Lock = Clamp(std::atan(Q.Wheelbase * Mu * World.Slick() * Gravity * 1.05 / std::max(Speed * Speed, 1.)) + .199, 0, Q.SteerLock), X = Clamp(Speed * Speed * Bend / Hold(Speed), -1.1, 1.1), Wheels = std::atan(Bend * Q.Wheelbase) + .06 * Sign(X) * std::pow(std::abs(X), 1.6) * std::min(1., Speed / 14), Turns = -Car.Ang.Y, Most = Hold(Speed) / std::max(Speed, 3.), Wants = Clamp(Bend * Speed, -Most, Most);
		State.Steer = Clamp(Wheels / Lock + (Speed > 3 ? (Wants - Turns) * .28 : 0), -1, 1); if (Speed > 14) State.Steer = Clamp(State.Steer, -.75, .75);
	}

	// Getting out of trouble: turning round, backing off a wall, coming back after a spin. True while it is busy with that.
	bool PoliceDriver::Free(double Dt, double Speed)
	{
		Input& St = State; const double E = Turn, Far = std::abs(E), Lo = Ahead.At(Ahead.Lo, On.S), Hi = Ahead.At(Ahead.Hi, On.S), Half = Car.S.Length / 2; Away = Speed > 1.2 || (Want < 1 && !bTurning) ? 0 : Away + Dt;
		if (Back > 0) // backwards, with the wheel over so that the nose comes round, until there is room in front, no more room behind, or it points the right way
		{
			Back -= Dt; Backed += Dt; const bool bRolls = Car.Speed() < -.4; const double Out = Half + .9 + Speed * Speed / 16, Tail = On.R - std::sin(E) * Out; St.Throttle = 0; St.bHandbrake = false; St.Brake = Car.Speed() < -4.5 ? 0 : Car.Speed() > .6 ? 1 : .75; St.Steer = Clamp(BackTo * 2.5, -1, 1);
			if ((Far < .45 && bTurning) || (Backed > .6 && ((bRolls && (Tail < Lo + .3 || Tail > Hi - .3)) || Blocked(-Out) || (!bRolls && Speed < .3 && Backed > 1.3)))) Back = 0;
			if (Back <= 0) { Back = 0; Away = 0; Rest = .8; } return true;
		}
		Rest = std::max(0., Rest - Dt);
		if (Away > 1.1) { Away = 0; Back = 1.8; Backed = 0; BackTo = Far > .3 ? Sign(E) : Clamp(On.R - (Lo + Hi) / 2, -1, 1) * -.3; return true; } // pushing against something and not moving
		if (Far > (bTurning ? .35 : 1.25))
		{
			if (!bTurning) { bTurning = true; TurnTo = Far > 2.3 ? On.R > (Lo + Hi) / 2 ? 1 : -1 : -Sign(E); } if (Far < 2) TurnTo = -Sign(E); // round the side with more room; the way back is to the left for someone who comes the other way on the right
			St.Steer = TurnTo; St.Throttle = 0; St.Brake = 0; if (Speed > (Level->Gates > 5 ? 13 : 6.5)) { St.Brake = 1; St.Steer = TurnTo * .15; return true; } if (Speed > 6.5 && Far > 1.5) { St.bHandbrake = true; return true; } // too fast to turn: brake first, then swing the tail round if it knows how
			const double Nose = Half + 1 + Speed * Speed / 16, Rr = On.R + std::sin(E) * Nose; if (!(Rest > 0) && ((Rr < Lo + .4 && std::sin(E) < 0) || (Rr > Hi - .4 && std::sin(E) > 0) || Blocked(Nose))) { Back = 3; Backed = 0; BackTo = -TurnTo; St.Brake = 1; return true; }
			St.Throttle = Speed < 4.5 ? .6 : Speed < 6 ? .2 : 0; if (Car.Gear < 0) St.Throttle = .6; return true;
		}
		bTurning = false; return false;
	}
	bool PoliceDriver::Blocked(double Nose) const { const double S = On.S + std::cos(Turn) * Nose, Rr = On.R + std::sin(Turn) * Nose; for (int Q = 0; Q < Count; Q++) { const Other& O = Seen[size_t(Q)]; if (std::abs(O.S - S) < O.Hl + .8 && std::abs(O.R - Rr) < O.Hw + .8 && std::abs(O.Vs) < 3) return true; } return false; }
}
