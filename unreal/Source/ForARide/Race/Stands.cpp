#include "Race/Stands.h"
#include <algorithm>
#include <cmath>
#include <sstream>

namespace Ride
{
	static double Own_(int Nr, int Of) { uint32_t H = uint32_t(Nr) * 2654435761u + uint32_t(Of) * 40503u; H ^= H >> 15; H *= 2246822519u; H ^= H >> 13; return double(H % 10007u) / 10007; } // everybody their own number, 0 to 1
	static double Flat_(const Vec& A, const Vec& B) { return std::hypot(A.X - B.X, A.Z - B.Z); }
	void Stands::Read(const std::string& Text, const Vec& By) // By: where the race park's middle lies on this map
	{
		All.clear(); Close.clear(); Alive.clear(); Joys.clear(); Sorted = 1e9; std::istringstream In(Text); Fan F; int Does = 0; static constexpr Watching What[] = {Watching::Sits, Watching::ClapsOpen, Watching::Stands, Watching::ArmsUp, Watching::Films, Watching::Works};
		while (In >> F.At.X >> F.At.Y >> F.At.Z >> F.Yaw >> Does >> F.Who) { if (Does < 0 || Does > 5 || F.Who < 0) continue; F.Does = What[Does]; if (F.Does == Watching::ClapsOpen) F.Does = Watching::Sits; else if (F.Does == Watching::ArmsUp) F.Does = Watching::Stands; F.At = F.At + By; F.Now = F.Does; F.Who %= Watchers; All.push_back(F); }
	}
	void Stands::Cheer(const Vec& At, double Reach, double Much, double Delay) { if (Joys.size() > 24) Joys.erase(Joys.begin()); Joys.push_back({At, Reach, Much, -Delay}); }
	Vec Stands::Place(const Fan& F) const { const double Ahead = Seated(F.Does) && !Seated(F.Now) ? .30 : 0; return F.At + Vec{-std::sin(F.Yaw) * Ahead, 0, -std::cos(F.Yaw) * Ahead}; }
	double Stands::Going(const Fan& F, int Nr) const
	{
		double G = 0; for (const Joy& J : Joys) { const double D = Flat_(J.At, F.At); if (D > J.Reach) continue; const double T = J.Since - D / 70 - Own_(Nr, 1) * 1.3, Holds = 2.2 + 3.5 * J.Much + 4 * J.Much * Own_(Nr, 2); if (T > 0 && T < Holds) G = std::max(G, J.Much * (1 - .55 * D / J.Reach)); } // it runs through the stands as a wave
		return G;
	}
	void Stands::Step(double Dt, const Vec& Eye, const std::vector<Car>& Cars, const std::function<void(int)>& Changed)
	{
		Time += Dt; Sorted += Dt; for (Joy& J : Joys) J.Since += Dt; Joys.erase(std::remove_if(Joys.begin(), Joys.end(), [](const Joy& J) { return J.Since > 18; }), Joys.end()); if (All.empty()) return;
		// A fast car close by: a little clapping where it is, not again before a while.
		Passed.resize(Cars.size(), 0); for (size_t K = 0; K < Cars.size(); K++) { Passed[K] -= Dt; if (Cars[K].Speed > 33 && Passed[K] <= 0) { Passed[K] = .8; Cheer(Cars[K].At, 48, Clamp((Cars[K].Speed - 25) / 75, .15, .55)); } }
		if (Sorted > .5) // who is near enough to matter, the nearest first; and the few who are alive
		{
			Sorted = 0; const std::vector<int> Were = Close; std::vector<std::pair<double, int>> By; for (int K = 0; K < int(All.size()); K++) if (const double D = (All[size_t(K)].At - Eye).Length(); D < Far) By.emplace_back(D, K); std::sort(By.begin(), By.end()); Close.clear(); for (const auto& [D, K] : By) Close.push_back(K);
			for (const int K : Were) if (Fan& F = All[size_t(K)]; F.Now != F.Does && (F.At - Eye).Length() >= Far) { F.Now = F.Does; Changed(K); } // left behind: as they were
			std::vector<int> Now; for (const bool bKeep : {true, false}) for (const auto& [D, K] : By) { if (int(Now.size()) >= Living || D > Near * 1.25) break; if ((bKeep ? All[size_t(K)].bAlive : D < Near) && std::find(Now.begin(), Now.end(), K) == Now.end() && (!bKeep || Now.size() * 1.0 < Living)) Now.push_back(K); }
			// Somebody much nearer takes the place of whoever is furthest.
			for (const auto& [D, K] : By) { if (D > Near || Now.empty() || int(Now.size()) < Living) break; if (std::find(Now.begin(), Now.end(), K) != Now.end()) continue; const auto Last = std::max_element(Now.begin(), Now.end(), [&](int A, int B) { return (All[size_t(A)].At - Eye).Length() < (All[size_t(B)].At - Eye).Length(); }); if ((All[size_t(*Last)].At - Eye).Length() < D + 5) break; *Last = K; }
			for (const int K : Alive) if (std::find(Now.begin(), Now.end(), K) == Now.end()) { All[size_t(K)].bAlive = false; Changed(K); } for (const int K : Now) if (!All[size_t(K)].bAlive) { All[size_t(K)].bAlive = true; Changed(K); } Alive = Now;
		}
		int Left = Most; const size_t N = Close.size(); const auto Look = [&](int K)
		{
			Fan& F = All[size_t(K)]; if (F.Does == Watching::Films || F.Does == Watching::Works) return; const double G = Going(F, K), Shy = Own_(K, 3); const bool bBeat = std::fmod(Time * (2.6 + 1.2 * Own_(K, 4)) + Own_(K, 5), 1) < .5; Watching To = F.Does;
			if (G > .30 + .55 * Shy) To = bBeat ? Watching::ArmsUp : Watching::ArmsDown; else if (G > .06 + .40 * Shy) To = Seated(F.Does) ? bBeat ? Watching::ClapsShut : Watching::ClapsOpen : Watching::Stands; if (F.bAlive && Seated(To) == Seated(F.Now) && (To == Watching::ClapsShut || To == Watching::ArmsDown)) To = Watching(int(To) + (To == Watching::ClapsShut ? 1 : -1)); /* a living one beats by itself */
			if (To != F.Now) { F.Now = To; Changed(K); Left--; }
		};
		const size_t First = std::min<size_t>(N, 260); for (size_t K = 0; K < First && Left > Most / 4; K++) Look(Close[K]); if (N > First) for (size_t K = 0; K < std::min<size_t>(N - First, 500) && Left > 0; K++) { Next = (Next + 1) % (N - First); Look(Close[First + Next]); } // the nearest with every picture, the others in turn
	}
	bool Capped(int) { return true; } // everybody: the solid hair that comes with Epic's grooms sits on them like a huge wig
	const Self& Watcher(int Nr)
	{
		static const std::array<Self, Watchers> All = []
		{
			std::array<Self, Watchers> A; uint32_t Luck_ = 40961; const auto Roll = [&Luck_](int N) { Luck_ = Luck_ * 1664525u + 1013904223u; return int((uint64_t(Luck_) * uint64_t(N)) >> 32); };
			for (int K = 0; K < Watchers; K++)
			{
				Self& Q = A[size_t(K)]; Q.bGirl = K % 5 == 1 || K % 5 == 4; auto& Of = Q.Is().Of; Of[Character::Face] = (K / 2 + K) % 6; Of[Character::Hair] = Capped(K) ? (Q.bGirl ? 7 : 4) /* the buzz cut goes under a cap */ : Q.bGirl ? Roll(7) : std::array<int, 4>{0, 1, 2, 3}[size_t(Roll(4))]; Of[Character::HairInk] = Roll(8); Of[Character::Beard] = Q.bGirl ? 1 : Roll(5);
				Of[Character::Clothes] = std::array<int, 8>{0, 1, 0, 3, 7, 4, 5, 0}[size_t(K % 8)]; Of[Character::Top] = std::array<int, 16>{1, 7, 2, 4, 0, 9, 3, 1, 5, 2, 0, 4, 1, 6, 7, 3}[size_t(K)]; Of[Character::Bottom] = Roll(6); Of[Character::Shoes] = Roll(4); Of[Character::Tall] = 2 + Roll(5);
			}
			return A;
		}();
		return All[size_t(Nr < 0 ? 0 : Nr % Watchers)];
	}
}
