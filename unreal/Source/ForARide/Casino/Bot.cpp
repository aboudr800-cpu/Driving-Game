#include "Casino/Bot.h"
#include <algorithm>

namespace Ride::Casino
{
	static const std::array<const char*, 12> BotNames{"Frankie", "Marlene", "Big Lou", "Ruth", "Desmond", "Yvonne", "Hank", "Priya", "Silvio", "Nadine", "Walt", "Colette"};
	std::string BotName(uint64_t Who) { return BotNames[size_t(Who % BotNames.size())]; } Nature NatureOf(uint64_t Who) { return {double(Who * 7 % 10) / 9, double(Who * 3 % 7) / 6}; }

	double Chance(const std::array<Card, 2>& Mine, const std::vector<Card>& Board, int Others, const Luck& L, int Times)
	{
		std::vector<Card> Rest; for (uint8_t K = 0; K < 52; K++) if (const Card C{K}; C != Mine[0] && C != Mine[1] && std::find(Board.begin(), Board.end(), C) == Board.end()) Rest.push_back(C);
		double Won = 0; std::vector<Card> H(7); for (int T = 0; T < Times; T++)
		{
			size_t N = 0; const auto Next = [&] { std::swap(Rest[N], Rest[N + Below(L, uint32_t(Rest.size() - N))]); return Rest[N++]; }; for (size_t K = 0; K < 5; K++) H[K] = K < Board.size() ? Board[K] : Next();
			H[5] = Mine[0]; H[6] = Mine[1]; const uint32_t Me = Worth(H); int Same = 1; bool bLost = false; for (int O = 0; O < Others && !bLost; O++) { H[5] = Next(); H[6] = Next(); const uint32_t W = Worth(H); bLost = W > Me; Same += W == Me; } if (!bLost) Won += 1. / Same;
		}
		return Won / Times;
	}

	void Think(Poker& T, int S, const Luck& L)
	{
		if (T.On != Poker::Stage::Bets || T.Turn != S) return;
		const Nature Is = NatureOf(T.Seats[size_t(S)].Who); const auto Dice = [&L] { return double(L()) / 4294967296.; }; const Poker::Place& P = T.Places[size_t(S)];
		int Others = 0; for (int K = 0; K < int(T.Places.size()); K++) Others += K != S && T.Places[size_t(K)].bIn && !T.Places[size_t(K)].bFolded; const double Has = double(T.Seats[size_t(S)].Stack), Call = double(T.ToCall(S)), All = double(T.All()), Big = double(T.Big());
		// Whoever bets a lot has better cards than any two: the more there is to pay, the less one's own are worth.
		const double Fair = 1. / (Others + 1), Heat = std::min(1., Call / (All + 1)) * .16 + std::min(.12, Call / (Has + double(P.In) + 1) * .2), C = Chance(P.Cards, T.Board, Others, L) - Heat - .05 + (Dice() - .5) * .05, Need = Call / (All + Call + 1) + (T.Board.empty() ? .03 - .06 * Is.Loose : 0);
		const bool bGood = C > Fair * 1.45 + .06 * (1 - Is.Bold), bGreat = C > .72, bBluff = Call < Big * 3 && Dice() < .03 + .07 * Is.Bold;
		if (((bGood && Dice() < .55 + .4 * Is.Bold) || bBluff) && T.MayRaise(S) && (bGreat || double(P.Bet) < Big * 12))
		{
			const double Size = T.Board.empty() ? double(T.High) * (1.9 + Dice()) + Big * .5 : double(T.High) + (All + Call) * (.45 + .45 * Dice()); const Chips Step = std::max<Chips>(1, T.Big() / 2); Chips To = std::max(T.MinTo(S), Chips(Size) / Step * Step); if (To > T.MaxTo(S) * 2 / 3) To = bGreat ? T.MaxTo(S) : T.MinTo(S); if ((bGreat || To < T.MaxTo(S)) && T.To(S, std::min(To, T.MaxTo(S)))) return;
		}
		if (Call < 1 || C > Need) T.Call(S); else T.Fold(S);
	}
}
