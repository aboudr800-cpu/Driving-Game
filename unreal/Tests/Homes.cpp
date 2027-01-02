//   g++ -std=c++20 -O2 -Iunreal/Source/ForARide unreal/Tests/Homes.cpp unreal/Source/ForARide/{Homes,Net,Police,Driving,Foot,Casino,People,Money}/*.cpp unreal/Source/ForARide/Wheels/Rating.cpp -o homes && ./homes
// Houses: everything can be chosen, kept and told to friends; no car is ever lost, doubled or crushed under a lift; ten people never share a lot; and nobody may do what the owner has not allowed.
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <set>
#include "Homes/Home.h"
#include "Net/Wire.h"
using namespace Ride::Homes;

static int Checks = 0, Wrong = 0; static void Must(bool bGood, const std::string& What, double Is = 0) { Checks++; if (!bGood) { if (Wrong++ < 20) std::printf("  WRONG %s: %g\n", What.c_str(), Is); } }
static uint32_t Seed = 2463534242u; static uint32_t Luck() { Seed ^= Seed << 13; Seed ^= Seed >> 17; Seed ^= Seed << 5; return Seed; } static int Up(int N) { return int(Luck() % uint32_t(N)); }
static std::multiset<std::string> Cars(const Estate& E) { std::multiset<std::string> S; for (const Home& H : E.Mine) for (const Parked& P : H.Garage) { if (!P.Car.empty()) S.insert(P.Car); if (!P.Under.empty()) S.insert(P.Under); } return S; }

