#include "Menu.h"
#include "Net/Race.h"
#include "World/Weather.h"
#include <map>
#include <unordered_map>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <iterator>
#include <sstream>

namespace Ride
{
	static const Ink White{1, 1, 1, 1}, Dark{.035, .043, .055, 1}, Orange{1, .353, .176, 1};
	static Ink Hex(uint32_t C) { return {(C >> 16 & 255) / 255., (C >> 8 & 255) / 255., (C & 255) / 255., 1}; }
	static std::string Whole(double V) { return std::to_string(int(std::lround(V))); }
	static Ink Toward(const Ink& A, const Ink& B, double T) { return {Mix(A.R, B.R, T), Mix(A.G, B.G, T), Mix(A.B, B.B, T), Mix(A.A, B.A, T)}; }
	static double Ease(double T) { T = Clamp(T, 0, 1); return 1 - (1 - T) * (1 - T) * (1 - T); }

	const std::vector<CarCard>& CarCards()
	{
		static const std::vector<CarCard> All = [] { std::vector<CarCard> L; for (const CarSpec& S : Cars()) { CarCard K{S.Id, S.Name, {}}; for (int P : S.Paints) K.Paints.push_back(uint32_t(P)); L.push_back(K); } return L; }();
		return All;
	}

	const std::vector<std::string>& PictureNames()
	{
		static const std::vector<std::string> All = [] { std::vector<std::string> N; for (const CarCard& C : CarCards()) N.push_back("Card_" + C.Id); for (const char* P : {"Forest", "Canyon", "Highway", "Racepark", "Damp", "Evening", "Rain", "Dusk", "Living"}) N.push_back(std::string("Scene_") + P); for (const char* K : {"Orb_", "Shine_"}) for (int I = 0; I < 12; I++) N.push_back(K + std::to_string(I));
			for (const CarCard& C : CarCards()) N.push_back("Own_" + C.Id); N.push_back("Logos");
			for (const RimStyle& R : RimStyles()) N.push_back("Rim_" + R.Id);
			for (const RimFinish& F : RimFinishes()) N.push_back("Fin_" + F.Id);
			for (const TireKind& K : TireKinds()) N.push_back("Tire_" + K.Id);
			for (const BodyKit& K : Kits()) N.push_back("Kit_" + K.Id);
			for (const char* K : {"factory", "street", "track", "drift", "drag", "show"}) N.push_back(std::string("Stance_") + K);
			for (const char* W : {"House_", "Rooms_", "Stalls_"}) for (const char* K : {"glass", "tower", "estate", "shop"}) N.push_back(std::string(W) + K);
			for (const Homes::Theme& T : Homes::Themes()) N.push_back(std::string("Look_") + T.Id);
			for (size_t P = 0; P < size_t(Homes::Part::Count); P++) for (const Homes::Choice& K : Homes::ChoicesOf(Homes::Part(P))) N.push_back(std::string("Home_") + Homes::IdOf(Homes::Part(P)) + "_" + K.Id);
			for (const CarCard& C : CarCards()) if (HasTrim(C.Id)) for (size_t K = 0; K <= TrimParts; K++) N.push_back("Cabin_" + C.Id + "_" + std::to_string(K)); for (const char* K : {"Hide_", "Gleam_"}) for (size_t I = 0; I < Hides().size(); I++) N.push_back(K + std::to_string(I)); // tools/unreal/make_cabins.py
			return N; }();
		return All;
	}
	static int PictureOf(const std::string& Name) { static const std::unordered_map<std::string, int> All = [] { std::unordered_map<std::string, int> M; const auto& N = PictureNames(); for (size_t K = 0; K < N.size(); K++) M.emplace(N[K], int(K)); return M; }(); const auto F = All.find(Name); return F == All.end() ? -1 : F->second; }

	// ---- what the garage has
	struct Named { const char* Name; uint32_t Color; };
	static constexpr Named Paints[] = {{"Jet Black", 0x0b0c0e}, {"Graphite", 0x3a3e43}, {"Nardo Grey", 0x7c7f82}, {"Liquid Silver", 0xb4b7ba}, {"Ice White", 0xf1f2f0}, {"Racing Red", 0xb10f14}, {"Dark Cherry", 0x4a0d16}, {"Burnt Orange", 0xd2490e}, {"Signal Yellow", 0xf0c000}, {"Lime", 0x7fb51b}, {"British Green", 0x0c3b27}, {"Miami Blue", 0x0a9cba}, {"Cobalt", 0x123f9e}, {"Midnight Blue", 0x101c3d}, {"Deep Purple", 0x3a1a5e}, {"Bronze", 0x6e5233}, {"Obsidian", 0x05060a}, {"Gunmetal", 0x24282d}, {"Pewter", 0x5d6266}, {"Pearl White", 0xdedad0}, {"Chalk", 0xb9b7ae}, {"Sand", 0xa3906b}, {"Champagne Gold", 0xb79a5d}, {"Rosso", 0xc1100f}, {"Candy Apple", 0x7d0610}, {"Molten Orange", 0xe0560a}, {"Papaya", 0xf07d12}, {"Sunflower", 0xf5b301}, {"Acid Green", 0xb6d312}, {"Emerald", 0x0a6b3f}, {"Forest Green", 0x14301f}, {"Sage", 0x6d7a63}, {"Turquoise", 0x0f8f8d}, {"Riviera Blue", 0x1c86cf}, {"French Blue", 0x2458b5}, {"Abyss Blue", 0x07233f}, {"Lavender", 0x8c7fb3}, {"Ultraviolet", 0x5a1fa3}, {"Hot Pink", 0xd21d6f}, {"Rose Gold", 0xb07a68}};
	static constexpr int Tones = int(std::size(Paints)); // one card more than these: the player's own
	static constexpr Named Finishes[] = {{"Gloss", 0}, {"Metallic", 0}, {"Pearl", 0}, {"Satin", 0}, {"Matte", 0}, {"Chrome", 0}, {"Carbon fiber", 0}, {"Forged carbon", 0}, {"Brushed metal", 0}, {"Candy", 0}, {"Color-shift", 0}, {"Metal flake", 0}}; static constexpr Coat Coats[] = {{0, .35, 1}, {.62, .34, 1}, {.35, .24, 1}, {.35, .44, .22}, {.1, .66, 0}, {1, .05, 1}, {.3, .36, 1}, {.3, .3, 1}, {1, .36, .15}, {.92, .24, 1}, {.82, .26, 1}, {.8, .28, 1}};
	static constexpr const char* StripeNames[] = {"None", "Twin racing", "Single wide", "Lower sides"};
	static constexpr Named Calipers[] = {{"As built", 0}, {"Black", 0x111214}, {"Red", 0xc0141a}, {"Yellow", 0xf0c000}, {"Blue", 0x1548b8}, {"Acid Green", 0x9fd40f}, {"Orange", 0xe75900}, {"White", 0xeceded}};
	static constexpr Named Tints[] = {{"As built", 0}, {"Clear", 0}, {"Smoke", 0}, {"Dark", 0}, {"Limo", 0}}; static constexpr double TintOf[] = {-1, .18, .5, .72, .93}; static constexpr int Factory = 6, SmokeSteps = 20; static constexpr Named TailNames[] = {{"Red", 0xa80f16}, {"Clear", 0xe4e9ee}};
	static const char* const PageNames[] = {"Drive", "Cars", "Garage", "House", "Shop", "Dyno", "Suspension", "Times", "Music", "You", "Friends", "Settings", "Controls", "Wheel"}; static const char* const GarageRows[] = {"Paint", "Finish", "Second color", "Its finish", "Stripes", "Stripe color", "Body", "Parts", "Rims", "Rim finish", "Tires", "Stance", "Fit", "Calipers", "Glass", "Headlight tint", "Tail light tint", "Tail lights", "Underglow", "Accents", "Plate", "Ready sets", "", "", "", "", "", "", "", "", "", "Light strips", "Glow", "Light show", "Starlight"}; static const char* const ShopNames[] = {"Paint", "Body", "Wheels", "Stance", "Lights", "Interior", "Plate"}; static const char* const DriveRows[] = {"Where", "Weather"};

	static uint32_t FromHsv(const std::array<double, 3>& M) { const auto F = [&](double N) { const double K = std::fmod(N + M[0] / 60, 6); return uint32_t(std::lround(255 * (M[2] - M[2] * M[1] * std::max(0., std::min({K, 4 - K, 1.}))))); }; return F(5) << 16 | F(3) << 8 | F(1); }
	static std::array<double, 3> ToHsv(uint32_t V) { const double R = (V >> 16 & 255) / 255., G = (V >> 8 & 255) / 255., B = (V & 255) / 255., Hi = std::max({R, G, B}), D = Hi - std::min({R, G, B}); double H = D <= 0 ? 0 : Hi == R ? std::fmod((G - B) / D + 6, 6) : Hi == G ? (B - R) / D + 2 : (R - G) / D + 4; return {H * 60, Hi <= 0 ? 0 : D / Hi, Hi}; }
	// ---- the cabin: which of its parts a row is about, and what the colours of hides are called
	static int TrimOf(Bench B) { return B >= Bench::Main && B <= Bench::Stitch ? int(B) - int(Bench::Main) : -1; } static const std::string& IdOn(const Choices& C) { return CarCards()[size_t(C.Car)].Id; }
	static std::string HideInkName(int V)
	{
		static constexpr Named All[] = {{"Black", 0x141415}, {"Graphite", 0x55575b}, {"Silver", 0xb9bbbd}, {"White", 0xe0e1df}, {"Cream", 0xcfc5b2}, {"Saddle", 0x967558}, {"Cognac", 0x6b452f}, {"Espresso", 0x3a2c22}, {"Merlot", 0x46181c}, {"Red", 0xa3201c}, {"Copper", 0xc4622e}, {"Gold", 0xd9b21c}, {"Pine", 0x24382c}, {"Emerald", 0x2f6b4a}, {"Navy", 0x26314a}, {"Blue", 0x2a5caa}, {"Ice Blue", 0x5da2cf}, {"Violet", 0x5a3a78}, {"Stone", 0x8b8d90}, {"Ember", 0x861d1b}, {"Rose Tan", 0xb0846b}, {"Berry", 0x7b2f45}, {"Petrol", 0x1d5c63}, {"Yellow", 0xe8c81e}, {"Orange", 0xe8701a}, {"Taupe", 0xa8947d}, {"Olive", 0x8d7a5a}, {"Denim", 0x3b5f8a}}; for (const Named& N : All) if (int(N.Color) == V) return N.Name; return "Your own";
	}
	static bool bStrips(const std::string& Car) { return Car != "sp3" && Car != "gt3r"; } static bool bSky(const std::string& Car) { return bStrips(Car) && Car != "svj" && Car != "nascar"; } // light strips, and a starry headliner
	static int LedCard(const CabinLook& Q) { if (!Q.bLeds) return 0; for (size_t K = 0; K < LedColors.size(); K++) if (LedColors[K].Rgb == Q.Led) return int(K) + 1; return int(LedColors.size()) + 1; }
	ShopTile ShopOf(Bench B) { switch (B) { case Bench::Paint: case Bench::Finish: case Bench::Second: case Bench::SecondFin: case Bench::Stripes: case Bench::StripeInk: return ShopTile::Paint; case Bench::Body: case Bench::Parts: return ShopTile::Body; case Bench::Rims: case Bench::Metal: case Bench::Tires: case Bench::Calipers: return ShopTile::Wheels; case Bench::Stance: case Bench::Fit: return ShopTile::Stance; case Bench::Glass: case Bench::HeadTint: case Bench::TailTint: case Bench::TailGlass: case Bench::Glow: return ShopTile::Lights; case Bench::Plate: return ShopTile::Plate; default: return ShopTile::Cabin; } }
	static Named ToneOf(const Look& L, int Which, int Nr) { return Nr >= 0 && Nr < Tones ? Paints[Nr] : Named{"Your own", FromHsv(L.Mixed[size_t(Which)])}; } // Which: 0 paint, 1 second colour, 2 stripes, 3 underglow, 4 cabin
	static Named GlowOf(const Look& L, int Nr) { return Nr >= 1 && Nr <= int(LedColors.size()) ? Named{LedColors[size_t(Nr - 1)].Name, LedColors[size_t(Nr - 1)].Rgb} : Named{"Your own", FromHsv(L.Mixed[3])}; }
	static Named PaintOf(const Choices& C, int Car, int Nr) { const auto& Own = CarCards()[size_t(Car)].Paints; return Nr < int(Own.size()) ? Named{"Factory", Own[size_t(Nr)]} : ToneOf(C.Looks[size_t(Car)], 0, Nr - Factory); }
	static std::vector<int> KitsFor(int Car) { std::vector<int> L; for (size_t K = 0; K < Kits().size(); K++) if (Kits()[K].Car == CarCards()[size_t(Car)].Id) L.push_back(int(K)); return L; }
	// ---- parts that are bolted on
	const ExtraInfo& InfoOf(Extra E)
	{
		static const ExtraInfo All[] = {{"Race exhaust", "Louder and sharper, crackles off the gas; 3% more power.", ""}, {"Carbon rear wing", "More rear grip at speed, slightly lower top speed.", "mod_wing"}, {"Wide body", "Wider stance and tires, more cornering grip.", "mod_wide"}, {"Forged wheels", "Lighter, so the car picks up speed quicker.", ""}, {"Carbon front splitter", "A blade under the nose; more grip at speed.", "mod_splitter"}, {"Carbon side skirts", "Blades along the sills; a little more grip at speed.", "mod_skirts"}, {"Carbon hood", "A lighter nose, in bare carbon weave.", ""}, {"Carbon roof", "Less weight up high, in bare carbon weave.", "mod_roof"}}; return All[size_t(E)];
	}
	std::vector<Extra> ExtrasFor(int Car) { std::vector<Extra> L; const std::string& Id = CarCards()[size_t(Car)].Id; for (int K = 0; K < int(Extra::Many); K++) if (const CarSpec* const S = FindCar(Id); S && S->bPrize ? Extra(K) == Extra::Exhaust || Extra(K) == Extra::Wheels : Extra(K) != Extra::Roof || (Id != "svj" && Id != "gtd")) L.push_back(Extra(K)); return L; } // the first is open on top, and the other's is carbon as it comes; nobody drills holes into a car from the casino's stage
	static bool ByKit(Extra E) { return E == Extra::Wing || E == Extra::Wide || E == Extra::Splitter || E == Extra::Skirts; } // a body kit has its own in their place
	bool Has(const Choices& C, int Car, Extra E) { const Look& L = C.Looks[size_t(Car)]; return (L.Parts >> int(E) & 1) && !(ByKit(E) && L.Kit > 0); }
	const Sheets& SheetsOf(int Car)
	{
		static const std::vector<std::pair<std::string, Sheets>> All = {
#include "UI/Panels.inc"
		}; for (const auto& [Id, P] : All) if (Id == CarCards()[size_t(Car)].Id) return P; static const Sheets None; return None;
	}
	Dress Worn(const Choices& C, int Car)
	{
		const auto& L = C.Looks[size_t(Car)].Of; Dress D; D.Paint = Hex(PaintOf(C, Car, L[0]).Color); D.Finish = Coats[L[1]]; D.bRim = L[2] > 0; if (D.bRim) { const RimFinish& F = RimFinishes()[size_t(L[2] - 1)]; D.Rim = Hex(uint32_t(F.Color)); D.Metal = {F.Metal, F.Rough, F.Coat}; }
		D.bCaliper = L[3] > 0; D.Caliper = Hex(Calipers[L[3]].Color); D.Tint = TintOf[L[4]]; if (CarCards()[size_t(Car)].Id != "nascar") D.HeadSmoke = double(L[11]) / SmokeSteps; D.TailSmoke = double(L[12]) / SmokeSteps; D.bClearTail = L[13] > 0; // the stock car's headlights are printed on
		if (!D.bRim && Has(C, Car, Extra::Wheels) && !C.Looks[size_t(Car)].Rims) { D.bRim = true; D.Rim = Hex(0x9a7436); D.Metal = {.9, .28, 0}; } // forged wheels come in bronze
		D.Kind = L[1] + 1; D.bSecond = L[5] > 0; if (D.bSecond) D.Second = Hex(ToneOf(C.Looks[size_t(Car)], 1, L[5] - 1).Color); D.SecondKind = L[6]; D.Stripes = L[7]; D.Stripe = Hex(ToneOf(C.Looks[size_t(Car)], 2, L[8]).Color); D.bHood = Has(C, Car, Extra::Hood); D.bRoof = Has(C, Car, Extra::Roof); D.bGlow = L[9] > 0; if (D.bGlow) D.Glow = Hex(GlowOf(C.Looks[size_t(Car)], L[9]).Color); D.bInside = L[10] > 0; if (D.bInside) D.Inside = Hex(ToneOf(C.Looks[size_t(Car)], 4, L[10] - 1).Color); return D;
	}
	std::optional<RimSet> RimsOf(const Choices& C, int Car) { const Look& L = C.Looks[size_t(Car)]; if (!L.Rims) return std::nullopt; RimSet R; R.Style = L.Rims - 1; R.End = L.End; return R; }
	// Drag tires need wheels of their own: a small rim behind, so that there is a tall wall of rubber to wrinkle, as wide as goes under the car, and narrow ones in front where nothing drives. Radials stay closer to what was there. On a car with its own wheels they come on beadlocks, as most drag cars have them; the garage's rims are kept.
	std::optional<RimSet> ShoesOf(const Choices& C, int Car)
	{
		const auto Own = RimsOf(C, Car); const int T = C.Bays[size_t(Car)].Has(Bay::Slot::Tires); if (T <= 0) return Own; const FitWith W = WithOf(C, Car); const CarSpec* const S = FindCar(CarCards()[size_t(Car)].Id); const bool bAll = S && S->FrontDrive > .12; /* all four drive: all four are drag tires */ RimSet R = Own ? *Own : Fresh(Car, StyleNamed("beadlock"), W); const std::array<RimEnd, 2> Was = R.End;
		const auto Drag = [&](RimEnd& E, const RimEnd& Had) { E.Kind = T == 1 ? Tire::Drag : Tire::Slick; E.Stretch = 0; E.Camber = 0; E.Size = T == 1 ? std::min(Had.Size - 1, 18.) : T == 2 ? std::min(Had.Size, 16.) : 15; E.Width = T == 1 ? Had.Width + .5 : T == 2 ? std::max(10., Had.Width) : 14; E.Concave = T == 1 ? Had.Concave : .9; }; Drag(R.End[1], Was[1]);
		if (bAll) { Drag(R.End[0], Was[0]); if (T == 3) R.End[0].Width = Was[0].Width + 1.5; } else if (T > 1) { RimEnd& E = R.End[0]; E.Kind = Tire::Drag; E.Stretch = 0; E.Camber = 0; E.Size = Was[0].Size - 1; E.Width = 7; } R = CleanRims(Car, R, W); if (T > 1) { R = Flush(Car, R, 1, T == 3 ? 6 : -4, W); if (!bAll) R = Flush(Car, R, 0, -16, W); R = CleanRims(Car, R, W); } return R;
	}
	FitWith WithOf(const Choices& C, int Car) { const auto L = KitsFor(Car); const size_t K = size_t(C.Looks[size_t(Car)].Kit); const CarSpec* S = FindCar(CarCards()[size_t(Car)].Id); const int Kit = K > 0 && K <= L.size() ? L[K - 1] : -1; return {Kit < 0 && (C.Looks[size_t(Car)].Parts >> int(Extra::Wide) & 1), S && S->Usual.bLowered, Kit}; }
	WheelLook MetalOf(const Choices& C, int Car) { WheelLook W; W.Face = C.Looks[size_t(Car)].Of[2] - 1; return W; }
	CarSpec SpecOf(const Choices& C, int Car)
	{
		const CarSpec* const Came = FindCar(CarCards()[size_t(Car)].Id); const Bay::Build& Bay_ = C.Bays[size_t(Car)]; const CarSpec Built = Bay::Fitted(*Came, Bay_), * const S = &Built; const Look& L = C.Looks[size_t(Car)]; Mods M = S->Usual; const FitWith W = WithOf(C, Car); M.Engine = 0; /* what is done to an engine is done on the page Dyno */ const auto On = [&](Extra E) { return Has(C, Car, E); }; M.bExhaust = On(Extra::Exhaust); M.bWing = On(Extra::Wing); M.bWide = On(Extra::Wide); M.bWheels = On(Extra::Wheels); M.bSplitter = On(Extra::Splitter); M.bSkirts = On(Extra::Skirts); M.bHood = On(Extra::Hood); M.bRoof = On(Extra::Roof); if (Bay_.Has(Bay::Slot::Exhaust)) M.bExhaust = false;
		M.Ride = L.Ride; const auto R = RimsOf(C, Car); CarSpec Q = FittedOut(*S, M, R ? &*R : nullptr, W); Fit(Q, C.Under[size_t(Car)]); Bay::Finish(Q, *Came, Bay_); return Q;
	}
	static const int Counts[] = {Factory + Tones + 1, int(std::size(Finishes)), 1 + int(RimFinishes().size()), int(std::size(Calipers)), int(std::size(Tints)), 2 + Tones, 1 + int(std::size(Finishes)), int(std::size(StripeNames)), Tones + 1, 2 + int(LedColors.size()), 2 + Tones, SmokeSteps + 1, SmokeSteps + 1, int(std::size(TailNames))};
	static int MixOf(Bench B) { return B == Bench::Paint ? 0 : B == Bench::Second ? 1 : B == Bench::StripeInk ? 2 : B == Bench::Glow ? 3 : B == Bench::Inside ? 4 : -1; }
	static int SlotOf(Bench B) { return B == Bench::Paint ? 0 : B == Bench::Finish ? 1 : B == Bench::Metal ? 2 : B == Bench::Calipers ? 3 : B == Bench::Glass ? 4 : B == Bench::Second ? 5 : B == Bench::SecondFin ? 6 : B == Bench::Stripes ? 7 : B == Bench::StripeInk ? 8 : B == Bench::Glow ? 9 : B == Bench::Inside ? 10 : B == Bench::HeadTint ? 11 : B == Bench::TailTint ? 12 : B == Bench::TailGlass ? 13 : -1; } static bool bSmokes(Bench B) { return B == Bench::HeadTint || B == Bench::TailTint || B == Bench::LedBright; } // a slider instead of cards

	// ---- the workshop
	struct DialOf { const char* Name; double RimEnd::* Of; double Step, Fast; }; static constexpr DialOf Dials[] = {{"Rim size", &RimEnd::Size, 1, 1}, {"Rim width", &RimEnd::Width, .5, 1}, {"Depth", &RimEnd::Concave, .05, 2}, {"Offset", &RimEnd::Spacing, 1, 2}, {"Camber", &RimEnd::Camber, .1, 5}, {"Stretch", &RimEnd::Stretch, .05, 2}, {"Ride height", nullptr, 1, 5}};
	static void Fitted(Choices& C, const RimSet& R) { Look& L = C.Looks[size_t(C.Car)]; L.Rims = R.Style + 1; L.End = R.End; }
	static RimSet Shod(Choices& C) // the rims it has; a car on its own wheels first gets a set that suits any of them
	{
		if (const auto R = RimsOf(C, C.Car)) return *R;
		const RimSet R = Fresh(C.Car, StyleNamed("duo-ten"), WithOf(C, C.Car)); Fitted(C, R); return R;
	}
	static double KitRide(int Car) { const CarSpec* S = FindCar(CarCards()[size_t(Car)].Id); return S && (S->Usual.bLowered || S->Id == "huracan") ? 0 : -35; } // the kits are drawn for a car 35 mm lower than the factory has it; the turbos are no arches and leave the height alone
	static void Settle(Choices& C) { Look& L = C.Looks[size_t(C.Car)]; const auto R = RimsOf(C, C.Car); L.Ride = Clamp(L.Ride, RideLimits(C.Car, R ? &*R : nullptr, WithOf(C, C.Car)).Min, 40); }

