#include "Net/Service.h"
#include <algorithm>
#include <cmath>

namespace Ride::Casino
{
	static double ServeEase(double T) { T = Clamp(T, 0, 1); return T * T * (3 - 2 * T); }
	static double ServeWay(const Crowd::Way& W, bool bEnd) { const Vec D = bEnd ? W.Of(W.Long) - W.Of(W.Long - .25) : W.Of(.25) - W.Of(0); return D.Length() > 1e-6 ? std::atan2(-D.X, -D.Z) : 0; }
	static double ServeTurn(double A, double B, double Q) { return A + std::remainder(B - A, 2 * Pi) * ServeEase(Q); }

	bool Service::Plan(const Visit& What)
	{
		V = What; const int W = Of->Waiter(); if (W < 0 || size_t(V.Table) >= In->Is.Tables.size() || V.Chair < 0 || V.Chair > 5) return false; const auto C = Felt::ChairAt(In->Is.Tables[size_t(V.Table)].Is, V.Chair); const Vec Seat = In->ToHouse(In->ToWorld(size_t(V.Table), C.At)); const double Yaw = In->YawOf(size_t(V.Table)) - In->Is.Yaw + C.Yaw; const Vec R{std::cos(Yaw), 0, -std::sin(Yaw)}, O{std::sin(Yaw), 0, std::cos(Yaw)};
		if (!Of->Spot(Seat + O * .62 + R * .34, Seat, 1.15, Spot)) return false; Turn = std::atan2(-(Seat.X - Spot.X), -(Seat.Z - Spot.Z)); const Guest G = Of->At(size_t(W), V.Begin); FromTurn = G.Yaw; Vec A = G.At; A.Y = 0; if (!Of->Find(A, Spot, To)) return false; Arrive = V.Begin + Crowd::Takes(To, Crowd::WaiterPace); After(); return true;
	}
	void Service::After()
	{
		Leaves = V.Answer ? std::max(V.AnswerAt, Arrive + .3) + .9 : Arrive + Patience; Gives = 1e18; Goes = Leaves; End = Back = Joined = 1e18; Stage = V.Answer ? V.Answer < No ? 1 : 3 : 0; if (!Stage) return; // where he goes then is settled once it has been said
		if (Stage == 1) { Goes = 1e18; Bar = Of->Bar(BarTurn); Of->Find(Spot, Bar, Away); AtBar = Leaves + Crowd::Takes(Away, Crowd::WaiterPace); OffBar = AtBar + 5; Stage = 2; }
	}
	// Finding a way takes a few thousandths of a second: one of them with each picture, long before he sets out on it.
	void Service::Further()
	{
		if (Stage == 2) { Of->Find(Bar, Spot, Again_); Back = OffBar + Crowd::Takes(Again_, Crowd::WaiterPace); Gives = Back + 1.7; Goes = Back + 3.6; Stage = 3; return; }
		if (Stage != 3) return; Stage = 4; End = Of->Joins(size_t(Of->Waiter()), Spot, Goes, Home, EndTurn); Joined = Goes + Crowd::Takes(Home, Crowd::WaiterPace);
	}
	void Service::Me(uint64_t Id, int Table, int Chair, bool bWants)
	{
		if (Table != Table_) { Next = Table >= 0 ? Last + First : 1e18; bCalled = false; if (Comes() && !V.Answer && Table_ >= 0) Say(No, Last); } Id_ = Id; Table_ = Table; Chair_ = Chair; bWants_ = bWants;
	}
	void Service::Say(int Answer, double Now) { if (!Comes() || V.Answer) return; V.Answer = Answer; V.AnswerAt = Now; After(); if (Tell) Tell(V); Told = Now; }
	void Service::Heard(uint64_t From, Visit What, double Now)
	{
		if (What.Who != From || What.Who == Id_ || !std::isfinite(What.Begin) || !std::isfinite(What.AnswerAt) || std::abs(What.Begin - Now) > 180 || What.Answer < 0 || What.Answer > No || (What.Answer && (What.AnswerAt < What.Begin || What.AnswerAt > Now + 5))) return;
		if (bHas && V.Who != What.Who && (V.Begin < What.Begin || (V.Begin == What.Begin && V.Who < What.Who))) return; if (bHas && V.Who == What.Who && V.Begin == What.Begin && V.Answer == What.Answer) return; if (Comes()) { Next = Now + 6; } // who asked first is served first
		bHas = Plan(What);
	}
	void Service::Step(double Now, double)
	{
		const double Was = Last; Last = Now; const auto Past = [&](double T) { return Was < T && Now >= T; };
		if (bHas)
		{
			Further();
			const bool bMine = Comes(); if (Past(Arrive)) Out.push_back({Is::Asks, bMine, 0}); if (!V.Answer && Now >= Arrive + Patience) { V.Answer = No; V.AnswerAt = Arrive + Patience; After(); } // nobody answered: everybody knows when he gives up
			if (V.Answer && Past(Leaves - .9 + .05)) Out.push_back({V.Answer == No ? Is::NoOne : Is::Goes, bMine, V.Answer}); if (V.Answer && V.Answer < No) { if (Past(Back)) Out.push_back({Is::Here, bMine, V.Answer}); if (Past(Gives)) Out.push_back({Is::Gives, bMine && Table_ == V.Table && Chair_ == V.Chair, V.Answer}); }
			if (bMine && Now - Told > 5) { Told = Now; if (Tell) Tell(V); } if (Now < End) return; if (bMine) Next = Now + (V.Answer == No ? Again : 30); bHas = false;
		}
		const int W = Of->Waiter(); if (Table_ < 0 || W < 0 || !(bCalled || (bWants_ && Now > Next))) return; const Guest G = Of->At(size_t(W), Now); if (G.Speed > .05) return; Visit A; A.Who = Id_; A.Table = Table_; A.Chair = Chair_; A.Begin = Now; bCalled = false; Next = Now + Again; if (Plan(A)) { bHas = true; Told = Now; if (Tell) Tell(V); }
	}
	Service::Now_ Service::At(double Now) const
	{
		Now_ N; if (!bHas) return N; N.bOn = true; Guest& G = N.G; G.Is = Doing_::Tray; G.bWaiter = true; const double P = Crowd::WaiterPace; const auto Walk = [&](const Crowd::Way& W, double U, double Was_) { Crowd::Walks(G, W, P, U); if (U < 1.5) { const double First_ = ServeWay(W, false); G.Yaw = U < .9 ? ServeTurn(Was_, First_, U / .9) : ServeTurn(First_, G.Yaw, (U - .9) / .6); } };
		const auto Stand = [&](const Vec& Where, double Came, double Here, double For) { G.At = Where; G.For = For; G.Yaw = ServeTurn(Came, Here, For / .8); };
		if (Now < Arrive) Walk(To, Now - V.Begin, FromTurn); else if (Now < Leaves) Stand(Spot, ServeWay(To, true), Turn, Now - Arrive);
		else if (V.Answer && V.Answer < No && Now < Goes) { if (Now < AtBar) Walk(Away, Now - Leaves, Turn); else if (Now < OffBar) Stand(Bar, ServeWay(Away, true), BarTurn, Now - AtBar); else if (Now < Back) Walk(Again_, Now - OffBar, BarTurn); else Stand(Spot, ServeWay(Again_, true), Turn, Now - Back); if (Now > OffBar - 1.5 && Now < Gives) N.Carries = V.Answer; if (Now > Back) { N.Reach = ServeEase((Now - Back - .5) / 1.0) * (1 - ServeEase((Now - Gives - .35) / .9)); N.bHands = Now > Back + .5 && Now < Gives; } }
		else if (Now < Joined) Walk(Home, Now - Goes, Turn); else Stand(Home.Of(Home.Long), ServeWay(Home, true), EndTurn, Now - Joined);
		G.At.Y = In->FloorAt(G.At.X, G.At.Z); return N;
	}
}
