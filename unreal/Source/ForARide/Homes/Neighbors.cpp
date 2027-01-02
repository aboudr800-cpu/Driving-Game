#include "Homes/Neighbors.h"
#include "Money/Skills.h"

namespace Ride::Homes
{
	static constexpr size_t KindsOf = size_t(Kind::Count);
	void Neighbors::Post(Says What, PeerId To, const std::function<void(Packer&)>& Rest) { if (!Room) return; Packer P(Mail::Home); P.Whole(uint64_t(What), 1); if (Rest) Rest(P); Room->SayRace(P.B, To); }
	std::vector<std::string> Neighbors::Gone() const { std::vector<std::string> G; if (!Car.empty() && !CarOf) G.push_back(Car); for (const auto& [C, Who] : Lent) G.push_back(C); return G; }

	void Neighbors::Enter(Party* In)
	{
		if (Room == In) return; if (Room) { Room->OnHome = nullptr; Room->OnShutHome = nullptr; } Room = In; Friends_.clear(); Sent.clear(); SentWant.clear(); Met_.clear(); Lent.clear(); Table = {}; bTable = false; Asked = Told = -9; bWasHost = Host(); Boss = Room ? Room->HostId() : 0; CarOf = 0;
		if (Room) { Room->OnHome = [this](Friend& F, std::span<const uint8_t> What) { Listen(F, What); }; Room->OnShutHome = [this] { Enter(nullptr); }; } if (Host()) for (const Home& H : Own.Mine) Table.Ask(Me(), H.Is, H.Lot); Bind();
	}
	void Neighbors::SetPlaces(Places* On) { Here = On; Bind(); }

	// ---- the lots
	void Neighbors::TellTable(PeerId To) { Post(Says::Table, To, [this](Packer& P) { for (size_t K = 0; K < KindsOf; K++) for (int L = 0; L < Lots::Each; L++) P.Whole(Table.At(Kind(K), L).value_or(0), 8); }); }
	void Neighbors::Grant(Kind K, int Like, PeerId Who) { const int Had = Table.Of(Who, K), Got = Table.Ask(Who, K, Like); if (Got != Had) { TellTable(0); Bind(); } }
	const Neighbors::House* Neighbors::Of(PeerId Who, Kind K) const { const auto I = Friends_.find({Who, uint8_t(K)}); return I == Friends_.end() ? nullptr : &I->second; }
	std::vector<std::pair<PeerId, Kind>> Neighbors::Theirs() const { std::vector<std::pair<PeerId, Kind>> L; for (const auto& [W, H] : Friends_) L.push_back({W.first, Kind(W.second)}); return L; }
	std::string Neighbors::WearsAt(const Site& S, const std::string& C) const { if (S.Owner == Me()) return WearsOf ? WearsOf(C) : C; if (const House* H = Of(S.Owner, S.Of)) if (const auto I = H->Wears.find(C); I != H->Wears.end()) return I->second; return C; }
	void Neighbors::Bind()
	{
		if (!Here) return; for (const auto& S : Here->All)
		{
			S->Owner = Table.At(S->Of, S->Lot).value_or(0); S->Away.clear(); if (!S->Owner) { S->Has = nullptr; S->MayDo = uint8_t(May::Visit) | uint8_t(May::Touch); continue; } if (S->Owner == Me()) { S->Has = Own.Find(S->Of); S->MayDo = 7; S->Away = Gone(); continue; }
			const House* H = Of(S->Owner, S->Of); S->Has = H ? &H->Is.Is : nullptr; S->MayDo = H ? H->Is.MayDo : uint8_t(0); if (H) { S->Away = H->Out; if (H->bWant) S->Want = H->Want; if (S->Want.bParty) S->MayDo |= uint8_t(May::Visit); }
		}
	}

	// ---- what an owner tells. Only to those for whom it has changed
	std::vector<uint8_t> Neighbors::Now(const Home& H, PeerId For) const
	{
		Packer P(Mail::Home); P.Whole(uint64_t(Says::House), 1); const auto Out = Gone(); P.Whole(Out.size(), 1); for (const auto& C : Out) P.Text(C, 40); std::vector<std::string> L; for (const Parked& G : H.Garage) for (const auto& C : {G.Car, G.Under}) if (!C.empty()) L.push_back(C); P.Whole(L.size(), 1); for (const auto& C : L) { P.Text(C, 40); StoodStill& Q = Looks_[C]; Q.Take(WearsOf ? WearsOf(C) : C, Time); P.Text(Q.Said, 1500); } const auto B = Pack(H, For); P.B.insert(P.B.end(), B.begin(), B.end()); return std::move(P.B);
	}
	void Neighbors::Tell(PeerId To, Kind K) { const Home* const H = Own.Find(K); if (!H || !Room) return; auto B = Now(*H, To); auto& Was = Sent[{To, uint8_t(K)}]; if (B == Was) return; Room->SayRace(B, To); Was = std::move(B); }

