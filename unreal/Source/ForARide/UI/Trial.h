// A test drive that runs by itself: always the same places, hour and weather, so that two versions of the game can be compared, and then what each dear thing costs at the slowest of them. This is its plan and its sums; Game/RideTest.cpp carries it out. Plain C++, no Unreal; tested by unreal/Tests/Trial.cpp.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>
#include "Driving/RideMap.h"
#include "Force/CardHealth.h"
#include "UI/Pace.h"

namespace Ride
{
	class SpeedTrial
	{
	public:
		struct Leg { const char* Name; const char* Road; double Share, Fast, Hour; int Weather; bool bSeat; }; // Road: as the map calls it; Share: how far along it starts; Fast: metres a second at most; Weather: as in WeatherNames()
		// The first place comes again at the end: if it is slower then, it is not the place.
		static constexpr Leg Legs[] = {{"City, from outside", "Harbor Avenue", .05, 24, 13, 1, false}, {"City, from the seat", "Harbor Avenue", .05, 24, 13, 1, true}, {"City, night and rain, from the seat", "Harbor Avenue", .05, 18, 22.5, 4, true}, {"City, night and snow, from outside", "Harbor Avenue", .05, 14, 22.5, 6, false}, {"Highway, fast", "Ring Highway", .2, 50, 13, 1, false},
			{"Canyon", "Canyon Coast Road", .3, 27, 17.5, 1, true}, {"Forest", "Timber Loop", .25, 24, 13, 1, true}, {"Coast, houses", "Coast Road West", .28, 24, 13, 1, false}, {"City, from outside, again", "Harbor Avenue", .05, 24, 13, 1, false}};
		struct Cost { const char* Name; const char* What; double To; }; // one thing left out; What: a console setting, or "traffic"
		static constexpr Cost Costs[] = {{"everything as it is", "", 0}, {"the mirrors", "Ride.Mirrors", 0}, {"ray tracing by the card", "r.Lumen.HardwareRayTracing", 0}, {"bounced light", "r.Lumen.DiffuseIndirect.Allow", 0}, {"reflections", "r.Lumen.Reflections.Allow", 0}, {"shadows", "ShowFlag.DynamicShadows", 0}, {"mist", "r.VolumetricFog", 0}, {"clouds", "r.VolumetricCloud", 0}, {"hair", "r.HairStrands.Enable", 0},
			{"grass, trees and all that stands in crowds", "ShowFlag.InstancedStaticMeshes", 0}, {"smoke, rain and snow", "ShowFlag.Niagara", 0}, {"traffic", "traffic", 0}, {"half of the pixels", "r.ScreenPercentage", 50}, {"everything as it is, again", "", 0}};
		static constexpr int LegsMany = int(std::size(Legs)), CostsMany = int(std::size(Costs)); static constexpr double Settles = 8, Drives = 40, Waits = 4, Counts = 4, Pixels = 70; // seconds; Pixels: of a hundred to a side, held while costs are measured

		struct Reading { double Ms = 0, Card = 0, Game = 0, Draw = 0, Used = 0, Budget = 0, Kmh = 0; int Point = -1; bool bFront = true; CardState State; }; // one picture; bFront: the game's window was in front
		enum class Act : uint8_t { None, Place, Try, Done }; // what has to be done now: put the car at the start of Is(), leave out Out(), or put everything back

		static double Length() { return LegsMany * (Settles + Drives) + Settles + CostsMany * (Waits + Counts); }
		// Where a leg starts, as a road point; -1: this map has no such road. A map without names is driven at ninths of all its roads.
		static int Start(const RideMap& M, const Leg& L) { for (const RideMap::Name& N : M.Called()) if (N.Is == L.Road && N.Line >= 0 && N.Line < int(M.Lines().size())) { const RoadLine& R = M.Lines()[size_t(N.Line)]; return R.From + int(L.Share * R.Count); } return M.Called().empty() && !M.Points().empty() ? int(double(&L - Legs) / LegsMany * double(M.Points().size())) : -1; }

