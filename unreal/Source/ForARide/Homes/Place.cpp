#include "Homes/Place.h"
#include <sstream>

namespace Ride::Homes
{
	static Vec PlaceTurned(const Vec& P, double Yaw) { const double C = std::cos(Yaw), S = std::sin(Yaw); return {P.X * C + P.Z * S, P.Y, P.Z * C - P.X * S}; }
	// A ramp whose ends bend softly into the level, so that no nose or belly touches: a parabola, a straight, a parabola.
	double Plan::Floor::At(double X, double Z, double Ends) const
	{
		if (!Along) return Y; const double T = Clamp(Along == 1 ? (X - X0) / (X1 - X0) : (Z - Z0) / (Z1 - Z0), 0, 1); if (Ends <= 0) return Y + (To - Y) * T;
		const double K = 1 / (1 - Ends), S = T < Ends ? K * T * T / (2 * Ends) : T > 1 - Ends ? 1 - K * (1 - T) * (1 - T) / (2 * Ends) : K * (T - Ends / 2); return Y + (To - Y) * S;
	}
	std::optional<Plan> Plan::Read(const std::string& Text)
	{
		Plan P; std::istringstream In(Text); std::string W; const auto Box = [&In](Floor& F) { In >> F.X0 >> F.X1 >> F.Z0 >> F.Z1; }; bool bLot = false; int Part = -1; uint32_t Only = 0;
		while (In >> W)
		{
			Floor F; if (W == "front") In >> P.Front; else if (W == "floor") { Box(F); In >> F.Y; F.To = F.Y; P.Floors.push_back(F); } else if (W == "steps" || W == "drive") { Box(F); In >> F.Y >> F.To >> F.Along; (W == "steps" ? P.Floors : P.Drives).push_back(F); }
			else if (W == "wall") { Wall A; In >> A.X >> A.Z >> A.Ux >> A.Uz >> A.A >> A.B >> A.Low >> A.High; A.Part = Part; A.Only = Only; P.Walls.push_back(A); } else if (W == "when") { std::string Name, Rest; In >> Name; std::getline(In, Rest); Part = -1; Only = 0; for (int I = 0; I < int(Homes::Part::Count); I++) if (Name == IdOf(Homes::Part(I))) Part = I; if (Part >= 0) { std::istringstream C(Rest); for (std::string Q; C >> Q;) for (size_t I = 0; I < ChoicesOf(Homes::Part(Part)).size(); I++) if (Q == ChoicesOf(Homes::Part(Part))[I].Id) Only |= 1u << I; } else if (Name != "none") return {}; } else if (W == "door") { Door D; In >> D.Is >> D.X >> D.Z >> D.Ux >> D.Uz >> D.A >> D.Low >> D.High; D.B = .05; if (D.Is < 0 || D.Is > Lower) return {}; P.Doors.push_back(D); }
			else if (W == "platform") { Box(F); In >> F.Y >> F.To; P.Platform = F; } else if (W == "pool") { Box(F); In >> F.Y; P.Pool = F; } else if (W == "garden") { Box(F); In >> F.Y; P.Garden = F; } else if (W == "spot") { Spot S; int L = 0, T = 0; In >> S.X >> S.Z >> S.Yaw >> L >> T; S.bCanLift = L != 0; S.bCanTurn = T != 0; P.Spots.push_back(S); }
			else if (W == "room") { Room R; In >> R.Name; Box(R); In >> R.Y; P.Rooms.push_back(R); } else if (W == "entry" || W == "park") { Stood S; In >> S.X >> S.Z >> S.Yaw; S.Yaw *= Pi / 180; if (W == "entry") P.Entry = S; else P.Guests.push_back(S); } else if (W == "keep") { Box(P.Lot); bLot = true; } else if (W == "dig" || W == "tower") { double No; for (int I = 0; I < 5; I++) In >> No; } else return {}; // the last two are for the land and the models
			if (!In) return {};
		}
		if (!bLot || P.Drives.empty() || P.Spots.empty() || P.Doors.size() > 16) return {}; return P;
	}

	static double PlaceRound(const Plan& P) { double R = 0; for (const double X : {P.Lot.X0, P.Lot.X1}) for (const double Z : {P.Lot.Z0, P.Lot.Z1}) R = std::max(R, std::hypot(X, Z)); for (const auto& D : P.Drives) for (const double X : {D.X0, D.X1}) for (const double Z : {D.Z0, D.Z1}) R = std::max(R, std::hypot(X, Z)); return R; }
	Leaf LeafAt(double Open, int Nr, double High)
	{
		static constexpr double Bend = .5; const double Tall = High / Panels; const auto On = [High](double S, double& Up, double& In) { const double A = (S - High) / Bend; if (A <= 0) { Up = S; In = 0; } else if (A < Pi / 2) { Up = High + Bend * std::sin(A); In = Bend * (1 - std::cos(A)); } else { Up = High + Bend; In = Bend + S - High - Bend * Pi / 2; } }; // straight up, round the bend, and back
		Leaf L; const double S = Nr * Tall + Clamp(Open, 0, 1) * High; double Up, In; On(S, L.Up, L.In); On(S + Tall, Up, In); L.Tip = std::atan2(In - L.In, Up - L.Up) / (Pi / 2); return L;
	}

