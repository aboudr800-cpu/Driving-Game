// Four players in one room, outside Unreal: every one with clock, traffic and police of their own, over lines that are slow, lose messages and mix them up. Everybody has to see the same road.
//   g++ -std=c++20 -O2 -ffp-contract=off -Iunreal/Source/ForARide unreal/Tests/Party.cpp <Net, Police, Driving, Foot> -o party && ./party unreal/Data/highway.ride
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <fstream>
#include <iterator>
#include "Driving/AutoDrive.h"
#include "Foot/Habits.h"
#include "Net/Mesh.h"
using namespace Ride;
static int Wrong = 0, Checks = 0; static void Must(bool B, const char* What, double V = 0) { Checks++; if (!B) { Wrong++; std::printf("  WRONG %s: %g\n", What, V); } }
static uint32_t Seed = 7; static double Luck() { Seed = Seed * 1664525u + 1013904223u; return Seed / 4294967296.; }
static double Real = 0; // seconds, as nobody in the room knows them

struct Net_ { struct Letter { double At; PeerId From, To; std::vector<uint8_t> B; }; std::vector<Letter> Way; std::map<std::pair<PeerId, PeerId>, double> Order; double Slow = .045, Jitter = .03, Loss = .06; bool bCut[13]{};
	void Send(PeerId From, PeerId To, std::span<const uint8_t> B, bool bSure) { if (bCut[From] || bCut[To]) return; double At = Real + Slow + Luck() * Jitter; if (bSure) { double& L = Order[{From, To}]; if (Luck() < Loss) At += .15; At = L = std::max(L + 1e-9, At); } else if (Luck() < Loss) return; Way.push_back({At, From, To, {B.begin(), B.end()}}); } };
