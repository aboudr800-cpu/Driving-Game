#include "Homes/Home.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <sstream>
#include "Customs/Customs.h"
#include "Net/Wire.h"

namespace Ride::Homes
{
	const char* NameOf(Kind K) { static constexpr const char* N[] = {"Glass house", "Penthouse", "Track estate", "Custom shop"}; return N[size_t(K) % 4]; }
	const char* IdOf(Kind K) { static constexpr const char* N[] = {"glass", "tower", "estate", "shop"}; return N[size_t(K) % 4]; } double PriceOf(Kind K) { return K == Kind::Shop ? Customs::Opening : 0; } double GarageOf(Kind K) { return K == Kind::Glass ? -5.4 : K == Kind::Tower ? 100 : .02; }
	const char* NameOf(Stand S) { static constexpr const char* N[] = {"On the floor", "Lift", "Turntable", "Lit stage"}; return N[size_t(S) % 4]; }

	struct PartIs { const char *Id, *Name; std::vector<Choice> All; };
	static const std::array<PartIs, size_t(Part::Count)>& Parts()
	{
		// Every one of these is a scanned or real material: warm and calm ones first, loud ones last.
		static const std::array<PartIs, size_t(Part::Count)> P{{
			{"walls", "Walls", {{"travertine", "Travertine slabs"}, {"plaster", "White plaster"}, {"greige", "Warm gray plaster"}, {"concrete", "Smooth concrete"}, {"oak", "Oak panels"}, {"walnut", "Walnut panels"}, {"graphite", "Graphite"}, {"olive", "Deep olive"}, {"navy", "Midnight blue"}}},
			{"floor", "Floor", {{"limestone", "Limestone"}, {"oak", "Wide oak boards"}, {"herringbone", "Oak herringbone"}, {"walnut", "Walnut boards"}, {"concrete", "Polished concrete"}, {"marble", "White marble"}, {"blackmarble", "Black marble"}, {"terrazzo", "Terrazzo"}}},
			{"ceiling", "Ceiling", {{"wood", "Wood"}, {"white", "White"}, {"concrete", "Bare concrete"}, {"black", "Black"}, {"slats", "Wood slats"}, {"stars", "Starlight"}}},
			{"feature", "Big wall", {{"stone", "Lit stone"}, {"slats", "Lit wood slats"}, {"onyx", "Glowing onyx"}, {"marble", "Matched marble"}, {"bookshelf", "Book wall"}, {"moss", "Living moss"}, {"aquarium", "Aquarium"}}},
			{"counter", "Kitchen stone", {{"calacatta", "Calacatta marble"}, {"travertine", "Travertine"}, {"nero", "Black marble"}, {"green", "Green marble"}, {"concrete", "Concrete"}, {"steel", "Brushed steel"}}},
			{"wood", "Cabinets", {{"walnut", "Walnut"}, {"oak", "Oak"}, {"smoked", "Smoked oak"}, {"ash", "Black ash"}, {"white", "Matte white"}, {"graphite", "Matte graphite"}}},
			{"sofa", "Sofas", {{"linen", "Natural linen"}, {"cognac", "Cognac leather"}, {"black", "Black leather"}, {"cream", "Cream boucle"}, {"gray", "Gray wool"}, {"green", "Green velvet"}, {"red", "Racing red leather"}}},
			{"chairs", "Chairs", {{"lounge", "Leather lounge chairs"}, {"shell", "Shell chairs"}, {"wire", "Wire chairs"}, {"bucket", "Racing seats on stands"}}},
			{"rug", "Rug", {{"wool", "Thick wool"}, {"none", "No rug"}, {"silk", "Silver silk"}, {"persian", "Persian"}, {"lines", "Black and white lines"}, {"track", "Race track"}}},
			{"curtains", "Windows", {{"open", "Nothing in the way"}, {"sheer", "Sheer curtains"}, {"linen", "Linen curtains"}, {"blinds", "Wooden blinds"}, {"dim", "Glass that darkens"}}},
			{"art", "Pictures", {{"abstract", "Abstract paintings"}, {"photos", "My own photos"}, {"cars", "Car blueprints"}, {"black", "Black and white photos"}, {"neon", "Neon signs"}, {"none", "Bare walls"}}},
			{"fire", "Fireplace", {{"long", "Long gas fire"}, {"hanging", "Hanging stove"}, {"stone", "Open stone fireplace"}, {"none", "None"}}},
			{"plants", "Plants", {{"few", "A few"}, {"many", "A lot"}, {"olive", "Olive trees"}, {"palms", "Palms"}, {"none", "None"}}},
			{"front", "Outside", {{"stone", "Travertine and glass"}, {"white", "White and glass"}, {"dark", "Dark metal and glass"}, {"wood", "Cedar and glass"}, {"concrete", "Concrete and glass"}}},
			{"garden", "Garden", {{"olive", "Olive trees and gravel"}, {"lawn", "Lawn and hedges"}, {"desert", "Desert plants"}, {"palms", "Palms"}, {"japan", "Japanese garden"}}},
			{"pool", "Pool", {{"clear", "Clear, warm lights"}, {"blue", "Blue lights"}, {"dark", "Dark stone"}, {"color", "Changing colors"}}},
			{"gfloor", "Garage floor", {{"epoxy", "Gloss gray epoxy"}, {"black", "Gloss black"}, {"white", "Gloss white"}, {"concrete", "Polished concrete"}, {"checker", "Black and white tiles"}, {"walnut", "Walnut boards"}, {"marble", "Marble"}, {"asphalt", "Asphalt with lines"}}},
			{"gwalls", "Garage walls", {{"concrete", "Concrete"}, {"stone", "Lit stone"}, {"black", "Black panels"}, {"white", "White panels"}, {"slats", "Wood slats"}, {"glass", "Glass to the house"}, {"plaster", "Raw plaster"}}},
			{"glights", "Garage lights", {{"softbox", "Soft panel over every car"}, {"hexagons", "Hexagons"}, {"lines", "Long lines"}, {"rings", "Rings"}, {"spots", "Museum spots"}, {"tubes", "Workshop tubes"}, {"runway", "Runway in the floor"}}},
			{"gdoor", "Garage door", {{"glass", "Glass"}, {"black", "Black metal"}, {"wood", "Wood"}, {"hidden", "Hidden in the wall"}}},
			{"bench", "Workshop", {{"steel", "Steel cabinets"}, {"black", "Black cabinets"}, {"red", "Red tool chests"}, {"engine", "Engine on a stand"}, {"wheels", "Wall of wheels"}, {"none", "None"}}},
			{"lounge", "Garage lounge", {{"leather", "Leather sofas and a bar"}, {"simulator", "Race simulators"}, {"pool", "Pool table"}, {"arcade", "Arcade machines"}, {"trophies", "Trophy wall"}, {"none", "None"}}},
			{"sign", "Sign", {{"name", "The house's name, lit"}, {"neon", "The house's name in neon"}, {"route", "Road signs"}, {"none", "None"}}}}};
		return P;
	}
	const char* NameOf(Part P) { return Parts()[size_t(P)].Name; } const char* IdOf(Part P) { return Parts()[size_t(P)].Id; } bool InGarage(Part P) { return P >= Part::GarageFloor; } const std::vector<Choice>& ChoicesOf(Part P) { return Parts()[size_t(P)].All; }
	bool Has(Kind K, Part P) { if (K == Kind::Shop) return P != Part::Feature && P != Part::Curtains && P != Part::Fire && P != Part::Garden && P != Part::Pool; return K != Kind::Tower || (P != Part::Garden && P != Part::Front && P != Part::GarageDoor); } // up in a tower: the terrace has a pool, the cars come by elevator
	static int Find(Part P, const std::string& Id) { const auto& A = ChoicesOf(P); for (size_t I = 0; I < A.size(); I++) if (Id == A[I].Id) return int(I); return -1; }

