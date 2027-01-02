#include "Customs/Customs.h"
#include <algorithm>
#include <cmath>
#include <sstream>
#include "Money/Skills.h"
#include "Tune/Builds.h"

namespace Ride::Customs
{
	// ---- what things cost
	namespace Prices
	{
		constexpr double Coat = 1800, Of[] = {0, 400, 900, 600, 600, 3500, 7000, 8000, 1800, 1600, 2600, 1400}, Second = 1200, Stripes = 600, Kit = 14000, Rims = 4500, RimInk = 900, Rubber = 1400, Widths = 600, Caliper = 400, Glass = 350, Smoke = 250, Tail = 450, Glow = 500, Accent = 400, Plate = 60, Springs = 1500, Dials = 2200, Part = 1500;
		constexpr std::array<double, TrimParts> Hide{2600, 1200, 1500, 500, 400, 800, 700, 400, 350};
	}
	static Choices& Scratch() { static Choices C; return C; } // the page's own choices, only to work with
	static Choices& With(const Piece& P) { Choices& C = Scratch(); PutOn(C, P); return C; }
	Piece PieceOf(const Choices& C, int Car) { const size_t K = size_t(Car); return {Car, C.Looks[K], C.Bays[K], C.Under[K], C.Cabins[K]}; }
	std::string Wears(const Piece& P) { return WornText(With(P)); }
	bool Framed(Choices& C, int But) { const Homes::Home* const H = C.Houses.Find(Homes::Kind::Shop); const std::string T = H && H->bFrames ? FrameText(*H) : ""; bool bNew = false; for (size_t K = 0; K < C.Looks.size(); K++) if (int(K) != But && Plated(int(K)) && C.Looks[K].Frame != T) { C.Looks[K].Frame = T; bNew = true; } return bNew; }
	void PutOn(Choices& C, const Piece& P) { const size_t K = size_t(P.Car); C.Looks[K] = P.Is; C.Bays[K] = P.Heart; C.Under[K] = P.Under; C.Cabins[K] = P.Lights; C.Car = P.Car; }
	Piece CameIn(int Car) { static const Choices Fresh_; Piece P = PieceOf(Fresh_, std::clamp(Car, 0, int(CarsMost) - 1)); if (CarCards()[size_t(P.Car)].Id == "gt2rs") P.Is.Of[0] = 0; return P; }
	double PartsCost(const Piece& From, const Piece& To)
	{
		const Look &A = From.Is, &B = To.Is; const Look Own = CameIn(To.Car).Is; double Sum = 0; const auto At = [&](int K) { return A.Of[size_t(K)] != B.Of[size_t(K)]; }; const auto Mixed = [&](int Slot_, int Mix_) { return At(Slot_) || A.Mixed[size_t(Mix_)] != B.Mixed[size_t(Mix_)]; }; const auto Skin = [](int Nr) { return Prices::Of[size_t(std::clamp(Nr, 0, 11))]; };
		if ((Mixed(0, 0) || At(1)) && !(B.Of[0] == Own.Of[0] && B.Of[1] == Own.Of[1])) Sum += Prices::Coat + Skin(B.Of[1]); if (B.Of[5] && (Mixed(5, 1) || At(6))) Sum += Prices::Second + Skin(B.Of[6] - 1) / 2; if (B.Of[7] && (At(7) || Mixed(8, 2))) Sum += Prices::Stripes; // own mixtures count only when they are on the car; a changed mixture under another card costs what the card costs
		if (B.Of[3] && At(3)) Sum += Prices::Caliper; if (B.Of[4] && At(4)) Sum += Prices::Glass; if (B.Of[11] && At(11)) Sum += Prices::Smoke; if (B.Of[12] && At(12)) Sum += Prices::Smoke; if (B.Of[13] && At(13)) Sum += Prices::Tail; if (B.Of[9] && Mixed(9, 3)) Sum += Prices::Glow; if (B.Of[10] && Mixed(10, 4)) Sum += Prices::Accent; if (A.Plate != B.Plate || A.Says != B.Says) Sum += Prices::Plate;
		if (B.Kit != A.Kit && B.Kit != Own.Kit && B.Kit) Sum += Prices::Kit; for (unsigned New = B.Parts & ~A.Parts; New; New &= New - 1) Sum += Prices::Part;
		if (B.Rims && B.Rims != A.Rims) Sum += Prices::Rims; else if (B.Rims) for (size_t E = 0; E < 2; E++) { if (A.End[E].Size != B.End[E].Size || A.End[E].Width != B.End[E].Width || A.End[E].Concave != B.End[E].Concave) Sum += Prices::Widths; if (A.End[E].Kind != B.End[E].Kind) Sum += Prices::Rubber / 2; } if (B.Of[2] && At(2)) Sum += Prices::RimInk; if (A.Ride != B.Ride && B.Ride != Own.Ride) Sum += Prices::Springs; if (!(From.Under == To.Under) && !To.Under.bStock()) Sum += Prices::Dials;
		for (size_t P = 0; P < TrimParts; P++) if (!(A.Cabin.Of[P] == B.Cabin.Of[P]) && B.Cabin.Of[P].Ink >= 0) Sum += Prices::Hide[P];
		if (const CabinLook Mine = CameIn(To.Car).Lights; !(From.Lights == To.Lights) && !(To.Lights == Mine) && (To.Lights.bLeds || To.Lights.bStars)) Sum += Prices::Accent;
		for (size_t S = 0; S < size_t(Bay::Slot::Many); S++) if (const size_t N = To.Heart.Parts[S]; N && N != From.Heart.Parts[S]) { const auto& L = Bay::PartsFor(Bay::Slot(S)); Sum += L[std::min(N, L.size() - 1)].Price; } return Sum;
	}