	Site::Site(const Plan& P, Kind K, int Nr, Vec Where, double Turned_) : Is(P), Of(K), Lot(Nr), At(Where), Yaw(Turned_), Round(PlaceRound(P)), Open(P.Doors.size()), Up(P.Spots.size()), Turn(P.Spots.size()), Spun(P.Spots.size()), Usual(Home::New(K).Done), U(PlaceTurned({1, 0, 0}, Turned_)), V(PlaceTurned({0, 0, 1}, Turned_)), Moves(P.Spots.size()), Shuts(P.Doors.size()) { if (P.Platform) Deck = P.Platform->Y; for (size_t I = 0; I < Turn.size(); I++) if (P.Spots[I].bCanTurn) Turn[I] = P.Spots[I].Yaw; }
	Vec Site::ToWorld(const Vec& P) const { return {At.X + U.X * P.X + V.X * P.Z, At.Y + P.Y, At.Z + U.Z * P.X + V.Z * P.Z}; }
	Vec Site::ToHouse(const Vec& W) const { const double X = W.X - At.X, Z = W.Z - At.Z; return {X * U.X + Z * U.Z, W.Y - At.Y, X * V.X + Z * V.Z}; }

	// ---- the ground
	bool Site::Under(double X, double Z, double& H) const
	{
		const Vec P = ToHouse({X, H, Z}); double Best = -1e9; const auto Try = [&](double Y) { if (Y <= P.Y + .6 && Y > Best) Best = Y; }; for (const auto& F : Is.Floors) if (F.In(P.X, P.Z)) Try(F.At(P.X, P.Z)); if (Is.Platform && Is.Platform->In(P.X, P.Z, .12)) Try(Deck);
		if (Best < -1e8) return false; if (double L; Level(X, Z, L) && L - At.Y <= P.Y + .6 && L - At.Y > Best) return false; H = At.Y + Best; return true;
	}
	bool Site::Level(double X, double Z, double& H) const
	{
		const Vec P = ToHouse({X, 0, Z}); if (Is.Platform && Is.Platform->In(P.X, P.Z, .12)) { H = At.Y + Deck; return true; }
		bool bOn = false; double Y = 0; for (const auto& D : Is.Drives) if (D.In(P.X, P.Z)) { const double L = D.At(P.X, P.Z, .18); Y = bOn ? std::min(Y, L) : L; bOn = true; } if (bOn) H = At.Y + Y; return bOn;
	}