	// ---- looks
	static Look Made(const char* Of, Glow House, Glow Garage) // "walls=oak floor=marble ...", the rest stays the first choice
	{
		Look L; L.House = House; L.Garage = Garage; std::istringstream In(Of); for (std::string W; In >> W;) { const size_t E = W.find('='); for (size_t P = 0; P < L.Of.size(); P++) if (W.compare(0, E, IdOf(Part(P))) == 0) if (const int C = Find(Part(P), W.substr(E + 1)); C >= 0) L.Of[P] = uint8_t(C); } return L;
	}
	const std::vector<Theme>& Themes()
	{
		static const std::vector<Theme> All{
			{"coast", "Coast", "Travertine, linen and evening sun", Made("", {.35, .8, -1}, {.55, .9, -1})},
			{"gallery", "Gallery", "White rooms, and the cars are the pictures", Made("walls=plaster floor=concrete ceiling=white feature=marble counter=calacatta wood=white sofa=cream chairs=shell rug=none art=photos fire=none plants=none front=white garden=lawn gfloor=white gwalls=white glights=spots gdoor=glass bench=none lounge=leather", {.6, .9, -1}, {.75, 1, -1})},
			{"midnight", "Midnight", "Black stone, low light, city outside", Made("walls=graphite floor=blackmarble ceiling=black feature=onyx counter=nero wood=ash sofa=black rug=silk curtains=dim art=neon front=dark garden=palms pool=blue gfloor=black gwalls=black glights=hexagons gdoor=black bench=black lounge=simulator sign=neon", {.2, .45, -1}, {.8, .7, -1})},
			{"heritage", "Heritage", "Walnut, cognac leather and old racing", Made("walls=walnut floor=herringbone feature=bookshelf counter=green wood=walnut sofa=cognac rug=persian curtains=linen art=black fire=stone front=wood gfloor=checker gwalls=slats glights=rings gdoor=wood bench=red lounge=trophies sign=route", {.2, .65, -1}, {.35, .8, -1})},
			{"works", "Works", "A race shop one can live in", Made("walls=concrete floor=concrete ceiling=concrete feature=slats counter=steel wood=graphite sofa=red chairs=bucket rug=track art=cars fire=none plants=none front=concrete garden=desert pool=dark gfloor=epoxy gwalls=concrete glights=tubes gdoor=black bench=engine lounge=arcade", {.6, .85, -1}, {.8, 1, -1})},
			{"garden", "Garden", "Oak, moss and a lot of green", Made("walls=greige floor=oak ceiling=slats feature=moss counter=travertine wood=oak sofa=linen rug=wool curtains=sheer fire=hanging plants=many front=wood garden=japan gfloor=concrete gwalls=slats glights=lines gdoor=wood bench=none lounge=pool", {.4, .75, -1}, {.5, .85, -1})}};
		return All;
	}
	Look Surprise(const std::function<uint32_t()>& Luck)
	{
		// One look as the ground, a second one lends whole groups that belong together, and the light is anybody's.
		const auto& T = Themes(); const auto Any = [&](size_t N) { return size_t(Luck() % uint32_t(N)); }; const size_t A = Any(T.size()), B = (A + 1 + Any(T.size() - 1)) % T.size(); Look L = T[A].Is;
		static const std::vector<std::vector<Part>> Groups{{Part::Walls, Part::Ceiling, Part::Feature}, {Part::Floor, Part::Rug}, {Part::Counter, Part::Wood}, {Part::Sofa, Part::Chairs}, {Part::Front, Part::Garden}, {Part::Pool}, {Part::Art, Part::Fire, Part::Plants}, {Part::GarageFloor, Part::GarageWalls}, {Part::GarageLights}, {Part::Bench}, {Part::Lounge}, {Part::Sign}};
		for (const auto& G : Groups) if (Any(100) < 40) for (const Part P : G) L.Of[size_t(P)] = T[B].Is.Of[size_t(P)]; if (Any(100) < 25) L.Garage.Tint = int(Any(24)) * 15; L.House.Warm = .2 + .05 * double(Any(9)); return L;
	}

