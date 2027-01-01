#include "World/RidePlants.h"
#include "World/RideLitter.h"

namespace Ride
{
	// Each kind has a grid of its own, whose squares fit a cell of 64 m exactly, and at most one stands in each square. So a cell never has to know what its neighbours hold.
	static constexpr std::array<int, PlantKinds> Across = {10, 16, 20, 40, 20, 12, 12, 64, 24, 114, 50, 80};
	static double Luck(Plant P, int64_t I, int64_t J, int Nr) { uint64_t H = uint64_t(I) * 0x9E3779B97F4A7C15ull ^ uint64_t(J) * 0xC2B2AE3D27D4EB4Full ^ (uint64_t(P) * 16 + uint64_t(Nr) + 1) * 0x165667B19E3779F9ull; H ^= H >> 30; H *= 0xBF58476D1CE4E5B9ull; H ^= H >> 27; H *= 0x94D049BB133111EBull; H ^= H >> 31; return double(H >> 11) / 9007199254740992.0; }
	static bool IsTree(Plant P) { return P == Plant::Old || P == Plant::Tree; }

	double RidePlants::Woods(double X, double Z) const
	{
		const double H = Map.Land(X, Z), Gx = (Map.Land(X + 9, Z) - Map.Land(X - 9, Z)) / 18, Gz = (Map.Land(X, Z + 9) - Map.Land(X, Z - 9)) / 18; if (Land != Country::World) return WoodsOf(Land, X, Z, H, Gx, Gz);
		// The old maps' woods grow where they grew, by their own places and heights; between countries one passes into the other.
		const Lands& L = Map.Regions(); const double Dry = Smooth(.3, .7, L.Dry(X, Z)), Wood = Smooth(.3, .7, L.Wood(X, Z)); double W = Dry < 1 && Wood < 1 ? WoodsOf(Country::Highway, X, Z, H, Gx, Gz) : 0;
		if (Wood > 0) W = Mix(W, WoodsOf(Country::Forest, X - L.Forest.X, Z - L.Forest.Z, H - L.Forest.Up, Gx, Gz), Wood);
		if (Dry > 0) W = Mix(W, WoodsOf(Country::Canyon, X - L.Canyon.X, Z - L.Canyon.Z, H - L.Canyon.Up, Gx, Gz), Dry);
		return W * Smooth(1, 2.5, H - L.Water(X, Z));
	}

	Country RidePlants::Here(double X, double Z) const
	{
		if (Land != Country::World) return Land; const Lands& L = Map.Regions(); const double By = .4 * (Noise(X / 60 + 11, Z / 60 + 77) - .5) + .2 * (Noise(X / 14, Z / 14 + 41) - .5); return L.Dry(X, Z) + By > .5 ? Country::Canyon : L.Wood(X, Z) + By > .5 ? Country::Forest : Country::Highway;
	}

	double RidePlants::WoodsOf(Country Land_, double X, double Z, double H, double Gx, double Gz) const
	{
		const double Steep = std::hypot(Gx, Gz);
		if (Land_ == Country::Forest) return Smooth(1.28, .95, Steep + .45 * (Noise(X / 90, Z / 90) - .5)) * Smooth(1.6, 3.5, H) * Smooth(830, 640, H + 180 * (Noise(X / 260, Z / 260) - .5)) * Smooth(.13, .22, Noise(X / 210 + 7, Z / 210));
		// The canyon's cover() without its streams, which are not in the map file. The highway has no rules of its own yet and borrows them.
		const double A = Noise(X / 420 + 50, Z / 420) * .6 + Noise(X / 110, Z / 110 + 30) * .4, Shade = Clamp(Gz / (Steep + .15), -1, 1), Plain = Land_ == Country::Canyon ? Smooth(130, 100, H) * Smooth(-2300, -2420, X * .447 + Z * .894) : 0;
		const double Low = Smooth(1.25, .8, Steep) * Smooth(.42, .78, A * .62 + Shade * .22 + .075 + Smooth(80, 520, H) * .2 + .06) * (1 - Plain * .9) * (Land_ == Country::Canyon ? Smooth(1.5, 3, H) : 1); if (Land_ == Country::Canyon) return Low;
		// The highway's mountains (tools/unreal/mountains.py) are wooded up to where only rock is left: on ridges, on ribs too steep to hold any earth, and high up.
		return std::max(Low, Smooth(.16, .36, Steep) * Smooth(1.45, 1.0, Steep + .5 * (Noise(X / 60, Z / 60) - .5)) * Smooth(.22, .42, A) * Smooth(640, 470, H + 220 * (Noise(X / 230 + 3, Z / 230) - .5)));
	}

