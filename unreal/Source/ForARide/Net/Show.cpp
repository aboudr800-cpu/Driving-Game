#include "Net/Show.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace Ride
{
	static double ShowFar(const Vec& A, const Vec& B) { return std::hypot(A.X - B.X, A.Z - B.Z); }
	static std::string ShowMoney(double D) { char B[32]; std::snprintf(B, sizeof B, "%.0f", D); std::string S = B; for (int K = int(S.size()) - 3; K > 0; K -= 3) S.insert(size_t(K), ","); return "$" + S; }

	void CarShow::Enter(Party* In_)
	{
		if (Room == In_) return; if (Room) { if (On != Stage::Idle && Of == Room->Me()) { Packer P(Mail::Show); P.Whole(uint64_t(Do::Off), 1); P.Whole(uint64_t(N), 4); Room->SayRace(P.B); } Room->OnShow = nullptr; Room->OnShutShow = nullptr; } On = Stage::Idle; All.clear(); Has.clear(); Of = Mine = Looks = 0; Room = In_;
		if (Room) { Room->OnShow = [this](Friend& F, std::span<const uint8_t> B) { Hear(F, B); }; Room->OnShutShow = [this] { Enter(nullptr); }; }
	}
	std::string CarShow::NameOf(PeerId Id) const { if (!Room) return {}; if (Id == Room->Me()) return Room->Called(); const Friend* F = Room->Find(Id); return F ? F->Name : "Somebody"; }
	const CarPhysics* CarShow::CarOf(PeerId Id) const { if (!Room) return nullptr; if (Id == Room->Me()) return I.Car; const Friend* F = Room->Find(Id); return F && F->Visible() && !F->bAsleep ? F->Car.get() : nullptr; }
	bool CarShow::Parked(PeerId Id, double Within) const { const CarPhysics* C = CarOf(Id); return C && C->Vel.Length() < .6 && ShowFar(C->Pos, Mid) < Within; }
	std::vector<PeerId> CarShow::Near(double Within) const { std::vector<PeerId> L; if (!Room) return L; if (Parked(Room->Me(), Within)) L.push_back(Room->Me()); for (const auto& F : Room->All()) if (Parked(F->Id, Within)) L.push_back(F->Id); return L; }
	CarShow::Entry* CarShow::In(PeerId Id) { const auto E = std::find_if(All.begin(), All.end(), [Id](const Entry& X) { return X.Id == Id; }); return E == All.end() ? nullptr : &*E; }

	// The friend's car one stands before and looks at: measured to its body, not to its middle.
	PeerId CarShow::Facing() const
	{
		if (!Room || !I.bFoot) return 0; PeerId Best = 0; double Least = 2.6; const Vec Way{-std::sin(I.Look), 0, -std::cos(I.Look)};
		for (const auto& F : Room->All()) if (const CarPhysics* C = CarOf(F->Id)) { const Vec D = I.Feet - C->Pos; if (std::abs(D.Y) > 2.5) continue; const double X = D.X * C->Right.X + D.Z * C->Right.Z, Z = D.X * C->Fwd.X + D.Z * C->Fwd.Z, Dx = std::max(0., std::abs(X) - C->S.Width / 2), Dz = std::max(0., std::abs(Z) - C->S.Length / 2), L = std::hypot(Dx, Dz), M = std::max(.1, std::hypot(D.X, D.Z)); if (L < Least && -(D.X * Way.X + D.Z * Way.Z) > .5 * M) { Least = L; Best = F->Id; } } return Best;
	}

	void CarShow::Next(Stage To, double For) { On = To; Until = T() + For; SentAt = -1e18; }
	void CarShow::Stop(const std::string& Why) { if (On != Stage::Idle && !Why.empty()) Word(Why); On = Stage::Idle; All.clear(); Has.clear(); Of = Mine = 0; }
	void CarShow::Count()
	{
		for (Entry& E : All) { E.Votes = 0; E.bVoted = Has.count(E.Id) != 0; } int Most = 0; for (const auto& [Who, For] : Has) if (Entry* E = In(For); E && Who != For) Most = std::max(Most, ++E->Votes); for (Entry& E : All) E.bWon = Most > 0 && E.Votes == Most;
	}
	// How it stands. The votes stay a secret until the end; before that one only sees who has voted.
	void CarShow::Send()
	{
		if (!Room) return; SentAt = T(); Packer P(Mail::Show); P.Whole(uint64_t(Do::Stands), 1); P.Whole(uint64_t(N), 4); P.Whole(uint64_t(On), 1); P.Whole(uint64_t(What), 1); P.Num(std::max(0., Left()), .1, 2); P.Num(Mid.X, .1, 4); P.Num(Mid.Y, .1, 4); P.Num(Mid.Z, .1, 4); P.Whole(All.size(), 1);
		for (const Entry& E : All) { P.Whole(E.Id, 8); P.Text(E.Name, 40); P.Text(E.Car, 60); P.Whole(On == Stage::Over ? uint64_t(E.Votes) : 0, 1); P.Whole(uint64_t(E.bVoted) | (On == Stage::Over && E.bWon ? 2 : 0), 1); } Room->SayRace(P.B);
	}
	void CarShow::Paid()
	{
		if (!Room || On != Stage::Over) return; const std::pair<PeerId, int> This{Of, N}; if (Done == This) return; Done = This; Again = T() + Rest; const Entry* E = In(Room->Me()); if (!E || !E->bWon) return;
		const int Share_ = int(std::count_if(All.begin(), All.end(), [](const Entry& X) { return X.bWon; })); if (Pay) Pay(std::floor(Prize() / Share_)); if (Won) Won(ShowThemes[size_t(What)], E->Car, int(All.size()));
	}
	void CarShow::Hear(Friend& F, std::span<const uint8_t> B)
	{
		if (!Room) return; Reader R(B); const Do D = Do(R.Whole(1)); const int Nr = int(R.Whole(4));
		if (D == Do::Vote) { const PeerId For = R.Whole(8); if (!R.Done() || Of != Room->Me() || Nr != N || On != Stage::Vote || For == F.Id || !In(For)) return; const auto Was = Has.find(F.Id); if (Was != Has.end() && Was->second == For) return; Has[F.Id] = For; Count(); SentAt = -1e18; return; }
		if (D == Do::Off) { if (R.Done() && On != Stage::Idle && Of == F.Id && Nr == N) { if (On == Stage::Over) Stop(""); else Stop("The car show is off"); } return; }
		if (D != Do::Stands) return; const Stage S = Stage(R.Whole(1)); const int Th = int(R.Whole(1)); const double In_ = R.Num(.1, 2); Vec At; At.X = R.Num(.1, 4); At.Y = R.Num(.1, 4); At.Z = R.Num(.1, 4); const int Many = int(R.Whole(1)); if (!R.bGood || S < Stage::Gather || S > Stage::Over || Th >= int(ShowThemes.size()) || Many > Party::Most) return;
		std::vector<Entry> L; for (int K = 0; K < Many && R.bGood; K++) { Entry E; E.Id = R.Whole(8); E.Name = R.Text(40); E.Car = R.Text(60); E.Votes = int(R.Whole(1)); const int Bits = int(R.Whole(1)); E.bVoted = (Bits & 1) != 0; E.bWon = (Bits & 2) != 0; L.push_back(std::move(E)); } if (!R.Done()) return;
		const bool bSame = On != Stage::Idle && Of == F.Id && N == Nr; if (!bSame)
		{
			const std::pair<PeerId, int> It{F.Id, Nr}; if (S == Stage::Over || Done == It) return; /* too late for that one */ if (ShowFar(I.Feet, At) > Leave) { if (Told != It) { Told = It; Word(F.Name + " has opened a car show"); } return; }
			if (On != Stage::Idle && !(On == Stage::Gather && F.Id < Of)) return; Stop(""); Of = F.Id; N = Nr; Mine = 0; Word(F.Name + " has opened a car show: " + ShowThemes[size_t(Th)]); // two who open one at the same moment: the same one of the two gives way everywhere
		}
		HeardAt = T(); On = S; What = Th; Until = T() + In_; Mid = At; All = std::move(L); if (Mine && !In(Mine)) Mine = 0; Paid();
	}

	void CarShow::Tick(const Me_& Now)
	{
		I = Now; if (!Room) return; const double T1 = T(); const PeerId Me = Room->Me(); Looks = Facing(); if (On == Stage::Idle) return; const double Far = ShowFar(I.Feet, Mid);
		if (Of != Me)
		{
			if (Far > Leave) { Stop(On == Stage::Over ? "" : "You left the car show"); return; } if (T1 - HeardAt > 9) { Stop(On == Stage::Over ? "" : "The car show is off"); return; } if (On == Stage::Over && T1 > Until) { Stop(""); return; }
			return; // the vote goes over a line that loses nothing
		}
		if (Far > Leave) { Packer P(Mail::Show); P.Whole(uint64_t(Do::Off), 1); P.Whole(uint64_t(N), 4); Room->SayRace(P.B); Stop(On == Stage::Over ? "" : "You left, so the car show is off"); return; }
		if (On == Stage::Gather)
		{
			std::vector<Entry> L; for (const PeerId Id : Near(Round)) L.push_back({Id, NameOf(Id), CarOf(Id)->S.Name}); std::sort(L.begin(), L.end(), [](const Entry& A, const Entry& B) { return A.Id < B.Id; }); const bool bNew = L.size() != All.size() || !std::equal(L.begin(), L.end(), All.begin(), [](const Entry& A, const Entry& B) { return A.Id == B.Id && A.Car == B.Car; }); if (bNew) { All = std::move(L); SentAt = -1e18; }
			if (T1 >= Until) { if (All.size() < 2) { Packer P(Mail::Show); P.Whole(uint64_t(Do::Off), 1); P.Whole(uint64_t(N), 4); Room->SayRace(P.B); Stop("A car show needs two parked cars"); return; } Next(Stage::Vote, Votes_); }
		}
		else if (On == Stage::Vote)
		{
			const size_t Were = All.size(); All.erase(std::remove_if(All.begin(), All.end(), [this](const Entry& E) { const CarPhysics* C = CarOf(E.Id); return !C || ShowFar(C->Pos, Mid) > Leave; }), All.end()); /* driven away, or gone home */ if (All.size() != Were) { for (auto H = Has.begin(); H != Has.end();) H = In(H->second) ? std::next(H) : Has.erase(H); if (Mine && !In(Mine)) Mine = 0; Count(); SentAt = -1e18; }
			if (All.size() < 2) { Packer P(Mail::Show); P.Whole(uint64_t(Do::Off), 1); P.Whole(uint64_t(N), 4); Room->SayRace(P.B); Stop("Nobody is left at the car show"); return; }
			if (std::all_of(All.begin(), All.end(), [](const Entry& E) { return E.bVoted; })) Until = std::min(Until, T1 + 4); /* a moment to think again */ if (T1 >= Until) { Count(); Next(Stage::Over, Shows); Paid(); }
		}
		else if (T1 >= Until) { Stop(""); return; }
		if (T1 - SentAt > 2) Send();
	}

	// ---- the one key
	std::string CarShow::Offer() const
	{
		if (!Room || !I.bFoot || I.bBusy) return {}; const PeerId Me = Room->Me(); if (On == Stage::Over) return {};
		if (On == Stage::Vote) return !Looks || Looks == Mine || std::none_of(All.begin(), All.end(), [this](const Entry& E) { return E.Id == Looks; }) ? std::string() : (Mine ? "Rather vote for " : "Vote for ") + NameOf(Looks);
		if (On == Stage::Gather) return Of == Me ? "Another theme" : std::string();
		if (!I.Car || I.Car->Vel.Length() > .6 || ShowFar(I.Feet, I.Car->Pos) > 6 || std::abs(I.Feet.Y - I.Car->Pos.Y) > 3 || T() < Again) return {}; for (const auto& F : Room->All()) if (const CarPhysics* C = CarOf(F->Id); C && C->Vel.Length() < .6 && ShowFar(C->Pos, I.Car->Pos) < Round) return "Open a car show"; return {};
	}
	void CarShow::Key()
	{
		if (Offer().empty()) return; const PeerId Me = Room->Me(); if (On == Stage::Gather) { What = (What + 1) % int(ShowThemes.size()); SentAt = -1e18; return; }
		if (On == Stage::Vote) { Mine = Looks; if (Of == Me) { Has[Me] = Mine; Count(); SentAt = -1e18; } else { Packer P(Mail::Show); P.Whole(uint64_t(Do::Vote), 1); P.Whole(uint64_t(N), 4); P.Whole(Mine, 8); Room->SayRace(P.B, Of); if (Entry* E = In(Me)) E->bVoted = true; } return; }
		Stop(""); N++; Of = Me; Mid = I.Car->Pos; Next(Stage::Gather, Gathers); // the first word goes out with the next picture
	}
	RaceWords CarShow::Says() const
	{
		RaceWords W; if (On == Stage::Idle || !Room) return W; const PeerId Me = Room->Me(); const int S = std::max(0, int(std::ceil(Left()))); char Clock_[16]; std::snprintf(Clock_, sizeof Clock_, "%d:%02d", S / 60, S % 60); W.Head = ShowThemes[size_t(What)];
		if (On == Stage::Gather) { W.Line = "Car show, park close by. Votes open in " + std::string(Clock_); W.Hint = All.size() < 2 ? "It needs two cars" : "The winner gets " + ShowMoney(Prize()); W.Bar = 1 - Left() / Gathers; }
		else if (On == Stage::Vote) { W.Line = "Walk up to the car you like best. " + std::string(Clock_) + " left"; W.Hint = Mine ? "Your vote: " + NameOf(Mine) : "The winner gets " + ShowMoney(Prize()); W.Bar = 1 - Left() / Votes_; }
		else
		{
			std::vector<const Entry*> Best; for (const Entry& E : All) if (E.bWon) Best.push_back(&E); W.bOver = true; W.Line = ShowThemes[size_t(What)]; if (Best.empty()) { W.Head = "Nobody voted"; return W; } W.Head.clear(); bool bMe = false; for (size_t K = 0; K < Best.size(); K++) { W.Head += (K == 0 ? "" : K + 1 == Best.size() ? " and " : ", ") + (Best[K]->Id == Me ? std::string("You") : Best[K]->Name); bMe |= Best[K]->Id == Me; }
			W.Head += Best.size() > 1 || bMe ? " win" : " wins"; if (Best.size() == 1) W.Line += ", " + Best[0]->Car; if (bMe) W.Hint = ShowMoney(std::floor(Prize() / double(Best.size()))) + " for you";
		}
		std::vector<const Entry*> L; for (const Entry& E : All) L.push_back(&E); if (On == Stage::Over) std::stable_sort(L.begin(), L.end(), [](const Entry* A, const Entry* B) { return A->Votes > B->Votes; });
		for (const Entry* E : L) { RaceWords::Row Q; Q.Name = E->Id == Me ? "You" : E->Name; Q.bMe = E->Id == Me; Q.Text = E->Car; if (On == Stage::Over) { Q.Place = 1; for (const Entry* O : L) Q.Place += O->Votes > E->Votes; Q.More = E->Votes == 1 ? "1 vote" : std::to_string(E->Votes) + " votes"; } else if (On == Stage::Vote && E->bVoted) Q.More = "Voted"; W.Rows.push_back(Q); } return W;
	}
}
