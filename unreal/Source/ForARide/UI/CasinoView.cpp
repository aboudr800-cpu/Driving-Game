#include "UI/CasinoView.h"
#include <algorithm>
#include <cmath>
#include "Money/Skills.h"

namespace Ride
{
	using namespace Casino;
	namespace
	{
		const Ink CvWhite{1, 1, 1, 1}, CvDark{.02, .024, .03, 1}, CvOrange{1, .42, .10, 1}, CvGreen{.36, .92, .5, 1}, CvRed{1, .16, .12, 1}, CvPaper{.965, .955, .93, 1}, CvBlood{.72, .05, .07, 1}, CvBlack{.07, .07, .08, 1}, CvFelt{.03, .20, .13, 1};
		const std::array<Ink, 6> CvOnes{Ink{.93, .72, .2, 1}, {.25, .55, .95, 1}, {.92, .35, .55, 1}, {.45, .8, .35, 1}, {.65, .45, .9, 1}, {.95, .55, .25, 1}}; // every player's chips at the roulette table have a colour
		constexpr std::array<Chips, 9> CvSorts{5, 10, 25, 100, 500, 1000, 5000, 25000, 100000};
		Ink ChipInk(Chips W) { return W >= 100000 ? Ink{.80, .62, .22, 1} : W >= 25000 ? Ink{.10, .42, .46, 1} : W >= 5000 ? Ink{.46, .22, .12, 1} : W >= 1000 ? Ink{.86, .52, .10, 1} : W >= 500 ? Ink{.38, .16, .52, 1} : W >= 100 ? Ink{.10, .10, .11, 1} : W >= 25 ? Ink{.06, .40, .20, 1} : W >= 10 ? Ink{.12, .26, .58, 1} : Ink{.70, .10, .10, 1}; }
		void SuitShape(Sheet& S, int Suit, double X, double Y, double R, const Ink& C) // X, Y: the middle; R: half its height
		{
			const auto Leg = [&] { S.Fill({{X, Y + R * .1}, {X + R * .42, Y + R}, {X - R * .42, Y + R}}, C); };
			if (Suit == 2) S.Fill({{X, Y - R}, {X + R * .72, Y}, {X, Y + R}, {X - R * .72, Y}}, C);
			else if (Suit == 1) { for (const double A : {-1., 1.}) S.Band({X + A * R * .44, Y - R * .38}, 0, 360, 0, R * .5, C); S.Fill({{X - R * .89, Y - R * .16}, {X, Y - R * .5}, {X + R * .89, Y - R * .16}, {X, Y + R}}, C); }
			else if (Suit == 0) { for (const double A : {-1., 1.}) S.Band({X + A * R * .43, Y + R * .22}, 0, 360, 0, R * .47, C); S.Fill({{X, Y - R}, {X + R * .86, Y + R * .04}, {X, Y + R * .42}, {X - R * .86, Y + R * .04}}, C); Leg(); }
			else { for (const double A : {-1., 1.}) S.Band({X + A * R * .49, Y + R * .2}, 0, 360, 0, R * .46, C); S.Band({X, Y - R * .5}, 0, 360, 0, R * .47, C); S.Box(X - R * .25, Y - R * .3, R * .5, R * .6, C); Leg(); }
		}
		std::string Cut(std::string T, double Size, double Room) { if (Sheet::Width(Face::Strong, Size, T) <= Room) return T; while (T.size() > 1 && Sheet::Width(Face::Strong, Size, T + "..") > Room) { while (T.size() > 1 && (T.back() & 0xC0) == 0x80) T.pop_back(); T.pop_back(); } return T + ".."; }
		int SeenPoints(const std::vector<Card>& C) { std::vector<Card> K; for (const Card& O : C) if (O.Known()) K.push_back(O); return Count(K).Points; }
	}

	std::string CasinoView::Short(Chips W) { const auto Of = [](double V, const char* Unit) { std::string T = std::to_string(std::floor(V * 10 + 1e-9) / 10); T = T.substr(0, T.find('.') + 2); if (T.back() == '0') T.resize(T.size() - 2); return T + Unit; }; return W >= 1000000000 ? Of(double(W) / 1e9, "B") : W >= 1000000 ? Of(double(W) / 1e6, "M") : W >= 1000 ? Of(double(W) / 1e3, "K") : std::to_string(W); }
	void CasinoView::DrawCard(Sheet& S, const Card& C, double X, double Y, double H, bool bDim, bool bUnder)
	{
		const double W = H * .7, R = H * .06; S.Box(X + H * .015, Y + H * .03, W, H, Ink{0, 0, 0, .35}, R); S.Box(X, Y, W, H, C.Known() ? bDim ? Ink{.62, .62, .61, 1} : CvPaper : Ink{.93, .92, .9, 1}, R);
		if (!C.Known())
		{
			const double E = H * .045; S.Box(X + E, Y + E, W - 2 * E, H - 2 * E, {.36, .04, .07, 1}, R * .6); const double Bw = W - 4 * E, Bh = H - 4 * E, D = Bw / 4; for (int I = 0; I < 4; I++) for (int J = 0; J < 6; J++) { const double Cx = X + 2 * E + D * (I + .5), Cy = Y + 2 * E + Bh / 6 * (J + .5); S.Line({{Cx, Cy - Bh / 13}, {Cx + D * .42, Cy}, {Cx, Cy + Bh / 13}, {Cx - D * .42, Cy}}, H * .009, {.86, .68, .42, .8}, true); } return;
		}
		const Ink In = C.Suit() == 1 || C.Suit() == 2 ? CvBlood : CvBlack; const std::string N = C.Rank() == 10 ? "10" : C.Text().substr(0, 1); S.Text(Face::Strong, X + W * .21, Y + H * .27, H * .27, N, In, .5, N.size() > 1 ? .8 : 1); SuitShape(S, C.Suit(), X + W * .21, Y + H * .39, H * .068, In); if (!bUnder) SuitShape(S, C.Suit(), X + W * .60, Y + H * .66, H * .19, In);
	}
	void CasinoView::DrawChip(Sheet& S, double X, double Y, double R, Chips W, const Ink* Whose)
	{
		const Ink C = Whose ? *Whose : ChipInk(W), Edge{.94, .93, .9, 1}, Low{C.R * .72, C.G * .72, C.B * .72, 1}; S.Band({X + R * .06, Y + R * .12}, 0, 360, 0, R, Ink{0, 0, 0, .4}); S.Band({X, Y}, 0, 360, 0, R, C); for (int K = 0; K < 6; K++) S.Band({X, Y}, K * 60 - 11, K * 60 + 11, R * .76, R, Edge);
		S.Band({X, Y}, 0, 360, R * .68, R * .74, Edge.Faded(.55)); S.Band({X, Y}, 0, 360, 0, R * .66, Low); const std::string T = Short(W); S.Text(Face::Strong, X, Y + R * .27, R * (T.size() > 4 ? .52 : T.size() > 3 ? .62 : .76), T, Whose ? CvBlack : Edge, .5);
	}
	void CasinoView::Badge(Sheet& S, double Mid, double Y, const std::string& W, const Ink& B, const Ink& F) { const double L = Sheet::Width(Face::Strong, 2 * U, W) + 1.6 * U; S.Box(Mid - L / 2, Y, L, 2.9 * U, B, .6 * U); S.Text(Face::Strong, Mid, Y + 2.17 * U, 2 * U, W, F, .5); }

