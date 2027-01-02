// The player's own custom shop in the game: who comes in, the customer's car on the bench and on its test drive, and the money. What they want and pay is in Customs/, the page in UI/ShopView, the building and who stands in it in Homes/ and Game/RideHomes.
#include "Game/RideCar.h"
#include "Game/RideParty.h"
#include "Sound/RideSound.h"

using namespace Ride::Customs;
static uint32 Any() { return uint32(FMath::Rand()) * 2654435761u ^ uint32(FPlatformTime::Cycles()); }

void ARideCar::OpenShop()
{
	Counter->Is.Read(Screen.Kept.Trade); Ride::ShopView& V = Screen.Menu.Counter; V.Shop = &Counter->Is; V.Changed = [this] { Traded(); }; V.Work = [this] { return LiftUp(); };
	V.Purse = [this] { const auto& P = Foot.Store.Habits.Has; return P.Cash + P.Bank; }; V.Earns = [this](double Sum) { auto& P = Foot.Store.Habits.Has; if (Sum < 0) { const double Own_ = FMath::Min(P.Cash, -Sum); P.Bank = FMath::Max(P.Bank + Sum + Own_, 0.); Foot.Store.Earn(-Own_); } else Foot.Store.Earn(Sum); };
	if (Ride::Homes::Neighbors* const N = Foot.Homes.Rules()) N->OnDesk = [this](int Nr) { if (!Screen.Busy()) Screen.Menu.Visit(Nr); };
}

// On which of the places before the shop somebody has parked already.
uint32 ARideCar::Parked_() const
{
	std::vector<Ride::Vec> Cars; if (Physics) Cars.push_back(Physics->Pos); if (URideParty* const U = Room_()) if (const Ride::Party* const R = U->Room()) for (const auto& F : R->All()) if (F->Visible()) Cars.push_back(F->Car->Pos); return Foot.Homes.Taken(Cars);
}

// Something has been agreed, built or paid: the building, the plates and what is kept follow at once.
void ARideCar::Traded()
{
	Counter->Is.Keep(Screen.Kept.Houses, Any(), Parked_()); const bool bFrames = Framed(Screen.Kept, Screen.Lends() ? Screen.LentNr() : -1); if (bFrames && Physics && !bComing) Wear(); WornAt = -9; Screen.Kept.Trade = Counter->Is.Text(); Counter->Waited = 0; Screen.Save();
}

// What the player has changed on the customer's car is an idea until it is paid for. What costs nothing is simply done.
void ARideCar::Tried()
{
	Customs_& C = Counter->Is; if (!C.bBusy || !Screen.Lends() || Screen.LentNr() != C.Work.Car) return; const Piece P = PieceOf(Screen.Kept, C.Work.Car); if (P == C.Shown()) return; double None = 0; if (P == C.Work) C.Idea.reset(); else if (C.Costs(P) > 0 || !C.Build(P, None)) C.Idea = P; WornAt = -9;
}

// To the customer's car, with the pages that change a car. Says what is in the way.
std::string ARideCar::LiftUp()
{
	Customs_& C = Counter->Is; if (!C.bBusy) return "There is no car to work on"; if (Counter->bDrives) return "Park their car on a free place in the shop first"; if (Screen.Lends()) return "Give back the car you have borrowed first"; if (bComing) return "One moment";
	C.Keep(Screen.Kept.Houses, Any()); bool bHigh = false; if (!Foot.Homes.Lift(C.JobCar(), bHigh)) return "Their car is not in the shop"; const int32 Mine_ = Screen.Kept.Car; Screen.Lift(C.Work.Car, ""); PutOn(Screen.Kept, C.Shown()); Screen.Kept.Car = Mine_;
	Counter->bWorks = true; bWorks = false; WornAt = -9; Screen.Menu.Counter.bBench = true; Screen.Menu.Work(C.Work.Car, bHigh); return {};
}