	// ---- what a car is like, in the customer's eyes
	struct Seen { uint32_t Ink = 0; int Fin = 0; int Seats = -1; double Hp = 0, Sixty = 0, Low = 0; bool bRims = false, bKit = false, bGlow = false, bStripes = false; double Dark = 0; };
	static uint32_t Byte_(const Ink& C) { const auto B = [](double V) { return uint32_t(std::lround(std::clamp(V, 0., 1.) * 255)); }; return B(C.R) << 16 | B(C.G) << 8 | B(C.B); }
	static Seen LooksAt(const Piece& P, bool bFigures)
	{
		Choices& C = With(P); const Dress D = Worn(C, P.Car); Seen S; S.Ink = Byte_(D.Paint); S.Fin = P.Is.Of[1]; S.Seats = P.Is.Cabin.Of[0].Ink; S.Low = P.Is.Ride; S.bRims = P.Is.Rims > 0; S.bKit = P.Is.Kit != CameIn(P.Car).Is.Kit && WithOf(C, P.Car).Kit >= 0; S.bGlow = D.bGlow; S.bStripes = D.Stripes > 0; S.Dark = D.Tint; if (bFigures) { const Rated R = RatedOf(SpecOf(C, P.Car)); S.Hp = R.Power; S.Sixty = R.Sixty; } return S;
	}
	struct Lab { double L, A, B; }; // colours as far apart as the eye finds them
	static Lab LabOf(uint32_t V)
	{
		const auto In = [V](int S) { const double C = (V >> S & 255) / 255.; return C <= .04045 ? C / 12.92 : std::pow((C + .055) / 1.055, 2.4); }; const double R = In(16), G = In(8), B = In(0); const auto F = [](double T) { return T > .008856 ? std::cbrt(T) : 7.787 * T + 16. / 116; };
		const double X = F((.4124 * R + .3576 * G + .1805 * B) / .9505), Y = F(.2126 * R + .7152 * G + .0722 * B), Z = F((.0193 * R + .1192 * G + .9505 * B) / 1.089); return {116 * Y - 16, 500 * (X - Y), 200 * (Y - Z)};
	}
	static double Apart(uint32_t V, uint32_t W) { const Lab A = LabOf(V), B = LabOf(W); return std::hypot((A.L - B.L) * .7, A.A - B.A, A.B - B.B); } // light and dark weigh less: paint looks different at every hour
	static double Near_(uint32_t V, uint32_t W) { return std::clamp((45 - Apart(V, W)) / 30, 0., 1.); }
	static double Matching(const Piece& P) // three loud colours that have nothing to do with each other are one too many
	{
		const Dress D = Worn(With(P), P.Car); std::vector<double> Hues; const auto Add = [&](uint32_t V) { const Lab Q = LabOf(V); if (std::hypot(Q.A, Q.B) < 32 || Q.L < 14) return; const double H = std::atan2(Q.B, Q.A) * 180 / Pi; for (const double O : Hues) if (std::abs(std::remainder(H - O, 360)) < 45) return; Hues.push_back(H); };
		Add(Byte_(D.Paint)); if (D.bSecond) Add(Byte_(D.Second)); if (D.Stripes) Add(Byte_(D.Stripe)); if (D.bCaliper) Add(Byte_(D.Caliper)); for (const TrimPart K : {TrimPart::Main, TrimPart::Insert, TrimPart::Dash}) if (const int V = P.Is.Cabin.Of[size_t(K)].Ink; V >= 0) Add(uint32_t(V)); return Hues.size() <= 2 ? 1 : Hues.size() == 3 ? .88 : .75;
	}
	static double MetBy(const Wish& W, const Seen& S)
	{
		const auto Way = [&](double Is) { const double Long = W.To - W.From; return std::abs(Long) < 1e-9 ? 1. : std::clamp((Is - W.From) / Long, 0., 1.); }; const auto Steep = [](double T) { return T >= .999 ? 1 : T * T * .85; }; // almost there is not there
		switch (W.Is)
		{
		case Want::Paint: return Near_(S.Ink, uint32_t(W.To)); case Want::Finish: return S.Fin == int(W.To); case Want::Seats: return S.Seats < 0 ? 0 : Near_(uint32_t(S.Seats), uint32_t(W.To)); case Want::Power: return Steep(Way(S.Hp)); case Want::Sixty: return Steep(Way(S.Sixty)); case Want::Low: return Steep(Way(S.Low)); case Want::Rims: return S.bRims; case Want::Kit: return S.bKit; case Want::Glow: return S.bGlow; case Want::Glass: return S.Dark >= .7; case Want::Stripes: return S.bStripes;
		case Want::Clean: return S.bKit || S.bGlow || S.bStripes ? 0 : 1; default: return 0;
		}
	}

