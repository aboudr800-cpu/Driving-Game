#include "Race/DragStrip.h"
#include <algorithm>
#include <cmath>

namespace Ride
{
	static constexpr double PreStage = -7 * .0254, Rollout = .295; // the first beam is seven inches before the second; a tire covers the second for about a foot
	double FrontOf(const CarPhysics& C, const Place& L) { const Vec D = C.Pos - Vec{L.X, 0, L.Z}; return D.X * -std::sin(L.Yaw) + D.Z * -std::cos(L.Yaw) + (Vec{-std::sin(L.Yaw), 0, -std::cos(L.Yaw)}.Dot(C.Fwd)) * C.S.Wheelbase * (1 - C.S.FrontWeight); }
	double AsideOf(const CarPhysics& C, const Place& L) { return (C.Pos.X - L.X) * std::cos(L.Yaw) - (C.Pos.Z - L.Z) * std::sin(L.Yaw); }

	std::array<bool, 3> DragRace::Ambers() const { if (Is != Phase::Tree) return {}; if (bPro) { const bool bOn = Since >= -.4 && Since < 0; return {bOn, bOn, bOn}; } return {Since >= -1.5 && Since < -1, Since >= -1 && Since < -.5, Since >= -.5 && Since < 0}; }
	void DragRace::Clock(Lane& L, double Dt)
	{
		TimeSlip& S = L.Slip; if (L.bFar || !L.bIn || S.bDone || S.bOut) return; const double End = bEighth ? EighthMile : QuarterMile, Step_ = L.Front - L.WasFront;
		const auto At = [&](double Metres) { return Step_ > 1e-9 ? Since - Dt * Clamp((L.Front - Metres) / Step_, 0, 1) : Since; }; // between two steps
		if (L.Left < -90 && L.Front > Rollout) { L.Left = At(Rollout); S.Reaction = L.Left; if (S.Reaction < 0) S.bRed = true; } if (L.Left < -90) { if (Is == Phase::Racing && Since > 12) S.bOut = true; return; }
		const auto Mark = [&](double Feet, double& Into) { const double M = Rollout + Feet * Feet_; if (!Into && L.Front >= M) { Into = At(M) - L.Left; return true; } return false; }; Mark(60, S.Sixty); Mark(330, S.At330); if (Mark(660, S.Eighth)) S.EighthMph = L.Speed * 2.23694; Mark(1000, S.At1000);
		if (L.Front >= Rollout + End) { S.Time = bEighth ? S.Eighth : At(Rollout + End) - L.Left; S.Mph = L.Speed * 2.23694; S.bDone = true; } L.Slow = L.Speed < 2 ? L.Slow + Dt : 0; if (L.Slow > 6 || Since > 60) S.bOut = true;
	}
	void DragRace::Judge()
	{
		if (Won >= 0 || Is != Phase::Racing) return; const Lane &A = Lanes[0], &B = Lanes[1]; const auto Ready = [](const Lane& L) { return !L.bIn || L.Slip.bDone || L.Slip.bOut; }; if (!Ready(A) || !Ready(B)) return; Is = Phase::Over;
		const auto Total = [](const Lane& L) { return !L.bIn || L.Slip.bOut ? 1e6 : L.Slip.Reaction + L.Slip.Time; }; const double Ta = Total(A), Tb = Total(B); if (Ta >= 1e6 && Tb >= 1e6) return;
		const bool bA = A.Slip.bRed && A.bIn, bB = B.Slip.bRed && B.bIn; Won = bA != bB ? (bA ? (B.bIn && Tb < 1e6 ? 1 : 0) : (Ta < 1e6 ? 0 : 1)) : bA && bB ? (A.Slip.Reaction > B.Slip.Reaction ? 0 : 1) : Ta <= Tb ? 0 : 1; By = std::min(Ta, Tb) < 1e6 && std::max(Ta, Tb) < 1e6 ? std::abs(Ta - Tb) : 0; // the first red light loses; if both were too early, the worse one
	}
	void DragRace::Step(double Dt, double F0, double V0, double F1, double V1)
	{
		const double F[] = {F0, F1}, V[] = {V0, V1}; for (size_t K = 0; K < 2; K++) { Lane& L = Lanes[K]; L.WasFront = L.Front; L.Front = F[K]; L.Speed = V[K]; if (Is == Phase::Staging) L.Left = -99; L.bPre = L.Front > PreStage && L.Front < PreStage + Rollout; L.bStaged = L.Front > 0 && L.Front < Rollout; }
		if (Is == Phase::Staging)
		{
			bool bAll = true; for (Lane& L : Lanes) if (L.bIn) { L.StagedFor = L.bStaged && L.Speed < .35 ? L.StagedFor + Dt : 0; bAll &= L.StagedFor > .5; } Wait = bAll ? Wait + Dt : 0; Since = 0; bReady = Wait > Hold; if (bReady && !bAsk) { Is = Phase::Tree; Since = bPro ? -.4 : -1.5; } return;
		}
		if (Is == Phase::Over) return; Since += Dt; for (Lane& L : Lanes) Clock(L, Dt); if (Is == Phase::Tree && Since >= 0) Is = Phase::Racing; Judge();
	}

