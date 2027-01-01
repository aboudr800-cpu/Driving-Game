#include "Net/Felt.h"
#include <algorithm>
#include <cmath>
#include "Money/Skills.h"

namespace Ride::Casino
{
	static Vec FeltFwd(double Yaw) { return {-std::sin(Yaw), 0, -std::cos(Yaw)}; } static Vec FeltRight(double Yaw) { return {std::cos(Yaw), 0, -std::sin(Yaw)}; }
	static double FeltEase(double T) { T = Clamp(T, 0, 1); return T * T * (3 - 2 * T); }
	constexpr double BjMidZ = -.42, BjR = 1.; constexpr std::array<double, 6> BjAt{66, 39.6, 13.2, -13.2, -39.6, -66}, PoAt{125, 75, 25, -25, -75, -125}; // degrees round from the middle of the players' side, the first chair on the dealer's left as in every casino, which is on the right of who sits there
	constexpr double PoA = 1.22, PoB = .62;

	// The point of the table's edge in front of a chair, and which way somebody there looks.
	static std::pair<Vec, double> FeltEdge(Game G, int S)
	{
		if (G == Game::Blackjack) { const double A = BjAt[size_t(S)] * Pi / 180; return {{std::sin(A) * BjR, Felt::Top, BjMidZ + std::cos(A) * BjR}, A}; }
		if (G == Game::Poker) { const double A = PoAt[size_t(S)] * Pi / 180, X = std::sin(A) * PoA, Z = std::cos(A) * PoB; return {{X, Felt::Top, Z}, std::atan2(X / PoA / PoA, Z / PoB / PoB)}; }
		if (G == Game::Craps) { static constexpr double Pit[6][3] = {{Felt::PitX, 0, 90}, {.9, Felt::PitZ, 0}, {.3, Felt::PitZ, 0}, {-.3, Felt::PitZ, 0}, {-.9, Felt::PitZ, 0}, {-Felt::PitX, 0, -90}}; return {{Pit[S][0], Felt::Top, Pit[S][1]}, Pit[S][2] * Pi / 180}; }
		static constexpr double At[6][3] = {{1.05, .62, 0}, {.55, .62, 0}, {.05, .62, 0}, {-.45, .62, 0}, {1.42, .02, 90}, {.78, -.58, 180}}; return {{At[S][0], Felt::Top, At[S][1]}, At[S][2] * Pi / 180};
	}
	Chair_ Felt::ChairAt(Game G, int S) { const auto [E, Yaw] = FeltEdge(G, S); const Vec F = FeltFwd(Yaw); Vec At = E - F * .42; At.Y = 0; return {At, Yaw, E - F * .22 + Vec{0, G == Game::Craps ? .72 : .50, 0}}; } // at the dice one stands
	bool Felt::LedgeAt(Game G, int S, Vec& Glass, Vec& Ash) { if (G == Game::Craps) return false; const auto [E, Yaw] = FeltEdge(G, S); const Vec F = FeltFwd(Yaw), R = FeltRight(Yaw); const double Side = G == Game::Blackjack ? .150 : .195; Glass = E + F * (G == Game::Poker ? .055 : .065) + R * (G == Game::Poker ? .285 : Side); Ash = E + F * .075 - R * (G == Game::Blackjack ? .155 : .20); return true; }
	const Felt::Field_& Felt::DiceField(int B) { static constexpr std::array<Field_, size_t(DiceBets)> F{{{0, .145, 1.02, .075}, {-.90, -.19, .14, .22}, {0, .31, 1.02, .075}, {0, -.08, .72, .11}, {-.60, -.31, .12, .10}, {-.36, -.31, .12, .10}, {-.12, -.31, .12, .10}, {.12, -.31, .12, .10}, {.36, -.31, .12, .10}, {.60, -.31, .12, .10}, {.80, -.34, .08, .07}, {.80, -.20, .08, .07}, {.96, -.20, .08, .07}, {.96, -.34, .08, .07}, {.80, -.06, .08, .07}, {.96, -.06, .08, .07}}}; return F[size_t(B)]; }
	int Felt::DiceBetAt(double X, double Z) { for (int B = 0; B < DiceBets; B++) if (const Field_& F = DiceField(B); std::abs(X - F.X) < F.A && std::abs(Z - F.Z) < F.B) return B; return -1; }
	static Vec DiceSpot(int B, int S) { const Felt::Field_& F = Felt::DiceField(B); if (B == int(DiceBet::Pass) || B == int(DiceBet::Odds)) return {(2.5 - S) * .34, Felt::Top, F.Z}; return {F.X + (S % 3 - 1) * std::min(F.A * .62, .11), Felt::Top, F.Z + (S < 3 ? -1 : 1) * F.B * .36}; } // where in it the chips of this seat lie
	Vec Felt::DealerAt(Game G) { return G == Game::Blackjack ? Vec{0, 0, -.86} : G == Game::Poker ? Vec{0, 0, -1.0} : G == Game::Craps ? Vec{0, 0, -1.08} : Vec{-.25, 0, -.92}; }
	Vec Felt::SpotOn(double X, double Y) { return {-.27 + X * Fx, Top, -.07 - (Y - 1) * Fy}; }
	bool Felt::OnTop(Game G, double X, double Z) { if (G == Game::Blackjack) return Z > -.56 && std::hypot(X, Z - BjMidZ) < BjR + .13; if (G == Game::Poker) return std::hypot(X / (PoA + .12), Z / (PoB + .12)) < 1; if (G == Game::Craps) return std::abs(X) < 1.50 && std::abs(Z) < .76; return std::abs(X) < 1.52 && std::abs(Z) < .72; }
	Vec Felt::From_(int S, double Out, double Side) const { const auto [E, Yaw] = FeltEdge(Kind, S); return E + FeltFwd(Yaw) * Out + FeltRight(Yaw) * Side; } double Felt::YawOf(int S) const { return FeltEdge(Kind, S).second; }

