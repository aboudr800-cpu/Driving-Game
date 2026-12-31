// Car shows between players in the real room (Net/Party), over lines that are slow, lose messages and mix them up, every computer with a clock of its own.
//   g++ -std=c++20 -O2 -ffp-contract=off -Iunreal/Source/ForARide unreal/Tests/Show.cpp <Net, Police, Driving, Foot> -o show && ./show unreal/Data/highway.ride
#include <algorithm>
#include <cstdio>
#include <fstream>
#include <iterator>
#include "Net/Show.h"
using namespace Ride; using Stage = CarShow::Stage;
static int Wrong = 0, Checks = 0; static void Must(bool B, const std::string& What, double V = 0) { Checks++; if (!B) { Wrong++; std::printf("  WRONG %s: %g\n", What.c_str(), V); } }
static uint32_t Seed = 7; static double Luck() { Seed = Seed * 1664525u + 1013904223u; return Seed / 4294967296.; }
struct Player;
struct Room { struct Letter { double At; PeerId From, To; std::vector<uint8_t> B; }; std::vector<Letter> Way; std::map<std::pair<PeerId, PeerId>, double> Order; double Real = 0; const RideMap& Map; std::vector<std::unique_ptr<Player>> All; Room(const RideMap& M, const std::vector<double>& At); void Run(double Seconds); void Join(double At); Player& operator[](size_t K) { return *All[K]; } };
struct Line_ : Carrier { Room& R; PeerId Me; Line_(Room& Of, PeerId I) : R(Of), Me(I) {} void Send(PeerId To, std::span<const uint8_t> B, bool bSure) override { double At = R.Real + .04 + Luck() * .03; if (bSure) { double& L = R.Order[{Me, To}]; if (Luck() < .05) At += .15; At = L = std::max(L + 1e-9, At); } else if (Luck() < .05) return; R.Way.push_back({At, Me, To, {B.begin(), B.end()}}); } };
struct Player
{
	PeerId Id; Room& In; Line_ L; double Off; CarPhysics Car; std::unique_ptr<Party> P; CarShow S; CarShow::Me_ Me; std::vector<std::string> Tips; double Cash = 0; int Trophies = 0; bool bHere = true, bDrives = false;
	Player(PeerId I, Room& Of, double At) : Id(I), In(Of), L(Of, I), Off(double(I) * 1234.5), Car(*FindCar(std::array{"gt2rs", "m4", "trackhawk", "nismo", "svj"}[(I - 1) % 5]), Of.Map)
	{
		const RoadPoint& Q = Of.Map.Points()[3000]; Car.Launch({double(Q.X) - Q.Dz * 3.2 - Q.Dx * At, double(Q.Z) + Q.Dx * 3.2 - Q.Dz * At, std::atan2(-double(Q.Dx), -double(Q.Dz))}, 0); P = std::make_unique<Party>(I, L, Now(), I == 1); P->SpecFor = [](const std::string& W) { return *FindCar(W); }; P->Enter({&Of.Map, &Car, nullptr, nullptr, nullptr}); P->Tell("Player " + std::to_string(I), Car.S.Id); if (I == 1) { WorldNow W; W.Map = "here"; P->SetWorld(W); }
		S.Clock = [this] { return Now(); }; S.Pay = [this](double D) { Cash += D; }; S.Won = [this](const std::string&, const std::string&, int) { Trophies++; }; S.Tip = [this](const std::string& T) { Tips.push_back(T); }; S.Enter(P.get()); Me.bFoot = true;
	}
	double Now() const { return In.Real + Off; }
	void To(const CarPhysics& C) { Me.Feet = C.Pos + C.Right * (C.S.Width / 2 + .8); const Vec D = C.Pos - Me.Feet; Me.Look = std::atan2(-D.X, -D.Z); }
	void Frame(double X, double Dt) { Input I; I.bHandbrake = !bDrives; I.Throttle = bDrives ? 1 : 0; for (int K = 0; K < 4; K++) { Car.Step(I); P->Before(StepTime); P->After(); } Me.Car = &Car; if (X < 0) Me.Feet = Car.Pos; S.Tick(Me); Party::Mine_ M; P->Send(Now(), M); (void)Dt; }
};
Room::Room(const RideMap& M, const std::vector<double>& At) : Map(M) { for (const double A : At) Join(A); Run(2); }
void Room::Join(double At) { All.push_back(std::make_unique<Player>(PeerId(All.size() + 1), *this, At)); Player& N = *All.back(); N.To(N.Car); for (auto& A : All) if (A->Id != N.Id && A->bHere) { A->P->Met(N.Id); N.P->Met(A->Id); } }
void Room::Run(double Seconds) { for (const double Stop = Real + Seconds; Real < Stop;) { Real += 1 / 60.; std::vector<Letter> Now_; for (size_t K = 0; K < Way.size();) if (Way[K].At <= Real) { Now_.push_back(std::move(Way[K])); Way[K] = std::move(Way.back()); Way.pop_back(); } else K++; std::sort(Now_.begin(), Now_.end(), [](const auto& A, const auto& B) { return A.At < B.At; }); for (const Letter& M : Now_) if (Player& To = *All[size_t(M.To - 1)]; To.bHere) To.P->Heard(M.From, M.B, To.Now()); for (auto& A : All) if (A->bHere) A->Frame(0, 1 / 60.); } }
static std::string Is(const Room& R) { std::string T; for (const auto& A : R.All) T += "igvo"[int(A->S.Now())]; return T; }