	static std::string FirstPlate(const std::string& Id) { return Id == "gt2rs" ? "RIDE 911" : Id == "rx7" ? "ROTARY 7" : Id == "m4" ? "M4 RIDE" : Id == "nismo" ? "400R" : Id == "trackhawk" ? "HAWK 707" : Id == "gtd" ? "GTD 815" : Id == "huracan" ? "HURACAN" : Id == "mclaren" ? "765LT" : Id == "sp3" ? "DAYTONA" : "RIDE SVJ"; } // what stands on it until the player types something
	Choices::Choices() { Looks[4].Of[0] = 6; for (size_t K = 0; K < Looks.size(); K++) Looks[K].Says = FirstPlate(CarCards()[K].Id); for (size_t K = 0; K < Cabins.size(); K++) Cabins[K] = CabinOf(CarCards()[K].Id); for (size_t K = 0; K < Looks.size(); K++) if (const CarSpec* S = FindCar(CarCards()[K].Id)) { if (S->Id == "huracan") Looks[K].Kit = 1; /* it comes with its turbos */ /* nothing bolted on: every car begins as it was made, and the garage has no page for parts any more */ } } // the GT2 RS begins in jet black, as in the target pictures
	std::string Choices::Text() const
	{
		char B[96]; std::string S; const auto Add = [&](const char* K, double V) { std::snprintf(B, sizeof B, "%s %.2f\n", K, V); S += B; }; Add("place", Place); for (size_t K = 0; K < 4; K++) Add(K ? ("mood" + std::to_string(K)).c_str() : "mood", Skies[K]); Add("car", Car); Add("km", int(Measure)); Add("map", int(Map)); Add("gauge", Gauge); Add("volume", Volume); Add("engines", Engines); Add("pace", bPace); Add("graphics", Graphics); Add("view", View); Add("blur", Blur); Add("inside", bGaugeInside); Add("police", Police); Add("talk", Talk); Add("bumps", bBumps); Add("look", LookSpeed); Add("lookflip", bLookFlip); Add("tags", bTags); Add("music", Music); Add("song", Song); Add("headlights", Headlights); Add("wipers", Wiping); Add("manual", bManual); Add("driver", bDriver); Add("smoke", Smoke); Add("echo", Echo); Add("crackle", Crackle); Add("bangs", Bangs); Add("hour", Hour); Add("weather", Weather); Add("day", Day); Add("nearby", Nearby); Add("channel", Channel); Add("race", Race); S += "sky " + (Sky.empty() ? std::string("-") : Sky) + "\n"; if (!News.empty()) S += "news " + News + "\n"; for (const char* const Id : {"bass", "mids", "treble", "sub", "balance", "speakers", "speedLoud"}) { SoundSet T = Tone; Add((std::string("tone.") + Id).c_str(), T.Of(Id)); } Add("you.girl", Me.bGirl); for (size_t G = 0; G < 2; G++) for (size_t K = 0; K < 9; K++) Add(("you." + std::to_string(G) + std::to_string(K)).c_str(), Me.Each[G].Of[K]);
		for (size_t K = 0; K < Looks.size(); K++)
		{
			const Look& L = Looks[K]; const std::string Id = CarCards()[K].Id + "."; for (size_t E = 0; E < L.Of.size(); E++) Add((Id + std::to_string(E)).c_str(), L.Of[E]); for (size_t E = 0; E < 5; E++) for (size_t H = 0; H < 3; H++) Add((Id + "mix" + std::to_string(E) + std::to_string(H)).c_str(), L.Mixed[E][H]);
			{ const CabinLook& Q = Cabins[K]; Add((Id + "leds").c_str(), Q.bLeds); Add((Id + "led").c_str(), Q.Led); Add((Id + "ledbright").c_str(), Q.Bright); Add((Id + "ledmode").c_str(), int(Q.Mode)); Add((Id + "stars").c_str(), Q.bStars); Add((Id + "starbright").c_str(), Q.StarBright); Add((Id + "twinkle").c_str(), Q.bTwinkle); }
			if (!L.Cabin.Plain()) S += Id + "trim " + L.Cabin.Text() + "\n"; if (!Bays[K].Plain()) S += Id + "bay " + Bays[K].Text() + "\n"; for (size_t N = 0; N < Shelves[K].size(); N++) if (!Shelves[K][N].Plain()) S += "own." + Id + std::to_string(N) + " " + Shelves[K][N].Text() + "\n"; /* "own." first, so that friends are not sent what only lies on the shelf */ Add((Id + "kit").c_str(), L.Kit); if (Plated(int(K))) { Add((Id + "plate").c_str(), L.Plate); S += Id + "platesays " + CleanPlate(L.Says) + "\n"; if (!L.Frame.empty()) S += Id + "frame " + L.Frame + "\n"; } Add((Id + "rims").c_str(), L.Rims); Add((Id + "setup").c_str(), L.Setup); Add((Id + "ride").c_str(), L.Ride); { const Chassis& Q = Under[K]; Add((Id + "springs").c_str(), Q.Ready); if (!Q.bStock()) for (size_t E = 0; E < 2; E++) for (size_t D = 0; D < ChassisDials().size(); D++) Add((Id + "s" + std::to_string(E) + std::to_string(D)).c_str(), Q.At[E].*ChassisDials()[D].Of); } if (L.Rims) for (size_t E = 0; E < 2; E++) { const std::string P = Id + (E ? "rear." : "front."); const RimEnd& R = L.End[E]; Add((P + "size").c_str(), R.Size); Add((P + "width").c_str(), R.Width); Add((P + "deep").c_str(), R.Concave); Add((P + "out").c_str(), R.Spacing); Add((P + "lean").c_str(), R.Camber); Add((P + "pull").c_str(), R.Stretch); Add((P + "tire").c_str(), int(R.Kind)); }
		}
		{ std::string H = Hands.Text(); for (size_t A = 0; A < H.size();) { const size_t E = H.find('\n', A); S += "bind." + H.substr(A, E - A) + "\n"; A = E + 1; } } { std::istringstream In(Houses.Text()); for (std::string H; std::getline(In, H);) S += "house." + H + "\n"; } { std::istringstream In(Trade); for (std::string H; std::getline(In, H);) S += "trade." + H + "\n"; } return S;
	}
	std::string WornText(const Choices& C) { std::string Out; const std::string All = C.Text(), Id = CarCards()[size_t(C.Car)].Id + "."; for (size_t A = 0; A < All.size();) { const size_t E = std::min(All.find('\n', A), All.size() - 1); const std::string_view L(All.data() + A, E - A + 1); if (L.starts_with("car ") || L.starts_with("you.") || L.starts_with(Id)) Out += L; A = E + 1; } return Out; }
	void Choices::Read(const std::string& From)
	{
		const std::string F = "\n" + From; { std::string H; for (size_t At = F.find("\nhouse."); At != std::string::npos; At = F.find("\nhouse.", At + 1)) { const size_t E = std::min(F.find('\n', At + 1), F.size()); H += F.substr(At + 7, E - At - 7) + "\n"; } if (!H.empty()) Houses.Read(H); H.clear(); for (size_t At = F.find("\ntrade."); At != std::string::npos; At = F.find("\ntrade.", At + 1)) { const size_t E = std::min(F.find('\n', At + 1), F.size()); H += F.substr(At + 7, E - At - 7) + "\n"; } if (!H.empty()) Trade = H; }
		const auto Get = [&F](const std::string& Key, double Low, double High, double Or) { const size_t At = F.find("\n" + Key + " "); if (At == std::string::npos) return Or; const double V = std::atof(F.c_str() + At + Key.size() + 2); return V >= Low && V <= High ? V : Or; }; const auto Nr = [&](const std::string& Key, int High, int Or) { return int(std::lround(Get(Key, 0, High, Or))); };
		Place = Nr("place", 9, Place); for (size_t K = 0; K < 4; K++) Skies[K] = Nr(K ? ("mood" + std::to_string(K)).c_str() : "mood", 9, Skies[K]); Car = Nr("car", int(CarsMost) - 1, Car); Measure = Units(Nr("km", 1, int(Measure))); Map = MapWhen(Nr("map", 2, int(Map))); Gauge = Get("gauge", .6, 1.6, Gauge); Volume = Get("volume", 0, 1, Volume); Engines = Get("engines", 0, 1, Engines); bPace = Nr("pace", 1, bPace) > 0; Graphics = Nr("graphics", 2, Graphics); View = Get("view", 50, 100, View); Blur = Get("blur", 0, 1, Blur); bGaugeInside = Nr("inside", 1, bGaugeInside) > 0; Police = Nr("police", 3, Police); Talk = Nr("talk", 2, Talk); bBumps = Nr("bumps", 1, bBumps) > 0; LookSpeed = Get("look", .25, 2, LookSpeed); bLookFlip = Nr("lookflip", 1, bLookFlip) > 0; bTags = Nr("tags", 1, bTags) > 0; Music = Get("music", 0, 1.5, Music); Song = Nr("song", 9999, Song); Headlights = Nr("headlights", 2, Headlights); Wiping = Nr("wipers", 3, Wiping); if (Wiping == 1) Wiping = 0; /* off is for one shower: whoever had touched the key by mistake drove without wipers ever after */ bManual = Nr("manual", 1, bManual) > 0; bDriver = Nr("driver", 1, bDriver) > 0; Smoke = Get("smoke", 0, 1, Smoke); Echo = Get("echo", 0, 1, Echo); Crackle = Get("crackle", .5, 12, Crackle); Bangs = Get("bangs", 0, 2, Bangs); Hour = Get("hour", 0, 24, Hour); Weather = Nr("weather", int(WeatherNames().size()) - 1, Weather); Day = Nr("day", 4, Day); Nearby = Nr("nearby", 2, Nearby); Channel = Nr("channel", 4, Channel); Race = Nr("race", int(RaceKinds.size()) - 1, Race); if (const size_t At = F.find("\nsky "); At != std::string::npos) { Sky = F.substr(At + 5, std::min<size_t>(400, F.find('\n', At + 1) - At - 5)); if (Sky == "-") Sky.clear(); } else if (F.find("\nmood ") != std::string::npos) { Skies = Choices().Skies; Day = Choices().Day; } /* kept before all maps shared one sky */ if (const size_t At = F.find("\nnews "); At != std::string::npos) { News = F.substr(At + 6, std::min<size_t>(40, F.find('\n', At + 1) - At - 6)); } for (const char* const Id : {"bass", "mids", "treble", "sub", "balance", "speakers", "speedLoud"}) { const std::string N = Id; const bool bTen = N == "bass" || N == "mids" || N == "treble" || N == "sub"; double& V = Tone.Of(N); V = Get("tone." + N, bTen ? -10 : N == "balance" ? -1 : 0, bTen ? 10 : 1, V); } { std::string H; for (size_t A = F.find("\nbind."); A != std::string::npos; A = F.find("\nbind.", A + 1)) H += F.substr(A + 6, F.find('\n', A + 1) - A - 6) + "\n"; if (!H.empty()) Hands.Read(H); } Me.bGirl = Nr("you.girl", 1, Me.bGirl) > 0; for (size_t G = 0; G < 2; G++) for (size_t K = 0; K < 9; K++) Me.Each[G].Of[K] = Nr("you." + std::to_string(G) + std::to_string(K), int(PersonRows(G > 0)[K].Says.size()) - 1, Me.Each[G].Of[K]);
		for (size_t K = 0; K < Looks.size(); K++)
		{
			Look& L = Looks[K]; const std::string Id = CarCards()[K].Id + "."; for (size_t E = 0; E < L.Of.size(); E++) L.Of[E] = Nr(Id + std::to_string(E), Counts[E] - 1, L.Of[E]); for (size_t E = 0; E < 5; E++) for (size_t H = 0; H < 3; H++) L.Mixed[E][H] = Get(Id + "mix" + std::to_string(E) + std::to_string(H), 0, H ? 1 : 360, L.Mixed[E][H]); L.Parts = 0; L.Cabin = {}; if (const size_t A = F.find("\n" + Id + "trim "); A != std::string::npos) { const size_t T = A + Id.size() + 6; L.Cabin = Trim::From(F.substr(T, std::min<size_t>(100, F.find('\n', T) - T))); } if (const std::string& Nm = CarCards()[K].Id; L.Of[10] > 0 && HasTrim(Nm)) { const int V = int(ToneOf(L, 4, L.Of[10] - 1).Color); L.Of[10] = 0; for (const TrimPart P : {TrimPart::Insert, TrimPart::Stitch}) if (HasTrim(Nm, P) && L.Cabin.Of[size_t(P)].Ink < 0) L.Cabin.Of[size_t(P)] = {V, HidesFor(P)[0]}; } /* saved when a cabin had one colour */
			{ Chassis& Q = Under[K]; Q.Ready = int(std::lround(Get(Id + "springs", -1, double(ReadyChassis().size()) - 1, Q.Ready))); for (size_t E = 0; E < 2; E++) for (size_t D = 0; D < ChassisDials().size(); D++) { const ChassisDial& O = ChassisDials()[D]; double& V = Q.At[E].*O.Of; V = Get(Id + "s" + std::to_string(E) + std::to_string(D), O.Min, O.Max, V); } if (Q.Ready >= 0) Q.At = ReadyChassis()[size_t(Q.Ready)].Is.At; }
			{ CabinLook& Q = Cabins[K]; Q.bLeds = Nr(Id + "leds", 1, Q.bLeds) > 0; Q.Led = uint32_t(Get(Id + "led", 0, 0xffffff, Q.Led)); Q.Bright = Get(Id + "ledbright", 0, 1, Q.Bright); Q.Mode = LedMode(Nr(Id + "ledmode", 3, int(Q.Mode))); Q.bStars = Nr(Id + "stars", 1, Q.bStars) > 0; Q.StarBright = Get(Id + "starbright", 0, 1, Q.StarBright); Q.bTwinkle = Nr(Id + "twinkle", 1, Q.bTwinkle) > 0; }
			Bays[K] = {}; if (const size_t A = F.find("\n" + Id + "bay "); A != std::string::npos) { const size_t B = A + Id.size() + 5; Bays[K].Read(F.substr(B, F.find('\n', B) - B)); } else if (const int Tune = Nr(Id + "engine", 4, 0); Tune > 0) if (const CarSpec* Came = FindCar(CarCards()[K].Id)) Bays[K] = Bay::Carried(*Came, Tune); /* saved when the garage had four tunes to choose from */ for (size_t N = 0; N < Shelves[K].size(); N++) { Shelves[K][N] = {}; const std::string Key = "\nown." + Id + std::to_string(N) + " "; if (const size_t A = F.find(Key); A != std::string::npos) { const size_t B = A + Key.size(); Shelves[K][N].Read(F.substr(B, F.find('\n', B) - B)); } } L.Plate = Nr(Id + "plate", int(PlateStyles().size()) - 1, L.Plate); if (const size_t A = F.find("\n" + Id + "platesays "); A != std::string::npos) { const size_t B = A + Id.size() + 11; L.Says = CleanPlate(F.substr(B, F.find('\n', B) - B)); if (L.Says == "RIDE 911") L.Says = FirstPlate(CarCards()[K].Id); /* kept when only the Porsche had one */ } L.Frame.clear(); if (const size_t A = F.find("\n" + Id + "frame "); A != std::string::npos) { const size_t B = A + Id.size() + 7; L.Frame = F.substr(B, std::min<size_t>(40, F.find('\n', B) - B)); } L.Kit = Nr(Id + "kit", int(KitsFor(int(K)).size()), L.Kit); const bool bHad = L.Rims > 0; L.Rims = Nr(Id + "rims", int(RimStyles().size()), L.Rims); L.Setup = int(std::lround(Get(Id + "setup", -1, 4, L.Setup))); L.Ride = Get(Id + "ride", -60, 40, L.Ride); if (!L.Rims) { L.Setup = -1; continue; }
			RimSet R; R.Style = L.Rims - 1; const auto Own = StockEnds(int(K)); for (size_t E = 0; E < 2; E++) { const std::string P = Id + (E ? "rear." : "front."); RimEnd& Q = R.End[E]; Q = bHad ? L.End[E] : Own[E]; Q.Size = Get(P + "size", 15, 23, Q.Size); Q.Width = Get(P + "width", 7, 14, Q.Width); Q.Concave = Get(P + "deep", 0, 1, Q.Concave); Q.Spacing = Get(P + "out", -10, 60, Q.Spacing); Q.Camber = Get(P + "lean", -14, 0, Q.Camber); Q.Stretch = Get(P + "pull", 0, 1, Q.Stretch); Q.Kind = Tire(Nr(P + "tire", 4, int(Q.Kind))); } // whatever the file says, only what fits goes on
			L.End = CleanRims(int(K), R, WithOf(*this, int(K))).End;
		}
	}

	static std::string Fixed(double V, int Digits) { char T[24]; std::snprintf(T, sizeof T, "%.*f", Digits, V); return T; } static std::string Short(double V) { return V == std::floor(V) ? Whole(V) : Fixed(V, 1); }
	const std::array<double, 5> DayLengths{0, 24, 12, 48, 96};
	// ---- the page of settings: what each row is called, how it stands, what left and right do to it, and a line about it
	struct SettingRow { const char* Name; const char* Help; std::string (*Say)(const Choices&); void (*Turn)(Choices&, int); double (*Share)(const Choices&) = nullptr; void (*Put)(Choices&, double) = nullptr; }; /* Share, Put: a slider, from 0 to 1 */ static std::string Yes(bool B) { return B ? "On" : "Off"; } static std::string Per(double V) { return Whole(V * 100) + "%"; } static int Round_(int V, int By, int N) { return (V + By + N) % N; }
	static const std::vector<SettingRow>& Settings_()
	{
		static const std::vector<SettingRow> All = {
			{"Time of day", "For the living sky on the page Drive", [](const Choices& C) { return ClockText(C.Hour); }, [](Choices& C, int By) { C.Hour = std::fmod(std::round(C.Hour * 2) / 2 + By * .5 + 24, 24); }}, {"Weather", "For the living sky", [](const Choices& C) { return WeatherNames()[size_t(C.Weather)]; }, [](Choices& C, int By) { C.Weather = Round_(C.Weather, By, int(WeatherNames().size())); }},
			{"A day lasts", "", [](const Choices& C) { return C.Day ? Whole(DayLengths[size_t(C.Day)]) + " minutes" : std::string("Time stands still"); }, [](Choices& C, int By) { static constexpr int Next[] = {0, 2, 1, 3, 4}; int At = 0; for (int K = 0; K < 5; K++) if (Next[K] == C.Day) At = K; C.Day = Next[Round_(At, By, 5)]; }},
			{"Speed in", "", [](const Choices& C) { return std::string(C.Measure == Units::Miles ? "Miles" : "Kilometres"); }, [](Choices& C, int) { C.Measure = C.Measure == Units::Miles ? Units::Kilometres : Units::Miles; }},
			{"Mini map", "", [](const Choices& C) { return std::string(C.Map == MapWhen::Auto ? "When roads meet" : C.Map == MapWhen::Always ? "Always" : "Never"); }, [](Choices& C, int By) { C.Map = MapWhen(Round_(int(C.Map), By, 3)); }},
			{"Gauge size", "", [](const Choices& C) { return Per(C.Gauge); }, [](Choices& C, int By) { C.Gauge = Clamp(C.Gauge + By * .1, .6, 1.6); }}, {"Gauge from the seat", "The car has its own dials there, too", [](const Choices& C) { return Yes(C.bGaugeInside); }, [](Choices& C, int) { C.bGaugeInside = !C.bGaugeInside; }},
			{"Sound", "Everything together", [](const Choices& C) { return Per(C.Volume); }, [](Choices& C, int By) { C.Volume = Clamp(C.Volume + By * .1, 0, 1); }}, {"Engines", "Your own car and your friends', without the music", [](const Choices& C) { return Per(C.Engines); }, [](Choices& C, int By) { C.Engines = Clamp(C.Engines + By * .1, 0, 1); }}, {"Graphics", "Fast: no ray tracing and a slightly softer picture, for many more frames a second", [](const Choices& C) { static const char* const N[] = {"Best looks", "Balanced", "Fast"}; return std::string(N[C.Graphics]); }, [](Choices& C, int By) { C.Graphics = Round_(C.Graphics, By, 3); }}, {"Frame rate", "A small line at the top: how fast the game runs, and what holds it up", [](const Choices& C) { return Yes(C.bPace); }, [](Choices& C, int) { C.bPace = !C.bPace; }}, {"Width of view", "", [](const Choices& C) { return Whole(C.View) + "°"; }, [](Choices& C, int By) { C.View = Clamp(C.View + By * 5, 50, 100); }},
			{"Motion blur", "How much things smear as they rush by. Off is how the eye sees it", [](const Choices& C) { return C.Blur > 0 ? Per(C.Blur) : std::string("Off"); }, [](Choices& C, int By) { C.Blur = Clamp(std::round(C.Blur * 20 + By) / 20, 0, 1); }, [](const Choices& C) { return C.Blur; }, [](Choices& C, double To) { C.Blur = Clamp(std::round(To * 100) / 100, 0, 1); }},
			{"Police", "How hard they are to shake off", [](const Choices& C) { static const char* const N[] = {"Off", "Easy", "Medium", "Hard"}; return std::string(N[C.Police]); }, [](Choices& C, int By) { C.Police = Round_(C.Police, By, 4); }}, {"Gearbox", "Manual: shift with the paddles, keys or shoulder buttons", [](const Choices& C) { return std::string(C.bManual ? "Manual" : "Automatic"); }, [](Choices& C, int) { C.bManual = !C.bManual; }},
			{"Headlights", "", [](const Choices& C) { static const char* const N[] = {"Automatic", "On", "Off"}; return std::string(N[C.Headlights]); }, [](Choices& C, int By) { C.Headlights = Round_(C.Headlights, By, 3); }}, {"Wipers", "", [](const Choices& C) { static const char* const N[] = {"Automatic", "Off", "Slow", "Fast"}; return std::string(N[C.Wiping]); }, [](Choices& C, int By) { C.Wiping = Round_(C.Wiping, By, 4); }},
			{"Yourself at the wheel", "Your own hands and legs when you look down from the seat", [](const Choices& C) { return Yes(C.bDriver); }, [](Choices& C, int) { C.bDriver = !C.bDriver; }}, {"Tire smoke", "Less of it makes slow computers faster", [](const Choices& C) { return Per(C.Smoke); }, [](Choices& C, int By) { C.Smoke = Clamp(C.Smoke + By * .25, 0, 1); }}, {"Echo", "How much tunnels and rock faces answer", [](const Choices& C) { return Per(C.Echo); }, [](Choices& C, int By) { C.Echo = Clamp(C.Echo + By * .1, 0, 1); }},
			{"Exhaust pops", "How long they go on after you lift", [](const Choices& C) { return Short(C.Crackle) + " s"; }, [](Choices& C, int By) { C.Crackle = Clamp(C.Crackle + By * .5, .5, 12); }}, {"Backfires", "How hard they bang, and how big the flames are", [](const Choices& C) { return Per(C.Bangs); }, [](Choices& C, int By) { C.Bangs = Clamp(C.Bangs + By * .1, 0, 2); }}, {"Look speed", "How fast the view turns: right stick, or the mouse with its right button held", [](const Choices& C) { return Per(C.LookSpeed); }, [](Choices& C, int By) { C.LookSpeed = Clamp(std::round(C.LookSpeed * 4 + By) / 4, .25, 2); }}, {"Look up and down", "", [](const Choices& C) { return std::string(C.bLookFlip ? "Upside down" : "Usual"); }, [](Choices& C, int) { C.bLookFlip = !C.bLookFlip; }}}; return All;
	}
	Menu::Asks Menu::Slide(double X, Choices& C) { return Lend(C, [&] { return Slide_(X, C); }); }
	Menu::Asks Menu::Slide_(double X, Choices& C) { if (Held.bIs && At == Garage && !bHub && bSmokes(On())) return Set(int(std::lround(Clamp((X - Held.X0) / std::max(1., Held.X1 - Held.X0), 0, 1) * SmokeSteps)), C); if (!Held.bIs || At != Settings || !Settings_()[size_t(Row)].Put) return Asks::Nothing; const double Was_ = Settings_()[size_t(Row)].Share(C); Settings_()[size_t(Row)].Put(C, (X - Held.X0) / std::max(1., Held.X1 - Held.X0)); return Settings_()[size_t(Row)].Share(C) == Was_ ? Asks::Nothing : Asks::Blur; }
	static void Turn(int Row, int By, Choices& C) { Settings_()[size_t(Row)].Turn(C, By); }

	// ---- the number plate
	const std::vector<PlateStyle>& PlateStyles() { static const std::vector<PlateStyle> L = {{"White", 0xe4e6e8, 0x18233f, 0x9a2226, 0}, {"Midnight", 0x101216, 0xd9dce0, 0x8d9299, 0}, {"Vintage black", 0x131313, 0xe9b52c, 0xe9b52c, 0}, {"Vintage blue", 0x14306b, 0xf0c53c, 0xf0c53c, 0}, {"Gold", 0xf0b92e, 0x15213f, 0x15213f, 0}, {"Forest", 0x1c4a34, 0xeef0ea, 0xd9c98a, 0}, {"Europe", 0xe8eaea, 0x101010, 0x56595e, 0x123a94}, {"Red", 0x8e1418, 0xf2f2f0, 0xf2d9a0, 0}, {"No plate", 0, 0, 0, 0}}; return L; }
	static std::string CleanSigns(const std::string& From, size_t Most) { std::string Out; for (char K : From) { if (K >= 'a' && K <= 'z') K = char(K - 32); if (Out.size() < Most && ((K >= 'A' && K <= 'Z') || (K >= '0' && K <= '9') || K == '-' || (K == ' ' && !Out.empty() && Out.back() != ' '))) Out += K; } return Out; }
	std::string CleanPlate(const std::string& From) { return CleanSigns(From, 8); }
	bool Plated(int Car, int Kit) { if (Car < 0 || size_t(Car) >= CarCards().size()) return false; const std::string& Id = CarCards()[size_t(Car)].Id; return Id != "nascar" && Id != "gt3r" && !(Id == "huracan" && Kit); } // as PLATES in tools/unreal/car_parts.py: racing cars have none, and the two turbos take the whole back of the Huracan
	PlateSigns SignsOf(const Look& L)
	{
		PlateSigns P; std::string S = CleanPlate(L.Says); while (!S.empty() && S.back() == ' ') S.pop_back(); double Wide = 0; for (char K : S) Wide += K == ' ' ? .55 : 1; const double Left = PlateStyles()[size_t(L.Plate)].Strip ? 24 : 0, Room = 304.8 - Left - 24; P.Pitch = float(std::min(37.5, Room / std::max(1., Wide))); double X = Left + (304.8 - Left - Wide * P.Pitch) / 2;
		for (size_t I = 0; I < S.size(); I++) { const char K = S[I]; const double W = (K == ' ' ? .55 : 1) * P.Pitch; P.Sign[I] = float(K == ' ' ? 0 : K == '-' ? 37 : K >= 'A' ? K - 'A' + 1 : K - '0' + 27); P.At[I] = float(X + W / 2); X += W; } return P;
	}
	std::string FrameText(const Homes::Home& H) { std::string N; for (const char K : H.Name.substr(0, 20)) N += K >= 'a' && K <= 'z' ? char(K - 32) : K; return std::to_string(H.Logo) + " " + std::to_string(H.LogoInk) + " " + CleanSigns(N, 20); }
	FrameSigns FrameOf(const Look& L)
	{
		FrameSigns F; int Ink_ = 0, At = 0; if (L.Frame.empty() || std::sscanf(L.Frame.c_str(), "%d %d%n", &F.Logo, &Ink_, &At) < 2) return F; std::string N = CleanSigns(size_t(At) < L.Frame.size() ? L.Frame.substr(size_t(At) + 1) : "", 20); while (!N.empty() && N.back() == ' ') N.pop_back(); F.Logo = std::clamp(F.Logo, 0, int(Homes::Logos().size()) - 1); F.Ink = Homes::SignInks()[size_t(std::clamp(Ink_, 0, int(Homes::SignInks().size()) - 1))].Is; if (N.empty() && !F.Logo) return F; F.bOn = true;
		const double Size = FrameSigns::High / .7, Gap = .5, Lw = F.Logo ? 17 : 0; std::array<double, 20> Each{}; double Wide = F.Logo && !N.empty() ? Lw + 5 : Lw; for (size_t I = 0; I < N.size(); I++) Wide += Each[I] = N[I] == ' ' ? 4.5 : std::min(Sheet::Width(Face::Plain, Size, std::string(1, N[I])), 6.3) + Gap; double X = (304.8 - Wide) / 2; if (F.Logo) { F.LogoAt = float(X + Lw / 2); X += Lw + 5; }
		for (size_t I = 0; I < N.size(); I++) { const char K = N[I]; if (K != ' ') F.Letters[I] = float((K == '-' ? 37 : K >= 'A' ? K - 'A' + 1 : K - '0' + 27) * 1000 + X + Each[I] / 2); X += Each[I]; } return F;
	}