	// ---- the garage
	const std::vector<Spot>& SpotsOf(Kind K)
	{
		static const auto Row = [](std::vector<Spot>& To, double X, double Z, double Step, int Many, double Yaw, bool bLift) { for (int I = 0; I < Many; I++) To.push_back({X + I * Step, Z, Yaw, bLift, false}); };
		static const std::array<std::vector<Spot>, 4> All = [] {
			std::array<std::vector<Spot>, 4> A; std::vector<Spot>& G = A[0]; G.push_back({3.4, 1.6, .6, false, true}); Row(G, -17.4, -3.9, 4, 3, 3.1416, true); Row(G, -17.4, 8.9, 4, 5, 0, true); // the glass house: the turntable first. As in tools/unreal/houses/plan.py, which Tests/Places holds against this
			std::vector<Spot>& T = A[1]; T.push_back({18, -1.6, .6, false, true}); Row(T, 2.6, 6.1, 4, 5, 0, true); T.push_back({3.4, 1.2, -1.5708, false, false}); T.push_back({3.4, -5.6, -1.5708, false, false});
			std::vector<Spot>& E = A[2]; const auto Bay = [](int I) { return -25.75 + (I + .5) * 5.9375; }; E.push_back({Bay(2), 5.2, .6, false, true}); E.push_back({Bay(6), 5.2, -.6, false, true}); for (const int I : {0, 1, 7, 5}) E.push_back({Bay(I), 5.7, 3.1416, false, false}); Row(E, -23.6, -5.6, 3.6, 7, 3.1416, true); Row(E, 9.4, -4.6, 5, 2, 3.1416, true); E.push_back({18.9, -4.4, 3.1416, false, false});
			std::vector<Spot>& S = A[3]; S.push_back({-2.2, 7.2, .6, false, true}); Row(S, 4.6, 9.6, 4.3, 2, 2.79, false); Row(S, -6, -11.4, 4.4, 2, 3.1416, true); for (const double X : {2.95, 8.4, 14.5}) S.push_back({X, -11.4, 3.1416, false, false}); return A; }(); // the shop: the turntable and two more in the showroom, two lifts, the dyno, the paint booth, the bay with the lights
		return All[size_t(K) % 4];
	}
	bool Home::Fits(int Nr, Stand S) const { const auto& A = SpotsOf(Is); return Nr >= 0 && Nr < int(A.size()) && (S == Stand::Lift ? A[size_t(Nr)].bCanLift : S == Stand::Turntable ? A[size_t(Nr)].bCanTurn : S < Stand::Count); }
	const std::vector<ShopLogo>& Logos() { static const std::vector<ShopLogo> L{{"No logo"}, {"Bolt"}, {"Piston"}, {"Wheel"}, {"Wrenches"}, {"Turbo"}, {"Wings"}, {"Crown"}, {"Flame"}, {"Racing shield"}, {"Checkered flag"}, {"Rev counter"}, {"Coupe"}}; return L; }
	const std::vector<Homes::SignInk>& SignInks() { static const std::vector<Homes::SignInk> L{{"White", 0xf2f2ee}, {"Orange", 0xff6b1a}, {"Red", 0xd8202a}, {"Gold", 0xd9a53a}, {"Yellow", 0xf3d21b}, {"Green", 0x37c06a}, {"Ice blue", 0x5cc4ff}, {"Blue", 0x2f63e0}, {"Pink", 0xf04b9a}, {"Silver", 0xb4b8bd}}; return L; }
	Home Home::New(Kind K)
	{
		Home H; H.Is = K; H.Name = NameOf(K); H.Done = Themes()[K == Kind::Glass ? 0 : K == Kind::Tower ? 2 : K == Kind::Shop ? 4 : 1].Is; H.Garage.resize(SpotsOf(K).size()); for (size_t I = 0; I < H.Garage.size(); I++) if (SpotsOf(K)[I].bCanTurn) { H.Garage[I].On = Stand::Turntable; H.Garage[I].Turn = 1; } return H;
	}
	void Home::Set(Part P, int C) { if (P < Part::Count && Has(Is, P) && C >= 0 && C < int(ChoicesOf(P).size())) Done.Of[size_t(P)] = uint8_t(C); }
	void Home::Wear(const Theme& T) { Done = T.Is; }

