#include "Net/House.h"
#include <algorithm>
#include <cmath>
#include <sstream>

namespace Ride::Casino
{
	static double HouseEase(double T) { T = Clamp(T, 0, 1); return T * T * (3 - 2 * T); }
	std::optional<HousePlan> HousePlan::Read(const std::string& Text)
	{
		HousePlan P; std::istringstream In(Text); std::string W; bool bAt = false; const auto Box = [&In] { Solid S; In >> S.X >> S.Z >> S.Ux >> S.Uz >> S.A >> S.B; return S; };
		while (In >> W)
		{
			if (W == "at") { In >> P.At.X >> P.At.Y >> P.At.Z >> P.Yaw; bAt = true; } else if (W == "doors") In >> P.Door >> P.DoorsZ; else if (W == "wall") P.Walls.push_back(Box()); else if (W == "block") P.Blocks.push_back(Box()); else if (W == "ground") In >> P.Ground; else if (W == "cage") In >> P.CageX >> P.CageZ >> P.CageHalf;
			else if (W == "floor") { Floor F{}; In >> F.X0 >> F.X1 >> F.Z0 >> F.Z1 >> F.Y; F.To = F.Y; P.Floors.push_back(F); } else if (W == "steps") { Floor F{}; In >> F.X0 >> F.X1 >> F.Z0 >> F.Z1 >> F.Y >> F.To >> F.Along; P.Floors.push_back(F); }
			else if (W == "machine") { Stands S; int Kind = 0; In >> S.X >> S.Z >> S.Turn >> Kind >> S.Y; P.Machines.push_back(S); P.Kinds.push_back(Kind); } else if (W == "bar") In >> P.Bar.X >> P.Bar.Z >> P.Bar.Half >> P.Bar.Y; else if (W == "fortune") In >> P.Fortune.X >> P.Fortune.Z >> P.Fortune.Half >> P.Fortune.Y; else if (W == "stage") In >> P.Stage.X >> P.Stage.Z >> P.Stage.Half >> P.Stage.Y; else if (W == "jackpot") In >> P.Jackpot.X >> P.Jackpot.Z >> P.Jackpot.Half >> P.Jackpot.Y; else if (W == "board") In >> P.Board.X >> P.Board.Z >> P.BoardTurn >> P.Board.Y; // Half: how wide it is, half; Y: the bar's floor, the hub, the top of the stage, the sign's digits
			else if (W == "atm") { In >> P.Atm.X >> P.Atm.Z >> P.Atm.Turn; P.bAtm = true; } else if (W == "wins") { In >> P.Wins.X >> P.Wins.Z >> P.Wins.Turn >> P.Wins.Y; P.bWins = true; } else if (W == "valet") { In >> P.Valet.X >> P.Valet.Z >> P.Valet.Turn; P.bValet = true; } else if (W == "guard") { Stood S; In >> S.X >> S.Z >> S.Turn >> S.Y; P.Guards.push_back(S); } else if (W == "gate") In >> P.GateX0 >> P.GateX1 >> P.GateZ; else if (W == "guest") { Does S; In >> S.Who >> S.What >> S.X >> S.Z >> S.Turn >> S.For >> S.Machine; P.Guests.push_back(S); }
			else if (W == "table") { Stands S; std::string G; In >> G >> S.X >> S.Z >> S.Turn >> S.Y >> S.Least; S.Is = G == "roulette" ? Game::Roulette : G == "poker" ? Game::Poker : G == "craps" ? Game::Craps : Game::Blackjack; P.Tables.push_back(S); } else return {};
			if (!In) return {};
		}
		if (!bAt || P.Tables.empty()) return {}; return P;
	}
	static Vec Turned(const Vec& P, double Yaw) { const double C = std::cos(Yaw), S = std::sin(Yaw); return {P.X * C + P.Z * S, P.Y, P.Z * C - P.X * S}; }
	House::House(HousePlan P) : Is(std::move(P)) { for (const Solid& S : Is.Walls) { const Vec A = ToWorld({S.X, 0, S.Z}), U = Turned({S.Ux, 0, S.Uz}, Is.Yaw); Mine.push_back({A.X, A.Z, U.X, U.Z, S.A, S.B}); } }
	Vec House::ToWorld(const Vec& P) const { return Is.At + Turned(P, Is.Yaw); } Vec House::ToHouse(const Vec& P) const { return Turned(P - Is.At, -Is.Yaw); }
	Vec House::ToWorld(size_t K, const Vec& P) const { const auto& S = Stand_(K); return ToWorld(Turned(P, S.Turn) + Vec{S.X, S.Y, S.Z}); } Vec House::ToTable(size_t K, const Vec& P) const { const auto& S = Stand_(K); return Turned(ToHouse(P) - Vec{S.X, S.Y, S.Z}, -S.Turn); }
	bool House::Inside(const Vec& W) const { const Vec P = ToHouse(W); for (const auto& F : Is.Floors) if (F.Z1 <= Is.DoorsZ + .2 && P.X > F.X0 && P.X < F.X1 && P.Z > F.Z0 && P.Z < F.Z1) return true; return false; }