	// Something should lie there. If it does not exist yet it comes from Comes; if it lies elsewhere it moves.
	void Felt::Want(uint32_t Key, ThingIs What, int Face, const Vec& At, double Yaw, double Over, const Vec& Comes, double For, double Wait, double Arc)
	{
		Seen[Key] = true; const auto [I, bNew] = All.try_emplace(Key); Way_& W = I->second; if (bNew || W.bGoes) { W = {}; W.From = bFresh ? At : Comes; W.To = At; W.YawA = bFresh ? Yaw : Yaw + (What == ThingIs::Card ? 1.2 : 0); W.YawB = Yaw; W.OverA = bFresh ? Over : What == ThingIs::Card ? 1 : Over; W.OverB = Over; W.T = bFresh ? 1 : 0; W.For = For; W.Wait = bFresh ? 0 : Wait; W.Arc = Arc; W.Now.Is = What; W.Now.At = W.From; W.Now.Yaw = W.YawA; W.Now.Over = W.OverA; W.Now.Face = Face; if (!bFresh) Heard.push_back({What == ThingIs::Card ? Heard_::Deal : Heard_::Clack, Comes}); return; }
		W.Now.Face = Face;
		if ((At - W.To).Length() > 1e-4 || std::abs(Over - W.OverB) > .01) { if (Over < W.OverB) Heard.push_back({Heard_::Flip, At}); W.From = W.Now.At; W.YawA = W.Now.Yaw; W.OverA = W.Now.Over; W.To = At; W.YawB = Yaw; W.OverB = Over; W.T = 0; W.For = For; W.Wait = 0; W.Arc = What == ThingIs::Card && std::abs(W.OverA - Over) > .5 ? CardW * .55 : Arc; }
	}
	// So much money in chips: a few of every sort. bRack: in short columns side by side, as one keeps one's own; otherwise one on the other, the dearest at the bottom, a new pile after twelve.
	void Felt::Pile(int Place_, int Seat, Chips Sum, const Vec& At, double Yaw, const Vec& Comes, bool bRack)
	{
		const Vec R = FeltRight(Yaw), F = FeltFwd(Yaw); int Col = 0, N = 0, Broke = 0; for (size_t S = ChipSorts.size(); S-- > 0 && Sum > 0;)
		{
			Chips Many = Sum / ChipSorts[S]; if (bRack && Many && S && Broke < 3) { Many--; Broke++; } Sum -= Many * ChipSorts[S]; Many = std::min<Chips>(Many, bRack ? 60 : 36); if (!Many) continue; if (bRack) N = 0;
			for (int I = 0; I < int(Many); I++)
			{
				if (N >= (bRack ? 20 : 12)) { N = 0; Col++; } const int A = bRack ? Col % 4 : Col, B = bRack ? Col / 4 : 0; const uint32_t Key = 1u << 28 | uint32_t(Place_) << 20 | uint32_t(Seat) << 16 | uint32_t(S) << 8 | uint32_t(I); const double Jig = double((Key * 2654435761u) >> 24) / 255 - .5;
				Want(Key, ThingIs::Chip, int(S), At + R * ((A - (bRack ? 1.5 : 0)) * ChipR * 2.12 + Jig * .0016) + F * (B * ChipR * 2.12 + std::sin(Jig * 40) * .0008) + Vec{0, N * ChipH, 0}, Yaw + Jig * 5, 0, Comes, .32, std::min(N * .018, .3), .035); N++;
			}
			if (bRack) Col++;
		}
	}

