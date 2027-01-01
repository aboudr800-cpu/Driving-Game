#include "Race/Laps.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <sstream>
#include "Net/Wire.h"

namespace Ride
{
	std::string LapText(double T) { char B[32]; const int Ms = int(std::lround(std::max(0., T) * 1000)); if (Ms >= 60000) std::snprintf(B, sizeof B, "%d:%02d.%03d", Ms / 60000, Ms / 1000 % 60, Ms % 1000); else std::snprintf(B, sizeof B, "%d.%03d", Ms / 1000, Ms % 1000); return B; }
	std::string GapText(double T) { char B[32]; std::snprintf(B, sizeof B, "%s%.3f", T < 0 ? "\xE2\x80\x93" : "+", std::abs(T)); return B; }

	// ---- the board
	static bool Sane(Records::Of What, const Best& B)
	{
		const auto Text = [](const std::string& T) { return !T.empty() && T.size() < 80 && std::none_of(T.begin(), T.end(), [](char C) { return uint8_t(C) < 32; }); }; if (!Text(B.Who) || !Text(B.Car) || !std::isfinite(B.Time) || !(B.Mph >= 0 && B.Mph < 1000)) return false;
		for (const double P : B.Parts) if (!std::isfinite(P) || P < 0 || P > 3600) return false;
		return What == Records::Lap ? B.Time > 30 && B.Time < 3600 : What == Records::Quarter && B.Time > 3 && B.Time < 60;
	}
	const Best* Records::Mine(Of What, const std::string& Who, const std::string& Car) const { for (const Best& B : Lists[What]) if (B.Who == Who && B.Car == Car) return &B; return nullptr; }
	int Records::Add(Of What, const Best& B)
	{
		if (What >= Many || !Sane(What, B)) return 0; std::vector<Best>& L = Lists[What]; const auto Had = std::find_if(L.begin(), L.end(), [&](const Best& X) { return X.Who == B.Who && X.Car == B.Car; }); if (Had != L.end()) { if (Had->Time <= B.Time) return 0; L.erase(Had); }
		const auto At = std::upper_bound(L.begin(), L.end(), B, [](const Best& X, const Best& Y) { return X.Time < Y.Time; }); const int Place = int(At - L.begin()) + 1; if (Place > int(Most)) return 0; L.insert(At, B); if (L.size() > Most) L.pop_back(); Changes++; return Place;
	}
	static const char* const Names[] = {"lap", "quarter"};
	std::string Records::Text() const
	{
		std::string Out; char N[160]; for (size_t W = 0; W < Many; W++) for (const Best& B : Lists[W]) { std::snprintf(N, sizeof N, "\t%.4f\t%.2f\t%.4f\t%.4f\t%.4f\t%d\n", B.Time, B.Mph, B.Parts[0], B.Parts[1], B.Parts[2], B.Day); Out += std::string(Names[W]) + "\t" + B.Who + "\t" + B.Car + N; } return Out;
	}
	void Records::Read(const std::string& From)
	{
		std::istringstream In(From); std::string Row; while (std::getline(In, Row)) { std::vector<std::string> W; std::istringstream R(Row); for (std::string X; std::getline(R, X, '\t');) W.push_back(X); if (W.size() != 9) continue; const auto Num = [&](size_t K) { return std::strtod(W[K].c_str(), nullptr); }; for (size_t K = 0; K < Many; K++) if (W[0] == Names[K]) Add(Of(K), {W[1], W[2], Num(3), Num(4), {Num(5), Num(6), Num(7)}, int(Num(8))}); }
	}
	static void Put(Packer& P, Records::Of What, const Best& B) { P.Whole(What, 1); P.Text(B.Who, 79); P.Text(B.Car, 79); P.Exact(B.Time); P.Exact(B.Mph); for (const double X : B.Parts) P.Exact(X); P.Whole(uint64_t(std::max(0, B.Day)), 4); }
	std::vector<uint8_t> Records::Pack(Of What, const Best& B) { Packer P(Mail::Times); P.Whole(0, 1); P.Whole(1, 1); Put(P, What, B); return P.B; }
	std::vector<std::vector<uint8_t>> Records::Pack(bool bAsks) const
	{
		std::vector<std::vector<uint8_t>> Out; std::vector<std::pair<Of, const Best*>> All; for (size_t W = 0; W < Many; W++) for (const Best& B : Lists[W]) All.emplace_back(Of(W), &B); if (All.empty() && !bAsks) return Out;
		for (size_t K = 0; K == 0 || K < All.size(); K += 8) { const size_t N = std::min<size_t>(8, All.size() - K); Packer P(Mail::Times); P.Whole(bAsks && K == 0, 1); P.Whole(N, 1); for (size_t I = K; I < K + N; I++) Put(P, All[I].first, *All[I].second); Out.push_back(P.B); } return Out;
	}
	std::optional<Records::Heard> Records::Hear(std::span<const uint8_t> From)
	{
		Reader R(From); Heard Out; Out.bAsks = R.Whole(1) != 0; const size_t N = size_t(R.Whole(1)); std::vector<std::pair<Of, Best>> All; if (N > 16) return {};
		for (size_t K = 0; K < N && R.bGood; K++) { const uint64_t W = R.Whole(1); Best B; B.Who = R.Text(79); B.Car = R.Text(79); B.Time = R.Exact(); B.Mph = R.Exact(); for (double& X : B.Parts) X = R.Exact(); B.Day = int(R.Whole(4) & 0x7FFFFFFF); if (W < Many) All.emplace_back(Of(W), B); }
		if (!R.Done()) return {}; for (const auto& [W, B] : All) if (Add(W, B)) Out.New.emplace_back(W, B); return Out;
	}

