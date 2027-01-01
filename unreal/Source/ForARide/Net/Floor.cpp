#include "Net/Floor.h"
#include <algorithm>
#include <cmath>

namespace Ride::Casino
{
	GameFloor::GameFloor(size_t N, Luck Dice) : All(N), Roll(std::move(Dice)) { for (size_t K = 0; K < N; K++) for (size_t R = 0; R < 3; R++) All[K].Stop[R] = All[K].Was[R] = uint8_t((K * 7 + R * 5 + K * R * 3) % size_t(Stops)); } // before anybody has played: the same for all
	void GameFloor::SetPot(double P) { if (std::isfinite(P)) Pool = std::clamp(P, double(PotStart), 1e15); }
	Chips GameFloor::Mine() const { return Out + Due + BigDue; }
	void GameFloor::Post(Says What, uint64_t To, const std::function<void(Packer&)>& Rest) { if (!Room) return; Packer P(Mail::Floor); P.Whole(uint64_t(What), 1); if (Rest) Rest(P); Room->SayRace(P.B, To); }

	void GameFloor::Refund() { const Chips Sum = Mine(); if (BigDue) bTold = true; Out = Due = BigDue = 0; if (Sum > 0 && Purse) Purse(double(Sum)); }
	void GameFloor::Shut() { if (Room) Post(bWasHost ? Says::Closed : Says::Gone, bWasHost ? 0 : Boss); Refund(); for (Machine& M : All) M.Who = 0; bHeard = false; Asked = -9; }
	void GameFloor::Enter(Party* In) { if (Room == In) return; Shut(); if (Room) { Room->OnFloor = nullptr; Room->OnShutFloor = nullptr; } Room = In; bWasHost = Hosts(); Boss = Room ? Room->HostId() : 0; if (Mine_ >= 0) { Mine_ = -1; bLost = true; } if (Room) { Room->OnFloor = [this](Friend& F, std::span<const uint8_t> What) { Heard(F, What); }; Room->OnShutFloor = [this] { Enter(nullptr); }; } } // another room, another floor: whoever sits gets up

	void GameFloor::Seat(size_t K, uint64_t Who) { All[K].Who = Who; if (bWasHost) Post(Says::Seat, 0, [&](Packer& P) { P.Whole(K, 1); P.Whole(Who, 8); }); if (Mine_ == int(K) && Who && Who != Me()) { Mine_ = -1; bLost = true; } }
	bool GameFloor::Sit(size_t K) { if (K >= All.size() || !Ready() || Mine_ >= 0 || Out || (All[K].Who && All[K].Who != Me())) return false; Mine_ = int(K); bLost = false; if (Hosts()) Seat(K, Me()); else Post(Says::Sit, Boss, [&](Packer& P) { P.Whole(K, 1); }); return true; }
	void GameFloor::Rise() { if (Mine_ < 0) return; const size_t K = size_t(Mine_); Mine_ = -1; if (!Hosts()) All[K].Who = 0; if (Due) { const Chips D = Due; Due = 0; if (Purse) Purse(double(D)); } if (Hosts()) Seat(K, 0); else Post(Says::Rise, Boss); }

	bool GameFloor::Play(Chips Bet)
	{
		if (Mine_ < 0 || Bet < 1 || Out || All[size_t(Mine_)].Runs() || !Cash || !Purse || Cash() < double(Bet) || !Ready()) return false; if (Hosts()) { Purse(-double(Bet)); return Draw(size_t(Mine_), Me(), Bet); }
		Purse(-double(Bet)); Out = Bet; OutAt = Mine_; Post(Says::Play, Boss, [&](Packer& P) { P.Whole(uint64_t(Mine_), 1); P.Whole(uint64_t(Bet), 8); }); return true;
	}
	bool GameFloor::Draw(size_t K, uint64_t Who, Chips Bet) // only the host
	{
		if (K >= All.size() || All[K].Who != Who || All[K].T < SpinLong - .4 || Bet < 1 || Bet > Chips(1e15)) return false; const Spun S = Spin(Bet, Pool, Roll);
		Post(Says::Spun_, 0, [&](Packer& P) { P.Whole(K, 1); for (const uint8_t B : S.Stop) P.Whole(B, 1); P.Whole(uint64_t(S.Bet), 8); P.Whole(uint64_t(S.Won), 8); P.Whole(uint64_t(S.Pot), 8); P.Exact(Pool); }); Show(K, S); return true;
	}
	void GameFloor::Show(size_t K, const Spun& S) { Machine& M = All[K]; if (M.Runs()) Pay(K); M.Was = M.Stop; M.Stop = S.Stop; M.Bet = S.Bet; M.Won = S.Won; M.Pot = S.Pot; M.T = 0; M.Nr++; M.bOwn = int(K) == Mine_ || (Out > 0 && int(K) == OutAt); if (int(K) == Mine_) { Out = 0; Due += S.Won + S.Pot; } else if (M.bOwn) { Out = 0; if (S.Won + S.Pot > 0 && Purse) Purse(double(S.Won + S.Pot)); } } // the last: they had got up already
	void GameFloor::Pay(size_t K) { All[K].T = 99; if (int(K) == Mine_ && Due) { const Chips D = Due; Due = 0; if (Purse) Purse(double(D)); } if (OnStop) OnStop(K); if (All[K].bOwn) { All[K].bOwn = false; if (Decided) Decided(K, All[K].Bet, All[K].Won + All[K].Pot); } }