	// The name of the table, what is played for, what the dealer says, and the time that is left; on the right what one has.
	void CasinoView::Head(Sheet& S, Tables& T, int K, const std::string& Says, double Left, double Of)
	{
		const Limits& L = T.At(size_t(K)).Is; const double X = 4 * U, Y = 4 * U; const std::string Stakes = T.Kind(size_t(K)) == Game::Poker ? "Blinds " + Dollars(double(L.Big / 2)) + " / " + Dollars(double(L.Big)) : Dollars(double(L.Least)) + (L.Most ? " to " + Dollars(double(L.Most)) : " and up, no limit");
		const double W = std::max({Sheet::Width(Face::Strong, 3 * U, GameName(T.Kind(size_t(K)))), Sheet::Width(Face::Plain, 2.1 * U, Stakes), 22 * U}) + 4 * U; S.Box(X, Y, W, 8.2 * U, CvDark.Faded(.66), 1 * U); S.Box(X, Y, .5 * U, 8.2 * U, CvOrange, .25 * U); S.Text(Face::Strong, X + 2 * U, Y + 3.7 * U, 3 * U, GameName(T.Kind(size_t(K))), CvWhite); S.Text(Face::Plain, X + 2 * U, Y + 6.7 * U, 2.1 * U, Stakes, CvWhite.Faded(.75));
		const int I = T.Seat(); const Chips Has = I >= 0 && T.Where() == K ? T.At(size_t(K)).Seats[size_t(I)].Stack : 0; const std::string A = Dollars(double(Has)), B = "Cash  " + Dollars(T.Cash ? T.Cash() : 0); const double R = S.Wide - 4 * U, V = std::max({Sheet::Width(Face::Strong, 3.4 * U, A), Sheet::Width(Face::Plain, 2.1 * U, B), 14 * U}) + 4 * U; S.Box(R - V, Y, V, 8.2 * U, CvDark.Faded(.66), 1 * U); S.Text(Face::Strong, R - 2 * U, Y + 3.8 * U, 3.4 * U, A, CvGreen, 1); S.Text(Face::Plain, R - 2 * U, Y + 6.7 * U, 2.1 * U, B, CvWhite.Faded(.75), 1);
		if (!Says.empty()) { const double Z = Sheet::Width(Face::Strong, 2.7 * U, Says) + 4 * U, M = S.Wide / 2; const bool bTime = Left >= 0 && Of > 0; S.Box(M - Z / 2, Y, Z, (bTime ? 5.9 : 4.8) * U, CvDark.Faded(.66), 1 * U); S.Text(Face::Strong, M, Y + 3.35 * U, 2.7 * U, Says, CvWhite, .5); if (bTime) { const double E = Z - 4 * U; S.Box(M - E / 2, Y + 4.5 * U, E, .45 * U, CvWhite.Faded(.18), .2 * U); const double Go = E * Clamp(Left / Of, 0, 1); if (Go > .5 * U) S.Box(M - E / 2, Y + 4.5 * U, Go, .45 * U, Left < 5 ? CvRed : CvOrange, .2 * U); } }
	}

