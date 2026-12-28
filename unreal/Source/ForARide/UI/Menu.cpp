#include "Menu.h"
#include <cstdio>
#include <cstdlib>
#include <iterator>

namespace Ride
{
	static const Ink White{1, 1, 1, 1}, Dark{.035, .043, .055, 1}, Orange{1, .353, .176, 1};
	static Ink Hex(uint32_t C) { return {(C >> 16 & 255) / 255., (C >> 8 & 255) / 255., (C & 255) / 255., 1}; }
	static std::string Whole(double V) { return std::to_string(int(std::lround(V))); }
	static Ink Toward(const Ink& A, const Ink& B, double T) { return {Mix(A.R, B.R, T), Mix(A.G, B.G, T), Mix(A.B, B.B, T), Mix(A.A, B.A, T)}; }
	static double Ease(double T) { T = Clamp(T, 0, 1); return 1 - (1 - T) * (1 - T) * (1 - T); }

	const std::vector<CarCard>& CarCards()
	{
		static const std::vector<CarCard> All = {
#include "Cards.inc"
		};
		return All;
	}

	const std::vector<std::string>& PictureNames()
	{
		static const std::vector<std::string> All = [] { std::vector<std::string> N; for (const CarCard& C : CarCards()) N.push_back("Card_" + C.Id); for (const char* P : {"Forest", "Canyon", "Highway", "Damp", "Evening", "Rain"}) N.push_back(std::string("Scene_") + P); for (const char* K : {"Orb_", "Shine_"}) for (int I = 0; I < 5; I++) N.push_back(K + std::to_string(I)); return N; }();
		return All;
	}
	static int PictureOf(const std::string& Name) { const auto& All = PictureNames(); for (size_t K = 0; K < All.size(); K++) if (All[K] == Name) return int(K); return -1; }

	// ---- what the garage has
	struct Named { const char* Name; uint32_t Color; };
	static constexpr Named Paints[] = {{"Jet Black", 0x0b0c0e}, {"Graphite", 0x3a3e43}, {"Nardo Grey", 0x7c7f82}, {"Liquid Silver", 0xb4b7ba}, {"Ice White", 0xf1f2f0}, {"Racing Red", 0xb10f14}, {"Dark Cherry", 0x4a0d16}, {"Burnt Orange", 0xd2490e}, {"Signal Yellow", 0xf0c000}, {"Lime", 0x7fb51b}, {"British Green", 0x0c3b27}, {"Miami Blue", 0x0a9cba}, {"Cobalt", 0x123f9e}, {"Midnight Blue", 0x101c3d}, {"Deep Purple", 0x3a1a5e}, {"Bronze", 0x6e5233}};
	static constexpr Named Finishes[] = {{"Gloss", 0}, {"Metallic", 0}, {"Pearl", 0}, {"Satin", 0}, {"Matte", 0}}; static constexpr Coat Coats[] = {{0, .35, 1}, {.62, .34, 1}, {.35, .24, 1}, {.35, .44, .22}, {.1, .66, 0}};
	static constexpr Named Rims[] = {{"As built", 0}, {"Black", 0x0d0e10}, {"Gunmetal", 0x3b3f45}, {"Silver", 0xb9bdc1}, {"White", 0xeceded}, {"Bronze", 0x7a5a34}, {"Gold", 0xb58f3c}, {"Red", 0xa01217}};
	static constexpr Named Calipers[] = {{"As built", 0}, {"Black", 0x111214}, {"Red", 0xc0141a}, {"Yellow", 0xf0c000}, {"Blue", 0x1548b8}, {"Acid Green", 0x9fd40f}, {"Orange", 0xe75900}, {"White", 0xeceded}};
	static constexpr Named Tints[] = {{"As built", 0}, {"Clear", 0}, {"Smoke", 0}, {"Dark", 0}, {"Limo", 0}}; static constexpr double TintOf[] = {-1, .18, .5, .72, .93}; static constexpr int Factory = 6;
	static const char* const PageNames[] = {"Drive", "Cars", "Garage", "Settings"}; static const char* const GarageRows[] = {"Paint", "Finish", "Rims", "Calipers", "Glass"}; static const char* const DriveRows[] = {"Where", "Weather"}; static const char* const SettingRows[] = {"Speed in", "Map", "Gauge size", "Gauge from the seat", "Sound", "Width of view"};

