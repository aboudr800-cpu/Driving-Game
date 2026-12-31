#include "Net/Valet.h"
#include <algorithm>
#include <cmath>

namespace Ride::Casino
{
	// A car's yaw: 0 looks towards -z, and grows to the left. Dubins: turn, straight, turn, or three turns.
	std::vector<std::vector<Vec>> Dubins(const Place& F, const Place& G, double R)
	{
		const auto Mod = [](double A) { A = std::fmod(A, 2 * Pi); return A < 0 ? A + 2 * Pi : A; }; const double Dx = G.X - F.X, Dy = -(G.Z - F.Z), D = std::hypot(Dx, Dy) / R, Th = std::atan2(Dy, Dx), A = Mod(F.Yaw + Pi / 2 - Th), B = Mod(G.Yaw + Pi / 2 - Th), Sa = std::sin(A), Sb = std::sin(B), Ca = std::cos(A), Cb = std::cos(B), Cab = std::cos(A - B);
		std::vector<std::vector<Vec>> All; const auto Try = [&](double T, double P, double Q, int W0, int W1, int W2) // -1 to the right, 1 to the left, 0 straight on
		{
			if (!std::isfinite(T + P + Q)) return; std::vector<Vec> O; double X = F.X, Y = -F.Z, H = F.Yaw + Pi / 2; for (const auto& [Long, Side] : {std::pair{T, W0}, std::pair{P, W1}, std::pair{Q, W2}}) { const int N = std::max(1, int(std::ceil(Long * R / .25))); const double S = Long / N; for (int I = 0; I < N; I++) { const double H2 = H + S * Side, M = (H + H2) / 2; X += std::cos(M) * S * R; Y += std::sin(M) * S * R; H = H2; O.push_back({X, 0, -Y}); } } All.push_back(std::move(O));
		};
		{ const double P2 = 2 + D * D - 2 * Cab + 2 * D * (Sa - Sb); if (P2 >= 0) { const double T = std::atan2(Cb - Ca, D + Sa - Sb); Try(Mod(T - A), std::sqrt(P2), Mod(B - T), 1, 0, 1); } } { const double P2 = 2 + D * D - 2 * Cab + 2 * D * (Sb - Sa); if (P2 >= 0) { const double T = std::atan2(Ca - Cb, D - Sa + Sb); Try(Mod(A - T), std::sqrt(P2), Mod(T - B), -1, 0, -1); } }
		{ const double P2 = -2 + D * D + 2 * Cab + 2 * D * (Sa + Sb); if (P2 >= 0) { const double P = std::sqrt(P2), T = std::atan2(-Ca - Cb, D + Sa + Sb) - std::atan2(-2., P); Try(Mod(T - A), P, Mod(T - B), 1, 0, -1); } } { const double P2 = -2 + D * D + 2 * Cab - 2 * D * (Sa + Sb); if (P2 >= 0) { const double P = std::sqrt(P2), T = std::atan2(Ca + Cb, D - Sa - Sb) - std::atan2(2., P); Try(Mod(A - T), P, Mod(B - T), -1, 0, 1); } }
		{ const double C = (6 - D * D + 2 * Cab + 2 * D * (Sa - Sb)) / 8; if (std::abs(C) <= 1) { const double P = Mod(2 * Pi - std::acos(C)), T = Mod(A - std::atan2(Ca - Cb, D - Sa + Sb) + P / 2); Try(T, P, Mod(A - B - T + P), -1, 1, -1); } } { const double C = (6 - D * D + 2 * Cab + 2 * D * (Sb - Sa)) / 8; if (std::abs(C) <= 1) { const double P = Mod(2 * Pi - std::acos(C)), T = Mod(-A - std::atan2(Ca - Cb, D + Sa - Sb) + P / 2); Try(T, P, Mod(Mod(B) - A - T + Mod(P)), 1, -1, 1); } }
		return All;
	}