		bool On() const { return bOn; } bool Driving() const { return bOn && At < LegsMany; } bool Trying() const { return bOn && At >= LegsMany; } int Nr() const { return At; } double Gone() const { return Spent; }
		const Leg& Is() const { return Legs[size_t(At < LegsMany ? At : Slowest)]; } const Cost& Out() const { return Costs[size_t(std::clamp(Nth, 0, CostsMany - 1))]; } int Spot() const { return Worst; } // Spot: the road point where the slowest leg was slowest
		Act Begin(const RideMap& M) { *this = SpeedTrial(); for (int K = 0; K < LegsMany; K++) From[size_t(K)] = Start(M, Legs[K]); bOn = true; At = -1; return Further(); }
		void Stop() { bOn = false; } int StartOf() const { return At < LegsMany ? From[size_t(At)] : Worst; }
		const char* Doing() const { return Trying() ? Nth < 0 ? "Going back to the slowest place" : Out().Name : Is().Name; }

		Act Step(double Dt, const Reading& R)
		{
			if (!bOn || !(Dt > 0)) return Act::None; Time += Dt; Spent += Dt; if (!R.bFront) Behind += Dt;
			if (Driving())
			{
				Sum& S = Ran[size_t(At)]; if (Time < Settles) { S.Loading = std::max(S.Loading, R.Ms); return Act::None; } S.Add(R); Window.push_back({R.Ms, R.Point}); WindowMs += R.Ms; while (WindowMs > 2500 && Window.size() > 1) { WindowMs -= Window.front().first; Window.erase(Window.begin()); } if (WindowMs > 1500) { const double Mean = WindowMs / double(Window.size()); if (Mean > S.SlowMs) { S.SlowMs = Mean; S.SlowAt = Window[Window.size() / 2].second; } }
				return Time < Settles + Drives ? Act::None : Further();
			}
			if (Nth < 0) { if (Time < Settles) return Act::None; Nth = 0; Time = 0; return Act::Try; }
			if (Time > Waits) Left[size_t(Nth)].Add(R); if (Time < Waits + Counts) return Act::None; Time = 0; if (++Nth < CostsMany) return Act::Try; bOn = false; bWhole = true; return Act::Done;
		}

		// Everything in words and numbers, the three things that matter most first.
		std::string Report(const std::string& Head) const
		{
			std::string S = Head + "\n\n"; const auto Put = [&S](const char* F, auto... V) { char B[400]; std::snprintf(B, sizeof B, F, V...); S += B; }; const std::vector<std::string> Finds = Found(); S += "WHAT IT FOUND\n"; for (size_t K = 0; K < Finds.size(); K++) Put("%d. %s\n", int(K) + 1, Finds[K].c_str()); if (Finds.empty()) S += "Nothing holds it up: fast everywhere.\n";
			S += "\nTHE DRIVE (milliseconds; lower is better. 16.7 is 60 fps)\n"; Put("%-38s %5s %5s %6s %6s %6s %6s %6s %6s %11s %6s %4s %5s  %s\n", "", "fps", "slow", "worst", "jolts", "card", "game", "draw", "load", "memory GB", "MHz", "C", "watt", "held up by");
			for (int K = 0; K < LegsMany; K++) { const Sum& Q = Ran[size_t(K)]; if (!Q.Many()) { if (K < At || !bOn) Put("%-38s %s\n", Legs[K].Name, From[size_t(K)] < 0 ? "no such road on this map" : "not driven"); continue; } Put("%-38s %5.0f %5.0f %6.0f %6d %6.1f %6.1f %6.1f %6.0f %5.1f of %-3.1f %6.0f %4.0f %5.0f  %s\n", Legs[K].Name, Q.Fps(), Q.Low(), Q.Most(), Q.Jolts, Q.Card / Q.Many(), Q.Game / Q.Many(), Q.Draw / Q.Many(), Q.Loading, Q.Used, Q.Budget, Q.Clock(), Q.Heat, Q.Watts(), Q.Why() == Pace::Slow::Nothing ? "-" : Pace::Name(Q.Why())); }
			S += "fps: on average; slow: in the slowest hundredth of all pictures; jolts: pictures over 50 ms; load: the longest picture while the place was loading\n";
			if (Left[0].Many()) { Put("\nWHAT THINGS COST, standing still at the slowest place (%s, road point %d), at %.0f of 100 pixels a side\n", Legs[size_t(Slowest)].Name, Worst, Pixels); const double Base = Still(); Put("%-44s %6.1f ms\n", "everything as it is", Base); std::vector<int> Order; for (int K = 1; K < CostsMany - 1; K++) if (Left[size_t(K)].Many()) Order.push_back(K); std::sort(Order.begin(), Order.end(), [this](int A, int B) { return Left[size_t(A)].Middle() < Left[size_t(B)].Middle(); }); for (const int K : Order) Put("without %-36.36s %6.1f ms   saves %5.1f%s\n", Costs[K].Name, Left[size_t(K)].Middle(), Base - Left[size_t(K)].Middle(), Unknown[size_t(K)] ? "   (this version has no such setting)" : ""); if (!Steady()) S += "The same picture took another time at the end than at the beginning: do not trust these.\n"; }
			if (Behind > 1) Put("\nThe game's window was not in front for %.0f seconds: run it again and leave the computer alone.\n", Behind); if (!bWhole) S += "\nIt was stopped before its end.\n"; return S;
		}
		std::string Short() const { std::string S; char B[120]; for (int K = 0; K < LegsMany; K++) if (const Sum& Q = Ran[size_t(K)]; Q.Many()) { std::snprintf(B, sizeof B, "%s%s %.0f (%.0f)", S.empty() ? "" : "; ", Legs[K].Name, Q.Fps(), Q.Low()); S += B; } return S; } // a line for the list of all tests
		void NotHere() { Unknown[size_t(std::clamp(Nth, 0, CostsMany - 1))] = true; }

