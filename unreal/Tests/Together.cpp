//   compiled with all plain .cpp files; ./together unreal/Data/racepark.ride [strip | circuit | leave | words]
// Races at the park with friends: several computers, each with its own clock, over lines that are slow, lose messages and mix them up. Does everybody see the same race, agree who won, and does the money add up?
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include "Race/Meet.h"
using namespace Ride; using Stage = Meet::Stage;
static int Checks = 0, Wrong = 0; static void Must(bool bGood, const std::string& What, double Is = 0, double Of = 0) { Checks++; if (!bGood) { Wrong++; std::printf("  WRONG %s: %.3f %.3f\n", What.c_str(), Is, Of); } }
static uint32_t Seed = 7; static double Any() { Seed = Seed * 1664525u + 1013904223u; return Seed / 4294967296.; }

struct Player;
struct Room
{
	struct Letter { double At; PeerId From, To; std::vector<uint8_t> B; }; std::vector<Letter> Way; std::map<std::pair<PeerId, PeerId>, double> Order; double Real = 0; const RideMap& Map; std::vector<std::unique_ptr<Player>> All; double Bytes = 0;
	Room(const RideMap& M, const std::vector<std::pair<const char*, Place>>& Who); void Run(double Seconds, const std::function<bool()>& Until = {}); Player& operator[](size_t K) { return *All[K]; }
};
struct Line_ : Carrier { Room& R; PeerId Me; Line_(Room& Of, PeerId I) : R(Of), Me(I) {} void Send(PeerId To, std::span<const uint8_t> B, bool bSure) override { R.Bytes += double(B.size()); double At = R.Real + .03 + Any() * .04; if (bSure) { double& L = R.Order[{Me, To}]; if (Any() < .05) At += .15; At = L = std::max(L + 1e-9, At); } else if (Any() < .05) return; R.Way.push_back({At, Me, To, {B.begin(), B.end()}}); } };
struct Player
{
	PeerId Id; Room& In; Line_ L; double Off, Cash = 10000, First = 10000; CarPhysics Car; std::unique_ptr<Party> P; TrackDay Day; Records Board; Meet M; std::vector<std::string> Tips; bool bHere = true, bParked = false; std::unique_ptr<DragDriver> Feet; RoadNet Roads; Skill How; Luck Dice; std::unique_ptr<PoliceDriver> Hands; int Steps = 0; double GreenAt = 0, Skill_ = .8; Stage Was = Stage::Idle; std::string Name;
	Player(PeerId I, Room& Of, const char* Drives, const Place& At) : Id(I), In(Of), L(Of, I), Off(double(I) * 1234.5), Car(FindCar(Drives)->Fitted({}), Of.Map), Day(Of.Map), M(Of.Map, Day, uint32_t(I * 17)), Roads(Of.Map), Dice(uint32_t(I)), Name("Player " + std::to_string(I))
	{
		Car.PutAt(At); P = std::make_unique<Party>(I, L, Now(), I == 1); P->SpecFor = [](const std::string& W) { return FindCar(W)->Fitted({}); }; P->Enter({&Of.Map, &Car, nullptr, nullptr, nullptr}); P->Tell(Name, Drives); if (I == 1) { WorldNow W; W.Map = "Racepark"; P->SetWorld(W); }
		M.Car = &Car; M.bFree = true; M.Clock = [this] { return Now(); }; M.Pay = [this](double V) { Cash += V; Must(Cash > -1e-6, Name + " has never less than nothing", Cash); }; M.Put = [this](const Place& To) { Car.PutAt(To); P->Jump++; }; M.Tip = [this](const std::string& T) { Tips.push_back(T); }; M.Enter(P.get()); Day.bPro = true;
		How.Think = .05; How.Look = 4.4; How.Gates = 4; How.Margin = .6; How.Push = 1; How.Slip = 0; How.Line = .9; How.Grip = .88 + .02 * double(I); Hands = std::make_unique<PoliceDriver>(Car, Roads, How, [this] { return Dice.Any(); }); Hands->bFearless = true;
	}
	double Now() const { return In.Real + Off; } std::string Tip() const { return Tips.empty() ? "" : Tips.back(); }
	Input Drive()
	{
		Input Out; Out.bHandbrake = true; const Stage S = M.Now(); if (S != Was) { if (S == Stage::Lining) Feet = std::make_unique<DragDriver>(Skill_, uint32_t(Id * 5 + 1)); if (S == Stage::Laps || S == Stage::Racing) GreenAt = In.Real; Was = S; } static const DragRace None(true, false, false); if (bParked) return Out;
		if (S == Stage::Lining || S == Stage::Racing) return Feet->Drive(StepTime, Car, In.Map.LaneOf(Day.Run ? Day.Lane : AsideOf(Car, *In.Map.DragLine()) > 0), Day.Run && Day.Run->Lanes[1].bIn ? *Day.Run : None, 0); if (S == Stage::Result) { Out = {}; Out.Brake = Car.Speed() > 2 ? .5 : 0; Out.bHandbrake = Car.Speed() < 2; return Out; }
		if (S == Stage::Laps || S == Stage::Board) { if (Steps % 4 == 0) { std::vector<Person> List; const auto Add = [&](const CarPhysics& C) { Person Q; Q.X = C.Pos.X; Q.Y = C.Pos.Y; Q.Z = C.Pos.Z; Q.Vx = C.Vel.X; Q.Vz = C.Vel.Z; Q.Fx = C.Fwd.X; Q.Fz = C.Fwd.Z; Q.Length = C.S.Length; Q.Width = C.S.Width; Q.Who = &C; List.push_back(Q); }; for (const Meet::Rider* R : M.Shown()) Add(*R->Car); for (const auto& F : P->All()) if (F->Visible()) Add(*F->Car); Hands->Drive(StepTime * 4, List); } return Hands->State; } return Out;
	}
	void Frame() { M.Cash = Cash; for (int K = 0; K < 4; K++) { Steps++; Car.Hit = 0; Car.Step(Drive()); M.Before(); Day.Step(StepTime, Car, Board, Name, 1); M.Step(StepTime); P->Before(StepTime); P->After(); } P->Send(Now(), {}); }
};
Room::Room(const RideMap& M, const std::vector<std::pair<const char*, Place>>& Who) : Map(M) { for (size_t K = 0; K < Who.size(); K++) All.push_back(std::make_unique<Player>(PeerId(K + 1), *this, Who[K].first, Who[K].second)); for (auto& A : All) for (auto& B : All) if (A != B) A->P->Met(B->Id); Run(1.2); }
void Room::Run(double Seconds, const std::function<bool()>& Until)
{
	for (const double Stop = Real + Seconds; Real < Stop;) { Real += 1 / 60.; std::vector<Letter> Now; for (size_t K = 0; K < Way.size();) if (Way[K].At <= Real) { Now.push_back(std::move(Way[K])); Way[K] = std::move(Way.back()); Way.pop_back(); } else K++; std::sort(Now.begin(), Now.end(), [](const auto& A, const auto& B) { return A.At < B.At; }); for (const Letter& X : Now) if (Player& To = *All[X.To - 1]; To.bHere) To.P->Heard(X.From, X.B, To.Now()); for (auto& A : All) if (A->bHere) A->Frame(); if (Until && Until()) return; }
}
static bool Has(const std::string& S, const char* What) { return S.find(What) != std::string::npos; }
static Place At(const RideMap& M, int Lane, double Back) { Place P = M.LaneOf(Lane); P.X += std::sin(P.Yaw) * Back; P.Z += std::cos(P.Yaw) * Back; return P; }

