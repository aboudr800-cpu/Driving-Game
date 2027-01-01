#include "Shop/Shop.h"
#include <tuple>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <sstream>
#include "Foot/Camera.h"

namespace Ride
{
	static double Ease(double T) { T = Clamp(T, 0, 1); return T * T * (3 - 2 * T); }
	static std::string Money(double D) { char T[32]; std::snprintf(T, sizeof T, "$%.2f", D); return T; }
	constexpr double Pack_ = 11.49, Fire = 1.99, One = 10, Three = 25;

	std::vector<ShopPlace> ReadShops(const std::string& Text)
	{
		std::vector<ShopPlace> All; std::istringstream In(Text); std::string L; while (std::getline(In, L)) { std::istringstream S(L); std::string W; S >> W; if (W == "shop") { ShopPlace P; double T; if (S >> P.Name >> P.X >> P.Y >> P.Z >> T >> P.Half && std::isfinite(P.X + P.Y + P.Z + T)) { P.Turn = T * Pi / 180; All.push_back(P); } } else if (!All.empty() && W == "round") { Round R; if (S >> R.X >> R.Z >> R.R) All.back().Around.push_back(R); } else if (!All.empty() && W == "bin") { Vec V; if (S >> V.X >> V.Y >> V.Z) All.back().Bins.push_back(V); } } return All;
	}