	// ---- friends
	uint8_t Rights::For(PeerId Who) const { const auto I = Of.find(Who); const uint8_t R = I == Of.end() ? All : I->second; return R & uint8_t(May::Visit) ? R : 0; }
	bool Rights::Can(PeerId Who, May What) const { return (For(Who) & uint8_t(What)) != 0; }
	static uint8_t With(uint8_t R, May What, bool bYes) { return bYes ? R | uint8_t(What) | uint8_t(May::Visit) : What == May::Visit ? 0 : R & uint8_t(~uint8_t(What)); } // whoever may drive may come in, and whoever may not come in may do nothing
	void Rights::Set(PeerId Who, May What, bool bYes) { const uint8_t R = With(For(Who), What, bYes); if (R == All) Of.erase(Who); else if (Of.count(Who) || Of.size() < 200) Of[Who] = R; }
	void Rights::SetAll(May What, bool bYes) { All = With(All, What, bYes); std::erase_if(Of, [this](const auto& O) { return O.second == All; }); }

	// ---- all of them
	Home* Estate::Find(Kind K) { for (Home& H : Mine) if (H.Is == K) return &H; return nullptr; } const Home* Estate::Find(Kind K) const { for (const Home& H : Mine) if (H.Is == K) return &H; return nullptr; }
	Home* Estate::Buy(Kind K) { if (K >= Kind::Count || Find(K)) return nullptr; Mine.reserve(size_t(Kind::Count)); Mine.push_back(Home::New(K)); Mine.back().Won = Won; return &Mine.back(); }
	std::optional<Estate::Place> Estate::Where(const std::string& Car) const { if (!Car.empty()) for (const Home& H : Mine) for (size_t I = 0; I < H.Garage.size(); I++) { if (H.Garage[I].Car == Car) return Place{H.Is, int(I), false}; if (H.Garage[I].Under == Car) return Place{H.Is, int(I), true}; } return std::nullopt; }
	static std::string* CarAt(Estate& E, const Estate::Place& P) { Home* const H = E.Find(P.Is); if (!H || P.Spot < 0 || P.Spot >= int(H->Garage.size())) return nullptr; Parked& G = H->Garage[size_t(P.Spot)]; return !P.bUnder ? &G.Car : G.On == Stand::Lift ? &G.Under : nullptr; }
	static bool IsName(const std::string& S) { return !S.empty() && S.size() < 40 && std::all_of(S.begin(), S.end(), [](char C) { return (C >= 'a' && C <= 'z') || (C >= 'A' && C <= 'Z') || (C >= '0' && C <= '9') || C == '_' || C == '-'; }); }
	bool Estate::Put(const std::string& Car, Place To)
	{
		std::string* const There = CarAt(*this, To); if (!There || !IsName(Car)) return false; if (*There == Car) return true; const auto From = Where(Car); std::string Was = std::move(*There); *There = Car; if (From) *CarAt(*this, *From) = std::move(Was); if (To.bUnder) Find(To.Is)->Garage[size_t(To.Spot)].Up = 1; return true; // they change places; without a place to go back to, the other one is put away
	}
	bool Estate::Take(const std::string& Car) { const auto P = Where(Car); if (!P) return false; CarAt(*this, *P)->clear(); return true; }
	int Estate::Free(Kind K) const { int N = 0; if (const Home* H = Find(K)) for (const Parked& P : H->Garage) N += P.Car.empty() + (P.On == Stand::Lift && P.Under.empty()); return N; }
	int Estate::Fill(Kind K, const std::vector<std::string>& Cars)
	{
		Home* const H = Find(K); if (!H) return 0; int Got = 0; for (const std::string& C : Cars) { if (!IsName(C) || Where(C)) continue; std::string* At = nullptr; Parked* Over = nullptr; for (Parked& P : H->Garage) if (P.Car.empty()) { At = &P.Car; break; } if (!At) for (Parked& P : H->Garage) if (P.On == Stand::Lift && P.Under.empty()) { At = &P.Under; Over = &P; break; } if (!At) break; if (Over) Over->Up = 1; *At = C; Got++; } return Got;
	}
	bool Estate::Raise(Kind K, int Nr, double To) { Home* const H = Find(K); if (!H || Nr < 0 || Nr >= int(H->Garage.size())) return false; Parked& P = H->Garage[size_t(Nr)]; if (P.On != Stand::Lift || !std::isfinite(To) || (!P.Under.empty() && To < 1)) return false; P.Up = Clamp(To, 0, 1); return true; }
	bool Estate::Stands(Kind K, int Nr, Stand On) { Home* const H = Find(K); if (!H || !H->Fits(Nr, On)) return false; Parked& P = H->Garage[size_t(Nr)]; if (P.On == On) return true; if (!P.Under.empty()) return false; P.On = On; P.Up = 0; P.Turn = On == Stand::Turntable ? 1 : 0; return true; }