static void Strip(const RideMap& M)
{
	int Reds = 0; double Apart = 0; for (int Nr = 0; Nr < 6; Nr++)
	{
		Seed = uint32_t(Nr * 99 + 7); Room R(M, {{Nr % 2 ? "m4" : "gt2rs", At(M, 0, 34)}, {Nr % 3 ? "m4" : "trackhawk", At(M, 1, 34)}, {"nismo", At(M, 1, 90)}}); R[0].Skill_ = .5 + .1 * Nr; R[1].Skill_ = .95 - .1 * Nr; R[2].bParked = true; R.Run(2.6); Must(R[0].M.Now() == Stage::Offer && Has(R[0].M.Says("K", "L", true).Head, "Race Player"), "a friend beside one comes first"); for (int K = 0; K < Nr % 3; K++) R[0].M.Next(); const double Bet = R[0].M.Stake(); if (R[0].M.Says("K", "L", true).Head.find("Player 2") == std::string::npos) { Must(false, "it is the one next to us"); continue; }
		R[0].M.Key(); R.Run(.3); Must(R[1].M.Now() == Stage::Asked && R[1].M.Stake() == Bet, "they are asked for the same money", R[1].M.Stake(), Bet); Must(R[2].M.Now() != Stage::Asked, "and nobody else"); R[1].M.Key(); R.Run(.3); Must(R[0].M.Now() == Stage::Lining && R[1].M.Now() == Stage::Lining, "both line up");
		R.Run(60, [&] { return R[0].M.Now() == Stage::Result && R[1].M.Now() == Stage::Result; }); const auto A = R[0].M.Says("K", "L", true), B = R[1].M.Says("K", "L", true); std::printf("  $%-5.0f %s.  %s | %s.  %s\n", Bet, A.Head.c_str(), A.Line.c_str(), B.Head.c_str(), B.Line.c_str());
		Must(Has(A.Head, "You beat") != Has(B.Head, "You beat") && (Has(A.Head, "beat") || Has(B.Head, "beat")), "one has won, and both know who"); Must(std::abs(R[0].GreenAt - R[1].GreenAt) < .05, "the lights are the same moment for both", R[0].GreenAt, R[1].GreenAt); Apart = std::max(Apart, std::abs(R[0].GreenAt - R[1].GreenAt)); const double Sum = R[0].Cash + R[1].Cash - 20000; Must(std::abs(Sum - 150) < 1e-6, "the winner has the loser's money and the house's", Sum); Must(std::abs(std::abs(R[0].Cash - 10000) - Bet) < 151, "as much as was said", R[0].Cash);
		const auto &Mine = R[0].Day.Run, &Theirs = R[1].Day.Run; if (Mine && Theirs) { Reds += Mine->Lanes[0].Slip.bRed; Must(std::abs(Mine->Lanes[1].Slip.Time - Theirs->Lanes[0].Slip.Time) < 1e-9, "each slip is the same on both computers"); }
		R.Run(3); R[0].M.Key(); R[1].M.Key(); R.Run(4); Must(R[0].M.Now() == Stage::Offer && Has(R[0].M.Says("K", "L", true).Head, "Race Player 2"), "back at the line one can ask again");
	}
	std::printf("the lights came within %.3f s of each other\n", Apart);
	{ Room R(M, {{"m4", At(M, 0, 34)}, {"m4", At(M, 1, 34)}}); R.Run(2.6); R[0].M.Key(); R.Run(.3); R[1].M.Next(); R.Run(.4); Must(R[0].M.Now() == Stage::Idle && Has(R[0].Tip(), "does not want to"), "no is an answer: " + R[0].Tip()); R.Run(9); if (R[0].M.Now() != Stage::Offer) R[0].M.Key(); R[0].M.Key(); R.Run(.3); Must(R[1].M.Now() == Stage::Asked, "asked again"); R[0].M.Key(); R.Run(.3); Must(R[1].M.Now() == Stage::Idle && Has(R[1].Tip(), "called it off"), "called off: " + R[1].Tip()); }
	{ Room R(M, {{"m4", At(M, 0, 34)}, {"m4", At(M, 1, 34)}}); R[1].Cash = 60; R.Run(2.6); R[0].M.Next(); R[0].M.Key(); R.Run(.3); R[1].M.Key(); R.Run(.3); Must(R[0].M.Stake() == 50 && R[1].M.Stake() == 50, "nobody bets what they do not have", R[0].M.Stake(), R[1].M.Stake()); R[1].M.Quit(); R.Run(.4); Must(R[0].M.Now() == Stage::Idle && R[0].Cash == 10000 && R[1].Cash == 60, "one drives off before the lights: nothing is lost"); }
	{ Room R(M, {{"m4", At(M, 0, 34)}, {"m4", At(M, 1, 34)}}); R.Run(2.6); R[0].M.Key(); R.Run(.3); R[1].M.Key(); R.Run(60, [&] { return R[0].M.Now() == Stage::Racing; }); R.Run(2); R[1].bHere = false; R.Run(90, [&] { return R[0].M.Now() == Stage::Result; }); Must(R[0].M.Now() == Stage::Result && Has(R[0].M.Says("K", "L", true).Head, "You beat"), "the other computer dies on the way: " + R[0].M.Says("K", "L", true).Head); }
	{ // somebody watches a race against a stranger
		Room R(M, {{"m4", At(M, 0, 34)}, {"m4", {-700, 60, 0}}}); R[1].bParked = true; R.Run(2.4); R[0].M.Key(); R.Run(2); Must(R[0].M.Riders.size() == 1 && R[1].M.Shown().size() == 1, "the friend sees the stranger", double(R[1].M.Shown().size())); if (R[1].M.Shown().size() == 1) { const auto *A = R[0].M.Riders[0].get(), *B = R[1].M.Shown()[0]; Must(WornText(A->Who.Wears) == WornText(B->Who.Wears) && A->Who.Name == B->Who.Name, "in the same car"); double Far = 0; R.Run(20, [&] { if (R[1].M.Shown().size() == 1 && R[0].M.Riders.size() == 1) Far = std::max(Far, (R[0].M.Riders[0]->Car->Pos - R[1].M.Shown()[0]->Car->Pos).Length()); return false; }); std::printf("a watched car is %.2f m off at most\n", Far); Must(Far < 3, "where it is", Far); }
	}
}
static std::vector<std::pair<const char*, Place>> Three(const RideMap& M) { const auto P = [&](int By) { return M.OnRoad(M.StepAlong(M.LapLine(), By), By % 2 ? 1 : -1); }; return {{"gt2rs", M.OnRoad(M.LapLine() + 6, 1)}, {"mclaren", M.OnRoad(M.LapLine() + 14, 1)}, {"m4", P(22)}}; }
static void Ask(Room& R, int Laps, int Most) { R.Run(2.5); for (int K = 0; K < 900 && !(R[0].M.Now() == Stage::Offer && R[0].M.What().Laps == Laps && R[0].M.What().Others <= Most && R[0].M.What().Entry > 0 && R[0].M.What().Who.Car < 0 && R[0].M.What().Who.MostHp > 2000 && R[0].M.What().Who.LeastHp < 1); K++) R[0].M.Next(); R[0].M.Key(); R.Run(.3); }