	void Neighbors::Tick(const std::vector<Person>& All, double Clock, double Dt)
	{
		Time += Dt; if (Room && (Room->Host() != bWasHost || Room->HostId() != Boss)) { bWasHost = Room->Host(); Boss = Room->HostId(); Asked = -9; if (bWasHost) { for (const Home& H : Own.Mine) Table.Ask(Me(), H.Is, std::max(0, Table.Of(Me(), H.Is) < 0 ? H.Lot : Table.Of(Me(), H.Is))); TellTable(0); } } // the next host goes on with the lots as everybody knows them
		if (Room)
		{
			for (const auto& F : Room->All()) if (F->bKnown && !Met_[F->Id]) { Met_[F->Id] = true; if (bWasHost) TellTable(F->Id); for (const auto& [K, W] : SentWant) Post(Says::Want, F->Id, [&](Packer& P) { P.Whole(K, 1); P.Whole(W.Doors, 2); P.Whole(uint64_t(W.bUp) | uint64_t(W.bParty) << 1, 1); P.Part(double(W.Level)); }); }
			bool bLeft = false; std::erase_if(Met_, [&](const auto& M) { if (Room->Find(M.first)) return false; bLeft = true; const PeerId Who = M.first; if (bWasHost) Table.Left(Who); std::erase_if(Friends_, [Who](const auto& H) { return H.first.first == Who; }); std::erase_if(Sent, [Who](const auto& H) { return H.first.first == Who; }); std::erase_if(Lent, [Who](const auto& L) { return L.second == Who; }); if (CarOf == Who) CarOf = 0; return true; }); if (bLeft) { if (bWasHost) TellTable(0); Bind(); }
			if (!bWasHost && Boss && Time - Asked > 2) for (const Home& H : Own.Mine) if (!bTable || Table.Of(Me(), H.Is) < 0) { Asked = Time; Post(Says::Ask, Boss, [&](Packer& P) { P.Whole(uint64_t(H.Is), 1); P.Whole(uint64_t(H.Lot), 1); }); }
			if (Time - Told > .15) { Told = Time; for (const auto& F : Room->All()) if (F->bKnown) for (const Home& H : Own.Mine) Tell(F->Id, H.Is); }
		}
		if (bWasHost) { bool bNew = false; for (const Home& H : Own.Mine) if (Table.Of(Me(), H.Is) < 0) bNew |= Table.Ask(Me(), H.Is, H.Lot) >= 0; if (bNew) { TellTable(0); Bind(); } }
		if (!Here) return; Bind(); if (const Site* const P = Party_(Me())) { bool bHere = false; for (const Person& Q : All) bHere |= Q.Id == Me() && P->Far(Q.At.X, Q.At.Z) < P->Round + 60; Gone_ = bHere ? 0 : Gone_ + Dt; if (Gone_ > 60) { Ends(); if (Tip) Tip("You left, so the party is over"); } } // a minute to fetch something from the car
		for (const auto& S : Here->All)
		{
			std::vector<Body> About; for (const Person& P : All) if (S->Far(P.At.X, P.At.Z) < S->Round + 12) { Body B; B.At = P.At; B.Speed = P.Speed; B.bCar = P.bCar; B.May = P.Id == S->Owner ? uint8_t(7) : P.Id == Me() ? S->MayDo : S->Owner == Me() && S->Has ? uint8_t(S->Has->Friends.For(P.Id) | (S->Want.bParty ? uint8_t(May::Visit) : 0)) : uint8_t(7); About.push_back(B); }
			const bool bRules = !S->Owner || S->Owner == Me(); S->Step(About, Clock, Dt, bRules); if (S->Owner == Me()) { Wanted& Was = SentWant[uint8_t(S->Of)]; if (Was.Doors != S->Want.Doors || Was.bUp != S->Want.bUp || Was.bParty != S->Want.bParty) Post(Says::Want, 0, [&](Packer& P) { P.Whole(uint64_t(S->Of), 1); P.Whole(S->Want.Doors, 2); P.Whole(uint64_t(S->Want.bUp) | uint64_t(S->Want.bParty) << 1, 1); P.Part(double(S->Want.Level)); }); Was = S->Want; }
		}
	}