	// So that no two bends look alike, the forest changes its character every hundred or two hundred metres.
	RidePlants::Character RidePlants::Like(double X, double Z)
	{
		return {Smooth(.62, .78, Noise(X / 140 + 31, Z / 140 + 5)), Smooth(.56, .74, Noise(X / 105 + 60, Z / 105 + 17)), Smooth(.54, .72, Noise(X / 90 + 12, Z / 90 + 44)), Smooth(.58, .76, Noise(X / 120 + 80, Z / 120 + 23))};
	}

	// Metres outside the asphalt of the closest road on the ground.
	double RidePlants::Clear(double X, double Z) const { const double D = Shapes.At(X, Z, -1, RideMesh::Which::NoBridge).Outside; return D < 2.5 ? D : std::max(2.5, Shapes.ToRoad(X, Z, 60)); }

	// Paving, bridges, tunnels, cleared places and water: nothing stands there.
	bool RidePlants::Barred(double X, double Z, double Wide) const
	{
		if (Map.Town().At(X, Z)) if (const RoadSpot Q = Map.Road(X, Z); Q.Index < 0 || std::abs(Q.Lat) - double(Map.Points()[size_t(Q.Index)].Half) > 6.6 - Wide * .5) return true;
		for (const Clearing& C : Free) if ((!C.bTrees || Wide > 2) && std::hypot(X - C.X, Z - C.Z) < C.Radius + Wide) return true;
		for (const Plot& P : Plots)
		{
			const double Dx = X - P.X, Dz = Z - P.Z; if (std::hypot(Dx, Dz) > P.Round + Wide) continue; const double C = std::cos(P.Yaw), S = std::sin(P.Yaw), Hx = Dx * C - Dz * S, Hz = Dx * S + Dz * C; const auto In = [&](const std::array<double, 4>& B, double More) { return Hx > B[0] - More && Hx < B[1] + More && Hz > B[2] - More && Hz < B[3] + More; };
			if (Wide > .4 && In(P.Lot, Wide)) return true; for (const auto& B : P.Built) if (In(B, .4 + Wide)) return true;
		}
		if (Shapes.PavedAt(X, Z) < .8 + Wide) return true;
		if (const RoadSpot Q = Map.Road(X, Z); Map.TrackAt(Q.Index)) for (const double Out : {-.3, 0., .3}) { RoadSpot O = Q; O.Lat += Out; if (const auto L = Map.Lay(O); L.Kerb > .05 || L.Bed > 0) return true; } // kerbs and gravel
		for (int K = 0; K < 5; K++) // roads are only known within a few metres, so a wide thing asks around itself too
		{
			const double A = X + (K == 1 ? Wide : K == 2 ? -Wide : 0), B = Z + (K == 3 ? Wide : K == 4 ? -Wide : 0); const Beside Up = Shapes.At(A, B, -1, RideMesh::Which::Bridges), On = Shapes.At(A, B, -1, RideMesh::Which::NoBridge); if (Up.Outside < 1.5 || (On.Kind == RoadKind::Tunnel && On.Outside < 2.5)) return true; if (Wide < 1) break;
		}
		if (Land == Country::World) return Map.Land(X, Z) < Map.Regions().Water(X, Z) + .35;
		return Land != Country::Highway && Map.Land(X, Z) < .35;
	}