	void House::Walls(double X, double Z, double Reach, std::vector<Solid>& Out) const
	{
		if (std::hypot(X - Is.At.X, Z - Is.At.Z) > 40 + Reach) return; const auto Same = [this](const Solid& S) { const Vec P = ToHouse({S.X, 0, S.Z}); for (const Solid& B : Is.Blocks) if (std::hypot(P.X - B.X, P.Z - B.Z) < .4) return true; return false; }; std::erase_if(Out, Same); // the block that keeps cars out
		const auto Near_ = [&](const Solid& S) { const double Dx = X - S.X, Dz = Z - S.Z, U = std::abs(Dx * S.Ux + Dz * S.Uz) - S.A, V = std::abs(Dz * S.Ux - Dx * S.Uz) - S.B; return std::hypot(std::max(0., U), std::max(0., V)) < Reach; }; for (const auto* L : {&Mine, &Folk}) for (const Solid& S : *L) if (Near_(S)) Out.push_back(S);
		if (!bGate && Is.GateX1 > Is.GateX0) { const Vec M = ToWorld({(Is.GateX0 + Is.GateX1) / 2, 0, Is.GateZ}), U = Turned({1, 0, 0}, Is.Yaw); if (const Solid R{M.X, M.Z, U.X, U.Z, (Is.GateX1 - Is.GateX0) / 2, .06}; Near_(R)) Out.push_back(R); }
		for (const double E : {-1., 1.}) { const Vec M = ToWorld({E * Is.Door * (.5 + .94 * Slid), 0, Is.DoorsZ - .05}), U = Turned({1, 0, 0}, Is.Yaw); const Solid D{M.X, M.Z, U.X, U.Z, Is.Door / 2, .05}; if (Near_(D)) Out.push_back(D); }
	}
	bool House::Behind(const Vec& W) const { const Vec P = ToHouse(W); return Is.GateX1 > Is.GateX0 && P.Z < Is.GateZ && P.X > Is.GateX0 - 1.4 && Inside(W); }
	void House::Company(const std::vector<Vec>& Standing, const Vec& Me) { std::vector<Solid> New; for (const Vec& P : Standing) { bool bWas = false; for (const Solid& S : Folk) bWas |= std::hypot(S.X - P.X, S.Z - P.Z) < .05; if (bWas || std::hypot(P.X - Me.X, P.Z - Me.Z) > .62) New.push_back({P.X, P.Z, 1, 0, .17, .17}); } Folk = std::move(New); }
	double House::FloorAt(double X, double Z) const { double Y = 0; for (const auto& F : Is.Floors) if (X > F.X0 && X < F.X1 && Z > F.Z0 && Z < F.Z1) Y = !F.Along ? F.Y : F.Y + (F.To - F.Y) * (F.Along == 1 ? (X - F.X0) / (F.X1 - F.X0) : (Z - F.Z0) / (F.Z1 - F.Z0)); return Y; }
	bool House::Under(double X, double Z, double& H) const
	{
		const Vec P = ToHouse({X, Is.At.Y, Z}); const HousePlan::Floor* On = nullptr; for (const auto& F : Is.Floors) if (P.X > F.X0 && P.X < F.X1 && P.Z > F.Z0 && P.Z < F.Z1) On = &F; if (!On) return false; H = Is.At.Y + FloorAt(P.X, P.Z);
		if (On->Z1 > Is.DoorsZ + .2) { const double Edge = std::min({On->Z1 - P.Z, P.X - On->X0, On->X1 - P.X}); H -= (1 - HouseEase(Edge / .28)) * (On->Y - Is.Ground); } return true; // the terrace, and its step
	}
	void House::Step(const std::vector<Vec>& Near_, double Dt)
	{
		bool bOpen = false; for (const Vec& W : Near_) { const Vec P = ToHouse(W); if (std::abs(P.X) < 2.2 && std::abs(P.Z - Is.DoorsZ) < 2.6 && std::abs(P.Y) < 2) bOpen = true; } const double Was = Slid; Slid = Clamp(Slid + (bOpen ? Dt / .9 : -Dt / 1.3), 0, 1); if ((bOpen && Was <= 0 && Slid > 0) || (!bOpen && Was >= 1 && Slid < 1)) bSlides = true;
	}