	void Felt::Cards(const Tables& T)
	{
		const Table& B = T.At(K); const Vec Up{0, .0004, 0}; for (int S = 0; S < int(B.Seats.size()); S++) if (B.Seats[size_t(S)].Who && B.Seats[size_t(S)].Stack > 0) Pile(0, S, B.Seats[size_t(S)].Stack, From_(S, Kind == Game::Poker ? .18 : .13, Kind == Game::Poker ? .17 : 0), YawOf(S), Tray, true);
		if (Kind == Game::Blackjack)
		{
			const Blackjack& J = T.Cards(K); const Vec Shoe_{.62, Top + .06, -.30}; Bin = {-.66, Top + .01, -.30}; Tray = {0, Top, -.47}; for (size_t I = 0; I < J.Dealer.size(); I++) Want(uint32_t(I), ThingIs::Card, J.Dealer[I].Is, Vec{(double(I) - .5) * (J.Dealer.size() < 3 ? .072 : .05), Top, -.20} + Up * double(I), Pi, J.Dealer[I].Known() ? 0 : 1, Shoe_, .45, 0, .02);
			for (int S = 0; S < int(J.Places.size()); S++)
			{
				const auto& P = J.Places[size_t(S)]; const double Yaw = YawOf(S); if (P.Bet) Pile(1, S, P.Bet, From_(S, .30, 0), Yaw, From_(S, .13, 0), false); if (P.Sure) Pile(6, S, P.Sure, From_(S, .60, .05), Yaw, From_(S, .13, 0), false); const double N = double(P.Hands.size());
				for (size_t H = 0; H < P.Hands.size(); H++)
				{
					const Hand& O = P.Hands[H]; const double Side = (double(H) - (N - 1) / 2) * (N > 2 ? .066 : .10); const double Back = O.Cards.size() > 2 && From_(S, .43, Side).X > .35 ? double(O.Cards.size() - 2) * .021 : 0; /* next to the shoe a long hand grows to the left */ for (size_t C = 0; C < O.Cards.size(); C++) { const bool bAcross = O.bDouble && C == 2; Want(1u << 20 | uint32_t(S) << 16 | uint32_t(H) << 8 | uint32_t(C), ThingIs::Card, O.Cards[C].Is, From_(S, .43 + double(C) * .017, Side - Back + (double(C) - .5) * .021) + Up * double(C + 1), Yaw + (bAcross ? Pi / 2 : 0), 0, Shoe_, .5, 0, .025); }
					const Chips Lies = J.On == Blackjack::Stage::Pay ? O.Got : O.Bet; if (Lies) Pile(1 + int(H), S, O.bDouble && Lies == O.Bet ? O.Bet / 2 : Lies, From_(S, .30, Side), Yaw, H ? From_(S, .13, 0) : Tray, false); if (O.bDouble && Lies == O.Bet) Pile(8 + int(H), S, O.Bet / 2, From_(S, .30, Side + ChipR * 2.2), Yaw, From_(S, .13, 0), false);
				}
			}
		}
		else if (Kind == Game::Poker)
		{
			const Poker& J = T.Holdem(K); const Vec Deck{-.20, Top + .012, -.42}, Pot_{0, Top, .10}; Bin = {.20, Top + .004, -.42}; Tray = Pot_; for (size_t I = 0; I < J.Board.size(); I++) Want(uint32_t(I), ThingIs::Card, J.Board[I].Is, {(double(I) - 2) * .073, Top, -.09}, 0, 0, Deck, .4, I < 3 ? double(I) * .16 : 0, .015);
			Chips Street = 0; for (const auto& P : J.Places) Street += P.Bet; if (const Chips Mid = J.All() - (J.On == Poker::Stage::Bets || J.On == Poker::Stage::Deal ? Street : 0); Mid > 0) Pile(7, 0, Mid, Pot_ - Vec{.06, 0, 0}, 0, Pot_, false);
			for (int S = 0; S < int(J.Places.size()); S++)
			{
				const auto& P = J.Places[size_t(S)]; const double Yaw = YawOf(S); if (P.bIn && !P.bFolded && J.On != Poker::Stage::Deal && J.On != Poker::Stage::Wait) for (size_t C = 0; C < 2; C++) Want(1u << 20 | uint32_t(S) << 16 | uint32_t(C), ThingIs::Card, P.Cards[C].Is, From_(S, P.bOpen ? .25 : .165, (double(C) - .5) * (P.bOpen ? .070 : .042) - .02) + Up * double(C), Yaw + (P.bOpen ? 0 : (double(C) - .5) * -.09), P.bOpen ? 0 : 1, Deck, .45, double(C) * .5 + S * .08, .02);
				if (P.Bet && (J.On == Poker::Stage::Bets || J.On == Poker::Stage::Deal)) Pile(1, S, P.Bet, From_(S, .33, .02), Yaw, From_(S, .18, .17), false);
				if (J.Button == S) Want(2u << 28, ThingIs::Button, 0, From_(S, .27, -.13), Yaw, 0, From_(S, .27, -.13), .6, 0, .02);
			}
		}
		else if (Kind == Game::Craps)
		{
			const Craps& C = T.Dice(K); Tray = {0, Top, -.52}; for (int S = 0; S < int(C.Places.size()); S++) for (int W = 0; W < DiceBets; W++) if (const Chips Sum = C.Places[size_t(S)].On[size_t(W)]) Pile(16 + W, S, Sum, DiceSpot(W, S), YawOf(S), From_(S, .13, 0), false);
			int Box = -1; for (int W = int(DiceBet::Place4); W <= int(DiceBet::Place10); W++) if (DiceNumber(DiceBet(W)) == C.Point) Box = W; const Vec At = Box < 0 ? Vec{-.90, Top, -.47} : Vec{DiceField(Box).X, Top, -.47}; Want(2u << 28, ThingIs::Puck, Box >= 0, At, 0, 0, At, .5, 0, .03);
		}
		else
		{
			const Roulette& W = T.Wheel(K); Tray = {-.35, Top, -.45}; std::map<int, int> On_; for (int S = 0; S < int(W.Places.size()); S++) for (const Roulette::Stake& O : W.On == Roulette::Stage::Pay ? W.Places[size_t(S)].Last : W.Places[size_t(S)].Bets) { const Spot& P = Spots()[O.Spot]; if (W.On == Roulette::Stage::Pay && (!W.Places[size_t(S)].Won || !P.Has(W.Number))) continue; const int N = On_[O.Spot]++; const Vec At = SpotOn(P.X, P.Y) + Vec{(N % 3) * .034 * (N % 2 ? 1 : -1), 0, (N / 3) * .034}; Pile(16 + O.Spot, S, O.Sum, At, YawOf(S), From_(S, .13, 0), false); }
		}
	}