	RidePlants::Spot RidePlants::Try(Plant P, int64_t I, int64_t J) const
	{
		const double G = RideMesh::Cell / Across[size_t(P)]; const double Free_ = P == Plant::Needles ? .5 : .92; // the carpet is laid more evenly
		Spot S{(double(I) + .5 + Free_ * (Luck(P, I, J, 0) - .5)) * G, (double(J) + .5 + Free_ * (Luck(P, I, J, 1) - .5)) * G, Luck(P, I, J, 2), 0, 0, false}; const double X = S.X, Z = S.Z, D = Clear(X, Z), Size = Luck(P, I, J, 3);
		const bool bLitter = P >= Plant::Needles; if (D < (P == Plant::Needles ? -.3 : bLitter ? .03 : 1.2) || (bLitter && D > 14) || (P == Plant::Grass && D > 32)) return S;
		const Character C = Like(X, Z); const Country Own = Here(X, Z); const double W = Woods(X, Z), Edge = Smooth(18, 7, D); // the forest is at its thickest where the road opens it to the light
		double Chance = 0; switch (P)
		{
		case Plant::Old: S.Want = 27 + 15 * Size; S.Room = 4.4; if (D < 3 + 1.5 * Luck(P, I, J, 4)) return S; Chance = W * (.5 + .45 * Edge) * (1 - .88 * C.Open) * (1 - .55 * C.Thick); break;
		case Plant::Tree: S.Want = 11 + 15 * Size; S.Room = 2.7; if (D < 1.6 + S.Want * .15) return S; Chance = W * (.62 + .3 * Edge) * (1 - .82 * C.Open) * (1 - .3 * C.Gully); break;
		case Plant::Young: S.Want = 1 + 4.5 * Size * Size; S.Room = .6 + S.Want * .22; if (D < 1.8 + S.Want * .28) return S; Chance = W * (.14 + .46 * Edge) * (.45 + 1.5 * C.Thick + .35 * C.Open) + (1 - W) * .05 * Edge; break;
		case Plant::Fern: S.Want = .35 + .75 * Size; S.Room = .5; Chance = W * Smooth(.5 - .22 * C.Gully, .68 - .22 * C.Gully, Noise(X / 7, Z / 7)) * (.16 + .5 * Edge * Smooth(1.2, 3.5, D)) * (.45 + 1.3 * C.Gully); break;
		case Plant::Rock: { const double Big = std::pow(Size, 5 - 2.5 * C.Stony); S.Want = .15 + .3 * Luck(P, I, J, 5) + (1.7 + 1.5 * C.Stony) * Big; S.Room = S.Want * .6; if (D < 1.3 + S.Want) return S; const double Sl = std::hypot(Map.Land(X + 2, Z) - Map.Land(X - 2, Z), Map.Land(X, Z + 2) - Map.Land(X, Z - 2)) / 4; Chance = .025 + .10 * Smooth(.35, .8, Sl) + .05 * Smooth(9, 3, D) + .16 * C.Stony + (Own == Country::Forest ? 0 : .04); break; }
		case Plant::Log: S.Want = 2.8 + 2 * Size; S.Room = S.Want; if (D < 2 + S.Want * .5) return S; Chance = W * (.13 + .17 * Edge) * (.8 + 1.2 * C.Open); break;
		case Plant::Stump: S.Want = 1.1 + .8 * Size; S.Room = S.Want; if (D < 2 + S.Want * .5) return S; Chance = W * (.04 + .06 * Edge) * (1 + 3 * C.Open); break;
		case Plant::Grass: S.Want = .45 + .6 * Size; S.Room = .3; Chance = std::max({.62 * C.Open * Smooth(.25, .6, Noise(X / 5 + 40, Z / 5)), (.18 + .3 * C.Gully) * Smooth(.56, .8, Noise(X / 8 + 70, Z / 8 + 9)) * Smooth(12, 4, D), (1 - W) * .4 * Smooth(.4, .7, Noise(X / 6 + 40, Z / 6))}); break;
		case Plant::Shrub: S.Want = .6 + 1.3 * Size * Size; S.Room = S.Want * .6; if (D < 1.4 + S.Want * .5) return S; Chance = (.03 + .16 * C.Gully + .22 * C.Open + .06 * C.Thick) * (.35 + .65 * Edge) * Smooth(.35, .65, Noise(X / 13 + 5, Z / 13 + 60)) * 1.6; break;
		case Plant::Needles: { const double Drift = Noise(X / 1.7, Z / 1.7) * .6 + Noise(X / 5.3 + 9, Z / 5.3) * .4; S.Want = 1 + .35 * Size; if (D < S.Want * .5 - .78) return S; Chance = W * (1 - .6 * C.Open) * std::max(Smooth(9, 5.5, D) * Clamp(Drift * 3 + (D > .1 ? -.15 : -.35), 0, 1), .16 * Smooth(14, 11, D)); break; } // a carpet, thin only here and there, over the edge of the asphalt as far as the white line, now and then onto it
		case Plant::Twig: S.Want = .18 + .5 * Size + 1.1 * std::pow(Size, 6) * Smooth(2, 5, D); if (D < S.Want * .5 + .05) return S; Chance = W * (.10 + .22 * Noise(X / 2.6 + 3, Z / 2.6)) * Smooth(13, 6, D); break;
		case Plant::Pebbles: S.Want = .18 + .25 * Size; if (D < S.Want * .5) return S; Chance = (.42 - .22 * W) * Smooth(1.8, .5, D) * Clamp(Noise(X / 2.2, Z / 2.2 + 20) * 2.6 - .6, 0, 1) + .012; break;
		default: break;
		}
		if (Own == Country::Canyon) // dry country: low bushes and grass in patches with bare earth between them, pines only where it is high or shaded, stones below every steep place
		{
			const double B = Noise(X / 230 + 9, Z / 230) * .55 + Noise(X / 47, Z / 47 + 90) * .45, Bush = Smooth(.28, .62, B) * Smooth(2, 6, Map.Land(X, Z) - (Land == Country::World ? std::max(0., Map.Regions().Water(X, Z)) : 0)) * (1 - .6 * W), Spot_ = Smooth(.38, .66, Noise(X / 9 + 5, Z / 9 + 60));
			switch (P)
			{
			case Plant::Old: Chance *= .45; break;
			case Plant::Tree: Chance *= .7; break;
			case Plant::Fern: S.Want = .3 + .5 * Size; Chance = Bush * (.12 + .55 * Spot_) * .55; break;
			case Plant::Grass: Chance = (.10 + .55 * Smooth(.35, .7, Noise(X / 6 + 40, Z / 6))) * (.35 + .65 * Smooth(.2, .6, B)); break;
			case Plant::Shrub: S.Want = .5 + 1.2 * Size * Size; S.Room = S.Want * .6; Chance = Bush * (.10 + .55 * Spot_); break;
			case Plant::Log: case Plant::Stump: Chance *= .5; break;
			case Plant::Needles: case Plant::Twig: Chance *= Smooth(.65, .95, W); break;
			case Plant::Pebbles: Chance = std::max(Chance, .30 * Smooth(5, 1, D)); break;
			default: break;
			}
		}
		if (S.Luck >= Chance || Barred(X, Z, IsTree(P) ? 2.2 : P == Plant::Log ? S.Want * .5 : bLitter ? 0 : .5)) return S;
		S.bOn = true; return S;
	}