	// What is read is put right: a car twice, a stand where there cannot be one, a lift that would come down on a car.
	static void Mend(Home& H)
	{
		if (H.Logo < 0 || H.Logo >= int(Logos().size())) H.Logo = 1; if (H.LogoInk < 0 || H.LogoInk >= int(SignInks().size())) H.LogoInk = 0; if (H.Callers.size() > 4) H.Callers.resize(4); for (Caller& C : H.Callers) { if (!IsName(C.Car)) C.Car.clear(); if (C.Place > 1) C.Place = 255; }
		H.Garage.resize(SpotsOf(H.Is).size()); for (size_t P = 0; P < H.Done.Of.size(); P++) if (H.Done.Of[P] >= ChoicesOf(Part(P)).size()) H.Done.Of[P] = 0; H.Lot = std::clamp(H.Lot, 0, Lots::Each - 1); H.Name = CleanName(H.Name); if (H.Name.empty()) H.Name = NameOf(H.Is);
		for (Glow* G : {&H.Done.House, &H.Done.Garage}) { G->Warm = std::isfinite(G->Warm) ? Clamp(G->Warm, 0, 1) : .5; G->Bright = std::isfinite(G->Bright) ? Clamp(G->Bright, .05, 1) : .8; G->Tint = G->Tint < 0 ? -1 : G->Tint % 360; }
		for (size_t I = 0; I < H.Garage.size(); I++) { Parked& P = H.Garage[I]; if (!H.Fits(int(I), P.On)) P.On = Stand::Floor; if (!IsName(P.Car)) P.Car.clear(); if (P.On != Stand::Lift || !IsName(P.Under)) P.Under.clear(); P.Up = P.On != Stand::Lift || !std::isfinite(P.Up) ? 0 : P.Under.empty() ? Clamp(P.Up, 0, 1) : 1; P.Turn = P.On == Stand::Turntable && std::isfinite(P.Turn) ? Clamp(P.Turn, -4, 4) : 0; P.Light = P.Light < 0 ? -1 : P.Light % 360; }
		for (std::string& F : H.Photos) if (F.size() > 60 || F.find_first_of("/\\:\n") != std::string::npos || F.find("..") != std::string::npos) F.clear(); // a picture's own name, never a way to somewhere else
	}
	int Estate::Add(Feat F, double Is, const std::string& Car, int Today) { const Feats Were = Won; const int N = Won.Add(F, Is, Car, Today); if (!(Won == Were)) for (Home& H : Mine) H.Won = Won; return N; }
	std::string Estate::Text() const
	{
		std::ostringstream O; O << Won.Text(); for (const Home& H : Mine)
		{
			O << "home " << int(H.Is) << ' ' << H.Lot << ' ' << H.Name << "\n"; if (H.Is == Kind::Shop) O << "mark " << H.Logo << ' ' << H.LogoInk << ' ' << int(H.bFrames) << "\n"; for (size_t P = 0; P < H.Done.Of.size(); P++) O << "part " << IdOf(Part(P)) << ' ' << ChoicesOf(Part(P))[H.Done.Of[P]].Id << "\n";
			for (const auto& [W, G] : {std::pair{"house", &H.Done.House}, std::pair{"garage", &H.Done.Garage}}) O << "light " << W << ' ' << G->Warm << ' ' << G->Bright << ' ' << G->Tint << "\n";
			for (size_t I = 0; I < H.Garage.size(); I++) { const Parked& P = H.Garage[I]; O << "spot " << I << ' ' << (P.Car.empty() ? "." : P.Car) << ' ' << int(P.On) << ' ' << P.Up << ' ' << P.Turn << ' ' << P.Light << ' ' << int(P.bPlate) << ' ' << int(P.bHoodUp) << ' ' << (P.Under.empty() ? "." : P.Under) << "\n"; }
			for (size_t I = 0; I < H.Photos.size(); I++) if (!H.Photos[I].empty()) O << "photo " << I << ' ' << H.Photos[I] << "\n"; O << "all " << int(H.Friends.All) << "\n"; for (const auto& [Who, R] : H.Friends.Of) O << "friend " << Who << ' ' << int(R) << "\n";
		}
		return O.str();
	}
	void Estate::Read(const std::string& From)
	{
		Mine.clear(); Won = Feats(); Home* H = nullptr; std::istringstream All(From); for (std::string Row; std::getline(All, Row);)
		{
			std::istringstream In(Row); std::string W; In >> W; if (W == "feat") { Won.Read(Row); continue; } if (W == "home") { int K = -1, L = 0; H = nullptr; if (In >> K >> L && K >= 0 && K < int(Kind::Count)) { H = Buy(Kind(K)); if (H) { H->Lot = L; std::getline(In >> std::ws, H->Name); } } continue; } if (!H) continue;
			if (W == "part") { std::string P, C; In >> P >> C; for (size_t I = 0; I < H->Done.Of.size(); I++) if (P == IdOf(Part(I))) if (const int N = Homes::Find(Part(I), C); N >= 0) H->Done.Of[I] = uint8_t(N); }
			else if (W == "mark") { int A, B, C; if (In >> A >> B >> C) { H->Logo = A; H->LogoInk = B; H->bFrames = C != 0; } }
			else if (W == "light") { std::string Of; Glow G; if (In >> Of >> G.Warm >> G.Bright >> G.Tint) (Of == "garage" ? H->Done.Garage : H->Done.House) = G; }
			else if (W == "spot") { size_t I; Parked P; int S, Pl, Ho; if (In >> I >> P.Car >> S >> P.Up >> P.Turn >> P.Light >> Pl >> Ho >> P.Under && I < H->Garage.size() && S >= 0 && S < int(Stand::Count)) { P.On = Stand(S); P.bPlate = Pl != 0; P.bHoodUp = Ho != 0; H->Garage[I] = P; } }
			else if (W == "photo") { size_t I; std::string F; if (In >> I && std::getline(In >> std::ws, F) && I < H->Photos.size()) H->Photos[I] = F; } else if (W == "all") { int R; if (In >> R) H->Friends.All = uint8_t(R & 7); } else if (W == "friend") { PeerId Who; int R; if (In >> Who >> R && H->Friends.Of.size() < 200) H->Friends.Of[Who] = uint8_t(R & 7); }
		}
		for (Home& M : Mine) M.Won = Won; std::vector<std::string> Seen; const auto Once = [&](std::string& C) { if (C.empty()) return; if (std::find(Seen.begin(), Seen.end(), C) != Seen.end()) C.clear(); else Seen.push_back(C); }; for (Home& M : Mine) { Mend(M); for (Parked& P : M.Garage) { Once(P.Car); Once(P.Under); } }
	}