	// ---- getting about
	int Menu::Rows() const { return At == Drive ? 2 : At == Cars ? 1 : At == Garage ? int(Bench::Many) : At == Times ? 1 : At == Songs ? Tapes.Rows() : At == Trade ? Counter.Rows() : At == House ? std::max(2, Mine.Rows()) : At == Dyno ? Rollers.Rows() : At == Suspension ? 3 + int(ChassisDials().size()) : At == Crew ? int(RoomRows().size()) : At == You ? 10 : At == Desk ? (Wheel ? 2 + int(WheelRows().size()) : 1) : At == Binding ? 1 + int(Job::Many) : int(Settings_().size()); }
	bool Menu::Gone(int R, const Choices& C) const { return At == You ? R > 0 && Without[C.Me.bGirl][size_t(R - 1)] : At == Garage && ((R <= int(Bench::Body) && CarCards()[size_t(C.Car)].Id == "gt3r") || R == int(Bench::Parts) || (R == int(Bench::Inside) && HasTrim(IdOn(C))) || (R == int(Bench::Ready) && !HasTrim(IdOn(C))) || (TrimOf(Bench(R)) >= 0 && !HasTrim(IdOn(C), TrimPart(TrimOf(Bench(R))))) || (R >= int(Bench::Leds) && R <= int(Bench::LedMode) && (!bStrips(IdOn(C)) || (R > int(Bench::Leds) && !C.Cabins[size_t(C.Car)].bLeds))) || (R == int(Bench::Stars) && !bSky(IdOn(C))) || (R == int(Bench::HeadTint) && CarCards()[size_t(C.Car)].Id == "nascar") || (R == int(Bench::Plate) && !Plated(C.Car, WithOf(C, C.Car).Kit + 1))); }
	int Menu::Count(const Choices& C) const
	{
		if (At == Drive) return int((Row ? Moods : Places).size());
		if (At == Cars) return int(CarCards().size());
		if (At != Garage) return 0; if (bHub) return int(Shops(C).size()); if (TrimOf(On()) >= 0) return 2 + int(HideInks().size());
		switch (On()) { case Bench::Ready: return 1 + int(TrimSets().size()) + (SetOn(IdOn(C), C.Looks[size_t(C.Car)].Cabin) == -2 || (MineOf == C.Car && !OwnTrim.Plain())); case Bench::Leds: return 1 + int(LedColors.size()) + (LedCard(C.Cabins[size_t(C.Car)]) > int(LedColors.size())); case Bench::LedBright: return SmokeSteps + 1; case Bench::LedMode: return int(LedModes.size()); case Bench::Stars: return 3; case Bench::Body: return 1 + int(KitsFor(C.Car).size()); case Bench::Rims: return 1 + int(RimStyles().size()); case Bench::Tires: return int(TireKinds().size()); case Bench::Stance: return 6; case Bench::Fit: return int(std::size(Dials)); case Bench::Parts: return int(ExtrasFor(C.Car).size()); case Bench::Plate: return int(PlateStyles().size()); default: return Counts[SlotOf(On())]; }
	}
	int Menu::Chosen(const Choices& C) const
	{
		if (At == Drive) return Row ? C.Mood() : C.Place;
		if (At == Cars) return C.Car;
		if (At != Garage) return 0;
		const Look& L = C.Looks[size_t(C.Car)]; const CabinLook& Lamps = C.Cabins[size_t(C.Car)]; if (bHub) { const auto All = Shops(C); const auto F = std::find(All.begin(), All.end(), Tile); return F == All.end() ? 0 : int(F - All.begin()); }
		if (const int P = TrimOf(On()); P >= 0) { const int V = L.Cabin.Of[size_t(P)].Ink; if (V < 0) return 0; const auto& All = HideInks(); const auto F = std::find(All.begin(), All.end(), uint32_t(V)); return int(F - All.begin()) + 1; }
		switch (On()) { case Bench::Ready: { const int K = SetOn(IdOn(C), L.Cabin); return K == -2 ? 1 + int(TrimSets().size()) : K + 1; } case Bench::Leds: return LedCard(Lamps); case Bench::LedBright: return int(std::lround(Lamps.Bright * SmokeSteps)); case Bench::LedMode: return int(Lamps.Mode); case Bench::Stars: return !Lamps.bStars ? 0 : Lamps.bTwinkle ? 2 : 1; case Bench::Body: return L.Kit; case Bench::Rims: return L.Rims; case Bench::Tires: return L.Rims ? int(L.End[1].Kind) : 0; case Bench::Stance: return L.Setup + 1; case Bench::Fit: return Dial; case Bench::Parts: return std::min(Piece, int(ExtrasFor(C.Car).size()) - 1); case Bench::Plate: return L.Plate; default: return L.Of[size_t(SlotOf(On()))]; }
	}
	Focus Menu::Where() const
	{
		if (At == Cars) return Focus::Side;
		if (At == Dyno) return Focus::Side; if (At == Suspension) return Focus::Low; if (At == You) return Row >= 2 && Row <= 4 ? Focus::Head : Focus::Person; if (At != Garage) return Focus::Whole; if (bHub) { static constexpr Focus Of[] = {Focus::Whole, Focus::Side, Focus::Wheel, Focus::Low, Focus::Nose, Focus::Glass, Focus::Plate}; return Of[size_t(Tile)]; }
		switch (On()) { case Bench::Ready: case Bench::Main: case Bench::Insert: case Bench::Belts: case Bench::Stitch: return Focus::Seats; case Bench::Dash: case Bench::Rim: case Bench::Inlay: case Bench::Leds: case Bench::LedBright: case Bench::LedMode: return Focus::DashView; case Bench::Carpet: return Focus::Floor; case Bench::Roof: case Bench::Stars: return Focus::RoofView; case Bench::Rims: case Bench::Metal: case Bench::Tires: case Bench::Calipers: return Focus::Wheel; case Bench::Stance: case Bench::Fit: return Focus::Low; case Bench::Glass: case Bench::Inside: return Focus::Glass; case Bench::Parts: { static constexpr Focus At_[] = {Focus::Rear, Focus::Rear, Focus::Whole, Focus::Wheel, Focus::Whole, Focus::Side, Focus::Whole, Focus::Glass}; return At_[size_t(Piece) % std::size(At_)]; } case Bench::Glow: return Focus::Low; case Bench::Plate: return Focus::Plate; case Bench::HeadTint: return Focus::Nose; case Bench::TailTint: case Bench::TailGlass: return Focus::Tail; default: return Focus::Whole; }
	}
	void Menu::Go(int To) { Mine.bNames = Held.bIs = false; At = (To + Pages) % Pages; Row = At == Drive ? 1 : 0; bHold = false; bHub = true; }
	// ---- the shops of the garage
	std::vector<ShopTile> Menu::Shops(const Choices& C) const { std::array<bool, size_t(ShopTile::Many)> Has{}; Menu const& M = *this; for (int R = 0; R < int(Bench::Many); R++) if (!M.Gone(R, C)) Has[size_t(ShopOf(Bench(R)))] = true; std::vector<ShopTile> L; for (size_t K = 0; K < Has.size(); K++) if (Has[K]) L.push_back(ShopTile(K)); return L; }
	void Menu::Land(const Choices& C) // on a row this car has: another car may be there than before
	{
		if (At != Garage) { while (Gone(Row, C)) Row++; return; } Row = std::clamp(Row, 0, int(Bench::Many) - 1); const ShopTile Is = ShopOf(On()); for (int K = 0; K < int(Bench::Many); K++) if (const int R = (Row + K) % int(Bench::Many); ShopOf(Bench(R)) == Is && !Gone(R, C)) { Row = R; break; } if (Gone(Row, C)) bHub = true; if (bHub) { const auto All = Shops(C); if (std::find(All.begin(), All.end(), Tile) == All.end()) Tile = All[0]; }
	}
	void Menu::Enter(ShopTile To, const Choices& C) { if (To == ShopTile::Cabin && !Gone(int(Bench::Ready), C)) Row = int(Bench::Ready); else for (int R = int(Bench::Many) - 1; R >= 0; R--) if (ShopOf(Bench(R)) == To && !Gone(R, C)) Row = R; Tile = To; bHub = bHold = false; }
	std::string Menu::RowName(int R, const Choices& C) const { if (At != Garage) return DriveRows[R]; const int P = TrimOf(Bench(R)); return P < 0 ? GarageRows[R] : TrimNameOf(IdOn(C), TrimPart(P)).Name; }
	Menu::Asks Menu::Cover(Covered To, Choices& C) { Look& L = C.Looks[size_t(C.Car)]; Covered& Is = L.Cabin.Of[size_t(TrimOf(On()))]; if (To == Is) return Asks::Nothing; Is = To; OwnTrim = L.Cabin; MineOf = C.Car; return Asks::Look; }
	Menu::Asks Menu::Dressed(int To, Choices& C) { const Covered Is = C.Looks[size_t(C.Car)].Cabin.Of[size_t(TrimOf(On()))]; const int Own = Hides()[size_t(To)].Own; return Cover({Own >= 0 && (Is.Ink < 0 || Is.Hide != To) ? Own : Is.Ink < 0 ? 0x141415 : Is.Ink, To}, C); } // another material: wood and aluminum bring their own colour
	std::array<double, 3> Menu::MixNow(const Choices& C) const { const Look& L = C.Looks[size_t(C.Car)]; const int P = TrimOf(On()); if (P < 0) return L.Mixed[size_t(MixOf(On()))]; const int V = L.Cabin.Of[size_t(P)].Ink; return V < 0 || FromHsv(L.Mixed[4]) == uint32_t(V) ? L.Mixed[4] : ToHsv(uint32_t(V)); }
	Menu::Asks Menu::Set(int Nr, Choices& C)
	{
		if (Nr < 0 || Nr >= Count(C)) return Asks::Nothing;
		if (Nr == Chosen(C) && !(At == Garage && On() == Bench::Stance && !Nr)) return Asks::Nothing;
		if (At == Drive) { (Row ? C.Mood() : C.Place) = Nr; return Row ? Asks::Mood : Asks::Place; }
		if (At == Cars) { if (IsShut(Nr)) return Asks::Nothing; C.Car = Nr; return Asks::Car; }
		if (bHub) { Tile = Shops(C)[size_t(Nr)]; return Asks::Nothing; }
		Look& L = C.Looks[size_t(C.Car)]; const auto Has = RimsOf(C, C.Car); const FitWith With = WithOf(C, C.Car); CabinLook& Lamps = C.Cabins[size_t(C.Car)];
		if (const int P = TrimOf(On()); P >= 0) // a colour: in the material the part has now, or the first that suits it
		{
			if (!Nr) return Cover({}, C); const auto& All = HideInks(); const int Hide_ = L.Cabin.Of[size_t(P)].Ink < 0 ? HidesFor(TrimPart(P))[0] : L.Cabin.Of[size_t(P)].Hide; uint32_t V; if (Nr <= int(All.size())) V = All[size_t(Nr - 1)]; else { V = FromHsv(L.Mixed[4]); if (std::find(All.begin(), All.end(), V) != All.end()) V ^= 1; } return Cover({int(V), Hide_}, C);
		}
		switch (On())
		{
		case Bench::Ready: if (SetOn(IdOn(C), L.Cabin) == -2) { OwnTrim = L.Cabin; MineOf = C.Car; } L.Cabin = !Nr ? Trim() : Nr <= int(TrimSets().size()) ? Wearing(IdOn(C), size_t(Nr - 1)) : OwnTrim; return Asks::Look;
		case Bench::Leds: Lamps.bLeds = Nr > 0; if (Nr > 0 && Nr <= int(LedColors.size())) Lamps.Led = LedColors[size_t(Nr - 1)].Rgb; return Asks::Look;
		case Bench::LedBright: Lamps.Bright = double(Nr) / SmokeSteps; return Asks::Look; case Bench::LedMode: Lamps.Mode = LedMode(Nr); return Asks::Look; case Bench::Stars: Lamps.bStars = Nr > 0; if (Nr) Lamps.bTwinkle = Nr > 1; return Asks::Look;
		case Bench::Body: { L.Kit = Nr; const double Low = KitRide(C.Car); L.Ride = Nr ? std::min(L.Ride, Low) : L.Setup < 0 && L.Ride == Low ? 0 : L.Ride; const FitWith New = WithOf(C, C.Car); if (Has) { if (L.Setup >= 0) { const Ride::Setup Q = ReadySetup(C.Car, L.Setup, &*Has, New); Fitted(C, Q.Rims); L.Ride = Q.Ride; } else { RimSet R = Fresh(C.Car, Has->Style, New); for (size_t E = 0; E < 2; E++) R.End[E].Kind = Has->End[E].Kind; Fitted(C, CleanRims(C.Car, R, New)); } } Settle(C); return Asks::Body; } // its arches are elsewhere, so the wheels are set up anew
		case Bench::Rims:
			if (!Nr) { L.Rims = 0; L.End = {}; L.Setup = -1; L.Ride = L.Kit ? KitRide(C.Car) : 0; Settle(C); return Asks::Wheels; }
			if (!Has) Fitted(C, Fresh(C.Car, Nr - 1, With)); else if (L.Setup >= 0) { RimSet K = *Has; K.Style = Nr - 1; Fitted(C, ReadySetup(C.Car, L.Setup, &K, With).Rims); } else { RimSet K = *Has; K.Style = Nr - 1; Fitted(C, CleanRims(C.Car, K, With)); } Settle(C); return Asks::Wheels;
		case Bench::Tires: { RimSet R = Shod(C); for (RimEnd& E : R.End) E.Kind = Tire(Nr); Fitted(C, CleanRims(C.Car, R, With)); return Asks::Wheels; }
		case Bench::Stance:
			if (!Nr) { L.Setup = -1; L.Ride = L.Kit ? KitRide(C.Car) : 0; if (Has) { RimSet R = Fresh(C.Car, Has->Style, With); for (size_t E = 0; E < 2; E++) R.End[E].Kind = Has->End[E].Kind; Fitted(C, R); } Settle(C); return Asks::Wheels; }
			{ const Ride::Setup Q = ReadySetup(C.Car, Nr - 1, Has ? &*Has : nullptr, With); Fitted(C, Q.Rims); if (!Has && Q.Face >= 0) L.Of[2] = Q.Face + 1; L.Setup = Nr - 1; L.Ride = Q.Ride; return Asks::Wheels; }
		case Bench::Fit: Dial = Nr; return Asks::Nothing;
		case Bench::Parts: Piece = Nr; return Asks::Nothing;
		case Bench::Plate: L.Plate = Nr; return Asks::Look;
		default: L.Of[size_t(SlotOf(On()))] = Nr; return On() == Bench::Metal && L.Rims ? Asks::Wheels : Asks::Look;
		}
	}
	// A part on, or off again.
	Menu::Asks Menu::Swap(int Nr, Choices& C)
	{
		const auto All = ExtrasFor(C.Car); if (Nr < 0 || Nr >= int(All.size())) return Asks::Nothing; Piece = Nr; Look& L = C.Looks[size_t(C.Car)]; const Extra E = All[size_t(Nr)]; if (ByKit(E) && L.Kit > 0) return Asks::Nothing; L.Parts ^= 1u << int(E); if (E == Extra::Wide) if (const auto R = RimsOf(C, C.Car)) { const FitWith New = WithOf(C, C.Car); Fitted(C, L.Setup >= 0 ? ReadySetup(C.Car, L.Setup, &*R, New).Rims : CleanRims(C.Car, *R, New)); Settle(C); } return E == Extra::Exhaust ? Asks::Springs : Asks::Body; // the exhaust only changes how it drives and sounds
	}
	// One of the workshop's dials, a click further. Only what fits: the rules say how far each one goes.
	Menu::Asks Menu::Turned(int Which, int By, Choices& C)
	{
		Look& L = C.Looks[size_t(C.Car)]; const FitWith With = WithOf(C, C.Car); const DialOf& D = Dials[Which]; Dial = Which; if (!D.Of) { const auto R = RimsOf(C, C.Car); const double Before = L.Ride; L.Ride = Clamp(std::round((L.Ride + By * D.Fast) / D.Fast) * D.Fast, RideLimits(C.Car, R ? &*R : nullptr, With).Min, 40); if (L.Ride == Before) return Asks::Nothing; L.Setup = -1; return Asks::Wheels; }
		const bool bNew = !L.Rims; const RimSet Old = Shod(C); RimSet R = Old; for (int E = 0; E < 2; E++) if (!Ends || Ends == E + 1) { const EndLimits M = LimitsOf(C.Car, R, E, With); const Limit* const Of[] = {&M.Size, &M.Width, &M.Concave, &M.Spacing, &M.Camber, &M.Stretch}; double& V = R.End[size_t(E)].*D.Of; V = Clamp(V + By * D.Step * D.Fast, Of[Which]->Min, Of[Which]->Max); }
		R = CleanRims(C.Car, R, With); if (R == Old) return bNew && L.Rims ? Asks::Wheels : Asks::Nothing; /* Shod may just have put the first rims of ours on */ Fitted(C, R); L.Setup = -1; Settle(C); return Asks::Wheels;
	}
	bool Menu::Caught(const std::string& Key, Choices& C) { if (!bListens) return false; bListens = false; if (Row < 1 || Key.empty()) return false; const bool bPad = Key.starts_with("Gamepad"); C.Hands.Bind(Job(Row - 1), Key, bPad); Column = bPad ? 1 : 0; return true; }
	// The player's own colour: three bars, for hue, how full and how bright.
	bool Menu::bMixes(const Choices& C) const { return At == Garage && !bHub && (MixOf(On()) >= 0 || TrimOf(On()) >= 0) && Chosen(C) == Count(C) - 1; }
	Menu::Asks Menu::Mix_(int Which, double To, Choices& C) { Channel = Which; auto M = MixNow(C); M = {std::round(M[0]), std::round(M[1] * 100) / 100, std::round(M[2] * 100) / 100}; /* as it is saved */ M[size_t(Which)] = Which ? std::round(Clamp(To, 0, 1) * 100) / 100 : std::fmod(std::round(To) + 720, 360); const int P = TrimOf(On()); C.Looks[size_t(C.Car)].Mixed[size_t(P < 0 ? MixOf(On()) : 4)] = M; if (P >= 0) { uint32_t V = FromHsv(M); if (std::find(HideInks().begin(), HideInks().end(), V) != HideInks().end()) V ^= 1; Cover({int(V), C.Looks[size_t(C.Car)].Cabin.Of[size_t(P)].Hide}, C); } return Asks::Look; }
	void Menu::Mixer(Sheet& S, const Choices& C)
	{
		const double U = S.High / 100, X = 6 * U, W = 46 * U, H = 3 * U; double Y = 41 * U; const auto M = MixNow(C); static const char* const Of[] = {"Color", "Depth", "Brightness"}; const auto Hue = [&](double A) { return Hex(FromHsv({A, 1, 1})); }; const double Come = Ease(Since / .35); S.Fade *= Come;
		for (int K = 0; K < 3; K++, Y += 6.6 * U)
		{
			const bool bAt = bHold && Channel == K; S.Text(Face::Plain, X, Y - .9 * U, 1.8 * U, Of[K], White.Faded(bAt || !bHold ? .95 : .55)); S.Text(Face::Strong, X + W, Y - .9 * U, 1.8 * U, K ? Per(M[size_t(K)]) : Whole(M[0]) + "°", White.Faded(.9), 1); if (bAt) S.Box(X - .45 * U, Y - .45 * U, W + .9 * U, H + .9 * U, White, .7 * U);
			if (!K) for (int I = 0; I < 6; I++) { const Ink A = Hue(I * 60), B = Hue(I * 60 + 60); S.Shade(X + W * I / 6, Y, W / 6, H, A, B, A, B); } else { const Ink A = Hex(FromHsv(K == 1 ? std::array{M[0], 0., M[2]} : std::array{M[0], M[1], 0.})), B = Hex(FromHsv(K == 1 ? std::array{M[0], 1., M[2]} : std::array{M[0], M[1], 1.})); for (int I = 0; I < 12; I++) { const auto T = [&](int J) { std::array<double, 3> Q = M; Q[size_t(K)] = J / 12.; return Hex(FromHsv(Q)); }; const Ink L_ = I ? T(I) : A, R_ = I < 11 ? T(I + 1) : B; S.Shade(X + W * I / 12, Y, W / 12, H, L_, R_, L_, R_); } }
			const double At_ = X + W * (K ? M[size_t(K)] : M[0] / 360); S.Box(At_ - .55 * U, Y - .5 * U, 1.1 * U, H + 1 * U, White, .5 * U); S.Box(At_ - .2 * U, Y - .1 * U, .4 * U, H + .2 * U, Hex(FromHsv(M)), .2 * U); for (int I = 0; I < 50; I++) Targets.push_back({X + W * I / 50, Y - U, X + W * (I + 1) / 50, Y + H + U, At, Row, 3000 + K * 50 + I});
		}
		S.Fade /= std::max(Come, 1e-6);
	}
	// The page House: who and what there is, told to it before anything else.
	void Menu::Tell(const Choices& C)
	{
		Mine.Autos.clear(); for (size_t K = 0; K < CarCards().size(); K++) if (!IsShut(int(K))) Mine.Autos.push_back({CarCards()[K].Id, CarCards()[K].Name, PaintOf(C, int(K), C.Looks[K].Of[0]).Color}); Mine.People.clear(); if (Lobby.bOpen) for (const RoomView::Who& W : Lobby.Friends) Mine.People.push_back({W.Id, W.Name, W.Paint}); Mine.List(C.Houses);
	}
	Menu::Asks Menu::Home_(int By, Choices& C) { Tell(C); if (!Dice) Dice = uint32_t(std::chrono::steady_clock::now().time_since_epoch().count()) | 1; const bool bIs = Mine.Change(Row, By, C.Houses, [this] { Dice = Dice * 1664525u + 1013904223u; return Dice >> 8; }); Row = std::min(Row, Rows() - 1); return bIs ? Asks::Home : Asks::Nothing; }
	// A car at home: the pages see it as the one that is driven, for as long as one key takes. What they answer belongs to that car and not to the one outside.
	template<class F> Menu::Asks Menu::Lend(Choices& C, const F& Do) { if (OnBench < 0) return Do(); const int Mine_ = C.Car; C.Car = OnBench; const Asks A = Do(); C.Car = Mine_; if (!bOpen || A == Asks::Nothing) return Asks::Nothing; Did = A; return Asks::Bench; }
	void Menu::Visit(int Ask) { Open(); Go(Trade); Row = Counter.To(Ask); }
	void Menu::Work(int Car, bool bHigh) { OnBench = Car; bOpen = true; Go(bHigh ? Suspension : Garage); }
	Menu::Asks Menu::Take(Press P, Choices& C) { return Lend(C, [&] { return Take_(P, C); }); }
	Menu::Asks Menu::Point(double X, double Y, bool bClick, Choices& C) { return Lend(C, [&] { return Point_(X, Y, bClick, C); }); }
	void Menu::Draw(Sheet& S, const Choices& C, double Dt) { const int On_ = OnBench; Draw1(S, C, Dt); if (bOpen && On_ >= 0 && Counter.bBench) Counter.Beside(S, C, On_, At == Garage ? 0 : 1); }
	void Menu::Draw1(Sheet& S, const Choices& C, double Dt) { if (OnBench < 0 || OnBench == C.Car) Draw_(S, C, Dt); else { Choices T = C; T.Car = OnBench; Draw_(S, T, Dt); } if (!bOpen && Shown <= 0) OnBench = -1; }
	Menu::Asks Menu::Take_(Press P, Choices& C)
	{
		if (At == House) { Tell(C); Row = std::min(Row, Rows() - 1); if (Mine.bNames && P != Press::Left && P != Press::Right) { const Asks A = Home_(HomeView::Enter, C); if (P == Press::Accept || P == Press::Back) return A; } switch (P) { case Press::Left: return Home_(-1, C); case Press::Right: return Home_(1, C); case Press::Accept: return Home_(HomeView::Enter, C); default: break; } }
		if (At == Trade) { Row = std::min(Row, Rows() - 1); if (Mine.bNames && P != Press::Left && P != Press::Right) { Mine.Named(C.Houses); if (Counter.Changed) Counter.Changed(); if (P == Press::Accept || P == Press::Back) return Asks::Home; } if (const int By = P == Press::Left ? -1 : P == Press::Right ? 1 : P == Press::Accept ? ShopView::Enter : P == Press::More ? ShopView::Drop : 0) { Mine.Of = Homes::Kind::Shop; return Counter.Take(Row, By, C.Houses, Mine.bNames) ? Asks::Home : Asks::Nothing; } }
		if (At == Songs) { Row = std::min(Row, Rows() - 1); switch (P) { case Press::Left: Tapes.Take(Row, -1); return Asks::Nothing; case Press::Right: Tapes.Take(Row, 1); return Asks::Nothing; case Press::Accept: Tapes.Take(Row, MusicView::Enter); return Asks::Nothing; case Press::More: Tapes.Take(Row, MusicView::Drop); return Asks::Nothing; default: break; } }
		Land(C);
		if (P == Press::More) { if (At == Suspension) { Ends = (Ends + 1) % 3; return Asks::Nothing; } if (At != Garage || bHub) return Asks::Nothing; if (On() == Bench::Fit) { Ends = (Ends + 1) % 3; return Asks::Nothing; } const int T = TrimOf(On()); if (T < 0 || bPainted(IdOn(C), TrimPart(T))) return Asks::Nothing; const auto L = HidesFor(TrimPart(T)); const Covered Is = C.Looks[size_t(C.Car)].Cabin.Of[size_t(T)]; const size_t At_ = size_t(std::find(L.begin(), L.end(), Is.Hide) - L.begin()); return Dressed(L[Is.Ink < 0 ? 0 : (At_ + 1) % L.size()], C); } // the next material, or which wheels
		if (At == Garage && bHub) switch (P) { case Press::Up: return Asks::Nothing; case Press::Down: case Press::Accept: Enter(Tile, C); return Asks::Nothing; default: break; } else if (At == Garage && P == Press::Back && !bHold) { Tile = ShopOf(On()); bHub = true; return Asks::Nothing; }
		if (bHold && bMixes(C)) { const double Is = MixNow(C)[size_t(Channel)], By = Channel ? .04 : 6; switch (P) { case Press::Left: return Mix_(Channel, Is - By, C); case Press::Right: return Mix_(Channel, Is + By, C); case Press::Up: Channel = (Channel + 2) % 3; return Asks::Nothing; case Press::Down: Channel = (Channel + 1) % 3; return Asks::Nothing; case Press::Accept: case Press::Back: bHold = false; return Asks::Nothing; default: bHold = false; } }
		if (bHold && At == Garage && On() == Bench::Fit) switch (P) { case Press::Left: return Turned(Dial, -1, C); case Press::Right: return Turned(Dial, 1, C); case Press::Up: Ends = (Ends + 2) % 3; return Asks::Nothing; case Press::Down: Ends = (Ends + 1) % 3; return Asks::Nothing; case Press::Accept: case Press::Back: bHold = false; return Asks::Nothing; default: bHold = false; }
		if (At == Desk && !WheelAsks.empty() && (P == Press::Accept || P == Press::Right || P == Press::Down)) return Asks::Skip;
		if (At == Desk && (P == Press::Accept || P == Press::Left || P == Press::Right)) { if (!Wheel || Row < 2) return P != Press::Accept || !Wheel ? Asks::Nothing : Row ? Asks::Check : Asks::Learn; TurnRow(*Wheel, size_t(Row - 2), P == Press::Left ? -1 : 1); return Asks::Force; }
		if (At == Suspension) switch (P) { case Press::Left: return Sprung(-1, C); case Press::Right: return Sprung(1, C); case Press::Accept: Ends = (Ends + 1) % 3; return Asks::Nothing; default: break; }
		if (At == Dyno) switch (P) { case Press::Left: return Engine_(-1, C); case Press::Right: return Engine_(1, C); case Press::Accept: return Engine_(9, C); default: break; }
		if (At == You) switch (P) { case Press::Left: return Mirror(-1, C); case Press::Right: case Press::Accept: return Mirror(1, C); default: break; }
		if (At == Crew) switch (P) { case Press::Left: return InRoom(-1, false, C); case Press::Right: return InRoom(1, false, C); case Press::Accept: return InRoom(1, true, C); default: break; }
		if (At == Binding) switch (P) { case Press::Accept: if (Row) { bListens = !bListens; return Asks::Nothing; } [[fallthrough]]; case Press::Left: case Press::Right: if (Row) { Column = 1 - Column; return Asks::Nothing; } C.Hands.Take((C.Hands.Preset + (P == Press::Left ? 1 : 1)) % 2); return Asks::Control; case Press::Back: if (bListens) { bListens = false; return Asks::Nothing; } break; default: bListens = false; }
		switch (P)
		{
		case Press::Up: case Press::Down: { const int Had = Row; int To = Row; do To = (To + (P == Press::Up ? Rows() - 1 : 1)) % Rows(); while (To != Had && Elsewhere(To, C)); Row = To; return Asks::Nothing; } case Press::NextPage: case Press::LastPage: { int To = At; do To = (To + (P == Press::NextPage ? 1 : Pages - 1)) % Pages; while (!Shows(To)); Go(To); return Asks::Nothing; } case Press::Back: bOpen = false; return Asks::Go;
		case Press::Accept: if (At == Settings) { Turn(Row, 1, C); return Asks::Setting; } if (At == Garage) { if (On() == Bench::Parts) return Swap(Chosen(C), C); bHold = On() == Bench::Fit || bMixes(C); return Asks::Nothing; } bOpen = false; return Asks::Go;
		default: { const int By = P == Press::Right ? 1 : -1; if (At == Settings) { Turn(Row, By, C); return Asks::Setting; } const int N = Count(C); if (N < 2) return Asks::Nothing; if (At == Garage && !bHub && bSmokes(On())) return Set(Chosen(C) + By, C); int To = (Chosen(C) + By + N) % N; for (int K = 0; At == Cars && K < N && IsShut(To); K++) To = (To + By + N) % N; return Set(To, C); }
		}
	}
	Menu::Asks Menu::Point_(double X, double Y, bool bClick, Choices& C)
	{
		if (bClick) for (size_t K = Targets.size(); K-- > 0;)
		{
			const Target T = Targets[K]; if (X < T.X0 || X > T.X1 || Y < T.Y0 || Y > T.Y1) continue;
			if (T.Page != At) { Mine.Named(C.Houses); Go(T.Page); return Asks::Nothing; }
			if (T.Card == -2) { bOpen = false; return Asks::Go; } if (T.Card == -3) { Tile = ShopOf(On()); bHub = true; return Asks::Nothing; } if (At == Garage && bHub) { if (T.Card >= 0) Enter(Shops(C)[size_t(T.Card)], C); return Asks::Nothing; }
			Row = T.Row; if (At == Desk) return T.Card || Row < 2 ? Take_(Row < 2 ? Press::Accept : T.Card < 0 ? Press::Left : Press::Right, C) : Asks::Nothing;
			if (At == Binding) { if (!Row) return T.Card ? Take_(Press::Right, C) : Asks::Nothing; if (T.Card) { Column = T.Card > 1 ? 1 : 0; bListens = true; } return Asks::Nothing; }
			if (At == Garage && bSmokes(On()) && T.Card == 9) { const double Lip = (T.Y1 - T.Y0) / 8; Held.bIs = true; Held.X0 = T.X0 + Lip; Held.X1 = T.X1 - Lip; return Slide_(X, C); } if (At == Settings && T.Card == 9) { Held.bIs = true; Held.X0 = T.X0 + (T.Y1 - T.Y0) / 8.6; Held.X1 = T.X1 - (T.Y1 - T.Y0) / 8.6; return Slide_(X, C); } // the target is a little wider than its bar, so that both ends can be hit
			if (At == Settings) { if (T.Card) Turn(Row, T.Card, C); return T.Card ? Asks::Setting : Asks::Nothing; }
			if (At == You) return T.Card ? Mirror(T.Card, C) : Asks::Nothing;
			if (At == Crew) return T.Card ? InRoom(T.Card == 9 ? 1 : T.Card, T.Card == 9, C) : Asks::Nothing;
			if (At == House) return T.Card ? Home_(T.Card, C) : Asks::Nothing;
			if (At == Trade) { if (Mine.bNames) Mine.Named(C.Houses); Mine.Of = Homes::Kind::Shop; return T.Card && Counter.Take(Row, T.Card, C.Houses, Mine.bNames) ? Asks::Home : Asks::Nothing; }
			if (At == Songs) { if (T.Card) Tapes.Take(Row, T.Card); return Asks::Nothing; }
			if (At == Dyno) return T.Card ? Engine_(T.Card, C) : Asks::Nothing;
			if (At == Suspension) { if (T.Card >= 2000) { Ends = T.Card - 2000; return Asks::Nothing; } return T.Card ? Sprung(T.Card, C) : Asks::Nothing; }
			if (T.Card >= 3000) { const int Bar = (T.Card - 3000) / 50; const double F = ((T.Card - 3000) % 50 + (X - T.X0) / (T.X1 - T.X0)) / 50; return Mix_(Bar, Bar ? F : F * 359, C); }
			if (T.Card >= 2000) { if (At == Garage && TrimOf(On()) >= 0) return Dressed(T.Card - 2000, C); Ends = T.Card - 2000; return Asks::Nothing; }
			if (T.Card >= 1000) return Turned((T.Card - 1000) / 2, T.Card % 2 ? 1 : -1, C);
			if (At == Garage && On() == Bench::Parts && T.Card >= 0) { if (T.Card == Chosen(C)) return Swap(T.Card, C); Piece = T.Card; return Asks::Nothing; }
			return T.Card >= 0 ? Set(T.Card, C) : Asks::Nothing;
		}
		return Asks::Nothing;
	}