void ARideCar::TestDrive(const Ride::Homes::Neighbors::Drive& D)
{
	FCounter& S = *Counter; if (!S.Is.bBusy || S.bWorks) return; if (!S.bDrives) { S.Mine = Screen.Real(); if (Screen.Menu.IsShut(S.Mine)) S.Mine = 4; S.Left = {Physics->Pos.X, Physics->Pos.Z, FMath::Atan2(-Physics->Fwd.X, -Physics->Fwd.Z)}; } // where their own car waits meanwhile
	const int32 Nr = S.Is.Work.Car; S.Job = S.Is.JobCar(); S.Swaps = -1; bBorrows = true; Screen.Borrow(Nr, ""); PutOn(Screen.Kept, S.Is.Shown()); Enter(Nr); bBorrows = false; S.bDrives = true; Physics->PutAt({D.At.X, D.At.Z, D.Yaw + Ride::Pi}); bFreshView = true; Racing.Tip = "Their car. What you break, you repair"; Screen.Save();
}

// Out of the customer's car: on a free place in the shop it stays there, anywhere else it waits for the player.
bool ARideCar::Returns()
{
	FCounter& S = *Counter; Ride::Homes::Neighbors* const N = Foot.Homes.Rules(); if (!N || !S.Is.bBusy || !Foot.Homes.AtShop(Physics->Pos)) return false; Tried(); if (!N->Park(S.Job, Physics->Pos)) { Racing.Tip = "Park it on a free place inside to work on it"; return false; }
	S.Swaps = 0; Racing.Tip = S.Is.Hurt > 0 ? "Back in the shop, with some damage" : "Back in the shop"; return true;
}

void ARideCar::Customers(float Seconds)
{
	FCounter& S = *Counter; Customs_& C = S.Is; Ride::Homes::Neighbors* const N = Foot.Homes.Rules(); Screen.Menu.Counter.bHere = Foot.OnFoot() && Foot.Homes.AtShop(Foot.Feet());
	if (S.bWorks && !Screen.Menu.Works()) { Tried(); S.bWorks = Screen.Menu.Counter.bBench = false; if (!S.bDrives) Screen.GiveBack(); Traded(); if (!Screen.Busy() && Foot.OnFoot()) Screen.Menu.Visit(0); } // done choosing: what it costs, at the desk
	if (S.bDrives && !Screen.Lends()) { S.bDrives = false; S.Swaps = -1; WornAt = -9; } // another car was chosen on the way: theirs is back in the shop
	if (S.bDrives && !C.bBusy) { if (Foot.OnFoot()) S.Swaps = FMath::Max(S.Swaps, 0.); else { S.bDrives = false; Screen.Kept.Car = S.Mine; Enter(S.Mine); Screen.Save(); } } // handed over, or given up at the wheel
	if (S.bDrives && S.Swaps >= 0)
	{
		if (!Foot.OnFoot()) { S.Swaps = -1; if (N) N->Driving(S.Job, 0); } // straight back in
		else if (Foot.Strolls())
		{
			// First their car is put up in the shop where it stands, then the player's own takes its leave from there: nothing blinks.
			if (S.Swaps == 0) { if (N) N->Driving("", 0); WornAt = -9; Ride::Choices Own_ = Screen.Mine(); Own_.Car = S.Mine; S.Id = UTF8_TO_TCHAR(Ride::CarCards()[size_t(S.Mine)].Id.c_str()); S.Folder = FolderOf(Own_, S.Id); }
			S.Swaps += double(Seconds); if ((Fetch.Ready(S.Folder, S.Id) && (!C.bBusy || Foot.Homes.Shows(S.Job))) || S.Swaps > 4) { S.Swaps = -1; S.bDrives = false; S.bStays = true; Screen.Kept.Car = S.Mine; Enter(S.Mine); S.bStays = false; Fetch.Drop(); Physics->PutAt(S.Left); Physics->Stop(); Screen.Save(); }
		}
	}
	S.Next += double(Seconds); if (S.Next < 1) return; const double Past = S.Next; S.Next = 0; if (S.bDrives) Tried(); const bool bWas = C.bOpen; const size_t Were = C.Asks.size(); C.Tick(Screen.Busy() ? 0 : Past, Any());
	const bool bNew = C.Keep(Screen.Kept.Houses, Any(), Parked_()); if (!C.bOpen) return; if (Framed(Screen.Kept, Screen.Lends() ? Screen.LentNr() : -1) && Physics && !bComing) Wear(); if (!bWas) Racing.Tip = "Your shop is open. The first customer is at the desk"; else if (C.Asks.size() > Were) Racing.Tip = "Somebody is waiting at your shop";
	if (bNew || ++S.Waited >= 10) { S.Waited = 0; Screen.Kept.Trade = C.Text(); if (bNew) { WornAt = -9; Screen.Save(); } }
}