	// ---- walls
	void Site::Put(const Plan::Wall& W, double Hx, double Hz, double Reach, std::vector<Solid>& Out) const
	{
		const double Dx = Hx - W.X, Dz = Hz - W.Z, A = std::abs(Dx * W.Ux + Dz * W.Uz) - W.A, B = std::abs(Dz * W.Ux - Dx * W.Uz) - W.B; if (std::hypot(std::max(0., A), std::max(0., B)) >= Reach) return;
		const Vec M = ToWorld({W.X, 0, W.Z}), D = U * W.Ux + V * W.Uz; Out.push_back({M.X, M.Z, D.X, D.Z, W.A, W.B});
	}
	double Site::GarageFloor(const Spot& S) const { double Y = 0; for (const auto& D : Is.Drives) if (D.In(S.X, S.Z) && !D.Along) Y = D.Y; return Y; }
	bool Site::Stands(int Nr) const { return Has && Nr >= 0 && size_t(Nr) < Has->Garage.size() && size_t(Nr) < Is.Spots.size() && !Has->Garage[size_t(Nr)].Car.empty() && !Out_(Has->Garage[size_t(Nr)].Car); }
	std::vector<Plan::Wall> Site::Parked(bool bTight) const // the cars that stand there, the posts of the lifts and the car on them. bTight: for people, who may come close
	{
		std::vector<Plan::Wall> Out; if (!Has) return Out; for (size_t I = 0; I < Is.Spots.size() && I < Has->Garage.size(); I++)
		{
			const auto& S = Is.Spots[I]; const Homes::Parked& P = Has->Garage[I]; const double Y = GarageFloor(S), Look = S.bCanTurn && P.On == Stand::Turntable ? Turn[I] : S.Yaw; const Vec D = PlaceTurned({0, 0, 1}, Look), Side = PlaceTurned({1, 0, 0}, Look); const bool bUnder = !P.Under.empty() && !Out_(P.Under);
			const auto Box = [&](double Sx, double Sz, double A, double B, double Low, double High) { Plan::Wall W; W.X = S.X + Side.X * Sx + D.X * Sz; W.Z = S.Z + Side.Z * Sx + D.Z * Sz; W.Ux = D.X; W.Uz = D.Z; W.A = A; W.B = B; W.Low = Low; W.High = High; Out.push_back(W); };
			if (P.On == Stand::Lift) for (const double Sx : {-1.38, 1.38}) for (const double Sz : {-1.5, 1.5}) Box(Sx, Sz, .09, .09, Y, Y + 2.4); // four posts
			if (Stands(int(I))) Box(0, 0, bTight ? 2.2 : 2.35, bTight ? .93 : 1, Y + Up[I], Y + Up[I] + 1.25); if (bUnder) Box(0, 0, bTight ? 2.2 : 2.35, bTight ? .93 : 1, Y, Y + 1.25);
		}
		for (const Outer& W : Outside()) { const Vec P = ToHouse(W.At), D = PlaceTurned({0, 0, 1}, W.Yaw - Yaw); Plan::Wall B; B.X = P.X; B.Z = P.Z; B.Ux = D.X; B.Uz = D.Z; B.A = bTight ? 2.2 : 2.35; B.B = bTight ? .93 : 1; B.Low = P.Y; B.High = P.Y + 1.25; Out.push_back(B); } return Out;
	}
	std::vector<Site::Outer> Site::Outside() const { std::vector<Outer> L; if (Has && Of == Kind::Shop) for (const Caller& C : Has->Callers) if (!C.Car.empty() && C.Place < Is.Guests.size()) { const auto& S = Is.Guests[C.Place]; double H = 0; for (const auto& D : Is.Drives) if (D.In(S.X, S.Z) && !D.Along) H = D.Y; L.push_back({ToWorld({S.X, H, S.Z}), std::remainder(Yaw + S.Yaw, 2 * Pi), &C}); } return L; }
	uint32_t Site::Taken(const std::vector<Vec>& Cars) const { uint32_t T = 0; if (Of == Kind::Shop) for (size_t K = 0; K < Is.Guests.size() && K < 32; K++) for (const Vec& C : Cars) if (const Vec P = ToHouse(C); std::hypot(P.X - Is.Guests[K].X, P.Z - Is.Guests[K].Z) < 6) T |= 1u << K; return T; }
	// Those who wait stand before the reception desk; whoever's car is done has gone out to it.
	void Site::Customers()
	{
		static constexpr double Stand_[3][3] = {{-16.7, 5.75, .15}, {-14.7, 5.9, -.35}, {-12.6, 7.1, -.95}}; Guests.clear(); if (!Has || Of != Kind::Shop) return; size_t K = 0; for (const Caller& C : Has->Callers) if (!C.bDone && K < 3) { const auto& S = Stand_[K++]; Guest G; G.At = ToWorld({S[0], .02, S[1]}); G.Yaw = std::remainder(Yaw + S[2], 2 * Pi); G.Seed = C.Seed; G.bGirl = C.bGirl; Guests.push_back(G); }
	}
	void Site::Walls(double X, double Z, double Reach, double Feet, std::vector<Solid>& Out) const
	{
		if (Far(X, Z) > Round + Reach) return; const Vec P = ToHouse({X, Feet, Z}); const auto Hits = [&P](const Plan::Wall& W) { return W.Low < P.Y + 1.72 && W.High > P.Y + .36; };
		for (const auto& W : Is.Walls) if (There(W) && Hits(W)) Put(W, P.X, P.Z, Reach, Out); for (const auto& W : Parked(true)) if (Hits(W)) Put(W, P.X, P.Z, Reach, Out); for (const Guest& G : Guests) if (std::abs(G.At.Y - Feet) < 1 && std::hypot(G.At.X - X, G.At.Z - Z) < Reach + .2) Out.push_back({G.At.X, G.At.Z, 1, 0, .17, .17});
		if (Is.Pool && P.Y < -.35 && P.Y > -3 && Is.Pool->In(P.X, P.Z, Reach)) // its sides, for whoever is in it: without them one walked on under the terrace
		{
			const auto& Q = *Is.Pool; const double Mx = (Q.X0 + Q.X1) / 2, Mz = (Q.Z0 + Q.Z1) / 2, A = (Q.X1 - Q.X0) / 2 + .1, B = (Q.Z1 - Q.Z0) / 2 + .1; const auto Side = [&](double X_, double Z_, double Ux, double Long) { Plan::Wall W; W.X = X_; W.Z = Z_; W.Ux = Ux; W.Uz = 1 - Ux; W.A = Long; W.B = .05; Put(W, P.X, P.Z, Reach, Out); };
			Side(Mx, Q.Z0 - .05, 1, A); Side(Mx, Q.Z1 + .05, 1, A); Side(Q.X0 - .05, Mz, 0, B); Side(Q.X1 + .05, Mz, 0, B);
		}
		for (size_t I = 0; I < Is.Doors.size(); I++)
		{
			const auto& D = Is.Doors[I]; if (!Hits(D)) continue; if (D.Is != Plan::Slides) { if (Open[I] < .75) Put(D, P.X, P.Z, Reach, Out); continue; }
			for (const double E : {-1., 1.}) { Plan::Wall W = D; const double By = E * D.A * (.5 + .94 * Open[I]); W.X += D.Ux * By; W.Z += D.Uz * By; W.A = D.A / 2; Put(W, P.X, P.Z, Reach, Out); } // two leaves of glass, one to each side
		}
	}
	void Site::CarWalls(double X, double Z, double Reach, std::vector<Solid>& Out) const
	{
		if (Far(X, Z) > Round + Reach) return; double H; const double Y = Level(X, Z, H) ? H - At.Y : 0; const Vec P = ToHouse({X, 0, Z}); const auto Hits = [Y](const Plan::Wall& W) { return W.Low < Y + 1.2 && W.High > Y + .3; };
		for (const auto& W : Is.Walls) if (There(W) && Hits(W)) Put(W, P.X, P.Z, Reach, Out); for (const auto& W : Parked(false)) if (Hits(W)) Put(W, P.X, P.Z, Reach, Out); for (size_t I = 0; I < Is.Doors.size(); I++) if (Hits(Is.Doors[I]) && (Is.Doors[I].Is == Plan::Slides || Open[I] < .85)) Put(Is.Doors[I], P.X, P.Z, Reach, Out);
	}