	// ---- who comes in
	static constexpr const char* People_[] = {"Marcus", "Elena", "Dre", "Sofia", "Hank", "Priya", "Victor", "Naomi", "Cal", "Yuki", "Rosa", "Theo", "Amara", "Jonah", "Mei", "Gus", "Lena", "Omar", "Tess", "Frankie", "Iris", "Kofi", "Ray", "Camille"};
	const char* NameOf(Taste T) { static constexpr const char* N[] = {"Racer", "Collector", "Show-off", "Daily driver"}; return N[std::min<size_t>(size_t(T), 3)]; }
	struct Tone_ { const char* Name; uint32_t V; int Nr; };
	static const std::vector<Tone_>& Colours() { static const std::vector<Tone_> L = {{"jet black", 0x0b0c0e, 0}, {"graphite", 0x3a3e43, 1}, {"silver", 0xb4b7ba, 3}, {"white", 0xf1f2f0, 4}, {"racing red", 0xb10f14, 5}, {"dark cherry", 0x4a0d16, 6}, {"burnt orange", 0xd2490e, 7}, {"yellow", 0xf0c000, 8}, {"lime", 0x7fb51b, 9}, {"British green", 0x0c3b27, 10}, {"Miami blue", 0x0a9cba, 11}, {"cobalt blue", 0x123f9e, 12}, {"midnight blue", 0x101c3d, 13}, {"deep purple", 0x3a1a5e, 14}, {"bronze", 0x6e5233, 15}, {"champagne gold", 0xb79a5d, 22}, {"emerald", 0x0a6b3f, 29}, {"hot pink", 0xd21d6f, 38}}; return L; } // Nr: of the cards in the garage
	static constexpr Tone_ Leathers[] = {{"black", 0x1b1b1d, 0}, {"cognac", 0x6b452f, 2}, {"cream", 0xcfc5b2, 3}, {"tan", 0x967558, 4}, {"dark red", 0x46181c, 5}, {"navy", 0x26314a, 6}, {"dark green", 0x24382c, 7}, {"white", 0xdcdad4, 8}, {"gray", 0x8b8d90, 12}, {"chocolate", 0x45322a, 14}}; static constexpr int OwnPaints = 6; // Nr: of the ready sets
	static constexpr const char* Skins[] = {"gloss", "metallic", "pearl", "satin", "matte", "chrome", "carbon fiber", "forged carbon", "brushed metal", "candy", "color-shift", "metal flake"};
	static std::string NameOfInk(uint32_t V, bool bSeats) { if (bSeats) { for (const Tone_& T : Leathers) if (T.V == V) return T.Name; } else for (const Tone_& T : Colours()) if (T.V == V) return T.Name; return "that color"; }
	Ticket Comes(uint32_t Seed, int Stars, Piece* Answer)
	{
		uint32_t R = Seed * 2654435761u + 17; const auto Roll = [&R](uint32_t N) { R ^= R << 13; R ^= R >> 17; R ^= R << 5; return N ? (R >> 4) % N : 0u; }; if (!R) R = 1; for (int K = 0; K < 4; K++) Roll(9); Ticket T; T.Seed = Seed; T.Stars = std::clamp(Stars, 1, 5); T.Who = People_[Roll(uint32_t(std::size(People_)))]; T.Likes = Taste(Roll(uint32_t(Taste::Many)));
		static constexpr const char* Cars_[] = {"rx7", "m4", "nismo", "trackhawk", "gtd", "huracan", "gt2rs", "mclaren", "svj"}; static constexpr int Many[] = {4, 5, 7, 9, 9}; const int Car = CarNr(Cars_[Roll(uint32_t(Many[T.Stars - 1]))]); T.Car = CameIn(Car); const std::string& Id = CarCards()[size_t(Car)].Id; const bool bSeats = HasTrim(Id, TrimPart::Main) && !bPainted(Id, TrimPart::Main); bool bKits = false; for (const BodyKit& K : Kits()) bKits |= K.Car == Id && !T.Car.Is.Kit; Piece To = T.Car; std::vector<Want> L; const auto Has_ = [&L](Want W) { return std::find(L.begin(), L.end(), W) != L.end(); }; const auto Asks = [&](Want W) { if (!Has_(W)) L.push_back(W); };
		const int Most = std::min(2 + (T.Stars + 1) / 2 + int(Roll(2)), 6); std::vector<Want> Pool; switch (T.Likes) { case Taste::Racer: Asks(Roll(2) ? Want::Sixty : Want::Power); Pool = {Want::Low, Want::Rims, Want::Paint, Want::Stripes, Want::Finish, Want::Seats}; break; case Taste::Collector: Asks(Want::Clean); Asks(Want::Paint); Pool = {Want::Seats, Want::Power, Want::Finish, Want::Rims}; break; case Taste::Show: Asks(Want::Finish); Asks(Want::Paint); Pool = {Want::Glow, Want::Low, Want::Rims, Want::Glass, Want::Kit, Want::Seats, Want::Stripes}; break; default: Asks(Want::Paint); Pool = {Want::Seats, Want::Glass, Want::Power, Want::Rims, Want::Low}; break; }
		while (int(L.size()) < Most && !Pool.empty()) { const size_t K = Roll(uint32_t(Pool.size())); const Want W = Pool[K]; Pool.erase(Pool.begin() + long(K)); if (W == Want::Seats && !bSeats) continue; if (W == Want::Kit && (T.Stars < 2 || !bKits)) continue; Asks(W); }
		const Seen Was = LooksAt(T.Car, true); std::vector<Wish> Out; Piece Before = To; double Spent = 0; const auto Note = [&](Want W, double Aim, double From) { const double Cost = PartsCost(Before, To); Spent += Cost; Out.push_back({W, Aim, From, std::round(Cost * 1.15 / 50) * 50}); Before = To; };
		if (Has_(Want::Paint) || Has_(Want::Finish)) // one visit to the booth for both
		{
			const Tone_* Pick = nullptr; for (int Tries = 0; Tries < 40; Tries++) { Pick = &Colours()[Roll(uint32_t(Colours().size()))]; if (Apart(Pick->V, Was.Ink) > 50) break; } if (Has_(Want::Paint)) To.Is.Of[0] = OwnPaints + Pick->Nr; if (Has_(Want::Paint)) Note(Want::Paint, Pick->V, Was.Ink);
			if (Has_(Want::Finish)) { static constexpr int Loud[] = {2, 9, 10, 11, 4, 5, 8}, Calm_[] = {1, 2, 3, 4}; To.Is.Of[1] = T.Likes == Taste::Show ? Loud[Roll(T.Stars > 2 ? 7 : 5)] : Calm_[Roll(4)]; if (Has_(Want::Paint)) { Piece Plain_ = To; Plain_.Is.Of[1] = 0; const double More = PartsCost(T.Car, To) - PartsCost(T.Car, Plain_); Spent += More; Out.push_back({Want::Finish, double(To.Is.Of[1]), 0, std::round(More * 1.15 / 50) * 50}); Before = To; } else Note(Want::Finish, To.Is.Of[1], 0); }
		}
		if (Has_(Want::Seats)) { const Tone_& Q = Leathers[Roll(uint32_t(std::size(Leathers)))]; To.Is.Cabin = Wearing(Id, size_t(Q.Nr)); Note(Want::Seats, double(Q.V), 0); }
		if (Has_(Want::Kit)) { To.Is.Kit = 1; if (!LooksAt(To, false).bKit) To.Is.Kit = T.Car.Is.Kit; else Note(Want::Kit, 1, 0); }
		if (Has_(Want::Rims)) { const auto& All = RimStyles(); const int Style = int(Roll(uint32_t(All.size()))); const RimSet Q = Fresh(Car, Style, WithOf(With(To), Car)); To.Is.Rims = Style + 1; To.Is.End = Q.End; Note(Want::Rims, 1, 0); }
		if (Has_(Want::Low)) { const auto Q = RimsOf(With(To), Car); const double Least = RideLimits(Car, Q ? &*Q : nullptr, WithOf(Scratch(), Car)).Min, Aim = -5 * std::floor(-std::max(Least, -15. - 5 * Roll(4)) / 5); if (Aim <= -10) { To.Is.Ride = Aim; Note(Want::Low, Aim, 0); } }
		if (Has_(Want::Glass)) { To.Is.Of[4] = 3; Note(Want::Glass, 1, 0); } if (Has_(Want::Glow)) { To.Is.Of[9] = 1 + int(Roll(uint32_t(LedColors.size()))); Note(Want::Glow, 1, 0); } if (Has_(Want::Stripes)) { To.Is.Of[7] = 1 + int(Roll(3)); To.Is.Of[8] = LabOf(LooksAt(To, false).Ink).L > 50 ? 0 : 4; Note(Want::Stripes, 1, 0); }
		for (const Want W : {Want::Power, Want::Sixty}) if (Has_(W)) // a build somebody has thought through, and a little less than it gives
		{
			const auto Street = Bay::ReadyFor(Bay::For::Street), Track = Bay::ReadyFor(Bay::For::Track); std::vector<const Bay::Ready*> All; const size_t To_ = std::min<size_t>(Street.size(), T.Stars < 2 ? 3 : T.Stars < 4 ? 4 : 7); for (size_t K = 1; K < To_; K++) All.push_back(Street[K]); if (T.Stars > 1 && !Track.empty()) All.push_back(Track[0]);
			for (int Tries = 0; Tries < 6; Tries++)
			{
				const Bay::Ready* const B = All[Roll(uint32_t(All.size()))]; Piece Try = To; Try.Heart = Bay::Make(*FindCar(Id), *B); const Seen Now = LooksAt(Try, true); const double Aim = W == Want::Power ? 10 * std::floor((Was.Hp + (Now.Hp - Was.Hp) * .93) / 10) : std::ceil((Now.Sixty + .05) * 10) / 10;
				if (W == Want::Power ? Aim < Was.Hp + 20 : Aim > Was.Sixty - .15) continue; To = Try; Note(W, Aim, W == Want::Power ? Was.Hp : Was.Sixty); break;
			}
		}
		if (Has_(Want::Clean)) Out.push_back({Want::Clean, 1, 0, 0}); if (Out.empty() || (Out.size() == 1 && Out[0].Is == Want::Clean)) { To.Is.Of[0] = OwnPaints + 10; Note(Want::Paint, 0x0c3b27, Was.Ink); } // nothing of it could be done to this car
		T.Wants = Out; T.Fee = std::round((1200 + 700 * double(Out.size()) + 1300 * (T.Stars - 1) + Spent * .12) / 100) * 100; T.Minutes = 20 + 5 * double(Out.size()); if (Answer) *Answer = To; return T;
	}
	double Ticket::Budget() const { double S = Fee; for (const Wish& W : Wants) S += W.Worth; return S; }
	static std::string Num(double V, int D = 0) { char B[32]; std::snprintf(B, sizeof B, "%.*f", D, V); return B; }
	std::vector<std::string> Ticket::Says() const
	{
		std::vector<std::string> L; for (const Wish& W : Wants) switch (W.Is)
		{
		case Want::Paint: L.push_back("Paint it " + NameOfInk(uint32_t(W.To), false)); break; case Want::Finish: L.push_back(std::string("A ") + Skins[std::clamp(int(W.To), 0, 11)] + " finish"); break; case Want::Seats: L.push_back("Seats in " + NameOfInk(uint32_t(W.To), true)); break; case Want::Power: L.push_back("At least " + Num(W.To) + " hp"); break; case Want::Sixty: L.push_back("0 to 60 in " + Num(W.To, 1) + " s or less"); break; case Want::Low: L.push_back("Lower it by " + Num(-W.To) + " mm"); break;
		case Want::Rims: L.push_back("New rims"); break; case Want::Kit: L.push_back("A body kit"); break; case Want::Glow: L.push_back("Underglow"); break; case Want::Glass: L.push_back("Dark windows"); break; case Want::Stripes: L.push_back("Stripes"); break; case Want::Clean: L.push_back("Keep it clean: no kit, no stripes, no glow"); break; default: break;
		} return L;
	}
	std::string Ticket::Hello() const
	{
		static constexpr const char* All[4][3] = {{"I keep getting beaten off the line. Fix that.", "Track day is coming up and this thing is not ready.", "Make it quick. Then make it quicker."}, {"It has to look like the factory had a very good day.", "I have waited years for this one. Be careful with it.", "Nothing loud, please. People who know will know."}, {"I want people to walk into lampposts.", "If nobody films it, you did it wrong.", "There is a show on Saturday and I am not coming second."}, {"I drive it every day, and I am tired of looking at it.", "Nothing crazy. Just make it feel like mine.", "My neighbor has the same one. That has to stop."}}; return All[size_t(Likes) % 4][(Seed >> 3) % 3];
	}