	// A row of things to press, in the middle; gives back how high it is. Things that are only a chip are drawn as one.
	double CasinoView::Row(Sheet& S, const std::vector<Button>& B, double Y)
	{
		const double High = 6 * U, Gap = 1.1 * U; double All = -Gap; std::vector<double> W; for (const Button& O : B) { W.push_back(O.Chip ? 7 * U : std::max(9 * U, Sheet::Width(Face::Strong, 2.5 * U, O.Text) + (O.More.empty() ? 0 : Sheet::Width(Face::Plain, 2.3 * U, O.More) + 1 * U) + 4 * U)); All += W.back() + Gap; } const double Fit = std::min(1., (S.Wide - 6 * U) / All); double X = S.Wide / 2 - All * Fit / 2;
		for (size_t K = 0; K < B.size(); K++)
		{
			const Button& O = B[K]; const double Bw = W[K] * Fit; const bool bAt = Focus == int(Taps.size()) && O.bCan; const double Ty = Y + High / 2 + .85 * U;
			if (O.Chip) { S.Fade = O.bCan ? 1 : .35; const double R = (O.bOn ? 3.3 : 2.8) * U; if (O.bOn || bAt) S.Band({X + Bw / 2, Y + High / 2}, 0, 360, R + .25 * U, R + .6 * U, bAt ? CvWhite : CvOrange); DrawChip(S, X + Bw / 2, Y + High / 2, R, O.Chip); S.Fade = 1; }
			else
			{
				S.Box(X, Y, Bw, High, bAt ? CvWhite.Faded(.95) : CvDark.Faded(O.bCan ? .74 : .45), .9 * U); if (bAt) S.Box(X + .7 * U, Y + 1.3 * U, .45 * U, High - 2.6 * U, CvOrange, .2 * U); else if (O.bOn) S.Box(X + .8 * U, Y + High - .75 * U, Bw - 1.6 * U, .4 * U, CvOrange, .2 * U);
				const Ink C = (bAt ? CvDark : CvWhite).Faded(O.bCan ? 1 : .32); const double Lm = O.More.empty() ? 0 : Sheet::Width(Face::Plain, 2.3 * U * Fit, O.More) + 1 * U, Lt = Sheet::Width(Face::Strong, 2.5 * U * Fit, O.Text), Tx = X + (Bw - Lt - Lm) / 2; S.Text(Face::Strong, Tx, Ty, 2.5 * U * Fit, O.Text, C); if (Lm > 0) S.Text(Face::Plain, Tx + Lt + 1 * U, Ty, 2.3 * U * Fit, O.More, bAt ? CvDark.Faded(.8) : CvOrange.Faded(O.bCan ? 1 : .4));
			}
			if (O.bCan) Taps.push_back({X, Y, Bw, High, O.Do});
			X += Bw + Gap * Fit;
		}
		return High + Gap;
	}
	void CasinoView::Bar(Sheet& S, Tables& T, int K, std::vector<Button> B)
	{
		(void)K; if (!B.empty()) Row(S, B, S.High - 17.6 * U); const bool bMay = T.Cash && T.Cash() >= 1; Row(S, {{"Dealer", "", true, [this, &T, K] { Page = Pages::Dealer; Asks = T.At(size_t(K)).Asked; Bots = T.Bots(size_t(K)); Focus = -1; }}, {"Buy chips", "", bMay, [this, K] { Page = Pages::Buy; For = K; At = -1; Focus = -1; }}, {"Get up", "", true, [&T] { T.Rise(); }}}, S.High - 9.4 * U);
	}
	std::vector<CasinoView::Button> CasinoView::Money(Tables& T, int K, const std::function<void(Chips)>& Add)
	{
		const Limits& L = T.At(size_t(K)).Is; const Chips Has = T.At(size_t(K)).Seats[size_t(T.Seat())].Stack; std::vector<Chips> Of; for (const Chips C : CvSorts) if (C >= L.Least) Of.push_back(C); while (Of.size() > 5 && Of.back() > std::max(Has, Chip)) Of.pop_back(); while (Of.size() > 6) Of.erase(Of.begin());
		std::vector<Button> B; for (const Chips C : Of) B.push_back({"", "", C <= Has, [Add, C] { Add(C); }, C, T.Kind(size_t(K)) == Game::Roulette && C == Chip}); return B;
	}

	void CasinoView::Buying(Sheet& S, Tables& T)
	{
		const size_t K = size_t(For); const bool bMore = At < 0; Head(S, T, For, bMore ? "How many more chips?" : "How many chips?", -1, 0); const double Has = T.Cash ? T.Cash() : 0; const Chips Least = bMore ? T.At(K).Is.Least : T.Entry(K); std::vector<Button> B; std::vector<Chips> Sums; for (const Chips M : {1, 2, 5, 10, 40}) Sums.push_back(Least * M); if (Has >= double(Least) + 1) Sums.push_back(Chips(Has));
		std::sort(Sums.begin(), Sums.end()); Sums.erase(std::unique(Sums.begin(), Sums.end()), Sums.end()); for (const Chips C : Sums) { const bool bAll = C == Chips(Has); B.push_back({bAll ? "All your cash" : Dollars(double(C)), bAll ? Dollars(double(C)) : "", double(C) <= Has && T.Ready(), [this, &T, K, C, bMore] { if (bMore) T.Buy(C); else T.Sit(K, At, C); Page = Pages::Play; Focus = -1; Time = 0; }}); }
		if (Has < double(Least)) S.Text(Face::Plain, S.Wide / 2, S.High - 20 * U, 2.6 * U, "You need at least " + Dollars(double(Least)) + " in cash to sit down here", CvWhite, .5);
		Row(S, B, S.High - 17.6 * U); Row(S, {{bMore ? "Back" : "Not now", "", true, [this, bMore] { Page = bMore ? Pages::Play : Pages::Shut; Focus = -1; }}}, S.High - 9.4 * U);
	}
	void CasinoView::Asking(Sheet& S, Tables& T, int K)
	{
		const bool bPoker = T.Kind(size_t(K)) == Game::Poker; Head(S, T, K, "What shall we play for?", -1, 0); const auto Pick = [](const auto& L, Chips Now, int By) { int I = 0; for (size_t N = 0; N < L.size(); N++) if (L[N] == Now) I = int(N); return L[size_t((I + By + int(L.size())) % int(L.size()))]; };
		double Y = S.High - 34 * U; const double W = 62 * U, X = S.Wide / 2 - W / 2; const auto Line = [&](const std::string& Name, const std::string& Is, const std::function<void(int)>& Turn) // a name, and what is chosen between two arrows
		{
			S.Box(X, Y, W, 6 * U, CvDark.Faded(.72), .9 * U); S.Text(Face::Plain, X + 2.4 * U, Y + 3.9 * U, 2.5 * U, Name, CvWhite.Faded(.88)); const double Mid = X + W - 17 * U; S.Text(Face::Strong, Mid, Y + 3.9 * U, 2.6 * U, Is, CvWhite, .5);
			for (const int D : {-1, 1}) { const double Bx = Mid + D * 13 * U - 2.4 * U; const bool bAt = Focus == int(Taps.size()); S.Box(Bx, Y + .7 * U, 4.8 * U, 4.6 * U, bAt ? CvWhite.Faded(.95) : CvWhite.Faded(.10), .7 * U); const double Cx = Bx + 2.4 * U, Cy = Y + 3 * U; S.Line({{Cx - D * .5 * U, Cy - 1 * U}, {Cx + D * .5 * U, Cy}, {Cx - D * .5 * U, Cy + 1 * U}}, .35 * U, bAt ? CvDark : CvWhite); Taps.push_back({Bx, Y, 4.8 * U, 6 * U, [Turn, D] { Turn(D); }}); } Y += 7 * U;
		};
		if (bPoker) { Line("Blinds", Dollars(double(Asks.Big / 2)) + " / " + Dollars(double(Asks.Big)), [this, Pick](int D) { Asks.Big = Pick(Blinds, Asks.Big, D); }); Line("Players, with the computer's", Bots < 2 ? "Friends only" : "Up to " + std::to_string(Bots), [this](int D) { const int N = Bots < 2 ? 1 : Bots; Bots = N + D > 5 ? 0 : N + D < 1 ? 5 : N + D < 2 ? 0 : N + D; }); }
		else { Line("Smallest bet", Dollars(double(Asks.Least)), [this, Pick](int D) { Asks.Least = Pick(Leasts, Asks.Least, D); if (Asks.Most && Asks.Most < Asks.Least) Asks.Most = 0; }); Line("Largest bet", Asks.Most ? Dollars(double(Asks.Most)) : "No limit", [this, Pick](int D) { do Asks.Most = Pick(Mosts, Asks.Most, D); while (Asks.Most && Asks.Most < Asks.Least); }); }
		S.Text(Face::Plain, S.Wide / 2, S.High - 11 * U - 7.2 * U, 2.1 * U, "Counts for the whole table, from the next hand on", CvWhite.Faded(.75), .5); Row(S, {{"Tell the dealer", "", true, [this, &T] { T.Stakes(Asks, Bots); Page = Pages::Play; Focus = -1; }}, {"Back", "", true, [this] { Page = Pages::Play; Focus = -1; }}}, S.High - 9.4 * U);
	}