	// ---- told to friends
	std::vector<uint8_t> Pack(const Home& H, PeerId For)
	{
		Packer P(Mail::Home); P.Whole(uint64_t(H.Is), 1); P.Whole(uint64_t(H.Lot), 1); P.Whole(H.Friends.For(For), 1); P.Text(H.Name, 60); for (const uint8_t C : H.Done.Of) P.Whole(C, 1); for (const Glow* G : {&H.Done.House, &H.Done.Garage}) { P.Part(G->Warm); P.Part(G->Bright); P.Whole(uint64_t(G->Tint + 1), 2); }
		P.Whole(H.Garage.size(), 1); for (const Parked& G : H.Garage) { P.Text(G.Car, 40); P.Whole(uint64_t(G.On) | uint64_t(G.bPlate) << 4 | uint64_t(G.bHoodUp) << 5, 1); P.Part(G.Up); P.Num(G.Turn, .05, 1); P.Whole(uint64_t(G.Light + 1), 2); P.Text(G.Under, 40); } H.Won.Pack(P);
		if (H.Is == Kind::Shop) { P.Whole(uint64_t(H.Logo), 1); P.Whole(uint64_t(H.LogoInk), 1); P.Whole(std::min<size_t>(H.Callers.size(), 4), 1); for (size_t K = 0; K < H.Callers.size() && K < 4; K++) { const Caller& C = H.Callers[K]; P.Whole(C.Seed, 4); P.Text(C.Who, 24); P.Text(C.Car, 40); P.Text(C.Wears, 1500); P.Whole(C.Place, 1); P.Whole(uint64_t(C.bGirl) | uint64_t(C.bDone) << 1, 1); } } return std::move(P.B);
	}
	std::optional<Heard> Unpack(std::span<const uint8_t> From)
	{
		if (From.empty() || From[0] != uint8_t(Mail::Home)) return std::nullopt; Reader R(From); const uint64_t K = R.Whole(1); if (K >= uint64_t(Kind::Count)) return std::nullopt; Heard N; N.Is = Home::New(Kind(K)); Home& H = N.Is; H.Lot = int(R.Whole(1)); N.MayDo = uint8_t(R.Whole(1) & 7); H.Name = R.Text(60); for (uint8_t& C : H.Done.Of) C = uint8_t(R.Whole(1));
		for (Glow* G : {&H.Done.House, &H.Done.Garage}) { G->Warm = R.Part(); G->Bright = R.Part(); G->Tint = int(R.Whole(2)) - 1; } if (R.Whole(1) != H.Garage.size()) return std::nullopt;
		for (Parked& G : H.Garage) { G.Car = R.Text(40); const uint64_t B = R.Whole(1); G.On = Stand(std::min<uint64_t>(B & 15, uint64_t(Stand::Count) - 1)); G.bPlate = B & 16; G.bHoodUp = B & 32; G.Up = R.Part(); G.Turn = R.Num(.05, 1); G.Light = int(R.Whole(2)) - 1; G.Under = R.Text(40); }
		H.Won.Unpack(R); if (H.Is == Kind::Shop) { H.Logo = int(R.Whole(1)); H.LogoInk = int(R.Whole(1)); for (uint64_t M = std::min<uint64_t>(R.Whole(1), 4); M > 0 && R.bGood; M--) { Caller C; C.Seed = uint32_t(R.Whole(4)); C.Who = R.Text(24); C.Car = R.Text(40); C.Wears = R.Text(1500); C.Place = uint8_t(R.Whole(1)); const uint64_t B = R.Whole(1); C.bGirl = B & 1; C.bDone = B & 2; H.Callers.push_back(std::move(C)); } }
		if (!R.Done()) return std::nullopt; Mend(H); return N;
	}