	// The wheel turns one way, the ball the other. It leaves the rim in time to lie in its number a moment before the chips are paid, on every computer the same.
	void Felt::Ball(const Tables& T, double Dt)
	{
		if (Kind != Game::Roulette) return;
		const Roulette& W = T.Wheel(K); const bool bOn = W.On == Roulette::Stage::Spin; Rotor = std::fmod(Rotor + Dt * (bOn ? 1.5 : .55), 2 * Pi); if (W.Number < 0) return;
		const double Left = bOn ? W.Left - 1.2 : -1, Rests = .262, Runs = .383; double A = Rotor - (Pocket(W.Number) + .5) * 2 * Pi / 37, R = Rests, Y = Top + .013; if (Left > 0) { A += Left * (1.6 + Left * .72); const double Falls = Clamp(Left / 2.2, 0, 1); R = Mix(Rests, Runs, FeltEase(Falls)); Y = Mix(Top + .013, Top + .074, FeltEase(Falls)) + (Falls < .62 ? std::abs(std::sin(Left * 7.5)) * .022 * Falls : 0); }
		if (bOn && !bRolls && Left > 0) Heard.push_back({Heard_::Roll, {WheelX, Top, 0}});
		if (bRolls && Left <= 0) Heard.push_back({Heard_::Drop, {WheelX, Top, 0}});
		bRolls = Left > 0; Thing B; B.Is = ThingIs::Ball; B.Face = 0; B.At = {WheelX + std::sin(A) * R, Y, std::cos(A) * R}; Things.push_back(B);
	}

	// The dice: beside the shooter's chips until they are thrown; then through the air to the far wall, back off it, and rolling to where they lie. All of it follows from the number of the throw, so every friend sees the same.
	Vec Felt::DiceHome(int S) const { return From_(S, .12, .155); }
	void Felt::Throw(const Tables& T)
	{
		if (Kind != Game::Craps) return; const Craps& C = T.Dice(K); const bool bRolling = C.On == Craps::Stage::Roll, bHand = C.On == Craps::Stage::Bets; if (bHand && C.Shooter < 0) return; const int S = std::max(0, C.Shooter);
		uint32_t H = C.Thrown * 2654435761u + 77; const auto Any = [&H] { H ^= H << 13; H ^= H >> 17; H ^= H << 5; return double(H >> 8) / 16777216.; }; const Vec Home = DiceHome(S); const double Way = Home.X > 0 || (Home.X == 0 && S < 3) ? -1 : 1, Mid = (Any() - .5) * .44, End = Way * (PitX - .34 - .42 * Any()), T_ = bRolling ? Craps::ForRoll - C.Left : 99; int Now_ = 0;
		for (int D = 0; D < 2; D++)
		{
			Thing O; O.Is = ThingIs::Die; O.Face = C.Dice[size_t(D)]; const double Z = Mid + (D ? .5 : -.5) * (.07 + .13 * Any()), X = End + (D ? .5 : -.5) * .09 * Any(), Turn_ = Any() * 2 * Pi, Wall = Way * (PitX - DieA), Late = D * .045;
			if (bHand) { O.At = Home + Vec{0, 0, 0} + (YawOf(S) == 0 ? Vec{D * .026, 0, 0} : Vec{0, 0, D * .026}); O.Yaw = .2 * D; }
			else
			{
				constexpr double Shake = .55, Fly = .62, Back_ = 1.15; const double A = T_ - Shake - Late; const Vec Hand = Home + FeltFwd(YawOf(S)) * .10 + Vec{0, .24, 0}, Hit{Wall, Top + .055 + .03 * D, Z * 1.2 - Home.Z * .1}, Rest{X, Top, Z};
				if (A <= 0) { O.At = Hand + Vec{std::sin(T_ * 34 + D * 2) * .012, std::sin(T_ * 41 + D) * .014, std::cos(T_ * 37 + D) * .012}; O.Yaw = T_ * 9 + D; O.Tilt = T_ * 14 + D; }
				else if (A < Fly) { const double Q = A / Fly; O.At = Hand + (Hit - Hand) * Q; O.At.Y += .16 * 4 * Q * (1 - Q) * .5; O.Yaw = Turn_ - (1 - Q) * 3; O.Tilt = 14 + (1 - Q) * 11; }
				else { const double Q = std::min(1., (A - Fly) / Back_), E = 1 - (1 - Q) * (1 - Q) * (1 - Q); O.At = Hit + (Rest - Hit) * E; const double Hop = Q < .30 ? 1 - Q / .30 : 0; O.At.Y = Top + (Hit.Y - Top) * Hop * Hop + (Q > .30 && Q < .62 ? .030 * std::sin((Q - .30) / .32 * Pi) : Q >= .62 && Q < .82 ? .008 * std::sin((Q - .62) / .20 * Pi) : 0); O.Yaw = Turn_; O.Tilt = 14 * (1 - E); O.At.Y += DieA * .2 * std::abs(std::sin(2 * O.Tilt)); if (!D) Now_ = Q < .30 ? 1 : Q < .62 ? 2 : Q < .82 ? 3 : 4; }
			}
			if (bRolling && !D && Now_ > Hits) { Hits = Now_; if (Now_ < 4) Heard.push_back({Heard_::Clack, O.At}); } Things.push_back(O);
		}
		if (!bRolling) Hits = 0;
	}