	// ---- what moves
	bool Site::Near_(const Plan::Door& D, const Vec& P, double Ahead, double Wider) const { const double Dx = P.X - D.X, Dz = P.Z - D.Z; return std::abs(Dx * D.Ux + Dz * D.Uz) < D.A + Wider && std::abs(Dz * D.Ux - Dx * D.Uz) < Ahead && P.Y > D.Low - 1.2 && P.Y < D.Low + 2; }
	bool Site::OnDeck(const Vec& W) const { if (!Is.Platform) return false; const Vec P = ToHouse(W); return Is.Platform->In(P.X, P.Z, -.05) && P.Y > Deck - .6 && P.Y < Deck + 3; }
	bool Site::Swings(Vec& W, double& By, double Reach) const
	{
		const Vec P = ToHouse(W); for (size_t I = 0; I < Is.Spots.size(); I++) if (const auto& S = Is.Spots[I]; Spun[I] != 0 && std::hypot(P.X - S.X, P.Z - S.Z) < Reach && std::abs(P.Y - GarageFloor(S)) < 1.5) { const Vec Mid{S.X, P.Y, S.Z}; By = Spun[I]; W = ToWorld(Mid + PlaceTurned(P - Mid, By)); return true; } return false;
	}
	void Site::Step(const std::vector<Body>& About, double Clock, double Dt, bool bRules)
	{
		std::vector<std::pair<Vec, const Body*>> Here; for (const Body& B : About) if (Far(B.At.X, B.At.Z) < Round + 12) Here.push_back({ToHouse(B.At), &B});
		const auto Say = [this](Hears What, const Vec& P) { if (Heard.size() < 32) Heard.push_back({What, ToWorld(P)}); }; const auto Can = [this](const Body& B, May What) { return !Owner || (B.May & uint8_t(What)) != 0; };
		// Garage doors: for the owner's own cars and those of friends who may touch things, a little before they are there; and by the switch.
		if (bRules) for (size_t I = 0; I < Is.Doors.size(); I++) if (const auto& D = Is.Doors[I]; D.Is == Plan::Rolls)
		{
			bool bCome = false, bIn = false; for (const auto& [P, B] : Here) { if (B->bCar && Can(*B, May::Touch) && (B->Speed > .4 || Shuts[I] > 0) && Near_(D, P, 12, .4)) bCome = true; if (Near_(D, P, B->bCar ? 3.4 : .7, .3)) bIn = true; } // nobody is ever shut in the door
			Shuts[I] = bCome ? 3 : std::max(0., Shuts[I] - Dt); const bool bSwitch = (Hand >> I & 1) != 0; const uint16_t Bit = uint16_t(1u << I); if (Shuts[I] > 0 || bSwitch || (bIn && Open[I] > 0)) Want.Doors |= Bit; else Want.Doors &= uint16_t(~Bit);
		}
		Rose = 0; if (Is.Platform)
		{
			// The elevator. A car that has driven on and stands goes to the other end; on foot one presses the button. It comes for whoever waits before its doors with a car. It leaves only behind closed doors.
			const double Low = Is.Platform->Y, High = Is.Platform->To; bool bOn = false, bStill = true, bCar = false; for (const auto& [P, B] : Here) if (Is.Platform->In(P.X, P.Z, -.05) && P.Y > Deck - 1 && P.Y < Deck + 3) { bOn = true; bCar |= B->bCar; bStill &= B->Speed < .35; }
			const bool bAtEnd = std::abs(Deck - (Want.bUp ? High : Low)) < 1e-6; if (bOn && !bWas) bFresh = true; if (!bOn) bFresh = false; bWas = bOn;
			if (bRules && bAtEnd) { Waits = bCar && bFresh && bStill ? Waits + Dt : 0; if (Waits > 1.3) { Want.bUp = !Want.bUp; bFresh = false; Waits = 0; } bool bCalls = false; for (const auto& D : Is.Doors) if (D.Is >= Plan::Upper && (D.Is == Plan::Upper) != Want.bUp) for (const auto& [P, B] : Here) bCalls |= B->bCar && Can(*B, May::Visit) && Near_(D, P, 9, .5) && !OnDeck(B->At); Calls = bCalls && !bOn ? Calls + Dt : 0; if (Calls > .8) { Want.bUp = !Want.bUp; Calls = 0; } }
			const double Goal = Want.bUp ? High : Low; bool bShut = true; for (size_t I = 0; I < Is.Doors.size(); I++) if (Is.Doors[I].Is >= Plan::Upper) bShut &= Open[I] <= 0;
			if (std::abs(Deck - Goal) > 1e-6)
			{
				if (bShut || bGoing) { if (!bGoing) { bGoing = true; Fast = 0; Say(Hears::DeckStarts, {Is.Platform->X0, Deck, Is.Platform->Z0}); } const double Left = std::abs(Goal - Deck); Fast = std::min({Fast + 2.2 * Dt, DeckFast, std::sqrt(2 * 2.2 * Left) + .02}); const double By = std::min(Left, Fast * Dt) * Sign(Goal - Deck); Deck += By; Rose = By; if (std::abs(Goal - Deck) < 1e-4) { Rose += Goal - Deck; Deck = Goal; } }
			}
			if (std::abs(Deck - Goal) <= 1e-6 && bGoing) { bGoing = false; Fast = 0; Say(Hears::DeckStops, {Is.Platform->X0, Deck, Is.Platform->Z0}); } if (bRules) Want.Level = float((Deck - Low) / (High - Low));
			else if (const double Told = Low + (High - Low) * double(Want.Level); !bOn && !bGoing && std::abs(Told - Deck) > 3 && std::abs(Told - Goal) < .5) Deck = Goal; // somebody who has just come: it is there already
		}
		for (size_t I = 0; I < Is.Doors.size(); I++)
		{
			const auto& D = Is.Doors[I]; bool bOpens = false; double In_ = 1, Out_ = 1.4; if (D.Is == Plan::Slides) { Out_ = 1.3; for (const auto& [P, B] : Here) bOpens |= !B->bCar && Can(*B, May::Visit) && Near_(D, P, 2.3, .5); }
			else if (D.Is == Plan::Rolls) { bOpens = (Want.Doors >> I & 1) != 0; In_ = 2.8; Out_ = 3.6; } else { const double Y = D.Is == Plan::Upper ? Is.Platform->To : Is.Platform->Y; if (std::abs(Deck - Y) < 1e-6 && !bGoing && Want.bUp == (D.Is == Plan::Upper)) for (const auto& [P, B] : Here) bOpens |= Can(*B, May::Visit) && Near_(D, P, B->bCar ? 11 : 7, .6); In_ = 1.6; Out_ = 1.6; } // while one waits before it or stands in it
			if (D.Is >= Plan::Upper && !bOpens && Open[I] > 0) for (const auto& [P, B] : Here) if (Near_(D, P, B->bCar ? 2.6 : .5, .2)) bOpens = !OnDeck(B->At) || bOpens;
			const double Was = Open[I]; Open[I] = Clamp(Was + (bOpens ? Dt / In_ : -Dt / Out_), 0, 1); if ((bOpens && Was <= 0) || (!bOpens && Was >= 1)) Say(D.Is == Plan::Rolls ? bOpens ? Hears::GarageOpens : Hears::GarageShuts : Hears::DoorSlides, {D.X, D.Low + 1, D.Z});
		}
		for (size_t I = 0; I < Is.Spots.size(); I++)
		{
			const Homes::Parked* P = Has && I < Has->Garage.size() ? &Has->Garage[I] : nullptr; const double Goal = P && P->On == Stand::Lift ? LiftHigh * Clamp(P->Up, 0, 1) : 0, Was = Up[I]; Up[I] += Has && Had == Owner ? Clamp(Goal - Was, -.16 * Dt, .16 * Dt) : Goal - Was; /* whoever has just come finds it where it is */ const bool bMoves = Up[I] != Goal; const Vec W{Is.Spots[I].X, GarageFloor(Is.Spots[I]) + 1, Is.Spots[I].Z}; if (bMoves != Moves[I]) { Moves[I] = bMoves; Say(bMoves ? Hears::LiftStarts : Hears::LiftStops, W); } // twelve seconds, as real ones take
			if (const double Before = Turn[I]; Is.Spots[I].bCanTurn) { Turn[I] = Is.Spots[I].Yaw + (P && P->On == Stand::Turntable ? std::fmod(P->Turn / 60 * Clock, 1) * 2 * Pi : 0); const double By = std::remainder(Turn[I] - Before, 2 * Pi); Spun[I] = std::abs(By) < .05 ? By : 0; /* a leap is the clock of a room one has just come into */ }
		}
		if (!Want.bParty) Customers(); else if (const Look Now = Wearing(); Guests.empty() || Now.Of != Dressed.Of) { Dressed = Now; Guests = Invite(9); } // they make way when the furniture is changed
		Had = Has ? Owner : 0;
	}