	// ---- how it looks. All measures in hundredths of the screen's height. White lettering, one accent, thin lines, and pictures that speak for themselves.
	static std::string Upper(std::string T) { for (char& C : T) if (C >= 'a' && C <= 'z') C = char(C - 32); return T; }
	static double Caps(Sheet& S, double X, double Y, double Size, const std::string& T, const Ink& C, double Align = 0) { return S.Text(Face::Plain, X, Y, Size, Upper(T), C, Align, 1, 0, 0, .09); } // small lettering, set wide
	static std::string ButtonOf(const std::string& Key, int Pad) // what the same thing is called on a controller. The faces go by where they are: on Nintendo's the lower one is B
	{
		if (!Pad) return Key; static const std::map<std::string, std::array<const char*, 3>> All = {{"Enter", {"A", "Cross", "B"}}, {"Esc", {"B", "Circle", "A"}}, {"F", {"X", "Square", "Y"}}, {"Q E", {"LB RB", "L1 R1", "L R"}}, {"Tab", {"RB", "R1", "R"}}, {"A D", {"Left Right", "Left Right", "Left Right"}}, {"W S", {"Up Down", "Up Down", "Up Down"}}, {"Right mouse", {"Right stick", "Right stick", "Right stick"}}, {"Wheel", {"LT RT", "L2 R2", "ZL ZR"}}}; const auto F = All.find(Key); return F == All.end() ? Key : F->second[size_t(std::clamp(Pad, 1, 3) - 1)];
	}
	static Ink ClassInk(const std::string& C) { return C == "X" ? Hex(0x2fa84a) : C == "S2" ? Hex(0x2f63e0) : C == "S1" ? Hex(0x8f35c9) : C == "A" ? Hex(0xd22b35) : C == "B" ? Hex(0xe0701c) : Hex(0xcfa91c); }
	static double Badge(Sheet& S, const Rated& Car, double X, double Y, double H, double Align = 0) // the class in its colour and the number beside it; gives back its width
	{
		const double Size = H * .80, F = Y + H * .785, A = Sheet::Width(Face::Strong, Size, Car.Class) + H * .56, N = Sheet::Width(Face::Strong, Size, std::to_string(Car.Score)) + H * .56, All = A + N; X -= All * Align; const Ink C = ClassInk(Car.Class);
		S.Shade(X, Y, A, H, Toward(C, White, .14), C, C, Toward(C, Dark, .22)); S.Text(Face::Strong, X + A / 2 - H * .03, F, Size, Car.Class, White, .5); S.Box(X + A, Y, N, H, Ink{.96, .965, .97, 1}); S.Text(Face::Strong, X + A + N / 2 - H * .03, F, Size, std::to_string(Car.Score), Dark, .5); return All;
	}
	static void Frame(Sheet& S, double X, double Y, double W, double H, double T, const Ink& C) { S.Box(X, Y, W, T, C); S.Box(X, Y + H - T, W, T, C); S.Box(X, Y + T, T, H - T * 2, C); S.Box(X + W - T, Y + T, T, H - T * 2, C); }
	static std::pair<std::string, std::string> Split(const std::string& Name) { const std::string N = Name.substr(5); const size_t K = N.find(' '); return {N.substr(0, K), N.substr(K + 1)}; } // maker and model

	static bool Balls(Bench B) { return (SlotOf(B) >= 0 && B != Bench::Metal) || B == Bench::Leds || B == Bench::LedMode || B == Bench::Stars || B == Bench::LedBright; } static bool Weighs(Bench B) { return B == Bench::Body || B == Bench::Parts || B == Bench::Rims || B == Bench::Tires || B == Bench::Stance || B == Bench::Fit; } // Weighs: it changes how the car drives
	static Ink Dimmed(uint32_t K, double Dim) { Ink I = Hex(K); I.R *= float(Dim); I.G *= float(Dim); I.B *= float(Dim); return I; }
	// The cabin of this very car in any colours: its photograph, and over it each part that is covered in something else.
	static void CabinPicture(Sheet& S, const std::string& Car, const Trim& T, double X, double Y, double W, double H, double Dim, Spot2 From = {0, 0}, Spot2 To = {1, 1})
	{
		S.Picture(PictureOf("Cabin_" + Car + "_0"), X, Y, W, H, Dimmed(0xffffff, Dim), From, To); for (size_t P = 0; P < TrimParts; P++) if (T.Of[P].Ink >= 0 && HasTrim(Car, TrimPart(P))) S.Picture(PictureOf("Cabin_" + Car + "_" + std::to_string(P + 1)), X, Y, W, H, Dimmed(uint32_t(T.Of[P].Ink), Dim), From, To);
	}
	static void HidePicture(Sheet& S, int Hide_, int V, double X, double Y, double W, double H, double Dim) { const std::string N = std::to_string(Hide_); Ink Lit = Hex(uint32_t(V)); const double Most = std::max({Lit.R, Lit.G, Lit.B, .001}), Up = std::min(1.6, 1 / Most) * Dim; /* the picture is darker than white; a card has to show what color it is */ Lit.R *= Up; Lit.G *= Up; Lit.B *= Up; S.Picture(PictureOf("Hide_" + N), X, Y, W, H, Lit); S.Picture(PictureOf("Gleam_" + N), X, Y, W, H, Dimmed(0xffffff, Dim)); }
	static void Framed(Sheet& S, const Look& L, double Px, double Py, double Pw, double Dim) // the shop's frame round the plate
	{
		const FrameSigns F = FrameOf(L); if (!F.bOn) return; const double K = Pw / 304.8, Ph = Pw / 2, R = FrameSigns::Rim * K, B = FrameSigns::Band * K, Mid = Py + FrameSigns::Middle * K; const Ink Black = Dimmed(0x14161a, Dim), C = Dimmed(F.Ink, Dim); S.Box(Px - R * .2, Py - R * .2, Pw + R * .4, R * .2 + 5.6 * K, Black, R * .4); S.Box(Px - R * .2, Py, R * 1.2, Ph, Black, R * .2); S.Box(Px + Pw - R, Py, R * 1.2, Ph, Black, R * .2); S.Box(Px - R * .2, Py + Ph - B, Pw + R * .4, B + R * .2, Black, R * .4);
		if (F.Logo) LogoPicture(S, F.Logo, Px + F.LogoAt * K, Mid, 17 * K, C); for (const float V : F.Letters) if (V >= 1000) { const int Nr = int(V) / 1000; S.Text(Face::Plain, Px + (V - Nr * 1000) * K, Mid + FrameSigns::High * K / 2, FrameSigns::High * K / .7, std::string(1, Nr == 37 ? '-' : Nr > 26 ? char('0' + Nr - 27) : char('A' + Nr - 1)), C, .5); }
	}
	void LogoPicture(Sheet& S, int Nr, double X, double Y, double Size, const Ink& C) { if (Nr < 1) return; static const int Pic = PictureOf("Logos"); Nr--; S.Picture(Pic, X - Size / 2, Y - Size / 2, Size, Size, C, {(Nr % 4) / 4., (Nr / 4) / 3.}, {(Nr % 4 + 1) / 4., (Nr / 4 + 1) / 3.}); }
	void PlatePicture(Sheet& S, const Look& L, int Nr, double Px, double Py, double Pw, double U, double Dim)
	{
		const PlateStyle& Q = PlateStyles()[size_t(Nr)]; const double Ph = Pw / 2; if (!Q.Ground && !Q.Ink) { S.Text(Face::Strong, Px + Pw / 2, Py + Ph * .62, 3 * U, "–", White.Faded(.6), .5); return; }
		S.Box(Px - .25 * U, Py - .25 * U, Pw + .5 * U, Ph + .5 * U, Dark, .7 * U); S.Box(Px, Py, Pw, Ph, Dimmed(Q.Ground, Dim), .5 * U); if (Q.Strip) S.Box(Px, Py, Pw * .075, Ph, Dimmed(Q.Strip, Dim), .3 * U);
		Look Shown_ = L; Shown_.Plate = Nr; const PlateSigns G = SignsOf(Shown_); const double K = Pw / 304.8, Tall = 66 * K / .7; S.Text(Face::Plain, Px + Pw / 2, Py + 21 * K, 11 * K / .7, "FOR A RIDE", Dimmed(Q.Words, Dim), .5); const std::string T = CleanPlate(L.Says); Framed(S, L, Px, Py, Pw, Dim); for (size_t I = 0; I < T.size(); I++) if (T[I] != ' ') S.Text(Face::Plain, Px + G.At[I] * K, Py + 118 * K, Tall, std::string(1, T[I]), Dimmed(Q.Ink, Dim), .5, std::min(1., double(G.Pitch) / 37.5));
	}
	Spot2 Menu::CardSize() const
	{
		if (At == Cars) return {37, 21.5};
		if (At == Drive) return {36, 20}; if (bHub) return {22, 20}; if (TrimOf(On()) >= 0) return {13.5, 17};
		switch (On()) { case Bench::Ready: return {28, 20.5}; case Bench::Body: return {37, 21.5}; case Bench::Rims: return {17.5, 21}; case Bench::Metal: return {15.5, 19.5}; case Bench::Tires: return {27.5, 21}; case Bench::Stance: return {28, 18.5}; case Bench::Fit: return {22.4, 17}; case Bench::Parts: return {30, 17}; case Bench::Plate: return {18, 16}; default: return {12.5, 15.5}; }
	}

	// Everything the workshop has to say about the car as it stands now. Worked out anew only when something on it changed.
	static bool Drives(const Look& A, const Look& B) { return A.Parts == B.Parts && A.Kit == B.Kit && A.Rims == B.Rims && A.Ride == B.Ride && A.Setup == B.Setup && A.End == B.End; } // the same to drive, whatever colour it is
	const Rated& Menu::RatedNow(const Choices& C, int Car) const
	{
		Weighed& W = Scales[size_t(Car)]; const Look& L = C.Looks[size_t(Car)]; const Chassis& Q = C.Under[size_t(Car)]; if (!W.bAny || !(W.Built == C.Bays[size_t(Car)]) || !Drives(W.Of, L) || !(W.Under == Q)) W = {true, C.Bays[size_t(Car)], L, Q, RatedOf(SpecOf(C, Car))}; return W.Is;
	}
	const Menu::Judged& Menu::Judge(const Choices& C) const
	{
		const Look& L = C.Looks[size_t(C.Car)]; if (Seen.Car == C.Car && Drives(Seen.Of, L) && Seen.Built == C.Bays[size_t(C.Car)]) return Seen; Seen.Car = C.Car; Seen.Of = L; Seen.Built = C.Bays[size_t(C.Car)]; const auto R = RimsOf(C, C.Car); const FitWith W = WithOf(C, C.Car); Choices Bare = C; Bare.Looks[size_t(C.Car)] = {}; Bare.Bays[size_t(C.Car)] = {};
		Seen.Now = FiguresOf(SpecOf(C, C.Car)); Seen.Was = FiguresOf(SpecOf(Bare, C.Car)); Seen.Can_ = RatedNow(C, C.Car); Seen.Had = RatedOf(SpecOf(Bare, C.Car)); Seen.Now.Launch = Seen.Can_.Sixty; Seen.Was.Launch = Seen.Had.Sixty; Seen.Bars = BarsOf(Seen.Now); Seen.Marks = BarsOf(Seen.Was); RimSet Own; Own.End = StockEnds(C.Car); const RimSet& Q = R ? *R : Own; for (int E = 0; E < 2; E++) { Seen.At[size_t(E)] = CornerOf(C.Car, R ? &*R : nullptr, E, W); Seen.Can[size_t(E)] = LimitsOf(C.Car, Q, E, W); } Seen.Low = RideLimits(C.Car, R ? &*R : nullptr, W); return Seen;
	}
	static std::string Signed(double V) { return (V > 0 ? "+" : "") + Whole(V); }
	static double Lines(Sheet& S, double X, double Y, double Size, double Room, const std::string& T, const Ink& C) // breaks at spaces; gives back where the next line would stand
	{
		std::string Line; for (size_t K = 0; K <= T.size();) { size_t N = T.find(' ', K); if (N == std::string::npos) N = T.size(); const std::string Word = T.substr(K, N - K), More = Line.empty() ? Word : Line + " " + Word; if (!Line.empty() && Sheet::Width(Face::Plain, Size, More) > Room) { S.Text(Face::Plain, X, Y, Size, Line, C); Y += Size * 1.4; Line = Word; } else Line = More; K = N + 1; } if (!Line.empty()) { S.Text(Face::Plain, X, Y, Size, Line, C); Y += Size * 1.4; } return Y;
	}

	// Top left: the car, or the part that is being chosen, as large as there is room for.
	void Menu::Title(Sheet& S, const Choices& C) const
	{
		const CarCard& Car = CarCards()[size_t(C.Car)]; const Look& L = C.Looks[size_t(C.Car)]; const auto [Maker, Model] = Split(Car.Name); const double U = S.High / 100, Side = 6 * U, Come = Ease(Since / .4), X = Side - (1 - Come) * 4 * U, Room = (At == Cars || (At == Garage && (bHub || Weighs(On()))) ? S.Wide - 50 * U : S.Wide * .62) - Side; std::string Small = Car.Name.substr(0, 4) + "  " + Maker, Big = Model; std::vector<std::string> Say; const Bench B = On(); const auto R = RimsOf(C, C.Car);
		if (At == Garage && !bHub && ShopOf(B) == ShopTile::Cabin && B != Bench::Inside)
		{
			Small = Model + "  interior"; if (const int P = TrimOf(B); P >= 0) { const TrimName N = TrimNameOf(Car.Id, TrimPart(P)); const Covered Is = L.Cabin.Of[size_t(P)]; Big = N.Name; Say.push_back(N.Note); if (Is.Ink >= 0) Say.push_back(HideInkName(Is.Ink) + (bPainted(Car.Id, TrimPart(P)) ? std::string(" paint") : std::string(", ") + Hides()[size_t(Is.Hide)].Name)); } else if (B == Bench::Ready) { const int K = SetOn(Car.Id, L.Cabin); Big = K == -1 ? "As it came" : K < 0 ? "Your own" : TrimSets()[size_t(K)].Name; Say.push_back(K == -1 ? "The cabin as it left the factory" : K < 0 ? "Put together by you" : TrimSets()[size_t(K)].Note); } else { Big = GarageRows[Row]; Say.push_back(B == Bench::Stars ? "Small lights in the headliner" : B == Bench::LedMode ? "What the strips do by themselves" : "Strips along the dash and the doors"); }
		}
		else if (At == Garage && !bHub && !Balls(B))
		{
			const auto& At_ = Judge(C).At; const auto Size = [&](size_t E) { return Whole(At_[E].Size) + " x " + Short(std::round(At_[E].RimWidth / .0254 * 2) / 2); }; Small = Model; const std::string Sizes = Size(0) == Size(1) ? Size(0) + " in" : Size(0) + " front   " + Size(1) + " rear";
			if (B == Bench::Body) { const int K = WithOf(C, C.Car).Kit; Small += "  body kit"; Big = K < 0 ? "As built" : Kits()[size_t(K)].Name; Say.push_back(K >= 0 ? Kits()[size_t(K)].Note : KitsFor(C.Car).empty() ? "There is no body kit for this car yet." : "The body as it left the factory."); }
			else if (B == Bench::Parts) { const Extra E = ExtrasFor(C.Car)[size_t(Chosen(C))]; Small += Has(C, C.Car, E) ? "  fitted" : "  parts"; Big = InfoOf(E).Name; Say.push_back(ByKit(E) && L.Kit > 0 ? "The body kit has its own in its place." : InfoOf(E).Note); }
			else if (B == Bench::Plate) { Small += "  plate"; const bool bOn = L.Plate + 1 < int(PlateStyles().size()); Big = !bOn ? "No plate" : L.Says.empty() ? "Blank" : L.Says; Say.push_back(bOn ? std::string(PlateStyles()[size_t(L.Plate)].Name) + ". Type up to eight letters and numbers." : "Type something to put one on."); }
			else if (B == Bench::Rims) { Small = R ? RimStyles()[size_t(L.Rims - 1)].Group + " rims" : Model + "  rims"; Big = R ? RimStyles()[size_t(L.Rims - 1)].Name : "As built"; Say.push_back(Sizes); }
			else if (B == Bench::Metal) { Small = (R ? RimStyles()[size_t(L.Rims - 1)].Name : Model) + "  finish"; Big = L.Of[2] ? RimFinishes()[size_t(L.Of[2] - 1)].Name : R ? RimFinishes()[size_t(RimStyles()[size_t(L.Rims - 1)].Finish)].Name : "As built"; }
			else if (B == Bench::Tires) { const TireKind& K = TireKinds()[R ? size_t(L.End[1].Kind) : 0]; static const char* const Kind[] = {"Street", "Semi-slick", "Slick", "Drift", "Drag"}; Small = std::string(Kind[R ? size_t(L.End[1].Kind) : 0]) + " tire"; Big = R ? K.Brand : "As built"; if (R) for (size_t E = 0; E < 2; E++) Say.push_back((E ? "Rear  " : "Front  ") + TireSize(L.End[E].Kind, At_[E].R, At_[E].RimR, At_[E].TireWidth)); }
			else { Small += B == Bench::Fit ? "  fitment" : "  stance"; Big = L.Setup >= 0 ? SetupNames[L.Setup] : R && (B == Bench::Fit) ? "Your own" : R ? "Fresh" : "As built"; Say.push_back(L.Setup >= 0 ? SetupNotes[L.Setup] : R ? "Its own sizes, filling the arches" : "As it left the factory"); Say.push_back(Sizes); }
		}
		const double Tall = std::min(10 * U, 10 * U * Room / Sheet::Width(Face::Strong, 10 * U, Big)); S.Fade *= Come; Caps(S, X, 17.6 * U, 2 * U, Small, White.Faded(.75)); S.Text(Face::Strong, X - Tall * .02, 17.6 * U + Tall * .95, Tall, Big, White); double Y = 17.6 * U + Tall * .95 + 2.6 * U; if (Say.empty()) Badge(S, RatedNow(C, C.Car), X, Y, 3.3 * U); else for (const std::string& T : Say) Y = Lines(S, X, Y + 1.8 * U, 2.4 * U, 52 * U, T, White.Faded(.88)) - 1.6 * U; S.Fade /= std::max(Come, 1e-6);
	}