		std::vector<std::string> Found() const
		{
			std::vector<std::string> F; const auto Say = [&F](const char* T, auto... V) { char B[400]; std::snprintf(B, sizeof B, T, V...); F.push_back(B); }; double Best = 0; const Sum* Full = nullptr; for (const Sum& Q : Ran) { Best = std::max({Best, Q.Clock(), Q.MostClock * .9}); if (Q.Many() && Q.Budget > .5 && Q.Used > Q.Budget * .94 && (!Full || Q.Used / Q.Budget > Full->Used / Full->Budget)) Full = &Q; }
			const Sum* Slow = nullptr; size_t SlowNr = 0; for (size_t K = 0; K < Ran.size(); K++) if (const Sum& Q = Ran[K]; Q.Many() && Q.Clock() > 0 && Q.Clock() < Best * .75 && Q.Card / Q.Many() > 12 && (!Slow || Q.Clock() < Slow->Clock())) { Slow = &Q; SlowNr = K; } // a card that has nothing to do slows down by itself, and that is no fault
			if (Slow) Say("The graphics card itself ran slow: %.0f MHz of %.0f in \"%s\", at %.0f degrees and %.0f watts%s.", Slow->Clock(), Best, Legs[SlowNr].Name, Slow->Heat, Slow->Watts(), Slow->bHot ? "; it says it is too hot" : Slow->bPower ? "; it says it gets too little power or is held back" : "");
			if (Full) Say("The graphics card's memory is full: %.1f GB of the %.1f it may have, in \"%s\". Pictures go back and forth, and everything stutters.", Full->Used, Full->Budget, Legs[size_t(Full - Ran.data())].Name);
			if (const Sum &A = Ran.front(), &Z = Ran.back(); A.Many() && Z.Many() && Z.Fps() < A.Fps() * .85) Say("It gets slower with time: the same drive had %.0f fps at first and %.0f at the end.", A.Fps(), Z.Fps());
			if (Left[0].Many() && Steady() && Still() > 12) { const double Base = Still(); std::vector<int> Order; for (int K = 1; K < CostsMany - 1; K++) if (Left[size_t(K)].Many() && Base - Left[size_t(K)].Middle() > std::max(1., Base * .08) && std::string(Costs[K].What) != "r.ScreenPercentage") Order.push_back(K); std::sort(Order.begin(), Order.end(), [this](int A, int B) { return Left[size_t(A)].Middle() < Left[size_t(B)].Middle(); }); for (size_t K = 0; K < std::min<size_t>(3, Order.size()); K++) Say("Dear at the slowest place: %s, %.1f of %.1f ms.", Costs[Order[K]].Name, Base - Left[size_t(Order[K])].Middle(), Base); }
			int Nr[6] = {}, All = 0, Jolts = 0; for (const Sum& Q : Ran) if (Q.Many()) { Nr[size_t(Q.Why())]++; All++; Jolts += Q.Jolts; } for (const Pace::Slow W : {Pace::Slow::Card, Pace::Slow::Game, Pace::Slow::Drawing, Pace::Slow::Waits}) if (Nr[size_t(W)]) Say("Held up by the %s in %d of %d places.", W == Pace::Slow::Waits ? "waiting for something (loading, or another program)" : Pace::Name(W), Nr[size_t(W)], All); if (Jolts > All * 2) Say("%d pictures took longer than 50 ms: those are the stutters. Saved/Speed.txt says where.", Jolts); return F;
		}