	// ---- laps
	LapClock::LapClock(const RideMap& Map) : Road(Map)
	{
		const int Line = Map.LapLine(); if (Line < 0) return; for (const RoadLine& L : Map.Lines()) if (L.bLoop && Line >= L.From && Line < L.From + L.Count) { From = L.From; Count = L.Count; First = Line - L.From; }
		Run.resize(size_t(Count) + 1); for (int K = 0; K < Count; K++) { const auto At = [&](int I) -> const RoadPoint& { return Map.Points()[size_t(From + (I + First) % Count)]; }; const RoadPoint &A = At(K), &B = At(K + 1); Run[size_t(K) + 1] = Run[size_t(K)] + std::hypot(double(B.X) - A.X, double(B.Z) - A.Z); } if (Count) Long = Run.back();
	}
	std::optional<LapClock::Lap_> LapClock::Step(double Dt, const CarPhysics& C)
	{
		if (!Count) return {}; const double Half = Long / 2; const RoadSpot Spot = Road.Road(C.Pos.X, C.Pos.Z, C.Pos.Y); const int K = Spot.Index < From || Spot.Index >= From + Count ? -1 : (Spot.Index - From - First + Count) % Count;
		if (K < 0) { if (bLap && Is == Why::Fine && On) Is = Why::Pits; if (bLap) { Time += Dt; Away += Dt; if (Away > 20 && !bRace) bLap = false; } On = false; return {}; } // in the pit lane, or gone: a lap that was begun is lost
		const RoadPoint& P = Road.Points()[size_t(Spot.Index)]; double At = Run[size_t(K)] + (C.Pos.X - P.X) * P.Dx + (C.Pos.Z - P.Z) * P.Dz; const bool bWas = On; On = true; Away = 0; double Went = At - Was; Went -= std::floor(Went / Long + .5) * Long; const double Before = Was; Was = At;
		if (!bWas && !bLap) { Gone = -1e9; return {}; } if (std::abs(Went) > (bRace ? 600 : bWas ? 12 : 400)) { bLap = false; Gone = -1e9; return {}; } // put somewhere else by hand
		// Over the line: between two steps, by how far each side of it the car was.
		const double Off = Before - std::floor(Before / Long + .5) * Long, Now = Off + Went; const bool bOver = Off < 0 && Now >= 0 && Off > -Half / 2; const double Late = bOver && Went > 1e-9 ? Dt * Clamp(Now / Went, 0, 1) : 0; std::optional<Lap_> Out;
		if (bLap)
		{
			Gone += Went; Time += Dt; bool bAll = true; for (const WheelState& W : C.Wheels) bAll &= W.bGrounded && !W.bPaved; if (bAll && Is == Why::Fine) Is = Why::Off; // all four wheels beside the road
			while (Part < 2 && Gone >= Long * (Part + 1) / 3) { double Had = 0; for (int I = 0; I < Part; I++) Had += Parts[size_t(I)]; const double Over = Went > 1e-9 ? Dt * Clamp((Gone - Long * (Part + 1) / 3) / Went, 0, 1) : 0; Parts[size_t(Part)] = Time - Over - Had; Part++; }
			const size_t Mark = size_t(std::max(0., Gone) / Spacing); while (Trace.size() <= Mark && Trace.size() < 100000) Trace.push_back(float(Time)); if (Gone < -30 && !bRace) bLap = false; // turned round
			if (bLap && bOver && Gone > Half)
			{
				Lap_ L; L.Time = Time - Late; Parts[2] = L.Time - Parts[0] - Parts[1]; L.Parts = Parts; L.Is = Is; L.Mph = Long / L.Time * 2.23694; Laps++; Last = L; Out = L; if (L.Is == Why::Fine) { for (size_t I = 0; I < 3; I++) if (!BestParts[I] || Parts[I] < BestParts[I]) BestParts[I] = Parts[I]; if (!Fastest || L.Time < Fastest) { Fastest = L.Time; Ghost = Trace; } } bLap = false;
			}
		}
		if (bOver && !bLap) { bLap = true; Time = Late; Gone = Now; Part = 0; Parts = {}; Is = Why::Fine; Trace.clear(); }
		return Out;
	}
	std::optional<double> LapClock::Ahead() const { if (!bLap || Ghost.size() < 2 || Gone < Spacing) return {}; const double M = Gone / Spacing; const size_t K = size_t(M); if (K + 1 >= Ghost.size()) return {}; return Time - (double(Ghost[K]) + (double(Ghost[K + 1]) - double(Ghost[K])) * (M - double(K))); }