	// ---- what they say when they fetch it
	Verdict Judge(const Ticket& T, const Piece& Done, double Minutes)
	{
		Verdict V; if (Done.Car != T.Car.Car || T.Wants.empty()) { V.Says = "That is not my car."; V.Points = -3; V.Met.assign(T.Wants.size(), 0); return V; } bool bFast = false; for (const Wish& W : T.Wants) bFast |= W.Is == Want::Power || W.Is == Want::Sixty; const Seen S = LooksAt(Done, bFast); double Sum = 0, All = 0; size_t Worst = 0;
		for (size_t K = 0; K < T.Wants.size(); K++) { const Wish& W = T.Wants[K]; const double M = MetBy(W, S), Heavy = W.Is == Want::Clean ? .5 : 1; V.Met.push_back(M); V.Parts += W.Worth * M; Sum += M * Heavy; All += Heavy; if (M < V.Met[Worst]) Worst = K; }
		V.Match = Matching(Done); V.Quality = Sum / All * V.Match; const double Late = Minutes > T.Minutes ? std::max(.5, 1 - (Minutes - T.Minutes) / T.Minutes * .5) : 1; V.Fee = V.Quality < .5 ? 0 : std::round(T.Fee * std::min(1., (V.Quality - .5) / .4) * Late); if (V.Quality >= .95 && Late == 1) V.Tip = std::round(T.Fee * (Minutes < T.Minutes / 2 ? .35 : .2) / 10) * 10; V.Parts = std::round(V.Parts);
		V.Points = V.Quality >= .95 ? 4 + T.Stars : V.Quality >= .8 ? 2 + T.Stars : V.Quality >= .6 ? 1 : V.Quality >= .5 ? 0 : -3; static constexpr const char* Great[] = {"That is exactly it. I am telling everybody.", "Look at that. You are good at this.", "I would not change a thing."}, *Short_[] = {"The paint is not what I asked for.", "I asked for another finish.", "The seats are the wrong color.", "It should make more power than that.", "It is not quick enough yet.", "It still sits too high.", "These are my old rims.", "Where is the body kit?", "Where is the glow?", "The windows are not dark enough.", "Where are the stripes?", "I said clean. That is not clean."};
		V.Says = V.Met[Worst] < .8 ? Short_[std::min<size_t>(size_t(T.Wants[Worst].Is), 11)] : V.Match < 1 ? "All there. A few too many colors for me, though." : Late < 1 ? "Good work. It took you long enough." : V.Quality >= .95 ? Great[(T.Seed >> 5) % 3] : "Not bad. I can live with that."; return V;
	}