	// ---- what one does there oneself
	bool Neighbors::Buy(Site& S) { if (S.Owner || Own.Find(S.Of)) return false; const double Cost = PriceOf(S.Of); if (Cost > 0 && (!Pays || !Pays(Cost, true))) return false; Home* const H = Own.Buy(S.Of); if (!H) return false; H->Lot = S.Lot; if (Host()) Grant(S.Of, S.Lot, Me()); else { Asked = Time; Post(Says::Ask, Boss, [&](Packer& P) { P.Whole(uint64_t(S.Of), 1); P.Whole(uint64_t(S.Lot), 1); }); } if (Changed) Changed(); Bind(); return true; }
	void Neighbors::Driving(const std::string& C, PeerId Whose) { if (C == Car && Whose == CarOf) return; if (CarOf && Room) Post(Says::Back, CarOf, [this](Packer& P) { P.Text(Car, 40); }); Car = C; CarOf = Whose; Bind(); }
	bool Neighbors::Park(const std::string& C, const Vec& Where) { if (!Here || C.empty()) return false; for (const auto& S : Here->All) if (S->Owner == Me()) if (const int Nr = S->SpotAt(Where); Nr >= 0) { if (!Own.Put(C, {S->Of, Nr, false})) return false; if (Home* const H = Own.Find(S->Of); H && H->Garage[size_t(Nr)].On == Stand::Lift && H->Garage[size_t(Nr)].Under.empty()) H->Garage[size_t(Nr)].Up = 0; if (Changed) Changed(); Bind(); return true; } return false; }
	void Neighbors::Lend(PeerId To, Kind K, int Nr) // only the owner: the car leaves its place, if it is still there
	{
		Home* const H = Own.Find(K); if (!H || Nr < 0 || size_t(Nr) >= H->Garage.size()) { Post(Says::No, To); return; } const std::string C = H->Garage[size_t(Nr)].Car; const auto Out = Gone(); if (C.empty() || bJob(C) || std::find(Out.begin(), Out.end(), C) != Out.end() || H->Garage[size_t(Nr)].Up > 0 || !H->Garage[size_t(Nr)].Under.empty()) { Post(Says::No, To); return; }
		Lent[C] = To; Bind(); Post(Says::Yes, To, [&](Packer& P) { P.Whole(uint64_t(K), 1); P.Whole(uint64_t(Nr), 1); P.Text(C, 40); P.Text(WearsOf ? WearsOf(C) : C, 1500); });
	}
	void Neighbors::Serve(Site& S, const Site::Offer& O, PeerId Who)
	{
		if (O.What == Site::Does::Song) { if (S.Want.bParty && OnSong) OnSong(); return; } if (O.What == Site::Does::Party) { const bool bWas = S.Want.bParty; Ends(); S.Want.bParty = !bWas; Gone_ = 0; if (Tip) Tip(bWas ? "The party is over" : Room && !Room->Alone() ? "Everybody is invited" : "The party is on"); return; }
		if (O.What == Site::Does::Desk) { if (OnDesk) OnDesk(O.Nr); return; } if (O.What == Site::Does::Lift) { if (Own.Raise(S.Of, O.Nr, O.bDown ? 0 : 1) && Changed) Changed(); return; } if (O.What != Site::Does::Take) { S.Do(O); return; } if (Who != Me()) { Lend(Who, S.Of, O.Nr); return; }
		if (!S.Stands(O.Nr)) return; const std::string C = S.Has->Garage[size_t(O.Nr)].Car; const Drive D{C, WearsOf ? WearsOf(C) : C, S.SpotPlace(O.Nr), S.SpotYaw(O.Nr), 0}; Driving(C, 0); if (OnDrive) OnDrive(D);
	}
	const Site* Neighbors::Party_(PeerId Who) const { if (Here && Who) for (const auto& S : Here->All) if (S->Owner == Who && S->Want.bParty) return S.get(); return nullptr; }
	void Neighbors::Ends() { if (Here) for (const auto& S : Here->All) if (S->Owner == Me()) S->Want.bParty = false; }
	void Neighbors::Do(Site& S, const Site::Offer& O)
	{
		if (O.What == Site::Does::None) return; if (O.What == Site::Does::Buy) { const bool bHad = Own.Find(S.Of) != nullptr; if (!Buy(S)) { if (Tip) Tip(bHad ? "You have one of these already" : "It costs " + Dollars(PriceOf(S.Of)) + ", cash and bank together"); } else if (S.Of == Kind::Shop && Tip) Tip("The shop is yours"); return; } if (!S.Owner || S.Owner == Me()) { Serve(S, O, Me()); return; }
		Post(Says::Please, S.Owner, [&](Packer& P) { P.Whole(uint64_t(S.Of), 1); P.Whole(uint64_t(O.What), 1); P.Whole(uint64_t(O.Nr), 1); P.Whole(O.bDown, 1); });
	}