static void Circuit(const RideMap& M)
{
	Room R(M, Three(M)); Ask(R, 1, 5); Must(R[0].M.Now() == Stage::Asking && R[1].M.Now() == Stage::Asked && R[2].M.Now() == Stage::Asked, "everybody here is asked"); const double Entry = R[0].M.What().Entry; R[1].M.Key(); R.Run(.4); Must(R[0].M.Now() == Stage::Asking && R[0].M.Says("K", "L", true).Rows.size() == 1, "one is in, one still thinks"); R[2].M.Next(); R.Run(.5); Must(R[0].M.Now() == Stage::Dimming || R[0].M.Now() == Stage::Grid, "everybody has answered: off"); R.Run(3);
	Must(R[1].M.Now() == Stage::Grid && R[0].M.Now() == Stage::Grid && R[2].M.Now() != Stage::Grid, "on the grid"); Must(R[1].M.Shown().size() == R[0].M.Riders.size() && R[2].M.Shown().size() == R[0].M.Riders.size(), "everybody sees the strangers", double(R[1].M.Shown().size()), double(R[0].M.Riders.size())); double Near = 99; std::vector<Vec> Grid{R[0].Car.Pos, R[1].Car.Pos}; for (const auto& X : R[0].M.Riders) Grid.push_back(X->Car->Pos); for (size_t A = 0; A < Grid.size(); A++) for (size_t B = A + 1; B < Grid.size(); B++) Near = std::min(Near, (Grid[A] - Grid[B]).Length()); Must(Near > 5, "everybody on a place of their own", Near);
	double Far = 0; const double From = R.Bytes, When = R.Real; R.Run(400, [&] { if (R[0].M.Now() == Stage::Laps && R[1].M.Now() == Stage::Laps) for (const auto& X : R[0].M.Riders) for (const Meet::Rider* Y : R[1].M.Shown()) if (Y->TheirNr == X->Nr) Far = std::max(Far, (X->Car->Pos - Y->Car->Pos).Length()); return R[0].M.Now() == Stage::Board && R[1].M.Now() == Stage::Board; }); std::printf("lights within %.3f s; strangers at most %.1f m off; %.0f kB a second for three\n", std::abs(R[0].GreenAt - R[1].GreenAt), Far, (R.Bytes - From) / (R.Real - When) / 1000); Must(std::abs(R[0].GreenAt - R[1].GreenAt) < .05, "the lights go out together"); Must(Far < 12, "strangers are where they are", Far);
	const auto In = [&](size_t K) { const auto W = R[K].M.Says("K", "L", true); return !W.Rows.empty() && !W.Rows.back().Text.empty(); }; R.Run(20, [&] { return In(0) && In(1); }); R.Run(.5); /* the list closes by itself after a while */ const auto A = R[0].M.Says("K", "L", true), B = R[1].M.Says("K", "L", true); Must(A.Rows.size() == B.Rows.size(), "the same list"); for (size_t K = 0; K < std::min(A.Rows.size(), B.Rows.size()); K++) { std::printf("    %-12s %-12s %-26s %s | %s\n", A.Rows[K].Name.c_str(), B.Rows[K].Name.c_str(), A.Rows[K].More.c_str(), A.Rows[K].Text.c_str(), B.Rows[K].Text.c_str()); const auto Full = [](const std::string& N, const char* Me) { return N == "You" ? std::string(Me) : N; }; Must(Full(A.Rows[K].Name, "Player 1") == Full(B.Rows[K].Name, "Player 2"), "in the same order", double(K)); }
	std::printf("  %s, %s | %s, %s\n", A.Head.c_str(), A.Line.c_str(), B.Head.c_str(), B.Line.c_str()); for (int K = 0; K < 2; K++) { const int P = R[size_t(K)].M.PlaceNow(); const double Get = P <= 3 ? R[size_t(K)].M.What().Purse[size_t(P - 1)] : 0; Must(std::abs(R[size_t(K)].Cash - (10000 - Entry + Get)) < 1e-6, "paid for the place", R[size_t(K)].Cash, Get); } Must(R[0].M.PlaceNow() != R[1].M.PlaceNow() && R[2].Cash == 10000, "no place twice, and nothing for who only watched");
}
static void Leave(const RideMap& M)
{
	{ // whoever asked is done, closes the list and drives away; the other one is parked on the way and comes in later
		Room R(M, Three(M)); Ask(R, 1, 4); R[1].M.Key(); R[2].M.Next(); R.Run(1); R.Run(20, [&] { return R[1].M.Now() == Stage::Laps; }); R.Run(20); R[1].bParked = true; R.Run(300, [&] { return R[0].M.Now() == Stage::Board; }); R.Run(1); const size_t Had = R[1].M.Shown().size(); R[0].M.Key(); Must(R[0].M.Now() == Stage::Idle, "the list can be closed"); R.Run(3); Must(!R[0].M.Riders.empty() && Had > 0 && R[1].M.Shown().size() + 1 >= Had, "but the strangers go on for the other", double(R[1].M.Shown().size()), double(Had)); R[1].M.Quit(); R.Run(1); Must(R[0].M.Riders.empty() && R[1].M.Now() == Stage::Idle, "until nobody needs them any more"); }
	{ Room R(M, Three(M)); Ask(R, 1, 4); R[1].M.Key(); R[2].M.Key(); R.Run(1); R.Run(20, [&] { return R[1].M.Now() == Stage::Laps; }); R.Run(10); R[0].M.Quit(); R.Run(2); Must(!R[1].M.Shown().empty(), "the one who asked gives up: the strangers go on"); const auto W = R[1].M.Says("K", "L", true); Must(std::any_of(W.Rows.begin(), W.Rows.end(), [](const auto& X) { return X.Name == "Player 1" && X.Text == "Out"; }), "they are out on the list"); R[0].bHere = false; R.All[1]->P->Lost(1); R.All[2]->P->Lost(1); R.Run(3); Must(R[1].M.Shown().empty() && R[1].M.Now() == Stage::Laps, "their computer goes off: the strangers with it, and the rest race on"); R.Run(300, [&] { return R[1].M.Now() == Stage::Board && R[2].M.Now() == Stage::Board; }); Must(R[1].M.Now() == Stage::Board && R[2].M.Now() == Stage::Board && R[1].M.PlaceNow() + R[2].M.PlaceNow() == 3, "and come in first and second", R[1].M.PlaceNow(), R[2].M.PlaceNow()); }
	{ Room R(M, Three(M)); Ask(R, 1, 4); R.Run(13); Must(R[0].M.Now() == Stage::Grid || R[0].M.Now() == Stage::Dimming, "nobody answers: one goes alone"); Must(R[1].M.Now() != Stage::Asked, "and it is too late to say yes"); R[0].M.Quit(); }
	{ // rubbish on the line
		Room R(M, Three(M)); int N = 0; for (int K = 0; K < 60000; K++) { std::vector<uint8_t> B{uint8_t(Mail::Meet), uint8_t(1 + Any() * 11)}; const int Long = int(Any() * 90); for (int I = 0; I < Long; I++) B.push_back(uint8_t(Any() < .4 ? 0 : Any() * 256)); R[1].P->Heard(1, B, R[1].Now()); if (K % 2000 == 0) R.Run(.05); N++; } R.Run(2); Must(std::isfinite(R[1].Car.Pos.X) && R[1].Cash == 10000, "rubbish changes nothing"); std::printf("%d messages of rubbish\n", N); }
}
int main(int Count, char** Names)
{
	std::ifstream F(Count > 1 ? Names[1] : "", std::ios::binary); const std::vector<char> Raw((std::istreambuf_iterator<char>(F)), {}); RideMap M; if (!M.Read(reinterpret_cast<const uint8_t*>(Raw.data()), Raw.size())) { std::puts("the map cannot be read"); return 1; } const char* const Only = Count > 2 ? Names[2] : "";
	if (!*Only || !std::strcmp(Only, "strip")) Strip(M); if (!*Only || !std::strcmp(Only, "circuit")) Circuit(M); if (!*Only || !std::strcmp(Only, "leave")) Leave(M); std::printf("%d checks, %d wrong\n", Checks, Wrong); return Wrong ? 1 : 0;
}