	// ---- lots
	int Lots::Of(PeerId Who, Kind K) const { if (Who && K < Kind::Count) for (int I = 0; I < Each; I++) if (Owner[size_t(K)][size_t(I)] == Who) return I; return -1; }
	std::optional<PeerId> Lots::At(Kind K, int L) const { if (K >= Kind::Count || L < 0 || L >= Each || !Owner[size_t(K)][size_t(L)]) return std::nullopt; return Owner[size_t(K)][size_t(L)]; }
	int Lots::Ask(PeerId Who, Kind K, int Like)
	{
		if (!Who || K >= Kind::Count) return -1; auto& O = Owner[size_t(K)]; const int Had = Of(Who, K); Like = std::clamp(Like, 0, Each - 1); int Best = -1; for (int I = 0; I < Each; I++) if ((!O[size_t(I)] || I == Had) && (Best < 0 || std::abs(I - Like) < std::abs(Best - Like))) Best = I; if (Best < 0) return -1;
		if (Had >= 0) O[size_t(Had)] = 0; O[size_t(Best)] = Who; return Best; // the nearest free one to what they like: neighbors stay neighbors
	}
	void Lots::Left(PeerId Who) { for (auto& O : Owner) for (PeerId& P : O) if (P == Who) P = 0; }
}