	// A fallen trunk is long and thin: what counts is how close the others stand to its line, which lies across the way it is turned. Ferns may grow over it.
	bool RidePlants::OnLine(Plant Q, int64_t I, int64_t J, const Spot& S) const
	{
		const double Turn = Luck(Plant::Log, I, J, 7) * 2 * Pi, Dx = -std::sin(Turn), Dz = std::cos(Turn), Half = S.Want * .5, G = RideMesh::Cell / Across[size_t(Q)], R = Half + 1.2;
		for (int64_t A = int64_t(std::floor((S.X - R) / G)); A <= int64_t(std::floor((S.X + R) / G)); A++) for (int64_t B = int64_t(std::floor((S.Z - R) / G)); B <= int64_t(std::floor((S.Z + R) / G)); B++)
		{
			const Spot O = Try(Q, A, B); if (!O.bOn) continue; const double Along = Clamp((O.X - S.X) * Dx + (O.Z - S.Z) * Dz, -Half, Half);
			if (std::hypot(S.X + Dx * Along - O.X, S.Z + Dz * Along - O.Z) < (Q == Plant::Old ? 1.1 : Q == Plant::Rock ? .4 + O.Want * .5 : .65)) return true;
		}
		return false;
	}

	// Two never stand in one another: of two kinds the earlier one stays, of one kind the one with the better luck.
	bool RidePlants::Taken(Plant P, int64_t I, int64_t J, const Spot& S) const
	{
		for (size_t K = 0; K <= size_t(P) && K <= size_t(Plant::Stump); K++)
		{
			const Plant Q = Plant(K); if (P == Plant::Log && Q != P) { if (Q != Plant::Fern && OnLine(Q, I, J, S)) return true; continue; } const double G = RideMesh::Cell / Across[K], Most = Q == Plant::Old ? 4.4 : 2.7, Far = Q == P ? S.Room : P == Plant::Tree ? 2.6 : P >= Plant::Needles ? 0 : Q == Plant::Old ? S.Room * .5 + 1 : S.Room * .5 + .5; if (Far <= 0) continue;
			const double R = Q == P ? std::max(Far, std::min(Most, G)) : Far; for (int64_t A = int64_t(std::floor((S.X - R) / G)); A <= int64_t(std::floor((S.X + R) / G)); A++) for (int64_t B = int64_t(std::floor((S.Z - R) / G)); B <= int64_t(std::floor((S.Z + R) / G)); B++)
			{
				if (Q == P && ((A == I && B == J) || Luck(P, A, B, 2) > S.Luck)) continue; // lucks of one kind are never equal
				const Spot O = Try(Q, A, B); if (O.bOn && std::hypot(O.X - S.X, O.Z - S.Z) < (Q == P ? std::max(Far, std::min(O.Room, R)) : Far)) return true;
			}
		}
		return false;
	}