	void Felt::Step(const Tables& T, double Dt)
	{
		Time += Dt; Seen.clear(); if (Heard.size() > 60) Heard.clear(); if (!T.Ready()) { All.clear(); Things.clear(); bFresh = true; return; } Cards(T); bFresh = false;
		const int Me = T.Where() == int(K) ? T.Seat() : -1; Things.clear(); for (auto I = All.begin(); I != All.end();)
		{
			Way_& W = I->second; if (!Seen.count(I->first) && !W.bGoes) // gone from the rules: cards to the discards, bets to whoever has them now
			{
				if (W.Now.Is == ThingIs::Chip && (I->first >> 20 & 255) == 0) { I = All.erase(I); continue; } W.bGoes = true; W.From = W.Now.At; W.YawA = W.Now.Yaw; W.OverA = W.Now.Over; W.OverB = W.Now.Is == ThingIs::Card ? 1 : 0; W.To = W.Now.Is == ThingIs::Card ? Bin : Tray; W.T = 0; W.For = .4; W.Wait = 0; W.Arc = .02;
			}
			if (W.Wait > 0) W.Wait -= Dt; else W.T = std::min(1., W.T + Dt / W.For); if (W.bGoes && W.T >= 1) { I = All.erase(I); continue; } const double E = FeltEase(W.T); W.Now.At = W.From + (W.To - W.From) * E + Vec{0, std::sin(E * Pi) * W.Arc, 0}; W.Now.Yaw = Mix(W.YawA, W.YawB, E); W.Now.Over = Mix(W.OverA, W.OverB, E); W.Now.Tilt = 0;
			if (Kind == Game::Poker && Me >= 0 && W.Now.Is == ThingIs::Card && (I->first >> 16) == (16u | uint32_t(Me)) && W.OverB > .5 && !W.bGoes) W.Now.Tilt = Peek * 2.05; // one's own two, bent up towards oneself
			if (W.Wait <= 0) Things.push_back(W.Now);
			++I;
		}
		Peek += ((On == Zone::Cards && Kind == Game::Poker ? 1 : 0) - Peek) * (1 - std::exp(-Dt * 9)); Ball(T, Dt); Throw(T); On = Me < 0 ? Zone::None : On; if (Me < 0) { Is = {}; Raise = 0; }
	}