	void Neighbors::Listen(Friend& F, std::span<const uint8_t> What)
	{
		Reader R(What); const Says Kind_ = Says(R.Whole(1)); if (!R.bGood) return; const auto Which = [&]() -> std::optional<Kind> { const uint64_t K = R.Whole(1); if (!R.bGood || K >= KindsOf) return std::nullopt; return Kind(K); };
		switch (Kind_)
		{
		case Says::Ask: { const auto K = Which(); const int Like = int(R.Whole(1)); if (!K || !R.Done() || !Host()) return; Grant(*K, Table.Of(F.Id, *K) >= 0 ? Table.Of(F.Id, *K) : Like, F.Id); TellTable(F.Id); return; }
		case Says::Table: { if (Host() || F.Id != Room->HostId()) return; Lots New; for (size_t K = 0; K < KindsOf; K++) for (int L = 0; L < Lots::Each; L++) if (const PeerId Who = R.Whole(8)) New.Ask(Who, Kind(K), L); if (!R.Done()) return; Table = New; bTable = true; Bind(); return; }
		case Says::House:
		{
			House H; for (uint64_t N = R.Whole(1); N > 0 && R.bGood; N--) H.Out.push_back(R.Text(40)); for (uint64_t N = R.Whole(1); N > 0 && R.bGood; N--) { const std::string C = R.Text(40); H.Wears[C] = R.Text(1500); } if (!R.bGood) return; const auto Is = Unpack(What.subspan(R.At)); if (!Is) return; H.Is = *Is; const auto At = std::pair{F.Id, uint8_t(Is->Is.Is)}; if (const auto I = Friends_.find(At); I != Friends_.end()) { H.Want = I->second.Want; H.bWant = I->second.bWant; } Friends_[At] = std::move(H); Bind(); return;
		}
		case Says::Want: { const auto K = Which(); Wanted W; W.Doors = uint16_t(R.Whole(2)); { const uint64_t B = R.Whole(1); W.bUp = B & 1; W.bParty = B & 2; } W.Level = float(R.Part()); if (!K || !R.Done()) return; if (const auto I = Friends_.find({F.Id, uint8_t(*K)}); I != Friends_.end()) { const bool bWas = I->second.bWant && I->second.Want.bParty; I->second.Want = W; I->second.bWant = true; if (W.bParty != bWas && Tip) Tip(F.Name + (W.bParty ? " is having a party. Everybody may come: " + std::string(NameOf(*K)) : "'s party is over")); } return; }
		case Says::Please:
		{
			const auto K = Which(); Site::Offer O; O.What = Site::Does(R.Whole(1)); O.Nr = int(R.Whole(1)); O.bDown = R.Whole(1) & 1; if (!K || !R.Done() || !Here) return; const Home* const H = Own.Find(*K); const int L = Table.Of(Me(), *K); Site* const S = L < 0 ? nullptr : Here->Find(*K, L); if (!H || !S) { if (O.What == Site::Does::Take) Post(Says::No, F.Id); return; }
			const May Needs = O.What == Site::Does::Take ? May::Drive : O.What == Site::Does::Call || O.What == Site::Does::Ride ? May::Visit : May::Touch; if (O.What == Site::Does::Party || O.What == Site::Does::Desk) return; const bool bGuest = S->Want.bParty && Needs == May::Visit; if (O.What < Site::Does::Lift || O.What >= Site::Does::Count || !(H->Friends.Can(F.Id, Needs) || bGuest)) { if (O.What == Site::Does::Take) Post(Says::No, F.Id); return; } Serve(*S, O, F.Id); return;
		}
		case Says::Yes: { const auto K = Which(); const int Nr = int(R.Whole(1)); const std::string C = R.Text(40), W = R.Text(1500); if (!K || !R.Done() || !Here) return; const int L = Table.Of(F.Id, *K); Site* const S = L < 0 ? nullptr : Here->Find(*K, L); if (!S || size_t(Nr) >= S->Is.Spots.size()) { Post(Says::Back, F.Id, [&](Packer& P) { P.Text(C, 40); }); return; } const Drive D{C, W, S->SpotPlace(Nr), S->SpotYaw(Nr), F.Id}; Driving(C, F.Id); if (OnDrive) OnDrive(D); return; }
		case Says::No: if (Tip) Tip("Not now"); return;
		case Says::Back: { const std::string C = R.Text(40); if (const auto I = Lent.find(C); R.Done() && I != Lent.end() && I->second == F.Id) { Lent.erase(I); Bind(); } return; }
		case Says::Hello: return;
		}
	}
}