	Input DragDriver::Drive(double Dt, const CarPhysics& C, const Place& Line, const DragRace& R, int Nr)
	{
		using P = DragRace::Phase; Time += Dt; Input In; const double Front = FrontOf(C, Line), Aside = AsideOf(C, Line), V = C.Vel.Length(); const Vec Way{-std::sin(Line.Yaw), 0, -std::cos(Line.Yaw)}, Right{std::cos(Line.Yaw), 0, -std::sin(Line.Yaw)}; const double Off = C.Fwd.Dot(Right), Slide = C.Vel.Dot(Right); // straight down the middle, with a hand that is not in a hurry
		Steer += (Clamp(-(Aside * .05 + Slide * .06 + Off * 2.2 + C.Ang.Y * -.12), -.5, .5) - Steer) * std::min(1., Dt * 9); In.Steer = Steer; (void)Way;
		if (R.Is == P::Staging)
		{
			if (Front > Rollout * .9) bBack = true; if (bBack) { if (Front < -1.2) { if (V < .3) bBack = false; else In.Throttle = .3; return In; } In.Brake = V < 1.4 || C.Speed() > 0 ? .35 : 0; return In; } // too far: back out, and in again
			if (C.S.Strip.Warm > 0 && !bBurnt) { if (Front < -17) { In.Throttle = V < std::min(8., 1 + (-17 - Front) * .5) ? .25 : 0; return In; } if (V > .5 && Burnt == 0) { In.Brake = .6; return In; } Burnt += Dt; In.Throttle = In.Brake = 1; In.Steer = 0; bBurnt = C.TireHeat > 88 || Burnt > 7 || Front > -4; return In; }
			const double To = .06 + .12 * (1 - Skill), Left = To - Front; if (Left > 0) { const double Fast = std::min(5., .25 + Left * .55); In.Throttle = V < Fast ? .12 + .10 * std::min(1., Left) : 0; In.Brake = V > Fast * 1.25 ? .35 : 0; if (Left < .12 && V > .5) { In.Throttle = 0; In.Brake = .5; } return In; }
			In.bHandbrake = true; In.Steer = 0; if (V < .1 && C.S.Strip.Stall > 0 && R.Lanes[size_t(Nr)].StagedFor > .4) In.Throttle = 1; return In;
		}
		if (R.Is == P::Over || (bGone && R.Lanes[size_t(Nr)].Slip.bDone)) { In.bHandbrake = V < 3; In.Brake = V < 3 ? 0 : .45; if (V < 3) In.Steer = 0; return In; } /* once it stands, the brake pedal would mean back up */ if (Goes) Reacts = *Goes; else if (Reacts < 0) Reacts = std::max(-.06 * (1 - Skill), .03 + (1 - Skill) * .28 * Any() + .05 * Any() - .05 * Skill); if (!bGone && R.Since < Reacts) { In.bHandbrake = true; In.Throttle = C.S.Strip.Stall > 0 ? 1 : 0; In.Steer = 0; return In; }
		bGone = true; In.Throttle = 1; return In;
	}

	struct Prepared : Ground { double Glue = 1; Surface Sample(double, double, double) const override { return {0, true}; } Vec Normal(double, double, double) const override { return {0, 1, 0}; } double Sticky(double, double) const override { return Glue; } bool Clear(const RoadSpot&, double, double) const override { return true; } };
	TimeSlip Practise(const CarSpec& S, double Skill, double Sticky)
	{
		Prepared G; G.Glue = Sticky; CarPhysics C(S, G); C.PutAt({0, 22, 0}); DragRace R(true, false, true); DragDriver D(Skill); const Place Line; for (int K = 0; K < 240 * 90 && R.Is != DragRace::Phase::Over; K++) { C.Step(D.Drive(StepTime, C, Line, R, 0)); R.Step(StepTime, FrontOf(C, Line), C.Vel.Length()); } return R.Lanes[0].Slip;
	}