	void CasinoView::Cards(Sheet& S, Tables& T, int K)
	{
		using St = Blackjack::Stage; const Blackjack& B = T.Cards(size_t(K)); const int Me = T.Seat(); const auto& Mine = B.Places[size_t(Me)]; const Chips Has = B.Seats[size_t(Me)].Stack; const double M = S.Wide / 2;
		const std::string Says = B.On == St::Bets ? B.Left < 0 ? "Place your bets" : Mine.bReady ? "Waiting for the others" : "Bets, please" : B.On == St::Deal ? "No more bets" : B.On == St::Insure ? "Insurance?" : B.On == St::Play ? B.Turn == Me ? "Your turn" : B.Turn >= 0 ? T.NameOf(B.Seats[size_t(B.Turn)].Who) + "'s turn" : "" : B.On == St::Dealer ? "The dealer plays" : SeenPoints(B.Dealer) > 21 ? "The dealer is bust" : "The dealer has " + std::string(B.Dealer.size() == 2 && SeenPoints(B.Dealer) == 21 ? "a blackjack" : std::to_string(SeenPoints(B.Dealer)));
		Head(S, T, K, Says, B.On == St::Bets ? B.Left : B.On == St::Play || B.On == St::Insure ? B.Left : -1, B.On == St::Bets ? Blackjack::ForBets : B.On == St::Insure ? Blackjack::ForSure : Blackjack::ForTurn);
		if (!B.Dealer.empty()) { const double H = 15 * U, Step = H * .76, W = Step * double(B.Dealer.size() - 1) + H * .7; for (size_t I = 0; I < B.Dealer.size(); I++) DrawCard(S, B.Dealer[I], M - W / 2 + Step * double(I), 14 * U, H); Badge(S, M, 30 * U, std::to_string(SeenPoints(B.Dealer)), CvDark.Faded(.8), CvWhite); }
		// One hand: the cards on top of each other, their sum, and the bet beside it.
		const auto Fate_ = [](const Hand& H) -> std::pair<std::string, Ink> { const std::string Up = Dollars(double(H.Got - H.Bet)); switch (H.Is) { case Fate::Natural: return {"Blackjack  +" + Up, CvGreen}; case Fate::Won: return {"+" + Up, CvGreen}; case Fate::Push: return {"Push", CvWhite}; case Fate::Lost: return {Count(H.Cards).Points > 21 ? "Bust" : "Lost", CvRed}; default: return {"", CvWhite}; } };
		const auto Hand_ = [&](const Hand& H, double Mid, double Y, double High, double Most, bool bNow, bool bBig)
		{
			const size_t N = H.Cards.size(); if (!N) return; const double Step = N > 1 ? std::min(High * (N < 3 ? .76 : bBig ? .42 : .36), (Most - High * .7) / double(N - 1)) : 0, W = Step * double(N - 1) + High * .7; if (bNow) S.Box(Mid - W / 2 - .7 * U, Y - .7 * U, W + 1.4 * U, High + 1.4 * U, CvOrange, .9 * U); for (size_t I = 0; I < N; I++) DrawCard(S, H.Cards[I], Mid - W / 2 + Step * double(I), Y, High, H.Is == Fate::Lost, I + 1 < N && Step < High * .6);
			const Total C = Count(H.Cards); const auto [Word, Col] = Fate_(H); const std::string Sum = H.Natural() ? "Blackjack" : C.bSoft && C.Points < 21 && !H.bDone ? std::to_string(C.Points - 10) + " / " + std::to_string(C.Points) : std::to_string(C.Points); if (Word.empty()) Badge(S, Mid, Y + High + .9 * U, Sum + (H.bDouble ? "  x2" : ""), CvDark.Faded(.8), C.Points > 21 ? CvRed : CvWhite); else Badge(S, Mid, Y + High + .9 * U, Word, CvDark.Faded(.85), Col);
		};
		std::vector<int> Others; for (int I = 0; I < int(B.Seats.size()); I++) if (B.Seats[size_t(I)].Who && I != Me) Others.push_back(I); const double Cw = std::min(24 * U, (S.Wide - 6 * U) / double(std::max<size_t>(1, Others.size())));
		for (size_t J = 0; J < Others.size(); J++)
		{
			const size_t I = size_t(Others[J]); const auto& P = B.Places[I]; const double Mid = M + (double(J) - double(Others.size() - 1) / 2) * Cw, Y = 35.5 * U; S.Box(Mid - Cw / 2 + .5 * U, Y, Cw - 1 * U, 17.6 * U, CvDark.Faded(.5), .9 * U); if (B.Turn == int(I)) S.Box(Mid - Cw / 2 + .5 * U, Y, Cw - 1 * U, .5 * U, CvOrange, .2 * U);
			S.Text(Face::Strong, Mid - Cw / 2 + 1.6 * U, Y + 3 * U, 2.1 * U, Cut(T.NameOf(B.Seats[I].Who), 2.1 * U, Cw - 10 * U), CvWhite); Chips Bet = P.Bet; for (const Hand& H : P.Hands) Bet += H.Bet; if (Bet) S.Text(Face::Plain, Mid + Cw / 2 - 1.6 * U, Y + 3 * U, 2 * U, "$" + Short(Bet), CvOrange, 1); const double N = double(P.Hands.size()), Each = (Cw - 2.4 * U) / std::max(1., N);
			for (size_t H = 0; H < P.Hands.size(); H++) Hand_(P.Hands[H], Mid + (double(H) - (N - 1) / 2) * Each, Y + 4.2 * U, 8.6 * U, Each - .5 * U, false, false);
			if (P.Hands.empty()) S.Text(Face::Plain, Mid, Y + 10 * U, 2 * U, B.Seats[I].bGoing ? "Leaving" : P.bReady ? "Ready" : P.Bet ? "Betting" : "Has not bet yet", CvWhite.Faded(.6), .5);
		}
		const double N = double(Mine.Hands.size()), Each = std::min(34 * U, (S.Wide - 10 * U) / std::max(1., N)); for (size_t H = 0; H < Mine.Hands.size(); H++) { const double Mid = M + (double(H) - (N - 1) / 2) * Each; Hand_(Mine.Hands[H], Mid, 57 * U, 16 * U, Each - 9 * U, B.Turn == Me && B.Which == int(H) && N > 1, true); if (Each > 24 * U) DrawChip(S, Mid - Each / 2 + 2 * U, 66 * U, 2.8 * U, Mine.Hands[H].Bet); }
		std::vector<Button> A; if (B.On != St::Bets) Want = 0;
		if (B.On == St::Bets)
		{
			Want = std::max(Want, Mine.Bet); A = Money(T, K, [this, &T](Chips C) { Want += C; T.Bet(0, Want); }); for (Button& O : A) O.bCan &= !B.Is.Most || Mine.Bet + O.Chip <= B.Is.Most; if (Mine.Bet) DrawChip(S, M, 62 * U, 5 * U, Mine.Bet); const std::string W = Mine.Bet ? "Your bet  " + Dollars(double(Mine.Bet)) : "Choose your chips"; S.Text(Face::Strong, M, 71.4 * U, 2.8 * U, W, CvWhite, .5);
			if (Mine.Bet) A.push_back({"Clear", "", true, [this, &T] { Want = 0; T.Clear(); }}); else if (Mine.Last) A.push_back({"Same again", Dollars(double(Mine.Last)), Mine.Last <= Has && B.Is.Fits(Mine.Last), [&T] { T.Again(); }}); A.push_back({"All in", "", Has > 0 && B.Is.Fits(Has + Mine.Bet), [this, &T, Has, Sum = Mine.Bet] { Want = Has + Sum; T.Bet(0, Want); }}); A.push_back({"Deal", "", Mine.Bet > 0 && !Mine.bReady, [&T] { T.Go(); }});
		}
		else if (B.On == St::Insure && !Mine.Hands.empty() && !Mine.bAsked) { const Chips Half = Mine.Hands[0].Bet / 2; A = {{"No thanks", "", true, [&T] { T.Insure(false); }}, {"Insurance", Dollars(double(Half)), Half > 0 && Half <= Has, [&T] { T.Insure(true); }}}; }
		else if (B.On == St::Play && B.Turn == Me) { const Chips Bet = Mine.Hands[size_t(B.Which)].Bet; A = {{"Hit", "", true, [&T] { T.Play(Move::Hit); }}, {"Stand", "", true, [&T] { T.Play(Move::Stand); }}, {"Double", Dollars(double(Bet)), B.Can(Me, Move::Double), [&T] { T.Play(Move::Double); }}, {"Split", Dollars(double(Bet)), B.Can(Me, Move::Split), [&T] { T.Play(Move::Split); }}}; }
		Bar(S, T, K, std::move(A));
	}