	House::Offer House::Near(const Vec& Pos, double Look, const Tables& T, const std::vector<Vec>& Others) const
	{
		Offer O; const Vec Me = ToHouse(Pos), Way{-std::sin(Look), 0, -std::cos(Look)}; if (Is.bValet) { const Vec To = ToWorld({Is.Valet.X, Is.Ground, Is.Valet.Z}) - Pos; const double L = std::hypot(To.X, To.Z); if (L < 1.9) { O.bValet = To.X * Way.X + To.Z * Way.Z > .5 * L; return O; } } if (std::abs(Me.Y) > 1.2) return O; const auto Takes = [&Others](const Vec& At) { for (const Vec& P : Others) if (std::hypot(P.X - At.X, P.Z - At.Z) < .4) return true; return false; }; double Best = .95; for (size_t K = 0; K < Is.Tables.size() && K < T.Count(); K++) for (int C = 0; C < int(T.At(K).Seats.size()); C++)
		{
			const Vec At = ToWorld(K, Felt::ChairAt(Is.Tables[K].Is, C).At), Mid = ToWorld(K, {0, 0, 0}), D = At - Pos; const double L = std::hypot(D.X, D.Z); if (L >= Best) continue; const Vec In = Mid - Pos; if (In.X * Way.X + In.Z * Way.Z < .1 * std::hypot(In.X, In.Z) && D.X * Way.X + D.Z * Way.Z < .6 * L) continue;
			const auto& S = T.At(K).Seats[size_t(C)]; if (S.Who && !Tables::Bot(S.Who)) continue; if (S.Who && T.Kind(K) != Game::Poker) continue; if (!S.Who && !Takes(At)) { Best = L; O.Table = int(K); O.Chair = C; }
		}
		for (size_t M = 0; M < Is.Machines.size(); M++) { const size_t K = Is.Tables.size() + M; const Vec At = ToWorld(K, Seat_(int(K), 0).At), D = At - Pos, In = ToWorld(K, {}) - Pos; const double L = std::hypot(D.X, D.Z); if (L < Best && In.X * Way.X + In.Z * Way.Z > .5 * std::hypot(In.X, In.Z) && !Takes(At)) { Best = L; O.Table = int(K); O.Chair = 0; } }
		if (O.Table >= 0 && size_t(O.Table) < Is.Tables.size()) { O.bFeet = Is.Tables[size_t(O.Table)].Is == Game::Roulette; return O; } // at the roulette people stand all round, the wheel's end too
		if (O.Table < 0) for (size_t K = 0; K < Is.Tables.size() && K < T.Count(); K++) if (Is.Tables[K].Is == Game::Roulette) if (const Vec P = ToTable(K, Pos); std::abs(P.X) < 2.25 && P.Z > -1.0 && P.Z < 1.5) { const Vec In = ToWorld(K, {Clamp(P.X, -1.2, 1.2), 0, 0}) - Pos; if (In.X * Way.X + In.Z * Way.Z < .5 * std::hypot(In.X, In.Z)) continue; double Least = 99; for (int C = 0; C < int(T.At(K).Seats.size()); C++) if (!T.At(K).Seats[size_t(C)].Who) if (const double L = (Felt::ChairAt(Game::Roulette, C).At - P).Length(); L < Least) { Least = L; O.Table = int(K); O.Chair = C; O.bFeet = O.bOnly = true; } }
		if (O.Table >= 0) return O; const auto Faces = [&](const Vec& P) { const Vec To = ToWorld(P) - Pos; return To.X * Way.X + To.Z * Way.Z > .6 * std::hypot(To.X, To.Z); }; if (const auto& F = Is.Fortune; F.Half > 0 && std::abs(Me.X - F.X) < F.Half + .3 && Me.Z > F.Z && Me.Z < F.Z + 2 && Faces({F.X, 0, F.Z})) O.bFortune = true; else if (const auto& B = Is.Bar; B.Half > 0 && std::abs(Me.X - B.X) < B.Half && Me.Z > B.Z && Me.Z < B.Z + 1.45 && Faces({Me.X, 0, B.Z - .3})) O.bBar = true;
		if (Is.CageHalf > 0 && std::abs(Me.X - Is.CageX) < Is.CageHalf + .1 && Me.Z < Is.CageZ && Me.Z > Is.CageZ - 1.3) { const Vec To = ToWorld({Me.X, 0, Is.CageZ}) - Pos; if (To.X * Way.X + To.Z * Way.Z > .5 * std::hypot(To.X, To.Z)) O.bCage = true; } if (Is.bAtm) { const Vec To = ToWorld({Is.Atm.X, 0, Is.Atm.Z}) - Pos; const double L = std::hypot(To.X, To.Z); if (L < 1.15 && To.X * Way.X + To.Z * Way.Z > .6 * L) O.bCage = true; } if (!bGate && Is.GateX1 > Is.GateX0 && Me.X > Is.GateX0 - .3 && Me.X < Is.GateX1 + .3 && Me.Z > Is.GateZ && Me.Z < Is.GateZ + 1.3 && Faces({Me.X, 0, Is.GateZ - .5})) O.bGate = true; return O;
	}

