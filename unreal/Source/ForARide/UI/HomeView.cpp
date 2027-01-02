#include "UI/HomeView.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <unordered_map>
#include "Money/Skills.h"
#include "Driving/RideMath.h"
#include "UI/Menu.h"

namespace Ride
{
	using namespace Homes; static const Ink White{1, 1, 1, 1}, Dark{.02, .024, .03, 1}, Orange{1, .42, .10, 1};
	static Ink Hex(uint32_t C) { return {(C >> 16 & 255) / 255., (C >> 8 & 255) / 255., (C & 255) / 255., 1}; } static Ink Toward(const Ink& A, const Ink& B, double T) { return {Mix(A.R, B.R, T), Mix(A.G, B.G, T), Mix(A.B, B.B, T), Mix(A.A, B.A, T)}; } static double Ease(double T) { T = Clamp(T, 0, 1); return 1 - (1 - T) * (1 - T) * (1 - T); }
	static double Caps(Sheet& S, double X, double Y, double Size, std::string T, const Ink& C, double Align = 0) { for (char& K : T) if (K >= 'a' && K <= 'z') K = char(K - 32); return S.Text(Face::Plain, X, Y, Size, T, C, Align, 1, 0, 0, .09); }
	static double Fits(Face F, double Size, const std::string& T, double Most) { return std::min(Size, Size * Most / std::max(1e-6, Sheet::Width(F, Size, T))); }
	static int PictureOf(const std::string& Name) { static const std::unordered_map<std::string, int> All = [] { std::unordered_map<std::string, int> M; const auto& N = PictureNames(); for (size_t K = 0; K < N.size(); K++) M[N[K]] = int(K); return M; }(); const auto I = All.find(Name); return I == All.end() ? -1 : I->second; }
	static Ink Hue(int Degrees, double Soft = 0) { const auto Part_ = [&](double At) { const double D = std::abs(std::remainder(Degrees - At, 360.)); return Mix(Clamp(2 - D / 60, 0, 1), 1, Soft); }; return {Part_(0), Part_(120), Part_(240), 1}; }
	static Ink LightOf(const Homes::Glow& G) { return G.Tint >= 0 ? Hue(G.Tint, .22) : G.Warm < .5 ? Toward(Ink{1, .72, .42, 1}, Ink{1, .93, .82, 1}, G.Warm * 2) : Toward(Ink{1, .93, .82, 1}, Ink{.86, .93, 1, 1}, G.Warm * 2 - 1); } // the lamps' own color
	static std::string HueName(int D) { static constexpr const char* N[] = {"Red", "Orange", "Yellow", "Lime", "Green", "Sea green", "Cyan", "Sky blue", "Blue", "Purple", "Magenta", "Pink"}; return D < 0 ? "White" : N[size_t((D + 15) / 30) % 12]; }
	static std::string Num(const char* As, double V) { char B[64]; std::snprintf(B, sizeof B, As, V); return B; }
	std::string PhotoSays(const std::string& File)
	{
		std::string N = File.substr(0, File.rfind('.')); static constexpr const char* Month[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"}; const std::string Head = "For a Ride "; if (N.rfind(Head, 0) != 0 || N.size() < 30) return N;
		const int M = std::atoi(N.c_str() + 16), D = std::atoi(N.c_str() + 19); if (M < 1 || M > 12 || D < 1 || D > 31) return N; const std::string What = N.size() > 31 ? N.substr(31) : ""; return std::string(Month[M - 1]) + " " + std::to_string(D) + (What.empty() ? "" : ", " + What);
	}

	static constexpr Part RoomParts[] = {Part::Walls, Part::Floor, Part::Ceiling, Part::Feature, Part::Counter, Part::Wood, Part::Fire, Part::Curtains}, DecorParts[] = {Part::Sofa, Part::Chairs, Part::Rug, Part::Plants, Part::Front, Part::Garden, Part::Pool, Part::Art}, GarageParts[] = {Part::GarageFloor, Part::GarageWalls, Part::GarageLights, Part::GarageDoor, Part::Bench, Part::Lounge, Part::Sign};
	static constexpr const char* const TabNames[] = {"Style", "Rooms", "Decor", "Garage", "Cars", "Friends"}; static constexpr const char* const Where_[] = {"On the cliff above the sea", "High above the bay city", "Beside the race track", "On Workshop Street, near the casino"};
	static constexpr May Steps[] = {May::Visit, May::Touch, May::Drive}; static int StepOf(uint8_t R) { return !(R & uint8_t(May::Visit)) ? 0 : R & uint8_t(May::Drive) ? 3 : R & uint8_t(May::Touch) ? 2 : 1; } static constexpr const char* const StepSays[] = {"Stays out", "May come in", "May use lights and lifts", "May drive my cars"};
	static bool Same(const Homes::Look& A, const Homes::Look& B) { const auto Eq = [](const Homes::Glow& P, const Homes::Glow& Q) { return std::abs(P.Warm - Q.Warm) < 1e-6 && std::abs(P.Bright - Q.Bright) < 1e-6 && P.Tint == Q.Tint; }; return A.Of == B.Of && Eq(A.House, B.House) && Eq(A.Garage, B.Garage); }

	void HomeView::List(const Estate& E)
	{
		L = {{Job::House}}; const Home* H = E.Find(Of); if (!H) { L.push_back({Job::Get}); bNames = false; return; } L.push_back({Job::Tabs}); const auto Parts = [&](const auto& All) { for (const Part P : All) if (Has(Of, P)) L.push_back({Job::Part, int(P)}); }; Spot = std::clamp(Spot, 0, int(H->Garage.size()) - 1);
		switch (On)
		{
		case Tab::Style: for (const Job J : {Job::Theme, Job::Luck}) L.push_back({J}); if (Kept[size_t(Of)]) L.push_back({Job::Back}); L.push_back({Job::Name}); L.push_back({Job::Lot}); break;
		case Tab::Rooms: Parts(RoomParts); for (const Job J : {Job::Warm, Job::Bright, Job::Tint}) L.push_back({J}); break;
		case Tab::Decor: Parts(DecorParts); if (ChoicesOf(Part::Art)[H->Done.Of[size_t(Part::Art)]].Id == std::string("photos")) for (int I = 0; I < int(H->Photos.size()); I++) L.push_back({Job::Photo, I}); break;
		case Tab::Garage: Parts(GarageParts); for (const Job J : {Job::Warm, Job::Bright, Job::Tint}) L.push_back({J, 1}); break;
		case Tab::Cars: { const Parked& P = H->Garage[size_t(Spot)]; L.push_back({Job::Spot}); L.push_back({Job::Car}); L.push_back({Job::Stand}); if (P.On == Stand::Lift) { L.push_back({Job::Height}); L.push_back({Job::Under}); } if (P.On == Stand::Turntable) L.push_back({Job::Speed}); for (const Job J : {Job::Lamp, Job::Plate, Job::Hood, Job::Fill}) L.push_back({J}); break; }
		default: L.push_back({Job::All}); for (int I = 0; I < int(People.size()); I++) if (People[size_t(I)].Id) L.push_back({Job::Friend, I});
		}
	}

	std::vector<HomeView::Shown> HomeView::CardsOf(const Line& R, const Estate& E) const
	{
		std::vector<Shown> A; if (R.Is == Job::House) for (int K = 0; K < int(Kind::Count); K++) A.push_back({NameOf(Kind(K)), E.Find(Kind(K)) ? "Yours" : PriceOf(Kind(K)) > 0 ? Dollars(PriceOf(Kind(K))) : std::string("Free"), PictureOf(std::string("House_") + IdOf(Kind(K)))});
		else if (R.Is == Job::Theme) for (const Theme& T : Themes()) A.push_back({T.Name, "", PictureOf(std::string("Look_") + T.Id)});
		else if (R.Is == Job::Part) for (const Choice& C : ChoicesOf(Part(R.Nr))) A.push_back({C.Name, "", PictureOf(std::string("Home_") + IdOf(Part(R.Nr)) + "_" + C.Id)});
		else if (R.Is == Job::Car || R.Is == Job::Under) { A.push_back({"Empty", "", -1}); for (const Auto& C : Autos) { const auto At = E.Where(C.Id); A.push_back({C.Name.substr(std::min(C.Name.size(), size_t(5))), !At ? "" : At->Is != Of ? NameOf(At->Is) : "Place " + std::to_string(At->Spot + 1), PictureOf("Card_" + C.Id), C.Paint, true}); } }
		return A;
	}
	int HomeView::Chosen(const Line& R, const Estate& E) const
	{
		if (R.Is == Job::House) return int(Of); const Home* H = E.Find(Of); if (!H) return -1; if (R.Is == Job::Part) return H->Done.Of[size_t(R.Nr)]; if (R.Is == Job::Theme) { const auto& T = Themes(); for (size_t K = 0; K < T.size(); K++) if (Same(T[K].Is, H->Done)) return int(K); return -1; }
		if (R.Is == Job::Car || R.Is == Job::Under) { const Parked& P = H->Garage[size_t(Spot)]; const std::string& C = R.Is == Job::Car ? P.Car : P.Under; for (size_t K = 0; K < Autos.size(); K++) if (Autos[K].Id == C) return int(K) + 1; return 0; } return -1;
	}

	bool HomeView::Change(int Row, int By, Estate& E, const std::function<uint32_t()>& Luck)
	{
		if (Row < 0 || Row >= int(L.size())) return false; const Line R = L[size_t(Row)]; const bool bCard = By >= Card && By < Place; const int Nr = By - Card, Go = By == Enter ? 1 : By, Now = Chosen(R, E); Note.clear(); if (R.Is != Job::Name) Named(E); if (Seen != Row) { Pick = std::max(0, Now); Seen = Row; }
		const auto Round = [&](int At, int N) { return bCard ? std::clamp(Nr, 0, N - 1) : (At + Go + N) % N; }; const auto Done = [&](bool bIs) { List(E); return bIs; };
		if (By >= Place) { Spot = By - Place; Seen = -1; return Done(false); } if (R.Is == Job::House) { Of = Kind(Round(int(Of), int(Kind::Count))); Spot = 0; Seen = -1; return Done(false); } if (R.Is == Job::Tabs) { On = Tab(Round(int(On), int(Tab::Count))); return Done(false); }
		if (R.Is == Job::Get && PriceOf(Of) > 0) return false; if (R.Is == Job::Get) return By == Enter && Done(E.Buy(Of) != nullptr); Home* const H = E.Find(Of); if (!H) return false; Parked& P = H->Garage[size_t(Spot)]; const auto Keep = [&] { for (const Theme& T : Themes()) if (Same(T.Is, H->Done)) return; if (!Rolled || !Same(*Rolled, H->Done)) Kept[size_t(Of)] = H->Done; }; // only what is the player's own is worth keeping
		const auto Slide = [&](double& V, double Low) { const double Was_ = V; V = Clamp(std::round(V * 20) / 20 + Go * .05, Low, 1); return std::abs(V - Was_) > 1e-9; }; const auto Turn = [&](int& D, int Step) { D = D < 0 ? (Go > 0 ? 0 : 360 - Step) : D + Go * Step; if (D < 0 || D >= 360) D = -1; return true; };
		switch (R.Is)
		{
		case Job::Theme: { const int To = Now < 0 && !bCard ? (Go > 0 ? 0 : int(Themes().size()) - 1) : Round(Now, int(Themes().size())); if (To == Now) return false; Keep(); H->Wear(Themes()[size_t(To)]); return Done(true); }
		case Job::Luck: if (By != Enter) return false; Keep(); H->Done = Surprise(Luck); for (size_t K = 0; K < H->Done.Of.size(); K++) if (!Has(Of, Part(K))) H->Done.Of[K] = 0; Rolled = H->Done; return Done(true);
		case Job::Back: if (By != Enter || !Kept[size_t(Of)]) return false; H->Done = *Kept[size_t(Of)]; Kept[size_t(Of)].reset(); return Done(true);
		case Job::Name: if (By != Enter) return false; if (bNames) Named(E); else bNames = true; return true;
		case Job::Lot: H->Lot = (H->Lot + Go + Lots::Each) % Lots::Each; return true;
		case Job::Part: { const int To = Round(Now, int(ChoicesOf(Part(R.Nr)).size())); if (To == Now) return false; H->Set(Part(R.Nr), To); return Done(true); }
		case Job::Warm: { Homes::Glow& G = R.Nr ? H->Done.Garage : H->Done.House; G.Tint = -1; Slide(G.Warm, 0); return true; } case Job::Bright: return Slide((R.Nr ? H->Done.Garage : H->Done.House).Bright, .05); case Job::Tint: return Turn((R.Nr ? H->Done.Garage : H->Done.House).Tint, 15);
		case Job::Photo: { if (Shots.empty()) return false; std::string& F = H->Photos[size_t(R.Nr)]; int At = 0; for (size_t K = 0; K < Shots.size(); K++) if (Shots[K] == F) At = int(K) + 1; At = (At + Go + int(Shots.size()) + 1) % (int(Shots.size()) + 1); F = At ? Shots[size_t(At - 1)] : ""; return true; }
		case Job::Spot: Spot = (Spot + Go + int(H->Garage.size())) % int(H->Garage.size()); return Done(false);
		case Job::Car: case Job::Under:
		{
			const bool bUnder = R.Is == Job::Under; if (bCard) Pick = std::clamp(Nr, 0, int(Autos.size())); else if (By != Enter) { Pick = (Pick + By + int(Autos.size()) + 1) % (int(Autos.size()) + 1); return false; } if (Pick == Now) return false; // one looks first and puts it there with Enter: otherwise every car passed on the way would change places
			if (!Pick) return Done(E.Take(bUnder ? P.Under : P.Car)); if (bUnder) P.Up = 1; const bool bIs = E.Put(Autos[size_t(Pick - 1)].Id, {Of, Spot, bUnder}); return Done(bIs);
		}
		case Job::Stand: { if (!P.Under.empty()) { Note = "Take the car below away first"; return false; } int To = int(P.On); do To = (To + Go + int(Stand::Count)) % int(Stand::Count); while (!H->Fits(Spot, Stand(To))); return Done(To != int(P.On) && E.Stands(Of, Spot, Stand(To))); }
		case Job::Height: if (!P.Under.empty()) { Note = "Take the car below away first"; return false; } { const double Up = P.Up; return E.Raise(Of, Spot, std::round(Up * 10 + Go) / 10) && std::abs(P.Up - Up) > 1e-9; }
		case Job::Speed: { const double T = P.Turn; P.Turn = Clamp(std::round(T * 2 + Go) / 2, -4, 4); return std::abs(P.Turn - T) > 1e-9; } case Job::Lamp: return Turn(P.Light, 30); case Job::Plate: P.bPlate = !P.bPlate; return true; case Job::Hood: P.bHoodUp = !P.bHoodUp; return true;
		case Job::Fill: { if (By != Enter) return false; std::vector<std::string> N; for (const Auto& A : Autos) N.push_back(A.Id); const int Got = E.Fill(Of, N); Note = Got ? std::to_string(Got) + (Got == 1 ? " car found a place" : " cars found a place") : E.Free(Of) ? "All your cars stand somewhere already" : "Every place is taken"; return Done(Got > 0); }
		case Job::All: case Job::Friend: { const uint64_t Who = R.Is == Job::All ? 0 : People[size_t(R.Nr)].Id; const int Is = StepOf(Who ? H->Friends.For(Who) : H->Friends.All), To = std::clamp(Is + Go, 0, 3); if (To == Is) return false; const May M = Steps[std::max(Is, To) - 1]; Who ? H->Friends.Set(Who, M, To > Is) : H->Friends.SetAll(M, To > Is); return true; }
		default: return false;
		}
	}
	void HomeView::Named(Estate& E) { if (Home* const H = E.Find(Of); H && bNames) { while (!H->Name.empty() && H->Name.back() == ' ') H->Name.pop_back(); if (H->Name.empty()) H->Name = NameOf(Of); } bNames = false; }
	void HomeView::Type(char K, Estate& E) { Home* const H = E.Find(Of); if (!bNames || !H) return; std::string& N = H->Name; if (K == 8) { if (!N.empty()) N.pop_back(); return; } if (N.size() >= 18 || (K == ' ' && (N.empty() || N.back() == ' '))) return; if (K >= 'A' && K <= 'Z' && !N.empty() && N.back() != ' ') K = char(K + 32); if (K == ' ' || (K >= '0' && K <= '9') || (K >= 'A' && K <= 'Z') || (K >= 'a' && K <= 'z')) N += K; }

	void HomeView::Say(const Line& R, const Estate& E, std::string& Left, std::string& V, double& Share, std::string& Help) const
	{
		const Home* H = E.Find(Of); Share = -1; if (!H) return; const Parked& P = H->Garage[size_t(Spot)]; const Homes::Glow& G = R.Nr ? H->Done.Garage : H->Done.House; const auto NameOfCar = [&](const std::string& Id) { if (Homes::bJob(Id)) return std::string("Customer's car"); for (const Auto& A : Autos) if (A.Id == Id) return A.Name.substr(std::min(A.Name.size(), size_t(5))); return std::string("Empty"); };
		switch (R.Is)
		{
		case Job::Theme: { const int N = Chosen(R, E); Left = "Ready look"; V = N < 0 ? "Your own" : Themes()[size_t(N)].Name; Help = N < 0 ? "Six complete looks to begin with. Your own is kept, you can always go back to it" : Themes()[size_t(N)].Says; break; }
		case Job::Luck: Left = "Surprise me"; V = "Enter"; Help = "Parts of two looks put together by chance, but only what goes together"; break; case Job::Back: Left = "Back to my own look"; V = "Enter"; Help = "How it was before you tried a ready one"; break;
		case Job::Name: Left = "Name"; V = H->Name + (bNames ? "|" : ""); Help = bNames ? "Type its name, and Enter when it is right" : "Enter, and type. It stands on the sign and on everybody's map"; break; case Job::Lot: Left = "Lot"; V = std::to_string(H->Lot + 1) + " of " + std::to_string(Lots::Each); Help = "Where it stands. If a friend has the same one, you get the next that is free"; break;
		case Job::Part: { const Part Q = Part(R.Nr); Left = NameOf(Q); V = ChoicesOf(Q)[H->Done.Of[size_t(R.Nr)]].Name; if (Q == Part::Art && V == "My own photos") Help = "Choose which ones further down"; break; }
		case Job::Warm: Left = "Light"; V = G.Tint >= 0 ? "Colored" : G.Warm < .2 ? "Candle light" : G.Warm < .45 ? "Warm" : G.Warm < .7 ? "Neutral" : "Daylight"; Share = G.Warm; Help = "From candle light to daylight"; break; case Job::Bright: Left = "Brightness"; V = Num("%.0f %%", G.Bright * 100); Share = G.Bright; break; case Job::Tint: Left = "Light color"; V = HueName(G.Tint); Share = G.Tint < 0 ? 0 : (G.Tint + 15) / 360.; Help = "All the lamps in one color, or plain white"; break;
		case Job::Photo: Left = "Frame " + std::to_string(R.Nr + 1); V = H->Photos[size_t(R.Nr)].empty() ? "Empty" : PhotoSays(H->Photos[size_t(R.Nr)]); Help = Shots.empty() ? "Take some with your phone or the camera, then they can hang here" : "Pictures you took with your phone or the camera"; break;
		case Job::Spot: Left = "Place"; V = std::to_string(Spot + 1) + " of " + std::to_string(H->Garage.size()); Help = "Click a place on the plan, or go through them"; break; case Job::Car: case Job::Under: { const bool bUnder = R.Is == Job::Under; Left = bUnder ? "Car below" : "Car"; V = NameOfCar(bUnder ? P.Under : P.Car); const int Now = Chosen(R, E); Help = Pick == Now ? "Look through your cars below" : !Pick ? "Enter takes it away" : std::string(P.Car.empty() && !bUnder ? "Enter puts it here" : "Enter puts it here, and they change places"); if (bUnder && P.Under.empty() && Pick) Help = "Enter puts it under the lift"; break; }
		case Job::Stand: Left = "Stands on"; V = NameOf(P.On); Help = SpotsOf(Of)[size_t(Spot)].bCanLift ? "A lift holds two cars, one above the other" : SpotsOf(Of)[size_t(Spot)].bCanTurn ? "This place can have a turntable" : "The floor, or a low lit stage"; break;
		case Job::Height: Left = "Lift"; V = !P.Under.empty() ? "All the way up" : P.Up < .01 ? "Down" : Num("%.1f ft", P.Up * 6.4); Share = P.Up; break; case Job::Speed: Left = "Turns"; V = std::abs(P.Turn) < .01 ? "Stands still" : Num(P.Turn < 0 ? "%.1f a minute, left" : "%.1f a minute", std::abs(P.Turn)); Share = (P.Turn + 4) / 8; break;
		case Job::Lamp: Left = "Its own lamp"; V = P.Light < 0 ? "As the garage" : HueName(P.Light); break; case Job::Plate: Left = "Name plate"; V = P.bPlate ? "Yes" : "No"; Help = "A small stand with its name, class and power"; break; case Job::Hood: Left = "Hood"; V = P.bHoodUp ? "Open" : "Shut"; break; case Job::Fill: Left = "Bring all my cars"; V = "Enter"; Help = "Every car that stands nowhere yet, best places first"; break;
		case Job::All: Left = "Everybody"; V = StepSays[StepOf(H->Friends.All)]; Help = "For all friends, unless you say something else for one of them"; break; case Job::Friend: { const Person& W = People[size_t(R.Nr)]; Left = W.Name; V = StepSays[StepOf(H->Friends.For(W.Id))]; Help = H->Friends.Of.count(W.Id) ? "Only for this friend" : "The same as everybody"; break; }
		default: break;
		}
		if (!Note.empty()) Help = Note;
	}

	// The garage from above: the door at the foot, every place with what holds the car.
	void HomeView::Plan(Sheet& S, const Home& H, double X, double Y, double W, double High, const std::function<void(double, double, double, double, int)>& Hit) const
	{
		const auto& All = SpotsOf(H.Is); double X0 = 1e9, X1 = -1e9, Z0 = 1e9, Z1 = -1e9; for (const Homes::Spot& P : All) { X0 = std::min(X0, P.X); X1 = std::max(X1, P.X); Z0 = std::min(Z0, P.Z); Z1 = std::max(Z1, P.Z); } X0 -= 3.2; X1 += 3.2; Z0 -= 4.1; Z1 += 4.1; const double U = S.High / 100, K = std::min(W / (X1 - X0), High / (Z1 - Z0)), Ox = X + W / 2 - K * (X0 + X1) / 2, Oy = Y + High / 2 - K * (Z0 + Z1) / 2;
		const double Rx = Ox + K * X0, Ry = Oy + K * Z0, Rw = K * (X1 - X0), Rh = K * (Z1 - Z0); const Ink Lamp = LightOf(H.Done.Garage), Wall = White.Faded(.5); S.Shade(Rx, Ry, Rw, Rh, Ink{.11, .118, .135, .96}, Ink{.11, .118, .135, .96}, Ink{.075, .08, .094, .96}, Ink{.075, .08, .094, .96}); for (double M = std::ceil(X0 / 2) * 2; M < X1; M += 2) S.Box(Ox + K * M, Ry, .05 * U, Rh, White.Faded(.035)); for (double M = std::ceil(Z0 / 2) * 2; M < Z1; M += 2) S.Box(Rx, Oy + K * M, Rw, .05 * U, White.Faded(.035));
		const double T = .3 * U, Dw = std::min(Rw * .5, K * 12), Dx = Rx + (Rw - Dw) / 2; S.Box(Rx - T, Ry - T, Rw + T * 2, T, Wall); S.Box(Rx - T, Ry, T, Rh, Wall); S.Box(Rx + Rw, Ry, T, Rh, Wall); S.Box(Rx - T, Ry + Rh, Dx - Rx + T, T, Wall); S.Box(Dx + Dw, Ry + Rh, Rx + Rw - Dx - Dw + T, T, Wall); for (int I = 0; I < 9; I++) S.Box(Dx + Dw * (I + .2) / 9, Ry + Rh + T * .3, Dw * .6 / 9, T * .4, White.Faded(.45)); Caps(S, Dx + Dw / 2, Ry + Rh + 2.3 * U, 1.25 * U, H.Is == Kind::Tower ? "Elevator" : "Garage door", White.Faded(.55), .5);
		for (size_t I = 0; I < All.size(); I++)
		{
			const Homes::Spot& P = All[I]; const Parked& G = H.Garage[I]; const bool bOn = int(I) == Spot; const double Cx = Ox + K * P.X, Cy = Oy + K * P.Z, Cs = std::cos(P.Yaw), Sn = std::sin(P.Yaw); const auto At = [&](double A, double B) { return Spot2{Cx + K * (A * Cs + B * Sn), Cy + K * (-A * Sn + B * Cs)}; }; // A to its left, B to its front, in metres
			const auto Shape = [&](std::initializer_list<Spot2> Half, const Ink& Front, const Ink& Back) { std::vector<Spot2> V; for (const Spot2& Q : Half) V.push_back(At(Q.X, Q.Y)); std::vector<Spot2> M(Half); for (size_t N = M.size(); N-- > 0;) V.push_back(At(-M[N].X, M[N].Y)); S.Fill(V, Back, Front, Cy - K * 2.3, Cy + K * 2.3); }; const auto Ring = [&](double Hw, double Hl, double Thick, const Ink& C) { S.Line({At(-Hw, -Hl), At(Hw, -Hl), At(Hw, Hl), At(-Hw, Hl)}, Thick, C, true); };
			const Ink Its = G.Light >= 0 ? Hue(G.Light, .15) : Lamp; for (int Q = 4; Q-- > 0;) { const double A = 1.35 + Q * .13, B = 2.75 + Q * .13; Shape({{A * .7, B}, {A, B * .82}, {A, -B * .82}, {A * .7, -B}}, Its.Faded(G.Light >= 0 ? .10 : .055), Its.Faded(G.Light >= 0 ? .10 : .055)); }
			if (G.On == Stand::Turntable) { S.Band({Cx, Cy}, 0, 360, K * 2.75, K * 2.95, White.Faded(.55)); S.Band({Cx, Cy}, 0, 360, 0, K * 2.75, White.Faded(.06)); } else if (G.On == Stand::Plinth) { Shape({{1.45, 2.85}, {1.45, -2.85}}, White.Faded(.10), White.Faded(.10)); Ring(1.45, 2.85, .22 * U, Its); }
			else if (G.On == Stand::Lift) { for (const double A : {-1.32, 1.32}) { S.Line({At(A * .62, -2.35), At(A * .62, 2.35)}, K * .42, White.Faded(.17)); for (const double B : {-2.3, 2.3}) { const Spot2 Q = At(A, B); S.Box(Q.X - K * .13, Q.Y - K * .13, K * .26, K * .26, Ink{.95, .72, .18, 1}, K * .05); } } } else Ring(1.3, 2.75, .12 * U, White.Faded(.24));
			const auto Car = [&](const std::string& Id, double Off, double A_) { if (Id.empty()) return; uint32_t Paint = 0x888888; for (const Auto& A : Autos) if (A.Id == Id) Paint = A.Paint; const Ink C = Toward(Hex(Paint), White, .07).Faded(A_); const auto M = [Off](double A, double B) { return Spot2{A, B + Off}; }; const Ink Glass{.03, .036, .046, A_};
				Shape({M(.62, 2.34), M(.88, 2.08), M(.96, 1.5), M(.95, -1.6), M(.86, -2.18), M(.70, -2.32)}, Toward(C, White, .16), Toward(C, Dark, .18)); Shape({M(.62, .92), M(.80, .55), M(.78, -1.05), M(.60, -1.55)}, Glass, Glass); Shape({M(.60, .28), M(.62, -.1), M(.60, -.88)}, Toward(C, White, .10), Toward(C, Dark, .10)); for (const double A : {-.70, .70}) { const Spot2 Q = At(A, 2.05 + Off); S.Box(Q.X - K * .09, Q.Y - K * .09, K * .18, K * .18, White.Faded(.9 * A_), K * .06); } if (G.bHoodUp && Off < .1) S.Line({At(-.62, 1.02 + Off), At(.62, 1.02 + Off)}, K * .10, White.Faded(.8 * A_)); };
			if (!G.Under.empty()) Car(G.Under, .42, .75); Car(G.Car, G.Under.empty() ? 0 : -.42, 1); if (bOn) { G.On == Stand::Turntable ? S.Band({Cx, Cy}, 0, 360, K * 3.05, K * 3.05 + .42 * U, Orange) : Ring(1.55, 3.0, .42 * U, Orange); }
			const Spot2 N = At(0, 3.45); const double Ns = 1.7 * U; const std::string Nr = std::to_string(I + 1); if (G.Car.empty() && G.Under.empty()) S.Text(Face::Strong, Cx, Cy + .8 * U, 2.4 * U, Nr, White.Faded(bOn ? 1 : .5), .5); else S.Text(Face::Strong, Clamp(N.X, Rx + U, Rx + Rw - U), Clamp(N.Y + .55 * U, Ry + 1.6 * U, Ry + Rh - .4 * U), Ns, Nr, bOn ? Orange : White.Faded(.7), .5); Hit(Cx - K * 2, Cy - K * 2.8, Cx + K * 2, Cy + K * 2.8, int(I));
		}
	}

	void HomeView::Draw(Sheet& S, const Estate& E, int Row, double Since, double Dt, const std::function<void(double, double, double, double, int, int)>& Target)
	{
		List(E); Row = std::clamp(Row, 0, int(L.size()) - 1); const double U = S.High / 100, X = 6 * U, W = 41 * U, Whole = S.Fade, Rx = X + W + 5 * U, Rw = S.Wide - 6 * U - Rx; const Home* const H = E.Find(Of); const Line Now = L[size_t(Row)]; if (Seen != Row && H) { Pick = std::max(0, Chosen(Now, E)); Seen = Row; Note.clear(); } Come = std::min(1., Come + Dt / .35);
		const bool bPlan = H && On == Tab::Cars, bStalls = H && (On == Tab::Garage || On == Tab::Cars);

		// Behind it all: the house, or its garage, in the light that was set.
		{
			const int Pic = PictureOf(std::string(bStalls ? "Stalls_" : H && (On == Tab::Rooms || On == Tab::Decor) ? "Rooms_" : "House_") + IdOf(Of)); const double Aspect = S.Wide / S.High, Of_ = 16. / 9; Spot2 A{0, 0}, B{1, 1}; if (Aspect > Of_) { const double C = (1 - Of_ / Aspect) / 2; A.Y = C; B.Y = 1 - C; } else { const double C = (1 - Aspect / Of_) / 2; A.X = C; B.X = 1 - C; }
			Ink C = White; if (H && (bStalls || On == Tab::Rooms || On == Tab::Decor)) { const Homes::Glow& G = bStalls ? H->Done.Garage : H->Done.House; C = Toward(LightOf(G), White, G.Tint < 0 ? .45 : .12); const double Lit = Mix(.30, 1, G.Bright); C = {C.R * Lit, C.G * Lit, C.B * Lit, 1}; } S.Box(0, 0, S.Wide, S.High, Dark); S.Picture(Pic, 0, 0, S.Wide, S.High, C, A, B); const Ink None = Dark.Faded(0), Heavy = Dark.Faded(.90), Top = Dark.Faded(.78); S.Shade(0, 0, S.Wide, 18 * U, Top, Top, None, None); S.Shade(0, 0, X + W + 1.5 * U, S.High, Heavy, Dark.Faded(.80), Heavy, Dark.Faded(.80)); S.Shade(X + W + 1.5 * U, 0, 34 * U, S.High, Dark.Faded(.80), None, Dark.Faded(.80), None);
			if (bPlan) S.Box(X + W + 1.5 * U, 0, S.Wide - X - W - 1.5 * U, S.High, Dark.Faded(.55)); S.Shade(0, 58 * U, S.Wide, 42 * U, None, None, Heavy, Heavy);
		}
		const std::string Name = H ? H->Name.empty() ? " " : H->Name : NameOf(Of); Caps(S, X, 16.4 * U, 1.5 * U, H && H->Name != NameOf(Of) ? std::string(NameOf(Of)) + ", " + Where_[size_t(Of)] : Where_[size_t(Of)], White.Faded(.7)); S.Text(Face::Strong, X, 21.4 * U, Fits(Face::Strong, 5 * U, Name, W), Name, White);

		// What can be changed.
		const double Head = 24 * U, High = std::min(3.9 * U, 62 * U / double(L.size())), Big = std::min(2.05 * U, High * .56); std::string Help;
		for (int I = 0; I < int(L.size()); I++)
		{
			const Line& R = L[size_t(I)]; const bool bOn = I == Row; const double In = Ease((Since - I * .012) / .26), Px = X - (1 - In) * 3 * U, Y = Head + I * High, Mid = Y + High * .5 + Big * .36; S.Fade = Whole * In; if (bOn) { S.Shade(Px, Y, W, High, White.Faded(.17), White.Faded(.10), White.Faded(.17), White.Faded(.10)); S.Box(Px, Y, .34 * U, High, Orange); } S.Box(Px, Y + High - .04 * U, W, .07 * U, White.Faded(.12));
			if (R.Is == Job::Tabs) { const int N = int(Tab::Count); const double Tw = (W - 1.4 * U) / N; for (int T = 0; T < N; T++) { const bool bIs = T == int(On); const double Tx = Px + 1 * U + T * Tw; S.Box(Tx, Y + High * .12, Tw - .5 * U, High * .76, bIs ? Orange : White.Faded(.12), .35 * U); S.Text(Face::Strong, Tx + Tw / 2 - .25 * U, Mid, Big * .95, TabNames[T], bIs ? Dark : White.Faded(.86), .5); Target(Tx, Y, Tx + Tw - .5 * U, Y + High, I, Card + T); } continue; }
			if (R.Is == Job::Get) { S.Text(Face::Plain, Px + 1.6 * U, Mid, Big, PriceOf(Of) > 0 ? "Opens for " + Dollars(PriceOf(Of)) + ", at its door" : "Get this house", White.Faded(bOn ? 1 : .8)); if (PriceOf(Of) > 0) { if (bOn) Help = "Walk up to a free one and open it there"; Target(X, Y, X + W, Y + High, I, Enter); continue; } const double Bw = 9 * U, Bx = Px + W - 1.3 * U - Bw; S.Box(Bx, Y + High * .16, Bw, High * .68, Orange, .35 * U); S.Text(Face::Strong, Bx + Bw / 2, Mid, Big * .92, "Get it, free", Dark, .5); Target(X, Y, X + W, Y + High, I, Enter); if (bOn) Help = "One of each kind may be yours. They are free for now"; continue; }
			std::string Left, V, Tip; double Share = -1; if (R.Is == Job::House) { Left = "House"; V = NameOf(Of); Tip = std::to_string(SpotsOf(Of).size()) + " places for cars, and " + std::to_string(std::count_if(SpotsOf(Of).begin(), SpotsOf(Of).end(), [](const Homes::Spot& P) { return P.bCanLift; })) + " of them can have a lift for two"; } else Say(R, E, Left, V, Share, Tip); if (bOn) Help = Tip;
			const bool bButton = V == "Enter"; const double Vw = 18.5 * U, Vx = Px + W - 1.6 * U - Vw / 2 - 1 * U; S.Text(Face::Plain, Px + 1.6 * U, Mid, Fits(Face::Plain, Big, Left, bButton ? W - 12 * U : W - Vw - 6.5 * U), Left, White.Faded(bOn ? 1 : .78));
			if (bButton) { const double Bw = 6.4 * U, Bx = Px + W - 1.3 * U - Bw; S.Box(Bx, Y + High * .16, Bw, High * .68, bOn ? Orange : White.Faded(.14), .35 * U); S.Text(Face::Strong, Bx + Bw / 2, Mid, Big * .92, R.Is == Job::Luck ? "Roll" : R.Is == Job::Fill ? "Bring" : "Back", bOn ? Dark : White.Faded(.86), .5); Target(X, Y, X + W, Y + High, I, 0); Target(Bx, Y, Bx + Bw, Y + High, I, Enter); continue; }
			double Mv = Mid; if (Share >= 0) { Mv -= High * .08; const double Lw = 14 * U; S.Box(Vx - Lw / 2, Y + High * .82, Lw, .28 * U, White.Faded(.16), .14 * U); S.Box(Vx - Lw / 2, Y + High * .82, std::max(.3 * U, Lw * Clamp(Share, 0, 1)), .28 * U, R.Is == Job::Tint && Share > 0 ? Hue((R.Nr ? H->Done.Garage : H->Done.House).Tint, .1) : Orange.Faded(bOn ? 1 : .6), .14 * U); }
			S.Text(Face::Strong, Vx, Mv, Fits(Face::Strong, Big, V.empty() ? " " : V, Vw - 1 * U), V, R.Is == Job::Name && bNames ? Orange : White.Faded(bOn ? 1 : .88), .5); if (R.Is == Job::Lamp && H->Garage[size_t(Spot)].Light >= 0) S.Box(Vx - Vw / 2 + .6 * U, Y + High * .28, High * .44, High * .44, Hue(H->Garage[size_t(Spot)].Light), High * .22); if (R.Is == Job::Friend) S.Box(Px + .6 * U, Y + High * .2, .4 * U, High * .6, Hex(People[size_t(R.Nr)].Paint), .2 * U);
			Target(X, Y, X + W, Y + High, I, R.Is == Job::Name ? Enter : 0); if (R.Is == Job::Name) continue; const Ink A = White.Faded(bOn ? .95 : .25); const double La = Vx - Vw / 2 - .6 * U, Ra = Vx + Vw / 2 + .6 * U, My = Y + High / 2; S.Line({{La + .7 * U, My - .95 * U}, {La - .25 * U, My}, {La + .7 * U, My + .95 * U}}, .3 * U, A); S.Line({{Ra - .7 * U, My - .95 * U}, {Ra + .25 * U, My}, {Ra - .7 * U, My + .95 * U}}, .3 * U, A); Target(La - 1.2 * U, Y, Vx, Y + High, I, -1); Target(Vx, Y, Ra + 1.2 * U, Y + High, I, 1);
		}
		S.Fade = Whole; if (!Help.empty()) S.Text(Face::Plain, X, 90.2 * U, Fits(Face::Plain, 1.95 * U, Help, S.Wide - 12 * U), Help, White.Faded(.82));

		// The pictures of what there is to choose.
		const auto Cards = CardsOf(Now, E); const double Cw = 21 * U, Ph = Cw * 2 / 3, Ch = Ph + 3.8 * U, Foot = 86.6 * U; const bool bCars = Now.Is == Job::Car || Now.Is == Job::Under; if (bPlan) Plan(S, *H, Rx, 14.5 * U, Rw, 47 * U, [&](double A, double B, double C, double D, int I) { Target(A, B, C, D, Row, Place + I); });
		if (!Cards.empty())
		{
			const int N = int(Cards.size()), Is = Chosen(Now, E), At = bCars ? std::clamp(Pick, 0, N - 1) : Is; const int Key = Row * 8 + int(On) + int(Of) * 1000; if (Key != Was) { Was = Key; Eased = At; Come = 0; } Eased += (At - Eased) * (1 - std::exp(-Dt * 12)); const double Gap = 1.3 * U, Step = Cw + Gap, All = N * Step - Gap, Push = Clamp((Eased + .5) * Step - Rw / 2, 0, std::max(0., All - Rw));
			for (const int Pass : {0, 1}) for (int I = 0; I < N; I++) if ((I == At) == (Pass == 1))
			{
				const Shown& C = Cards[size_t(I)]; const double Cx = Rx + I * Step - Push, Off = std::max(Rx - Cx, Cx + Cw - (Rx + Rw)); if (Off > 4.4 * U) continue; const double See = Clamp(1 - Off / (4.4 * U), 0, 1) * Ease((Come - std::abs(I - At) * .05) / .7), On_ = Clamp(1 - std::abs(Eased - I), 0, 1), G = 1 + .05 * On_ * (Pass ? 1 : 0), Bw = Cw * G, Bh = Ch * G, Bx = Cx - (Bw - Cw) / 2, By = Foot - Bh, Top = Bh - 3.8 * U; const bool bAt = I == At; if (See <= .02) continue; S.Fade = Whole * See;
				S.Shade(Bx, By, Bw, Bh, Ink{.15, .16, .185, .97}, Ink{.15, .16, .185, .97}, Ink{.05, .056, .068, .98}, Ink{.05, .056, .068, .98}); const double Dim = bAt ? 1 : .80;
				if (bCars) { if (I) { const double Pw = Bw * 1.02, Pt = Pw * 414 / 900; S.Picture(C.Picture, Bx + (Bw - Pw) / 2, By + Top * .60 - Pt / 2, Pw, Pt, Ink{Dim, Dim, Dim, 1}); } else { const double Mx = Bx + Bw / 2, My = By + Top / 2; S.Line({{Mx - 2.6 * U, My}, {Mx + 2.6 * U, My}}, .3 * U, White.Faded(.5)); } } else if (C.Picture >= 0) S.Picture(C.Picture, Bx, By, Bw, Top, Ink{Dim, Dim, Dim, 1});
				S.Text(Face::Strong, Bx + 1.3 * U, Foot - 1.25 * U, Fits(Face::Strong, 2.15 * U, C.Name, Bw - 2.6 * U), C.Name, White.Faded(bAt ? 1 : .8)); if (!C.Under.empty()) { const double Tw = Sheet::Width(Face::Strong, 1.5 * U, C.Under) + 1.4 * U; S.Box(Bx + Bw - Tw - .8 * U, By + .8 * U, Tw, 2.3 * U, Dark.Faded(.78), .4 * U); S.Text(Face::Strong, Bx + Bw - Tw / 2 - .8 * U, By + 2.45 * U, 1.5 * U, C.Under, White.Faded(.92), .5); }
				const double T = (bAt ? .24 : .1) * U; const Ink Line_ = bAt ? White : White.Faded(.18); S.Box(Bx, By, Bw, T, Line_); S.Box(Bx, By + T, T, Bh - T * 2, Line_); S.Box(Bx + Bw - T, By + T, T, Bh - T * 2, Line_); S.Box(Bx, By + Bh - T, Bw, T, Line_); if (I == Is) S.Box(Bx, By + Bh - .5 * U, Bw, .5 * U, Orange); if (See > .5) Target(std::max(Bx, Rx), By, std::min(Bx + Bw, Rx + Rw), Foot, Row, Card + I);
			}
			S.Fade = Whole; std::string Label = Now.Is == Job::House ? "Three kinds of houses" : Now.Is == Job::Theme ? "Ready looks" : bCars ? "Your cars" : NameOf(Part(Now.Nr)); Caps(S, Rx, Foot - Ch * 1.05 - 1.3 * U, 1.5 * U, Label, White.Faded(.75)); if (N * Step - Gap > Rw) S.Text(Face::Strong, Rx + Rw, Foot - Ch * 1.05 - 1.3 * U, 1.8 * U, At < 0 ? std::to_string(N) : std::to_string(At + (bCars ? 0 : 1)) + " / " + std::to_string(N - (bCars ? 1 : 0)), White.Faded(.65), 1);
		}
	}
}