	Shop::Shop(const ShopPlace& Is) : Place(Is), Cs(std::cos(Is.Turn)), Sn(std::sin(Is.Turn))
	{
		const double H = Is.Half, In = H - .28; const auto Box = [&](double X0, double X1, double Y0, double Y1) { Y0 = std::max(Y0, -H - .1); Y1 = std::min(Y1, H + .1); if (Y1 - Y0 < .02) return; const Vec M = ToWorld({(X0 + X1) / 2, (Y0 + Y1) / 2, 0}); Mine.push_back({M.X, M.Z, Cs, Sn, (X1 - X0) / 2, (Y1 - Y0) / 2}); };
		for (const double S : {-1., 1.}) { Box(-4.97, 4.85, S > 0 ? In : -H - .2, S > 0 ? H + .2 : -In); Box(-4.97, -4.60, S > 0 ? .66 : -H, S > 0 ? H : -.66); } // the ends, and the front beside the door
		Box(2.62, 4.85, -4.62, H); Box(2.76, 4.85, -H, -4.62);                                                             // the coolers, and the wall beside them
		for (const auto& B : {std::array{-2.45, -1.65, 1.96, H > 10 ? 5.64 : 5.44}, {.05, .85, -3.24, -.96}, {.05, .85, .96, H > 10 ? 5.64 : 5.44}, {1.25, 1.95, -5.25, -4.55}}) Box(B[0], B[1], B[2], B[3]); if (H > 10) for (const double X : {-2.45, .05}) Box(X, X + .8, 7.16, 9.24); // two rows of low shelves, two metres clear from the door to the cold beer, and the cash machine
		const double End = -(H > 10 ? 10.2 : In); Box(-3.02, -2.18, End, -4.78); Box(-1.02, -.56, End, -5.0); Box(-2.18, -1.02, -5.02, -4.94);                                           // the counter, the shelf behind it, and the little gate between them
		if (H > 10) { Box(-.40, 2.40, -In, -In + .66); Box(-5.8, -4.95, 8.35, 10.25); Box(-5.70, -5.05, -6.35, -4.55); }                       // coffee along the wall; the ice box and the gas bottles outside
		for (const double Y : {-10.6, -7., -3.3, 3.3, 7., 10.6}) if (std::abs(Y) < H) Box(-7.18, -6.62, Y - .29, Y + .29);         // the porch's posts
		for (auto& D : Stock) D.fill(uint8_t(Deep));
		Clerk.At = ToWorld({-1.72, H > 10 ? -6.35 : -5.95, Floor}); Clerk.Yaw = std::atan2(-Turn({-1, 0, 0}).X, -Turn({-1, 0, 0}).Z); Dealer.At = ToWorld({-1.55, H + .74, 0}); Dealer.Yaw = std::atan2(-Turn({-.25, 1, 0}).X, -Turn({-.25, 1, 0}).Z); Dealer.Does = Dealer.Did = Act::Lean; Dealer.bLeans = true; Clerk.Eyes = Clerk.At + Turn({-3, 1, 0}) + Vec{0, 1.5, 0}; Dealer.Eyes = Dealer.At + Turn({-3, 3, 0}) + Vec{0, 1.4, 0};
	}
	Vec Shop::Turn(const Vec& L) const { return {L.X * Cs - L.Y * Sn, L.Z, L.X * Sn + L.Y * Cs}; } Vec Shop::ToWorld(const Vec& L) const { return Turn(L) + Vec{Place.X, Place.Y, Place.Z}; }
	Vec Shop::ToShop(const Vec& W) const { const double Dx = W.X - Place.X, Dz = W.Z - Place.Z; return {Dx * Cs + Dz * Sn, -Dx * Sn + Dz * Cs, W.Y - Place.Y}; }
	bool Shop::Inside(const Vec& W) const { const Vec L = ToShop(W); return L.X > -4.78 && L.X < 4 && std::abs(L.Y) < Place.Half && L.Z > -.5 && L.Z < 3.5; }
	void Shop::Walls(double X, double Z, double Reach, std::vector<Solid>& Out) const
	{
		const Vec L = ToShop({X, Place.Y, Z}); if (std::abs(L.X) > 9 + Reach || std::abs(L.Y) > Place.Half + 2 + Reach) return;
		std::erase_if(Out, [this](const Solid& S) { const Vec M = ToShop({S.X, Place.Y, S.Z}); return std::abs(M.X + 1.2) < .8 && std::abs(M.Y) < .5; }); // the block that keeps cars out
		const auto Near = [&](const Solid& S) { const double Dx = X - S.X, Dz = Z - S.Z, U = std::abs(Dx * S.Ux + Dz * S.Uz) - S.A, V = std::abs(Dz * S.Ux - Dx * S.Uz) - S.B; return std::hypot(std::max(0., U), std::max(0., V)) < Reach; }; for (const Solid& S : Mine) if (Near(S)) Out.push_back(S);
		for (const double S : {-1., 1.}) { const Vec M = ToWorld({-4.72, S * (.32 + .62 * Slid), 0}); const Solid D{M.X, M.Z, Cs, Sn, .05, .32}; if (Near(D)) Out.push_back(D); }
	}
	bool Shop::Under(double X, double Z, double& H) const
	{
		const Vec L = ToShop({X, Place.Y, Z}); if (std::abs(L.Y) > Place.Half + .75 || L.X > 4.85 || L.X < -7.55) return false; if (L.X > -4.75) { if (std::abs(L.Y) > Place.Half) return false; H = Place.Y + Floor; return true; }
		H = Place.Y + .165 * Ease((L.X + 7.5) / .28); return true; // a kerb, stepped over
	}
	Vec Shop::BottleAt(int Door, int Shelf, int Col, int Row) const { return {2.80 + Row * .080, FirstCool + Door * CoolWide + .075 + Col * .110, .43 + Shelf * .38}; }
	void Shop::Say(const char* Who, std::string What, double For) { Said.push_back({Who, std::move(What), For}); if (Said.size() > 6) Said.erase(Said.begin()); }

	void Shop::Choose(Aims W, const Pockets& Has, bool bPolice)
	{
		Choices.clear(); if (W == Aims::Counter) { double Owe = 0; int N = 0; for (const Bottle& B : Has.Beer_) if (!B.bPaid) { Owe += Beers()[size_t(B.Brand)].Price; N++; } if (N) Choices.push_back({"Pay for " + std::to_string(N) + (N > 1 ? " beers" : " beer"), Owe, Has.Cash >= Owe}); Choices.push_back({"Pack of Kentucky Ace", Pack_, Has.Cash >= Pack_}); if (!Has.bLighter) Choices.push_back({"Lighter", Fire, Has.Cash >= Fire}); Choices.push_back({"Just looking", 0, true}); }
		else if (W == Aims::Bank) for (const double D : {100., 500., 2000.}) Choices.push_back({"Take out $" + std::to_string(int(D)), 0, Has.Bank >= D}); if (W == Aims::Bank) Choices.push_back({"Put in all your cash", 0, Has.Cash >= 1}); // what is in the bank is safe from the police
		else if (W == Aims::Dealer && !bPolice && Dealer.Does != Act::Hide) Choices = {{"One joint", One, Has.Cash >= One}, {"Three for a friend", Three, Has.Cash >= Three}, {"Not today", 0, true}};
		Chosen = std::clamp(Chosen, 0, std::max(0, int(Choices.size()) - 1));
	}