	static Named PaintOf(const Choices& C, int Car, int Nr) { const auto& Own = CarCards()[size_t(Car)].Paints; return Nr < int(Own.size()) ? Named{"Factory", Own[size_t(Nr)]} : Paints[size_t(Nr - Factory) % std::size(Paints)]; (void)C; }
	Dress Worn(const Choices& C, int Car)
	{
		const auto& L = C.Looks[size_t(Car)].Of; Dress D; D.Paint = Hex(PaintOf(C, Car, L[0]).Color); D.Finish = Coats[L[1]]; D.bRim = L[2] > 0; D.Rim = Hex(Rims[L[2]].Color); D.bCaliper = L[3] > 0; D.Caliper = Hex(Calipers[L[3]].Color); D.Tint = TintOf[L[4]]; return D;
	}
	static constexpr int Counts[] = {Factory + int(std::size(Paints)), int(std::size(Finishes)), int(std::size(Rims)), int(std::size(Calipers)), int(std::size(Tints))};

	std::string Choices::Text() const
	{
		char B[96]; std::string S; const auto Add = [&](const char* K, double V) { std::snprintf(B, sizeof B, "%s %.2f\n", K, V); S += B; }; Add("place", Place); Add("mood", Mood); Add("car", Car); Add("km", int(Measure)); Add("map", int(Map)); Add("gauge", Gauge); Add("volume", Volume); Add("view", View); Add("inside", bGaugeInside);
		for (size_t K = 0; K < Looks.size(); K++) for (size_t E = 0; E < 5; E++) Add((CarCards()[K].Id + "." + std::to_string(E)).c_str(), Looks[K].Of[E]);
		return S;
	}
	void Choices::Read(const std::string& From)
	{
		const std::string F = "\n" + From; const auto Get = [&F](const std::string& Key, double Low, double High, double Or) { const size_t At = F.find("\n" + Key + " "); if (At == std::string::npos) return Or; const double V = std::atof(F.c_str() + At + Key.size() + 2); return V >= Low && V <= High ? V : Or; }; const auto Nr = [&](const std::string& Key, int High, int Or) { return int(std::lround(Get(Key, 0, High, Or))); };
		Place = Nr("place", 9, Place); Mood = Nr("mood", 9, Mood); Car = Nr("car", 8, Car); Measure = Units(Nr("km", 1, int(Measure))); Map = MapWhen(Nr("map", 2, int(Map))); Gauge = Get("gauge", .6, 1.6, Gauge); Volume = Get("volume", 0, 1, Volume); View = Get("view", 50, 100, View); bGaugeInside = Nr("inside", 1, bGaugeInside) > 0;
		for (size_t K = 0; K < Looks.size(); K++) for (size_t E = 0; E < 5; E++) Looks[K].Of[E] = Nr(CarCards()[K].Id + "." + std::to_string(E), Counts[E] - 1, Looks[K].Of[E]);
	}

