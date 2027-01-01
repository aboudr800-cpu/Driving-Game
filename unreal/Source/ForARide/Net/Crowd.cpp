#include "Net/Crowd.h"
#include <algorithm>
#include <cmath>
#include <queue>

namespace Ride::Casino
{
	static double CrowdEase(double T) { T = Clamp(T, 0, 1); return T * T * (3 - 2 * T); }
	constexpr double SitFor = 1.6, Cell = .2; constexpr int Cw = 164, Ch = 112; // the hall as a net of squares

	Vec Crowd::Way::Of(double D) const { if (P.empty()) return {}; D = Clamp(D, 0, Long); size_t K = 1; while (K + 1 < P.size() && S[K] < D) K++; if (P.size() < 2) return P[0]; const double L = S[K] - S[K - 1]; return P[K - 1] + (P[K] - P[K - 1]) * (L > 1e-9 ? (D - S[K - 1]) / L : 0); }

	double Crowd::Way::Keep(double D) const { if (Side.empty()) return 0; const double A = Clamp(D / .2, 0, double(Side.size() - 1)); const size_t K = size_t(A), N = std::min(K + 1, Side.size() - 1); return Mix(Side[K], Side[N], A - double(K)); }

	Vec Crowd::Pos(int I) { return {-16.4 + (I % Cw) * Cell, 0, -16 + (I / Cw) * Cell}; }
	int Crowd::Nr(const Vec& P) { return std::clamp(int(std::lround((P.Z + 16) / Cell)), 0, Ch - 1) * Cw + std::clamp(int(std::lround((P.X + 16.4) / Cell)), 0, Cw - 1); }
	bool Crowd::Open(const Vec& P, double Wide) const { const Vec W = In->ToWorld(P); std::vector<Solid> By; In->Walls(W.X, W.Z, Wide, By); return By.empty() && P.Z < 5.7; }
	bool Crowd::Clear(const Vec& P, double Wide) const { if (Wide < .30 && !Sure.empty()) if (const int I = Nr(P); Sure[size_t(I)] && (Pos(I) - P).Length() < .145) return true; for (const Vec& S : Seats) if (std::hypot(S.X - P.X, S.Z - P.Z) < Wide + .22) return false; return Open(P, Wide); }
	bool Crowd::Line(const Vec& A, const Vec& B) const { const double L = (B - A).Length(); for (double D = 0; D < L; D += .08) if (!Clear(A + (B - A) * (D / L), .29)) return false; return true; }
	bool Crowd::Find(const Vec& A, const Vec& B, Way& W) const // the shortest way, then pulled straight, then its corners rounded
	{
		W = Way(); bool bFound = true; const int From = Nr(A), To = Nr(B); std::vector<double> G(Free.size(), 1e9); std::vector<int> By(Free.size(), -1); std::priority_queue<std::pair<double, int>, std::vector<std::pair<double, int>>, std::greater<>> Q; G[size_t(From)] = 0; Q.push({0, From});
		while (!Q.empty()) { const auto [F, I] = Q.top(); Q.pop(); if (I == To) break; const int X = I % Cw, Z = I / Cw; for (int Dz = -1; Dz < 2; Dz++) for (int Dx = -1; Dx < 2; Dx++) { const int U = X + Dx, V = Z + Dz, J = V * Cw + U; if ((!Dx && !Dz) || U < 0 || V < 0 || U >= Cw || V >= Ch || (!Free[size_t(J)] && J != To) || (Dx && Dz && !(Free[size_t(Z * Cw + U)] && Free[size_t(V * Cw + X)]))) continue; const double N = G[size_t(I)] + std::hypot(Dx, Dz) * Cell; if (N < G[size_t(J)] - 1e-9) { G[size_t(J)] = N; By[size_t(J)] = I; Q.push({N + (Pos(J) - Pos(To)).Length(), J}); } } }
		if (From != To && By[size_t(To)] < 0) { bFound = false; W.P = {A, B}; } else { std::vector<Vec> L{B}; for (int I = By[size_t(To)]; I >= 0 && I != From; I = By[size_t(I)]) L.push_back(Pos(I)); L.push_back(A); std::reverse(L.begin(), L.end()); W.P = {A}; for (size_t K = 0; K + 1 < L.size();) { size_t N = L.size() - 1; while (N > K + 1 && !Line(L[K], L[N])) N--; W.P.push_back(L[N]); K = N; } }
		for (int R = 0; R < 3; R++) { std::vector<Vec> N{W.P.front()}; for (size_t K = 0; K + 1 < W.P.size(); K++) { const Vec D = W.P[K + 1] - W.P[K]; const double L = D.Length(), C = std::min(.3 / (1 << R), L * .3); if (L < 1e-6) continue; if (K) N.push_back(W.P[K] + D * (C / L)); if (K + 2 < W.P.size()) N.push_back(W.P[K + 1] - D * (C / L)); } N.push_back(W.P.back()); W.P = N; }
		W.S = {0}; for (size_t K = 1; K < W.P.size(); K++) W.S.push_back(W.Long += (W.P[K] - W.P[K - 1]).Length());
		std::vector<double> Room; for (double D = 0; D <= W.Long + .2; D += .2) { const Vec Ago = W.Of(D - .25), B_ = W.Of(D + .25), Dir = (B_ - Ago).Length() > 1e-6 ? (B_ - Ago).Unit() : Vec{0, 0, -1}; double Most = 0; for (const double By_ : {.07, .14, .20}) if (Clear(W.Of(D) + Vec{-Dir.Z, 0, Dir.X} * By_, .24)) Most = By_; else break; Room.push_back(Most * CrowdEase(std::min(D, W.Long - D))); }
		W.Side = Room; for (size_t K = 0; K < Room.size(); K++) { double Least = 9, Sum = 0; int N = 0; for (int J = -5; J < 6; J++) { const size_t I = size_t(std::clamp(int(K) + J, 0, int(Room.size()) - 1)); if (std::abs(J) < 3) Least = std::min(Least, Room[I]); Sum += Room[I]; N++; } W.Side[K] = std::min(Least, Sum / N); } return bFound;
	}