	// A part or a tune, in words: what it is called, what it does, and whether it is on the car.
	void Menu::Worded(Sheet& S, const Choices& C, int Nr, double X, double Y, double W, double, double Foot, double On) const
	{
		const double U = S.High / 100, Left_ = X + 1.8 * U; const Ink Say = White.Faded(Mix(.72, 1, On)), Soft_ = White.Faded(Mix(.45, .72, On)); const Look& L = C.Looks[size_t(C.Car)];
		const Extra E = ExtrasFor(C.Car)[size_t(Nr)]; const bool bOn = Has(C, C.Car, E), bNever = ByKit(E) && L.Kit > 0; const std::string Is = bNever ? "By the kit" : bOn ? "Fitted" : On > .5 ? "Fit it" : "Not fitted"; const double Pw = Sheet::Width(Face::Strong, 1.7 * U, Is) + 1.8 * U; S.Box(Left_, Y + 1.7 * U, Pw, 2.7 * U, bOn ? Orange : White.Faded(On > .5 && !bNever ? .24 : .12), .5 * U); S.Text(Face::Strong, Left_ + Pw / 2, Y + 3.7 * U, 1.7 * U, Is, bOn ? White : Say, .5);
		S.Text(Face::Strong, Left_, Y + 8.4 * U, std::min(3 * U, 3 * U * (W - 3.6 * U) / Sheet::Width(Face::Strong, 3 * U, InfoOf(E).Name)), InfoOf(E).Name, Say); Lines(S, Left_, Y + 11.2 * U, 1.75 * U, W - 3.6 * U, InfoOf(E).Note, Soft_);
	}
	// Top right in the workshop: how the car drives now, next to how it came.
	void Menu::Verdict(Sheet& S, const Choices& C, double Dt)
	{
		const Judged& J = Judge(C); const double U = S.High / 100, W = 32 * U, R = S.Wide - 6 * U, X = R - W, Come = Ease(Since / .45); const Ink None = Dark.Faded(0), Deep = Dark.Faded(.80 * Come); S.Shade(X - 26 * U, 0, 26 * U, 72 * U, None, Deep, None, None); S.Shade(X, 0, S.Wide - X, 72 * U, Deep, Deep, None, None);
		const bool bMiles = C.Measure == Units::Miles; struct Row_ { const char* Name; std::string Value; double Better; }; const Figures &N = J.Now, &O = J.Was; const auto Off = [](double A, double B, double Least) { return std::abs(A - B) < Least ? 0. : A - B; };
		const Row_ L[] = {{"Cornering", Fixed(N.Corner, 2) + " g", Off(N.Corner, O.Corner, .005)}, {bMiles ? "0–60 mph" : "0–97 km/h", Fixed(N.Launch, 1) + " s", Off(O.Launch, N.Launch, .05)}, {bMiles ? "60–0 mph" : "97–0 km/h", bMiles ? Whole(N.Stop) + " ft" : Whole(N.Stop / 3.281) + " m", Off(O.Stop, N.Stop, .5)}, {"Sharpness", Fixed(J.Bars[3] / 10, 1), Off(J.Bars[3], J.Marks[3], .5)}, {"Slide control", Fixed(J.Bars[4] / 10, 1), Off(J.Bars[4], J.Marks[4], .5)}};
		static constexpr Ink Good{.36, .86, .50, 1}, Worse{1, .55, .30, 1}; Caps(S, X, 17.6 * U, 1.4 * U, "How it drives", White.Faded(.6)); double Y = 22.2 * U;
		{
			const Rated &Can = J.Can_, &Had = J.Had; const double Pace = bMiles ? 2.23694 : 3.6, Heft = bMiles ? 2.20462 : 1; struct Sum { std::string Value; const char* Unit; double Better; }; const Sum Sums[3] = {{Whole(Can.Power), "hp", Off(Can.Power, Had.Power, .5)}, {Whole(Can.Top * Pace), bMiles ? "mph" : "km/h", Off(Can.Top * Pace, Had.Top * Pace, .5)}, {Whole(Can.Weight * Heft), bMiles ? "lb" : "kg", Off(Had.Weight * Heft, Can.Weight * Heft, .5)}}; // power, top speed and weight, in the colour of better or worse than it came
			for (int K = 0; K < 3; K++) { const double Vw = Sheet::Width(Face::Strong, 3 * U, Sums[K].Value), All = Vw + .5 * U + Sheet::Width(Face::Plain, 1.6 * U, Sums[K].Unit), Sx = X + (W - All) * K / 2; S.Text(Face::Strong, Sx, Y, 3 * U, Sums[K].Value, Sums[K].Better > 0 ? Good : Sums[K].Better < 0 ? Worse : White); S.Text(Face::Plain, Sx + Vw + .5 * U, Y, 1.6 * U, Sums[K].Unit, White.Faded(.7)); }
		}
		Y += 4.9 * U;
		for (size_t K = 0; K < 5; K++, Y += 4.3 * U)
		{
			const Ink In = L[K].Better > 0 ? Good : L[K].Better < 0 ? Worse : White; Slid[K] += (J.Bars[K] / 100 - Slid[K]) * (1 - std::exp(-Dt * 9)); S.Text(Face::Plain, X, Y, 2 * U, L[K].Name, White.Faded(.85)); const double Vw = S.Text(Face::Strong, R, Y, 2.6 * U, L[K].Value, White, 1);
			if (L[K].Better != 0) { const double Ax = R - Vw - 2 * U, Ay = Y - .85 * U, H = L[K].Better > 0 ? 1 : -1; S.Line({{Ax - .6 * U, Ay + .35 * H * U}, {Ax, Ay - .35 * H * U}, {Ax + .6 * U, Ay + .35 * H * U}}, .3 * U, In); }
			const double By = Y + 1.1 * U, Mark = J.Marks[K] / 100, A = std::min(Mark, Slid[K]), B = std::max(Mark, Slid[K]); S.Box(X, By, W, .26 * U, White.Faded(.18)); if (A > .004) S.Box(X, By - .06 * U, W * A, .38 * U, White.Faded(.92)); if (B - A > .004) S.Box(X + W * A, By - .06 * U, W * (B - A), .38 * U, L[K].Better < 0 ? Worse.Faded(.55) : Good); S.Box(X + W * Mark - .11 * U, By - .55 * U, .22 * U, 1.36 * U, White);
		}
		if (On() != Bench::Fit && On() != Bench::Stance) return; // and what is close to what
		Y += 1.2 * U; S.Box(X, Y - 3.2 * U, W, .1 * U, White.Faded(.2)); const auto Mm = [](double V) { return Whole(V * 1000) + " mm"; }; const auto Arch = [&](double P) { return P > .0005 ? Mm(P) + " outside" : P > -.006 ? std::string("Flush") : Mm(-P) + " inside"; };
		const Corner &F = J.At[0], &B = J.At[1]; Caps(S, X + W * .60, Y, 1.4 * U, "Front", White.Faded(.6), 1); Caps(S, R, Y, 1.4 * U, "Rear", White.Faded(.6), 1); const auto Gap = [&](const char* Name, const std::string& P, const std::string& Q, bool bClose, bool bClose2) { Y += 3.1 * U; S.Text(Face::Plain, X, Y, 1.9 * U, Name, White.Faded(.8)); S.Text(Face::Strong, X + W * .60, Y, 1.9 * U, P, bClose ? Worse : White, 1); S.Text(Face::Strong, R, Y, 1.9 * U, Q, bClose2 ? Worse : White, 1); };
		Gap("Tire to arch", Arch(F.Poke), Arch(B.Poke), F.Poke > .0005, B.Poke > .0005); Gap("Spokes to brake", Mm(F.ClearBrake), Mm(B.ClearBrake), F.ClearBrake < .005, B.ClearBrake < .005); Gap("Full lock", F.ClearSteer < -.006 ? "Rubs" : F.ClearSteer < .003 ? "Close" : "Free", "–", F.ClearSteer < .003, false);
	}

	// One dial of the workshop: what it is at in front and at the back, and how far it could go.
	void Menu::Dialed(Sheet& S, const Choices& C, int Nr, double X, double Foot, double On_)
	{
		const Judged& J = Judge(C); const Look& L = C.Looks[size_t(C.Car)]; const double U = S.High / 100, W = 22.4 * U, H = 17 * U, Y = Foot - H; const bool bHeld = bHold && Nr == Dial, bRide = !Dials[Nr].Of; const Ink T0 = Toward(Ink{.115, .125, .145, .92}, Ink{.20, .215, .245, .96}, On_), T1 = Toward(Ink{.045, .05, .06, .96}, Ink{.07, .077, .09, .97}, On_); S.Shade(X, Y, W, H, T0, T0, T1, T1); const Ink Say = White.Faded(Mix(.75, 1, On_)); S.Text(Face::Strong, X + 1.6 * U, Y + 3.3 * U, 2.3 * U, Dials[Nr].Name, Say);
		const Limit* Of[2] = {&J.Low, &J.Low}; double V[2] = {L.Ride, L.Ride}, Lo = -60, Hi = 40; if (!bRide) { static constexpr double Span[][2] = {{15, 23}, {7, 14}, {0, 1}, {-10, 60}, {-14, 0}, {0, 1}}; Lo = Span[Nr][0]; Hi = Span[Nr][1]; RimSet Own; Own.End = StockEnds(C.Car); for (size_t E = 0; E < 2; E++) { const EndLimits& M = J.Can[E]; const Limit* const All[] = {&M.Size, &M.Width, &M.Concave, &M.Spacing, &M.Camber, &M.Stretch}; Of[E] = All[Nr]; V[E] = (L.Rims ? L.End[E] : Own.End[E]).*Dials[Nr].Of; } }
		const auto Shows = [&](double Q) -> std::string { switch (Nr) { case 0: return Whole(Q) + "\""; case 1: return Short(Q) + "\""; case 2: case 5: return Whole(Q * 100) + "%"; case 3: return Signed(Q) + " mm"; case 4: return Fixed(Q, 1) + "°"; default: return Q == 0 ? "Factory" : Signed(Q) + " mm"; } };
		const auto Where = [&](double Q) { return X + 1.8 * U + (W - 3.6 * U) * Clamp((Q - Lo) / (Hi - Lo), 0, 1); }; const double By = Y + 11.4 * U; S.Box(X + 1.8 * U, By, W - 3.6 * U, .3 * U, White.Faded(.16)); const double A = Where(std::min(Of[0]->Min, Of[1]->Min)), B = Where(std::max(Of[0]->Max, Of[1]->Max)); S.Box(A, By, std::max(.3 * U, B - A), .3 * U, White.Faded(.55));
		if (bRide) S.Text(Face::Strong, X + W / 2, Y + 8.6 * U, 3.8 * U, Shows(V[0]), Say, .5); else for (int E = 0; E < 2; E++) { const double Tx = E ? X + W - 1.6 * U : X + 1.6 * U; const bool bLit = !bHeld || !Ends || Ends == E + 1; S.Text(Face::Strong, Tx, Y + 8.9 * U, 3 * U, Shows(V[E]), Say.Faded(bLit ? 1 : .4), E); Caps(S, Tx, Y + 5.6 * U, 1.15 * U, E ? "Rear" : "Front", White.Faded(.5), E); }
		for (int E = 1; E >= 0; E--) if (!bRide || !E) S.Band({Where(V[E]), By + .15 * U}, 0, 360, 0, E ? .62 * U : .82 * U, E ? Orange : White);
		const char* Why = nullptr; for (int E = 0; E < 2 && !Why; E++) Why = V[E] >= Of[E]->Max - 1e-9 ? Of[E]->WhyMax : V[E] <= Of[E]->Min + 1e-9 ? Of[E]->WhyMin : nullptr; if (Why && On_ > .5) Lines(S, X + 1.6 * U, Y + 14.1 * U, 1.35 * U, W - 3.2 * U, Why, Ink{1, .62, .40, 1}); else if (On_ > .5) S.Text(Face::Plain, X + W / 2, Y + 14.9 * U, 1.5 * U, bHeld ? "A D turns it" : "Enter to turn", White.Faded(.6), .5);
		Frame(S, X, Y, W, H, Mix(.10, .24, On_) * U, bHeld ? Orange : Toward(White.Faded(.13), White, On_)); if (On_ > .02) S.Box(X, Y + H - .5 * U, W * On_, .5 * U, Orange);
		if (On_ > .5) for (int D = 0; D < 2; D++) { const double Ax = D ? X + W - .9 * U : X + .9 * U, Q = D ? .6 : -.6; S.Line({{Ax - Q * U, By - .85 * U}, {Ax, By + .15 * U}, {Ax - Q * U, By + 1.15 * U}}, .3 * U, White.Faded(.9)); }
	}


	void Menu::Card(Sheet& S, const Choices& C, int Nr, double X, double Foot, double On) const // On: 1 for the chosen one, less on its way there
	{
		const double U = S.High / 100; const Spot2 Z = CardSize(); const double Grow = 1 + .05 * On, W = Z.X * U * Grow, H = Z.Y * U * Grow, Y = Foot - H + .5 * U * On; X -= (W - Z.X * U) / 2; const double Dim = Mix(.62, 1, On); const Ink Say = White.Faded(Mix(.72, 1, On)), Line = Toward(White.Faded(.13), White, On);
		const Look& Has = C.Looks[size_t(C.Car)]; const Bench B = Bench(Row); const auto Glassy = [&] { const Ink T0 = Toward(Ink{.115, .125, .145, .92}, Ink{.20, .215, .245, .96}, On), T1 = Toward(Ink{.045, .05, .06, .96}, Ink{.06, .067, .08, .97}, On); S.Shade(X, Y, W, H, T0, T0, T1, T1); };
		const auto Edge = [&] { Frame(S, X, Y, W, H, Mix(.10, .24, On) * U, Line); if (On > .02) S.Box(X, Y + H - .5 * U, W * On, .5 * U, Orange); }; const Ink Lit{Dim, Dim, Dim, 1}, None_ = Dark.Faded(0), Low_ = Dark.Faded(.88); const auto Fit_ = [&](Face F, double Size, const std::string& T, double Most) { return std::min(Size, Size * Most / Sheet::Width(F, Size, T)); }; const double Down = .5 * U * On;
		if (At == Garage && B == Bench::Ready) // the seats of this very car in each set
		{
			const int N = int(TrimSets().size()); const Trim T = !Nr ? Trim() : Nr <= N ? Wearing(IdOn(C), size_t(Nr - 1)) : SetOn(IdOn(C), Has.Cabin) == -2 ? Has.Cabin : OwnTrim; const double Z0 = .5 - .5 / Mix(1, 1.07, On), Ar = W / H * (300. / 480), Cut = std::max(0., (1 - 1 / Ar) / 2); CabinPicture(S, IdOn(C), T, X, Y, W, H, Dim, {Z0, std::max(Z0, Cut)}, {1 - Z0, 1 - std::max(Z0, Cut)}); S.Shade(X, Y + H * .55, W, H * .45, None_, None_, Dark.Faded(.92), Dark.Faded(.92));
			const char* const Nm = !Nr ? "As it came" : Nr <= N ? TrimSets()[size_t(Nr - 1)].Name : "Your own"; S.Text(Face::Strong, X + 1.6 * U, Foot - 1.6 * U + Down, 2.9 * U, Nm, Say); const double Sq = 1.5 * U; int K = 0; if (Nr) for (const TrimPart P : {TrimPart::Stitch, TrimPart::Dash, TrimPart::Insert, TrimPart::Main}) if (const int V = T.Of[size_t(P)].Ink; V >= 0) { S.Box(X + W - 1.4 * U - Sq - K * Sq * 1.18, Foot - 3.2 * U + Down, Sq, Sq, White.Faded(.5), .3 * U); S.Box(X + W - 1.32 * U - Sq - K++ * Sq * 1.18, Foot - 3.12 * U + Down, Sq - .16 * U, Sq - .16 * U, Hex(uint32_t(V)), .25 * U); } Edge(); return;
		}
		if (const int P = TrimOf(B); At == Garage && P >= 0) // a piece of the material itself
		{
			Glassy(); const Covered Is = Has.Cabin.Of[size_t(P)]; const auto& All = HideInks(); const bool bOwn = Nr == int(All.size()) + 1, bMine = bOwn && Is.Ink >= 0 && std::find(All.begin(), All.end(), uint32_t(Is.Ink)) == All.end(); const int V = bMine ? Is.Ink : bOwn ? int(FromHsv(Has.Mixed[4])) : Nr ? int(All[size_t(Nr - 1)]) : 0, Hd = Is.Ink < 0 ? HidesFor(TrimPart(P))[0] : Is.Hide; const double M = .45 * U, Sw = W - M * 2, Sh = H - 4.6 * U;
			if (!Nr) { const double Cw = Sw / Sh * (300. / 480) / 2; S.Picture(PictureOf("Cabin_" + IdOn(C) + "_0"), X + M, Y + M, Sw, Sh, Lit, {.5 - Cw, 0}, {.5 + Cw, 1}); } else if (bPainted(IdOn(C), TrimPart(P))) HidePicture(S, 6, V, X + M, Y + M, Sw, Sh, Dim); else HidePicture(S, Hd, V, X + M, Y + M, Sw, Sh, Dim);
			const std::string Nm = !Nr ? "As it came" : bOwn ? "Your own" : HideInkName(V); S.Text(Face::Plain, X + W / 2, Foot - 1.5 * U + Down, Fit_(Face::Plain, 1.95 * U, Nm, W - 1.2 * U), Nm, Say, .5); Edge(); return;
		}
		if (At == Garage && (B == Bench::Rims || B == Bench::Metal || B == Bench::Tires || B == Bench::Stance)) // photographs of the parts themselves
		{
			std::string Name, Under, Photo; double Pw = 0, Py = 0; Glassy();
			if (B == Bench::Rims) { Name = Nr ? RimStyles()[size_t(Nr - 1)].Name : "As built"; Under = Nr ? RimStyles()[size_t(Nr - 1)].Group : "Factory"; Photo = Nr ? "Rim_" + RimStyles()[size_t(Nr - 1)].Id : "Own_" + CarCards()[size_t(C.Car)].Id; Pw = 14.6 * U * (1 + .16 * On); Py = Y + 8 * U * Grow - Pw / 2 - .6 * U * On; }
			else if (B == Bench::Metal) { const RimFinish& F = RimFinishes()[size_t(Nr ? Nr - 1 : Has.Rims ? RimStyles()[size_t(Has.Rims - 1)].Finish : 0)]; Name = Nr ? F.Name : "As made"; Photo = Nr || Has.Rims ? "Fin_" + F.Id : "Own_" + CarCards()[size_t(C.Car)].Id; Pw = W; Py = Y; }
			else if (B == Bench::Tires) { static const char* const Kind[] = {"Street", "Semi-slick", "Slick", "Drift", "Drag"}; const TireKind& K = TireKinds()[size_t(Nr)]; Name = K.Brand; Under = Kind[Nr]; Photo = "Tire_" + K.Id; Pw = 15.6 * U * (1 + .14 * On); Py = Y + 8.2 * U * Grow - Pw / 2 - .4 * U * On; }
			else { static const char* const Of[] = {"factory", "street", "track", "drift", "drag", "show"}; Name = Nr ? SetupNames[Nr - 1] : "Factory"; Photo = std::string("Stance_") + Of[Nr]; Pw = W; Py = Y; }
			if (B == Bench::Stance) { const double Bw = W * Mix(1.02, 1.08, On), Bh = Bw * 294 / 640; S.Picture(PictureOf(Photo), X + (W - Bw) / 2, Y + H * .74 - Bh * .80, Bw, Bh, Lit); } else S.Picture(PictureOf(Photo), X + (W - Pw) / 2, Py, Pw, Pw, Lit);
			if (B == Bench::Metal) { S.Shade(X, Y + H * .50, W, H * .32, None_, None_, Low_, Low_); S.Box(X, Y + H * .82, W, H * .18, Low_); }
			const double Size = Fit_(Face::Strong, B == Bench::Metal ? 1.9 * U : 2.4 * U, Name, W - 2.4 * U), Mid = B == Bench::Stance ? X + 1.7 * U : X + W / 2, Al = B == Bench::Stance ? 0 : .5; S.Text(Face::Strong, Mid, Foot - 1.6 * U + Down, B == Bench::Stance ? 3.2 * U : Size, Name, Say, Al); if (!Under.empty()) Caps(S, Mid, Foot - 4.4 * U + Down, 1.3 * U, Under, White.Faded(Mix(.45, .7, On)), Al); Edge(); return;
		}
		if (At == Garage && B == Bench::Body)
		{
			const auto L = KitsFor(C.Car); Glassy(); const std::string Name = Nr ? Kits()[size_t(L[size_t(Nr - 1)])].Name : "As built", Photo = Nr ? "Kit_" + Kits()[size_t(L[size_t(Nr - 1)])].Id : "Card_" + CarCards()[size_t(C.Car)].Id; const double Pw = W * Mix(1.20, 1.34, On) * (Nr ? .92 : 1), Ph = Pw * 414 / 900; S.Picture(PictureOf(Photo), X + W * .5 - Pw * .475, Y + H * .80 - Ph * .845, Pw, Ph, Lit); S.Shade(X, Y + H * .62, W, H * .16, None_, None_, Low_, Low_); S.Box(X, Y + H * .78, W, H * .22, Low_); Caps(S, X + 1.6 * U, Foot - 4.1 * U + Down, 1.35 * U, Nr ? "Body kit" : "Factory", White.Faded(Mix(.5, .7, On))); S.Text(Face::Strong, X + 1.6 * U, Foot - 1.35 * U + Down, 2.75 * U, Name, Say); Edge(); return;
		}
		if (At == Garage && B == Bench::Plate) // the plate itself, with what is on it
		{
			Glassy(); const PlateStyle& P = PlateStyles()[size_t(Nr)]; const double Pw = W * .84, Px = X + (W - Pw) / 2, Py = Y + H * .13;
			PlatePicture(S, Has, Nr, Px, Py, Pw, U, Dim);
			S.Text(Face::Strong, X + W / 2, Foot - 1.6 * U + Down, Fit_(Face::Strong, 2.4 * U, P.Name, W - 2.4 * U), P.Name, Say, .5); Edge(); return;
		}
		if (At == Garage && B == Bench::Parts) { Glassy(); Worded(S, C, Nr, X, Y, W, H, Foot + Down, On); Edge(); return; }
		if (At == Garage) // a ball in the paint itself; for glass, a pane
		{
			std::string Name; Ink Colour = White; int Fin = Has.Of[1]; bool bBuilt = false;
			if (B == Bench::Paint) { const Named P = PaintOf(C, C.Car, Nr); Name = P.Name; Colour = Hex(P.Color); if (Name == "Factory") Name += " " + std::to_string(Nr + 1); } else if (B == Bench::Finish) { Name = Finishes[Nr].Name; Fin = Nr; Colour = Worn(C, C.Car).Paint; } else if (B == Bench::Glass) { Name = Tints[Nr].Name; bBuilt = !Nr; Fin = 0; Colour = Toward(Hex(0xb9c9d2), Hex(0x06070a), std::max(0., TintOf[Nr])); }
			else if (B == Bench::Second || B == Bench::Inside) { const Named P = ToneOf(Has, B == Bench::Inside ? 4 : 1, std::max(0, Nr - 1)); bBuilt = !Nr; Name = Nr ? P.Name : "As built"; Fin = B == Bench::Inside ? 4 : std::max(0, Has.Of[6] - 1); Colour = Hex(P.Color); } else if (B == Bench::SecondFin) { bBuilt = !Nr; Name = Nr ? Finishes[Nr - 1].Name : "As built"; Fin = std::max(0, Nr - 1); Colour = Has.Of[5] ? Hex(ToneOf(Has, 1, Has.Of[5] - 1).Color) : Hex(0x3a3e43); }
			else if (B == Bench::Stripes) { Name = StripeNames[Nr]; Colour = Worn(C, C.Car).Paint; } else if (B == Bench::StripeInk) { const Named P = ToneOf(Has, 2, Nr); Name = P.Name; Colour = Hex(P.Color); Fin = 0; } else if (B == Bench::Glow) { bBuilt = !Nr; const Named P = GlowOf(Has, std::max(1, Nr)); Name = Nr ? P.Name : "Off"; Fin = 4; Colour = Hex(P.Color); } else if (B == Bench::Leds) { const int All = int(LedColors.size()); bBuilt = !Nr; Name = !Nr ? "Off" : Nr <= All ? LedColors[size_t(Nr - 1)].Name : "Your own"; Fin = 4; Colour = Hex(Nr && Nr <= All ? LedColors[size_t(Nr - 1)].Rgb : C.Cabins[size_t(C.Car)].Led); } else if (B == Bench::LedMode) { Name = LedModes[size_t(Nr)]; Fin = -1; Colour = Hex(C.Cabins[size_t(C.Car)].Led); } else if (B == Bench::Stars) { static const char* const Of[] = {"Off", "Steady", "Twinkle"}; Name = Of[Nr]; bBuilt = !Nr; Fin = -1; } else if (B == Bench::TailGlass) { Name = TailNames[Nr].Name; Fin = 0; Colour = Hex(TailNames[Nr].Color); } else { const Named& P = Calipers[Nr]; Name = P.Name; Colour = Hex(P.Color); bBuilt = !Nr; Fin = 0; }
			const double D = 9.6 * U * (1 + .10 * On); const Spot2 M{X + W / 2, Foot - 9.4 * U}; S.Band(M, 0, 360, D * .40, D * .56, Dark.Faded(.34), nullptr);
			{ const Ink None = Dark.Faded(0); S.Band(M, 0, 360, D * .56, D * .80, Dark.Faded(.34), &None); } // a soft shadow round it
			if (bBuilt) { S.Band(M, 0, 360, D * .46, D * .49, White.Faded(.45)); S.Text(Face::Strong, M.X, M.Y + 1 * U, 2.7 * U, B == Bench::Glow || B == Bench::Leds || B == Bench::Stars ? "Off" : "OEM", White.Faded(.8), .5); } else if (Fin < 0) { S.Band(M, 0, 360, 0, D * .48, Hex(0x0a0c12)); if (B == Bench::Stars) { uint32_t Luck = 77; for (int K = 0; K < 26; K++) { const auto Any = [&Luck] { Luck = Luck * 1664525u + 1013904223u; return double(Luck >> 12 & 1023) / 1023; }; const double An = Any() * 6.2832, Ra = std::sqrt(Any()) * D * .43, Big_ = Nr == 1 ? .5 : .15 + Any() * .85; S.Band({M.X + std::cos(An) * Ra, M.Y + std::sin(An) * Ra}, 0, 360, 0, (.06 + .16 * Big_) * U, White.Faded(Nr == 1 ? .9 : Big_)); } } else if (!Nr) S.Band(M, 0, 360, D * .30, D * .36, Colour); else if (Nr == 1) for (int K = 0; K < 4; K++) S.Band(M, 0, 360, D * (.12 + K * .09), D * (.17 + K * .09), Colour.Faded(1 - K * .25)); else if (Nr == 2) for (int K = 0; K < 12; K++) S.Band(M, K * 30., K * 30. + 24, D * .30, D * .36, Colour.Faded(.15 + .85 * K / 11)); else for (int K = 0; K < 5; K++) { static constexpr double Tall[] = {.14, .30, .44, .24, .34}; S.Box(M.X + (K - 2) * D * .13 - D * .04, M.Y + D * .22 - D * Tall[K], D * .08, D * Tall[K], Colour); } } else { const double R = D * .52; S.Picture(PictureOf("Orb_" + std::to_string(Fin)), M.X - R, M.Y - R, R * 2, R * 2, Colour); S.Picture(PictureOf("Shine_" + std::to_string(Fin)), M.X - R, M.Y - R, R * 2, R * 2, White); if (B == Bench::Glow || B == Bench::Leds) { const Ink None = Colour.Faded(0); S.Band(M, 0, 360, D * .50, D * .70, Colour.Faded(.55), &None); } if (B == Bench::Stripes && Nr) { const Ink In_ = Worn(C, C.Car).Stripe; const auto Bar = [&](double A, double Wide) { const double T = std::sqrt(std::max(0., .25 - A * A / (D * D))) * D * .93; S.Line({{M.X + A, M.Y - T}, {M.X + A, M.Y + T}}, Wide, In_.Faded(.94)); }; if (Nr == 1) { Bar(-D * .10, D * .12); Bar(D * .10, D * .12); } else if (Nr == 2) Bar(0, D * .3); else { S.Line({{M.X - D * .44, M.Y + D * .16}, {M.X + D * .44, M.Y + D * .16}}, D * .09, In_.Faded(.94)); S.Line({{M.X - D * .40, M.Y + D * .25}, {M.X + D * .40, M.Y + D * .25}}, D * .025, In_.Faded(.94)); } } }
			if (On > .02) S.Band(M, 90 - 180 * On, 90 + 180 * On, D * .60, D * .60 + .26 * U, White);
			S.Text(Face::Plain, M.X, Foot - .9 * U, 1.95 * U, Name, Say, .5); return;
		}
		if (At == Drive) // a photograph, edge to edge
		{
			const std::string& Name = (Row ? Moods : Places)[size_t(Nr)]; const Ink L{Dim, Dim, Dim, 1}; const double Cut = .5 - .5 * (W / H) / (640. / 300); S.Picture(PictureOf("Scene_" + (Name == "World" ? "Highway" : Name)), X, Y, W, H, L, {std::max(0., Cut), 0}, {1 - std::max(0., Cut), 1}); const Ink None = Dark.Faded(0), Low = Dark.Faded(.86); S.Shade(X, Y + H * .45, W, H * .55, None, None, Low, Low); S.Text(Face::Strong, X + 2 * U, Foot - 1.9 * U + .5 * U * On, 3.4 * U, Name == "Racepark" ? "Race Park" : Name == "World" ? "Open World" : Name, Say);
		}
		else
		{
			const CarCard& Car = CarCards()[size_t(Nr)]; const auto [Maker, Model] = Split(Car.Name); const Ink T0 = Toward(Ink{.115, .125, .145, .90}, Ink{.20, .215, .245, .92}, On), T1 = Toward(Ink{.045, .05, .06, .96}, Ink{.06, .067, .08, .96}, On); S.Shade(X, Y, W, H, T0, T0, T1, T1);
			const double Pw = W * Mix(1.20, 1.34, On), Ph = Pw * 414 / 900, Px = X + W * .5 - Pw * .475, Py = Y + H * .735 - Ph * .845; const bool bShut = IsShut(Nr); const double Seen_ = bShut ? .34 : Dim; S.Picture(PictureOf("Card_" + Car.Id), Px, Py, Pw, Ph, Ink{Seen_, Seen_, Seen_, 1}); const Ink None = T1.Faded(0); S.Shade(X, Y + H * .62, W, H * .16, None, None, T1, T1); S.Box(X, Y + H * .78, W, H * .22, T1);
			Caps(S, X + 1.6 * U, Foot - 4.1 * U + .5 * U * On, 1.35 * U, Maker, White.Faded(Mix(.5, .7, On))); const double Room = W - 12.5 * U, Size = std::min(2.75 * U, 2.75 * U * Room / Sheet::Width(Face::Strong, 2.75 * U, Model)); S.Text(Face::Strong, X + 1.6 * U, Foot - 1.35 * U + .5 * U * On, Size, Model, Say); if (!bShut) Badge(S, RatedNow(C, Nr), X + W - 1.4 * U, Foot - 3.6 * U + .5 * U * On, 2.3 * U, 1); else { const double Mx = X + W * .5, My = Y + H * .36, Q = 1.5 * U; S.Band({Mx, My - .55 * Q}, 0, 180, .62 * Q, .88 * Q, White.Faded(.92)); S.Box(Mx - .88 * Q, My - .55 * Q, .26 * Q, .6 * Q, White.Faded(.92)); S.Box(Mx + .62 * Q, My - .55 * Q, .26 * Q, .6 * Q, White.Faded(.92)); S.Box(Mx - 1.15 * Q, My, 2.3 * Q, 1.7 * Q, White.Faded(.92), .22 * Q); S.Box(Mx - .13 * Q, My + .55 * Q, .26 * Q, .6 * Q, Dark, .12 * Q); Caps(S, Mx, My + 3.1 * Q, 1.3 * U, "Casino prize", White.Faded(.8), .5); } // a padlock
		}
		Frame(S, X, Y, W, H, Mix(.10, .24, On) * U, Line); if (On > .02) S.Box(X, Y + H - .5 * U, W * On, .5 * U, Orange);
	}

