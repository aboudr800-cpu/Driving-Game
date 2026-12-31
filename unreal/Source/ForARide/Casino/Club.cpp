#include "Casino/Club.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace Ride::Casino
{
	const char* LevelName(Level L) { static const char* const N[] = {"Guest", "Silver", "Gold", "Black"}; return N[size_t(L) % 4]; }
	const char* LevelGives(Level L) { static const char* const N[] = {"", "drinks are on the house", "the high-roller room is open to you and your friends", "your own parking place by the door"}; return N[size_t(L) % 4]; }
	const char* WinName(uint8_t On) { static const char* const N[] = {"Blackjack", "Roulette", "Poker", "Craps"}; return On < 4 ? N[On] : On == OnWheel ? "Big wheel" : On == OnCar ? "Daytona SP3" : On == OnCar + 1 ? "911 GT3 R" : "Slots"; }
	bool WinBoard::Add(BigWin W)
	{
		if (W.Sum < WinShown || W.Sum > Chips(1e15) || W.Name.empty()) return false; for (char& C : W.Name) if (C == ';' || C == '|') C = ' '; for (const BigWin& B : Best) if (B == W) return false;
		const auto At = std::find_if(Best.begin(), Best.end(), [&](const BigWin& B) { return B.Sum < W.Sum; }); if (At == Best.end() && Best.size() >= Most) return false; Best.insert(At, std::move(W)); if (Best.size() > Most) Best.pop_back(); return true;
	}
	std::string WinBoard::Text() const { std::string S; for (const BigWin& W : Best) S += std::to_string(W.Sum) + ";" + std::to_string(int(W.On)) + ";" + std::to_string(W.Day) + ";" + W.Name + "|"; return S; }
	void WinBoard::Read(const std::string& From)
	{
		Best.clear(); for (size_t A = 0; A < From.size();) { const size_t E = From.find('|', A); if (E == std::string::npos) return; const std::string L = From.substr(A, E - A); A = E + 1; const size_t P = L.find(';'), Q = P == std::string::npos ? P : L.find(';', P + 1), R = Q == std::string::npos ? Q : L.find(';', Q + 1); if (R == std::string::npos) continue; Add({L.substr(R + 1), std::strtoll(L.c_str(), nullptr, 10), uint8_t(std::strtol(L.c_str() + P + 1, nullptr, 10)), int(std::strtol(L.c_str() + Q + 1, nullptr, 10))}); }
	}

	void Tally::Bets(int Game, double Sum) { if (Game < 0 || Game >= Games || !(Sum >= 0)) return; One& O = Is[size_t(Game)]; O.Times++; O.Put += Sum; }
	void Tally::Ends(int Game, double Sum) { if (Game < 0 || Game >= Games || !std::isfinite(Sum)) return; One& O = Is[size_t(Game)]; if (Sum > 0) { O.Won += Sum; O.Best = std::max(O.Best, Sum); } else O.Lost -= Sum; }
	Tally::One Tally::All() const { One A; for (const One& O : Is) { A.Times += O.Times; A.Put += O.Put; A.Won += O.Won; A.Lost += O.Lost; A.Best = std::max(A.Best, O.Best); } return A; }
	int Tally::Favorite() const { int F = -1; for (int K = 0; K < Games; K++) if (Is[size_t(K)].Times > (F < 0 ? 0 : Is[size_t(F)].Times)) F = K; return F; }
	int Tally::BestAt() const { int F = -1; for (int K = 0; K < Games; K++) if (Is[size_t(K)].Best > (F < 0 ? 0 : Is[size_t(F)].Best)) F = K; return F; }
	const char* Tally::Name(int Game) { static const char* const N[] = {"Blackjack", "Roulette", "Poker", "Craps", "Slots", "Big wheel"}; return Game >= 0 && Game < Games ? N[Game] : ""; }
	std::string Tally::Text() const { std::string S; char L[160]; for (const One& O : Is) { std::snprintf(L, sizeof L, "%s%.0f,%.0f,%.0f,%.0f,%.0f", S.empty() ? "" : "/", O.Times, O.Put, O.Won, O.Lost, O.Best); S += L; } return S; }
	void Tally::Read(const std::string& From)
	{
		Is = {}; const char* P = From.c_str(); for (One& O : Is) { double V[5]; int Used = 0; if (std::sscanf(P, "%lf,%lf,%lf,%lf,%lf%n", V, V + 1, V + 2, V + 3, V + 4, &Used) != 5) return; for (double& X : V) X = std::isfinite(X) ? std::clamp(X, 0., 1e15) : 0; O = {V[0], V[1], V[2], V[3], V[4]}; P += Used; if (*P != '/') return; P++; }
	}
}