	void Shop::Buy(Pockets& Has, bool)
	{
		const Choice C = Choices[size_t(Chosen)];
		if (At == Aims::Bank) { if (!C.bCan) { Ring(ShopSound::Beep, {1.3, -4.9, 1.3}); return; } const double D = Chosen == 0 ? 100 : Chosen == 1 ? 500 : Chosen == 2 ? 2000 : -std::floor(Has.Cash); Has.Bank -= D; Has.Cash += D; Ring(ShopSound::Keys, {1.25, -4.9, 1.2}); Ring(ShopSound::Bills, {1.25, -4.9, 1.0}); return; }
		if (At == Aims::Dealer)
		{
			if (C.Price == 0) { static const char* const Bye[] = {"Your loss, man.", "I was never here.", "Cool. Cool cool cool."}; Say("Shady guy", Bye[Chats++ % 3]); Do(Dealer, Act::Shrug); NextRound = Time + 1.6; return; }
			if (!C.bCan) { Say("Shady guy", "Come back when you got the cash."); Do(Dealer, Act::Shrug); NextRound = Time + 1.6; return; }
			Has.Cash -= C.Price; Order = Chosen == 0 ? 1 : 3; Do(Dealer, Act::Give); Dealer.Holds_ = 3; NextRound = Time + 2.4; Step_ = 1; return;
		}
		if (At != Aims::Counter || Step_) return;
		if (C.Price == 0) { Say("Clerk", Chats++ % 2 ? "Take your time." : "Let me know if you need anything."); Do(Clerk, Act::Nod); return; }
		if (!C.bCan) { Say("Clerk", "You're a little short there. There's an ATM by the coolers."); Do(Clerk, Act::Point); return; }
		Order = C.Says[1] == 'a' && C.Says[2] == 'y' ? 1 : C.Says[0] == 'P' ? 2 : 3; Step_ = 1; Next = Time; if (Order == 1) { static const char* const L[] = {"Cold ones. Good call.", "Not driving after these, right?", "That all for you?"}; Say("Clerk", L[Chats++ % 3]); } else if (Order == 2) { static const char* const L[] = {"Kentucky Ace, sure thing.", "These things'll kill you. So they say.", "Coming right up."}; Say("Clerk", L[Chats++ % 3]); }
	}