	// ---- getting about
	int Menu::Rows() const { return At == Drive ? 2 : At == Cars ? 1 : At == Garage ? 5 : int(std::size(SettingRows)); }
	int Menu::Count(const Choices&) const { return At == Drive ? int((Row ? Moods : Places).size()) : At == Cars ? int(CarCards().size()) : At == Garage ? Counts[Row] : 0; }
	int Menu::Chosen(const Choices& C) const { return At == Drive ? (Row ? C.Mood : C.Place) : At == Cars ? C.Car : At == Garage ? C.Looks[size_t(C.Car)].Of[size_t(Row)] : 0; }
	void Menu::Go(int To) { At = (To + Pages) % Pages; Row = At == Drive ? 1 : 0; }
	Menu::Asks Menu::Set(int Nr, Choices& C)
	{
		if (Nr < 0 || Nr >= Count(C) || Nr == Chosen(C)) return Asks::Nothing;
		if (At == Drive) { (Row ? C.Mood : C.Place) = Nr; return Row ? Asks::Mood : Asks::Place; }
		if (At == Cars) { C.Car = Nr; return Asks::Car; }
		C.Looks[size_t(C.Car)].Of[size_t(Row)] = Nr; return Asks::Look;
	}
	static void Turn(int Row, int By, Choices& C)
	{
		switch (Row) { case 0: C.Measure = C.Measure == Units::Miles ? Units::Kilometres : Units::Miles; break; case 1: C.Map = MapWhen((int(C.Map) + 3 + By) % 3); break; case 2: C.Gauge = Clamp(C.Gauge + By * .1, .6, 1.6); break; case 3: C.bGaugeInside = !C.bGaugeInside; break; case 4: C.Volume = Clamp(C.Volume + By * .1, 0, 1); break; default: C.View = Clamp(C.View + By * 5, 50, 100); }
	}
	Menu::Asks Menu::Take(Press P, Choices& C)
	{
		switch (P)
		{
		case Press::Up: Row = (Row + Rows() - 1) % Rows(); return Asks::Nothing; case Press::Down: Row = (Row + 1) % Rows(); return Asks::Nothing; case Press::NextPage: Go(At + 1); return Asks::Nothing; case Press::LastPage: Go(At - 1); return Asks::Nothing; case Press::Back: bOpen = false; return Asks::Go;
		case Press::Accept: if (At == Settings) { Turn(Row, 1, C); return Asks::Setting; } if (At == Garage) return Asks::Nothing; bOpen = false; return Asks::Go;
		default: { const int By = P == Press::Right ? 1 : -1; if (At == Settings) { Turn(Row, By, C); return Asks::Setting; } const int N = Count(C); return N > 1 ? Set((Chosen(C) + By + N) % N, C) : Asks::Nothing; }
		}
	}
	Menu::Asks Menu::Point(double X, double Y, bool bClick, Choices& C)
	{
		if (bClick) for (size_t K = Targets.size(); K-- > 0;)
		{
			const Target T = Targets[K]; if (X < T.X0 || X > T.X1 || Y < T.Y0 || Y > T.Y1) continue;
			if (T.Page != At) { Go(T.Page); return Asks::Nothing; }
			if (T.Card == -2) { bOpen = false; return Asks::Go; }
			Row = T.Row; if (At == Settings) { if (T.Card) Turn(Row, T.Card, C); return T.Card ? Asks::Setting : Asks::Nothing; }
			return T.Card >= 0 ? Set(T.Card, C) : Asks::Nothing;
		}
		return Asks::Nothing;
	}