	// ---- the tree
	TreeLamp LampOf(int Nr) { static constexpr double High[] = {2.36, 2.36, 2.20, 2.20, 1.95, 1.72, 1.49, 1.26, 1.03}; const int K = Nr % 9; const double Side = Nr < 9 ? -.17 : .17; return {Side + (K < 4 ? K % 2 ? .045 : -.045 : 0), High[K], K < 4 ? .034 : .082}; }
	std::array<std::array<float, 3>, TreeLamps> TreeLit(const DragRace* Run, int Lane, bool bBoth)
	{
		std::array<std::array<float, 3>, TreeLamps> Out{}; if (!Run) return Out; const auto Ambers = Run->Ambers(); static constexpr std::array<float, 3> White{1, .95f, .82f}, Amber{1, .42f, .02f}, Green{.05f, 1, .25f}, Red{1, .02f, .01f};
		for (int K = 0; K < (bBoth ? 2 : 1); K++) { const size_t At = size_t((K ? 1 - Lane : Lane) * 9); const DragRace::Lane& L = Run->Lanes[size_t(K)]; if (L.bPre) Out[At] = Out[At + 1] = White; if (L.bStaged) Out[At + 2] = Out[At + 3] = White; for (size_t I = 0; I < 3; I++) if (Ambers[I]) Out[At + 4 + I] = Amber; if (L.Slip.bRed) Out[At + 8] = Red; else if (Run->Green() && Run->Since < 8) Out[At + 7] = Green; } return Out;
	}