	void Shop::Step(const std::vector<Vec>& People, const Gaze& G, Pockets& Has, bool bUse, int Pick, bool bPolice, bool bFull, double Dt)
	{
		Time += Dt; Clerk.Since += Dt; Dealer.Since += Dt; SinceTook += Dt; bStolen = false; const Vec Me = People.empty() ? Vec{0, 1e9, 0} : ToShop(People[0]); const Vec Look = WayOf(G.Yaw, G.Pitch); const bool bIn = !People.empty() && Inside(People[0]); const double Off = std::hypot(Me.X, Me.Y);
		// ---- the sliding door: an eye above it sees whoever comes, and holds it open a while
		{
			bool bSees = false; for (const Vec& P : People) { const Vec L = ToShop(P); bSees |= std::abs(L.X + 4.72) < 1.9 && std::abs(L.Y) < 1.35 && std::abs(L.Z) < 1.5; } SlideFor = bSees ? 1.5 : SlideFor - Dt; const double Want = SlideFor > 0 ? 1 : 0; if (SlideFor > 0 && Slid < .01 && SlideV <= 0) Ring(ShopSound::Slide, {-4.7, 0, 1.2}); if (SlideFor <= 0 && SlideFor + Dt > 0) Ring(ShopSound::Slide, {-4.7, 0, 1.2});
			const double Aim = Clamp((Want - Slid) * 6, -.85, 1.7); SlideV += (Aim - SlideV) * (1 - std::exp(-Dt * 9)); Slid = Clamp(Slid + SlideV * Dt, 0, 1);
		}
		// ---- coolers: opened by hand, and pulled shut by their springs once one has left
		for (int K = 0; K < Coolers(); K++) { const size_t I = size_t(K); const double Mid = FirstCool + (K + .5) * CoolWide; if (CoolWant[I]) { CoolFor[I] -= Dt; if (std::hypot(Me.X - 1.9, Me.Y - Mid) > 1.5 || CoolFor[I] < 0) CoolWant[I] = false; else if (At == Aims::Beer || At == Aims::Cooler) CoolFor[I] = std::max(CoolFor[I], 1.2); } const double Was = Cool[I]; Cool[I] = CoolWant[I] ? std::min(1., Cool[I] + Dt * 1.9 * (1.15 - Cool[I])) : std::max(0., Cool[I] - Dt * (.35 + .9 * Cool[I])); if (Was > 0 && Cool[I] == 0) Ring(ShopSound::Clunk, {CoolX, Mid, 1.2}); }

		// ---- what one looks at, within an arm's length and a bit
		At = Aims::None; Prompt.clear(); int Door = -1, Shelf = 0, Col = 0; const Vec E = ToShop(G.At), D{Look.X * Cs + Look.Z * Sn, -Look.X * Sn + Look.Z * Cs, Look.Y}; const auto Toward = [&](const Vec& P, double Far) { const Vec Q = P - E; const double L = Q.Length(); return L < Far && L > .05 ? Q.Dot(D) / L : -1; };
		if (bIn && D.X > .2 && E.X > 1.25 && E.X < 2.65)
		{
			const double T = (CoolX + .05 - E.X) / D.X, Y = E.Y + D.Y * T, Z = E.Z + D.Z * T; const int K = int(std::floor((Y - FirstCool) / CoolWide)); if (K >= 0 && K < Coolers() && Z > .3 && Z < 2.35 && T < 1.8)
			{
				Door = K; if (Cool[size_t(K)] < .55) { At = Aims::Cooler; Prompt = "Open"; AimAt = ToWorld({CoolX, FirstCool + K * CoolWide + .75, 1.15}); }
				else if (K < BeerDoors)
				{
					double Best = .955; for (int S = 0; S < Shelves; S++) for (int C = 0; C < Across; C++) if (const int N = Stock[size_t(K * Shelves + S)][size_t(C)]; N > 0) { const Vec B = BottleAt(K, S, C, Deep - N) + Vec{0, 0, .11}; if (const double A = Toward(B, 1.75); A > Best) { Best = A; At = Aims::Beer; Shelf = S; Col = C; AimAt = ToWorld(B); } }
					if (At == Aims::Beer) { const Beer& B = Beers()[size_t(BrandAt(K))]; Prompt = std::string("Take ") + B.Name + " " + B.Kind + "  " + Money(B.Price); if (int(Has.Beer_.size()) >= Pockets::Room) Prompt = "Your hands are full"; }
				}
			}
		}
		if (At == Aims::None) for (const auto& [What, P, Far, Near] : {std::tuple{Aims::Counter, Vec{-2.6, Clamp(Me.Y, -Place.Half + .6, -4.9), 1.25}, 1.75, .80}, {Aims::Bank, Vec{1.24, -4.9, 1.45}, 1.4, .80}, {Aims::Dealer, ToShop(Dealer.At) + Vec{0, 0, 1.45}, 2.1, .82}}) if ((What != Aims::Counter || (bIn && Me.X < -2.9)) && Toward(P, Far) > Near) { At = What; AimAt = ToWorld(P); }
		if (At == Aims::None && bFull) for (const Vec& B : Place.Bins) if ((B - People[0]).Length() < 1.3) { At = Aims::Bin; Prompt = "Throw it away"; AimAt = B + Vec{0, .8, 0}; }
		if (At == Aims::Counter || At == Aims::Bank || At == Aims::Dealer) { Choose(At, Has, bPolice); Prompt = At == Aims::Counter ? "Counter" : At == Aims::Bank ? "Cash machine  " + Money(Has.Bank) : bPolice ? "" : "Psst"; if (Pick && !Choices.empty()) { Chosen = (Chosen + Pick + int(Choices.size())) % int(Choices.size()); Ring(ShopSound::Keys, {E.X, E.Y, E.Z}); } } else { Choices.clear(); Chosen = 0; }
		if (bUse)
		{
			if (At == Aims::Cooler) { CoolWant[size_t(Door)] = true; CoolFor[size_t(Door)] = 6; Ring(ShopSound::Suction, {CoolX, FirstCool + (Door + .5) * CoolWide, 1.2}); }
			else if (At == Aims::Beer && int(Has.Beer_.size()) < Pockets::Room) { Stock[size_t(Door * Shelves + Shelf)][size_t(Col)]--; Took = BrandAt(Door); TookShelf = Shelf; TookCol = Col; SinceTook = 0; Has.Beer_.push_back({Took, 1, false, false}); Has.Owed++; Ring(ShopSound::Bottle, ToShop(AimAt)); }
			else if (!Choices.empty()) Buy(Has, bPolice);
		}

		// ---- the clerk
		{
			const bool bHere = bIn || Off < 9; Clerk.Heed += ((bHere ? 1 : .25) - Clerk.Heed) * (1 - std::exp(-Dt * 3)); Clerk.Eyes += ((bHere && !People.empty() ? G.At : ToWorld({-4.6, -3 + 2 * std::sin(Time * .13), 1.3})) - Clerk.Eyes) * (1 - std::exp(-Dt * 4));
			if (bIn && !bWas) { Ring(ShopSound::Chime, {-4.6, 0, 2.6}); if (!bMet || Quiet > 40) { static const char* const Hi[] = {"Evening.", "Hey, how's it going?", "Pumps are on, just so you know.", "Watch the wet floor."}; Say("Clerk", bKnows ? "You again. I'm watching you." : Hi[Chats++ % 4]); Do(Clerk, Act::Greet); } bMet = true; Quiet = 0; } if (!bIn) Quiet += Dt;
			int Unpaid = 0; for (const Bottle& B : Has.Beer_) Unpaid += !B.bPaid; Has.Owed = Unpaid;
			if (Unpaid && !bIn && bWas && Alarm < 0) { Alarm = 0; Say("Clerk", "Hey! You gotta pay for that!"); Do(Clerk, Act::Shout); } // through the door with it
			if (Alarm >= 0) { const double Was = Alarm; Alarm += Dt; if (bIn || !Unpaid) { Alarm = -1; Say("Clerk", "Alright. No harm done."); Do(Clerk, Act::Nod); } else if (Was < 5.5 && Alarm >= 5.5) { Say("Clerk", "That's it, I'm calling the cops!"); Do(Clerk, Act::Phone); Clerk.Holds_ = 4; } else if (Alarm > 9.5) { Alarm = -1; bStolen = true; bKnows = true; for (Bottle& B : Has.Beer_) B.bPaid = true; Has.Owed = 0; Do(Clerk, Act::Idle); Clerk.Holds_ = 0; } } // time to think again
			// A sale, one thing after the other: fetch, put down, take the money, ring it up.
			if (Step_ && Order <= 3 && Dealer.Holds_ != 3 && Time >= Next) switch (Step_)
			{
			case 1: if (Order == 1) { Step_ = 3; Next = Time + .5; Ring(ShopSound::Beep, {-2.5, -6, 1.3}); Do(Clerk, Act::Reach); } else { Step_ = 2; Next = Time + 2.5; Do(Clerk, Act::Fetch); } break;
			case 2: Clerk.Holds_ = Order == 2 ? 1 : 0; Step_ = 3; Next = Time + 1.0; Do(Clerk, Act::Give); Ring(ShopSound::Rustle, {-2.4, -6.2, 1.2}); break;
			case 3: { double Pay = Order == 2 ? Pack_ : Fire; if (Order == 1) { Pay = 0; for (const Bottle& B : Has.Beer_) if (!B.bPaid) Pay += Beers()[size_t(B.Brand)].Price; } if (Has.Cash + 1e-9 < Pay) { Step_ = 0; break; } Has.Cash -= Pay; Ring(ShopSound::Bills, {-2.6, -6.2, 1.2}); if (Order == 1) { for (Bottle& B : Has.Beer_) B.bPaid = true; Has.Owed = 0; } else if (Order == 2) Has.Cigarettes += 20; else Has.bLighter = true; Clerk.Holds_ = 2; Do(Clerk, Act::Take); Step_ = 4; Next = Time + 1.0; break; }
			case 4: Do(Clerk, Act::Till); Clerk.Holds_ = 0; Ring(ShopSound::Drawer, {-2.6, -6, 1.3}); Ring(ShopSound::Coins, {-2.6, -6, 1.3}); Step_ = 5; Next = Time + 1.7; break;
			default: { static const char* const Bye[] = {"Have a good one.", "Drive safe out there.", "Mind the fog on the pass.", "Thanks, man."}; Say("Clerk", Bye[Chats++ % 4]); Do(Clerk, Act::Nod); Step_ = 0; break; }
			}
			if (!Step_ && Alarm < 0) { const double Long = Clerk.Does == Act::Greet ? 1.8 : Clerk.Does == Act::Nod ? 1.1 : Clerk.Does == Act::Point ? 2.2 : Clerk.Does == Act::Shout ? 2.5 : 1e9; if (Clerk.Since > Long) Do(Clerk, Act::Idle); }
		}
		// ---- the man round the corner. He does not like police.
		{
			const double Far = People.empty() ? 99 : (People[0] - Dealer.At).Length(); const bool bNear = Far < 6; if (bPolice) { if (Dealer.Does != Act::Hide) { if (Far < 14) Say("Shady guy", "Cops. I don't know you."); Do(Dealer, Act::Hide); if (Dealer.Holds_ == 3) { Has.Cash += Order == 1 ? One : Three; Step_ = 0; } Dealer.Holds_ = 0; } }
			else if (Dealer.Does == Act::Hide) { if (Dealer.Since > 14) Do(Dealer, Act::Lean); }
			else if (Dealer.Holds_ == 3) { if (Time >= NextRound) { Has.Joints += Order; Dealer.Holds_ = 0; Step_ = 0; Say("Shady guy", Order == 1 ? "Pleasure. You didn't get it from me." : "Three. Party at the lookout?"); Do(Dealer, Act::Glance); NextRound = Time + 2.4; } }
			else { if (Far < 4.2 && NextRound < Time - 26) { static const char* const Hey[] = {"Psst. You looking for something?", "Hey. Hey, you. Nice ride.", "You a cop? You gotta tell me if you're a cop."}; Say("Shady guy", Hey[Chats++ % 3]); Do(Dealer, Act::Nod); NextRound = Time + 1.4; } else if (Time > NextRound && Dealer.Does != Act::Lean) Do(Dealer, Act::Lean); else if (Dealer.Does == Act::Lean && Dealer.Since > 7 + 5 * std::sin(Time)) { Do(Dealer, Act::Glance); NextRound = Time + 2.6; } }
			const Vec Aside = Dealer.At + Turn({-4 * std::cos(Time * .7), 3, 0}) + Vec{0, 1.5, 0}; Dealer.Heed = 1; Dealer.Eyes += ((bNear && Dealer.Does != Act::Glance && Dealer.Does != Act::Hide ? G.At : Aside) - Dealer.Eyes) * (1 - std::exp(-Dt * 4.5));
		}
		bWas = bIn; if (Heard.size() > 12) Heard.erase(Heard.begin(), Heard.begin() + 6);
	}