	// ---- how it looks. All measures in hundredths of the screen's height. White lettering, one accent, thin lines, and pictures that speak for themselves.
	static std::string Upper(std::string T) { for (char& C : T) if (C >= 'a' && C <= 'z') C = char(C - 32); return T; }
	static double Caps(Sheet& S, double X, double Y, double Size, const std::string& T, const Ink& C, double Align = 0) { return S.Text(Face::Plain, X, Y, Size, Upper(T), C, Align, 1, 0, 0, .09); } // small lettering, set wide
	static Ink ClassInk(const std::string& C) { return C == "X" ? Hex(0x2fa84a) : C == "S2" ? Hex(0x2f63e0) : C == "S1" ? Hex(0x8f35c9) : C == "A" ? Hex(0xd22b35) : C == "B" ? Hex(0xe0701c) : Hex(0xcfa91c); }
	static double Badge(Sheet& S, const CarCard& Car, double X, double Y, double H, double Align = 0) // the class in its colour and the number beside it; gives back its width
	{
		const double Size = H * .80, F = Y + H * .785, A = Sheet::Width(Face::Strong, Size, Car.Class) + H * .56, N = Sheet::Width(Face::Strong, Size, std::to_string(Car.Score)) + H * .56, All = A + N; X -= All * Align; const Ink C = ClassInk(Car.Class);
		S.Shade(X, Y, A, H, Toward(C, White, .14), C, C, Toward(C, Dark, .22)); S.Text(Face::Strong, X + A / 2 - H * .03, F, Size, Car.Class, White, .5); S.Box(X + A, Y, N, H, Ink{.96, .965, .97, 1}); S.Text(Face::Strong, X + A + N / 2 - H * .03, F, Size, std::to_string(Car.Score), Dark, .5); return All;
	}
	static void Frame(Sheet& S, double X, double Y, double W, double H, double T, const Ink& C) { S.Box(X, Y, W, T, C); S.Box(X, Y + H - T, W, T, C); S.Box(X, Y + T, T, H - T * 2, C); S.Box(X + W - T, Y + T, T, H - T * 2, C); }
	static std::pair<std::string, std::string> Split(const std::string& Name) { const std::string N = Name.substr(5); const size_t K = N.find(' '); return {N.substr(0, K), N.substr(K + 1)}; } // maker and model

	Spot2 Menu::CardSize() const { return At == Cars ? Spot2{37, 21.5} : At == Drive ? Spot2{36, 20} : Spot2{12.5, 15.5}; }