	// The garage's first page: a tile for each shop, and on it what the car wears now.
	void Menu::Tiled(Sheet& S, const Choices& C, ShopTile Of, double X, double Foot, double On_) const
	{
		const double U = S.High / 100, Grow = 1 + .05 * On_, W = 22 * U * Grow, H = 20 * U * Grow, Y = Foot - H + .5 * U * On_, Dim = Mix(.66, 1, On_), Down = .5 * U * On_, Cx = X + 11 * U; X -= (W - 22 * U) / 2; const Look& L = C.Looks[size_t(C.Car)]; const Dress D = Worn(C, C.Car); const Ink Lit{float(Dim), float(Dim), float(Dim), 1}, None = Dark.Faded(0), Low = Dark.Faded(.92), T0 = Toward(Ink{.115, .125, .145, .92}, Ink{.20, .215, .245, .96}, On_), T1 = Toward(Ink{.045, .05, .06, .96}, Ink{.06, .067, .08, .97}, On_); std::string Is; S.Shade(X, Y, W, H, T0, T0, T1, T1);
		const auto Ball = [&](double Mx, double My, double R, int Fin, Ink Col) { S.Band({Mx, My}, 0, 360, R * .76, R * 1.35, Dark.Faded(.34), &None); Col.R *= float(Dim); Col.G *= float(Dim); Col.B *= float(Dim); S.Picture(PictureOf("Orb_" + std::to_string(Fin)), Mx - R, My - R, R * 2, R * 2, Col); S.Picture(PictureOf("Shine_" + std::to_string(Fin)), Mx - R, My - R, R * 2, R * 2, Lit); }; const double Cy = Y + H * .40, Z = Mix(1, 1.08, On_);
		switch (Of)
		{
		case ShopTile::Paint: { Ball(Cx, Cy, 6.2 * U * Z, L.Of[1], D.Paint); const Named P = PaintOf(C, C.Car, L.Of[0]); Is = std::string(P.Name) + ", " + Finishes[L.Of[1]].Name; break; }
		case ShopTile::Body: { const int K = WithOf(C, C.Car).Kit; const double Pw = W * 1.12 * Z, Ph = Pw * 414 / 900; S.Picture(PictureOf(K >= 0 ? "Kit_" + Kits()[size_t(K)].Id : "Card_" + IdOn(C)), Cx - Pw * .475, Cy + 3.4 * U - Ph * .6, Pw, Ph, Lit); Is = K >= 0 ? Kits()[size_t(K)].Name : "As built"; break; }
		case ShopTile::Wheels: { const double Pw = 14.5 * U * Z; S.Picture(PictureOf(L.Rims ? "Rim_" + RimStyles()[size_t(L.Rims - 1)].Id : "Own_" + IdOn(C)), Cx - Pw / 2, Cy - Pw / 2, Pw, Pw, Lit); Is = L.Rims ? RimStyles()[size_t(L.Rims - 1)].Name : "As built"; break; }
		case ShopTile::Stance: { static const char* const Nm[] = {"factory", "street", "track", "drift", "drag", "show"}; const double Pw = W * Z, Ph = Pw * 294 / 640; S.Picture(PictureOf(std::string("Stance_") + Nm[L.Setup + 1]), Cx - Pw / 2, Cy - Ph * .45, Pw, Ph, Lit); Is = L.Setup >= 0 ? SetupNames[L.Setup] : L.Rims ? "Your own" : "Factory"; break; }
		case ShopTile::Lights: { const auto Smoked = [](const Ink& A, double K) { return Toward(A, Hex(0x07080a), K * .92); }; if (D.bGlow) { const Ink Off = D.Glow.Faded(0); S.Band({Cx, Cy + 2 * U}, 0, 360, 0, 9.5 * U, D.Glow.Faded(.5 * Dim), &Off); } Ball(Cx - 4.5 * U, Cy, 4.6 * U * Z, 0, Smoked(Hex(0xe4ecf2), D.HeadSmoke)); Ball(Cx + 4.5 * U, Cy, 4.6 * U * Z, 0, Smoked(Hex(TailNames[L.Of[13]].Color), D.TailSmoke)); Is = D.bGlow ? std::string("Underglow, ") + GlowOf(L, L.Of[9]).Name : D.HeadSmoke + D.TailSmoke > 0 ? "Smoked" : Tints[L.Of[4]].Name; break; }
		case ShopTile::Cabin: if (HasTrim(IdOn(C))) { const double Cut = .5 - .5 * (W / H) * (300. / 480), Q = (1 - 1 / Z) / 2; CabinPicture(S, IdOn(C), L.Cabin, X, Y, W, H, Dim, {std::max(0., Cut) + Q, Q}, {1 - std::max(0., Cut) - Q, 1 - Q}); const int K = SetOn(IdOn(C), L.Cabin); Is = K == -1 ? "As it came" : K < 0 ? "Your own" : TrimSets()[size_t(K)].Name; } else { Ball(Cx, Cy, 6.2 * U * Z, 4, D.bInside ? D.Inside : Hex(0x1b1c1f)); Is = D.bInside ? "Accents" : "As it came"; } break;
		default: PlatePicture(S, L, L.Plate, Cx - 8.4 * U * Z, Cy - 4.2 * U * Z, 16.8 * U * Z, U, Dim); Is = PlateStyles()[size_t(L.Plate)].Name; break;
		}
		S.Shade(X, Y + H * .56, W, H * .22, None, None, Low, Low); S.Box(X, Y + H * .78, W, H * .22, Low); const auto Fits = [&](Face F, double Size, const std::string& T) { return std::min(Size, Size * (W - 3 * U) / Sheet::Width(F, Size, T)); }; Caps(S, X + 1.5 * U, Foot - 4.5 * U + Down, std::min(1.3 * U, 1.3 * U * (W - 3 * U) / std::max(1., Sheet::Width(Face::Plain, 1.3 * U, Upper(Is), 1, .09))), Is, White.Faded(Mix(.5, .75, On_))); S.Text(Face::Strong, X + 1.5 * U, Foot - 1.5 * U + Down, Fits(Face::Strong, 3 * U, ShopNames[int(Of)]), ShopNames[int(Of)], White.Faded(Mix(.78, 1, On_)));
		Frame(S, X, Y, W, H, Mix(.10, .24, On_) * U, Toward(White.Faded(.13), White, On_)); if (On_ > .02) S.Box(X, Y + H - .5 * U, W * On_, .5 * U, Orange);
	}

	void Menu::Facts(Sheet& S, const Choices& C, double Dt)
	{
		const Rated& Car = RatedNow(C, C.Car); const double U = S.High / 100, W = 30 * U, R = S.Wide - 6 * U, X = R - W; const bool bMiles = C.Measure == Units::Miles; const double Come = Ease(Since / .45); const Ink None = Dark.Faded(0), Side_ = Dark.Faded(.80 * Come); S.Shade(X - 26 * U, 0, 26 * U, 70 * U, None, Side_, None, None); S.Shade(X, 0, S.Wide - X, 70 * U, Side_, Side_, None, None);
		char T[16]; std::snprintf(T, sizeof T, "%.2f", Car.Sixty); struct Fact { const char* Name; std::string Value; const char* Unit; }; const Fact F[4] = {{"Power", Whole(Car.Power), "hp"}, {bMiles ? "0–60 mph" : "0–97 km/h", T, "s"}, {"Top speed", Whole(Car.Top * (bMiles ? 2.23694 : 3.6)), bMiles ? "mph" : "km/h"}, {"Weight", Whole(Car.Weight * (bMiles ? 2.20462 : 1)), bMiles ? "lb" : "kg"}};
		double Y = 17 * U; for (int K = 0; K < 4; K++) { const double Fx = X + (K % 2) * W * .54, Fy = Y + (K / 2) * 9.4 * U; Caps(S, Fx, Fy, 1.4 * U, F[K].Name, White.Faded(.6)); const double Vw = S.Text(Face::Strong, Fx, Fy + 5 * U, 5.2 * U, F[K].Value, White); S.Text(Face::Plain, Fx + Vw + .7 * U, Fy + 5 * U, 2 * U, F[K].Unit, White.Faded(.7)); }
		Y += 18.6 * U; S.Box(X, Y, W, .1 * U, White.Faded(.22)); static const char* const Names[] = {"Speed", "Acceleration", "Launch", "Handling", "Braking"};
		for (size_t K = 0; K < 5; K++) { Bars[K] += (Car.Bars[K] - Bars[K]) * (1 - std::exp(-Dt * 7)); const double By = Y + (3.6 + double(K) * 4.3) * U; S.Text(Face::Plain, X, By, 1.9 * U, Names[K], White.Faded(.85)); char V[8]; std::snprintf(V, sizeof V, "%.1f", Bars[K] * 10); S.Text(Face::Strong, R, By, 2.2 * U, V, White, 1); S.Box(X, By + 1 * U, W, .22 * U, White.Faded(.20)); if (Bars[K] > .004) S.Shade(X, By + .92 * U, W * Bars[K], .38 * U, White.Faded(.75), White, White.Faded(.75), White); }
	}

	void Menu::Options(Sheet& S, const Choices& C)
	{
		const double U = S.High / 100, X = 6 * U, W = 74 * U; const Ink None = Dark.Faded(0), Low = Dark.Faded(.82); S.Shade(0, 0, 86 * U, S.High, Low, Low, Low, Low); S.Shade(86 * U, 0, 34 * U, S.High, Low, None, Low, None); const bool bDesk = At == Desk, bKeys = At == Binding; const auto Fits = [&](const std::string& T, double Size, double Room) { return Size * std::min(1.0, Room / std::max(1.0, Sheet::Width(Face::Plain, Size, T))); };
		if (bDesk) { S.Box(X, 17.4 * U, .9 * U, .9 * U, bWheel ? Ink{.35, .85, .45, 1} : Orange, .45 * U); S.Text(Face::Plain, X + 2 * U, 18.5 * U, Fits(WheelSays, 2 * U, W - 2 * U), WheelSays, White.Faded(.85)); }
		if (bDesk && !WheelAsks.empty()) { S.Text(Face::Strong, X, 44 * U, 4.4 * U * std::min(1.0, 72 * U / std::max(1.0, Sheet::Width(Face::Strong, 4.4 * U, WheelAsks))), WheelAsks, White); S.Text(Face::Plain, X, 50 * U, 2.2 * U, "Not on your wheel? Press Enter to go on without it.", White.Faded(.7)); return; }
		// Seven rows fit; a longer list moves along under the one that is chosen.
		const int Many = Rows(), Fit = 7, First = std::max(0, std::min(Row - 3, Many - Fit)); for (int I = First; I < std::min(Many, First + Fit); I++)
		{
			const bool bOn = I == Row, bDoes = bDesk && I < 2; const double Y = (24 + (I - First) * 8.6) * U, Come = Ease((Since - (I - First) * .03) / .32), Px = X - (1 - Come) * 4 * U; std::string V; const char* Name = "";
			if (bDesk) { Name = I == 0 ? "Set up pedals and buttons" : I == 1 ? "Check which way it pushes" : WheelRows()[size_t(I - 2)].Name; V = bDoes ? "Start" : RowText(*Wheel, size_t(I - 2)); }
			else if (bKeys) { if (!I) Pads_ = PadSays.empty() ? "Layout" : "Layout, " + PadSays; Name = I ? InfoOf(Job(I - 1)).Name : Pads_.c_str(); V = I ? "" : Binds::PresetName(C.Hands.Preset); } else { Name = Settings_()[size_t(I)].Name; V = Settings_()[size_t(I)].Say(C); }
			S.Fade *= Come; if (bOn) { S.Shade(Px, Y, W, 8.6 * U, White.Faded(.16), White.Faded(.03), White.Faded(.16), White.Faded(.03)); S.Box(Px, Y, .45 * U, 8.6 * U, Orange); } S.Box(Px, Y + 8.55 * U, W, .1 * U, White.Faded(.16)); S.Text(Face::Plain, Px + 2.6 * U, Y + 5.35 * U, 2.9 * U, Name, White.Faded(bOn ? 1 : .72)); const double Mid = Px + W - 14 * U; const auto Share = bDesk || bKeys ? nullptr : Settings_()[size_t(I)].Share; S.Text(Face::Strong, Mid, Y + (Share ? 4.1 : 5.35) * U, (Share ? 2.5 : 2.9) * U, V, White.Faded(bOn ? 1 : .85), .5);
			if (bKeys && I) // a key and a controller button, each on a plate of its own; the one that waits for a press glows
			{
				for (int K = 0; K < 2; K++) { const double Wk = 19.5 * U, Kx = Px + W - (2 - K) * (Wk + 1 * U); const bool bAt = bOn && Column == K; S.Box(Kx, Y + 1.3 * U, Wk, 6 * U, bAt && bListens ? Orange : White.Faded(bAt ? .22 : .07), .8 * U); const std::string Says_ = bAt && bListens ? "Press a key" : C.Hands.Says(Job(I - 1), K > 0); S.Text(Face::Plain, Kx + Wk / 2, Y + 5.2 * U, Fits(Says_, 2.3 * U, Wk - 1.6 * U), Says_, bAt && bListens ? Dark : White.Faded(bOn ? 1 : .8), .5); Targets.push_back({Kx, Y, Kx + Wk, Y + 8.6 * U, At, I, K + 1}); } S.Fade /= std::max(Come, 1e-6); continue;
			}
			const Ink A = White.Faded(bOn ? .95 : .3); const double L = Mid - 11.5 * U, R = Mid + 11.5 * U, My = Y + 4.35 * U; if (!bDoes) { S.Line({{L + .8 * U, My - 1.05 * U}, {L - .3 * U, My}, {L + .8 * U, My + 1.05 * U}}, .34 * U, A); S.Line({{R - .8 * U, My - 1.05 * U}, {R + .3 * U, My}, {R - .8 * U, My + 1.05 * U}}, .34 * U, A); } S.Fade /= std::max(Come, 1e-6);
			if (Share) { const double Bx = Mid - 8.5 * U, Bw = 17 * U, By = Y + 6 * U, Is = Clamp(Share(C), 0, 1); S.Fade *= Come; S.Box(Bx, By, Bw, .45 * U, White.Faded(bOn ? .3 : .18), .22 * U); if (Is > 0) S.Box(Bx, By, std::max(.45 * U, Bw * Is), .45 * U, bOn ? Orange : White.Faded(.6), .22 * U); S.Box(Bx + Bw * Is - .75 * U, By - .52 * U, 1.5 * U, 1.5 * U, White.Faded(bOn ? 1 : .75), .75 * U); S.Fade /= std::max(Come, 1e-6); Targets.push_back({Px, Y, Px + W, Y + 8.6 * U, At, I, 0}); Targets.push_back({L - 2 * U, Y, Bx - 1 * U, Y + 8.6 * U, At, I, -1}); Targets.push_back({Bx + Bw + 1 * U, Y, R + 2 * U, Y + 8.6 * U, At, I, 1}); Targets.push_back({Bx - 1 * U, Y, Bx + Bw + 1 * U, Y + 8.6 * U, At, I, 9}); continue; }
			Targets.push_back({Px, Y, Px + W, Y + 8.6 * U, At, I, 0}); if (!bDoes) { Targets.push_back({L - 2 * U, Y, Mid - 1 * U, Y + 8.6 * U, At, I, -1}); Targets.push_back({Mid + 1 * U, Y, R + 2 * U, Y + 8.6 * U, At, I, 1}); }
		}
		if (!bDesk) { const std::string Help = bKeys ? Row == 0 ? "The usual keys, or those of Forza Horizon" : "Enter, then the new key or button. It is taken off whatever had it" : Settings_()[size_t(Row)].Help; if (!Help.empty()) S.Text(Face::Plain, X, 88.6 * U, Fits(Help, 2.1 * U, W + 8 * U), Help, White.Faded(.75)); }
		if (Many > Fit) { const double H = 60.2 * U; S.Box(X + W + 1.2 * U, 24 * U, .3 * U, H, White.Faded(.14)); S.Box(X + W + 1.2 * U, 24 * U + H * First / Many, .3 * U, H * Fit / Many, White.Faded(.6)); }
		if (bDesk) { const std::string Help = Row == 0 ? "Asks for one pedal and button after the other. Do this first, and again after changing your rig" : Row == 1 ? "A few faint pulses while you drive off. Only needed if the wheel ever pulls away from the middle" : WheelRows()[size_t(Row - 2)].Help; S.Text(Face::Plain, X, 88.6 * U, Fits(Help, 2.1 * U, W + 8 * U), Help, White.Faded(.75)); }
	}

	// ---- the player's own person
	const std::vector<PersonRow>& PersonRows(bool bGirl)
	{
		static const std::vector<uint32_t> HairInks = {0x191715, 0x2f241d, 0x46372b, 0x65513f, 0x816c56, 0xaa9376, 0x7c492f, 0x7a7876, 0xcbc8c2, 0x2c55a2, 0xbf4d8b}, Cloth = {0x111214, 0xe9e9e6, 0x6e7276, 0x1d2b46, 0x7a1418, 0x2f4a33, 0xb98b4a, 0xd9581e, 0x4b2f6b, 0x2d7fb8}, Trousers = {0x15171a, 0x22314d, 0x4d6a8c, 0x6d6a62, 0x8a7a58, 0x37422f, 0xd8d6cf}, Leather = {0x101112, 0xf0f0ee, 0x6b4224, 0x7f8388, 0xa3171c, 0x1f3f7d};
		static const std::vector<std::string> HairNames = {"Black", "Dark brown", "Brown", "Light brown", "Dark blond", "Blond", "Red", "Gray", "White", "Blue", "Pink"}, ClothNames = {"Black", "White", "Gray", "Navy", "Dark red", "Green", "Tan", "Orange", "Purple", "Blue"}, TrouserNames = {"Black", "Dark denim", "Light denim", "Gray", "Khaki", "Olive", "Cream"}, LeatherNames = {"Black", "White", "Brown", "Gray", "Red", "Blue"}, Faces = {"1", "2", "3", "4", "5", "6"}, Talls = {"Very short", "Short", "Rather short", "A little short", "Average", "A little tall", "Rather tall", "Tall", "Very tall"};
		// as "wardrobe" in tools/unreal/humans.json, in the same order
		static const std::vector<std::string> GuyWears = {"T-shirt and jeans", "Hoodie", "Techwear", "Long sleeves", "Sweater", "Hoodie and cargos", "Cargos and boots", "T-shirt and shorts"}, GirlWears = {"T-shirt and jeans", "Hoodie and leggings", "Techwear", "Long sleeves", "Sweater", "Crop top and cargos", "Jeans and boots", "T-shirt and shorts"};
		static const auto Make = [](bool bG) { return std::vector<PersonRow>{{"Face", Faces, {}}, {"Hair", bG ? std::vector<std::string>{"Long", "Ponytail", "Bob", "Bun", "Curly", "Braids", "Short", "Buzz cut"} : std::vector<std::string>{"Short", "Side part", "Messy", "Curly", "Buzz cut", "Long", "Bun", "Bald"}, {}}, {"Hair color", HairNames, HairInks}, bG ? PersonRow{"Make-up", {"None", "Natural", "Evening", "Bold"}, {}} : PersonRow{"Beard", {"Clean shaven", "Stubble", "Short beard", "Full beard", "Mustache", "Goatee"}, {}}, {"Clothes", bG ? GirlWears : GuyWears, {}}, {"Top", ClothNames, Cloth}, {"Pants", TrouserNames, Trousers}, {"Shoes", LeatherNames, Leather}, {"Height", Talls, {}}}; };
		static const std::vector<PersonRow> Guy = Make(false), Girl = Make(true); return bGirl ? Girl : Guy;
	}
	double TallOf(const Character& P) { return 1 + (P.Of[Character::Tall] - 4) * .0125; } // from 5 to 5 in a hundred: more would make the head look wrong
	Self::Self() { Each[0].Of = {0, 0, 1, 1, 1, 0, 1, 1, 4}; Each[1].Of = {0, 0, 2, 1, 0, 1, 1, 1, 4}; }
	void Self::Anybody(uint32_t Luck)
	{
		const auto Roll = [&Luck](int N) { Luck = Luck * 1664525u + 1013904223u; return int((uint64_t(Luck) * uint64_t(N)) >> 32); }; Roll(2); bGirl = Roll(2) > 0;
		for (int G = 0; G < 2; G++) { const auto& Rows = PersonRows(G > 0); for (size_t K = 0; K < Rows.size(); K++) Each[size_t(G)].Of[K] = K == Character::HairInk ? Roll(7) /* the ones that grow, none of them gray */ : K == Character::Tall ? 2 + Roll(5) : Roll(int(Rows[K].Says.size())); }
	}
	Menu::Asks Menu::Mirror(int By, Choices& C)
	{
		if (Row == 0) { C.Me.bGirl = !C.Me.bGirl; return Asks::Person; } const int K = Row - 1, N = int(PersonRows(C.Me.bGirl)[size_t(K)].Says.size()); int& V = C.Me.Is().Of[size_t(K)]; V = K == Character::Tall ? std::clamp(V + By, 0, N - 1) : (V + By + N) % N; return Asks::Person;
	}
	void Menu::Portrait(Sheet& S, const Choices& C)
	{
		const double U = S.High / 100, X = 6 * U, W = 66 * U, H = 6.9 * U; const Ink None = Dark.Faded(0), Low = Dark.Faded(.80); S.Shade(0, 0, 76 * U, S.High, Low, Low, Low, Low); S.Shade(76 * U, 0, 30 * U, S.High, Low, None, Low, None); double Y = 15.2 * U;
		for (int G = 0; G < 2; G++) { const bool bIs = C.Me.bGirl == (G == 1), bOn = Row == 0; const double Bw = W / 2 - .6 * U, Bx = X + G * (Bw + 1.2 * U); S.Box(Bx, Y, Bw, 8.4 * U, bIs ? White.Faded(.94) : White.Faded(.10), .5 * U); if (bOn && bIs) S.Box(Bx, Y + 8.1 * U, Bw, .5 * U, Orange); S.Text(Face::Strong, Bx + Bw / 2, Y + 5.7 * U, 4 * U, G ? "Girl" : "Guy", bIs ? Dark : White.Faded(.8), .5); Targets.push_back({Bx, Y, Bx + Bw, Y + 8.4 * U, At, 0, bIs ? 0 : 1}); }
		Y += 10.4 * U; const auto& L = PersonRows(C.Me.bGirl); for (int I = 0; I < int(L.size()); I++) if (!Gone(I + 1, C))
		{
			const bool bOn = Row == I + 1; const PersonRow& R = L[size_t(I)]; const int V = C.Me.Is().Of[size_t(I)]; const double Come = Ease((Since - I * .025) / .3), Px = X - (1 - Come) * 4 * U, Ty = Y + H * .5 + .95 * U, Mid = Px + W - 15 * U, My = Y + H / 2; S.Fade *= Come; if (bOn) { S.Shade(Px, Y, W, H, White.Faded(.16), White.Faded(.03), White.Faded(.16), White.Faded(.03)); S.Box(Px, Y, .45 * U, H, Orange); } S.Box(Px, Y + H - .05 * U, W, .1 * U, White.Faded(.16)); S.Text(Face::Plain, Px + 2.6 * U, Ty, 2.6 * U, R.Name, White.Faded(bOn ? 1 : .74));
			const std::string Says = I == Character::Face ? R.Says[size_t(V)] + " of " + std::to_string(R.Says.size()) : R.Says[size_t(V)]; double Tx = Mid; if (!R.Inks.empty()) { const double Tw = Sheet::Width(Face::Strong, 2.4 * U, Says), D = 2.5 * U; Tx = Mid + (D + .9 * U) / 2; S.Box(Tx - Tw / 2 - D - .9 * U - .15 * U, My - D / 2 - .15 * U, D + .3 * U, D + .3 * U, White.Faded(.55), D / 2 + .15 * U); S.Box(Tx - Tw / 2 - D - .9 * U, My - D / 2, D, D, Hex(R.Inks[size_t(V)]), D / 2); } S.Text(Face::Strong, Tx, Ty - .1 * U, 2.4 * U, Says, White.Faded(bOn ? 1 : .85), .5);
			const Ink A = White.Faded(bOn ? .95 : .3); const double Lx = Mid - 13 * U, Rx = Mid + 13 * U; S.Line({{Lx + .8 * U, My - 1.05 * U}, {Lx - .3 * U, My}, {Lx + .8 * U, My + 1.05 * U}}, .34 * U, A); S.Line({{Rx - .8 * U, My - 1.05 * U}, {Rx + .3 * U, My}, {Rx - .8 * U, My + 1.05 * U}}, .34 * U, A); S.Fade /= std::max(Come, 1e-6); Targets.push_back({Px, Y, Px + W, Y + H, At, I + 1, 1}); Targets.push_back({Px + W - 30 * U, Y, Mid, Y + H, At, I + 1, -1}); Y += H;
		}
	}

