#include "Cabin/Trim.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <utility>

namespace Ride
{
	static constexpr unsigned Bit(TrimPart P) { return 1u << unsigned(P); }
	const std::vector<Hide>& Hides()
	{
		using enum TrimPart; static const std::vector<Hide> L = {
			{"Smooth leather", 0, .11, .62, .5, 0, 1, 0, -1, Bit(Main) | Bit(Insert) | Bit(Dash) | Bit(Wheel)}, {"Perforated leather", 1, .042, .4, .52, 0, 1, 0, -1, Bit(Main) | Bit(Insert) | Bit(Wheel)}, {"Suede", 2, .17, .3, .97, 0, 1.6, .7, -1, Bit(Main) | Bit(Insert) | Bit(Dash) | Bit(Wheel) | Bit(Roof)}, {"Cloth", 3, .052, .7, .92, 0, 1, .25, -1, Bit(Main) | Bit(Insert) | Bit(Roof)},
			{"Carbon fiber", 4, .02, .06, .34, .3, 1.25, 0, 0x2e2e30, Bit(Inlay)}, {"Brushed aluminum", 6, .13, .1, .34, .95, 1, 0, 0xb9bbbd, Bit(Inlay)}, {"Piano black", -1, 1, 0, .07, 0, 0, 0, 0x08080a, Bit(Inlay)}, {"Wood", 5, .3, .1, .3, 0, 1, 0, 0x6b4226, Bit(Inlay)},
			{"Carpet", 7, .085, .9, 1, 0, 1, .3, -1, Bit(Carpet)}, {"Webbing", 8, .045, .6, .62, 0, 1, .1, -1, Bit(Belts)}, {"Thread", 0, .05, .2, .6, 0, 1, 0, -1, Bit(Stitch)}}; return L;
	}
	std::vector<int> HidesFor(TrimPart P) { std::vector<int> L; for (size_t K = 0; K < Hides().size(); K++) if (Hides()[K].For & Bit(P)) L.push_back(int(K)); return L; }
	bool HasTrim(const std::string& Car, TrimPart P)
	{
		using enum TrimPart; static const std::vector<std::pair<std::string, unsigned>> Without = {{"svj", Bit(Belts)}, {"huracan", Bit(Belts)}, {"rx7", Bit(Inlay)}, {"nascar", Bit(Inlay) | Bit(Stitch)}, {"sp3", Bit(Roof)}, {"gt3r", ~0u}}; for (const auto& [Id, Not] : Without) if (Id == Car) return !(Not & Bit(P)); return true;
	}
	bool HasTrim(const std::string& Car) { return HasTrim(Car, TrimPart::Main); }
	TrimName TrimNameOf(const std::string& Car, TrimPart P)
	{
		using enum TrimPart; struct Other { const char* Car; TrimPart P; const char *Name, *Note; };
		static constexpr Other Others[] = {{"nascar", Main, "Seat", "Cloth on the race seat"}, {"nascar", Insert, "Steering column", "The pad under the wheel"}, {"nascar", Dash, "Dash", "The panel around the screens"}, {"nascar", Roof, "Cage and panels", "Roll cage, roof and sides"}, {"nascar", Carpet, "Floor", "Bare floor of the car"}, {"nascar", Belts, "Nets", "The net beside the seat"}, {"svj", Insert, "Accents", "Stripes on the seats and dash"}, {"svj", Roof, "Upper trim", "Pillars, header and rear wall"}, {"trackhawk", Insert, "Inserts", "Seat and door centers"}, {"nismo", Main, "Main leather", "Headrests, doors and rear seats"}};
		static constexpr const char* Usual[][2] = {{"Main leather", "Seats and door cards"}, {"Inserts", "Seat centers and accents"}, {"Dash", "Dashboard and door tops"}, {"Steering wheel", "The rim you hold"}, {"Carpet", "Floor and mats"}, {"Headliner", "Roof lining and pillars"}, {"Trim", "Inlays on the dash, doors and console"}, {"Seat belts", "The webbing"}, {"Stitching", "Thread and piping"}};
		for (const Other& O : Others) if (O.P == P && Car == O.Car) return {O.Name, O.Note}; return {Usual[size_t(P)][0], Usual[size_t(P)][1]};
	}
	bool bPainted(const std::string& Car, TrimPart P) { return Car == "nascar" && (P == TrimPart::Roof || P == TrimPart::Carpet || P == TrimPart::Dash); }