	Felt::Zone Felt::ZoneAt(const Tables& T, const Vec& P, const Vec& Eyes, const Vec& Way) const
	{
		const int Me = T.Seat(); const auto Near = [&](const Vec& A, double Far) { return std::hypot(P.X - A.X, P.Z - A.Z) < Far; }; { Vec To = DealerAt(Kind) + Vec{0, 1.35, 0} - Eyes; const double L = To.Length(); if (To.Dot(Way) / L > .965 && Way.Y > -.22) return Zone::Dealer; } if (Way.Y > -.05) return Zone::None;
		if (Near(From_(Me, Kind == Game::Poker ? .18 : .13, Kind == Game::Poker ? .17 : 0), .085)) return Zone::Mine;
		if (Kind == Game::Roulette) return Near({WheelX, 0, 0}, WheelR) ? Zone::Bowl : SpotAt((P.X + .27) / Fx, 1 - (P.Z + .07) / Fy) >= 0 ? Zone::Felt_ : Zone::None;
		if (Kind == Game::Craps) { const Craps& C = T.Dice(K); return C.Shooter == Me && C.On == Craps::Stage::Bets && Near(DiceHome(Me) + Vec{.01, 0, 0}, .055) ? Zone::Bowl : DiceBetAt(P.X, P.Z) >= 0 ? Zone::Felt_ : Zone::None; }
		if (Kind == Game::Poker) return Near(From_(Me, .165, -.02), .085) ? Zone::Cards : std::hypot(P.X / .62, (P.Z - .02) / .30) < 1 ? Zone::Pot : Zone::None;
		const Blackjack& J = T.Cards(K); if (J.On == Blackjack::Stage::Insure && Near(From_(Me, .58, 0), .15)) return Zone::Sure; return Near(From_(Me, .30, 0), .085) ? Zone::Bet : Near(From_(Me, .47, 0), .16) ? Zone::Cards : Zone::None;
	}
	const Felt::Offer& Felt::Look(const Tables& T, const Vec& Eyes, const Vec& Way)
	{
		Is = {}; On = Zone::None; if (T.Where() != int(K)) return Is; const double Far = Way.Y < -1e-3 ? (Eyes.Y - Top) / -Way.Y : 9; const Vec P = Eyes + Way * std::min(Far, 9.); On = ZoneAt(T, P, Eyes, Way); const int Me = T.Seat(); const Table& B = T.At(K); const Chips Has = B.Seats[size_t(Me)].Stack; if (Chip < B.Is.Least) Chip = B.Is.Least; const auto Sum = [](Chips C) { return Dollars(double(C)); };
		if (On == Zone::Dealer) { Is.Use = "Talk to the dealer"; Is.At = DealerAt(Kind) + Vec{0, 1.45, 0}; } if (On == Zone::Mine) { Is.Use = "Buy chips"; Is.At = From_(Me, .13, 0); Is.Main = ""; }
		if (Kind == Game::Blackjack)
		{
			const Blackjack& J = T.Cards(K); const auto& Mine = J.Places[size_t(Me)]; using St = Blackjack::Stage;
			if (J.On == St::Bets) { if (On == Zone::Bet || On == Zone::Mine) { const Chips Next = Mine.Bet + Chip; Is.At = From_(Me, .30, 0); if (Chip <= Has && B.Is.Fits(Next)) Is.Main = (Mine.Bet ? "Add " : "Bet ") + Sum(Chip); Is.Scroll = "Chip"; if (Mine.Bet) Is.Other = "Take it back"; } else if (On == Zone::Cards) { Is.At = From_(Me, .47, 0); if (Mine.Bet && !Mine.bReady) Is.Main = "Deal"; else if (!Mine.Bet && Mine.Last && Mine.Last <= Has && B.Is.Fits(Mine.Last)) Is.Main = "Same again, " + Sum(Mine.Last); } }
			else if (J.On == St::Insure && !Mine.Hands.empty() && !Mine.bAsked) { Is.At = From_(Me, .58, 0); const Chips Half = Mine.Hands[0].Bet / 2; if (Half && Half <= Has) Is.Main = "Insurance, " + Sum(Half); Is.Other = "No insurance"; }
			else if (J.On == St::Play && J.Turn == Me) { const bool bSplit = J.Can(Me, Move::Split), bDouble = J.Can(Me, Move::Double); if (On == Zone::Bet && (bSplit || bDouble)) { const Chips More = Mine.Hands[size_t(J.Which)].Bet; Is.At = From_(Me, .30, 0); if (bSplit && bDouble) Is.Scroll = "Split or double"; Is.Main = (bSplit && !Split ? "Split, " : "Double, ") + Sum(More); } else if (On != Zone::Dealer && On != Zone::Mine) { Is.At = From_(Me, .47, 0); Is.Main = "Hit"; Is.Other = "Stand"; Is.bCards = true; } }
		}
		else if (Kind == Game::Roulette)
		{
			const Roulette& W = T.Wheel(K); const auto& Mine = W.Places[size_t(Me)]; if (W.On != Roulette::Stage::Bets) return Is; if (On == Zone::Mine) Is.Scroll = "Chip";
			if (On == Zone::Bowl) { Is.At = {WheelX, Top + .12, .1}; if (!Mine.Bets.empty() && !Mine.bReady) Is.Main = "Spin"; else if (Mine.Bets.empty() && !Mine.Last.empty()) Is.Main = "Same again"; }
			if (On == Zone::Felt_) { Is.Spot = SpotAt((P.X + .27) / Fx, 1 - (P.Z + .07) / Fy); const Spot& O = Spots()[size_t(Is.Spot)]; Is.At = SpotOn(O.X, O.Y); Chips Lies = 0; for (const auto& L : Mine.Bets) if (L.Spot == Is.Spot) Lies = L.Sum; if (Chip <= Has && B.Is.Fits(Lies + Chip)) Is.Main = Sum(Chip) + " on " + O.Name() + ", pays " + std::to_string(O.Pays()) + " to 1"; if (Lies) Is.Other = "Take " + Sum(Lies) + " back"; Is.Scroll = "Chip"; }
		}
		else if (Kind == Game::Craps)
		{
			const Craps& C = T.Dice(K); if (C.On != Craps::Stage::Bets) return Is; if (On == Zone::Mine) Is.Scroll = "Chip"; if (On == Zone::Bowl) { Is.At = DiceHome(Me); Is.Main = C.Live(Me) ? "Throw the dice" : ""; if (!C.Live(Me)) Is.Scroll = "Chip"; }
			if (On == Zone::Felt_) { Is.Spot = DiceBetAt(P.X, P.Z); const DiceBet W = DiceBet(Is.Spot); Is.At = DiceSpot(Is.Spot, Me); const Chips Lies = C.Places[size_t(Me)].On[size_t(W)]; if (C.May(Me, W, Chip)) Is.Main = Sum(Chip) + " on " + DiceName(W) + ", pays " + DicePays(W, C.Point); if (Lies && !(W == DiceBet::Pass && C.Point)) Is.Other = "Take " + Sum(Lies) + " back"; Is.Scroll = "Chip"; }
		}
		else
		{
			const Poker& J = T.Holdem(K); if (J.Places[size_t(Me)].bAway) { Is.Main = "I am back"; Is.At = From_(Me, .2, 0); return Is; } if (J.On != Poker::Stage::Bets || J.Turn != Me) { Raise = 0; return Is; } const Chips Call = J.ToCall(Me); const std::string Plain = !Call ? "Check" : (Call == Has ? "All in, " : "Call ") + Sum(Call);
			if (On == Zone::Cards) { Is.At = From_(Me, .2, 0); Is.bCards = true; if (Call) Is.Other = "Fold"; } else if (On != Zone::Dealer) { Is.At = From_(Me, .33, 0); if (J.MayRaise(Me)) Is.Scroll = "Raise"; else Raise = 0; if (Raise) Raise = std::clamp(Raise, std::min(J.MinTo(Me), J.MaxTo(Me)), J.MaxTo(Me)); Is.Main = !Raise ? Plain : (Raise == J.MaxTo(Me) ? "All in, " : J.High ? "Raise to " : "Bet ") + Sum(Raise); if (Raise) Is.Other = Plain; if (On == Zone::Mine) Is.Use.clear(); }
		}
		return Is;
	}