	// ---- playing together
	std::vector<Menu::RoomRow> Menu::RoomRows() const
	{
		if (!Lobby.bOpen) return {{RoomJob::Open}, {RoomJob::Join}, {RoomJob::Talk}, {RoomJob::Channel}, {RoomJob::Nearby}, {RoomJob::Tags}}; std::vector<RoomRow> Out; for (const auto& F : Lobby.Friends) Out.push_back({RoomJob::Friend, F.Nr}); if (Lobby.bInvites) Out.push_back({RoomJob::Invite}); Out.push_back({RoomJob::Race}); Out.push_back({RoomJob::Talk}); Out.push_back({RoomJob::Channel}); Out.push_back({RoomJob::Nearby}); Out.push_back({RoomJob::Bumps}); Out.push_back({RoomJob::Tags}); Out.push_back({RoomJob::Leave}); return Out;
	}
	Menu::Asks Menu::Type(char K, Choices& C)
	{
		if (At == House || At == Trade) { Mine.Type(K, C.Houses); return Asks::Nothing; }
		if (K >= 'a' && K <= 'z') K = char(K - 32); if (bPlate()) { Look& L = C.Looks[size_t(C.Car)]; const std::string Had = L.Says; if (K == 8) { if (!L.Says.empty()) L.Says.pop_back(); } else L.Says = CleanPlate(L.Says + K); if (L.Plate == int(PlateStyles().size()) - 1) { L.Plate = 0; return Asks::Look; } return L.Says == Had ? Asks::Nothing : Asks::Look; } // whoever types wants to see it
		if (K == 8) { if (!Typed.empty()) Typed.pop_back(); } else if (((K >= 'A' && K <= 'Z' && K != 'I' && K != 'O') || (K >= '2' && K <= '9')) && Typed.size() < 6) Typed += K; return Asks::Nothing;
	}
	Menu::Asks Menu::InRoom(int By, bool bEnter, Choices& C)
	{
		const auto L = RoomRows(); Row = std::clamp(Row, 0, int(L.size()) - 1); const RoomRow R = L[size_t(Row)]; switch (R.What)
		{
		case RoomJob::Open: return bEnter ? Asks::Room : Asks::Nothing; case RoomJob::Join: return bEnter && Typed.size() == 6 ? Asks::Join : Asks::Nothing; case RoomJob::Invite: return bEnter ? Asks::Invite : Asks::Nothing; case RoomJob::Leave: if (bEnter) Row = 0; return bEnter ? Asks::Leave : Asks::Nothing;
		case RoomJob::Friend: if (bEnter) { Chosen_ = R.Nr; bOpen = false; } return bEnter ? Asks::Visit : Asks::Nothing;
		case RoomJob::Talk: C.Talk = (C.Talk + By + 3) % 3; return Asks::Setting; case RoomJob::Channel: C.Channel = (C.Channel + By + 5) % 5; return Asks::Setting; case RoomJob::Nearby: C.Nearby = (C.Nearby + By + 3) % 3; return Asks::Setting; case RoomJob::Tags: C.bTags = !C.bTags; return Asks::Setting; case RoomJob::Race: C.Race = (C.Race + By + int(RaceKinds.size())) % int(RaceKinds.size()); return Asks::Setting; case RoomJob::Bumps: if (!Lobby.bHost) return Asks::Nothing; C.bBumps = !C.bBumps; return Asks::Setting;
		}
		return Asks::Nothing;
	}
	void Menu::Party_(Sheet& S, const Choices& C)
	{
		const double U = S.High / 100, X = 6 * U, W = 74 * U; const Ink None = Dark.Faded(0), Low = Dark.Faded(.82); S.Shade(0, 0, 86 * U, S.High, Low, Low, Low, Low); S.Shade(86 * U, 0, 34 * U, S.High, Low, None, Low, None); const auto Rows_ = RoomRows(); Row = std::clamp(Row, 0, int(Rows_.size()) - 1);
		const auto Letters = [&](double At_, double Y, double Size, const std::string& T, bool bEmpty) { for (int I = 0; I < 6; I++) { const double Cw = Size * .82, Cx = At_ + I * (Cw + .5 * U) + (I > 2 ? .9 * U : 0); S.Box(Cx, Y, Cw, Size * 1.22, White.Faded(I < int(T.size()) ? .14 : .07), .4 * U); if (I < int(T.size())) S.Text(Face::Strong, Cx + Cw / 2, Y + Size * .93, Size * .82, T.substr(size_t(I), 1), White, .5); else if (bEmpty && I == int(T.size())) S.Box(Cx + Cw * .2, Y + Size * 1.02, Cw * .6, .3 * U, Orange); } }; // the code as six tiles, three and three
		double Y = 15.5 * U; if (Lobby.bOpen) { Caps(S, X, Y + 1.2 * U, 1.5 * U, "Room code", White.Faded(.6)); Letters(X, Y + 2.8 * U, 5.4 * U, Lobby.Code, false); S.Text(Face::Plain, X + 37 * U, Y + 5 * U, 1.95 * U, std::to_string(Lobby.Friends.size() + 1) + " of " + std::to_string(MostPlayers) + " here", White); S.Text(Face::Plain, X + 37 * U, Y + 8 * U, 1.8 * U, Lobby.bHost ? "You are the host" : "The host chooses the map", White.Faded(.7)); Y += 11.8 * U; }
		else { S.Text(Face::Strong, X, Y + 4.6 * U, 4.4 * U, "Drive together", White); S.Text(Face::Plain, X, Y + 8.2 * U, 2.05 * U, "Up to ten of you on the same road, in the same traffic, with the same police.", White.Faded(.75)); Y += 12 * U; }
		if (!Lobby.Says.empty()) S.Text(Face::Plain, X, 88.6 * U, 2.1 * U * std::min(1., (W + 8 * U) / std::max(1., Sheet::Width(Face::Plain, 2.1 * U, Lobby.Says))), Lobby.Says, White.Faded(.8));
		const auto Chip = [&](double Cx, double Cy, uint32_t Paint, double K = 1) { S.Box(Cx, Cy, 1.5 * U * K, 3.6 * U * K, Hex(Paint), .35 * U * K); };
		if (Lobby.bOpen) { Chip(X + 2.4 * U, Y + 1.7 * U, Lobby.Paint); S.Text(Face::Plain, X + 5.4 * U, Y + 4.6 * U, 2.7 * U, Lobby.Mine, White.Faded(.8)); S.Text(Face::Plain, X + W - 2 * U, Y + 4.6 * U, 2.2 * U, Lobby.bHost ? "You, host" : "You", White.Faded(.55), 1); S.Box(X, Y + 7 * U, W, .1 * U, White.Faded(.16)); Y += 7.1 * U; }
		int Pals = 0; for (const RoomRow& R : Rows_) Pals += R.What == RoomJob::Friend; const bool bTwo = Pals > 4; const double H = std::min(7.6 * U, (85.5 * U - Y) / double(int(Rows_.size()) - (bTwo ? Pals / 2 : 0))), Full = W; int Pal_ = 0; // many friends stand in two columns
		for (int I = 0; I < int(Rows_.size()); I++)
		{
			const RoomRow R = Rows_[size_t(I)]; const bool bHalf = bTwo && R.What == RoomJob::Friend, bRight = bHalf && Pal_ % 2, bBeside = bHalf && !bRight && Pal_ < Pals - 1; Pal_ += bHalf; const double Us = U * std::min(1., H / (5.2 * U)), Ws = bHalf ? Full / 2 - .5 * U : Full, Xs = 6 * U + (bRight ? Full / 2 + .5 * U : 0); const bool bOn = I == Row; const double Come = Ease((Since - I * .03) / .32), Px = Xs - (1 - Come) * 4 * Us, Ty = Y + H * .5 + .95 * Us; S.Fade *= Come; if (bOn) { S.Shade(Px, Y, Ws, H, White.Faded(.16), White.Faded(.03), White.Faded(.16), White.Faded(.03)); S.Box(Px, Y, .45 * Us, H, Orange); } S.Box(Px, Y + H - .05 * Us, Ws, .1 * Us, White.Faded(.16));
			const char* Name = ""; std::string V; bool bDoes = true; double In = 2.6 * Us; switch (R.What)
			{
			case RoomJob::Open: Name = "Open a room"; V = "Start"; break; case RoomJob::Join: Name = "Join with a code"; break; case RoomJob::Invite: Name = "Invite from Steam"; V = "Open"; break; case RoomJob::Leave: Name = "Leave the room"; break;
			case RoomJob::Talk: Name = "Headset radio"; V = C.Talk == 0 ? "Off" : C.Talk == 1 ? "While " + C.Hands.Says(Job::Voice, false) + " is held" : "Always on"; bDoes = false; break; case RoomJob::Channel: Name = "Radio channel"; V = std::to_string(C.Channel + 1); bDoes = false; break; case RoomJob::Nearby: Name = "Voice to cars nearby"; V = C.Nearby == 0 ? "Off" : C.Nearby == 1 ? "While " + C.Hands.Says(Job::NearVoice, false) + " is held" : "Always on"; bDoes = false; break; case RoomJob::Tags: Name = "Names over cars"; V = C.bTags ? "Shown" : "Hidden"; bDoes = false; break; case RoomJob::Race: Name = "Kind of race"; V = RaceKinds[size_t(C.Race)].bAway ? "1,000 ft ahead" : "Sprint, " + std::to_string(RaceKinds[size_t(C.Race)].Miles) + " miles"; bDoes = false; break; case RoomJob::Bumps: Name = "Players can hit each other"; V = C.bBumps ? "Yes" : "No"; bDoes = false; break;
			case RoomJob::Friend: for (const auto& F : Lobby.Friends) if (F.Nr == R.Nr) { Name = F.Name.c_str(); V = F.Far; Chip(Px + 2.4 * Us, Y + H / 2 - 1.8 * Us, F.Paint, Us / U); if (F.bHost || F.bTalks) S.Text(Face::Plain, Px + 6.6 * Us + Sheet::Width(Face::Plain, 2.7 * Us, Name), Ty, 1.8 * Us, F.bTalks ? "talking" : "host", F.bTalks ? Orange : White.Faded(.55)); } In = 5.4 * Us; break;
			}
			S.Text(Face::Plain, Px + In, Ty, 2.7 * Us, Name, White.Faded(bOn ? 1 : .74)); if (R.What == RoomJob::Join) Letters(Px + Ws - 27.5 * Us, Y + H / 2 - 2.5 * Us, 4.1 * Us, Typed, bOn); else { const double Mid = Px + Ws - 14 * Us; S.Text(Face::Strong, Mid, Ty, 2.6 * Us, V, White.Faded(bOn ? 1 : .85), .5); if (R.What == RoomJob::Friend && bOn) S.Text(Face::Plain, Px + Ws - 1.4 * Us, Ty, 1.7 * Us, "Go there", Orange, 1);
				if (!bDoes && (R.What != RoomJob::Bumps || Lobby.bHost)) { const Ink A = White.Faded(bOn ? .95 : .3); const double L = Mid - 11.5 * Us, E = Mid + 11.5 * Us, My = Y + H / 2; S.Line({{L + .8 * Us, My - 1.05 * Us}, {L - .3 * Us, My}, {L + .8 * Us, My + 1.05 * Us}}, .34 * Us, A); S.Line({{E - .8 * Us, My - 1.05 * Us}, {E + .3 * Us, My}, {E - .8 * Us, My + 1.05 * Us}}, .34 * Us, A); } }
			S.Fade /= std::max(Come, 1e-6); Targets.push_back({Px, Y, Px + Ws, Y + H, At, I, bDoes ? 9 : 1}); if (!bDoes) Targets.push_back({Px + Ws - 28 * Us, Y, Px + Ws - 14 * Us, Y + H, At, I, -1}); if (!bBeside) Y += H;
		}
	}

	// ---- the suspension. Rows: a ready-made one, the dials of Wheels/Chassis.h, then the height of the whole car and the lean of its wheels, which belong to the workshop's dials.
	Menu::Asks Menu::Sprung(int By, Choices& C)
	{
		Chassis& Q = C.Under[size_t(C.Car)]; const int N = int(ReadyChassis().size()), D = int(ChassisDials().size()); if (Row == 0) { const int To = ((Q.Ready < 0 ? (By > 0 ? -1 : 0) : Q.Ready) + By + N) % N; Q = ReadyChassis()[size_t(To)].Is; return Asks::Springs; }
		if (Row > D) return Turned(Row == D + 1 ? 6 : 4, By, C);
		const ChassisDial& O = ChassisDials()[size_t(Row - 1)]; const Chassis Old = Q; for (int E = 0; E < 2; E++) if (!Ends || Ends == E + 1) { double& V = Q.At[size_t(E)].*O.Of; V = Clamp(std::round((V + By * O.Step) / O.Step) * O.Step, O.Min, O.Max); if (std::abs(V) < 1e-9) V = 0; } if (Q.At == Old.At) return Asks::Nothing;
		Q.Ready = -1; for (int K = 0; K < N; K++) if (ReadyChassis()[size_t(K)].Is.At == Q.At) Q.Ready = K; return Asks::Springs;
	}
	// ---- the dyno. What there is to change is in UI/DynoView; 9 is a pull.
	Menu::Asks Menu::Engine_(int By, Choices& C)
	{
		if (Rollers.Runs()) return Asks::Nothing; const CarSpec& Came = *FindCar(CarCards()[size_t(C.Car)].Id); Bay::Build& B = C.Bays[size_t(C.Car)]; if (By == 9 && Rollers.Picks(Row, Came, B, C.Shelves[size_t(C.Car)])) By = 1; if (By == 9) { Rollers.Pull(Came, B, SpecOf(C, C.Car)); return Asks::Nothing; }
		const bool bNew = Rollers.Change(Row, By, Came, B, C.Shelves[size_t(C.Car)]); Row = std::min(Row, Rows() - 1); return bNew ? Asks::Springs : Asks::Nothing;
	}
	void Menu::Underneath(Sheet& S, const Choices& C, double Dt)
	{
		const double U = S.High / 100, X = 6 * U, W = 60 * U, Rx = S.Wide - 6 * U - 38 * U, Rw = 38 * U; const Ink None = Dark.Faded(0), Low = Dark.Faded(.80), Fr = Orange, Re{.36, .72, 1, 1}; S.Shade(0, 0, 64 * U, S.High, Low, Low, Low, Low); S.Shade(64 * U, 0, 14 * U, S.High, Low, None, Low, None); S.Shade(Rx - 16 * U, 0, 12 * U, S.High, None, Low, None, Low); S.Shade(Rx - 4 * U, 0, S.Wide - Rx + 4 * U, S.High, Low, Low, Low, Low);
		const Chassis& Q = C.Under[size_t(C.Car)]; const CarSpec Now = SpecOf(C, C.Car); const ChassisFigures F = ChassisOf(Now); const int D = int(ChassisDials().size()); const Look& L = C.Looks[size_t(C.Car)]; char B[48]; const auto Say = [&B](const char* As, double V) { std::snprintf(B, sizeof B, As, V); return std::string(B); };
		Caps(S, X, 16.2 * U, 1.5 * U, "Under the skin", White.Faded(.6)); S.Text(Face::Strong, X, 20.4 * U, 3.9 * U, CarCards()[size_t(C.Car)].Name, White);
		const double Vf = X + W - 21 * U, Vr = X + W - 7 * U; for (int E = 0; E < 2; E++) { const double Mx = E ? Vr : Vf; const bool bOn = !Ends || Ends == E + 1; S.Box(Mx - 5 * U, 22.6 * U, 10 * U, 3 * U, (E ? Re : Fr).Faded(bOn ? .92 : .22), .5 * U); S.Text(Face::Strong, Mx, 24.75 * U, 1.9 * U, E ? "Rear" : "Front", bOn ? Dark : White.Faded(.8), .5); Targets.push_back({Mx - 5 * U, 22.6 * U, Mx + 5 * U, 25.6 * U, At, Row, 2001 + E}); }
		// The rows. A line under each figure shows where between its ends the dial stands, and where the works had it.
		const double High = 6.55 * U; std::string Help; for (int I = 0; I < 3 + D; I++)
		{
			const bool bOn = I == Row; const double Y = 27 * U + I * High, Come = Ease((Since - I * .02) / .3), Px = X - (1 - Come) * 4 * U; S.Fade *= Come; if (bOn) { S.Shade(Px, Y, W, High, White.Faded(.17), White.Faded(.04), White.Faded(.17), White.Faded(.04)); S.Box(Px, Y, .45 * U, High, Orange); }
			const char* const Name = I == 0 ? "Ready-made" : I <= D ? ChassisDials()[size_t(I - 1)].Name : I == D + 1 ? "Ride height" : "Camber"; S.Text(Face::Plain, Px + 2.2 * U, Y + 4.1 * U, 2.45 * U, Name, White.Faded(bOn ? 1 : .74)); const Ink A = White.Faded(bOn ? .95 : .25);
			if (I == 0 || I == D + 1) { const double Mid = (Vf + Vr) / 2; const std::string V = I == 0 ? Q.Ready < 0 ? "Your own" : ReadyChassis()[size_t(Q.Ready)].Name : L.Ride == 0 ? "As built" : Say("%+.0f mm", L.Ride); S.Text(Face::Strong, Mid, Y + 4.15 * U, 2.6 * U, V, White, .5); if (bOn) Help = I == 0 ? Q.Ready < 0 ? "Set up by you" : ReadyChassis()[size_t(Q.Ready)].What : "The whole car, higher or lower. Low corners flatter, and touches down sooner"; }
			else for (int E = 0; E < 2; E++)
			{
				const double Mx = E ? Vr : Vf; const bool bEnd = !Ends || Ends == E + 1; double V, T, T0; std::string Is; if (I <= D) { const ChassisDial& O = ChassisDials()[size_t(I - 1)]; V = Q.At[size_t(E)].*O.Of; const double Own = AxleSetup().*O.Of; T = (V - O.Min) / (O.Max - O.Min); T0 = (Own - O.Min) / (O.Max - O.Min); Is = O.Of == &AxleSetup::Height ? Say("%+.0f mm", V) : O.Of == &AxleSetup::Toe ? V == 0 ? "0\xC2\xB0" : Say("%.2f\xC2\xB0", std::abs(V)) + (V > 0 ? " in" : " out") : Say("%.0f%%", V * 100); if (O.Of == &AxleSetup::Height && V == 0) Is = "Level"; }
				else { V = L.Rims ? L.End[size_t(E)].Camber : 0; T = 1 + V / 14; T0 = 1; Is = L.Rims ? Say("%.1f\xC2\xB0", V) : "As built"; }
				S.Text(Face::Strong, Mx, Y + 3.45 * U, 2.2 * U, Is, White.Faded(bEnd ? 1 : .55), .5); const double Lw = 10 * U, Lx = Mx - Lw / 2, Ly = Y + 4.75 * U; S.Box(Lx, Ly, Lw, .34 * U, White.Faded(.18), .17 * U); const double A0 = Lx + Lw * Clamp(std::min(T, T0), 0, 1), A1 = Lx + Lw * Clamp(std::max(T, T0), 0, 1); S.Box(A0, Ly, std::max(.3 * U, A1 - A0), .34 * U, (E ? Re : Fr).Faded(bEnd ? 1 : .5), .17 * U); S.Box(Lx + Lw * T0 - .1 * U, Ly - .35 * U, .2 * U, 1.04 * U, White.Faded(.5));
				if (bOn) Help = I <= D ? ChassisDials()[size_t(I - 1)].What : "Leaning in keeps the outer tires flat in a corner, and costs a little grip going straight";
			}
			const double La = X + W - 27.4 * U, Ra = X + W - .6 * U, My = Y + 3.2 * U; S.Line({{La + .7 * U, My - .95 * U}, {La - .25 * U, My}, {La + .7 * U, My + .95 * U}}, .3 * U, A); S.Line({{Ra - .7 * U, My - .95 * U}, {Ra + .25 * U, My}, {Ra - .7 * U, My + .95 * U}}, .3 * U, A); S.Box(Px, Y + High - .05 * U, W, .08 * U, White.Faded(.14)); S.Fade /= std::max(Come, 1e-6);
			Targets.push_back({X, Y, X + W, Y + High, At, I, 0}); Targets.push_back({La - 2 * U, Y, La + 2.4 * U, Y + High, At, I, -1}); Targets.push_back({Ra - 2.4 * U, Y, Ra + 2 * U, Y + High, At, I, 1});
		}
		S.Text(Face::Plain, X, 90.2 * U, 1.95 * U * std::min(1.0, (S.Wide - 60 * U) / std::max(1.0, Sheet::Width(Face::Plain, 1.95 * U, Help))), Help, White.Faded(.8));

		// ---- what it does, drawn from the same sums the car drives by. The lines glide from what they were to what they are.
		constexpr int Dots = 64; for (size_t E = 0; E < 2; E++) { std::vector<double> Fo, Ri = Settles(Now, int(E), Dots, 1.5 / Dots); for (int K = 0; K < Dots; K++) Fo.push_back(DamperForce(Now, int(E), (K - (Dots - 1) / 2.) / (Dots - 1))); Shape& P = Eases[E]; if (P.Force.size() != Fo.size()) { P.Force = Fo; P.Rise = Ri; } const double G = 1 - std::exp(-Dt * 10); for (size_t K = 0; K < Fo.size(); K++) { P.Force[K] += (Fo[K] - P.Force[K]) * G; P.Rise[K] += (Ri[K] - P.Rise[K]) * G; } }
		const auto Frame = [&](double Y, double H, const char* Name, const std::string& Right) { Caps(S, Rx, Y - 1 * U, 1.35 * U, Name, White.Faded(.62)); S.Text(Face::Strong, Rx + Rw, Y - .9 * U, 1.7 * U, Right, White.Faded(.9), 1); S.Box(Rx, Y, Rw, H, White.Faded(.06), .5 * U); }; const auto Curve_ = [&](const std::vector<double>& V, double Y, double H, double Lo, double Hi, const Ink& Col) { std::vector<Spot2> Run; for (size_t K = 0; K < V.size(); K++) Run.push_back({Rx + 1 * U + (Rw - 2 * U) * double(K) / double(V.size() - 1), Y + H - .8 * U - (H - 1.6 * U) * Clamp((V[K] - Lo) / (Hi - Lo), 0, 1)}); S.Line(Run, .42 * U, Col); };
		{ const double Y = 19.5 * U, H = 15.5 * U; Frame(Y, H, "Dampers: force against speed", Say("%.1f kN", std::max(Eases[0].Force.back(), Eases[1].Force.back()) / 1000)); const double Top = 1.08 * std::max({6000., Eases[0].Force.back(), Eases[1].Force.back(), -Eases[0].Force.front(), -Eases[1].Force.front()}); S.Box(Rx + Rw / 2 - .05 * U, Y + .8 * U, .1 * U, H - 1.6 * U, White.Faded(.2)); S.Box(Rx + 1 * U, Y + H / 2 - .05 * U, Rw - 2 * U, .1 * U, White.Faded(.2)); for (int E = 1; E >= 0; E--) Curve_(Eases[size_t(E)].Force, Y, H, -Top, Top, E ? Re : Fr); S.Text(Face::Plain, Rx + 1.3 * U, Y + H - 1.2 * U, 1.35 * U, "Drawn out", White.Faded(.5)); S.Text(Face::Plain, Rx + Rw - 1.3 * U, Y + H - 1.2 * U, 1.35 * U, "Pushed in", White.Faded(.5), 1); }
		{ const double Y = 40.5 * U, H = 14 * U; Frame(Y, H, "The body after a bump", Say("%.2f", F.Hertz[0]) + " / " + Say("%.2f Hz", F.Hertz[1])); const double Ly = Y + H - .8 * U - (H - 1.6 * U) / 1.7; S.Box(Rx + 1 * U, Ly, Rw - 2 * U, .1 * U, White.Faded(.25)); for (int E = 1; E >= 0; E--) Curve_(Eases[size_t(E)].Rise, Y, H, 0, 1.7, E ? Re : Fr); S.Text(Face::Plain, Rx + Rw - 1.3 * U, Y + H - 1.2 * U, 1.35 * U, "1.5 seconds", White.Faded(.5), 1); }
		{ // which end lets go first
			const double Y = 60 * U; Caps(S, Rx, Y - 1 * U, 1.35 * U, "Balance", White.Faded(.62)); Tips += (F.Balance - Tips) * (1 - std::exp(-Dt * 9)); const double Mid = Rx + Rw / 2, Mx = Mid + Tips * Rw * .46; const Ink Warm{1, .3, .16, 1}, Cool{.3, .6, 1, 1}; S.Shade(Rx, Y, Rw / 2, 1.5 * U, Warm.Faded(.75), White.Faded(.22), Warm.Faded(.75), White.Faded(.22)); S.Shade(Mid, Y, Rw / 2, 1.5 * U, White.Faded(.22), Cool.Faded(.75), White.Faded(.22), Cool.Faded(.75)); S.Box(Mid - .08 * U, Y - .4 * U, .16 * U, 2.3 * U, White.Faded(.6)); S.Fill({{Mx, Y + .4 * U}, {Mx + 1.1 * U, Y + 2.6 * U}, {Mx - 1.1 * U, Y + 2.6 * U}}, White);
			S.Text(Face::Plain, Rx, Y + 4.7 * U, 1.6 * U, "Tail comes round", White.Faded(.7)); S.Text(Face::Plain, Rx + Rw, Y + 4.7 * U, 1.6 * U, "Nose runs wide", White.Faded(.7), 1); }
		{ const double Y = 69.5 * U; const auto Figure = [&](double Fx, const char* Name, const std::string& V) { Caps(S, Fx, Y, 1.25 * U, Name, White.Faded(.58)); S.Text(Face::Strong, Fx, Y + 4 * U, 3.3 * U, V, White); }; Figure(Rx, "Leans", Say("%.2f\xC2\xB0/g", F.Roll)); Figure(Rx + 14 * U, "Springs", Say("%.0f", F.Rate[0]) + "/" + Say("%.0f", F.Rate[1])); Figure(Rx + 28 * U, "On the front", Say("%.0f%%", F.Front * 100)); }
		if (Trace && Trace->size() > 2) // the shaker's own chart: the post, and the body over it
		{
			const double Y = 78 * U, H = 9.5 * U; Caps(S, Rx, Y - 1 * U, 1.35 * U, Doing.empty() ? "On the shaker" : Doing.c_str(), White.Faded(.62)); S.Box(Rx, Y, Rw, H, White.Faded(.06), .5 * U); for (size_t Line = 0; Line < 2; Line++) { std::vector<Spot2> Run; for (size_t K = 0; K < Trace->size(); K++) Run.push_back({Rx + 1 * U + (Rw - 2 * U) * (double(K) + 240 - double(Trace->size())) / 239, Y + H * .62 - double((*Trace)[K][Line]) / .075 * H * .5}); S.Line(Run, (Line ? .42 : .28) * U, Line ? White : White.Faded(.38)); }
		}
	}