	void Menu::Card(Sheet& S, const Choices& C, int Nr, double X, double Foot, double On) const // On: 1 for the chosen one, less on its way there
	{
		const double U = S.High / 100; const Spot2 Z = CardSize(); const double Grow = 1 + .05 * On, W = Z.X * U * Grow, H = Z.Y * U * Grow, Y = Foot - H + .5 * U * On; X -= (W - Z.X * U) / 2; const double Dim = Mix(.62, 1, On); const Ink Say = White.Faded(Mix(.72, 1, On)), Line = Toward(White.Faded(.13), White, On);
		if (At == Garage) // a ball in the paint itself; for glass, a pane
		{
			std::string Name; Ink Colour = White; int Fin = C.Looks[size_t(C.Car)].Of[1]; bool bBuilt = false;
			if (Row == 0) { const Named P = PaintOf(C, C.Car, Nr); Name = P.Name; Colour = Hex(P.Color); if (Name == "Factory") Name += " " + std::to_string(Nr + 1); } else if (Row == 1) { Name = Finishes[Nr].Name; Fin = Nr; Colour = Worn(C, C.Car).Paint; } else if (Row == 4) { Name = Tints[Nr].Name; bBuilt = !Nr; Fin = 0; Colour = Toward(Hex(0xb9c9d2), Hex(0x06070a), std::max(0., TintOf[Nr])); } else { const Named& P = Row == 2 ? Rims[Nr] : Calipers[Nr]; Name = P.Name; Colour = Hex(P.Color); bBuilt = !Nr; Fin = Row == 2 ? 1 : 0; }
			const double D = 9.6 * U * (1 + .10 * On); const Spot2 M{X + W / 2, Foot - 9.4 * U}; S.Band(M, 0, 360, D * .40, D * .56, Dark.Faded(.34), nullptr);
			{ const Ink None = Dark.Faded(0); S.Band(M, 0, 360, D * .56, D * .80, Dark.Faded(.34), &None); } // a soft shadow round it
			if (bBuilt) { S.Band(M, 0, 360, D * .46, D * .49, White.Faded(.45)); S.Text(Face::Strong, M.X, M.Y + 1 * U, 2.7 * U, "OEM", White.Faded(.8), .5); } else { const double R = D * .52; S.Picture(PictureOf("Orb_" + std::to_string(Fin)), M.X - R, M.Y - R, R * 2, R * 2, Colour); S.Picture(PictureOf("Shine_" + std::to_string(Fin)), M.X - R, M.Y - R, R * 2, R * 2, White); }
			if (On > .02) S.Band(M, 90 - 180 * On, 90 + 180 * On, D * .60, D * .60 + .26 * U, White);
			S.Text(Face::Plain, M.X, Foot - .9 * U, 1.95 * U, Name, Say, .5); return;
		}
		if (At == Drive) // a photograph, edge to edge
		{
			const std::string& Name = (Row ? Moods : Places)[size_t(Nr)]; const Ink L{Dim, Dim, Dim, 1}; const double Cut = .5 - .5 * (W / H) / (640. / 300); S.Picture(PictureOf("Scene_" + Name), X, Y, W, H, L, {std::max(0., Cut), 0}, {1 - std::max(0., Cut), 1}); const Ink None = Dark.Faded(0), Low = Dark.Faded(.86); S.Shade(X, Y + H * .45, W, H * .55, None, None, Low, Low); S.Text(Face::Strong, X + 2 * U, Foot - 1.9 * U + .5 * U * On, 3.4 * U, Name, Say);
		}
		else
		{
			const CarCard& Car = CarCards()[size_t(Nr)]; const auto [Maker, Model] = Split(Car.Name); const Ink T0 = Toward(Ink{.115, .125, .145, .90}, Ink{.20, .215, .245, .92}, On), T1 = Toward(Ink{.045, .05, .06, .96}, Ink{.06, .067, .08, .96}, On); S.Shade(X, Y, W, H, T0, T0, T1, T1);
			const double Pw = W * Mix(1.20, 1.34, On), Ph = Pw * 414 / 900, Px = X + W * .5 - Pw * .475, Py = Y + H * .735 - Ph * .845; S.Picture(PictureOf("Card_" + Car.Id), Px, Py, Pw, Ph, Ink{Dim, Dim, Dim, 1}); const Ink None = T1.Faded(0); S.Shade(X, Y + H * .62, W, H * .16, None, None, T1, T1); S.Box(X, Y + H * .78, W, H * .22, T1);
			Caps(S, X + 1.6 * U, Foot - 4.1 * U + .5 * U * On, 1.35 * U, Maker, White.Faded(Mix(.5, .7, On))); const double Room = W - 12.5 * U, Size = std::min(2.75 * U, 2.75 * U * Room / Sheet::Width(Face::Strong, 2.75 * U, Model)); S.Text(Face::Strong, X + 1.6 * U, Foot - 1.35 * U + .5 * U * On, Size, Model, Say); Badge(S, Car, X + W - 1.4 * U, Foot - 3.6 * U + .5 * U * On, 2.3 * U, 1);
		}
		Frame(S, X, Y, W, H, Mix(.10, .24, On) * U, Line); if (On > .02) S.Box(X, Y + H - .5 * U, W * On, .5 * U, Orange);
	}

