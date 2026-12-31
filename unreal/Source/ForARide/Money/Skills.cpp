#include "Money/Skills.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace Ride
{
	std::string Dollars(double D) { char T[40]; std::snprintf(T, sizeof T, "%.0f", std::floor(std::abs(D) + 1e-6)); std::string S = T; for (int K = int(S.size()) - 3; K > 0; K -= 3) S.insert(size_t(K), ","); return (D <= -1 ? "-$" : "$") + S; }

	void Skills::Add(const std::string& What, double Worth, double Up)
	{
		Pot += Worth; Times = std::min(Is.Most, Times + Up); Still = 0; if (!Lines.empty() && Lines[0].What == What && Lines[0].Age < .6) { Lines[0].Worth += Worth; Lines[0].Age = 0; return; } Lines.insert(Lines.begin(), {What, Worth, 0}); if (Lines.size() > 4) Lines.pop_back();
	}
	void Skills::Pay(double Sum, const std::string& For) { Sum = std::floor(Sum); if (Sum < 1) return; Won += Sum; Paid = Sum; PaidAge = 0; PaidFor = For; }
	void Skills::Stop(bool bKeep)
	{
		if (bDrifts && bKeep && DriftFor > .8 && DriftWorth >= 1) Add(DriftFor > 6 ? "Huge drift" : DriftFor > 3 ? "Long drift" : "Drift", DriftWorth, std::min(.5, DriftFor * .08)); bDrifts = false; DriftWorth = DriftFor = Slack = 0;
	}

	// Somebody one has just passed: how much room there was between the two sides while they were next to each other.
	void Skills::Near(const CarPhysics& C, const Traffic& Road)
	{
		const double Speed = C.Vel.Length(); const Vec Fwd = Vec{C.Fwd.X, 0, C.Fwd.Z}.Unit(), Right{-Fwd.Z, 0, Fwd.X};
		for (const auto& P : Road.List)
		{
			const Driver& D = *P; const double X = D.X - C.Pos.X, Z = D.Z - C.Pos.Z, Ahead = X * Fwd.X + Z * Fwd.Z; const TrafficKind& K = Traffic::All()[size_t(D.Kind)]; const double Long = (K.Length + C.S.Length) / 2;
			if (std::abs(Ahead) > Long + 25 || D.Off || std::abs(D.Y - C.Pos.Y) > 4) { Passing.erase(D.Id); continue; } const double Side = std::abs(X * Right.X + Z * Right.Z);
			if (std::abs(Ahead) < Long)
			{
				const Vec Way{-std::sin(D.Yaw), 0, -std::cos(D.Yaw)}; Pass& Q = Passing[D.Id]; if (Q.Gap > 1e8) { Q.bFrom = Ahead > 0; Q.bToward = Way.Dot(Fwd) < -.5; Q.Quick = Speed - Way.Dot(Fwd) * D.V; } Q.Gap = std::min(Q.Gap, Side - (K.Width + C.S.Width) / 2);
			}
			else if (Ahead < 0) if (const auto I = Passing.find(D.Id); I != Passing.end())
			{
				const Pass Q = I->second; Passing.erase(I); double& Last = Known.try_emplace(D.Id, -1e9).first->second; if (!Q.bFrom || Q.Gap > Is.Close || Q.Quick < 7 || Speed < 18 || Time - Last < 20) continue; // the same car does not pay twice
				Last = Time; const double Tight = Clamp(1 - Q.Gap / Is.Close, 0, 1), Worth = Is.Miss * (1 + Tight / 2) * (Q.bToward ? Is.Oncoming : 1); Add(Q.bToward ? "Oncoming near miss" : Tight > .7 ? "Paint swap close" : "Near miss", Worth, Q.bToward ? .2 : .1);
			}
		}
		if (Known.size() > 600) std::erase_if(Known, [this](const auto& O) { return Time - O.second > 20; });
	}

	void Skills::Step(double Dt, const CarPhysics& C, const Traffic* Road, bool bMine, bool bChase)
	{
		Time += Dt; PaidAge += Dt; LostAge += Dt; for (Skill_& L : Lines) L.Age += Dt; while (!Lines.empty() && Lines.back().Age > 4) Lines.pop_back();
		if (bWas && (C.Pos - Was).Length() > 5 + C.Vel.Length() * Dt * 3) Drop(); Was = C.Pos; bWas = true;
		if (C.Hit > (bChase ? Is.Chased : Is.Bang)) { const double Had = Pot * Times + (bDrifts && DriftFor > .8 ? DriftWorth : 0); if (Had >= 1) { Lost = Had; LostAge = 0; PaidAge = 99; } const double Safe = Cruise; Drop(); Cruise = Safe; Lines.clear(); return; } // the money for speed is not at stake
		if (bMine)
		{
			const double Speed = C.Vel.Length(), Ahead = C.Vel.Dot(C.Fwd), Aside = C.Vel.Dot(C.Right); if (Road && Speed > 8) Near(C, *Road); else Passing.clear(); int Paved = 0; for (const WheelState& W : C.Wheels) Paved += W.bGrounded && W.bPaved;
			// Speed on a road: a little, all the time.
			if (Speed > Is.From && Paved > 1 && Ahead > 0) { Cruise += Is.Fast * std::min(3., 1 + (Speed - Is.From) / Is.From) * Dt; if (Cruise >= 100 && Pot < 1) { Pay(Cruise, "Fast driving"); Cruise = 0; } }
			// Sideways. Circles on one spot are worth less and less, until one drifts somewhere else.
			Angle = Speed > 9 ? std::atan2(std::abs(Aside), Ahead) * 180 / Pi : 0; const bool bSide = Speed > 9 && Angle > 12 && Angle < 80 && C.GroundedWheels > 2; if (!bSpot || (C.Pos - Spot).Length() > 80) { bSpot = true; Spot = C.Pos; Worn = 0; }
			if (bSide) { Slack = 0; bDrifts = true; DriftFor += Dt; Worn += Dt; DriftWorth += Is.Drift * Clamp(Angle / 30, .4, 1.6) * Clamp(Speed / 25, .4, 2) * Clamp(1 - (Worn - 10) / 10, 0, 1) * Dt; if (DriftFor > .8) Still = 0; } else if (bDrifts && (Slack += Dt) > .45) Stop(true);
			// Through the air. It counts when the wheels are down again, and the car is on them.
			if (!C.GroundedWheels && Speed > 14) Aloft += Dt; else { if (Aloft > .45 && C.Up.Y > .6 && C.GroundedWheels) Add(Aloft > 1.2 ? "Huge jump" : "Jump", Is.Air * std::min(Aloft, 4.), .3); if (C.GroundedWheels || Speed <= 14) Aloft = 0; }
		}
		else { Stop(true); Passing.clear(); Aloft = 0; }
		if (Pot > 0 && (Still += Dt) >= Is.Calm) { Pay(Pot * Times + Cruise, Times > 3 ? "Driven like a legend" : Times > 1.8 ? "Great driving" : "Nice driving"); Pot = Cruise = 0; Times = 1; Still = 0; }
	}

	double Skills::Escaped(const std::string& Level, double Seconds) { const double Sum = std::floor(Is.Away[Level == "easy" ? 0 : Level == "hard" ? 2 : 1] * Clamp(Seconds / Is.Full, .2, 1) / 10) * 10; Pay(Sum, "Got away"); return Sum; }
	double Skills::Arrested(double& Cash) { Drop(); Lines.clear(); const double Fine = std::min(Cash, Is.Fine), Took = std::floor(Fine + (Cash - Fine) * Is.Share); Cash = std::max(0., Cash - Took); if (Took >= 1) { Lost = Took; LostAge = 0; PaidAge = 99; } return Took; }
}