	void CasinoView::Wheel(Sheet& S, Tables& T, int K)
	{
		using St = Roulette::Stage; const Roulette& R = T.Wheel(size_t(K)); const int Me = T.Seat(); const auto& Mine = R.Places[size_t(Me)]; const Chips Has = R.Seats[size_t(Me)].Stack; const double M = S.Wide / 2; const auto Colour = [](int N) { return !N ? Ink{.05, .42, .22, 1} : Red(N) ? CvBlood : CvBlack; };
		if (!Chip) Chip = std::max<Chips>(25, R.Is.Least);
		if (Chip < R.Is.Least) Chip = R.Is.Least;
		const std::string Says = R.On == St::Bets ? R.Left < 0 ? "Place your bets" : Mine.bReady ? "Waiting for the others" : "Bets, please" : R.On == St::Spin ? "No more bets" : std::to_string(R.Number) + (R.Number ? Red(R.Number) ? " red" : " black" : "");
		Head(S, T, K, Says, R.On == St::Bets ? R.Left : -1, Roulette::ForBets); double X = M - 5.6 * U * double(std::min<size_t>(R.Before.size(), 10)) / 2; for (size_t I = 0; I < std::min<size_t>(R.Before.size(), 10); I++) { S.Box(X + .3 * U, 14 * U, 5 * U, 4.4 * U, Colour(R.Before[I]).Faded(I ? .8 : 1), .6 * U); if (!I) S.Box(X + .3 * U, 18.8 * U, 5 * U, .4 * U, CvOrange, .2 * U); S.Text(Face::Strong, X + 2.8 * U, 17.2 * U, 2.7 * U, std::to_string(R.Before[I]), CvWhite.Faded(I ? .8 : 1), .5); X += 5.6 * U; }
		if (R.On == St::Pay && Mine.Won) S.Text(Face::Strong, M, 27.5 * U, 5 * U, "You win " + Dollars(double(Mine.Won)), CvGreen, .5);
		// Who is here, in the colour of their chips.
		double Y = 25 * U; for (size_t I = 0; I < R.Seats.size(); I++) if (R.Seats[I].Who) { const std::string N = T.NameOf(R.Seats[I].Who); const Chips Out = R.Live(int(I)); S.Shade(4 * U, Y, 30 * U, 3.8 * U, CvDark.Faded(.66), CvDark.Faded(.1), CvDark.Faded(.66), CvDark.Faded(.1)); S.Band({6.2 * U, Y + 1.9 * U}, 0, 360, 0, 1.1 * U, CvOnes[I % 6]); S.Text(Face::Strong, 8.4 * U, Y + 2.65 * U, 2.1 * U, Cut(N, 2.1 * U, 17 * U), CvWhite); if (Out || R.Places[I].Won) S.Text(Face::Plain, 32.5 * U, Y + 2.65 * U, 2 * U, R.On == St::Pay ? R.Places[I].Won ? "+$" + Short(R.Places[I].Won) : "" : "$" + Short(Out), R.On == St::Pay ? CvGreen : CvOrange, 1); Y += 4.1 * U; }
		// The felt. One field is Fx by Fy; 0, 0 is the middle of number 1.
		const double Fx = 7.6 * U, Fy = 6 * U, X0 = M - 5.5 * Fx, Y0 = 64.2 * U; const auto Px = [&](double Gx) { return X0 + Gx * Fx; }; const auto Py = [&](double Gy) { return Y0 - Gy * Fy; }; const double Ln = .16 * U; const Ink Lines{.92, .86, .68, .85}; S.Box(Px(-1.75), Py(2.85), Fx * 14.5, Fy * 5.7, CvFelt.Faded(.93), 1.2 * U);
		int Over = -1; if (R.On == St::Bets) { if (bMouse) Over = SpotAt((Mx - X0) / Fx, (Y0 - My) / Fy); else if (Focus >= 0 && Focus < int(Taps.size())) Over = Taps[size_t(Focus)].Spot; else if (Focus >= 0 && Focus < int(Last.size())) Over = Last[size_t(Focus)].Spot; } const Spot* Lit = Over >= 0 ? &Spots()[size_t(Over)] : nullptr;
		const auto Field = [&](double Gx, double Gy, double W, double H, const std::string& N, const Ink* Fill, bool bLit) { const double Ax = Px(Gx - W / 2), Ay = Py(Gy + H / 2); if (Fill) S.Box(Ax + Fx * .06, Ay + Fy * .06, W * Fx - Fx * .12, H * Fy - Fy * .12, *Fill, .8 * U); if (bLit) S.Box(Ax, Ay, W * Fx, H * Fy, CvWhite.Faded(.26)); S.Line({{Ax, Ay}, {Ax + W * Fx, Ay}, {Ax + W * Fx, Ay + H * Fy}, {Ax, Ay + H * Fy}}, Ln, Lines, true); if (!N.empty()) S.Text(Face::Strong, Ax + W * Fx / 2, Ay + H * Fy / 2 + .95 * U, 2.7 * U, N, CvWhite, .5); };
		const auto Hit = [&](int N) { return (Lit && Lit->Has(N)) || (R.On == St::Pay && R.Number == N); }; const Ink Zero = Colour(0); Field(-1, 1, 1, 3, "0", &Zero, Hit(0)); for (int N = 1; N < 37; N++) { const Ink C = Colour(N); Field((N - 1) / 3, (N - 1) % 3, 1, 1, std::to_string(N), &C, Hit(N)); }
		for (size_t I = 0; I < Spots().size(); I++) if (const Spot& P = Spots()[I]; !P.Inside()) { const bool bL = int(I) == Over || (R.On == St::Pay && P.Has(R.Number)); if (P.Is == Kind::Column) Field(12, P.Y, 1, 1, "2 to 1", nullptr, bL); else if (P.Is == Kind::Dozen) Field(P.X, -1.05, 4, 1.1, P.Name(), nullptr, bL); else { const Ink C = Colour(P.Is == Kind::Red ? 1 : 2); const bool bC = P.Is == Kind::Red || P.Is == Kind::Black; Field(P.X, -2.1, 2, 1, bC ? "" : P.Name(), bC ? &C : nullptr, bL); } }
		std::map<int, int> Pile; for (size_t I = 0; I < R.Places.size(); I++) for (const Roulette::Stake& B : (R.On == St::Pay ? R.Places[I].Last : R.Places[I].Bets)) { if (R.On == St::Pay && (!R.Places[I].Won || !Spots()[B.Spot].Has(R.Number))) continue; const Spot& P = Spots()[B.Spot]; const int N = Pile[B.Spot]++; DrawChip(S, Px(P.X) + (N % 2 ? 1.1 : 0) * U, Py(std::max(P.Y, -2.1)) - N * .55 * U, 1.75 * U, B.Sum, &CvOnes[I % 6]); }
		std::vector<Button> A; if (R.On == St::Bets)
		{
			A = Money(T, K, [this](Chips C) { Chip = C; }); const Chips Out = R.Live(Me); if (Out) A.push_back({"Clear", Dollars(double(Out)), true, [&T] { T.Clear(); }}); else { Chips Sum = 0; for (const auto& B : Mine.Last) Sum += B.Sum; if (Sum) A.push_back({"Same again", Dollars(double(Sum)), Sum <= Has, [&T] { T.Again(); }}); } A.push_back({"Spin", "", Out > 0 && !Mine.bReady, [&T] { T.Go(); }});
			if (Lit) { const std::string W = Lit->Name() + "   pays " + std::to_string(Lit->Pays()) + " to 1"; Badge(S, M, Py(2.85) - 3.9 * U, W, CvDark.Faded(.8), CvWhite); }
		}
		Bar(S, T, K, std::move(A)); if (R.On == St::Bets) for (size_t I = 0; I < Spots().size(); I++) { const Spot& P = Spots()[I]; const bool bBig = P.Is == Kind::Dozen; Taps.push_back({Px(P.X) - .5 * U, Py(bBig ? -1.05 : P.Y) - .5 * U, 1 * U, 1 * U, [this, &T, I] { T.Bet(int(I), Chip); }, int(I)}); }
	}