	// ---- the shop
	static constexpr double StepsUp[] = {0, 15, 45, 100, 200}; static constexpr double Comes_ = 180; // points for each star; seconds until somebody else comes in
	int Customs_::Stars() const { int N = 1; while (N < 5 && Points >= StepsUp[N]) N++; return N; } double Customs_::Next() const { const int N = Stars(); return N > 4 ? 1 : std::clamp((Points - StepsUp[N - 1]) / (StepsUp[N] - StepsUp[N - 1]), 0., 1.); }
	bool Customs_::Start(uint32_t Seed) { if (bOpen) return false; bOpen = true; Since = 0; Asks = {Comes(Seed, 1)}; return true; } bool Customs_::Open(double& Cash, uint32_t Seed) { if (bOpen || !(Cash >= Opening)) return false; Cash -= Opening; return Start(Seed); }
	bool Girl(const std::string& Who) { for (const char* const G : {"Elena", "Sofia", "Priya", "Naomi", "Yuki", "Rosa", "Amara", "Mei", "Lena", "Tess", "Iris", "Camille"}) if (Who == G) return true; return false; }
	std::string Customs_::JobCar() const { return bBusy ? "job-" + CarCards()[size_t(Work.Car)].Id : ""; }
	bool Customs_::Keep(Homes::Estate& E, uint32_t Seed, uint32_t Taken)
	{
		Homes::Home* const H = E.Find(Homes::Kind::Shop); if (!H) return false; bool bNew = Start(Seed); Name = H->Name; if (const std::string T = FrameText(*H); T != Tag) { Tag = T; for (Piece* P : {&Work, Idea ? &*Idea : nullptr, Gone ? &*Gone : nullptr}) if (P && !P->Is.Frame.empty()) P->Is.Frame = Tag; Told.clear(); }
		const std::string Id = JobCar(); for (Homes::Home& M : E.Mine) for (Homes::Parked& P : M.Garage) for (std::string* C : {&P.Car, &P.Under}) if (Homes::bJob(*C) && (*C != Id || M.Is != Homes::Kind::Shop)) { C->clear(); bNew = true; }
		if (!Id.empty() && !E.Where(Id)) { int At = -1; for (const int Nr : {3, 4, 7, 5, 6}) if (At < 0 && size_t(Nr) < H->Garage.size() && H->Garage[size_t(Nr)].Car.empty()) At = Nr; bNew |= E.Put(Id, {Homes::Kind::Shop, At < 0 ? 3 : At, false}); } // a lift first. With a car of the player's own in every place, the one on the first lift goes home
		std::string Now; for (const Ticket& T : Asks) Now += std::to_string(T.Seed) + " "; Now += Gone ? "gone " + std::to_string(GoneSeed) : ""; if (Now == Told && !H->Callers.empty() == !(Asks.empty() && !Gone)) return bNew; Told = Now;
		const std::vector<Homes::Caller> Were = H->Callers; std::vector<Homes::Caller> L; const auto Add = [&](uint32_t S, const std::string& Who, const Piece& P, bool bDone) { Homes::Caller C; C.Seed = S; C.Who = Who; C.Car = CarCards()[size_t(P.Car)].Id; C.Wears = Wears(P); C.bGirl = Girl(Who); C.bDone = bDone; for (const Homes::Caller& W : Were) if (W.Seed == S && W.bDone == bDone) C.Place = W.Place; L.push_back(C); };
		if (Gone) Add(GoneSeed, GoneWho, *Gone, true); for (const Ticket& T : Asks) Add(T.Seed, T.Who, T.Car, false); for (Homes::Caller& C : L) if (C.Place > 1) for (uint8_t P = 0; P < 2 && C.Place > 1; P++) if (!(Taken >> P & 1) && std::none_of(L.begin(), L.end(), [P](const Homes::Caller& O) { return O.Place == P; })) C.Place = P; // two stand before the shop, the third has come on foot; nobody moves their car while they wait
		H->Callers = std::move(L); return true;
	}
	void Customs_::Tick(double Dt, uint32_t Seed) { if (!bOpen || !(Dt > 0)) return; if (Gone && (GoneFor -= Dt) <= 0) Gone.reset(); if (bBusy) Minutes += Dt / 60; if (int(Asks.size()) >= Waits) { Since = 0; return; } Since += Dt; if (Since < Comes_) return; Since = 0; Asks.push_back(Comes(Seed, Stars())); }
	bool Customs_::Take(size_t Ask) { if (bBusy || Ask >= Asks.size()) return false; Job = Asks[Ask]; Asks.erase(Asks.begin() + long(Ask)); Work = Job.Car; bBusy = true; Idea.reset(); Paid = Hurt = Minutes = 0; return true; } void Customs_::Wave(size_t Ask) { if (Ask < Asks.size()) Asks.erase(Asks.begin() + long(Ask)); }
	bool Customs_::Build(const Piece& To, double& Cash) { if (!bBusy || To.Car != Work.Car) return false; const double C = Costs(To); if (C > Cash) return false; Cash -= C; Paid += C; Work = To; if (Plated(Work.Car)) Work.Is.Frame = Tag; Idea.reset(); return true; }
	void Customs_::Bang(double Speed) { if (bBusy && Speed > 2) Hurt = std::min(Hurt + std::round(90 * std::pow(Speed - 2, 1.35) / 10) * 10, 15000.); } double Customs_::Mend(double& Cash) { const double C = std::min(Hurt, std::max(0., Cash)); Hurt -= C; if (Hurt < .5) Hurt = 0; Cash -= C; Paid += C; return C; }
	void Customs_::End() { bBusy = false; Idea.reset(); Job = {}; Work = {}; Paid = Hurt = Minutes = 0; }
	Verdict Customs_::HandOver(double& Cash) { if (!Ready()) return {}; const Verdict V = Judge(Job, Work, Minutes); Cash += V.Total(); Made += V.Total() - Paid; Points = std::max(0., Points + V.Points); Done++; Gone = Work; GoneWho = Job.Who; GoneSeed = Job.Seed; GoneFor = 240; if (Plated(Gone->Car)) Gone->Is.Frame = Tag; End(); return V; }
	void Customs_::GiveUp() { if (!bBusy) return; Made -= Paid; Points = std::max(0., Points - 2); End(); }