	// ---- what one can do
	Vec Site::SpotPlace(int Nr) const { const Spot& S = Is.Spots[size_t(Nr)]; return ToWorld({S.X, GarageFloor(S), S.Z}); }
	double Site::SpotYaw(int Nr) const { return std::remainder(Yaw + (Is.Spots[size_t(Nr)].bCanTurn ? Turn[size_t(Nr)] : Is.Spots[size_t(Nr)].Yaw), 2 * Pi); }
	int Site::SpotAt(const Vec& Car) const { const Vec P = ToHouse(Car); for (size_t I = 0; I < Is.Spots.size(); I++) if (const auto& S = Is.Spots[I]; std::hypot(P.X - S.X, P.Z - S.Z) < 1.5 && std::abs(P.Y - GarageFloor(S)) < 1.5 && !Stands(int(I))) return int(I); return -1; }
	const Plan::Room* Site::RoomAt(const Vec& W) const { const Vec P = ToHouse(W); for (const auto& R : Is.Rooms) if (R.In(P.X, P.Z, 0) && P.Y > R.Y - .5 && P.Y < R.Y + 3.2) return &R; return nullptr; }
	int Site::Before(const Vec& Feet, double Look) const // the place with a stand or a car one looks at from close by
	{
		if (!Has || Far(Feet.X, Feet.Z) > Round) return -1; const Vec P = ToHouse(Feet), Way = PlaceTurned({0, 0, -1}, Look - Yaw); int Best = -1; double Least = 3.1;
		for (size_t I = 0; I < Is.Spots.size() && I < Has->Garage.size(); I++) { const auto& S = Is.Spots[I]; const double Dx = S.X - P.X, Dz = S.Z - P.Z, L = std::hypot(Dx, Dz); if (std::abs(P.Y - GarageFloor(S)) < .6 && L < Least && (L < .3 || Dx * Way.X + Dz * Way.Z > .55 * L)) { Least = L; Best = int(I); } } return Best;
	}
	Site::Work Site::WorkOn(int Nr, bool bUnder) const
	{
		Work W; if (!Has || Nr < 0 || size_t(Nr) >= Has->Garage.size() || size_t(Nr) >= Is.Spots.size()) return W; const Homes::Parked& C = Has->Garage[size_t(Nr)]; const std::string& Id = bUnder ? C.Under : C.Car; if (Id.empty() || Out_(Id)) return W;
		const double High = bUnder ? 0 : Up[size_t(Nr)]; W = {Nr, bUnder, High > 1.2, Id, SpotPlace(Nr) + Vec{0, High, 0}, SpotYaw(Nr)}; return W;
	}
	Site::Work Site::WorkAt(const Vec& Feet, double Look) const { const int Nr = Before(Feet, Look); if (Nr >= 0 && Up[size_t(Nr)] > 1.2) if (const Work W = WorkOn(Nr, true); W.Nr >= 0) return W; return WorkOn(Nr, false); } // of two on a lift the one that stands on the floor
	// Where a line first meets a box on the floor, 0 to 1; past 1 for not at all.
	static double PlaceMeets(const Plan::Wall& W, const Vec& A, const Vec& B, double More)
	{
		const Vec D = B - A; double In = 0, Out = 1; const auto Slab = [&](double At, double Way, double Half) { if (std::abs(Way) < 1e-9) { if (std::abs(At) > Half) Out = -1; return; } const double T0 = (-Half - At) / Way, T1 = (Half - At) / Way; In = std::max(In, std::min(T0, T1)); Out = std::min(Out, std::max(T0, T1)); };
		const double X = A.X - W.X, Z = A.Z - W.Z; Slab(X * W.Ux + Z * W.Uz, D.X * W.Ux + D.Z * W.Uz, W.A + More); Slab(Z * W.Ux - X * W.Uz, D.Z * W.Ux - D.X * W.Uz, W.B + More); Slab(A.Y - (W.Low + W.High) / 2, D.Y, (W.High - W.Low) / 2 + More); return In <= Out ? In : 2;
	}
	double Site::Free(const Vec& From, const Vec& To) const
	{
		const Vec A = ToHouse(From), B = ToHouse(To); double T = 1; for (const auto& W : Is.Walls) if (There(W)) T = std::min(T, PlaceMeets(W, A, B, .12)); for (size_t I = 0; I < Is.Doors.size(); I++) if (Is.Doors[I].Is == Plan::Slides || Open[I] < .9) T = std::min(T, PlaceMeets(Is.Doors[I], A, B, .12)); return T;
	}
	std::vector<int> Site::Between(const Vec& From, const Vec& To, int Not) const
	{
		std::vector<int> All; const Vec A = ToHouse(From), B = ToHouse(To); for (size_t I = 0; I < Is.Spots.size(); I++) { const auto& S = Is.Spots[I]; Plan::Wall W; const Vec D = PlaceTurned({0, 0, 1}, S.bCanTurn ? Turn[I] : S.Yaw); W.X = S.X; W.Z = S.Z; W.Ux = D.X; W.Uz = D.Z; W.A = 2.4; W.B = 1.05; W.Low = GarageFloor(S); W.High = W.Low + 3.3; if (int(I) != Not && PlaceMeets(W, A, B, .35) <= 1) All.push_back(int(I)); } return All;
	}
	Site::Offer Site::Near(const Vec& Feet, double Look, bool bMine) const
	{
		if (Far(Feet.X, Feet.Z) > Round) return {}; const Vec P = ToHouse(Feet), Way = PlaceTurned({0, 0, -1}, Look - Yaw); const auto Sees = [&](double X, double Z, double Within, double Least) { const double Dx = X - P.X, Dz = Z - P.Z, L = std::hypot(Dx, Dz); return L < Within && (L < .3 || Dx * Way.X + Dz * Way.Z > Least * L); }; const bool bTouch = bMine || !Owner || (MayDo & uint8_t(May::Touch));
		if (OnDeck(Feet) && !bGoing) return {Does::Ride, 0, Want.bUp};
		if (Is.Platform && (bTouch || (MayDo & uint8_t(May::Visit)))) for (const auto& D : Is.Doors) if (D.Is >= Plan::Upper && Near_(D, P, 2.6, .8) && std::abs(Deck - (D.Is == Plan::Upper ? Is.Platform->To : Is.Platform->Y)) > .1 && !bGoing) return {Does::Call, D.Is, false};
		const int Best = Before(Feet, Look);
		if (Best >= 0)
		{
			const Homes::Parked& C = Has->Garage[size_t(Best)]; const bool bDrives = Owner && (bMine || ((MayDo & uint8_t(May::Drive)) && !bJob(C.Car))) && Up[size_t(Best)] < .02 && C.Under.empty() && Stands(Best); const Spot& S = Is.Spots[size_t(Best)]; const Vec D = PlaceTurned({0, 0, 1}, S.bCanTurn ? Turn[size_t(Best)] : S.Yaw); const double Along = std::abs((P.X - S.X) * D.X + (P.Z - S.Z) * D.Z);
			if (C.On == Stand::Lift && bTouch && C.Under.empty() && (Along > 1.2 || !bDrives)) return {Does::Lift, Best, C.Up > .5}; if (bDrives) return {Does::Take, Best, false}; // at its doors one gets in, at its ends one works the lift
		}
		if (bTouch) for (size_t I = 0; I < Is.Doors.size(); I++) if (const auto& D = Is.Doors[I]; D.Is == Plan::Rolls && Near_(D, P, 2.4, .2) && Sees(D.X, D.Z, D.A + 2.4, .3)) return {Does::Garage, int(I), Open[I] > .5};
		if (bMine && Owner && Of == Kind::Shop) { if (!Want.bParty) for (size_t K = 0; K < Guests.size(); K++) if (const Vec G = ToHouse(Guests[K].At); std::abs(G.Y - P.Y) < .6 && Sees(G.X, G.Z, 1.7, .6)) return {Does::Desk, int(K) + 1, false}; if (std::abs(P.Y) < .6 && Sees(Clamp(P.X, -17.8, -13.8), 4.35, 1.9, .3)) return {Does::Desk, 0, false}; }
		if (bMine && Owner) if (const Plan::Room* const R = RoomAt(Feet); R && R->Name == "living") return {Does::Party, 0, Want.bParty};
		if (!Owner && std::hypot(P.X - Is.Entry.X, P.Z - Is.Entry.Z) < 4) return {Does::Buy, 0, false}; return {};
	}
	Site::Offer Site::Second(const Vec& Feet, bool bMine) const { return Want.bParty && Owner && Far(Feet.X, Feet.Z) < Round && (bMine || (MayDo & uint8_t(May::Touch))) && RoomAt(Feet) ? Offer{Does::Song, 0, false} : Offer(); }