	// On the big map the board of the fastest belongs to the strip and the circuit, not to every place where one stops.
	static bool AtPark(const RideMap& Road, const CarPhysics& C)
	{
		if (!Road.Mixed()) return true; if (!Road.DragLine()) return false; if (const double F = FrontOf(C, *Road.DragLine()); F > -200 && F < 1400 && std::abs(AsideOf(C, *Road.DragLine())) < 60) return true;
		if (Road.LapLine() < 0) return false; const RoadLine& L = Road.Lines()[size_t(Road.LineOf(Road.LapLine()))]; /* LapLine is a point of the road, not a road */ for (int I = L.From; I < L.From + L.Count; I++) { const RoadPoint& P = Road.Points()[size_t(I)]; if (std::hypot(P.X - C.Pos.X, P.Z - C.Pos.Z) < 80) return true; } return false;
	}
	// ---- one player's day
	void TrackDay::Step(double Dt, const CarPhysics& C, Records& Board, const std::string& Who, int Day)
	{
		const double V = C.Vel.Length(); Still = V < .4 && (Still > 0 || AtPark(Road, C)) ? Still + Dt : 0; Latest.Age += Dt; const auto Ended = [&](Records::Of What, Best B, bool bCounts) { const Best* Had = Board.Mine(What, B.Who, B.Car); News N; N.What = What; N.Is = B; N.bCounts = bCounts; N.Age = 0; N.Gap = Had ? B.Time - Had->Time : 0; if (bCounts) { N.Place = Board.Add(What, B); N.bOwn = N.Place > 0; } Latest = N; if (N.Place && Tell) Tell(What, B); };
		if (const auto L = Laps.Step(Dt, C)) Ended(Records::Lap, {Who, C.S.Id, L->Time, L->Mph, L->Parts, Day}, L->Is == LapClock::Why::Fine);
		if (!Road.DragLine()) return; const Place& Line = *Road.DragLine(); const double Front = FrontOf(C, Line), Aside = AsideOf(C, Line); const Vec Way{-std::sin(Line.Yaw), 0, -std::cos(Line.Yaw)}; const bool bStraight = C.Fwd.Dot(Way) > .85, bStarts = Front > -45 && Front < 2.5 && std::abs(Aside) < 9 && bStraight;
		if (Run && Run->Is == DragRace::Phase::Staging && (!bStarts || (Aside > 0) != (Lane == 1))) Run.reset(); // rolled away, or over into the other lane
		if (Run && (Front < -45 || std::abs(Aside) > 14)) Run.reset(); if (!Run) { if (!bStarts || V > 25) return; Run = std::make_unique<DragRace>(bPro, false, !Other); Lane = Aside > 0; Rolls = 0; }
		if (Other && !Run->Lanes[1].bIn && Run->Is == DragRace::Phase::Staging) Run = std::make_unique<DragRace>(bPro, false, false); if (!Other && Run->Lanes[1].bIn && Run->Is == DragRace::Phase::Staging) Run = std::make_unique<DragRace>(bPro, false, true); // somebody has come, or gone again
		const DragRace::Phase Had = Run->Is; if (Other && Run->Lanes[1].bIn) Run->Step(Dt, Front, V, FrontOf(*Other, Line), Other->Vel.Length()); else Run->Step(Dt, Front, V); if (Run->Is != DragRace::Phase::Over) return; const TimeSlip& S = Run->Lanes[0].Slip;
		if (Had != DragRace::Phase::Over && S.bDone) Ended(Records::Quarter, {Who, C.S.Id, S.Time, S.Mph, {S.Reaction > 0 ? S.Reaction : 0, S.Sixty, S.Eighth}, Day}, true); /* a red light loses a race, but the clock runs from the tires, so the time is as good */ if (Had != DragRace::Phase::Over && Over) Over(*Run); Rolls += Dt; if (Rolls > 14 || (S.bOut && Rolls > 3)) Run.reset();
	}
}