int main()
{
	// Every choice has a name of its own, short enough for the page.
	size_t Many = 0; double Ways = 1; { std::set<std::string> Ids; for (size_t P = 0; P < size_t(Part::Count); P++) { Must(Ids.insert(IdOf(Part(P))).second, "a part twice"); const auto& A = ChoicesOf(Part(P)); Must(A.size() >= 4, "hardly a choice", double(P)); std::set<std::string> C, N; for (const Choice& O : A) { Must(C.insert(O.Id).second && N.insert(O.Name).second, std::string("a choice twice: ") + O.Id); Must(std::string(O.Name).size() <= 28, std::string("too long: ") + O.Name); } Many += A.size(); Ways *= double(A.size()); } }
	// The complete looks differ, and what they name exists: hardly anything is left at the first choice by a slip of the pen.
	for (const Theme& A : Themes()) for (const Theme& B : Themes()) if (&A != &B) { int Same = 0; for (size_t P = 0; P < size_t(Part::Count); P++) Same += A.Is.Of[P] == B.Is.Of[P]; Must(Same <= 7, std::string(A.Id) + " is much like " + B.Id, Same); }
	{ std::set<std::vector<uint8_t>> Seen; for (int I = 0; I < 300; I++) { const Look L = Surprise(Luck); std::vector<uint8_t> V(L.Of.begin(), L.Of.end()); for (size_t P = 0; P < V.size(); P++) Must(V[P] < ChoicesOf(Part(P)).size(), "a surprise that is none"); Seen.insert(V); } Must(Seen.size() > 200, "always the same surprise", double(Seen.size())); }
	// The places: cars do not touch, and every car of the game fits into one house.
	for (int K = 0; K < int(Kind::Count); K++) { const auto& A = SpotsOf(Kind(K)); int Room = 0; for (size_t I = 0; I < A.size(); I++) { Room += 1 + A[I].bCanLift; for (size_t J = 0; J < I; J++) { const double Dx = std::abs(A[I].X - A[J].X), Dz = std::abs(A[I].Z - A[J].Z), D = std::hypot(Dx, Dz); const auto Long = [](const Spot& Q, bool bX) { return bX == (std::abs(std::sin(Q.Yaw)) > .7) ? 2.35 : 1.; }; Must(A[I].bCanTurn || A[J].bCanTurn ? D > 4.4 : Dx > Long(A[I], true) + Long(A[J], true) + 1 || Dz > Long(A[I], false) + Long(A[J], false) + 1, "two cars in each other", double(I * 100 + J)); } } Must(Room >= (Kind(K) == Kind::Shop ? 10 : 11), "too small a garage", Room); std::printf("%s: %zu places, %d cars with lifts\n", NameOf(Kind(K)), A.size(), Room); }

	// An evening of moving cars about, in all three houses.
	Estate E; for (int K = 0; K < int(Kind::Count); K++) { Must(E.Buy(Kind(K)) != nullptr, "buy one"); Must(E.Buy(Kind(K)) == nullptr, "one of each kind"); } const std::vector<std::string> All{"svj", "trackhawk", "mclaren", "nismo", "rx7", "nascar", "gtd", "sp3", "gt3r", "gt2rs", "m4"};
	Must(E.Fill(Kind::Glass, All) == int(std::min<size_t>(All.size(), SpotsOf(Kind::Glass).size())), "the first evening: they all stand somewhere"); for (const auto& C : All) if (!E.Where(C)) Must(E.Put(C, {Kind::Tower, Up(int(SpotsOf(Kind::Tower).size()))}), "the rest in the tower");
	for (const auto& C : All) if (!E.Where(C)) E.Fill(Kind::Estate, {C});
	for (int I = 0; I < 60000; I++)
	{
		Home& H = *E.Find(Kind(Up(int(Kind::Count)))); const int S = Up(int(H.Garage.size())); Parked& P = H.Garage[size_t(S)]; const auto Before = Cars(E); switch (Up(6))
		{
		case 0: { const Stand To = Stand(Up(4)); const bool bDone = E.Stands(H.Is, S, To); Must(bDone == (P.On == To), "it says what it did"); Must(H.Fits(S, P.On), "a stand where it cannot be"); break; }
		case 1: case 2: { const std::string& C = All[size_t(Up(int(All.size())))]; const bool bHad = E.Where(C).has_value(); const Estate::Place To{H.Is, S, Up(3) == 0}; const bool bIn = E.Put(C, To); if (bIn) { const auto W = E.Where(C); Must(W && W->Is == To.Is && W->Spot == To.Spot && W->bUnder == To.bUnder, "it stands where it was put"); } if (bHad) Must(Cars(E) == Before, "a car went missing"); else Must(Cars(E).size() + 1 >= Before.size(), "more than one put away"); if (bIn && P.On == Stand::Lift && !P.Under.empty()) P.Up = 1; break; }
		case 3: { const double Was = P.Up; if (!E.Raise(H.Is, S, Up(11) / 10.)) Must(P.Up == Was, "a lift that moved though it must not"); if (!P.Under.empty()) Must(P.Up >= 1, "down on the car below", P.Up); break; }
		case 4: H.Set(Part(Up(int(Part::Count))), Up(12) - 1); break;
		default: { const std::string T = E.Text(); Estate F; F.Read(T); if (I % 40 == 0) { Must(F.Text() == T, "kept for next time"); Must(Cars(F) == Cars(E), "cars kept"); } break; }
		}
		const auto Now = Cars(E); for (const auto& C : Now) Must(Now.count(C) == 1, "a car in two places");
	}
	// A spoilt or strange file: nothing breaks, and what is read is right.
	{ const std::string Good = E.Text(); for (int I = 0; I < 3000; I++) { std::string T = Good; for (int K = 1 + Up(12); K > 0; K--) { const size_t At = size_t(Up(int(T.size()))); if (Up(3) == 0) T.erase(At, size_t(Up(40))); else T[At] = char(32 + Up(95)); if (T.empty()) T = "x"; } Estate F; F.Read(T); const auto C = Cars(F); for (const auto& N : C) Must(C.count(N) == 1, "a car twice from a file"); for (const Home& H : F.Mine) { Must(H.Garage.size() == SpotsOf(H.Is).size() && H.Lot >= 0 && H.Lot < Lots::Each && !H.Name.empty(), "a house that is none"); for (size_t S = 0; S < H.Garage.size(); S++) Must(H.Fits(int(S), H.Garage[S].On) && (H.Garage[S].Under.empty() || H.Garage[S].Up >= 1), "a place that is none"); for (const auto& P : H.Photos) Must(P.find('/') == std::string::npos && P.find("..") == std::string::npos, "a way out of the pictures' folder"); } Estate G; G.Read(F.Text()); Must(G.Text() == F.Text(), "and once more the same"); } }

	// What friends may do, and what they are told.
	{
		Home H = Home::New(Kind::Glass); Rights& R = H.Friends; Must(R.Can(7, May::Visit) && !R.Can(7, May::Touch) && !R.Can(7, May::Drive), "at first friends may look and nothing else"); R.Set(7, May::Drive, true); Must(R.Can(7, May::Drive) && !R.Can(8, May::Drive), "one may drive, the others not"); R.SetAll(May::Visit, false); Must(!R.Can(8, May::Visit) && R.Can(7, May::Visit), "closed, but not for that one"); R.Set(7, May::Visit, false); Must(!R.Can(7, May::Drive) && !R.Can(7, May::Visit), "thrown out: no driving either"); R.SetAll(May::Touch, true); Must(R.Can(8, May::Touch) && R.Can(8, May::Visit) && !R.Can(8, May::Drive), "lights for everybody"); R.Set(8, May::Drive, true); R.Set(8, May::Drive, false); Must(R.Of.count(8) == 0, "like all the others again");
		{ Home H = Home::New(Kind::Shop); H.Logo = 7; H.LogoInk = 3; for (uint32_t K = 0; K < 4; K++) { Caller C; C.Seed = 7000 + K; C.Who = "Elena"; C.Car = "svj"; C.Wears = std::string(900, 'x'); C.Place = uint8_t(K & 1); C.bGirl = K & 1; C.bDone = K == 0; H.Callers.push_back(C); } const auto N = Unpack(Pack(H, 7)); Must(N && N->Is.Callers == H.Callers && N->Is.Logo == 7 && N->Is.LogoInk == 3, "a friend sees the sign and who waits"); Estate A, B; A.Mine = {H}; B.Read(A.Text()); Must(B.Mine.size() == 1 && B.Mine[0].Logo == 7 && B.Mine[0].LogoInk == 3 && B.Mine[0].Callers.empty(), "the sign is kept, the customers are not"); }
		for (const Home& M : E.Mine) { const auto B = Pack(M, 7); Must(B.size() < 1100, "too long for one packet", double(B.size())); const auto N = Unpack(B); Must(N.has_value(), "a friend understands it"); if (!N) continue; Estate A, C; A.Mine = {M}; C.Mine = {N->Is}; A.Mine[0].Friends = C.Mine[0].Friends = {}; A.Mine[0].Photos = {}; for (Glow* G : {&A.Mine[0].Done.House, &A.Mine[0].Done.Garage, &C.Mine[0].Done.House, &C.Mine[0].Done.Garage}) { G->Warm = std::round(G->Warm * 20) / 20; G->Bright = std::round(G->Bright * 20) / 20; } for (Home* Q : {&A.Mine[0], &C.Mine[0]}) for (Parked& P : Q->Garage) { P.Up = std::round(P.Up * 50) / 50; P.Turn = std::round(P.Turn * 20) / 20; } Must(A.Text() == C.Text(), "a friend sees the same house"); Must(N->Is.Friends.Of.empty(), "who may what is nobody else's business"); std::printf("%s: %zu bytes for a friend\n", NameOf(M.Is), B.size()); }
		const auto B = Pack(E.Mine[0], 7); for (size_t L = 0; L < B.size(); L++) Must(!Unpack({B.data(), L}), "half a letter", double(L)); for (int I = 0; I < 20000; I++) { auto C = B; for (int K = 0; K < 4; K++) C[size_t(Up(int(C.size())))] = uint8_t(Luck()); if (const auto N = Unpack(C)) for (size_t P = 0; P < N->Is.Done.Of.size(); P++) Must(N->Is.Done.Of[P] < ChoicesOf(Part(P)).size(), "a choice that is none"); }
	}
	// Ten people who all want the same lot, come and go, and never share one; whoever stays keeps theirs.
	{
		Lots L; std::set<PeerId> Here; for (int I = 0; I < 20000; I++) { const PeerId W = PeerId(1 + Up(10)); if (Here.count(W) && Up(3) == 0) { L.Left(W); Here.erase(W); } else { std::array<int, 11> Was{}; for (int P = 1; P <= 10; P++) Was[size_t(P)] = L.Of(PeerId(P), Kind::Glass); const int Like = Up(4) ? 5 : Up(12), Got = L.Ask(W, Kind::Glass, Like); Here.insert(W); Must(Got >= 0 && std::abs(Got - Like) < 10, "a lot for everybody", Got); for (int P = 1; P <= 10; P++) if (PeerId(P) != W) Must(L.Of(PeerId(P), Kind::Glass) == Was[size_t(P)], "somebody's house moved"); Must(L.At(Kind::Glass, Got) == W, "it is theirs"); } std::set<int> Taken; for (const PeerId P : Here) Must(Taken.insert(L.Of(P, Kind::Glass)).second, "two houses on one lot"); }
	}
	{ // the wall of trophies
		Estate E; Must(E.Add(Feat::Street, 1, "m4", 20818) == 1 && E.Won.Level(Feat::Street) == 1, "the first race won"); E.Buy(Kind::Glass); Must(E.Mine[0].Won == E.Won, "a new house begins with what has been won"); for (int I = 0; I < 9; I++) E.Add(Feat::Street, 1, "svj", 20819); Must(E.Mine[0].Won.Level(Feat::Street) == 2 && E.Won.Is[0].Car[0] == "m4" && E.Won.Is[0].Car[1] == "svj", "ten races");
		Must(E.Add(Feat::Quarter, 13, "m4", 1) == 0 && E.Add(Feat::Quarter, 10.2, "m4", 1) == 2 && E.Add(Feat::Quarter, 14, "m4", 1) == 0 && E.Won.Is[size_t(Feat::Quarter)].Best == 10.2, "two at once, and never worse again"); Must(E.Add(Feat::Speed, 215, "svj", 1) == 2 && E.Add(Feat::Casino, 6e5, "", 1) == 3, "speed and money"); for (const double Bad : {0., -5., std::nan(""), 1e300 * 1e300}) Must(E.Add(Feat::Lap, Bad, "m4", 1) == 0 && E.Won.Is[size_t(Feat::Lap)].Best == 0, "nonsense", Bad);
		Must(E.Won.Many() == 9, "how many", E.Won.Many()); const auto P0 = E.Won.Plate(Feat::Street, 0), P2 = E.Won.Plate(Feat::Street, 2), P3 = E.Won.Plate(Feat::Quarter, 2); Must(P0[0] == "First street race won" && P0[1].find("Dec 31, 2026") != std::string::npos && P0[1].size() > 15, "a plate: " + P0[1]); Must(P2[0] == "Win 50 street races" && P2[1] == "10 so far", "what is still to do: " + P2[1]); Must(P3[1] == "Best so far 10.20 s", "the best so far: " + P3[1]); Must(DayText(0) == "Jan 1, 1970" && DayText(11016) == "Feb 29, 2000", "dates");
		Estate B; B.Read(E.Text()); Must(B.Won == E.Won && B.Mine.size() == 1 && B.Mine[0].Won == E.Won, "kept"); const auto Bytes = Pack(E.Mine[0], 5); const auto N = Unpack(Bytes); Must(N && N->Is.Won == E.Won, "told to friends"); Estate None_; None_.Read("feat street nan m4 1\nfeat what 3\nfeat strip 4\nfeat"); Must(None_.Won.Level(Feat::Strip) == 1 && None_.Won.Many() == 1, "a spoiled file", None_.Won.Many());
		for (int F = 0; F < int(Feat::Count); F++) for (int I = 0; I < 200; I++) E.Add(Feat(F), InfoOf(Feat(F)).How == Counts::Less ? 1 : 1e6, "trackhawk", 20819); Must(E.Won.Many() == 27 && Pack(E.Mine[0], 5).size() < 1100, "everything won", double(Pack(E.Mine[0], 5).size()));
	}
	std::printf("%zu choices for %d parts, %.0e ways to do up a house; %d checks, %d wrong\n", Many, int(Part::Count), Ways, Checks, Wrong); return Wrong ? 1 : 0;
}