	// ---- a party
	Vec Site::Speakers() const { for (const auto& R : Is.Rooms) if (R.Name == "living") return ToWorld({(R.X0 + R.X1) / 2, R.Y + 1.6, (R.Z0 + R.Z1) / 2}); return At; }
	Look Site::Festive() const { Look L = Wearing(); if (!Want.bParty || !Homes::Has(Of, Part::Pool)) return L; const auto& C = ChoicesOf(Part::Pool); for (size_t K = 0; K < C.size(); K++) if (std::string(C[K].Id) == "color") L.Of[size_t(Part::Pool)] = uint8_t(K); return L; }
	std::vector<Site::Guest> Site::Invite(size_t Most) const
	{
		std::vector<Guest> All; std::vector<Vec> Rings; uint32_t Seed = uint32_t(Lot) * 7919u + uint32_t(Of) * 104729u + 5u; const auto Luck = [&Seed] { Seed = Seed * 1664525u + 1013904223u; return double(Seed >> 8) / 16777216.; };
		const auto Fine = [this](const Vec& P, double Room) { const Vec W = ToWorld(P); double H = W.Y; if (!Under(W.X, W.Z, H) || std::abs(H - W.Y) > .12) return false; std::vector<Solid> Near; Walls(W.X, W.Z, Room, W.Y, Near); if (!Near.empty()) return false; for (const auto& D : Is.Doors) if (Near_(D, P, 1.5, .5)) return false; return std::hypot(P.X - Is.Entry.X, P.Z - Is.Entry.Z) > 1.5; };
		for (const char* const Name : {"living", "terrace", "living"}) for (const auto& R : Is.Rooms) if (R.Name == Name) for (int Try = 0, Here = 0; Try < 260 && Here < 2 && All.size() < Most; Try++)
		{
			const Vec M{Mix(R.X0 + 1, R.X1 - 1, Luck()), R.Y, Mix(R.Z0 + 1, R.Z1 - 1, Luck())}; const int N = Luck() < .5 && Most - All.size() >= 3 ? 3 : 2; const double A0 = Luck() * 2 * Pi, Wide = N == 3 ? .62 : .48; if (std::any_of(Rings.begin(), Rings.end(), [&M](const Vec& Q) { return (Q - M).Length() < 2.3; }) || Most - All.size() < 2) continue;
			std::vector<Guest> Ring; for (int K = 0; K < N; K++) { const double A = A0 + K * 2 * Pi / N + (Luck() - .5) * .3; const Vec P{M.X + std::sin(A) * Wide, R.Y, M.Z + std::cos(A) * Wide}; if (!Fine(P, .34) || Free(ToWorld(P + Vec{0, 1.5, 0}), ToWorld(M + Vec{0, 1.5, 0})) < 1) break; Guest G; G.At = ToWorld(P); G.Yaw = std::remainder(Yaw + A + (Luck() - .5) * .35, 2 * Pi); /* facing the middle */ G.bGlass = Luck() < .65; Ring.push_back(G); }
			if (int(Ring.size()) == N) { Rings.push_back(M); All.insert(All.end(), Ring.begin(), Ring.end()); Here++; }
		}
		return All;
	}
	void Site::Do(const Offer& O) { if (O.What == Does::Garage && O.Nr >= 0 && O.Nr < 16) { const uint16_t Bit = uint16_t(1u << O.Nr); if (O.bDown) { Hand &= uint16_t(~Bit); Shuts[size_t(O.Nr) % Shuts.size()] = 0; } else Hand |= Bit; } else if ((O.What == Does::Call || O.What == Does::Ride) && !bGoing && Is.Platform) { Want.bUp = O.What == Does::Call ? O.Nr == Plan::Upper : !O.bDown; bFresh = false; } }