	Crowd::Crowd(const House& Of) : In([&Of] { auto C = std::make_shared<House>(Of); C->bGate = true; C->Company({}, {}); return C; }())
	{
		const House& H = *In; 		Free.resize(size_t(Cw * Ch)); for (size_t K = 0; K < H.Is.Tables.size(); K++) for (int C = 0; C < 6; C++) Seats.push_back(H.ToHouse(H.ToWorld(K, Felt::ChairAt(H.Is.Tables[K].Is, C).At))); for (size_t K = H.Is.Tables.size(); K < H.Is.Tables.size() + H.Is.Machines.size(); K++) Seats.push_back(H.ToHouse(H.ToWorld(K, {0, 0, .86}))); // nobody walks through a chair
		for (int I = 0; I < Cw * Ch; I++) Free[size_t(I)] = Clear(Pos(I), .32); { std::vector<uint8_t> Wide(Free.size()); for (int I = 0; I < Cw * Ch; I++) Wide[size_t(I)] = Free[size_t(I)] && Clear(Pos(I), .45); Sure = Wide; }
		for (const auto& D : H.Is.Guests) { if (size_t(D.Who) >= All.size()) All.resize(size_t(D.Who) + 1); All[size_t(D.Who)].Stops.push_back({D, {}, {}, 0, 0, {}}); }
		for (size_t K = 0; K < All.size(); K++)
		{
			One& O = All[K]; O.bWaiter = !O.Stops.empty() && O.Stops[0].Is.What == "tray"; O.Pace = O.bWaiter ? WaiterPace : 1.0 + .05 * double(K * 7 % 5);
			for (Stop_& S : O.Stops) { S.Seat = {S.Is.X, 0, S.Is.Z}; S.Stand = S.Seat; if (S.Is.What == "slot" || S.Is.What == "low") { double Best = 1e9; const Vec Out{std::sin(S.Is.Turn), 0, std::cos(S.Is.Turn)}; const Vec Goal = S.Seat + Out * (S.Is.What == "slot" ? .5 : -.45); for (int I = 0; I < Cw * Ch; I++) if (Free[size_t(I)]) if (const double L = (Pos(I) - Goal).Length() + .4 * (Pos(I) - S.Seat).Length(); L < Best) { Best = L; S.Stand = Pos(I); } if ((S.Stand - S.Seat).Length() > 1.25) bLost = true; } else if (!Clear(S.Stand, .24)) bLost = true; }
			double T = 0; for (size_t I = 0; I < O.Stops.size(); I++) { Stop_& S = O.Stops[I]; if (!Find(S.Stand, O.Stops[(I + 1) % O.Stops.size()].Stand, S.Next)) bLost = true; S.From = T; T += S.Is.For; S.Till = T; T += S.Next.Long / O.Pace + 1.2; } O.Long = T; O.Off = std::fmod(double(K) * 97.3, std::max(1., T));
		}
	}

