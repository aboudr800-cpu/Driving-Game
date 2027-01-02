// The custom shop's rules: that every customer can be made happy for less than they pay, that nobody earns anything by doing half of it, that reputation brings bigger orders, and that all of it comes back out of the saved game.
#include "Customs/Customs.h"
#include <cstdio>
#include <map>
using namespace Ride; using namespace Ride::Customs;
static int Checks = 0, Wrong = 0; static void Must(bool b, const char* What, double V = 0) { Checks++; if (!b && Wrong++ < 30) std::printf("WRONG %s: %.3f\n", What, V); }
int main(int N, char**)
{
	for (size_t K = 0; K < CarCards().size(); K++) Must(CarNr(CarCards()[K].Id) == int(K), "the garage and the wheels count the cars alike", double(K)); // they did not for a while, and eight cars wore the wheels of another
	for (int Stars = 1; Stars <= 5; Stars++)
	{
		double Sum = 0, Gain = 0, Least = 1e9, Most = 0; std::map<int, int> Kinds, Cars; const int Many = 120; for (int K = 0; K < Many; K++)
		{
			Piece Done; const Ticket T = Comes(uint32_t(K * 7919 + Stars), Stars, &Done); Must(T == Comes(T.Seed, Stars), "the same number, the same customer"); Must(T.Wants.size() >= 1 && T.Says().size() == T.Wants.size(), "wants something", double(T.Wants.size())); const double Cost = PartsCost(T.Car, Done); const Verdict V = Judge(T, Done, 12); for (size_t W = 0; W < V.Met.size(); W++) Must(V.Met[W] > .99, T.Says()[W].c_str(), V.Met[W]);
			Must(V.Quality >= .74 && V.Total() > Cost + T.Fee * .5, "pays off", V.Total() - Cost); Sum += T.Budget(); Gain += V.Total() - Cost; Least = std::min(Least, V.Total() - Cost); Most = std::max(Most, V.Total() - Cost); Cars[T.Car.Car]++; for (const Wish& W : T.Wants) Kinds[int(W.Is)]++;
			const Verdict None = Judge(T, T.Car, 1); Must(None.Total() <= T.Fee * .5, "nothing done, nothing paid", None.Total()); { Piece Half = T.Car; Half.Is = Done.Is; Half.Is.Cabin = T.Car.Is.Cabin; const double Paid = Judge(T, Half, 1).Total() - PartsCost(T.Car, Half); Must(Paid <= V.Total() - Cost + 1, "half the work never pays better", Paid - V.Total() + Cost); }
			Must(PartsCost(T.Car, T.Car) == 0 && PartsCost(Done, T.Car) <= 15000, "back to how it came"); Must(Judge(T, Done, T.Minutes * 1.8).Total() < V.Total(), "late is worth less"); Ticket Q; Must(Q.Read(T.Text()) && Q.Text() == T.Text() && Q.Wants == T.Wants, "a customer is kept"); Piece P; P.Read(Done.Text()); Must(P.Text() == Done.Text() && PartsCost(P, Done) == 0 && std::abs(Judge(T, P, 12).Total() - V.Total()) < 1, "a car is kept", PartsCost(P, Done));
			if (N > 1 && K < 4) { std::printf("%d* %s, %s, %s: \"%s\" budget %.0f, parts %.0f, earns %.0f\n", Stars, T.Who.c_str(), NameOf(T.Likes), CarCards()[size_t(T.Car.Car)].Name.c_str(), T.Hello().c_str(), T.Budget(), Cost, V.Total() - Cost); for (const std::string& L : T.Says()) std::printf("     %s\n", L.c_str()); }
		}
		std::printf("%d stars: budget %.0f, earns %.0f on average, %.0f to %.0f; %zu cars, %zu kinds of wishes\n", Stars, Sum / Many, Gain / Many, Least, Most, Cars.size(), Kinds.size());
	}
	{ // a life in the shop
		Customs_ S; double Cash = Opening - 1; Must(!S.Open(Cash, 1) && Cash == Opening - 1, "not enough to open"); Cash = 200000; Must(S.Open(Cash, 1) && Cash == 200000 - Opening && S.Asks.size() == 1, "open, and somebody is there already"); for (int K = 0; K < 5000; K++) S.Tick(1, uint32_t(K)); Must(int(S.Asks.size()) == Waits, "three wait at most");
		Must(S.Take(0) && !S.Take(0) && int(S.Asks.size()) == Waits - 1, "one car at a time"); Piece Done; Comes(S.Job.Seed, S.Job.Stars, &Done); const double Had = Cash, Cost = S.Costs(Done); double Poor = 0; Must(Cost > 0 && !S.Build(Done, Poor) && Poor == 0, "parts are not given away"); Must(S.Build(Done, Cash) && Cash == Had - Cost && S.Costs(Done) == 0, "built, and paid once"); S.Bang(12); Must(S.Hurt > 0 && !S.Ready(), "a dent has to be mended", S.Hurt);
		Customs_ T; T.Read(S.Text()); Must(T.Text() == S.Text() && T.bBusy && T.Hurt == S.Hurt, "the shop is kept"); const double Bill = S.Hurt; Must(S.Mend(Cash) == Bill && S.Ready(), "mended"); const double Before = Cash; const Verdict V = S.HandOver(Cash); Must(Cash == Before + V.Total() && S.Done == 1 && !S.bBusy && S.Points > 0 && std::abs(S.Made - (V.Total() - Cost - Bill)) < 1, "fetched and paid", S.Made); Must(V.Total() > Cost, "earned");
		int Jobs = 0; while (S.Stars() < 5 && Jobs < 500) { Jobs++; for (int K = 0; K < 200; K++) S.Tick(1, uint32_t(Jobs * 31 + K)); S.Take(0); Piece P; Comes(S.Job.Seed, S.Job.Stars, &P); double Rich = 1e9; S.Build(P, Rich); S.HandOver(Rich); } Must(Jobs > 15 && Jobs < 60, "how many cars to five stars", Jobs); std::printf("%d good cars to five stars, %.0f earned\n", Jobs, S.Made);
		for (const char* Bad : {"", "shop", "shop nan nan x y\njob 1~2", "shop 1 2 3 4\njob 1~a~9~nan~1e99~77~99 1 1 1;~rx7|", "shop 1 2 3 4\nwork zz|a\npaid nan inf -3", "ask ~~~~~~~\nname |||"}) { Customs_ Q; Q.Read(Bad); Must(!Q.bBusy && std::isfinite(Q.Points) && std::isfinite(Q.Made), "nonsense does no harm"); } const std::string Good = S.Text() + "job " + Comes(5, 3).Text() + "\n"; for (size_t K = 0; K < Good.size(); K += 97) { Customs_ Q; Q.Read(Good.substr(0, K)); Must(!Q.bBusy || Q.Work.Car == Q.Job.Car.Car, "cut off anywhere"); }
	}
	std::printf("%d checks, %d wrong\n", Checks, Wrong); return Wrong ? 1 : 0;
}