	void CasinoView::Holdem(Sheet& S, Tables& T, int K)
	{
		using St = Poker::Stage; const Poker& P = T.Holdem(size_t(K)); const int Me = T.Seat(); const auto& Mine = P.Places[size_t(Me)]; const Chips Has = P.Seats[size_t(Me)].Stack; const double M = S.Wide / 2; const bool bTurn = P.On == St::Bets && P.Turn == Me; const auto Name = [&](int I) { return T.NameOf(P.Seats[size_t(I)].Who); };
		std::string Says = P.On == St::Wait ? P.Left < 0 ? "Waiting for somebody to play with" : "The next hand is coming" : P.On == St::Bets ? bTurn ? "Your turn" : P.Turn >= 0 ? Name(P.Turn) + " is thinking" : "" : P.On == St::Show ? "Cards on the table" : ""; if (P.On == St::Pay) { int N = 0, W = 0; Chips Sum = 0; for (int I = 0; I < int(P.Places.size()); I++) if (P.Places[size_t(I)].Won) { N++; if (P.Places[size_t(I)].Won > Sum) { Sum = P.Places[size_t(I)].Won; W = I; } } if (N) { const uint32_t H = P.Places[size_t(W)].Hand; Says = (W == Me ? "You win " : Name(W) + " wins ") + Dollars(double(Sum)) + (H ? "  -  " + WorthName(H) : ""); } }
		Head(S, T, K, Says, P.On == St::Bets ? P.Left : -1, Poker::ForTurn);
		static const char* const Did[] = {"", "Fold", "Check", "Call", "Raise", "All in", "Blind"}; std::vector<int> Others; for (int J = 1; J < int(P.Seats.size()); J++) if (const int I = (Me + J) % int(P.Seats.size()); P.Seats[size_t(I)].Who) Others.push_back(I); const double Cw = std::min(24 * U, (S.Wide - 6 * U) / double(std::max<size_t>(1, Others.size())));
		const auto Knob = [&](double X, double Y) { S.Band({X, Y}, 0, 360, 0, 1.35 * U, CvPaper); S.Text(Face::Strong, X, Y + .7 * U, 2 * U, "D", CvDark, .5); };
		for (size_t J = 0; J < Others.size(); J++)
		{
			const size_t I = size_t(Others[J]); const auto& Q = P.Places[I]; const double Mid = M + (double(J) - double(Others.size() - 1) / 2) * Cw, L = Mid - Cw / 2 + .5 * U, W = Cw - 1 * U, Y = 14 * U; const bool bIn = Q.bIn && !Q.bFolded; S.Fade = bIn || P.On == St::Wait ? 1 : .55; S.Box(L, Y, W, 20 * U, CvDark.Faded(.56), .9 * U); if (P.Turn == int(I)) S.Box(L, Y, W, .5 * U, CvOrange, .2 * U);
			S.Text(Face::Strong, L + 1.1 * U, Y + 3.1 * U, 2.2 * U, Cut(Name(int(I)), 2.2 * U, W - 9 * U), CvWhite); S.Text(Face::Plain, L + W - 1.1 * U, Y + 3.1 * U, 2.1 * U, "$" + Short(P.Seats[I].Stack), CvGreen, 1); if (Q.bIn && P.On != St::Deal) for (int C = 0; C < 2; C++) DrawCard(S, Q.Cards[size_t(C)], Mid + (C ? .3 : -7) * U, Y + 4.6 * U, 9.6 * U, Q.bOpen && P.On == St::Pay && !Q.Won); if (P.Button == int(I)) Knob(L + W - 2.2 * U, Y + 9.4 * U);
			const std::string D = Q.bAway ? "Sits out" : P.On == St::Pay && Q.Won ? "+" + Dollars(double(Q.Won)) : Q.bOpen && Q.Hand ? WorthName(Q.Hand).substr(0, WorthName(Q.Hand).find(',')) : Did[size_t(std::min<uint8_t>(6, uint8_t(Q.Did)))] + (Q.Bet && Q.bIn ? "  $" + Short(Q.Bet) : std::string()); S.Text(Face::Plain, Mid, Y + 17.7 * U, 2.1 * U, D, P.On == St::Pay && Q.Won ? CvGreen : Q.Did == Poker::Act::Raise || Q.Did == Poker::Act::AllIn ? CvOrange : CvWhite.Faded(.85), .5); S.Fade = 1;
		}
		if (P.On != St::Wait) { const double H = 13.5 * U, Step = H * .76, X = M - (Step * 4 + H * .7) / 2; for (int I = 0; I < 5; I++) if (size_t(I) < P.Board.size()) DrawCard(S, P.Board[size_t(I)], X + Step * I, 41 * U, H); else S.Line({{X + Step * I, 41 * U}, {X + Step * I + H * .7, 41 * U}, {X + Step * I + H * .7, 41 * U + H}, {X + Step * I, 41 * U + H}}, .14 * U, CvWhite.Faded(.22), true); const Chips All = P.All(); if (All) { const auto Pots = P.Pots(); std::string W = "Pot  " + Dollars(double(All)); if (Pots.size() > 1 && P.Turn < 0) { W = "Main pot  " + Dollars(double(Pots[0].Sum)); for (size_t I = 1; I < Pots.size(); I++) W += "   side  " + Dollars(double(Pots[I].Sum)); } Badge(S, M, 36.6 * U, W, CvDark.Faded(.8), CvWhite); } }
		if (Mine.bIn && P.On != St::Deal) { const bool bGrey = Mine.bFolded; for (int C = 0; C < 2; C++) DrawCard(S, Mine.Cards[size_t(C)], M + (C ? .4 : -11.6) * U, 58 * U, 16 * U, bGrey); if (P.Button == Me) Knob(M + 14.5 * U, 60 * U); std::vector<Card> C = P.Board; if (Mine.Cards[0].Known()) { C.insert(C.end(), Mine.Cards.begin(), Mine.Cards.end()); S.Text(Face::Strong, M + 14 * U, 68 * U, 2.5 * U, bGrey ? "Folded" : WorthName(Worth(C)), CvWhite); } if (Mine.In) S.Text(Face::Plain, M + 14 * U, 71.4 * U, 2.1 * U, "In the pot  " + Dollars(double(Mine.In)), CvWhite.Faded(.75)); }
		else if (!Mine.bIn && P.On != St::Wait) S.Text(Face::Strong, M, 66 * U, 2.8 * U, Mine.bAway ? "You sit out" : "You are in from the next hand on", CvWhite, .5);
		std::vector<Button> A; if (!bTurn) Raise = 0; if (Mine.bAway) A.push_back({"I am back", "", true, [&T] { T.Away(false); }});
		else if (bTurn)
		{
			const Chips Call = P.ToCall(Me), Low = P.MinTo(Me), Top = P.MaxTo(Me), Pot = P.All() + Call, Step = P.Big(); Raise = std::clamp(Raise, std::min(Low, Top), Top); A = {{"Fold", "", Call > 0, [&T] { T.Fold(); }}, {Call ? Call == Has ? "All in" : "Call" : "Check", Call ? Dollars(double(Call)) : "", true, [&T] { T.Call(); }}};
			if (P.MayRaise(Me)) { const auto Set = [&](const char* W, Chips To) { To = std::clamp(To, std::min(Low, Top), Top); A.push_back({W, "", Top > Low, [this, To] { Raise = To; }, 0, Raise == To}); }; Set("-", Raise - Step); A.back().bOn = false; Set("Half pot", P.High + Pot / 2); Set("Pot", P.High + Pot); Set("Max", Top); Set("+", Raise + Step); A.back().bOn = false; A.push_back({Raise == Top ? "All in" : P.High ? "Raise to" : "Bet", Dollars(double(Raise)), true, [this, &T] { T.To(Raise); }}); }
		}
		Bar(S, T, K, std::move(A));
	}