	// The thick patches keep off the asphalt; out there, and where the carpet ends, lie the loose ones.
	double RidePlants::NeedlePick(double X, double Z, double Wide, double Luck_) const { constexpr double Part = double(ThickPatches) / NeedlePatches; const double D = Clear(X, Z); return D > Wide * .5 - .45 && D < 9 ? Luck_ * Part * .999 : Part + Luck_ * (1 - Part) * .999; }

	void RidePlants::Build(int I, int J, bool bSmall, CellPlants& Out) const
	{
		for (size_t K = 0; K < PlantKinds; K++)
		{
			auto& List = Out.Of[K]; List.clear(); Out.Kept[K] = 0; const Plant P = Plant(K); if (!bSmall && !IsTree(P)) continue; const int N = Across[K]; std::vector<std::pair<double, Standing>> Found;
			if ((P >= Plant::Needles || P == Plant::Grass) && Shapes.ToRoad((I + .5) * 64, (J + .5) * 64, 100) > 62) continue; // litter lies along the road only; elsewhere the ground's material shows it
			for (int B = 0; B < N; B++) for (int A = 0; A < N; A++)
			{
				const int64_t U = int64_t(I) * N + A, V = int64_t(J) * N + B; const Spot S = Try(P, U, V); if (!S.bOn || Taken(P, U, V, S)) continue;
				const double E = IsTree(P) ? .5 + S.Want * .008 : P == Plant::Young ? .15 + S.Want * .03 : P >= Plant::Needles ? S.Want * .4 : std::max(.15, S.Want * .35), Edge = P == Plant::Needles ? Shapes.At(S.X, S.Z, -1, RideMesh::Which::NoBridge).Outside : 1, H = Edge < .12 ? Map.Sample(S.X, S.Z).Height + .002 : Shapes.Drawn(S.X, S.Z);
				double Hx = 0, Hz = 0, Bend = 0, Low = H, High = H; if (Edge > 0) { const double H1 = Shapes.Drawn(S.X + E, S.Z), H2 = Shapes.Drawn(S.X - E, S.Z), H3 = Shapes.Drawn(S.X, S.Z + E), H4 = Shapes.Drawn(S.X, S.Z - E); Hx = (H1 - H2) / (2 * E); Hz = (H3 - H4) / (2 * E); Low = std::min({H, H1, H2, H3, H4}); High = std::max({H, H1, H2, H3, H4}); Bend = std::max(std::abs(H1 + H2 - 2 * H), std::abs(H3 + H4 - 2 * H)); }
				const double Slope = std::hypot(Hx, Hz), Most = IsTree(P) ? 1.05 : P == Plant::Young ? .95 : P == Plant::Rock ? 1.1 : P == Plant::Fern ? .9 : P == Plant::Log || P == Plant::Stump ? .55 : .8; if (Slope > Most || (IsTree(P) && High - Low > E * 2.6)) continue; // too steep, or on a ledge
				if (P >= Plant::Needles && (Bend > .1 || High - Low > E * 2.2 + .04)) continue; // across a step it would hang in the air
				if (P == Plant::Log && Bend > .3) continue; // a trunk lies on its whole length
				const double Lean = IsTree(P) ? 0 : P == Plant::Young ? .15 : P == Plant::Fern || P == Plant::Grass ? .5 : P == Plant::Shrub ? .25 : 1, L = std::sqrt(1 + Lean * Lean * Slope * Slope), Down = IsTree(P) ? H - Low + .12 : P == Plant::Young ? H - Low + .04 : P == Plant::Fern ? .03 : P == Plant::Rock ? .12 + S.Want * .22 : P == Plant::Log ? .05 + Bend * .5 : P == Plant::Stump ? .06 + S.Want * .06 : P == Plant::Grass ? .02 : P == Plant::Shrub ? .05 : P == Plant::Pebbles ? .01 : P == Plant::Twig ? -.012 * Woods(S.X, S.Z) : 0; // twigs lie on the needles
				Found.push_back({Luck(P, U, V, 6), {float(S.X), float(H - Down), float(S.Z), float(Luck(P, U, V, 7) * 2 * Pi), float(S.Want), float(-Hx * Lean / L), float(-Hz * Lean / L), float(P == Plant::Needles ? NeedlePick(S.X, S.Z, S.Want, Luck(P, U, V, 8)) : Luck(P, U, V, 8) * .9999 + (Land == Country::World && Here(S.X, S.Z) == Country::Canyon ? 1 : 0))}});
			}
			if (IsTree(P)) // what is seen from afar comes first
			{
				const bool bAll = Land == Country::Canyon || (Land == Country::World && Map.Regions().Dry((I + .5) * 64, (J + .5) * 64) > .7) || Found.size() <= 12, bRoad = !bAll && Shapes.ToRoad((I + .5) * 64, (J + .5) * 64, 100) < 76;
				if (bAll || bRoad) for (auto& F : Found) if (bAll || Shapes.ToRoad(F.second.X, F.second.Z, 40) < 28) { F.first -= 1; Out.Kept[K]++; }
			}
			std::sort(Found.begin(), Found.end(), [](const auto& A, const auto& B) { return A.first < B.first; }); List.reserve(Found.size()); for (const auto& F : Found) List.push_back(F.second);
		}
	}

