// The figures the menu shows, against the car driven: every car with every tune, part and body kit. And each part has to do what its card says.
//   g++ -std=c++20 -O2 -Iunreal/Source/ForARide unreal/Tests/Rating.cpp unreal/Source/ForARide/Driving/{CarPhysics,CarSpec,RideMath}.cpp unreal/Source/ForARide/Wheels/{Handling,WheelFit,Rating}.cpp -o rating && ./rating
#include <cstdio>
#include <cstdlib>
#include "Driving/CarPhysics.h"
#include "Wheels/Handling.h"
#include "Wheels/Rating.h"
using namespace Ride;
static int Bad = 0, Checks = 0; static void Must(bool bOk, const std::string& What, double A, double B) { Checks++; if (!bOk) { Bad++; std::printf("  WRONG %s: %.2f, %.2f\n", What.c_str(), A, B); } }
struct Flat : Ground { Surface Sample(double, double, double) const override { return {0, true}; } Vec Normal(double, double, double) const override { return {0, 1, 0}; } double Slick() const override { return 1; } RoadSpot Road(double, double, double) const override { return {}; } std::optional<int> Side(double, double, double) const override { return std::nullopt; } Barrier RailAt(double, double, std::optional<int>, double) const override { return {}; } std::optional<Post> Stub(double, double, double) const override { return std::nullopt; } bool Solids(double, double, double, std::vector<Solid>&, double) const override { return false; } bool Clear(const RoadSpot&, double, double) const override { return false; } };
static constexpr double Mph = 2.23694;
static double Driven(const CarSpec& S) // flat out by itself, and with the last gear but one held by hand, for the automatic takes the longest gear where a driver need not
{
	double Best = 0; for (int Held = 0; Held < 2; Held++) { Flat G; CarPhysics C(S, G); Input In; In.Throttle = 1; for (int K = 0; K < 240 * 100; K++) { if (Held && C.Gear == int(S.Gears.size()) - 1) C.bManual = true; C.Step(In); } Best = std::max(Best, C.Vel.Length() * Mph); } return Best;
}

int main()
{
	// The real cars. hp, kg, top speed in mph (0: the maker limits it, or says nothing).
	struct Real { const char* Id; double Hp, Kg, Top; }; for (const Real& R : {Real{"m4", 503, 1725, 0}, {"svj", 759, 1690, 217}, {"trackhawk", 707, 2433, 180}, {"mclaren", 755, 1339, 205}, {"gt2rs", 691, 1470, 211}, {"nismo", 395, 1550, 0}, {"nascar", 900, 1480, 0}, {"gtd", 815, 1970, 202}, {"huracan", 640, 1580, 202}, {"sp3", 828, 1600, 211}, {"gt3r", 558, 1330, 0}})
	{
		const Rated Q = RatedOf(FindCar(R.Id)->Fitted({})); Must(Q.Power == R.Hp, std::string(R.Id) + " hp", Q.Power, R.Hp); Must(Q.Weight == R.Kg, std::string(R.Id) + " kg", Q.Weight, R.Kg); if (R.Top > 0) Must(std::abs(Q.Top * Mph - R.Top) < 2, std::string(R.Id) + " top speed", Q.Top * Mph, R.Top);
	}
	for (const CarSpec& B : Cars())
	{
		const Rated Stock = RatedOf(B.Fitted({})); Rated Was = Stock;
		const auto Show = [&](const std::string& Name, const CarSpec& S) { const Rated Q = RatedOf(S); const double Top = Driven(S); std::printf("%-10s %-10s %5.0f hp %5.0f lb %4.0f mph (driven %4.0f) %5.2f s  %s %d\n", B.Id.c_str(), Name.c_str(), Q.Power, Q.Weight * 2.20462, Q.Top * Mph, Top, Q.Sixty, Q.Class.c_str(), Q.Score); Must(std::abs(Q.Top * Mph - Top) < 3, B.Id + " " + Name + " top speed shown and driven", Q.Top * Mph, Top); return Q; };
		Show("standard", B.Fitted({}));
		for (int E = 1; E < (B.Big ? 5 : 4); E++) { Mods M; M.Engine = E; const Rated Q = Show("tune " + std::to_string(E), B.Fitted(M)); Must(Q.Power > Was.Power * 1.1, B.Id + " more power", Q.Power, Was.Power); Must(Q.Weight <= Was.Weight, B.Id + " no heavier", Q.Weight, Was.Weight); Must(Q.Sixty < Was.Sixty + .05, B.Id + " quicker, or held by its tyres", Q.Sixty, Was.Sixty); Must(Q.Score > Was.Score, B.Id + " higher number", Q.Score, Was.Score); if (E < 4 || !B.Big->bDrift) Must(Q.Top > Was.Top, B.Id + " faster", Q.Top * Mph, Was.Top * Mph); Was = Q; } // the drift tune is geared short on purpose
		{ Mods M; M.bExhaust = true; const Rated Q = Show("exhaust", B.Fitted(M)); Must(std::abs(Q.Power / Stock.Power - 1.03) < .003, B.Id + " exhaust 3%", Q.Power, Stock.Power); }
		{ Mods M; M.bWing = true; const Rated Q = Show("wing", B.Fitted(M)); Must(Q.Top < Stock.Top && Q.Top > Stock.Top - 10 / Mph, B.Id + " wing costs a little speed", Q.Top * Mph, Stock.Top * Mph); }
		{ Mods M; M.bWide = true; const Rated Q = Show("wide", B.Fitted(M)); Must(Q.Bars[3] > Stock.Bars[3] || Stock.Bars[3] == 1, B.Id + " wide body corners better", Q.Bars[3], Stock.Bars[3]); }
		{ Mods M; M.bWheels = true; const Rated Q = Show("wheels", B.Fitted(M)); Must(Q.Weight == Stock.Weight - 18 && Q.Sixty < Stock.Sixty, B.Id + " lighter wheels", Q.Sixty, Stock.Sixty); }
		{ Mods M; M.bHood = M.bRoof = M.bSplitter = M.bSkirts = true; const Rated Q = Show("carbon", B.Fitted(M)); Must(Q.Weight < Stock.Weight, B.Id + " carbon is lighter", Q.Weight, Stock.Weight); }
		for (size_t K = 0; K < Kits().size(); K++) if (Kits()[K].Car == B.Id) { FitWith W; W.Kit = int(K); Show(Kits()[K].Id, FittedOut(B, {}, nullptr, W)); }
		{ RimSet R; R.Style = 0; R.End = StockEnds(CarNr(B.Id)); for (RimEnd& E : R.End) { E.Kind = Tire::Track; } Show("slicks", FittedOut(B, {}, &R)); }
	}
	std::printf("%d checks, %d wrong\n", Checks, Bad); return Bad ? 1 : 0;
}