	void CasinoView::Draw(Sheet& S, Tables& T, double Dt)
	{
		U = std::min(S.High / 100, S.Wide / 122); Time += Dt; const int K = T.Where(); S.Fade = 1; Last.swap(Taps); Taps.clear(); if (bOver && Page == Pages::Play && (K >= 0 || Time > 3)) Page = Pages::Shut; if (K >= 0 && Page == Pages::Shut && !bOver) Page = Pages::Play; if (K < 0 && (Page == Pages::Dealer || (Page == Pages::Play && Time > 3))) Page = Pages::Shut; if (Page == Pages::Shut) { Want = Raise = 0; Focus = -1; return; }
		const double Sky = 30 * U; S.Shade(0, S.High - Sky, S.Wide, Sky, CvDark.Faded(0), CvDark.Faded(0), CvDark.Faded(.7), CvDark.Faded(.7)); if (Page == Pages::Buy) Buying(S, T); else if (K < 0) Head(S, T, For, "One moment", -1, 0); else if (Page == Pages::Dealer) Asking(S, T, K); else if (T.Kind(size_t(K)) == Game::Blackjack) Cards(S, T, K); else if (T.Kind(size_t(K)) == Game::Roulette) Wheel(S, T, K); else if (T.Kind(size_t(K)) == Game::Craps) Head(S, T, For, "Craps", -1, 0); /* it is only ever played at the table in the room */ else Holdem(S, T, K);
		if (bMouse) { Focus = -1; for (size_t I = 0; I < Taps.size(); I++) if (const Tap& O = Taps[I]; O.Spot < 0 && Mx >= O.X && Mx < O.X + O.W && My >= O.Y && My < O.Y + O.H) Focus = int(I); } else if (Focus >= int(Taps.size()) || (Focus < 0 && !Taps.empty())) Focus = Taps.empty() ? -1 : 0;
	}
	void CasinoView::Point(double X, double Y, bool bClick, bool bOther)
	{
		if (Page == Pages::Shut) return;
		if (std::hypot(X - Mx, Y - My) > 1 || bClick) bMouse = true;
		Mx = X; My = Y; (void)bOther; if (!bClick) return; for (const Tap& O : Taps) if (O.Spot < 0 && X >= O.X && X < O.X + O.W && Y >= O.Y && Y < O.Y + O.H) { const auto Do = O.Do; Do(); return; }
		const Tap* Near = nullptr; double Best = 3 * U; for (const Tap& O : Taps) if (O.Spot >= 0) { const double D = std::hypot(O.X + O.W / 2 - X, O.Y + O.H / 2 - Y); if (D < Best) { Best = D; Near = &O; } } if (Near) { const auto Do = Near->Do; Do(); }
	}
	void CasinoView::Take(Press P)
	{
		bMouse = false; if (Page == Pages::Shut) return; if (P == Press::Back) { if (Page == Pages::Buy) Page = At < 0 ? Pages::Play : Pages::Shut; else if (Page == Pages::Dealer) Page = Pages::Play; Focus = -1; return; } if (Taps.empty()) return; if (Focus < 0 || Focus >= int(Taps.size())) { Focus = 0; return; }
		if (P == Press::Accept) { const auto Do = Taps[size_t(Focus)].Do; Do(); return; } const int Dx = P == Press::Right ? 1 : P == Press::Left ? -1 : 0, Dy = P == Press::Down ? 1 : P == Press::Up ? -1 : 0; if (!Dx && !Dy) return;
		const Tap& F = Taps[size_t(Focus)]; const double X = F.X + F.W / 2, Y = F.Y + F.H / 2; int Best = -1; double Cost = 1e9; for (size_t I = 0; I < Taps.size(); I++) { const Tap& O = Taps[I]; const double Ax = O.X + O.W / 2 - X, Ay = O.Y + O.H / 2 - Y, Along = Ax * Dx + Ay * Dy, Off = std::abs(Dx ? Ay : Ax); if (Along < .5 * U || (Dx && Off > 2 * U)) continue; const double C = Along + Off * (Dx ? 6 : 1.6); if (C < Cost) { Cost = C; Best = int(I); } } if (Best >= 0) Focus = Best;
	}
}
