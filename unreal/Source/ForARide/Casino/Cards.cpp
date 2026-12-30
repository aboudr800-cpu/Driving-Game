#include "Casino/Cards.h"
#include <algorithm>
#include <cstring>

namespace Ride::Casino
{
	uint32_t Below(const Luck& L, uint32_t N) { const uint32_t Fair = UINT32_MAX - UINT32_MAX % N; uint32_t R; do R = L(); while (R >= Fair); return R % N; }

	static const char* const RankNames[13] = {"2", "3", "4", "5", "6", "7", "8", "9", "10", "J", "Q", "K", "A"};
	std::string Card::Text() const { return Known() ? std::string(RankNames[Is % 13]) + "shdc"[Is / 13] : "?"; }
	Card Card::Of(const char* T) { const std::string S = T; for (uint8_t K = 0; K < 52; K++) if (Card{K}.Text() == S) return {K}; return {}; }

	void Shoe::Shuffle(const Luck& L) { Cards.clear(); for (int D = 0; D < Decks; D++) for (uint8_t K = 0; K < 52; K++) Cards.push_back({K}); for (size_t K = Cards.size(); K > 1; K--) std::swap(Cards[K - 1], Cards[Below(L, uint32_t(K))]); }
	Card Shoe::Draw(const Luck& L) { if (Cards.empty()) Shuffle(L); const Card C = Cards.back(); Cards.pop_back(); return C; }
	void Shoe::Top(const std::vector<Card>& Next) { Cards.insert(Cards.end(), Next.rbegin(), Next.rend()); }

	int Table::Find(uint64_t Who) const { for (size_t K = 0; K < Seats.size(); K++) if (Who && Seats[K].Who == Who && !Seats[K].bGoing) return int(K); return -1; }
	bool Table::Sit(int S, uint64_t Who, Chips Buys) { if (!Who || S < 0 || size_t(S) >= Seats.size() || Seats[size_t(S)].Who || Find(Who) >= 0 || Buys < Is.Least) return false; Seats[size_t(S)] = {Who, Buys, false}; In += Buys; return true; }
	bool Table::More(int S, Chips Buys) { if (!Taken(S) || !MayBuy(S) || Buys < 1) return false; Seats[size_t(S)].Stack += Buys; In += Buys; return true; }
	bool Table::Ask(int S, const Limits& To) { if (!Taken(S) || !To.Good()) return false; Asked = To; Between(); return true; }
	void Table::Between() { for (size_t K = 0; K < Seats.size(); K++) if (Live(int(K))) return; Is = Asked; } // never while a bet lies there
	void Table::Pay(int S, Chips Sum) { Chair& C = Seats[size_t(S)]; if (!C.bGoing) { C.Stack += Sum; return; } if (Sum < 1) return; Out += Sum; for (Payout& P : Paid) if (P.Who == C.Who) { P.Sum += Sum; return; } Paid.push_back({C.Who, Sum}); }
	void Table::Free(int S) { Seats[size_t(S)] = {}; Emptied(S); }
	void Table::Leave(int S, bool bLost) { if (!Taken(S) && !(bLost && S >= 0 && size_t(S) < Seats.size() && Seats[size_t(S)].Who)) return; Chair& C = Seats[size_t(S)]; const Chips Had = C.Stack; C.Stack = 0; C.bGoing = true; Pay(S, Had); Rise(S, bLost); if (C.Who && !Live(S)) Free(S); }
	void Table::Close() { for (size_t K = 0; K < Seats.size(); K++) if (Seats[K].Who) { const int S = int(K); const Chips Back = Owed(S); Void(S); Seats[K].Stack = 0; Seats[K].bGoing = true; Pay(S, Back); Free(S); } Left = -1; }
	bool Table::Even() const { Chips Sum = Kept + Out; for (size_t K = 0; K < Seats.size(); K++) { if (Seats[K].Stack < 0 || Live(int(K)) < 0) return false; Sum += Owed(int(K)); } return Sum == In; }
}