	CarSpec Rival::Spec() const { const CarSpec& Came = *FindCar(Car); CarSpec Q = Bay::Fitted(Came, Engine).Fitted({}); Bay::Finish(Q, Came, Engine); return Q; }
	Rival Challenger(uint32_t Seed, double Near)
	{
		uint32_t Dice = Seed * 0x9E3779B9u; for (int K = 0; K < 3; K++) { Dice ^= Dice >> 16; Dice *= 0x45d9f3bu; } Dice ^= Dice >> 16; const auto Any = [&Dice] { Dice = Dice * 1664525u + 1013904223u; return (Dice >> 7) / 33554432.; }; const auto Pick = [&](int N) { return std::min(N - 1, int(Any() * N)); };
		static const char* const Names[] = {"Dre", "Marisol", "Big Lou", "Tasha", "Kenji", "Bubba", "Vic", "Priya", "Rook", "Ozzy", "Lena", "Hollis", "Mags", "Tito", "Sable", "Earl", "Nadia", "Cruz", "Wick", "June"}; static const char* const Talk[] = {"Says it's stock.", "Trailer has out-of-state plates.", "Nobody has seen the engine bay.", "Sounds angry at idle.", "Won the last three.", "Bought it last week.", "Loud, and looks slow.", "Doesn't talk much.", "Asked who is fast around here.", "Still has the baby seat in it."};
		Rival Best; double Least = 1e9; const int Tries = Near > 0 ? 9 : 1; for (int T = 0; T < Tries; T++)
		{
			using Bay::Slot; Rival R; R.Seed = Seed; R.Name = Names[Pick(int(std::size(Names)))]; R.Says = Talk[Pick(int(std::size(Talk)))]; const CarSpec& S = Cars()[size_t(Pick(int(CarsForAll())))]; R.Car = S.Id; R.Paint = Pick(1000); R.Skill = .25 + .7 * Any(); const double Depth = Near > 0 ? Clamp((12.5 - Near) / 5.5 + (Any() - .5) * .5, 0, 1) : std::pow(Any(), 1.3); // how far they went
			for (size_t K = 0; K <= size_t(Slot::Weight); K++) { const int N = Bay::Steps(Slot(K)); R.Engine.Parts[K] = uint8_t(std::clamp(int(Depth * N + (Any() - .5) * 1.1), 0, N - 1)); } R.Engine.Parts[size_t(Slot::Nitrous)] = uint8_t(Any() < .3 ? 1 + Pick(3) : 0); if (R.Engine.Parts[size_t(Slot::Charger)] > 4) R.Engine.Parts[size_t(Slot::Charger)] = uint8_t(4 + Pick(3)); if (R.Engine.Parts[size_t(Slot::Charger)] >= 3) for (const Slot K : {Slot::Pump, Slot::Block, Slot::Fuel}) R.Engine.Parts[size_t(K)] = std::max<uint8_t>(R.Engine.Parts[size_t(K)], 2); if (Depth > .35 && Any() < .15) R.Engine.Parts[size_t(Slot::Swap)] = uint8_t(1 + Pick(int(Bay::PartsFor(Slot::Swap).size()) - 1)); if (Depth > .7) R.Engine.Parts[size_t(Slot::Diff)] = 3;
			if (!R.Engine.Plain()) { R.Engine.bMapped = true; R.Engine.Is = Bay::ShopMap(S, R.Engine); const double Knows = R.Skill * (.6 + .4 * Any()); for (int K = 0; K < int(Knows * 26); K++) { Bay::Map Was = R.Engine.Is; const Bay::Sheet_ A = Bay::Dyno(S, R.Engine); if (K % 3 == 2) R.Engine.Is.Boost += R.Engine.Is.Boost > 0 ? .12 : 0; else for (double& V : R.Engine.Is.Spark) V += .5; const Bay::Sheet_ Z = Bay::Dyno(S, R.Engine); if (Z.Hp < A.Hp || Z.Knock > .4 || Z.Load > 1 || Z.Fuel > 1) R.Engine.Is = Was; } } // they tuned it as well as they know how
			const TimeSlip Q = Practise(R.Spec(), 1); R.Runs = Q.bDone ? Q.Time : 20; if (const double Off = Near > 0 ? std::abs(R.Runs - Near) : 0; Off < Least) { Least = Off; Best = R; } if (Least < .25) break;
		}
		Best.Purse = std::floor((400 + 9000 * std::pow(Clamp((13.5 - Best.Runs) / 7, 0, 1.2), 2.2)) / 50) * 50; return Best;
	}
}