	// ---- kept between games. One line each; a customer is kept with everything they said, so that an update never changes what has been agreed
	static std::string Clean_(const std::string& In, size_t Most) { std::string S; for (const char C : In) if (C >= ' ' && C <= '~' && C != '|' && S.size() < Most) S += C; return S; } static double Sane(double V, double Low, double High) { return std::isfinite(V) ? std::clamp(V, Low, High) : Low; }
	static std::vector<std::string> Cut(const std::string& S, char At) { std::vector<std::string> L; std::istringstream In(S); for (std::string P; std::getline(In, P, At);) L.push_back(P); return L; }
	std::string Piece::Text() const { std::string S, All = WornText(With(*this)); std::istringstream In(All); for (std::string L; std::getline(In, L);) if (!L.starts_with("you.") && !L.starts_with("car ")) S += L + "\n"; std::replace(S.begin(), S.end(), '\n', '|'); return CarCards()[size_t(Car)].Id + "|" + S; }
	void Piece::Read(const std::string& From) { const size_t A = From.find('|'); const int Nr = CarNr(From.substr(0, A)); if (Nr < 0 || A == std::string::npos) return; Choices C; PutOn(C, CameIn(Nr)); std::string S = From.substr(A + 1); std::replace(S.begin(), S.end(), '|', '\n'); C.Read(S); *this = PieceOf(C, Nr); }
	std::string Ticket::Text() const { std::ostringstream O; O.precision(17); O << Seed << '~' << Clean_(Who, 24) << '~' << int(Likes) << '~' << Fee << '~' << Minutes << '~' << Stars << '~'; for (const Wish& W : Wants) O << int(W.Is) << ' ' << W.To << ' ' << W.From << ' ' << W.Worth << ';'; O << '~' << Car.Text(); return O.str(); }
	bool Ticket::Read(const std::string& From)
	{
		const auto L = Cut(From, '~'); if (L.size() != 8) return false; Seed = uint32_t(std::strtoul(L[0].c_str(), nullptr, 10)); Who = Clean_(L[1], 24); Likes = Taste(std::clamp(std::atoi(L[2].c_str()), 0, int(Taste::Many) - 1)); Fee = Sane(std::atof(L[3].c_str()), 0, 1e6); Minutes = Sane(std::atof(L[4].c_str()), 5, 600); Stars = std::clamp(std::atoi(L[5].c_str()), 1, 5);
		Wants.clear(); for (const std::string& Q : Cut(L[6], ';')) { std::istringstream In(Q); int K = -1; Wish W; if (!(In >> K >> W.To >> W.From >> W.Worth) || K < 0 || K >= int(Want::Many) || Wants.size() >= 8 || !std::isfinite(W.To) || !std::isfinite(W.From)) return false; W.Is = Want(K); W.To = Sane(W.To, -1e3, 2e7); W.Worth = Sane(W.Worth, 0, 1e6); Wants.push_back(W); } Car.Read(L[7]); return !Wants.empty();
	}
	std::string Customs_::Text() const { if (!bOpen) return ""; std::ostringstream O; O.precision(17); O << "shop " << Points << ' ' << Made << ' ' << Done << ' ' << Since << "\nname " << Clean_(Name, 24) << '\n'; for (const Ticket& T : Asks) O << "ask " << T.Text() << '\n'; if (bBusy) O << "job " << Job.Text() << "\nwork " << Work.Text() << "\npaid " << Paid << ' ' << Hurt << ' ' << Minutes << '\n'; return O.str(); }
	void Customs_::Read(const std::string& From)
	{
		*this = {}; bool bJob = false, bWork = false; std::istringstream All(From); for (std::string S; std::getline(All, S);)
		{
			const size_t A = S.find(' '); if (A == std::string::npos) continue; const std::string K = S.substr(0, A), V = S.substr(A + 1); std::istringstream In(V); if (K == "shop") { bOpen = true; In >> Points >> Made >> Done >> Since; Points = Sane(Points, 0, 1e5); Made = Sane(Made, -1e12, 1e12); Since = Sane(Since, 0, Comes_); Done = std::max(0, Done); } else if (K == "name") { if (!Clean_(V, 24).empty()) Name = Clean_(V, 24); }
			else if (K == "ask") { Ticket T; if (int(Asks.size()) < Waits && T.Read(V)) Asks.push_back(T); } else if (K == "job") bJob = Job.Read(V); else if (K == "work") { Work = {}; Work.Car = -1; Work.Read(V); bWork = Work.Car >= 0; if (!bWork) Work = {}; } else if (K == "paid") { In >> Paid >> Hurt >> Minutes; Paid = Sane(Paid, 0, 1e9); Hurt = Sane(Hurt, 0, 15000); Minutes = Sane(Minutes, 0, 1e6); }
		} bBusy = bOpen && bJob; if (bBusy && (!bWork || Work.Car != Job.Car.Car)) Work = Job.Car; if (!bBusy) End(); if (!bOpen) *this = {};
	}
}