	static double YawIn(const House& H, const CarPhysics& C) { return std::atan2(-C.Fwd.X, -C.Fwd.Z) - H.Is.Yaw; }
	const char* Valet::May(const House& H, const CarPhysics& C)
	{
		const Vec P = H.ToHouse(C.Pos); if (C.S.Id == "f1" || C.S.Id == "nascar" || C.S.Id == "gt3r") return "The valet does not drive that one"; if (std::abs(P.X) > 7 || P.Z < 13.4 || P.Z > 18.2) return "Stop your car under the roof"; if (C.Vel.Length() > .5) return "Stop the car first"; return std::abs(std::cos(YawIn(H, C))) > .42 ? "Stop along the house, not across" : "";
	}
	// The town puts lamps, rails and parked cars on the forecourt, so he looks at what really stands there instead of trusting the drawing.
	constexpr double Cell = .25, WideOf = 45, FarOf = 60; constexpr int Across = int(2 * WideOf / Cell) + 1, Deep = int(FarOf / Cell) + 1;
	static bool Taken(const std::vector<uint8_t>& Full, double X, double Z) { const int I = int(std::lround((X + WideOf) / Cell)), K = int(std::lround(Z / Cell)); return I < 0 || K < 0 || I >= Across || K >= Deep || Full[size_t(K * Across + I)]; }
	void Valet::Look(const House& H, const CarPhysics& C, const std::vector<Vec>& Others)
	{
		Full.assign(size_t(Across * Deep), 0); const Vec Mid = H.ToWorld({0, 0, FarOf / 2}); std::vector<Solid> All; C.Land().Solids(Mid.X, Mid.Z, 62, All); std::vector<Solid> Near; for (const Solid& S : All) { const Vec P = H.ToHouse({S.X, 0, S.Z}), Q = H.ToHouse({S.X + S.Ux, 0, S.Z + S.Uz}); Near.push_back({P.X, P.Z, Q.X - P.X, Q.Z - P.Z, S.A, S.B}); }
		Near.insert(Near.end(), H.Is.Blocks.begin(), H.Is.Blocks.end()); for (const Vec& O : Others) { const Vec P = H.ToHouse(O); const bool bRoof = P.Z < 20; Near.push_back({P.X, P.Z, 1, 0, bRoof ? 2.4 : 1.05, bRoof ? 1.05 : 2.4}); } // cars stand along the house under the roof, and across to it in the bays
		constexpr double Keep = 1.12; for (const Solid& S : Near) { const double Ex = std::abs(S.Ux) * S.A + std::abs(S.Uz) * S.B + Keep, Ez = std::abs(S.Uz) * S.A + std::abs(S.Ux) * S.B + Keep; const int I0 = std::max(0, int((S.X - Ex + WideOf) / Cell)), I1 = std::min(Across - 1, int((S.X + Ex + WideOf) / Cell) + 1), K0 = std::max(0, int((S.Z - Ez) / Cell)), K1 = std::min(Deep - 1, int((S.Z + Ez) / Cell) + 1);
			for (int K = K0; K <= K1; K++) for (int I = I0; I <= I1; I++) { const double Dx = I * Cell - WideOf - S.X, Dz = K * Cell - S.Z, U = Dx * S.Ux + Dz * S.Uz, V = Dz * S.Ux - Dx * S.Uz; if (std::hypot(std::max(0., std::abs(U) - S.A), std::max(0., std::abs(V) - S.B)) < Keep) Full[size_t(K * Across + I)] = 1; } }
	}
	static std::vector<Vec> Leg(const std::vector<uint8_t>& Full, const Place& A, const Place& B, double R) // the shortest that keeps clear of everything and stays on the forecourt
	{
		std::vector<Vec> Best; for (std::vector<Vec>& L : Dubins(A, B, R))
		{
			if (L.empty() || (!Best.empty() && L.size() >= Best.size())) continue; bool bClear = true; for (size_t K = 0; K + 1 < L.size() && bClear; K += 2) { const Vec D = (L[K + 1] - L[K]).Unit(); for (const double Nose : {-1.8, 0., 1.8}) { const Vec P = L[K] + D * Nose; if (P.Z < 12.8 || Taken(Full, P.X, P.Z)) bClear = false; } } if (bClear) Best = std::move(L);
		} return Best;
	}
	bool Valet::Plan(const House& H, const Place& From, const Place& To, double Way, double Along) // straight there, out from under the roof first, or with a wide turn on the forecourt; whichever is shortest
	{
		std::vector<std::vector<Place>> By{{}}; for (const double Out : {9.5, 11., 13.}) for (const double Z : {RoofZ, RoofZ - .5, RoofZ + .5}) { const Place Gap{Way * Out, Z, Along}; By.push_back({Gap}); for (const double X : {22., 28.}) By.push_back({{Way * X, 32, Along}, Gap}); }
		for (const double X : {7.6, 8.4, 9.4, 10.4}) By.push_back({{Way * X, 25, 0}}); // or down the free lane in the middle of the rows, towards the doors
		std::vector<Vec> Best; for (const double R : {7.6, 6.6}) for (std::vector<Place> W : By) { W.push_back(To); std::vector<Vec> L; Place At_ = From; bool bGood = true; for (const Place& P : W) { const std::vector<Vec> N = Leg(Full, At_, P, R); if (N.empty()) { bGood = false; break; } L.insert(L.end(), N.begin(), N.end()); At_ = P; } if (bGood && (Best.empty() || L.size() < Best.size())) Best = std::move(L); }
		if (Best.empty()) return false; Line = std::move(Best); for (Vec& P : Line) P = H.ToWorld(P); At = 0; Stuck = 0; return true;
	}
	bool Valet::Take(const House& H, const CarPhysics& C, bool bBlack, const std::vector<Vec>& Others)
	{
		if (Is != Now_::Free || *May(H, C)) return false; const Vec P = H.ToHouse(C.Pos); const double Y = YawIn(H, C), Way = std::sin(Y) > 0 ? -1 : 1, Along = Way < 0 ? Pi / 2 : -Pi / 2; std::vector<Place> Spots; // Way: which side the nose points to, as the house sees it
		if (bBlack) { Spots.push_back({Way * 13.5, RoofZ - .6, Along}); Spots.push_back({Way * 20, RoofZ - .6, Along}); } for (const double Row : {28.9, 44.}) for (int K = 0; K < 8; K++) Spots.push_back({Way * (13.5 + 3 * K), Row, Pi}); Look(H, C, Others); // the painted bays of city_layout.py, which keeps some of them free for him
		for (const Place& S : Spots) { bool bFree = true; for (const Vec& O : Others) { const Vec Q = H.ToHouse(O); bFree &= std::hypot(Q.X - S.X, Q.Z - S.Z) > (S.Yaw == Pi ? 3 : 5.4); } for (const double E : {-1.9, 0., 1.9}) bFree &= !Taken(Full, S.X + (S.Yaw == Pi ? 0 : E), S.Z + (S.Yaw == Pi ? E : 0)); if (!bFree) continue; if (!Plan(H, S, {-Way * .5, RoofZ, -Along}, Way, -Along) || !Plan(H, {P.X, P.Z, Y}, S, Way, Along)) continue; /* only where he gets it out again */ Is = Now_::Walks; Then = Now_::Takes; Since = 0; return true; } return false;
	}
	bool Valet::Fetch(const House& H, const CarPhysics& C, const std::vector<Vec>& Others)
	{
		if (Is != Now_::Parked) return false; const Vec P = H.ToHouse(C.Pos); const double Way = P.X < 0 ? 1 : -1, Along = Way < 0 ? Pi / 2 : -Pi / 2; Look(H, C, Others); if (!Plan(H, {P.X, P.Z, YawIn(H, C)}, {Way * .5, RoofZ, Along}, -Way, Along)) return false; Is = Now_::Walks; Then = Now_::Fetches; Since = 0; return true;
	}
	Input Valet::Step(const House&, const CarPhysics& C, const std::vector<Vec>& Others, double Dt)
	{
		Input In; In.bHandbrake = true; Since += Dt; if (Is == Now_::Walks) { if (Since > (Then == Now_::Takes ? 3.2 : 4.5)) { Is = Then; Since = 0; } return In; } if (Is == Now_::Back) { if (Since > 2) Off(); return In; } if (!Drives() || Line.empty()) return In; // he walks to it, gets in, and looks for the first gear
		const auto Flat = [](const Vec& A, const Vec& B) { return std::hypot(A.X - B.X, A.Z - B.Z); }; const Vec Axle = C.Pos - C.Fwd * (C.S.Wheelbase * C.S.FrontWeight); while (At + 1 < Line.size() && Flat(Line[At + 1], Axle) < Flat(Line[At], Axle) + 1e-6) At++; const double V = C.Speed(), Left = double(Line.size() - 1 - At) * .25 - C.S.Wheelbase * C.S.FrontWeight; // what the path is measured with is the car's middle; the back axle follows it
		const double Ahead = 2.6 + .35 * std::abs(V); size_t To = std::min(Line.size() - 1, At + size_t(Ahead / .25)); Vec Aim = Line[To]; if (To + 1 == Line.size() && Line.size() > 5) { const Vec D = (Line[To] - Line[To - 4]).Unit(); Aim = Line[To] + D * std::max(0., Ahead - double(To - At) * .25); } const Vec D = Aim - Axle; const double X = D.Dot(C.Right), L2 = std::max(1., D.X * D.X + D.Z * D.Z), Lock = std::atan(C.S.Wheelbase * 2 * X / L2); // the arc that leads there
		double Bend = 0; for (size_t K = At; K + 16 < Line.size() && K < At + 24; K += 4) { const Vec A = (Line[K + 8] - Line[K]).Unit(), B = (Line[K + 16] - Line[K + 8]).Unit(); Bend = std::max(Bend, std::abs(A.X * B.Z - A.Z * B.X)); } double Want = std::min(Bend > .08 ? 3.4 : 6.5, std::sqrt(std::max(0., 2 * 1.1 * (Left - .1)))); bool bWaits = false; for (const Vec& O : Others) for (size_t K = At; K < Line.size() && K < At + 38; K += 4) if (Flat(Line[K], O) < 2.1 && (O - C.Pos).Dot(C.Fwd) > 0) bWaits = true; /* on his way, not merely before the nose in a bend */ if (bWaits) Want = 0;
		Stuck = V < .15 && !bWaits ? Stuck + Dt : 0; if (Left < .35 || Stuck > 6) { Is = Is == Now_::Takes ? Now_::Parked : Now_::Back; Since = 0; Line.clear(); return In; }
		In.bHandbrake = false; In.Steer = Clamp(Lock / C.S.SteerLock * 1.05, -1, 1); const double E = Want - V; In.Throttle = Clamp(E * .16, 0, .30); In.Brake = E < -.35 || Want < .05 ? Clamp(-E * .22 + (Want < .05 ? .3 : 0), 0, .7) : 0; if (In.Brake > 0) In.Throttle = 0; return In;
	}
}