	private:
		struct Sum
		{
			std::vector<float> Ms; double Card = 0, Game = 0, Draw = 0, Used = 0, Budget = 0, Clocks = 0, Watt = 0, Heat = 0, MostClock = 0, Loading = 0, SlowMs = 0; int Jolts = 0, SlowAt = -1, Told = 0; bool bHot = false, bPower = false;
			void Add(const Reading& R) { Ms.push_back(float(R.Ms)); Card += R.Card; Game += R.Game; Draw += R.Draw; if (R.Used > Used) { Used = R.Used; Budget = R.Budget; } Jolts += R.Ms > 50; if (R.State.Clock > 0) { Clocks += R.State.Clock; Watt += R.State.Watts; Told++; Heat = std::max(Heat, R.State.Heat); MostClock = std::max(MostClock, R.State.MostClock); bHot |= R.State.bHot; bPower |= R.State.bPower; } }
			int Many() const { return int(Ms.size()); } double All() const { double T = 0; for (const float V : Ms) T += double(V); return T; } double Mean() const { return Ms.empty() ? 0 : All() / double(Ms.size()); } double Fps() const { return Ms.empty() ? 0 : 1000 / Mean(); } double Most() const { return Ms.empty() ? 0 : double(*std::max_element(Ms.begin(), Ms.end())); }
			double Part(double Share) const { if (Ms.empty()) return 0; std::vector<float> V = Ms; const size_t K = std::min(V.size() - 1, size_t(Share * double(V.size()))); std::nth_element(V.begin(), V.begin() + std::ptrdiff_t(K), V.end()); return double(V[K]); } double Middle() const { return Part(.5); } double Low() const { const double P = Part(.99); return P > 0 ? 1000 / P : 0; }
			double Clock() const { return Told ? Clocks / Told : 0; } double Watts() const { return Told ? Watt / Told : 0; }
			Pace::Slow Why() const { if (Ms.empty()) return Pace::Slow::Nothing; Pace P; const double N = double(Ms.size()); P.Frame = Mean(); P.Card = Card / N; P.Game = Game / N; P.Draw = Draw / N; P.Used = Used; P.Budget = Budget; return P.Why(); }
		};
		Act Further() // the next place, or back to the slowest one
		{
			Time = WindowMs = 0; Window.clear(); while (++At < LegsMany) if (From[size_t(At)] >= 0) return Act::Place;
			double Most = 0; for (int K = 0; K < LegsMany; K++) if (const Sum& Q = Ran[size_t(K)]; Q.SlowMs > Most && Q.SlowAt >= 0) { Most = Q.SlowMs; Slowest = K; Worst = Q.SlowAt; } At = LegsMany; Nth = -1; if (Most > 0) return Act::Place; bOn = false; return Act::Done;
		}
		double Still() const { const Sum& Z = Left[size_t(CostsMany - 1)]; return Z.Many() ? (Left[0].Middle() + Z.Middle()) / 2 : Left[0].Middle(); } bool Steady() const { const double A = Left[0].Middle(), Z = Left[size_t(CostsMany - 1)].Middle(); return Z > 0 && std::abs(A - Z) < std::max(A, Z) * .12; }

		std::array<Sum, size_t(LegsMany)> Ran; std::array<Sum, size_t(CostsMany)> Left; std::array<int, size_t(LegsMany)> From{}; std::array<bool, size_t(CostsMany)> Unknown{}; std::vector<std::pair<double, int>> Window; double WindowMs = 0, Time = 0, Spent = 0, Behind = 0; int At = 0, Nth = -1, Slowest = 0, Worst = -1; bool bOn = false, bWhole = false;
	};
}