	bool GameFloor::Turn(int Misses, bool bCar) { if (Big.Runs()) return false; const int F = DrawField(Misses, Roll); BigDue = F || !bCar ? Worth(F) : 0; bTold = false; Start(Me(), F); Post(Says::Turn, 0, [&](Packer& P) { P.Whole(uint64_t(F), 1); }); return true; }
	void GameFloor::Start(uint64_t Who, int Field) { Big.From = std::fmod(Big.At(), 6.283185307179586); Big.Who = Who; Big.Field = Field; Big.T = 0; Big.Nr++; }

	// ---- the board, and the cards
	void GameFloor::Note(BigWin W, int Which) { Board.Add(W); if (W.Sum < WinTold) return; if (W.Sum >= WinCheered || (Which >= 0 && size_t(Which) < All.size() && All[size_t(Which)].Pot > 0)) { /* the jackpot always */ Cheer = 0; CheerAt = Which; } if (OnBig) OnBig(W, Which); }
	void GameFloor::Tell(Chips Sum, uint8_t On, int Day, int Which)
	{
		if (Sum < WinShown) return; const BigWin W{Room ? Room->Called() : "Driver", Sum, On, Day}; Note(W, Which); Post(Says::Big, 0, [&](Packer& P) { P.Whole(uint64_t(W.Sum), 8); P.Whole(W.On, 1); P.Whole(uint64_t(W.Day), 4); P.Whole(uint64_t(Which + 1), 1); });
	}
	void GameFloor::SetLevel(Level L) { if (L == Own) return; Own = L; Post(Says::Card, 0, [&](Packer& P) { P.Whole(uint64_t(L), 1); }); }
	Level GameFloor::Best() const { Level L = Own; if (Room) for (const auto& [Who, C] : Cards) if (C > L && Room->Find(Who)) L = C; return L; }
	void GameFloor::Meet() // whoever is new gets to know the card and the board, once
	{
		if (!Room) { Told.clear(); Cards.clear(); return; } for (const auto& F : Room->All()) if (F->bKnown && !Told[F->Id]) { Told[F->Id] = true; Post(Says::Card, F->Id, [&](Packer& P) { P.Whole(uint64_t(Own), 1); }); if (!Board.Best.empty()) Post(Says::Boards, F->Id, [&](Packer& P) { P.Whole(Board.Best.size(), 1); for (const BigWin& W : Board.Best) { P.Whole(uint64_t(W.Sum), 8); P.Whole(W.On, 1); P.Whole(uint64_t(W.Day), 4); P.Text(W.Name, 80); } }); }
		std::erase_if(Told, [this](const auto& T) { return !Room->Find(T.first); });
	}