	double RidePlants::Reach(Plant P) { return std::array{3000., 3000., 320., 100., 220., 200., 150., 90., 190., 75., 45., 30.}[size_t(P)]; }
	double RidePlants::Share(Plant P, double D)
	{
		const double Far = Reach(P); if (D >= Far) return 0;
		if (!IsTree(P)) return Smooth(Far, Far * .5, D);
		return D < 350 ? 1 : D < 900 ? Mix(1, .45, (D - 350) / 550) : D < 1600 ? Mix(.45, .15, (D - 900) / 700) : Mix(.15, .015, (D - 1600) / (Far - 1600)) * Smooth(Far, Far - 300, D);
	}
	double RidePlants::Grow(Plant P, double D) { return IsTree(P) ? std::min(1.7, std::pow(std::max(Share(P, D), .02), -.22)) : 1; }

	double RidePlants::Stays(double D, double Far) { return Smooth(Far, Far - 400, D); }
	double RidePlants::Drawn(Plant P, double D) { const double S = Share(P, D); return S > 0 ? std::min(1.0, S * 1.15 + .005) : 0; }
	double RidePlants::Stands(uint32_t N, uint32_t Count, double Luck, double Share)
	{
		if (Share <= 0) return 0;
		const double Whole = (N + Luck) / std::max(1u, Count), From = std::max(0.0, (Whole - .005) / 1.15); return Share >= Whole ? 1 : Share <= From ? 0 : Smooth(From, Whole, Share); // the first is whole at the smallest share, the last when all are wanted
	}
	std::array<double, 3> RidePlants::Tight(const std::vector<Near>& Cells, std::array<double, 3> Last, double Trees)
	{
		// Too much of a group: everything counts as further away than it is. That thins what is far off and leaves what is close alone.
		const std::array<size_t, 4> From = {0, size_t(Plant::Young), size_t(Plant::Needles), PlantKinds}; const std::array<double, 3> Most = {Trees, double(MostSmall), double(MostLitter)};
		for (size_t G = 0; G < 3; G++)
		{
			const auto Sum = [&](double By) { double S = 0; for (const Near& C : Cells) for (size_t K = From[G]; K < From[G + 1]; K++) if (C.Count[K]) S += C.Count[K] * Drawn(Plant(K), C.Distance * By); return S; };
			double& By = Last[G]; By = std::max(1.0, By); if (Sum(By) > Most[G]) { while (By < 50 && Sum(By) > Most[G] * .96) By *= 1.03; } else if (By > 1 && Sum(By) < Most[G] * .85) while (By > 1 && Sum(By / 1.03) < Most[G] * .92) By = std::max(1.0, By / 1.03);
		}
		return Last;
	}
}