	const std::vector<TrimSet>& TrimSets()
	{
		static const std::vector<TrimSet> L = {
			{"blackout", "Blackout", "Black on black, down to the thread", {{{0x1b1b1d, 0}, {0x161617, 1}, {0x18181a, 0}, {0x161617, 0}, {0x121213, 8}, {0x1d1d1f, 2}, {0x08080a, 6}, {0x141415, 9}, {0x2b2b2e, 10}}}},
			{"ember", "Ember", "Black with hot red centers", {{{0x1a1a1c, 0}, {0x861d1b, 1}, {0x19191b, 0}, {0x17171a, 2}, {0x141415, 8}, {0x1b1b1d, 2}, {0x2e2e30, 4}, {0x8f1715, 9}, {0xb8201c, 10}}}},
			{"cognac", "Cognac", "Warm brown hides under a black dash", {{{0x6b452f, 0}, {0x634029, 1}, {0x1d1a19, 0}, {0x1c1a19, 0}, {0x1f1a17, 8}, {0x24201e, 2}, {0xb9bbbd, 5}, {0x1a1817, 9}, {0xbb9a76, 10}}}},
			{"cream", "Vanilla", "Cream leather, brown thread", {{{0xcfc5b2, 0}, {0xc9bfab, 1}, {0x3a2f28, 0}, {0x322823, 0}, {0x4a3f35, 8}, {0xc9c0b0, 2}, {0x6b4226, 7}, {0x2f251e, 9}, {0x7a5535, 10}}}},
			{"saddle", "Saddle Club", "Tan like a well-used saddle", {{{0x967558, 0}, {0x86664a, 1}, {0x2a2320, 0}, {0x2a2320, 0}, {0x3a2c22, 8}, {0x2c2724, 2}, {0x5a3620, 7}, {0x241f1c, 9}, {0xe6d3b3, 10}}}},
			{"merlot", "Merlot", "Deep red from edge to edge", {{{0x46181c, 0}, {0x3e1519, 1}, {0x1c1415, 0}, {0x1a1314, 0}, {0x2b0f12, 8}, {0x1c1718, 2}, {0x08080a, 6}, {0x1b1314, 9}, {0x7c3c40, 10}}}},
			{"harbor", "Harbor", "Navy with white thread", {{{0x26314a, 0}, {0xc9c6bd, 1}, {0x1b2438, 0}, {0x1a2234, 0}, {0x151d31, 8}, {0x1b2130, 2}, {0xb9bbbd, 5}, {0x182238, 9}, {0xe4e2da, 10}}}},
			{"pine", "Pine Ridge", "Forest green and tan", {{{0x24382c, 0}, {0x8d6c4e, 1}, {0x1a2a20, 0}, {0x1a221d, 0}, {0x17231b, 8}, {0x20261f, 2}, {0x5a3a22, 7}, {0x1a251e, 9}, {0xa88a66, 10}}}},
			{"domino", "Domino", "White leather around black centers", {{{0xdcdad4, 0}, {0x1a1a1c, 1}, {0x18181a, 0}, {0x18181a, 0}, {0x151516, 8}, {0x1c1c1e, 2}, {0x08080a, 6}, {0x161617, 9}, {0x2a2a2c, 10}}}},
			{"nightshift", "Night Shift", "Black suede, yellow stitch and belts", {{{0x202022, 2}, {0x1a1a1c, 2}, {0x1b1b1d, 2}, {0x18181a, 2}, {0x131314, 8}, {0x1d1d1f, 2}, {0x2e2e30, 4}, {0xb89a14, 9}, {0xe8c81e, 10}}}},
			{"pitlane", "Pit Lane", "Silver race cloth in black suede, red belts", {{{0x232326, 2}, {0x8b8d90, 3}, {0x1a1a1c, 2}, {0x18181a, 2}, {0x111112, 8}, {0x1a1a1c, 3}, {0x2e2e30, 4}, {0xb41713, 9}, {0xb8201c, 10}}}},
			{"qualifier", "Qualifier", "Blue race cloth, orange belts", {{{0x27406e, 2}, {0x16181d, 3}, {0x17191e, 2}, {0x15161a, 2}, {0x101115, 8}, {0x1a1c21, 2}, {0x2e2e30, 4}, {0xd9600f, 9}, {0xe8701a, 10}}}},
			{"slate", "Slate", "Cool grays, light over dark", {{{0x8b8d90, 0}, {0x55575b, 1}, {0x2a2b2e, 0}, {0x232427, 0}, {0x2a2b2e, 8}, {0x77797c, 2}, {0xb9bbbd, 5}, {0x2c2d30, 9}, {0xb9bbbd, 10}}}},
			{"tangerine", "Tangerine", "Bright orange on charcoal", {{{0x9a4a24, 0}, {0x1c1c1e, 2}, {0x1b1b1d, 0}, {0x18181a, 2}, {0x151516, 8}, {0x1e1e20, 2}, {0x2e2e30, 4}, {0x18181a, 9}, {0xc4622e, 10}}}},
			{"mocha", "Mocha", "Chocolate and milk", {{{0x45322a, 0}, {0xa8947d, 1}, {0x2c1e18, 0}, {0x2a1d17, 0}, {0x2b1f19, 8}, {0xa8927a, 2}, {0x4a2a18, 7}, {0x2a1f1a, 9}, {0xcbb092, 10}}}},
			{"arctic", "Arctic", "White suede and ice blue", {{{0xc4c8cc, 2}, {0xe0e1df, 0}, {0x24272b, 2}, {0x1e2023, 2}, {0x33373c, 8}, {0xb3b7bb, 2}, {0xb9bbbd, 5}, {0x27405e, 9}, {0x5da2cf, 10}}}}
		}; return L;
	}
	static Covered Sound(Covered C, TrimPart P) { const auto L = HidesFor(P); if (C.Ink < 0 || C.Ink > 0xffffff) return {-1, L[0]}; if (std::find(L.begin(), L.end(), C.Hide) == L.end()) C.Hide = L[0]; return C; }
	Trim Wearing(const std::string& Car, size_t Set) { Trim T; if (Set < TrimSets().size()) for (size_t P = 0; P < TrimParts; P++) if (HasTrim(Car, TrimPart(P))) T.Of[P] = Sound(TrimSets()[Set].Of[P], TrimPart(P)); return T; }
	int SetOn(const std::string& Car, const Trim& T)
	{
		const auto Same = [&](const Trim& O) { for (size_t P = 0; P < TrimParts; P++) if (HasTrim(Car, TrimPart(P)) && (O.Of[P].Ink != T.Of[P].Ink || (T.Of[P].Ink >= 0 && O.Of[P].Hide != T.Of[P].Hide))) return false; return true; };
		if (Same({})) return -1; for (size_t K = 0; K < TrimSets().size(); K++) if (Same(Wearing(Car, K))) return int(K); return -2;
	}
	// Nine times a colour and the letter of its material, or one dash.
	std::string Trim::Text() const { std::string S; char B[12]; for (const Covered& C : Of) if (C.Ink < 0) S += '-'; else { std::snprintf(B, sizeof B, "%06x%c", unsigned(C.Ink) & 0xffffffu, 'a' + C.Hide); S += B; } return S; }
	Trim Trim::From(const std::string& T)
	{
		Trim Out; size_t At = 0; for (size_t P = 0; P < TrimParts && At < T.size(); P++) { if (T[At] == '-') { At++; continue; } if (At + 7 > T.size()) break; Covered C; C.Ink = 0; for (size_t K = 0; K < 6; K++) { const char H = T[At + K]; const int V = H >= '0' && H <= '9' ? H - '0' : H >= 'a' && H <= 'f' ? H - 'a' + 10 : -1; if (V < 0) return {}; C.Ink = C.Ink * 16 + V; } C.Hide = T[At + 6] - 'a'; Out.Of[P] = Sound(C, TrimPart(P)); At += 7; } return Out;
	}
	const std::vector<uint32_t>& HideInks()
	{
		static const std::vector<uint32_t> L = [] { std::vector<uint32_t> Q; const auto C = [](uint32_t V, int At) { return int(V >> At & 255); }; const auto Put = [&](uint32_t V) { for (const uint32_t O : Q) if (std::abs(C(O, 16) - C(V, 16)) + std::abs(C(O, 8) - C(V, 8)) + std::abs(C(O, 0) - C(V, 0)) <= 26) return; Q.push_back(V); }; // of two that look nearly the same only the first
			for (const uint32_t V : {0x141415u, 0x55575bu, 0xb9bbbdu, 0xe0e1dfu, 0xcfc5b2u, 0x967558u, 0x6b452fu, 0x3a2c22u, 0x46181cu, 0xa3201cu, 0xc4622eu, 0xd9b21cu, 0x24382cu, 0x2f6b4au, 0x26314au, 0x2a5caau, 0x5da2cfu, 0x5a3a78u, 0x8b8d90u, 0x861d1bu, 0xb0846bu, 0x7b2f45u, 0x1d5c63u, 0xe8c81eu, 0xe8701au, 0xa8947du, 0x8d7a5au, 0x3b5f8au}) Put(V);
			std::stable_sort(Q.begin(), Q.end(), [&](uint32_t A, uint32_t B) { const auto Light = [&](uint32_t V) { return C(V, 16) * .3 + C(V, 8) * .59 + C(V, 0) * .11; }; return Light(A) < Light(B); }); return Q; }(); return L;
	}
	TrimNumbers NumbersOf(const std::string& Car, const Trim& T)
	{
		TrimNumbers N; const auto Lit = [](int V) { const double C = (V & 255) / 255.; return float(C <= .04045 ? C / 12.92 : std::pow((C + .055) / 1.055, 2.4)); };
		for (size_t P = 0; P < TrimParts; P++) { N.Feel[P] = {-1, 1, 0, .5f}; const Covered C = Sound(T.Of[P], TrimPart(P)); if (C.Ink < 0 || !HasTrim(Car, TrimPart(P))) continue; const Hide& M = Hides()[size_t(C.Hide)]; N.Tone[P] = {Lit(C.Ink >> 16), Lit(C.Ink >> 8), Lit(C.Ink), 1}; const bool bFlat = bPainted(Car, TrimPart(P)); N.Feel[P] = bFlat ? std::array<float, 4>{-1, 1, 0, .42f} : std::array<float, 4>{float(M.Weave), float(M.Tile), float(M.Bump), float(M.Rough)}; if (!bFlat) N.More[P] = {float(M.Metal), float(M.Tone * .5), float(M.Sheen), 0}; } return N;
	}
}