	void GameFloor::Lose(uint64_t Who) { for (size_t K = 0; K < All.size(); K++) if (All[K].Who == Who) Seat(K, 0); }
	void GameFloor::Heard(Friend& F, std::span<const uint8_t> What)
	{
		Reader R(What); const Says Kind = Says(R.Whole(1)); if (!R.bGood) return; if (Kind == Says::Turn) { const int Field = int(R.Whole(1)); if (R.Done() && Field < Fields && !Big.Runs()) Start(F.Id, Field); return; }
		if (Kind == Says::Serves) { if (OnServe) OnServe(F.Id, R); return; }
		if (Kind == Says::Card) { const uint64_t L = R.Whole(1); if (R.Done() && L < 4) Cards[F.Id] = Level(L); return; }
		if (Kind == Says::Big) { BigWin W{F.Name, Chips(R.Whole(8)), uint8_t(R.Whole(1)), 0}; W.Day = int(R.Whole(4)); const int M = int(R.Whole(1)) - 1; if (R.Done() && W.Sum >= WinShown && W.Sum <= Chips(1e15) && M < int(All.size()) + 32) Note(W, M); return; }
		if (Kind == Says::Boards) { std::vector<BigWin> L(std::min<size_t>(size_t(R.Whole(1)), WinBoard::Most)); for (BigWin& W : L) { W.Sum = Chips(R.Whole(8)); W.On = uint8_t(R.Whole(1)); W.Day = int(R.Whole(4)); W.Name = CleanName(R.Text(80)); } if (R.Done()) for (const BigWin& W : L) Board.Add(W); return; }
		if (Hosts())
		{
			if (!bWasHost) return; if (Kind == Says::Hello) { Post(Says::All, F.Id, [&](Packer& P) { P.Exact(Pool); P.Whole(All.size(), 1); for (const Machine& M : All) { P.Whole(M.Who, 8); for (const uint8_t B : M.Stop) P.Whole(B, 1); } }); return; }
			if (Kind == Says::Gone || Kind == Says::Rise) { Lose(F.Id); return; } const size_t K = size_t(R.Whole(1)); if (K >= All.size()) return;
			if (Kind == Says::Sit && R.Done()) { if (All[K].Who && All[K].Who != F.Id) Post(Says::Seat, F.Id, [&](Packer& P) { P.Whole(K, 1); P.Whole(All[K].Who, 8); }); else { Lose(F.Id); Seat(K, F.Id); } return; }
			if (Kind == Says::Play) { const uint64_t Bet = R.Whole(8); if (!R.Done() || Bet > uint64_t(1e15) || !Draw(K, F.Id, Chips(Bet))) Post(Says::No, F.Id); } return;
		}
		if (F.Id != Boss || Room->HostId() != Boss) return; if (Kind == Says::Closed) { Refund(); for (Machine& M : All) M.Who = 0; bHeard = false; return; } if (Kind == Says::No) { const Chips Sum = Out; Out = 0; if (Sum && Purse) Purse(double(Sum)); return; }
		if (Kind == Says::All) { const double P = R.Exact(); if (R.Whole(1) != All.size()) return; std::vector<Machine> New = All; for (Machine& M : New) { M.Who = R.Whole(8); for (uint8_t& B : M.Stop) B = uint8_t(R.Whole(1) % uint64_t(Stops)); M.Was = M.Stop; M.T = 99; } if (!R.Done()) return; All = std::move(New); SetPot(P); bHeard = true; if (const int K = Mine_; K >= 0 && All[size_t(K)].Who != Me()) { Mine_ = -1; Sit(size_t(K)); if (Mine_ < 0) bLost = true; } return; } // whoever sits there already says so to a new host
		const size_t K = size_t(R.Whole(1)); if (K >= All.size()) return; if (Kind == Says::Seat) { const uint64_t Who = R.Whole(8); if (R.Done()) Seat(K, Who); return; }
		if (Kind == Says::Spun_) { Spun S; for (uint8_t& B : S.Stop) B = uint8_t(R.Whole(1) % uint64_t(Stops)); S.Bet = Chips(R.Whole(8)); S.Won = Chips(R.Whole(8)); S.Pot = Chips(R.Whole(8)); const double P = R.Exact(); if (!R.Done() || S.Bet < 0 || S.Won < 0 || S.Pot < 0) return; SetPot(P); Show(K, S); }
	}
	void GameFloor::Tick(double Dt)
	{
		Clock += Dt; Cheer = std::min(99., Cheer + Dt); Meet(); if (Room && (Room->Host() != bWasHost || Room->HostId() != Boss)) { Refund(); for (Machine& M : All) M.Who = 0; bWasHost = Room->Host(); Boss = Room->HostId(); bHeard = false; Asked = -9; if (Hosts() && Mine_ >= 0) All[size_t(Mine_)].Who = Me(); }
		if (Hosts()) { if (Room) for (const Machine& M : All) if (M.Who && M.Who != Me() && !Room->Find(M.Who)) { Lose(M.Who); break; } } else if (!bHeard && Boss && Clock - Asked > 2) { Asked = Clock; Post(Says::Hello, Boss); }
		for (size_t K = 0; K < All.size(); K++) if (All[K].T < 90) { const bool bRan = All[K].Runs(); All[K].T += Dt; if (bRan && !All[K].Runs()) Pay(K); }
		if (Big.T < 90) { const bool bRan = Big.Runs(); Big.T += Dt; if (bRan && !Big.Runs() && Big.Who == Me() && !bTold) { bTold = true; const Chips Sum = BigDue; BigDue = 0; if (Purse && Sum) Purse(double(Sum)); if (Won) Won(Big.Field, Sum); } else if (Big.T >= 90) Big.T = 90; }
	}
}