int main(int C, char** V)
{
	if (C < 2) return 2; RideMap Hw; { std::ifstream F(V[1], std::ios::binary); std::vector<char> B((std::istreambuf_iterator<char>(F)), {}); if (!Hw.Read(reinterpret_cast<const uint8_t*>(B.data()), B.size())) return 2; }
	{ // four, three of them vote for the second one
		Room R(Hw, {0, 8, 16, 24}); Must(R[0].S.Offer() == "Open a car show", "no show to open: " + R[0].S.Offer()); R[0].S.Key(); R.Run(1); Must(Is(R) == "gggg", "not everybody hears of it, " + Is(R)); Must(R[3].S.List().size() == 4 && R[3].S.Offer().empty(), "who is in it", double(R[3].S.List().size()));
		R[0].S.Key(); R.Run(.5); Must(R[2].S.Theme() == 1 && R[2].S.Says().Head == "Best paint", "the theme"); R.Join(32); R.Run(3); Must(Is(R) == "ggggg" && R[1].S.List().size() == 5, "whoever comes later is in it too, " + Is(R)); R.Run(27); Must(Is(R) == "vvvvv", "the vote is open, " + Is(R));
		for (size_t K : {0u, 2u, 3u, 4u}) { R[K].To(R[1].Car); } R[1].To(R[0].Car); R.Run(.1); Must(R[2].S.Offer() == "Vote for Player 2", "whom one votes for: " + R[2].S.Offer()); R[2].Me.Look += Pi; R.Run(.1); Must(R[2].S.Offer().empty(), "one votes with one's back to it"); R[2].To(R[1].Car); R[4].To(R[4].Car); R.Run(.1); Must(R[4].S.Offer().empty(), "one votes for one's own car"); R[4].To(R[0].Car); R.Run(.1);
		for (auto& A : R.All) A->S.Key(); R.Run(.5); Must(R[3].S.Offer().empty() && R[3].S.MyVote() == 2, "the vote is kept"); int Votes = 0; for (const auto& E : R[3].S.List()) { Votes += E.Votes; Must(E.bVoted, "who has voted"); } Must(Votes == 0, "the votes are a secret", Votes); R[4].To(R[1].Car); R.Run(.1); Must(R[4].S.Offer() == "Rather vote for Player 2", "a second thought"); R[4].S.Key(); R.Run(4.5);
		Must(Is(R) == "ooooo", "it ends when all have voted, " + Is(R)); for (auto& A : R.All) { const auto& L = A->S.List(); const auto W = std::find_if(L.begin(), L.end(), [](const auto& E) { return E.Id == 2; }); Must(L.size() == 5 && W != L.end() && W->Votes == 4 && W->bWon, "the count, " + std::to_string(A->Id)); Must(A->Cash == (A->Id == 2 ? 1250 : 0), "the prize", A->Cash); } Must(R[1].Trophies == 1 && R[1].S.Says().Head == "You win" && R[0].S.Says().Head == "Player 2 wins", "what is told"); R.Run(16); Must(Is(R) == "iiiii", "it is over, " + Is(R)); Must(R[1].Cash == 1250, "paid twice", R[1].Cash);
		R[0].To(R[0].Car); R.Run(.1); Must(R[0].S.Offer().empty(), "another one at once"); R.Run(2); R.Real += 600; for (auto& A : R.All) A->P->Heard(0, {}, A->Now()); R.Run(3); Must(R[0].S.Offer() == "Open a car show", "none after the rest: " + R[0].S.Offer());
	}
	{ // two: one each, both get their share
		Room R(Hw, {0, 8}); R[1].S.Key(); R.Run(31); Must(Is(R) == "vv", "two are enough, " + Is(R)); R[0].To(R[1].Car); R[1].To(R[0].Car); R.Run(.1); R[0].S.Key(); R[1].S.Key(); R.Run(5); Must(R[0].Cash == 250 && R[1].Cash == 250 && R[0].S.Says().Head == "You and Player 2 win", "one each: " + R[0].S.Says().Head, R[0].Cash);
	}
	{ Room R(Hw, {0, 8, 16}); R[0].S.Key(); R[2].S.Key(); R.Run(1); Must(Is(R) == "ggg" && R[0].S.Judge() == 1 && R[1].S.Judge() == R[2].S.Judge() && R[2].S.Judge() == 1, "two who open one at once", double(R[1].S.Judge())); R.Run(31); R[1].To(R[0].Car); R.Run(.1); R[1].S.Key(); R.Run(1); Must(Is(R) == "vvv", "it waits for the others"); R[0].bHere = false; R[0].P.reset(); R.Run(1); Must(Is(R).substr(1) == "ii", "off when its opener leaves the room, " + Is(R)); }
	{ Room R(Hw, {0, 8, 16}); R[0].S.Key(); R.Run(31); R[2].bDrives = true; R.Run(12); Must(R[0].S.List().size() == 2, "whoever drives away is out", double(R[0].S.List().size())); R.Run(80); Must(R[0].S.Says().Head == "Nobody voted" && R[1].Cash == 0, "nobody voted: " + R[0].S.Says().Head); }
	{ Room R(Hw, {0, 300}); Must(R[0].S.Offer().empty(), "a show for one"); Room T(Hw, {0, 8, 400}); T[0].S.Key(); T.Run(1); Must(Is(T) == "ggi" && !T[2].Tips.empty() && T[2].Tips.size() == 1, "somebody far away is told once, and not in it, " + Is(T), double(T[2].Tips.size())); T[0].Me.bBusy = true; T.Run(.1); Must(T[0].S.Offer().empty(), "busy"); }
	{ Room R(Hw, {0, 8}); R[0].S.Key(); R.Run(1); for (int K = 0; K < 40000; K++) { std::vector<uint8_t> B{uint8_t(Mail::Show), uint8_t(1 + Luck() * 4)}; const int Long = int(Luck() * 90); for (int J = 0; J < Long; J++) B.push_back(uint8_t(Luck() < .4 ? 0 : Luck() * 256)); R[0].P->Heard(2, B, R[0].Now()); R[1].P->Heard(1, B, R[1].Now()); } R.Run(1); Must(R[0].Cash == 0 && R[0].S.List().size() <= 10, "nonsense on the line"); }
	std::printf("%d checks, %d wrong\n", Checks, Wrong); return Wrong != 0;
}