	void Menu::Facts(Sheet& S, const Choices& C, double Dt)
	{
		const CarCard& Car = CarCards()[size_t(C.Car)]; const double U = S.High / 100, W = 30 * U, R = S.Wide - 6 * U, X = R - W; const bool bMiles = C.Measure == Units::Miles; const double Come = Ease(Since / .45); const Ink None = Dark.Faded(0), Side_ = Dark.Faded(.80 * Come); S.Shade(X - 26 * U, 0, 26 * U, 70 * U, None, Side_, None, None); S.Shade(X, 0, S.Wide - X, 70 * U, Side_, Side_, None, None);
		char T[16]; std::snprintf(T, sizeof T, "%.2f", Car.Sixty); struct Fact { const char* Name; std::string Value; const char* Unit; }; const Fact F[4] = {{"Power", Whole(Car.Power), "hp"}, {bMiles ? "0–60 mph" : "0–97 km/h", T, "s"}, {"Top speed", Whole(Car.Top * (bMiles ? 2.23694 : 3.6)), bMiles ? "mph" : "km/h"}, {"Weight", Whole(Car.Weight * (bMiles ? 2.20462 : 1)), bMiles ? "lb" : "kg"}};
		double Y = 17 * U; for (int K = 0; K < 4; K++) { const double Fx = X + (K % 2) * W * .54, Fy = Y + (K / 2) * 9.4 * U; Caps(S, Fx, Fy, 1.4 * U, F[K].Name, White.Faded(.6)); const double Vw = S.Text(Face::Strong, Fx, Fy + 5 * U, 5.2 * U, F[K].Value, White); S.Text(Face::Plain, Fx + Vw + .7 * U, Fy + 5 * U, 2 * U, F[K].Unit, White.Faded(.7)); }
		Y += 18.6 * U; S.Box(X, Y, W, .1 * U, White.Faded(.22)); static const char* const Names[] = {"Speed", "Acceleration", "Launch", "Handling", "Braking"};
		for (size_t K = 0; K < 5; K++) { Bars[K] += (Car.Bars[K] - Bars[K]) * (1 - std::exp(-Dt * 7)); const double By = Y + (3.6 + double(K) * 4.3) * U; S.Text(Face::Plain, X, By, 1.9 * U, Names[K], White.Faded(.85)); char V[8]; std::snprintf(V, sizeof V, "%.1f", Bars[K] * 10); S.Text(Face::Strong, R, By, 2.2 * U, V, White, 1); S.Box(X, By + 1 * U, W, .22 * U, White.Faded(.20)); if (Bars[K] > .004) S.Shade(X, By + .92 * U, W * Bars[K], .38 * U, White.Faded(.75), White, White.Faded(.75), White); }
	}

	void Menu::Options(Sheet& S, const Choices& C)
	{
		const double U = S.High / 100, X = 6 * U, W = 74 * U; const Ink None = Dark.Faded(0), Low = Dark.Faded(.82); S.Shade(0, 0, 86 * U, S.High, Low, Low, Low, Low); S.Shade(86 * U, 0, 34 * U, S.High, Low, None, Low, None);
		for (int I = 0; I < Rows(); I++)
		{
			const bool bOn = I == Row; const double Y = (24 + I * 8.6) * U, Come = Ease((Since - I * .03) / .32), Px = X - (1 - Come) * 4 * U; std::string V; switch (I) { case 0: V = C.Measure == Units::Miles ? "Miles" : "Kilometres"; break; case 1: V = C.Map == MapWhen::Auto ? "When roads meet" : C.Map == MapWhen::Always ? "Always" : "Never"; break; case 2: V = Whole(C.Gauge * 100) + "%"; break; case 3: V = C.bGaugeInside ? "On" : "Off"; break; case 4: V = Whole(C.Volume * 100) + "%"; break; default: V = Whole(C.View) + "°"; }
			S.Fade *= Come; if (bOn) { S.Shade(Px, Y, W, 8.6 * U, White.Faded(.16), White.Faded(.03), White.Faded(.16), White.Faded(.03)); S.Box(Px, Y, .45 * U, 8.6 * U, Orange); } S.Box(Px, Y + 8.55 * U, W, .1 * U, White.Faded(.16)); S.Text(Face::Plain, Px + 2.6 * U, Y + 5.35 * U, 2.9 * U, SettingRows[I], White.Faded(bOn ? 1 : .72)); const double Mid = Px + W - 14 * U; S.Text(Face::Strong, Mid, Y + 5.35 * U, 2.9 * U, V, White.Faded(bOn ? 1 : .85), .5);
			const Ink A = White.Faded(bOn ? .95 : .3); const double L = Mid - 11.5 * U, R = Mid + 11.5 * U, My = Y + 4.35 * U; S.Line({{L + .8 * U, My - 1.05 * U}, {L - .3 * U, My}, {L + .8 * U, My + 1.05 * U}}, .34 * U, A); S.Line({{R - .8 * U, My - 1.05 * U}, {R + .3 * U, My}, {R - .8 * U, My + 1.05 * U}}, .34 * U, A); S.Fade /= std::max(Come, 1e-6);
			Targets.push_back({Px, Y, Px + W, Y + 8.6 * U, At, I, 0}); Targets.push_back({L - 2 * U, Y, Mid - 1 * U, Y + 8.6 * U, At, I, -1}); Targets.push_back({Mid + 1 * U, Y, R + 2 * U, Y + 8.6 * U, At, I, 1});
		}
	}

