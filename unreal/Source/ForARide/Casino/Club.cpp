#include "Casino/Club.h"
#include <algorithm>
#include <cstdlib>

namespace Ride::Casino
{
	const char* LevelName(Level L) { static const char* const N[] = {"Guest", "Silver", "Gold", "Black"}; return N[size_t(L) % 4]; }
	const char* LevelGives(Level L) { static const char* const N[] = {"", "drinks are on the house", "the high-roller room is open to you and your friends", "your own parking place by the door"}; return N[size_t(L) % 4]; }
	const char* WinName(uint8_t On) { static const char* const N[] = {"Blackjack", "Roulette", "Poker", "Craps"}; return On < 4 ? N[On] : On == OnWheel ? "Big wheel" : "Slots"; }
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
}