	void Menu::Draw_(Sheet& S, const Choices& C, double Dt)
	{
		Land(C);
		Shown = Clamp(Shown + (bOpen ? 1 : -1) * Dt / .28, 0, 1); Targets.clear(); if (Shown <= 0) { Was = -1; return; }
		const double U = S.High / 100, Side = 6 * U, In = Ease(Shown); const bool bFoyer = At == Garage && bHub; const int Now = At * 64 + (bPlain() ? 0 : bFoyer ? 63 : Row), N = Count(C), Pick = Chosen(C); if (Now != Was) { Since = Was < 0 ? -.05 : 0; Eased = Pick; Was = Now; if (At != Cars && !bFoyer) Bars = {}; } Since += Dt; Eased += (Pick - Eased) * (1 - std::exp(-Dt * 12)); Tab += (At - Tab) * (1 - std::exp(-Dt * 14));
		S.Fade = In; const Ink None = Dark.Faded(0), Top = Dark.Faded(.72), Low = Dark.Faded(.90); S.Shade(0, 0, S.Wide, 20 * U, Top, Top, None, None); if (At == Drive || At == Cars || At == Garage) { const Ink Side_ = Dark.Faded(.62); S.Shade(0, 0, 62 * U, 14 * U, None, None, Side_, None); S.Shade(0, 14 * U, 62 * U, 30 * U, Side_, None, Side_, None); S.Shade(0, 44 * U, 62 * U, 16 * U, Side_, None, None, None); } /* white words before a bright sky */ if (At == House) { Tell(C); Mine.Draw(S, C.Houses, Row, Since, Dt, [this](double X0, double Y0, double X1, double Y1, int R, int By) { Targets.push_back({X0, Y0, X1, Y1, House, R, By}); }); S.Fade = In; } if (!bPlain()) { const Ink Half = Dark.Faded(.55); S.Shade(0, 56 * U, S.Wide, 18 * U, None, None, Half, Half); S.Shade(0, 74 * U, S.Wide, 26 * U, Half, Half, Low, Low); } if (At == Settings || At == Binding || At == Desk) Options(S, C); if (At == Crew) Party_(S, C); if (At == You) Portrait(S, C); if (At == Suspension) Underneath(S, C, Dt); if (At == Songs) { Tapes.Draw(S, Row, Dt, [this](double X0, double Y0, double X1, double Y1, int R, int By) { Targets.push_back({X0, Y0, X1, Y1, Songs, R, By}); }); S.Fade = In; } if (At == Trade) { Counter.Draw(S, C, Row, Mine.bNames, Dt, [this](double X0, double Y0, double X1, double Y1, int R, int By) { Targets.push_back({X0, Y0, X1, Y1, Trade, R, By}); }); S.Fade = In; } if (At == Times) Fast.Page(S, Board ? *Board : Records(), Who, C.Measure == Units::Kilometres, Since); if (At == Dyno) { const CarSpec& Came = *FindCar(CarCards()[size_t(C.Car)].Id); if (const std::string Key = Came.Id + std::to_string(C.Looks[size_t(C.Car)].Kit); Key != KitOf) { KitOf = Key; Choices Bare = C; Bare.Looks[size_t(C.Car)].Kit = 0; Rollers.Kit = SpecOf(C, C.Car).Horsepower() / std::max(1., SpecOf(Bare, C.Car).Horsepower()); } } if (At == Dyno) Rollers.Draw(S, *FindCar(CarCards()[size_t(C.Car)].Id), C.Bays[size_t(C.Car)], C.Shelves[size_t(C.Car)], CarCards()[size_t(C.Car)].Name, C.Measure == Units::Kilometres, Row, Since, Dt, [this](double X0, double Y0, double X1, double Y1, int R, int By) { Targets.push_back({X0, Y0, X1, Y1, Dyno, R, By}); }); // the picture darkens softly where words lie on it
		if (At == Cars || bFoyer) Facts(S, C, Dt);

		// The pages, along the top: words alone, and a line that slides to the one that is open.
		const double Ty = (7.2 - 3 * (1 - In)) * U; double X = Side + S.Text(Face::Strong, Side, Ty, 3.5 * U, OnBench < 0 ? "For a Ride" : "In your garage", White) + 7 * U; std::array<double, Pages> Xs{}, Ws{}; double Wide_ = 0; for (int P = 0; P < Pages; P++) if (const char* const N_ = PageNames[P]; Shows(P)) Wide_ += Sheet::Width(Face::Plain, 1.95 * U, Upper(N_), 1, .09) + 4.6 * U; const double Fit_ = std::min(1., (S.Wide - Side - X + 4.6 * U) / Wide_); // a squarer screen: a little smaller and closer together
		for (int P = 0; P < Pages; P++) { if (!Shows(P)) { Xs[size_t(P)] = P ? Xs[size_t(P - 1)] : X; Ws[size_t(P)] = P ? Ws[size_t(P - 1)] : 0; continue; } const double W = Caps(S, X, Ty - .35 * U, 1.95 * U * Fit_, PageNames[P], White.Faded(Mix(.55, 1, Clamp(1 - std::abs(Tab - P), 0, 1)))); Xs[size_t(P)] = X; Ws[size_t(P)] = W; Targets.push_back({X - 1.5 * U * Fit_, Ty - 4 * U, X + W + 1.5 * U * Fit_, Ty + 2.4 * U, P, 0, -1}); X += W + 4.6 * U * Fit_; }
		const size_t T0 = size_t(Clamp(Tab, 0, Pages - 1)), T1 = std::min(T0 + 1, size_t(Pages - 1)); const double Tf = Tab - double(T0); S.Box(Mix(Xs[T0], Xs[T1], Tf), Ty + 1.1 * U, Mix(Ws[T0], Ws[T1], Tf), .34 * U, Orange);

		if (At == Garage && !bHub && Weighs(On())) Verdict(S, C, Dt); else Slid = {};
		if (At == Cars || At == Garage) Title(S, C);
		if (bMixes(C)) Mixer(S, C);
		S.Fade = In;

		// A few words of help at the foot, quiet.
		const double Hy = S.High - 3.4 * U; double Ended = Side; using Hint = std::pair<const char*, const char*>; const auto Wide = [&](const std::string& A, const char* B) { return Sheet::Width(Face::Strong, 1.6 * U, A) + Sheet::Width(Face::Plain, 1.75 * U, B) + 4.4 * U; };
		const auto Keys = [&](double Kx, std::initializer_list<Hint> L, bool bRight) { std::vector<std::pair<std::string, const char*>> All; for (const auto& [A, B] : L) All.push_back({ButtonOf(A, Pad), B}); if (bRight) { double Sum = 0; for (const auto& [A, B] : All) Sum += Wide(A, B); while (All.size() > 1 && Kx - Sum < Ended) { Sum -= Wide(All[0].first, All[0].second); All.erase(All.begin()); } Kx -= Sum; } for (const auto& [A, B] : All) { const double Wa = Sheet::Width(Face::Strong, 1.6 * U, A) + 1.1 * U; S.Box(Kx, Hy - 1.75 * U, Wa, 2.35 * U, White.Faded(.16), .35 * U); S.Text(Face::Strong, Kx + .55 * U, Hy, 1.6 * U, A, White.Faded(.95)); Kx += Wa + .8 * U; Kx += S.Text(Face::Plain, Kx, Hy, 1.75 * U, B, White.Faded(.7)) + 2.5 * U; } if (!bRight) Ended = Kx; };
		if (At == Garage && bHub) Keys(Side, {{"A D", "Choose"}, {"Enter", "Open"}}, false); else if (At == Garage && TrimOf(On()) >= 0 && !bHold && !bPainted(IdOn(C), TrimPart(TrimOf(On())))) { if (bMixes(C)) Keys(Side, {{"Enter", "Mix it"}, {"F", "Material"}, {"A D", "Color"}, {"W S", "Next part"}}, false); else Keys(Side, {{"A D", "Color"}, {"F", "Material"}, {"W S", "Next part"}}, false); } else if (bPlate()) Keys(Side, {{"A – Z", "Type your plate"}, {"Backspace", "Delete"}, {"Left Right", "Style"}, {"Up Down", "Next"}, {"Tab", "Pages"}}, false); else if (At == Desk && !WheelAsks.empty()) Keys(Side, {{"Enter", "Skip this one"}, {"Esc", "Stop"}}, false); else if (At == Desk && Row < 2) Keys(Side, {{"Enter", "Start"}, {"W S", "Next"}}, false); else if (At == Times) S.Text(Face::Plain, Side, Hy, 1.75 * U, "Each driver with each car once. Friends share the board when you play together", White.Faded(.7)); else if (At == Trade) { if (Mine.bNames) Keys(Side, {{"A – Z", "Type the name"}, {"Enter", "Done"}}, false); else if (Counter.bAsks(Row)) Keys(Side, {{"Enter", "Take the job"}, {"F", "Send them away"}, {"W S", "Next"}}, false); else Keys(Side, {{"Enter", "Choose"}, {"A D", "Change"}, {"W S", "Next"}}, false); } else if (At == Songs) Keys(Side, {{"Enter", "Play"}, {"A D", "Change"}, {"W S", "Next"}, {"F", "Remove a link"}}, false); else if (At == House) { if (Mine.bNames) Keys(Side, {{"A â Z", "Type the name"}, {"Enter", "Done"}}, false); else Keys(Side, {{"A D", "Change"}, {"W S", "Next"}, {"Enter", "Choose"}}, false); } else if (At == Dyno) Keys(Side, {{"Enter", Rollers.Picks(Row, *FindCar(CarCards()[size_t(C.Car)].Id), C.Bays[size_t(C.Car)], C.Shelves[size_t(C.Car)]) ? "Put it in" : "Pull"}, {"A D", "Change"}, {"W S", "Next"}}, false); else if (At == Suspension) Keys(Side, {{"A D", "Change"}, {"W S", "Next"}, {"Enter", "Front, rear or both"}}, false); else if (At == Crew) { if (bTypes()) Keys(Side, {{"A – Z", "Type the code"}, {"Enter", "Join"}, {"Up Down", "Next"}}, false); else Keys(Side, {{"Enter", "Choose"}, {"A D", "Change"}, {"W S", "Next"}}, false); } else if (At == Settings || At == Binding || At == Desk || At == You) Keys(Side, {{"A D", "Change"}, {"W S", "Next"}}, false); else if (At == Binding) Keys(Side, {{"Enter", bListens ? "Never mind" : Row ? "New key" : "Change"}, {"A D", "Key or controller"}, {"W S", "Next"}}, false); else if (bMixes(C)) { if (bHold) Keys(Side, {{"A D", "Change"}, {"W S", "Next bar"}, {"Enter", "Done"}}, false); else Keys(Side, {{"Enter", "Mix it"}, {"A D", "Try it on"}, {"W S", "Next part"}}, false); } else if (At == Garage && On() == Bench::Parts) Keys(Side, {{"Enter", "Fit it or take it off"}, {"A D", "Look at"}, {"W S", "Next"}}, false); else if (At == Garage && On() == Bench::Fit) { if (bHold) Keys(Side, {{"A D", "Turn it"}, {"W S", "Front, rear or both"}, {"Enter", "Done"}}, false); else Keys(Side, {{"A D", "Choose"}, {"Enter", "Turn it"}, {"W S", "Next part"}}, false); } else if (At == Garage) Keys(Side, {{"A D", "Try it on"}, {"W S", "Next part"}}, false); else Keys(Side, {{"A D", "Choose"}, {"Enter", "Drive"}}, false);
		const double Kr = S.Wide - Side + 2.5 * U; const char* const Away = OnBench < 0 ? "Back to the road" : "Done"; if (At == Garage && !bHub) Keys(Kr, {{"Wheel", "Closer"}, {"Right mouse", "Look around"}, {"Esc", "Garage"}}, true); else if (bFree()) Keys(Kr, {{"Wheel", "Closer"}, {"Right mouse", "Look around"}, {"Q E", "Pages"}, {"Esc", Away}}, true); else Keys(Kr, {{"Q E", "Pages"}, {"Esc", Away}}, true); if (bPlain()) { S.Fade = 1; return; }

		if (bFoyer) // the garage's first page
		{
			const auto All_ = Shops(C); const double W = 22 * U, Foot = S.High - 8.6 * U, Gap = std::max(.8 * U, std::min(1.4 * U, N > 1 ? (S.Wide - Side * 2 - N * W) / (N - 1) : 0.)), Full = N * (W + Gap) - Gap, Room = S.Wide - Side * 2, Push = Clamp((Eased + .5) * (W + Gap) - Room / 2, 0, std::max(0., Full - Room));
			for (int Pass : {0, 1}) for (int I = 0; I < N; I++) { if ((I == Pick) != (Pass == 1)) continue; const double L_ = Clamp(1 - std::abs(Eased - I), 0, 1), Come = Ease((Since - I * .03) / .36), Cx = Side + I * (W + Gap) - Push + (1 - Come) * 6 * U; if (Cx > S.Wide || Cx + W < 0) continue; S.Fade = In * Come; Tiled(S, C, All_[size_t(I)], Cx, Foot, L_ * L_ * (3 - 2 * L_)); Targets.push_back({Cx, Foot - 20 * U, Cx + W, Foot, At, Row, I}); } S.Fade = 1; return;
		}
		// The rows, and the cards of the one that is chosen.
		const Spot2 Z = CardSize(); const double Foot = S.High - 8.6 * U, Names = Foot - (Z.Y + (At == Garage && Balls(On()) ? 1.2 : 4.4)) * U; X = Side; double Left = Side;
		if (At == Garage) // the shop one is in, and the way out of it
		{
			const char* const Nm = ShopNames[int(ShopOf(On()))]; const double Wn = Sheet::Width(Face::Strong, 2.2 * U, Nm), Wb = Wn + 5 * U, By = Names - 2.6 * U; S.Box(Side, By, Wb, 3.6 * U, White.Faded(.14), .4 * U); S.Line({{Side + 2.1 * U, By + .95 * U}, {Side + 1.25 * U, By + 1.8 * U}, {Side + 2.1 * U, By + 2.65 * U}}, .32 * U, White); S.Text(Face::Strong, Side + 3.4 * U, Names - .02 * U, 2.2 * U, Nm, White.Faded(.9)); Targets.push_back({Side - U, By - .6 * U, Side + Wb, By + 4.2 * U, At, Row, -3}); X += Wb + 2.6 * U; Left = X;
		}
		const std::vector<int> Stuff = At == Garage && TrimOf(On()) >= 0 && !bPainted(IdOn(C), TrimPart(TrimOf(On()))) ? HidesFor(TrimPart(TrimOf(On()))) : std::vector<int>(); double Aside = At == Garage && On() == Bench::Fit ? 24 * U : 9 * U; if (Stuff.size() > 1) { Aside = 2 * U; for (const int H_ : Stuff) Aside += Sheet::Width(Face::Strong, 1.9 * U, Hides()[size_t(H_)].Name) + 2.2 * U; } const double Beside_ = N > 9 || On() == Bench::Fit || TrimOf(On()) >= 0 ? Aside : 0; // what stands at the right end of the names, if anything does
		if (At == Garage) // more rows than fit side by side: the list slides so that the chosen one is always there with its neighbours
		{
			const double Fs = 2.7 * U, Between_ = 3.1 * U, Room_ = S.Wide - Left - Side - Beside_ - 2 * U; double All_ = 0, A0 = 0, A1 = 0; for (int R = 0; R < Rows(); R++) { if (Elsewhere(R, C)) continue; const double Ws_ = Sheet::Width(Face::Strong, Fs, RowName(R, C)); if (R == Row) { A0 = All_; A1 = All_ + Ws_; } All_ += Ws_ + Between_; } const double Want = Clamp((A0 + A1) / 2 - Room_ / 2, 0, std::max(0., All_ - Between_ - Room_)); RowsAt += (Want / U - RowsAt) * (Since > 5 ? 1 : 1 - std::exp(-Dt * 14)); X -= RowsAt * U;
		}
		if (At == Drive || At == Garage) for (int R = 0; R < Rows(); R++) { if (Elsewhere(R, C)) continue; const std::string Nm = RowName(R, C); const double Off_ = At == Garage ? std::max(Left - X, X + Sheet::Width(Face::Strong, 2.7 * U, Nm) - (S.Wide - Side - Beside_)) : 0, See = Clamp(1 - Off_ / (2.5 * U), 0, 1); if (See <= .02) { X += Sheet::Width(Face::Strong, 2.7 * U, Nm) + 3.1 * U; continue; } const double W = S.Text(Face::Strong, X, Names, (At == Garage ? 2.7 : 3.2) * U, Nm, White.Faded((R == Row ? 1 : .62) * See)); if (R == Row) S.Box(X, Names + 1.05 * U, W * Ease(Since / .3), .3 * U, Orange); Targets.push_back({X - U, Names - 3 * U, X + W + U, Names + 1.8 * U, At, R, -1}); X += W + (At == Garage ? 3.1 : 4) * U; }
		if (Stuff.size() > 1) // what it is made of, beside the colours
		{
			double Ex = S.Wide - Side; const Covered Is = C.Looks[size_t(C.Car)].Cabin.Of[size_t(TrimOf(On()))]; for (size_t K = Stuff.size(); K-- > 0;) { const char* const Nm = Hides()[size_t(Stuff[K])].Name; const double W = Sheet::Width(Face::Strong, 1.9 * U, Nm) + 1.8 * U; const bool bIs = Is.Ink >= 0 && Is.Hide == Stuff[K]; Ex -= W; S.Box(Ex, Names - 2.5 * U, W, 3.5 * U, bIs ? White : Dark.Faded(.7), .3 * U); S.Text(Face::Strong, Ex + W / 2, Names - .12 * U, 1.9 * U, Nm, bIs ? Dark : White.Faded(.85), .5); Targets.push_back({Ex, Names - 2.5 * U, Ex + W, Names + U, At, Row, 2000 + Stuff[K]}); Ex -= .4 * U; }
		}
		else if (At == Garage && On() == Bench::Fit) { double Ex = S.Wide - Side; static const char* const Of[] = {"Both", "Front", "Rear"}; for (int E = 2; E >= 0; E--) { const double W = Sheet::Width(Face::Strong, 2.2 * U, Of[E]) + 2.4 * U; Ex -= W; S.Box(Ex, Names - 2.5 * U, W, 3.5 * U, E == Ends ? White : Dark.Faded(.7)); S.Text(Face::Strong, Ex + W / 2, Names - .05 * U, 2.2 * U, Of[E], E == Ends ? Dark : White.Faded(.85), .5); Targets.push_back({Ex, Names - 2.5 * U, Ex + W, Names + U, At, Row, 2000 + E}); Ex -= .5 * U; } } else if (At == Garage && N > 9 && !bSmokes(On())) S.Text(Face::Strong, S.Wide - Side, Names, 2 * U, std::to_string(Pick + 1) + " / " + std::to_string(N), White.Faded(.6), 1);
		if (At == Drive) { const double W = 27 * U, H = 7.4 * U, Bx = S.Wide - Side - W, By = Names - 5.4 * U; const Ink A = Toward(Orange, White, .10), B = Toward(Orange, Ink{.80, .16, .06, 1}, .55); S.Shade(Bx, By, W, H, A, Orange, Orange, B); S.Text(Face::Strong, Bx + 2.6 * U, By + 5.15 * U, 4.4 * U, "Drive", White); for (int E = 0; E < 2; E++) { const double Ax = Bx + W - (4.8 - E * 1.7) * U, My = By + H / 2; S.Line({{Ax, My - 1.35 * U}, {Ax + 1.35 * U, My}, {Ax, My + 1.35 * U}}, .42 * U, White.Faded(E ? 1 : .55)); } Targets.push_back({Bx, By, Bx + W, By + H, At, Row, -2}); }
		if (At == Garage && bSmokes(On())) // how dark, or how bright the strips are: one bar, from clear glass to black
		{
			const double Share = Clamp(Eased / SmokeSteps, 0, 1), Bw = 62 * U, Bh = 3.4 * U, By = Foot - 8.2 * U, Come = Ease(Since / .36); const bool bGlows = On() == Bench::LedBright; const Ink Glass_ = bGlows ? Hex(0x0b0c0f) : Hex(0xdfe8ee), Black = bGlows ? Hex(C.Cabins[size_t(C.Car)].Led) : Hex(0x0b0c0f); S.Fade = In * Come; static const char* const Names_[] = {"Clear", "Light smoke", "Smoke", "Dark smoke", "Blackout"}; const int Word = !Pick ? 0 : Pick <= 6 ? 1 : Pick <= 13 ? 2 : Pick < SmokeSteps ? 3 : 4;
			S.Text(Face::Strong, Side, By - 1.5 * U, 2.6 * U, bGlows ? "Brightness" : Names_[Word], White); S.Text(Face::Strong, Side + Bw, By - 1.5 * U, 2.6 * U, Per(double(Pick) / SmokeSteps), White, 1); S.Box(Side - .25 * U, By - .25 * U, Bw + .5 * U, Bh + .5 * U, White.Faded(.35), .5 * U); S.Shade(Side, By, Bw, Bh, Glass_, Black, Glass_, Black);
			const double Mid = Side + Bw * Share; S.Box(Mid - .75 * U, By - .9 * U, 1.5 * U, Bh + 1.8 * U, White, .6 * U); S.Box(Mid - .32 * U, By - .45 * U, .64 * U, Bh + .9 * U, Orange, .3 * U); S.Text(Face::Plain, Side, By + Bh + 3.1 * U, 1.75 * U, bGlows ? "How strongly the strips shine" : "A dark tint lets a little less light through", White.Faded(.7)); Targets.push_back({Side - U, By - 2 * U, Side + Bw + U, By + Bh + 2.6 * U, At, Row, 9}); S.Fade = 1; return;
		}
		const double W = Z.X * U, Gap = (At == Garage && Balls(On()) ? .7 : 1.4) * U, All = N * (W + Gap) - Gap, Room = S.Wide - Side * 2, Push = Clamp((Eased + .5) * (W + Gap) - Room / 2, 0, std::max(0.0, All - Room)); // the chosen one stays near the middle
		for (int Pass : {0, 1}) for (int I = 0; I < N; I++) // the chosen one last, over the others
		{
			const double Lit_ = Clamp(1 - std::abs(Eased - I), 0, 1); if ((I == Pick) != (Pass == 1)) continue; const double Come = Ease((Since - Clamp(I - Eased + 3, 0, 9) * .028) / .36), Cx = Side + I * (W + Gap) - Push + (1 - Come) * 6 * U; if (Cx > S.Wide || Cx + W < 0) continue; S.Fade = In * Come; const double Lift = Lit_ * Lit_ * (3 - 2 * Lit_); if (At == Garage && On() == Bench::Fit) Dialed(S, C, I, Cx, Foot, Lift); else Card(S, C, I, Cx, Foot, Lift); Targets.push_back({Cx, Foot - Z.Y * U, Cx + W, Foot, At, Row, I}); if (At == Garage && On() == Bench::Fit && I == Pick) for (int D = 0; D < 2; D++) Targets.push_back({D ? Cx + W * .62 : Cx, Foot - 8 * U, D ? Cx + W : Cx + W * .38, Foot, At, Row, 1000 + I * 2 + D});
		}
		S.Fade = 1;
	}
}