	uint32_t Shop::Pack() const { uint32_t N = 0; for (size_t K = 0; K < 16; K++) N |= uint32_t(CoolWant[K]) << K; return N; }
	void Shop::Unpack(uint32_t N) { for (size_t K = 0; K < size_t(Coolers()); K++) if (N >> K & 1) { CoolWant[K] = true; CoolFor[K] = std::max(CoolFor[K], .6); } }

	// ---- Their bodies. The counter's top is 1.12 up from the paving, .96 above the clerk's floor, half a metre in front of them.
	static void PlayOne(Poser& P, const Folk& F, double Time);
	void Play(Poser& P, const Folk& F, double Time)
	{
		if (F.Since < .4 && F.Did != F.Does) { Folk Was = F; Was.Does = F.Did; Was.Since = F.Then + F.Since; PlayOne(P, Was, Time); const Stance Old = P.S; PlayOne(P, F, Time); Mingle(P, Old, F.Since / .4); } else PlayOne(P, F, Time); // nobody goes from one thing to the next in a jerk
	}
	void PlayOne(Poser& P, const Folk& F, double Time)
	{
		const double T = F.Since; const auto Arm = [&P](bool W, const Vec& At, const Vec& Fingers, const Vec& Palm, Holds H, double How) { if (How <= 0) return; const size_t J = size_t(On(Joint::HandL, W)); const HandFrame Was = P.Hand(W); const Vec From = P.S.At[J]; const double Sg = W ? 1 : -1; const Vec X = (Was.X + (Fingers.Unit() - Was.X) * How).Unit(); Vec Y = Was.Y + (Palm.Unit() - Was.Y) * How; Y = (Y - X * X.Dot(Y)).Unit(); P.Reach(W, From + (At - From) * How, {X, Y, X.Cross(Y) * Sg}, {Sg * .55, -.8, .5}); P.Fingers(W, Between(Grasp(Holds::Relaxed), Grasp(H), How)); };
		const auto Over = [T](double In, double Stay, double Out) { return Ease(T / In) * (1 - Ease((T - In - Stay) / Out)); };
		if (F.bLeans && F.Does != Act::Hide) LeanOn(P, Time); else if (F.Does == Act::Hide) { Stand(P, Time); P.Bend(Joint::Spine3, {1, 0, 0}, -.14); P.Bend(Joint::Neck, {1, 0, 0}, -.12); } else Stand(P, Time);
		const Vec In = F.Eyes - F.At; const double C = std::cos(F.Yaw), S = std::sin(F.Yaw); const Vec Look{In.X * C - In.Z * S, In.Y, In.X * S + In.Z * C}; // into the body's own measure
		switch (F.Does)
		{
		case Act::Greet: Arm(true, {.36, 1.30 + .02 * std::sin(T * 9), -.30}, {.1, 1, -.1}, {-.2, 0, -1}, Holds::Flat, Over(.35, .7, .4)); break;
		case Act::Point: Arm(true, {.42, 1.28, -.48}, {.75, .1, -.8}, {-.3, -1, 0}, Holds::Point, Over(.4, 1.1, .45)); break;
		case Act::Reach: Arm(true, {.18, 1.08, -.46}, {-.1, -.15, -1}, {0, -1, .1}, Holds::Relaxed, Over(.3, .3, .4)); break;
		case Act::Fetch: { const double A = Ease(T / .6) * (1 - Ease((T - 1.9) / .6)); P.Bend(Joint::Pelvis, {0, 1, 0}, A * 2.5); P.Carry(Joint::Pelvis); const Vec H = P.S.At[size_t(Joint::Head)]; Arm(true, H + Vec{.18, .02 + .05 * std::sin(T * 3), .52}, {0, .2, 1}, {.6, -.4, 0}, Holds::Pack, Ease((T - .6) / .5) * (1 - Ease((T - 1.7) / .4))); break; }
		case Act::Give: Arm(true, {.12, F.Holds_ == 3 ? 1.12 : 1.06, F.Holds_ == 3 ? -.50 : -.50}, {-.1, 0, -1}, {-.2, F.Holds_ == 3 ? 1. : -1., 0}, F.Holds_ == 3 ? Holds::Joint : Holds::Pack, Over(.5, .9, .5)); break;
		case Act::Take: Arm(false, {-.12, 1.08, -.50}, {.1, 0, -1}, {.2, 1, 0}, Holds::Bill, Over(.35, .4, .35)); break;
		case Act::Till: Arm(true, {.30, 1.10 + .012 * std::sin(T * 17), -.36}, {.1, -.4, -1}, {0, -1, .4}, Holds::Point, Over(.25, 1.0, .4)); Arm(false, {.05, 1.02, -.36}, {.3, -.2, -1}, {0, -1, 0}, Holds::Bill, Over(.5, .7, .4)); break;
		case Act::Shrug: for (const bool W : {false, true}) { const double Sg = W ? 1 : -1; Arm(W, {Sg * .38, 1.10, -.26}, {Sg * .6, .1, -.7}, {0, 1, 0}, Holds::Flat, Over(.3, .5, .4)); } break;
		case Act::Shout: Arm(true, {.34, 1.42, -.46}, {.1, .35, -1}, {-.6, -.6, 0}, Holds::Point, Over(.25, 1.4, .5) * (1 - .1 * std::sin(T * 11))); break;
		case Act::Phone: { const Vec H = P.S.At[size_t(Joint::Head)]; Arm(true, H + Vec{.12, -.02, .02}, {-.1, .9, -.25}, {-1, .1, .2}, Holds::Phone, Ease(T / .6)); break; }
		case Act::Nod: P.Bend(Joint::Head, {1, 0, 0}, -.20 * std::sin(Pi * Clamp(T / .45, 0, 1)) - .10 * std::sin(Pi * Clamp((T - .5) / .4, 0, 1))); break;
		default: break;
		}
		if (F.Does != Act::Fetch) LookAt(P, Look, F.Heed * (F.Does == Act::Till ? .35 : .9), 1.25);
	}
}