	Felt::Wants Felt::Do(Tables& T, Hand_ H)
	{
		if (T.Where() != int(K)) return Wants::Nothing;
		const int Me = T.Seat(); const Table& B = T.At(K); if (H == Hand_::Use) return Is.Use.empty() ? Wants::Nothing : On == Zone::Dealer ? Wants::Dealer : Wants::Buy; const auto Say = [&](Heard_::What_ W) { Heard.push_back({W, Is.At}); };
		if (H == Hand_::More || H == Hand_::Less)
		{
			const int D = H == Hand_::More ? 1 : -1; if (Is.Scroll == "Chip") { int N = 0; for (size_t I = 0; I < ChipSorts.size(); I++) if (ChipSorts[I] <= Chip) N = int(I); do N += D; while (N >= 0 && N < int(ChipSorts.size()) && ChipSorts[size_t(N)] < B.Is.Least); if (N >= 0 && N < int(ChipSorts.size()) && (D < 0 || ChipSorts[size_t(N)] <= B.Seats[size_t(Me)].Stack)) Chip = ChipSorts[size_t(N)]; } else if (Is.Scroll == "Raise") { const Poker& J = T.Holdem(K); const Chips Low = std::min(J.MinTo(Me), J.MaxTo(Me)), By = std::max(J.Big(), J.High / 4 / J.Big() * J.Big()); Raise = !Raise ? (D > 0 ? Low : 0) : D > 0 ? std::min(Raise + By, J.MaxTo(Me)) : Raise <= Low ? 0 : std::max(Low, Raise - By); } else if (!Is.Scroll.empty()) Split ^= 1; return Wants::Nothing;
		}
		const bool bMain = H == Hand_::Main; if ((bMain ? Is.Main : Is.Other).empty()) return Wants::Nothing;
		if (Kind == Game::Blackjack)
		{
			const Blackjack& J = T.Cards(K); const auto& Mine = J.Places[size_t(Me)]; using St = Blackjack::Stage; if (J.On == St::Bets) { if (!bMain) T.Clear(); else if (On == Zone::Cards) { if (Mine.Bet) T.Go(); else T.Again(); Say(Heard_::Tap); } else T.Bet(0, Mine.Bet + Chip); } else if (J.On == St::Insure) T.Insure(bMain); else if (On == Zone::Bet && Is.Other.empty()) { T.Play(Is.Main[0] == 'S' ? Move::Split : Move::Double); Split = 0; } else { T.Play(bMain ? Move::Hit : Move::Stand); Say(bMain ? Heard_::Tap : Heard_::Slide); }
		}
		else if (Kind == Game::Craps) { if (On == Zone::Bowl) T.Go(); else if (bMain) T.Bet(Is.Spot, Chip); else T.Take(Is.Spot); }
		else if (Kind == Game::Roulette) { const auto& Mine = T.Wheel(K).Places[size_t(Me)]; if (On == Zone::Bowl) { if (Mine.Bets.empty()) T.Again(); else T.Go(); } else if (bMain) T.Bet(Is.Spot, Chip); else T.Take(Is.Spot); }
		else { if (T.Holdem(K).Places[size_t(Me)].bAway) T.Away(false); else if (On == Zone::Cards) T.Fold(); else if (bMain && Raise) T.To(Raise); else { T.Call(); Say(Heard_::Tap); } Raise = 0; }
		Is = {}; return Wants::Nothing; // one click does one thing, until the table has answered and they have looked again
	}