	// ---- all of them
	bool Places::Read(const std::string& Lots_, const std::string& Map, const std::function<std::string(const char*)>& PlanText)
	{
		All.clear(); Streets.clear(); Posts.clear(); std::istringstream Lines(Lots_); std::string Line; X0 = Z0 = 1e9; X1 = Z1 = -1e9; const auto Reaches = [this](double X, double Z, double R) { X0 = std::min(X0, X - R); X1 = std::max(X1, X + R); Z0 = std::min(Z0, Z - R); Z1 = std::max(Z1, Z + R); };
		while (std::getline(Lines, Line))
		{
			std::istringstream In(Line); std::string M, K; In >> M >> K; if (M != Map) continue; if (K == "street") { Street T; In >> T.X >> T.Z >> T.Dx >> T.Dz >> T.Along >> T.Wide >> T.Y0 >> T.Y1; if (!In) return false; Streets.push_back(T); Reaches(T.X, T.Z, T.Along + T.Wide); continue; } if (K == "post") { Solid P; In >> P.X >> P.Z; if (!In) return false; P.Ux = 1; P.A = P.B = .12; Posts.push_back(P); continue; }
			int Nr = -1; Vec P; double Yaw = 0; In >> Nr >> P.X >> P.Y >> P.Z >> Yaw; size_t I = 0; while (I < size_t(Kind::Count) && K != IdOf(Kind(I))) I++; if (!In || I == size_t(Kind::Count) || Nr < 0 || Nr >= Lots::Each) return false; if (!Plans[I]) Plans[I] = Plan::Read(PlanText(IdOf(Kind(I)))); if (!Plans[I]) return false; All.push_back(std::make_unique<Site>(*Plans[I], Kind(I), Nr, P, Yaw)); Reaches(P.X, P.Z, All.back()->Round);
		}
		return true;
	}
	Site* Places::Find(Kind K, int Lot) { for (const auto& S : All) if (S->Of == K && S->Lot == Lot) return S.get(); return nullptr; }
	Site* Places::Nearest(const Vec& P, double Far) { Site* Best = nullptr; for (const auto& S : All) if (const double D = S->Far(P.X, P.Z); D < Far) { Far = D; Best = S.get(); } return Best; }
	bool Places::Level(double X, double Z, double& H) const { if (X < X0 || X > X1 || Z < Z0 || Z > Z1) return false; for (const auto& S : All) if (S->Far(X, Z) < S->Round && S->Level(X, Z, H)) return true; for (const Street& T : Streets) { const double A = (X - T.X) * T.Dx + (Z - T.Z) * T.Dz, B = (Z - T.Z) * T.Dx - (X - T.X) * T.Dz; if (std::abs(A) < T.Along && std::abs(B) < T.Wide) { H = Mix(T.Y0, T.Y1, A / (2 * T.Along) + .5); return true; } } return false; }
	void Places::Walls(double X, double Z, double Reach, std::vector<Solid>& Out) const { if (X < X0 - Reach || X > X1 + Reach || Z < Z0 - Reach || Z > Z1 + Reach) return; for (const auto& S : All) S->CarWalls(X, Z, Reach, Out); for (const Solid& P : Posts) if (std::abs(P.X - X) < Reach + .2 && std::abs(P.Z - Z) < Reach + .2) Out.push_back(P); }
	bool Places::Under(double X, double Z, double& H) const { if (X < X0 || X > X1 || Z < Z0 || Z > Z1) return false; for (const auto& S : All) if (S->Far(X, Z) < S->Round && S->Under(X, Z, H)) return true; return false; }
	void Places::Rooms(double X, double Z, double Reach, double Feet, std::vector<Solid>& Out) const { for (const auto& S : All) S->Walls(X, Z, Reach, Feet, Out); }
}