	Chair_ House::Seat_(int K, int C) const { return Slot(K) ? Chair_{{0, 0, .86}, 0, {0, 1.42, .74}} : Felt::ChairAt(Is.Tables[size_t(K)].Is, C); }
	Vec House::Place(int K, int C, double Back, double Side) const { const Chair_ H = Seat_(K, C); return ToWorld(size_t(K), H.At + Vec{std::sin(H.Yaw), 0, std::cos(H.Yaw)} * Back + Vec{std::cos(H.Yaw), 0, -std::sin(H.Yaw)} * Side); }
	bool House::Free(const Vec& P) const { std::vector<Solid> By; Walls(P.X, P.Z, Walker::Wide + .02, By); return By.empty(); }
	void House::Sit(const Walker& Who, int K, int C, bool bStanding) { bFeet = bStanding; bStrayed = false; Sees = Who.Eyes(); State = bFeet ? Now_::In : Now_::Down; Where = K; Which = C; Since = 0; From = Who.Eyes(0).At; Yaw = Who.Yaw; Pitch = Who.Pitch; Lean = 0; }
	void House::Rise()
	{
		if (bFeet) { Off(); return; } if (State != Now_::In && State != Now_::Down) return; State = Now_::Up; Since = 0; Stand = Place(Where, Which, .62, 0); for (const auto& [B, S] : {std::pair{.52, 0.}, std::pair{.62, 0.}, std::pair{.75, 0.}, std::pair{.45, .55}, std::pair{.45, -.55}, std::pair{.1, .6}, std::pair{.1, -.6}, std::pair{.95, .3}, std::pair{.95, -.3}}) if (const Vec P = Place(Where, Which, B, S); Free(P)) { Stand = P; break; } // behind the chair, or beside it
	}
	void House::Keep(Walker& Who, double TurnBy, double LookBy, double Dt)
	{
		if (State == Now_::Away) return; if (bFeet) { Sees = Who.Eyes(); const Vec P = ToTable(size_t(Where), Who.Pos); bStrayed = std::abs(P.X) > 2.9 || std::abs(P.Z) > 2.1; return; } const Chair_ H = Seat_(Where, Which); const double Ahead = YawOf(size_t(Where)) + H.Yaw; double Off_ = std::remainder(Yaw - Ahead, 2 * Pi); Since += Dt;
		if (State == Now_::Down) { const double Pull = 1 - std::exp(-Dt * 5); if (std::abs(Off_) > .9) Off_ += (Sign(Off_) * .9 - Off_) * Pull; Pitch += ((Slot(Where) ? -.16 : -.42) - Pitch) * Pull * .6; if (Since > 1.15) { State = Now_::In; Since = 0; } }
		Off_ = State == Now_::Up ? Off_ - TurnBy : Clamp(Off_ - TurnBy, -2.3, 2.3); Yaw = Ahead + Off_; Pitch = Clamp(Pitch + LookBy, -1.25, 1.1); const double Want = State == Now_::In && !Slot(Where) ? HouseEase((-Pitch - .55) / .5) * (1 - HouseEase((std::abs(Off_) - .5) / .5)) : 0; Lean += (Want - Lean) * (1 - std::exp(-Dt * 6)); // who looks down at the table bends a little over it
		Who.Pos = ToWorld(size_t(Where), H.At); Who.Vel = {}; Who.Speed = 0; Who.Low = 0; Who.bAir = false; Who.Yaw = Yaw; Who.Pitch = Pitch; Who.Body = Ahead;
		if (State == Now_::Up) { const double S = HouseEase(Since / .95); Who.Pos = Who.Pos + (Stand - Who.Pos) * S; if (Since > .95) { Who.Pos = Stand; Who.Body = Yaw; Off(); } }
	}
	Gaze House::Eyes() const
	{
		if (bFeet) return Sees; Gaze G; G.Yaw = Yaw; G.Pitch = Pitch; if (State == Now_::Away) return G; const Chair_ H = Seat_(Where, Which); const Vec Sits = ToWorld(size_t(Where), H.Eyes + Vec{-std::sin(H.Yaw), -.35, -std::cos(H.Yaw)} * (.12 * Lean)); if (State == Now_::In) { G.At = Sits; return G; }
		const bool bDown = State == Now_::Down; const double S = HouseEase(Since / (bDown ? 1.15 : .95)), Y = HouseEase(bDown ? (Since - .3) / .85 : Since / .7); const Vec A = bDown ? From : Sits, B = bDown ? Sits : Stand + Vec{0, Eye0, 0}; G.At = A + (B - A) * S; G.At.Y = A.Y + (B.Y - A.Y) * Y; G.Roll = .02 * std::sin(Pi * S) * (bDown ? 1 : -1); return G;
	}
}