	Guest Crowd::Flat(size_t K, double Time) const
	{
		const One& O = All[K]; Guest G; G.bWaiter = O.bWaiter; if (O.Stops.empty() || O.Long <= 0) return G; const double T = std::fmod(Time + O.Off, O.Long); const Stop_* S = &O.Stops.back(); for (const Stop_& A : O.Stops) if (T >= A.From) S = &A; const size_t Nr = size_t(S - O.Stops.data());
		const std::string& W = S->Is.What; if (T < S->Till)
		{
			const bool bSeat = W == "slot" || W == "low"; G.For = T - S->From; G.Is = W == "slot" ? Doing_::Slot : W == "low" ? Doing_::Low : W == "glass" ? Doing_::Glass : W == "tray" ? Doing_::Tray : Doing_::Stands; G.Down = bSeat ? CrowdEase(std::min(G.For, S->Till - T) / SitFor) : 0; G.At = S->Stand + (S->Seat - S->Stand) * G.Down; G.Machine = W == "slot" ? S->Is.Machine : -1;
			const Way &Came = O.Stops[(Nr + O.Stops.size() - 1) % O.Stops.size()].Next, &Out = S->Next; const auto Ways = [](const Vec& D) { return std::atan2(-D.X, -D.Z); }; const double A = Ways(Came.Of(Came.Long) - Came.Of(Came.Long - .4)), B = Ways(Out.Of(.4) - Out.Of(0)), Here = S->Is.Turn; const auto Round_ = [](double X, double Y, double Q) { return X + std::remainder(Y - X, 2 * Pi) * CrowdEase(Q); }; // they come in one way, turn, and turn again to go
			G.Yaw = G.For < 1.3 ? Round_(A, Here, G.For / 1.1) : S->Till - T < 1.3 ? Round_(B, Here, (S->Till - T) / 1.1) : Here; return G;
		}
		G.Is = O.bWaiter ? Doing_::Tray : Doing_::Walks; Walks(G, S->Next, O.Pace, T - S->Till); return G;
	}

	void Crowd::Walks(Guest& G, const Way& N, double V, double U)
	{
		const double All_ = Takes(N, V); U = Clamp(U, 0, All_); double D = U < 1.2 ? V * U * U / 2.4 : V * (U - .6), Now = U < 1.2 ? V * U / 1.2 : V; if (const double Left = All_ - U; Left < 1.2) { D = N.Long - V * Left * Left / 2.4; Now = V * Left / 1.2; } if (N.Long < 1.2 * V) { D = N.Long * CrowdEase(U / All_); Now = V * .5; }
		D = Clamp(D, 0, N.Long); const Vec A = N.Of(D - .25), B = N.Of(D + .25), Dir = (B - A).Length() > 1e-6 ? (B - A).Unit() : Vec{0, 0, -1}; G.Yaw = std::atan2(-Dir.X, -Dir.Z); const double Keep = N.Keep(D); G.At = N.Of(D) + Vec{-Dir.Z, 0, Dir.X} * Keep; G.Speed = Now; G.Phase = D / (.4 + .245 * V); // everybody keeps to the right a little, so that two who meet do not collide
	}

	int Crowd::Waiter() const { for (size_t K = 0; K < All.size(); K++) if (All[K].bWaiter) return int(K); return -1; }
	Vec Crowd::Bar(double& Turn) const { const int K = Waiter(); if (K < 0) return {}; const Stop_& S = All[size_t(K)].Stops[0]; Turn = S.Is.Turn; return S.Stand; } // his round begins at the bar
	bool Crowd::Spot(const Vec& Goal, const Vec& From, double Far, Vec& Is) const { double Best = Far; bool bIs = false; for (int I = 0; I < Cw * Ch; I++) if (Free[size_t(I)]) if (const double L = (Pos(I) - Goal).Length(); L < Best && (Pos(I) - From).Length() < Far + .5) { Best = L; Is = Pos(I); bIs = true; } return bIs; }
	double Crowd::Joins(size_t K, const Vec& From, double Time, Way& W, double& Turn) const
	{
		const One& O = All[K]; std::vector<std::pair<double, size_t>> Order; const auto When = [&](const Stop_& S, double Long) { const double There = Time + Long / O.Pace + 1.2 + 1 /* to turn */, T = std::fmod(There + O.Off, O.Long), First = S.From + 1.4, Last = S.Till - 1.6; return There + (T < First ? First - T : T <= Last ? 0 : O.Long - T + First); }; // he may have to wait there for his own round
		for (size_t I = 0; I < O.Stops.size(); I++) Order.push_back({When(O.Stops[I], (O.Stops[I].Stand - From).Length() * 1.15), I}); std::sort(Order.begin(), Order.end()); const Stop_& S = O.Stops[Order[0].second]; Find(From, S.Stand, W); Turn = S.Is.Turn; return When(S, W.Long);
	}

	double Crowd::Reels(int Machine, double For, Stop3& Was, Stop3& Stop)
	{
		constexpr double Every = 6.5; const int N = std::max(0, int(std::floor((For - 3) / Every))); const auto Any = [Machine](int Nr) { Stop3 S; uint32_t H = uint32_t(Machine * 7919 + Nr * 104729 + 13); for (uint8_t& B : S) { H ^= H << 13; H ^= H >> 17; H ^= H << 5; B = uint8_t(H % uint32_t(Stops)); } return S; }; Was = Any(N); Stop = Any(N + 1); return std::max(0., For - 3 - N * Every);
	}
}