	void Menu::Draw(Sheet& S, const Choices& C, double Dt)
	{
		Shown = Clamp(Shown + (bOpen ? 1 : -1) * Dt / .28, 0, 1); Targets.clear(); if (Shown <= 0) { Was = -1; return; }
		const double U = S.High / 100, Side = 6 * U, In = Ease(Shown); const int Now = At * 16 + (At == Settings ? 0 : Row), N = Count(C), Pick = Chosen(C); if (Now != Was) { Since = Was < 0 ? -.05 : 0; Eased = Pick; Was = Now; if (At != Cars) Bars = {}; } Since += Dt; Eased += (Pick - Eased) * (1 - std::exp(-Dt * 12)); Tab += (At - Tab) * (1 - std::exp(-Dt * 14));
		S.Fade = In; const Ink None = Dark.Faded(0), Top = Dark.Faded(.72), Low = Dark.Faded(.90); S.Shade(0, 0, S.Wide, 20 * U, Top, Top, None, None); if (At != Settings) { const Ink Half = Dark.Faded(.55); S.Shade(0, 56 * U, S.Wide, 18 * U, None, None, Half, Half); S.Shade(0, 74 * U, S.Wide, 26 * U, Half, Half, Low, Low); } if (At == Settings) Options(S, C); // the picture darkens softly where words lie on it
		if (At == Cars) Facts(S, C, Dt);

		// The pages, along the top: words alone, and a line that slides to the one that is open.
		const double Ty = (7.2 - 3 * (1 - In)) * U; double X = Side + S.Text(Face::Strong, Side, Ty, 3.5 * U, "For a Ride", White) + 7 * U; std::array<double, Pages> Xs{}, Ws{};
		for (int P = 0; P < Pages; P++) { const double W = Caps(S, X, Ty - .35 * U, 1.95 * U, PageNames[P], White.Faded(Mix(.55, 1, Clamp(1 - std::abs(Tab - P), 0, 1)))); Xs[size_t(P)] = X; Ws[size_t(P)] = W; Targets.push_back({X - 1.5 * U, Ty - 4 * U, X + W + 1.5 * U, Ty + 2.4 * U, P, 0, -1}); X += W + 4.6 * U; }
		const size_t T0 = size_t(Clamp(Tab, 0, Pages - 1)), T1 = std::min(T0 + 1, size_t(Pages - 1)); const double Tf = Tab - double(T0); S.Box(Mix(Xs[T0], Xs[T1], Tf), Ty + 1.1 * U, Mix(Ws[T0], Ws[T1], Tf), .34 * U, Orange);

		// Which car: its maker small, its name as large as there is room.
		if (At == Cars || At == Garage)
		{
			const CarCard& Car = CarCards()[size_t(C.Car)]; const auto [Maker, Model] = Split(Car.Name); const double Come = Ease(Since / .4), Px = Side - (1 - Come) * 4 * U, Room = (At == Cars ? S.Wide - 48 * U : S.Wide * .62) - Side, Size = std::min(10 * U, 10 * U * Room / Sheet::Width(Face::Strong, 10 * U, Model)); S.Fade = In * Come;
			Caps(S, Px, 17.6 * U, 2 * U, Car.Name.substr(0, 4) + "  " + Maker, White.Faded(.75)); S.Text(Face::Strong, Px - Size * .02, 17.6 * U + Size * .95, Size, Model, White); Badge(S, Car, Px, 17.6 * U + Size * .95 + 2.6 * U, 3.3 * U); S.Fade = In;
		}

		// A few words of help at the foot, quiet.
		const double Hy = S.High - 3.4 * U; const auto Keys = [&](double Kx, std::initializer_list<std::pair<const char*, const char*>> L, bool bRight) { if (bRight) for (const auto& [A, B] : L) Kx -= Sheet::Width(Face::Strong, 1.6 * U, A) + Sheet::Width(Face::Plain, 1.75 * U, B) + 4.4 * U; for (const auto& [A, B] : L) { const double Wa = Sheet::Width(Face::Strong, 1.6 * U, A) + 1.1 * U; S.Box(Kx, Hy - 1.75 * U, Wa, 2.35 * U, White.Faded(.16), .35 * U); S.Text(Face::Strong, Kx + .55 * U, Hy, 1.6 * U, A, White.Faded(.95)); Kx += Wa + .8 * U; Kx += S.Text(Face::Plain, Kx, Hy, 1.75 * U, B, White.Faded(.7)) + 2.5 * U; } };
		if (At == Settings) Keys(Side, {{"A D", "Change"}, {"W S", "Next"}}, false); else if (At == Garage) Keys(Side, {{"A D", "Try it on"}, {"W S", "Next part"}}, false); else Keys(Side, {{"A D", "Choose"}, {"Enter", "Drive"}}, false);
		Keys(S.Wide - Side + 2.5 * U, {{"Q E", "Pages"}, {"Esc", "Back to the road"}}, true); if (At == Settings) { S.Fade = 1; return; }

		// The rows, and the cards of the one that is chosen.
		const Spot2 Z = CardSize(); const double Foot = S.High - 8.6 * U, Names = Foot - (Z.Y + (At == Garage ? 1.2 : 4.4)) * U; X = Side;
		if (Rows() > 1) for (int R = 0; R < Rows(); R++) { const char* Nm = At == Garage ? GarageRows[R] : DriveRows[R]; const double W = S.Text(Face::Strong, X, Names, 3.2 * U, Nm, White.Faded(R == Row ? 1 : .62)); if (R == Row) S.Box(X, Names + 1.05 * U, W * Ease(Since / .3), .3 * U, Orange); Targets.push_back({X - U, Names - 3 * U, X + W + U, Names + 1.8 * U, At, R, -1}); X += W + 4 * U; }
		if (At == Drive) { const double W = 27 * U, H = 7.4 * U, Bx = S.Wide - Side - W, By = Names - 5.4 * U; const Ink A = Toward(Orange, White, .10), B = Toward(Orange, Ink{.80, .16, .06, 1}, .55); S.Shade(Bx, By, W, H, A, Orange, Orange, B); S.Text(Face::Strong, Bx + 2.6 * U, By + 5.15 * U, 4.4 * U, "Drive", White); for (int E = 0; E < 2; E++) { const double Ax = Bx + W - (4.8 - E * 1.7) * U, My = By + H / 2; S.Line({{Ax, My - 1.35 * U}, {Ax + 1.35 * U, My}, {Ax, My + 1.35 * U}}, .42 * U, White.Faded(E ? 1 : .55)); } Targets.push_back({Bx, By, Bx + W, By + H, At, Row, -2}); }
		const double W = Z.X * U, Gap = (At == Garage ? .7 : 1.4) * U, All = N * (W + Gap) - Gap, Room = S.Wide - Side * 2, Push = Clamp((Eased + .5) * (W + Gap) - Room / 2, 0, std::max(0.0, All - Room)); // the chosen one stays near the middle
		for (int Pass : {0, 1}) for (int I = 0; I < N; I++) // the chosen one last, over the others
		{
			const double On = Clamp(1 - std::abs(Eased - I), 0, 1); if ((I == Pick) != (Pass == 1)) continue; const double Come = Ease((Since - Clamp(I - Eased + 3, 0, 9) * .028) / .36), Cx = Side + I * (W + Gap) - Push + (1 - Come) * 6 * U; if (Cx > S.Wide || Cx + W < 0) continue; S.Fade = In * Come; Card(S, C, I, Cx, Foot, On * On * (3 - 2 * On)); Targets.push_back({Cx, Foot - Z.Y * U, Cx + W, Foot, At, Row, I});
		}
		S.Fade = 1;
	}
}