struct Wire_ : Carrier { Net_& N; PeerId Me; Wire_(Net_& Of, PeerId I) : N(Of), Me(I) {} void Send(PeerId To, std::span<const uint8_t> B, bool bSure) override { N.Send(Me, To, B, bSure); } };
struct Player
{
	PeerId Id; Net_& N; const RideMap& Map; Wire_ L; double Off; CarPhysics Car; std::unique_ptr<Traffic> Road; Patrol Cops; Doors Door; std::unique_ptr<Party> P; std::unique_ptr<AutoDrive> Self; Input In; Party::Mine_ Me; int Freed = 0, Worlds_ = 0; std::vector<std::string> Tips; int Thefts = 0;
	Player(PeerId I, Net_& Of, const RideMap& M, const char* Spec, int Point) : Id(I), N(Of), Map(M), L(Of, I), Off(double(I) * 1234.5), Car(*FindCar(Spec), M), Road(Traffic::For(M, Luck)), Cops(M, *Road, Car, "hard"), Door(DoorsOf(Spec)) { Car.PutAt(M.OnRoad(Point, 1)); Self = std::make_unique<AutoDrive>(Point, 1, 1); Self->Fastest = 34; In.bHandbrake = true; }
	double Now() const { return Real + Off; }
	void Open(bool bMade, const char* Spec) { P = std::make_unique<Party>(Id, L, Now(), bMade); P->SpecFor = [](const std::string& W) { return *FindCar(W); }; P->Tip = [this](const std::string& T) { Tips.push_back(T); }; P->OnWorld = [this](const WorldNow&, bool) { Worlds_++; }; P->Enter({&Map, &Car, Road.get(), &Cops, &Door}); P->Tell("Player " + std::to_string(Id), Spec); if (bMade) { WorldNow W; W.Map = "here"; P->SetWorld(W); } }
	void Frame(bool bDrives)
	{
		for (int K = 0; K < 4; K++)
		{
			if (bDrives) { for (const RoadLine& R : Map.Lines()) if (Self->At >= R.From && Self->At < R.From + R.Count) { In = Self->Next(Car, Map, R); break; } } else { In = {}; In.bHandbrake = true; } Car.Hit = 0; Car.Step(In); if (P) P->Before(StepTime); std::vector<const CarPhysics*> Them; for (const auto& U : Cops.H->Units) Them.push_back(&U->Car); Road->Company = Them; Road->Step(StepTime, Car);
			if (Cops.Step(StepTime)) { Freed++; Car.PutAt(Map.OnRoad(400, 1)); } if (P) P->After(); Door.Step(StepTime, Car.Vel.Length());
		}
		if (P) P->Send(Now(), Me);
	}
};
// A full room: ten players and one more, who finds no place. Everybody sees everybody, and nobody is parked in somebody else.
static void Ten(const RideMap& Map)
{
	Net_ N; std::vector<std::unique_ptr<Player>> All; const int Many = Party::Most + 1; const char* Use = FindCar("m4") ? "m4" : "gt2rs"; for (int I = 0; I < Many; I++) All.push_back(std::make_unique<Player>(PeerId(I + 1), N, Map, Use, 300 + I * 5));
	const auto Run = [&](double Seconds) { for (const double End = Real + Seconds; Real < End;) { Real += 1 / 60.; std::vector<Net_::Letter> Now; for (size_t K = 0; K < N.Way.size();) if (N.Way[K].At <= Real) { Now.push_back(std::move(N.Way[K])); N.Way[K] = std::move(N.Way.back()); N.Way.pop_back(); } else K++; std::sort(Now.begin(), Now.end(), [](const auto& A, const auto& Z) { return A.At < Z.At; }); for (const auto& M : Now) if (Player& To = *All[M.To - 1]; To.P) To.P->Heard(M.From, M.B, To.Now()); for (const auto& P : All) if (P->P) P->Frame(P->Id == 2); } };
	for (int A = 0; A < Many; A++) { All[size_t(A)]->Open(A == 0, Use); for (int O = 0; O < A; O++) { All[size_t(O)]->P->Met(PeerId(A + 1)); All[size_t(A)]->P->Met(PeerId(O + 1)); } Run(.3); } Run(2);
	int Seen = 0; for (int A = 0; A < Party::Most; A++) { const auto& P = All[size_t(A)]->P; int Sees = 0; for (const auto& F : P->All()) Sees += F->Visible(); Seen += Sees == Party::Most - 1; Must(P->HostId() == 1 && int(P->All().size()) == Party::Most - 1 && !P->Find(PeerId(Many)), "ten in a room and no more", A); }
	Must(Seen == Party::Most, "all ten see each other", Seen); const Place Free = All[3]->P->Slot({All[0]->Car.Pos.X, All[0]->Car.Pos.Z, 0}); double Near = 1e9; for (const auto& F : All[3]->P->All()) Near = std::min(Near, std::hypot(F->Car->Pos.X - Free.X, F->Car->Pos.Z - Free.Z)); Must(Near > 5.9, "a free place for a newcomer among ten", Near);
	const double Bytes = All[0]->P->Sent; Run(5); std::printf("ten players: the host sends %.0f kB/s\n", (All[0]->P->Sent - Bytes) / 5000);
}
// Three computers over plain UDP that loses a fifth of everything: the third one only knows the address of the second.
static void Meshes()
{
	struct Bag { double At; Address From, To; std::vector<uint8_t> B; }; std::vector<Bag> Way; double T = 0; std::map<Address, Mesh*> At; std::vector<std::unique_ptr<Mesh>> M; std::vector<std::vector<std::vector<int>>> In(3, std::vector<std::vector<int>>(4)); int Met = 0, Lost = 0, Quick = 0;
	for (int I = 0; I < 3; I++) { const Address Mine = 1000 + Address(I); M.push_back(std::make_unique<Mesh>(PeerId(I + 1), "ABC234", [&, Mine](Address To, std::span<const uint8_t> B) { if (Luck() > .2) Way.push_back({T + .02 + Luck() * .06, Mine, To, {B.begin(), B.end()}}); })); At[Mine] = M.back().get(); M.back()->Met = [&](PeerId) { Met++; }; M.back()->Lost = [&](PeerId) { Lost++; }; M.back()->Heard = [&, I](PeerId From, std::span<const uint8_t> B) { if (B.size() == 2) In[size_t(I)][From].push_back(B[0] | B[1] << 8); else Quick++; }; }
	M[1]->Try(1000); M[2]->Try(1001); int Sent = 0; const auto Go = [&](double S, bool bSay) { for (const double End = T + S; T < End; T += .016) { auto Now = std::move(Way); Way.clear(); for (auto& B : Now) if (B.At <= T) { if (const auto X = At.find(B.To); X != At.end()) X->second->Caught(B.From, B.B); } else Way.push_back(std::move(B)); for (auto& [A, X] : At) X->Step(T); if (bSay && Sent < 300) { const uint8_t B[] = {uint8_t(Sent & 255), uint8_t(Sent >> 8)}; for (int I = 0; I < 3; I++) for (int O = 0; O < 3; O++) if (O != I) { M[size_t(I)]->Send(PeerId(O + 1), B, true); const uint8_t Q[] = {1, 2, 3}; M[size_t(I)]->Send(PeerId(O + 1), Q, false); } Sent++; } } };
	Go(6, false); Must(Met == 6, "everybody has met everybody", Met); Go(12, true); bool bAll = true; for (int I = 0; I < 3; I++) for (int O = 0; O < 3; O++) if (O != I) { const auto& L = In[size_t(I)][size_t(O + 1)]; bAll &= L.size() == 300; for (size_t K = 0; K < L.size(); K++) bAll &= L[K] == int(K); } Must(bAll, "everything, once and in order"); Must(Quick > 1200, "the quick ones", Quick); M[0]->Goodbye(); At.erase(1000); Go(1, false); Must(Lost == 2, "goodbye", Lost);
}
// Somebody drinks, smokes, throws the bottle and shows their money, and a friend's computer goes along with it, told five times a second, a tenth of a second late.
static void Hands()
{
	Habits Mine, Theirs; Mine.Has.Cash = 3200; Mine.Has.Beer_ = {{1, 1, false, true}, {2, 1, false, true}}; Mine.Has.Cigarettes = 5; Mine.Has.Joints = 2; std::deque<std::pair<double, std::vector<uint8_t>>> Way; const Gaze Eyes{{3, 1.7, -4}, .6, -.1}; const auto Ground = [](double, double) { return 0.; }; double T = 0, Said = -9, Apart = 0, Level = 0; int Was = 0, Same = 0, All = 0, Bad = 0; std::vector<Frame3> Late;
	const auto Go = [&](double Seconds, HabitInput In) { for (int K = 0; K < int(Seconds * 60); K++) { for (int J = 0; J < 4; J++) { Mine.Step(In, Eyes, {}, Ground, {}); In.bBeer = In.bSmoke = In.bJoint = In.bThrow = In.bMoney = false; } T += 1 / 60.; const auto B = Mine.Share(In.bUse); if (B[0] != Was || T - Said > .2) { Way.push_back({T + .1, B}); Said = T; Was = B[0]; } while (!Way.empty() && Way.front().first <= T) { Bad += !Theirs.Follow(Way.front().second); Way.pop_front(); }
		HabitInput Go_; Go_.bUse = Theirs.bUses; for (int J = 0; J < 4; J++) Theirs.Step(Go_, Eyes, {}, Ground, {}); All++; if (Mine.Now() == Theirs.Now()) { Same++; if (Mine.S.bBottle && Theirs.S.bBottle) { Apart = std::max(Apart, (Mine.S.Bottle.At - Theirs.S.Bottle.At).Length()); Level = std::max(Level, std::abs(Mine.S.Level - Theirs.S.Level)); } } } };
	HabitInput A; A.bBeer = true; Go(3, A); HabitInput U; U.bUse = true; Go(4, U); Go(2, {}); Must(Theirs.S.bBottle && Theirs.S.Brand == Mine.S.Brand, "their bottle"); A = {}; A.bThrow = true; Go(2, A); const auto Broke = [](const Habits& H) { return std::count(H.Heard.begin(), H.Heard.end(), HabitSound::Smash); }; Must(Mine.Lying.size() == Theirs.Lying.size() && Broke(Mine) == 1 && Broke(Theirs) == 1, "a thrown bottle breaks for both", double(Broke(Theirs)));
	A = {}; A.bSmoke = true; Go(7, A); Go(2.5, U); Go(2, {}); Must(Theirs.S.bCigarette && Theirs.S.Ember > 0 && Theirs.Air.Puffs.size() > 10, "their cigarette", double(Theirs.Air.Puffs.size())); Must(std::abs(Mine.S.Tobacco - Theirs.S.Tobacco) < .003, "how long it is", Mine.S.Tobacco - Theirs.S.Tobacco); A = {}; A.bThrow = true; Go(3, A); Must(Theirs.Free(), "nothing left in the hand"); A = {}; A.bMoney = true; Go(3, A); Must(Theirs.S.Money.size() == Mine.S.Money.size() && Theirs.S.Money.size() > 20, "their money", double(Theirs.S.Money.size()));
	std::printf("hands: the same movement %d of %d pictures, bottle %.2f m apart at most, level %.3f, %zu bytes\n", Same, All, Apart, Level, Mine.Share(false).size()); Must(Same > All * .9 && Level < .03 && !Bad, "goes along", Same);
	Poser P(Man()); Walk(P, {.3, 1.2, 0, 0}, 1); Frame3 B; B.At = {10, 2, 5}; const double Y = 1.1; B.Right = {std::cos(Y), 0, -std::sin(Y)}; B.Out = {std::sin(Y), 0, std::cos(Y)}; const Frame3 E = EyesIn(P, .3); const Gaze G = GazeOf(B, E); Must(std::abs(std::remainder(G.Yaw - Y, 2 * Pi)) < 1e-9 && std::abs(G.Pitch - .3) < 1e-9 && std::abs(G.Roll) < 1e-9, "their gaze", G.Pitch); const Frame3 W = InWorld(G, Mine.S.Bottle); Must((W.At - B.Of(E.Of(Mine.S.Bottle.At))).Length() < 1e-9, "one measure"); HandGoal R = HandOn({{.1, -.2, -.35}}, Holds::Bottle, true); ArmsUp(P, {}, R, E); Must((P.S.At[size_t(Joint::HandR)] - E.Of(R.Wrist)).Length() < .02, "the hand is there", (P.S.At[size_t(Joint::HandR)] - E.Of(R.Wrist)).Length());
	for (int K = 0; K < 50000; K++) { auto X = Mine.Share(true); for (int J = 0; J < 3; J++) X[size_t(Luck() * double(X.size()))] = uint8_t(Luck() * 256); if (K % 5 == 0) X.resize(size_t(Luck() * double(X.size()))); if (Theirs.Follow(X)) Theirs.Step({}, Eyes, {}, Ground, {}); }
}
static double Comes(const RideMap& Map, bool bFriends) // how fast a friend's car comes along here, whose dial says 80 metres a second and whose computer stutters: five pictures of 50 ms, then one of 300
{
	CarPhysics C(*FindCar("gt2rs"), Map); Puppet P; double Drove = 0, There = 0, Here = 0, From = 0, At = 0; int K = 0;
	while (Here < 20) { while (There <= Here) { const double Took = K++ % 6 == 5 ? .3 : .05; There += Took; Drove += 80 * TimeThatCounts(Took, bFriends); P.Take(C, {0, 0, -Drove}, {}, {0, 0, -80}, {}, .04, false); } for (int I = 0; I < 4; I++) P.Step(C, StepTime); Here += 4 * StepTime; if (From == 0 && Here > 5) { From = Here; At = C.Pos.Z; } }
	return (At - C.Pos.Z) / (Here - From);
}
int main(int C, char** V)
{
	Hands();
	Meshes();
	std::ifstream F(V[1], std::ios::binary); std::vector<char> B((std::istreambuf_iterator<char>(F)), {}); RideMap Map; if (!Map.Read(reinterpret_cast<const uint8_t*>(B.data()), B.size())) return 2; const double Long = C > 2 ? std::atof(V[2]) : 1;
	{ const double Was = Comes(Map, false), Is = Comes(Map, true); std::printf("a friend at 180 mph whose computer stutters comes along at %.0f mph, before %.0f\n", Is / 80 * 180, Was / 80 * 180); Must(std::abs(Is - 80) < 2, "as fast as it drives", Is); Must(Was < 60, "the test has the trouble in it", Was); }
	Net_ N; std::vector<std::unique_ptr<Player>> All; const char* const Kinds[] = {"gt2rs", "m4", "trackhawk", "nismo"}; const char* Use[4]; for (int I = 0; I < 4; I++) { Use[I] = FindCar(Kinds[I]) ? Kinds[I] : "gt2rs"; All.push_back(std::make_unique<Player>(I + 1, N, Map, Use[I], 400 + (3 - I) * 5)); } bool bDrives[4] = {true, true, true, true};
	const auto Run = [&](double Seconds, auto Each) { for (const double End = Real + Seconds * Long; Real < End;) { Real += 1 / 60.; std::vector<Net_::Letter> Now; for (size_t K = 0; K < N.Way.size();) if (N.Way[K].At <= Real) { Now.push_back(std::move(N.Way[K])); N.Way[K] = std::move(N.Way.back()); N.Way.pop_back(); } else K++; std::sort(Now.begin(), Now.end(), [](const auto& A, const auto& Z) { return A.At < Z.At; });
		for (const auto& M : Now) if (Player& To = *All[M.To - 1]; To.P) To.P->Heard(M.From, M.B, To.Now()); for (size_t I = 0; I < All.size(); I++) All[I]->Frame(bDrives[I]); Each(); } };
	const auto Meets = [&](size_t A) { for (size_t O = 0; O < All.size(); O++) if (O != A && All[O]->P) { All[O]->P->Met(All[A]->Id); All[A]->P->Met(All[O]->Id); } };

	All[0]->Open(true, Use[0]); Run(2, [] {}); for (size_t K : {1, 2}) { All[K]->Open(false, Use[K]); Meets(K); Run(2 / Long, [] {}); } All[3]->Open(false, Use[3]); Meets(3); Run(3 / Long, [] {});
	for (const auto& P : All) { Must(P->P->Host() == (P->Id == 1) && P->P->HostId() == 1, "who is the host", double(P->Id)); Must(P->P->Cars().size() == 3, "all four see each other", double(P->P->Cars().size())); Must(P->Road->Leads() == (P->Id == 1), "whose traffic it is"); Must(P->P->World().Map == "here", "the world"); Must(P->Id == 1 || P->Worlds_ >= 1, "told of the world"); }
	Must(All[1]->P->Find(1)->Name == "Player 1" && All[1]->P->Find(4)->Car->S.Id == Use[3], "names and cars");
	{ int Got[4][4]{}; for (const auto& P : All) P->P->OnVoice = [&Got, I = P->Id - 1](Friend& Who, std::span<const uint8_t> What) { if (What.size() == 60 && What[0] == 7) Got[I][Who.Id - 1]++; }; const std::vector<uint8_t> Word(60, 7); for (int K = 0; K < 50; K++) { for (const auto& P : All) P->P->Talk(Word, P->Now()); Run(.05 / Long, [] {}); } Run(.5 / Long, [] {}); int Least = 50; for (int Ear = 0; Ear < 4; Ear++) for (int Mouth = 0; Mouth < 4; Mouth++) if (Ear != Mouth) Least = std::min(Least, Got[Ear][Mouth]); Must(Least > 35, "everybody hears everybody, however far apart their clocks are", Least); for (const auto& P : All) P->P->OnVoice = nullptr; }

	// Everybody drives: how far is each car from where it really is, and does its picture move evenly?
	std::vector<double> Away, Jerk, Cars_; int Seen_ = 0, Missing = 0; int Tick_ = 0; std::map<std::pair<PeerId, PeerId>, Vec> Last;
	const auto Compare = [&] { Tick_++; for (const auto& P : All) if (P->P) for (const auto& O : P->P->All()) if (O->Visible()) { Away.push_back((O->Car->Pos - All[O->Id - 1]->Car.Pos).Length()); Vec& L = Last[{P->Id, O->Id}]; const Vec Step_ = O->Car->Pos - O->Car->PrevPos; if (L.X != 0) Jerk.push_back((Step_ - L).Length() * 240); L = Step_; }
		if (Tick_ % 20) return; const Player* Boss = nullptr; for (const auto& P : All) if (P->P && P->P->Host()) Boss = P.get(); if (Boss) for (const auto& P : All) if (P->P && P.get() != Boss) for (const auto& D : Boss->Road->List) if (std::hypot(D->X - P->Car.Pos.X, D->Z - P->Car.Pos.Z) < 300) { const auto H = std::find_if(P->Road->List.begin(), P->Road->List.end(), [&](const auto& X) { return X->Id == D->Id; }); if (H == P->Road->List.end()) Missing++; else { Seen_++; Cars_.push_back(std::hypot((*H)->X - D->X, (*H)->Z - D->Z)); } } };
	const auto At = [](std::vector<double>& X, double Q) { if (X.empty()) return -1.; std::sort(X.begin(), X.end()); return X[size_t(Q * double(X.size() - 1))]; };
	const double Bytes = All[0]->P->Sent; Run(20, Compare); std::printf("friends' cars: half within %.2f m, 99 of 100 within %.2f m, speed changes by %.2f m/s at most in 99 of 100 steps\ntraffic near guests: %d the same, %d missing; half within %.2f m, 95 of 100 within %.2f m\nthe host sends %.0f kB/s to three friends\n", At(Away, .5), At(Away, .99), At(Jerk, .99), Seen_, Missing, At(Cars_, .5), At(Cars_, .95), (All[0]->P->Sent - Bytes) / 20 / Long / 1000);
	Must(At(Away, .5) < .4 && At(Away, .99) < 1.2, "where friends are", At(Away, .99)); Must(Seen_ > 100 * Long && Missing < Seen_ * .04, "the same traffic", Missing); Must(At(Cars_, .5) < .5 && At(Cars_, .95) < 3, "where it is", At(Cars_, .95));

	// Somebody who is not the host runs into the traffic: the host's car has to be thrown as well.
	{ Player& G = *All[2]; double Most = 0; int Hits = 0; for (int K = 0; K < 6 && !Hits; K++) { const Driver* D = nullptr; for (const auto& X : G.Road->List) if (!X->Off && Traffic::All()[size_t(X->Kind)].bHeavy == false && X->V > 5) { D = X.get(); break; } if (!D) { Run(1, [] {}); continue; } const int Id = D->Id; const Vec Fwd{-std::sin(D->Yaw), 0, -std::cos(D->Yaw)}; G.Car.PutAt({D->X - Fwd.X * 9, D->Z - Fwd.Z * 9, D->Yaw}); G.Car.Vel = Fwd * (D->V + 16); bDrives[2] = false; Run(1.2 / Long, [&] { for (const auto& X : All[0]->Road->List) if (X->Id == Id && X->Off) { Hits++; Most = std::max(Most, std::hypot(X->Off->Vx, X->Off->Vz)); } }); } Must(Hits > 0, "the host's car did not feel it"); }

	// The police: after player 2, who stops and is arrested; the host only watches.
	for (bool& b : bDrives) b = false; Run(5 / Long, [] {}); for (const auto& P : All) P->Cops.H->Clear(); bDrives[1] = true; All[0]->Cops.H->bNotice = false; Must(All[3]->Cops.Led() && !All[0]->Cops.Led(), "whose police it is"); All[1]->P->Say(Said::Theft); std::vector<double> Cops; int Units = 0; bool bSeen = false, bHeld = false; double Dark = 0; bool bStop = false; const double Begin = Real; const int Free1 = All[0]->Freed, Free3 = All[2]->Freed, Free2 = All[1]->Freed; std::map<std::string, int> Heads;
	Run(60 / Long, [&] { const auto& H = *All[0]->Cops.H; for (const auto& P : All) if (P->Id != 1) for (const auto& U : H.Units) { const auto X = std::find_if(P->Cops.H->Units.begin(), P->Cops.H->Units.end(), [&](const auto& Q) { return Q->Id == U->Id; }); if (X != P->Cops.H->Units.end()) { Cops.push_back(((*X)->Car.Pos - U->Car.Pos).Length()); Units++; } } Heads[All[1]->Cops.Says().Head]++; bSeen |= All[1]->Cops.Says().Head == "Police chase"; bHeld |= All[1]->Cops.Held(); Dark = std::max(Dark, All[1]->Cops.Dark); if (!bStop && Real - Begin > 12) { bStop = true; bDrives[1] = false; } });
	std::printf("police: %d pictures compared, half within %.2f m, 95 of 100 within %.2f m\n", Units, At(Cops, .5), At(Cops, .95)); Must(Units > 500 && At(Cops, .5) < .5 && At(Cops, .95) < 4, "the same police", At(Cops, .95)); Must(bSeen, "player 2 knows of the chase"); Must(bHeld && All[1]->Freed == Free2 + 1 && Dark >= 1, "arrested and let go", All[1]->Freed); Must(All[0]->Freed == Free1 && All[2]->Freed == Free3, "nobody else was", (All[0]->Freed - Free1) * 10 + All[2]->Freed - Free3); for (const auto& [H, K] : Heads) std::printf("  \"%s\" %d", H.c_str(), K); std::printf("  before: %d %d %d\n", Free1, Free2, Free3);

	// Doors, feet and a lift. Player 4 opens player 3's door on the right; everybody has to see it open, the owner first.
	Run(1 / Long, [] {}); { Friend* T = All[3]->P->Find(3); Must(T && T->Door.Of, "a car with doors"); T->Door.Open(1, false); Run(2 / Long, [] {}); Must(All[2]->Door.Share(1) > .9, "their own door", All[2]->Door.Share(1)); Must(All[0]->P->Find(3)->Door.Share(1) > .9, "seen by a third", All[0]->P->Find(3)->Door.Share(1)); All[2]->Door.Shut(1); Run(2 / Long, [] {}); Must(All[3]->P->Find(3)->Door.Share(1) < .1, "shut again", All[3]->P->Find(3)->Door.Share(1)); }
	{ auto& M = All[3]->Me; M.bWalks = true; M.Feet.What = Doing::Walking; M.Feet.Hand = 6; M.Feet.X = 5; double T0 = Real, Off_ = 0; Run(2 / Long, [&] { M.Feet.X = float(5 + (Real - T0) * 1.5); if (Real - T0 > 1) { const Friend* W = All[0]->P->Find(4); Off_ = std::max(Off_, std::abs(double(W->Shown(All[0]->Now()).X) - double(M.Feet.X))); Must(W->bWalks && W->Feet.Hand == 6, "on foot"); } }); Must(Off_ < .4, "where they walk", Off_); M.InCar = All[3]->P->Find(3)->Nr; Run(1 / Long, [] {}); Must(All[0]->P->Find(4)->Rides == 3, "along with player 3"); bool bTaken = false; for (const NearCar& K : All[0]->P->Cars()) if (K.Id == All[0]->P->Find(3)->Nr) bTaken = K.Taken == 2; Must(bTaken, "that seat is taken"); M = {}; }

	// Music: whoever sits in the car or stands near it gets it, somebody far away does not have to.
	{ Player& Dj = *All[2]; int Got[4]{}; double Loud = 0; for (const auto& P : All) P->P->OnMusic = [&Got, &Loud, I = P->Id - 1](Friend& Who, std::span<const uint8_t> What) { if (Who.Id == 3 && What.size() == 245 && What[7] == 9) { Got[I]++; Loud = Who.Loud; } }; All[0]->Car.PutAt(Map.OnRoad(2600, 1)); const Vec D = Dj.Car.Pos; All[1]->Car.PutAt({D.X + 12, D.Z, 0}); bDrives[0] = bDrives[1] = bDrives[2] = false; Dj.Me.Window = .5; All[3]->Me.bWalks = true; All[3]->Me.InCar = All[3]->P->Find(3)->Nr; Run(1 / Long, [] {}); const std::vector<uint8_t> Piece(245, 9); Must(Dj.P->Near(), "somebody listens"); int Sent = 0; Run(2 / Long, [&] { Dj.P->Play(.75, Piece); Sent++; }); Run(.5 / Long, [] {}); Must(Got[1] > Sent * .85 && Got[3] > Sent * .85, "those who can hear it", Got[1] * 1000 + Got[3]); Must(Got[0] == 0, "and nobody else", Got[0]); Must(std::abs(Loud - .75) < .01 && std::abs(All[1]->P->Find(3)->Last.Window - .5) < .01, "how loud, and their window", Loud); All[3]->Me.bWalks = false; All[3]->Me.InCar = 0; }

	// Next to a friend.
	{ double Speed = 0; const auto S = All[2]->P->Beside(*All[2]->P->Find(1), Speed); Must(S.has_value(), "a place beside a friend"); if (S) { const double D = std::hypot(S->X - All[0]->Car.Pos.X, S->Z - All[0]->Car.Pos.Z); Must(D > 3 && D < 140, "how far from them", D); } }

	// A song played in the casino is known as such, and as the car's own again afterwards.
	for (const bool bHouse : {true, false}) { All[0]->P->Film("", 0, false, .6, bHouse); Run(.5 / Long, [] {}); const Friend* F = All[2]->P->Find(1); Must(F && F->bHouse == bHouse && !F->bFilm, "music in the casino", bHouse); } All[0]->P->Film("dQw4w9WgXcQ", 12, true, .6, true); Run(.5 / Long, [] {}); { const Friend* F = All[2]->P->Find(1); Must(F && F->bHouse && F->bFilm && F->Film == "dQw4w9WgXcQ", "a video in the casino"); }

	// The host closes the game: player 2 has been here longest of the rest, and goes on with the same cars on the road.
	for (bool& b : bDrives) b = true; for (const auto& P : All) { P->Self = std::make_unique<AutoDrive>(Map.Road(P->Car.Pos.X, P->Car.Pos.Z).Index, 1, 1); P->Self->Fastest = 34; } Run(4 / Long, [] {}); std::vector<int> Had; for (const auto& D : All[1]->Road->List) if (std::hypot(D->X - All[1]->Car.Pos.X, D->Z - All[1]->Car.Pos.Z) < 400) Had.push_back(D->Id);
	All[0]->P.reset(); N.bCut[1] = true; Run(1.5 / Long, [] {}); size_t Still = 0; for (int Id : Had) Still += std::any_of(All[1]->Road->List.begin(), All[1]->Road->List.end(), [Id](const auto& D) { return D->Id == Id; }); Must(All[1]->P->Host() && All[2]->P->HostId() == 2 && All[3]->P->HostId() == 2, "the next host"); Must(Had.size() > 2 && Still * 10 >= Had.size() * 8, "the same cars", double(Still)); std::printf("the host left: %zu of %zu vehicles stayed\n", Still, Had.size());
	// The next one only falls silent, and comes back.
	N.bCut[2] = true; Run(5 / Long, [] {}); Must(All[2]->P->Host() && All[3]->P->HostId() == 3, "a host who fell asleep"); N.bCut[2] = false; Run(2 / Long, [] {}); Must(All[1]->P->Host() && !All[2]->P->Host() && All[3]->P->HostId() == 2, "is host again");
	// Another map: nobody is seen until they have arrived.
	{ WorldNow W = All[1]->P->World(); W.Map = "there"; const uint16_t Was = W.Trip; All[1]->P->SetWorld(W); Run(1 / Long, [] {}); Must(All[2]->P->World().Map == "there" && All[2]->P->World().Trip == uint16_t(Was + 1), "told of the journey"); }

	Ten(Map);
	// Rubbish and broken messages.
	for (int K = 0; K < 200000; K++) { std::vector<uint8_t> X; if (K & 1) { X.resize(size_t(Luck() * 120)); for (uint8_t& b : X) b = uint8_t(Luck() * 256); if (!X.empty()) X[0] = uint8_t(Luck() * 16); } else { CarNow Q = CarNow::Of(All[1]->Car); Q.T = All[1]->Now(); X = Q.Pack(); X[size_t(Luck() * double(X.size()))] ^= uint8_t(1 << int(Luck() * 8)); if (K % 6 == 0) X.resize(size_t(Luck() * double(X.size()))); } if (!X.empty() && X[0] == uint8_t(Mail::Bye)) continue; All[2]->P->Heard(2, X, All[2]->Now()); } Run(1 / Long, [] {}); Must(std::isfinite(All[2]->Car.Pos.X + All[2]->P->Find(2)->Car->Pos.X), "still in one piece");
	Must(CleanCode(" ab-c2o0 3xyz") == "ABC23X" && NewCode(12345).size() == 6 && CleanCode(NewCode(98765432)) == NewCode(98765432), "room codes"); Must(CleanName("  Jo\n  hn\x01  ") == "Jo hn", "names");
	{ // the host's computer says nothing for eight seconds: with the others no car gathers speed without end, and none shoots to its place when it is heard of again
		auto Host = Traffic::For(Map, Luck), Mine = Traffic::For(Map, Luck); Mine->Lead(false); CarPhysics Car(Cars()[0].Fitted({}), Map); Car.PutAt(Map.OnRoad(400, 1)); double Top = 0, Move = 0; std::map<int, std::pair<double, double>> Was;
		for (int I = 0; I < 120 * 30; I++) { const double T = I / 120.; Host->Step(1 / 120., Car, false); if (I % 12 == 0 && (T < 12 || T > 20)) Mine->Hear(Host->Near_(Car.Pos.X, Car.Pos.Z, 900), .03); Mine->Step(1 / 120., Car, false); for (const auto& D : Mine->List) { Top = std::max(Top, D->V); if (const auto W = Was.find(D->Id); W != Was.end()) if (const double V_ = std::hypot(D->X - W->second.first, D->Z - W->second.second) * 120; V_ < 2400) Move = std::max(Move, V_); Was[D->Id] = {D->X, D->Z}; } }
		Must(Mine->List.size() > 20, "traffic with a friend", double(Mine->List.size())); Must(Top < 43, "a car gathers speed while the host is silent", Top); Must(Move < 56, "a car shoots past to where the host has it", Move);
	}
	std::printf("%d checks, %d wrong\n", Checks, Wrong); return Wrong ? 1 : 0;
}