	std::vector<Felt::Label> Felt::Labels(const Tables& T) const
	{
		std::vector<Label> L; if (!T.Ready()) return L; const int Me = T.Where() == int(K) ? T.Seat() : -1; const Vec Up{0, .05, 0}; const auto Sum = [](Chips C) { return Dollars(double(C)); }; const Table& B = T.At(K); for (int S = 0; S < int(B.Seats.size()); S++) if (B.Seats[size_t(S)].Who && !B.Seats[size_t(S)].bGoing && S != Me) L.push_back({ChairAt(Kind, S).Eyes + Vec{0, .30, 0}, T.NameOf(B.Seats[size_t(S)].Who)});
		if (Kind == Game::Blackjack)
		{
			const Blackjack& J = T.Cards(K); if (!J.Dealer.empty()) { std::vector<Card> C; for (const Card& O : J.Dealer) if (O.Known()) C.push_back(O); if (!C.empty()) L.push_back({Vec{0, Top, -.28} + Up, std::to_string(Count(C).Points)}); }
			for (int S = 0; S < int(J.Places.size()); S++) { const auto& P = J.Places[size_t(S)]; if (P.Bet) L.push_back({From_(S, .30, .05) + Up * .5, Sum(P.Bet), S == Me}); const double N = double(P.Hands.size()); for (size_t H = 0; H < P.Hands.size(); H++) { const Hand& O = P.Hands[H]; if (O.Cards.empty()) continue; const std::string How = O.Is == Fate::None ? O.Natural() ? "Blackjack" : std::to_string(Count(O.Cards).Points) : O.Is == Fate::Lost ? Count(O.Cards).Points > 21 ? "Bust" : "Lost" : O.Is == Fate::Push ? "Push" : "+" + Sum(O.Got - O.Bet); L.push_back({From_(S, .56, (double(H) - (N - 1) / 2) * (N > 2 ? .066 : .10)) + Up * .6, How, S == Me, O.Is == Fate::Won || O.Is == Fate::Natural}); } }
		}
		else if (Kind == Game::Poker)
		{
			const Poker& J = T.Holdem(K); if (J.All()) L.push_back({Vec{0, Top, .10} + Up, "Pot " + Sum(J.All())}); for (int S = 0; S < int(J.Places.size()); S++) { const auto& P = J.Places[size_t(S)]; if (P.Won) L.push_back({From_(S, .24, 0) + Up * 1.4, "+" + Sum(P.Won) + (P.Hand ? "  " + WorthName(P.Hand) : ""), S == Me, true}); else if (P.bOpen && P.Hand) L.push_back({From_(S, .24, 0) + Up * 1.4, WorthName(P.Hand), S == Me}); else if (P.Bet) L.push_back({From_(S, .33, .02) + Up, Sum(P.Bet), S == Me}); }
			if (Me >= 0 && Peek > .6 && J.Places[size_t(Me)].Cards[0].Known() && J.Places[size_t(Me)].bIn) { std::vector<Card> C = J.Board; C.insert(C.end(), J.Places[size_t(Me)].Cards.begin(), J.Places[size_t(Me)].Cards.end()); L.push_back({From_(Me, .165, -.02) + Up * 2.2, WorthName(Worth(C)), true}); }
		}
		else if (Kind == Game::Craps)
		{
			const Craps& C = T.Dice(K); const int N = C.Dice[0] + C.Dice[1]; if (C.On == Craps::Stage::Pay) for (const Thing& O : Things) if (O.Is == ThingIs::Die) { L.push_back({O.At + Up * 2, std::to_string(N) + (N == 7 && !C.Point ? "" : C.Dice[0] == C.Dice[1] && (N == 4 || N == 6 || N == 8 || N == 10) ? ", the hard way" : "")}); break; }
			if (C.On == Craps::Stage::Bets && C.Shooter >= 0 && C.Shooter != Me) L.push_back({DiceHome(C.Shooter) + Up, "Throws"}); for (int S = 0; S < int(C.Places.size()); S++) if (C.On == Craps::Stage::Pay && C.Places[size_t(S)].Won) L.push_back({From_(S, .13, 0) + Up * 1.6, "+" + Sum(C.Places[size_t(S)].Won), S == Me, true});
		}
		else { const Roulette& W = T.Wheel(K); if (W.On == Roulette::Stage::Pay) L.push_back({{WheelX, Top + .22, 0}, std::to_string(W.Number) + (W.Number ? Red(W.Number) ? " red" : " black" : "")}); for (int S = 0; S < int(W.Places.size()); S++) if (W.On == Roulette::Stage::Pay && W.Places[size_t(S)].Won) L.push_back({From_(S, .13, 0) + Up * 1.6, "+" + Sum(W.Places[size_t(S)].Won), S == Me, true}); }
		return L;
	}
}
