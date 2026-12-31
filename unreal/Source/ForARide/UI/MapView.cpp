#include "UI/MapView.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>

namespace Ride
{
	static const Ink MapWhite{1, 1, 1, 1}, MapDark{.02, .024, .03, 1}, MapOrange{1, .42, .10, 1}; static constexpr double MapBase = 8; static constexpr int MapN = 16, MapTop = 5; // the finest squares of land, metres; how many to a side of a tile; and the coarsest level, each twice as coarse as the one before
	static Ink MapInk(uint32_t N) { return {double(N >> 16 & 255) / 255, double(N >> 8 & 255) / 255, double(N & 255) / 255, 1}; } static Ink MapMix(const Ink& A, const Ink& B, double T) { return {Mix(A.R, B.R, T), Mix(A.G, B.G, T), Mix(A.B, B.B, T), Mix(A.A, B.A, T)}; }

	// ---- the places, by the points of the road they lie at: those of forest_stops.py and canyon_stops.py
	std::vector<MapPlace> PlacesOf(const std::string& MapName, const RideMap& Map)
	{
		using S = MapSort; std::vector<MapPlace> L; const auto& P = Map.Points(); const auto Put = [&](const char* N, S Sort, int Point, int Side) { if (Point < int(P.size())) L.push_back({N, Sort, double(P[size_t(Point)].X), double(P[size_t(Point)].Z), Point, Side, {}}); };
		if (MapName == "forest") { Put("Timberline Gas", S::Gas, 844, 1); Put("Northwoods Gas", S::Gas, 9469, -1); Put("Shoulder Gas", S::Gas, 4392, 1); Put("The Lookout", S::Photo, 23342, 1); Put("Lake Pier", S::Photo, 20650, 1); Put("Pass Summit", S::Photo, 15995, -1); Put("Cedar Grove", S::Photo, 23772, 1); Put("West Shore", S::Photo, 11360, -1); Put("Old Sawmill", S::Photo, 1879, 1); }
		else if (MapName == "canyon") { Put("Coastline Gas", S::Gas, 3144, 1); Put("Summit Gas", S::Gas, 7441, 1); Put("Seaside Diner", S::Food, 2248, -1); Put("Bluff Point", S::Photo, 2520, 1); Put("Canyon Rim", S::Photo, 4744, 1); Put("Eagle Pass", S::Photo, 11938, 1); }
		else if (MapName == "racepark") { Put("Drag strip", S::Photo, 118, 1); Put("Paddock and dyno", S::Food, 8, 1); Put("Start and finish", S::Photo, std::max(0, Map.LapLine()), 1); }
		for (const RideMap::Name& N : Map.Called()) if (N.Kind == "gas" || N.Kind == "photo" || N.Kind == "food") { int Best = 0; double Far = 1e18; for (size_t K = 0; K < P.size(); K++) if (const double D = std::hypot(double(P[K].X) - N.X, double(P[K].Z) - N.Z); D < Far && !Map.Lines()[size_t(Map.LineOf(int(K)))].bOneWay) { Far = D; Best = int(K); } const RoadPoint& R = P[size_t(Best)]; L.push_back({N.Is, N.Kind == "gas" ? S::Gas : N.Kind == "food" ? S::Food : S::Photo, N.X, N.Z, Best, (N.Z - R.Z) * R.Dx - (N.X - R.X) * R.Dz < 0 ? -1 : 1, {}}); }
		if (L.empty()) for (const Pad& Y : Map.Pads()) { const RoadSpot R = Map.Road(Y.X, Y.Z); int Best = std::max(0, R.Index); if (R.Index < 0) { double Far = 1e18; for (size_t K = 0; K < P.size(); K++) if (const double D = std::hypot(double(P[K].X) - Y.X, double(P[K].Z) - Y.Z); D < Far) { Far = D; Best = int(K); } } L.push_back({"Rest area", S::Gas, Y.X, Y.Z, Best, R.Lat < 0 ? -1 : 1, {}}); }
		return L;
	}

	MapView::MapView(const RideMap& Of, const std::string& Called) : Map(Of), Name(Called), Places(PlacesOf(Called, Of))
	{
		X0 = Z0 = 1e9; X1 = Z1 = -1e9; for (const RoadPoint& P : Map.Points()) { X0 = std::min(X0, double(P.X)); X1 = std::max(X1, double(P.X)); Z0 = std::min(Z0, double(P.Z)); Z1 = std::max(Z1, double(P.Z)); } if (Map.Points().empty()) X0 = Z0 = X1 = Z1 = 0; X0 -= 450; Z0 -= 450; X1 += 450; Z1 += 450; Cx = Gx = (X0 + X1) / 2; Cz = Gz = (Z0 + Z1) / 2;
		for (const RoadLine& R : Map.Lines()) Miles += (R.Count - 1) * double(R.Gap) / 1609.34; if (Name == "forest" && Map.Lines().size() == 5) for (const char* const N : {"Timber Loop", "Switchback Pass", "Lakeside Road", "Lookout Road", "Cedar Hollow"}) { const RoadLine& R = Map.Lines()[Names.size()]; Names.push_back({N, R.From + R.Count / (Names.empty() ? 5 : 2)}); } if (Name == "racepark" && Map.Lines().size() == 6) for (const char* const N : {"Quarter Mile", "The Circuit", "Return Road", "Pit Lane", "Paddock Road", "Entrance"}) { const RoadLine& R = Map.Lines()[Names.size()]; Names.push_back({N, R.From + R.Count / 2}); }
		if (!Map.Called().empty()) { Names.assign(Map.Lines().size(), {}); for (const RideMap::Name& N : Map.Called()) if (N.Kind == "road") { const RoadLine& R = Map.Lines()[size_t(N.Line)]; Names[size_t(N.Line)] = {N.Is, R.From + R.Count / 2}; } else if (N.Kind == "area") Areas.push_back(N); }
		const bool bBig = X1 - X0 > 20000; const int First = bBig ? 5 : 3; const double Side = MapBase * MapN * double(1 << First); for (int J = int(std::floor((Z0 - 2500) / Side)); J * Side < Z1 + 2500; J++) for (int I = int(std::floor((X0 - 4500) / Side)); I * Side < X1 + 4500; I++) Ahead.push_back({First, I, J}); // what one sees first when it opens
	}

	// ---- the land
	Ink MapView::Ground(double H, double Dx, double Dz, double X, double Z) const
	{
		const Ink Sea{.030, .078, .105, 1}, Shoal{.052, .135, .160, 1}; if (H < 0) return MapMix(Shoal, Sea, Clamp(-H / 14, 0, 1));
		struct Hue { double At; Ink C; }; static const std::vector<Hue> Woods{{0, {.105, .135, .098, 1}}, {160, {.118, .150, .108, 1}}, {420, {.165, .180, .140, 1}}, {680, {.255, .250, .225, 1}}, {920, {.400, .395, .380, 1}}}, Rocks{{0, {.225, .175, .120, 1}}, {250, {.285, .205, .135, 1}}, {900, {.370, .245, .155, 1}}, {1700, {.450, .330, .235, 1}}, {2700, {.560, .470, .390, 1}}}, Hills{{0, {.150, .150, .098, 1}}, {90, {.170, .165, .108, 1}}, {380, {.225, .200, .140, 1}}, {900, {.320, .285, .220, 1}}, {1300, {.420, .390, .330, 1}}};
		const auto Of = [H](const std::vector<Hue>& L) { for (size_t K = 0; K + 1 < L.size(); K++) if (H < L[K + 1].At) return MapMix(L[K].C, L[K + 1].C, (H - L[K].At) / (L[K + 1].At - L[K].At)); return L.back().C; }; const double Dry = Name == "canyon" ? 1 : Map.Regions().Dry(X, Z), Wood = Name == "forest" ? 1 : Map.Regions().Wood(X, Z);
		Ink C = Dry >= 1 ? Of(Rocks) : Wood >= 1 ? Of(Woods) : MapMix(MapMix(Of(Hills), Of(Woods), Wood), Of(Rocks), Dry); if (Map.Regions().Any()) C = MapMix(C, {.74, .76, .78, 1}, Smooth(430, 640, H) * (1 - Dry) * (1 - .75 * Wood) * .8); // snow on the big map's mountains
		double City = Map.Town().At(X, Z) ? 1 : 0; if (Map.Regions().Any()) { for (const double A : {-110., 110.}) for (const double B : {-110., 110.}) City += Map.Town().At(X + A, Z + B) ? 1 : 0; City /= 5; } if (City > 0) C = MapMix(C, {.30, .315, .335, 1}, .8 * City); /* the big map's in soft edges */ const double More = Mix(1.7, .75, Dry), Ax = Dx * More, Az = Dz * More, Sun = (.5 * (Ax + Az) + .7071) / std::sqrt(1 + Ax * Ax + Az * Az) / .7071, Lit = Mix(.48, 1.50, Sun > 0 ? Sun : Sun * .25); C = {C.R * Lit, C.G * Lit, C.B * Lit * Mix(1.10, 1, Clamp(Lit, 0, 1)), 1}; // slopes that look north-west catch the light; the shade is a little blue
		return C;
	}
	void MapView::Make(int L, int I, int J)
	{
		Tile& T = Tiles[KeyOf(L, I, J)]; T = Tile(); T.Used = Round; const double Cell = MapBase * double(1 << L), Ox = I * Cell * MapN, Oz = J * Cell * MapN, Edge = Map.Size() / 2 - 60; constexpr int N = MapN + 3; static_assert(N * N < 65000); std::array<double, size_t(N * N)> H; for (int B = 0; B < N; B++) for (int A = 0; A < N; A++) { const auto Read = [&](double Da, double Db) { return Map.Land(Clamp(Ox + (A - 1 + Da) * Cell, -Edge, Edge), Clamp(Oz + (B - 1 + Db) * Cell, -Edge, Edge)); }; double& V = H[size_t(B * N + A)]; V = Read(0, 0); if (L >= 2) V = V * .28 + (Read(.6, .1) + Read(-.1, .6) + Read(-.6, -.1) + Read(.1, -.6)) * .18; } // from afar what lies between counts too, or a shore would go in steps
		const auto Pack = [](const Ink& C) { const auto V = [](double W) { return uint32_t(std::lround(Clamp(W, 0, 1) * 255)); }; return V(C.R) << 24 | V(C.G) << 16 | V(C.B) << 8 | V(C.A); }; const auto Of = [&](int A, int B) { return H[size_t((B + 1) * N + A + 1)]; }; const auto Above = [&](int A, int B) { const double Up = std::max(0., Map.Regions().Water(Ox + A * Cell, Oz + B * Cell)); return Of(A, B) - Up; }; /* above the water that lies there: lakes stand higher than the sea */
		const auto Dim = [Edge](double X, double Z) { const double Out = std::max({std::abs(X) - Edge, std::abs(Z) - Edge, 0.}), Rx = std::max(0., std::abs(X) - Edge + 1300), Rz = std::max(0., std::abs(Z) - Edge + 1300); return Smooth(0, 1300, std::hypot(Rx, Rz) + Out); }; const auto Add = [&](double X, double Z, Ink C) { T.At.push_back(float(X)); T.At.push_back(float(Z)); T.Colour.push_back(Pack(C.Faded(1 - Dim(X, Z)))); return uint16_t(T.Colour.size() - 1); }; // the land melts into the dark where the map ends
		const double Round_ = std::max(Cell, 24.); // slopes over at least this much, or every ditch would be a scar
		for (int B = 0; B <= MapN; B++) for (int A = 0; A <= MapN; A++) { const double Dx = (Of(A + 1, B) - Of(A - 1, B)) / (2 * Cell), Dz = (Of(A, B + 1) - Of(A, B - 1)) / (2 * Cell), Soft = std::min(1., Round_ / 40 + .3), X = Ox + A * Cell, Z = Oz + B * Cell; Add(X, Z, Ground(Above(A, B) < 0 ? Above(A, B) : std::max(Of(A, B), 0.), Dx * Soft, Dz * Soft, X, Z)); }
		const double Every = (L >= 3 ? 200 : L == 2 ? 100 : L == 1 ? 50 : 25) * (Name == "canyon" ? 2. : !Map.Regions().Any() ? 1. : L >= 4 ? 1e6 : L == 3 ? 4. : 2.); const auto Col = [&](uint16_t K) { const uint32_t C = T.Colour[K]; return Ink{double(C >> 24) / 255, double(C >> 16 & 255) / 255, double(C >> 8 & 255) / 255, double(C & 255) / 255}; };
		for (int B = 0; B < MapN; B++) for (int A = 0; A < MapN; A++) for (int Half = 0; Half < 2; Half++)
		{
			const std::array<std::array<int, 2>, 3> C = Half ? std::array<std::array<int, 2>, 3>{{{A, B}, {A + 1, B + 1}, {A, B + 1}}} : std::array<std::array<int, 2>, 3>{{{A, B}, {A + 1, B}, {A + 1, B + 1}}}; double V[3]; uint16_t K[3]; for (size_t Q = 0; Q < 3; Q++) { V[Q] = Above(C[Q][0], C[Q][1]); K[Q] = uint16_t(C[Q][1] * (MapN + 1) + C[Q][0]); }
			const auto Cross = [&](size_t P, size_t Q, double Level) { const double F = (Level - V[P]) / (V[Q] - V[P]); return Spot2{Mix(double(T.At[size_t(K[P]) * 2]), double(T.At[size_t(K[Q]) * 2]), F), Mix(double(T.At[size_t(K[P]) * 2 + 1]), double(T.At[size_t(K[Q]) * 2 + 1]), F)}; };
			// The shore runs through the triangle: it is cut there, so that land and water meet in a clean line.
			const int Wet = int(V[0] < 0) + int(V[1] < 0) + int(V[2] < 0); if (Wet == 0 || Wet == 3) T.Threes.push_back({K[0], K[1], K[2]}); else
			{
				size_t O = 0; for (size_t Q = 0; Q < 3; Q++) if ((V[Q] < 0) == (Wet == 1)) O = Q; const size_t P = (O + 1) % 3, Q = (O + 2) % 3; const Spot2 M = Cross(O, P, 0), R = Cross(O, Q, 0); const Ink Shoal = Ground(-.01, 0, 0, M.X, M.Y); const uint16_t Dry = V[P] < 0 ? K[O] : K[P]; const Ink Beach = MapMix(Col(Dry), {.42, .37, .28, 1}, .35); const bool bOWet = V[O] < 0;
				const uint16_t M0 = Add(M.X, M.Y, bOWet ? Shoal : Beach), R0 = Add(R.X, R.Y, bOWet ? Shoal : Beach), M1 = Add(M.X, M.Y, bOWet ? Beach : Shoal), R1 = Add(R.X, R.Y, bOWet ? Beach : Shoal); T.Threes.push_back({K[O], M0, R0}); T.Threes.push_back({M1, K[P], K[Q]}); T.Threes.push_back({M1, K[Q], R1}); if (Dim(M.X, M.Y) < .45) T.Shore.push_back({float(M.X), float(M.Y), float(R.X), float(R.Y)});
			}
		}
		// Lines of equal height, over squares twice as large: that is as fine as anybody can see.
		for (int B = 0; B < MapN; B += 2) for (int A = 0; A < MapN; A += 2) for (int Half = 0; Half < 2; Half++)
		{
			const Spot2 C[3] = {{double(A), double(B)}, Half ? Spot2{A + 2., B + 2.} : Spot2{A + 2., double(B)}, Half ? Spot2{double(A), B + 2.} : Spot2{A + 2., B + 2.}}; double V[3]; for (int Q = 0; Q < 3; Q++) V[Q] = Of(int(C[Q].X), int(C[Q].Y)); const double Lo = std::min({V[0], V[1], V[2]}), Hi = std::max({V[0], V[1], V[2]});
			for (double Level = std::max(1., std::ceil(Lo / Every)) * Every; Level < Hi; Level += Every) { Spot2 E[3]; int M = 0; for (int Q = 0; Q < 3; Q++) if (const int R = (Q + 1) % 3; (V[Q] < Level) != (V[R] < Level)) { const double F = (Level - V[Q]) / (V[R] - V[Q]); E[M++] = {Ox + Mix(C[Q].X, C[R].X, F) * Cell, Oz + Mix(C[Q].Y, C[R].Y, F) * Cell}; } if (M == 2 && T.Heights.size() < 160 && Dim(E[0].X, E[0].Y) < .45) T.Heights.push_back({float(E[0].X), float(E[0].Y), float(E[1].X), float(E[1].Y)}); }
		}
	}
	void MapView::Warm(int Many) { while (Many-- > 0 && !Ahead.empty()) { const auto [L, I, J] = Ahead.front(); Ahead.pop_front(); if (!Tiles.count(KeyOf(L, I, J))) Make(L, I, J); } }
	void MapView::Land(Sheet& S, int L, int Most)
	{
		// The squares that are not ready yet are filled by coarser ones, which lie underneath.
		const auto Side = [](int V) { return MapBase * MapN * double(1 << V); }; Wanting = 0; const double Wx = Wide / 2 / Scale, Wz = High / 2 / Scale, Mx_ = Cx + (Wide / 2 - Mid.X) / Scale, Mz_ = Cz + (High / 2 - Mid.Y) / Scale, Edge = Map.Size() / 2;
		for (int V = std::min(MapTop, L + 1); V >= L; V--)
		{
			const double E = Side(V); std::vector<std::array<int, 2>> See; for (int J = int(std::floor((Mz_ - Wz) / E)); J * E < Mz_ + Wz; J++) for (int I = int(std::floor((Mx_ - Wx) / E)); I * E < Mx_ + Wx; I++) if ((I + 1) * E > -Edge && I * E < Edge && (J + 1) * E > -Edge && J * E < Edge) See.push_back({I, J});
			if (V == L + 1) { bool bAll = true; for (int J = int(std::floor((Mz_ - Wz) / E * 2)); bAll && J * E / 2 < Mz_ + Wz; J++) for (int I = int(std::floor((Mx_ - Wx) / E * 2)); bAll && I * E / 2 < Mx_ + Wx; I++) bAll = Tiles.count(KeyOf(L, I, J)) > 0 || (I + 1) * E / 2 <= -Edge || I * E / 2 >= Edge || (J + 1) * E / 2 <= -Edge || J * E / 2 >= Edge; if (bAll) continue; }
			std::sort(See.begin(), See.end(), [&](const auto& A, const auto& B) { const auto D = [&](const auto& T) { return std::hypot((T[0] + .5) * E - Mx_, (T[1] + .5) * E - Mz_); }; return D(A) < D(B); });
			for (const auto& [I, J] : See)
			{
				auto F = Tiles.find(KeyOf(V, I, J)); if (F == Tiles.end()) { if (Most <= 0) { Wanting++; continue; } Most--; Make(V, I, J); F = Tiles.find(KeyOf(V, I, J)); } Tile& T = F->second; T.Used = Round;
				const uint32_t First = uint32_t(S.Corners.size()); for (size_t K = 0; K < T.Colour.size(); K++) { const Spot2 P = To(double(T.At[K * 2]), double(T.At[K * 2 + 1])); const uint32_t C = T.Colour[K]; S.Corners.push_back({float(P.X), float(P.Y), uint8_t(C >> 24), uint8_t(C >> 16 & 255), uint8_t(C >> 8 & 255), uint8_t(double(C & 255) * S.Fade), .5f, .5f}); }
				for (const auto& Q : T.Threes) for (const uint16_t K : Q) S.Index.push_back(First + K); if (V != L) continue;
				// Lines of equal height, and the shore: soft on both sides.
				const auto Lines = [&](const std::vector<std::array<float, 4>>& All, double Half, const Ink& C) { const auto B = [](double W) { return uint8_t(std::lround(Clamp(W, 0, 1) * 255)); }; for (const auto& A : All) { const Spot2 P = To(double(A[0]), double(A[1])), Q = To(double(A[2]), double(A[3])); const double Dx = Q.X - P.X, Dy = Q.Y - P.Y, D = std::hypot(Dx, Dy); if (D < .05) continue; const double Nx = -Dy / D * Half, Ny = Dx / D * Half; const uint32_t O = uint32_t(S.Corners.size()); for (const Spot2& W : {P, Q}) for (int K = -1; K < 2; K++) S.Corners.push_back({float(W.X + Nx * K), float(W.Y + Ny * K), B(C.R), B(C.G), B(C.B), K ? uint8_t(0) : B(C.A * S.Fade), .5f, .5f}); for (const uint32_t K : {0u, 3u, 4u, 0u, 4u, 1u, 1u, 4u, 5u, 1u, 5u, 2u}) S.Index.push_back(O + K); } };
				Lines(T.Heights, 1.1 * S.Pixel, MapWhite.Faded(Name == "canyon" ? .10 : .085)); Lines(T.Shore, 1.5 * S.Pixel, {.62, .78, .84, .55});
			}
		}
		if (Tiles.size() > 1400) for (auto F = Tiles.begin(); F != Tiles.end();) F = Round - F->second.Used > 600 && Tiles.size() > 900 ? Tiles.erase(F) : std::next(F);
	}

	// ---- the roads, on a dark rim that keeps them apart from bright ground
	void MapView::Roads(Sheet& S, double U)
	{
		const auto& P = Map.Points(); const double Wx = (Wide / 2 + 9 * U) / Scale, Wz = (High / 2 + 9 * U) / Scale, More = std::pow(Now_, .42); struct Piece { std::vector<Spot2> L; double Wide; RoadKind Kind; bool bLoop, bSplit; }; std::vector<Piece> All;
		for (const RoadLine& R : Map.Lines())
		{
			const int Step = std::max(1, int(2.6 * S.Pixel / (Scale * double(R.Gap)))), Last = R.bLoop ? R.Count : R.Count - 1; const double Real = double(P[size_t(R.From)].Half) * 2 * Scale, Least = (R.bOneWay ? .16 : R.bLoop ? .50 : .34) * U * More; Piece Is{{}, std::max(Real, Least), RoadKind::Ground, Map.Mixed() ? R.bDivided : R.bLoop, Map.Divide() > 0 || R.bDivided}; const auto Flush = [&] { if (Is.L.size() > 1) All.push_back(Is); Is.L.clear(); }; float Wx_ = 0, Wz_ = 0; // on a straight, one point here and there is enough
			for (int K = 0;; K = std::min(Last, K + Step))
			{
				const RoadPoint& Q = P[size_t(R.From + K % R.Count)]; const bool bIn = std::abs(double(Q.X) - Cx) < Wx && std::abs(double(Q.Z) - Cz) < Wz; const Spot2 At = To(double(Q.X), double(Q.Z)); if (!bIn) Flush(); else { if (Q.Kind != Is.Kind && !Is.L.empty()) { Is.L.push_back(At); Flush(); } Is.Kind = Q.Kind; if (Is.L.empty() || K == Last || double(Q.Dx * Wx_ + Q.Dz * Wz_) < .9985 || std::hypot(At.X - Is.L.back().X, At.Y - Is.L.back().Y) > 24 * S.Pixel) { Is.L.push_back(At); Wx_ = Q.Dx; Wz_ = Q.Dz; } } if (K >= Last) break;
			}
			Flush();
		}
		const Ink Main{.965, .945, .905, 1}, Lane{.80, .775, .725, 1}, Under{.46, .475, .50, 1}; for (int Pass = 0; Pass < 2; Pass++) for (const bool bLoop : {false, true}) for (const Piece& R : All) if (R.bLoop == bLoop)
		{
			if (R.Kind == RoadKind::Tunnel) { if (Pass) S.Line(R.L, R.Wide * .8, Under); else S.Line(R.L, R.Wide + .34 * U, MapDark.Faded(.55)); continue; } // through the mountain
			if (Pass) S.Line(R.L, R.Wide, R.bLoop ? Main : Lane); else S.Line(R.L, R.Wide + (R.Kind == RoadKind::Bridge ? .62 : .42) * U, MapDark.Faded(R.Kind == RoadKind::Bridge ? .95 : .72));
		}
		if (Scale * 30 > .8 * U) for (const Piece& R : All) if (R.bSplit && R.Kind != RoadKind::Tunnel) S.Line(R.L, .10 * U, MapDark.Faded(.6)); // two carriageways
	}

	// ---- where one looks
	void MapView::Toggle(const MapState& M) { bOpen = !bOpen; if (!bOpen) return; Now_ = Want = 1; Mx = M.X; Mz = M.Z; Cx = Gx = (X0 + X1) / 2; Cz = Gz = (Z0 + Z1) / 2; bGlides = false; bWas = true; Held.reset(); Over.reset(); Came = 0; }
	void MapView::Around() { const auto Room = [](double A, double B, double Seen, double V) { const double Free = std::max(0., (B - A - Seen) / 2), M = (A + B) / 2; return Clamp(V, M - Free, M + Free); }; const double Sx = Wide - 16 * High / 100, Sz = High * .74, Then = Fit * Want; Cx = Room(X0, X1, Sx / Scale, Cx); Cz = Room(Z0, Z1, Sz / Scale, Cz); Gx = Room(X0, X1, Sx / Then, Gx); Gz = Room(Z0, Z1, Sz / Then, Gz); }
	void MapView::Zoom(double By, const Spot2* At)
	{
		Want = Clamp(Want * std::pow(2, By), 1, 24); if (At) { Fixed = {true, *At, Cx + (At->X - Mid.X) / Scale, Cz + (At->Y - Mid.Y) / Scale}; bGlides = false; } else if (Held) { Gx = Held->X; Gz = Held->Z; bGlides = true; } // what lies under the pointer stays there
	}
	std::optional<MapView::Aim> MapView::Near(double X, double Z, double Reach) const
	{
		std::optional<Aim> Best; double Least = Reach; for (const MapFriend& F : Crew) if (const double D = std::hypot(F.X - X, F.Z - Z) * .9; D < Least) { Least = D; Best = Aim{MapSort::Friend, F.Name, {F.X, F.Z, F.Yaw}, F.X, F.Z, F.Nr}; }
		for (const MapPlace& P : Places) if (const double D = std::hypot(P.X - X, P.Z - Z); D < Least) { Least = D; Best = Aim{P.Sort, P.Name, P.Own.value_or(Map.OnRoad(P.Point, P.Side)), P.X, P.Z, 0}; } if (Best) return Best;
		int At = -1; Least = Reach * .55; const auto& L = Map.Points(); const int Step = Now_ > 5 ? 1 : 3; for (size_t K = 0; K < L.size(); K += size_t(Step)) if (const double D = std::hypot(double(L[K].X) - X, double(L[K].Z) - Z); D < Least) { Least = D; At = int(K); } if (At < 0) return {};
		std::string Called = "On the road"; for (size_t K = 0; K < Names.size(); K++) if (const RoadLine& R = Map.Lines()[K]; !Names[K].first.empty() && At >= R.From && At < R.From + R.Count) Called = Names[K].first; return Aim{MapSort::Road, Called, Map.OnRoad(At, 1), double(L[size_t(At)].X), double(L[size_t(At)].Z), 0};
	}
	void MapView::Hold(const std::optional<Aim>& What, bool bGlide) { if (What && (!Held || Held->X != What->X || Held->Z != What->Z)) Came = 0; Held = What; if (bGlide && Held) { Gx = Held->X; Gz = Held->Z; bGlides = true; if (Want < 3) Want = 3; } }
	MapView::Asks MapView::Take(Key K)
	{
		if (!bOpen) return Asks::Nothing; if (K == Key::Back) { bOpen = false; return Asks::Closed; } if (K == Key::Accept) { if (!Held && Over) Hold(Over, false); return Held ? Asks::Go : Asks::Nothing; }
		if (K == Key::Closer || K == Key::Further) { Zoom(K == Key::Closer ? 1 : -1, bMouse && Pointer.X >= 0 ? &Pointer : nullptr); return Asks::Nothing; } if (K == Key::Me) { Held.reset(); Gx = Mx; Gz = Mz; bGlides = true; Want = std::max(Want, 6.); return Asks::Nothing; }
		std::vector<Aim> L; for (const MapFriend& F : Crew) L.push_back({MapSort::Friend, F.Name, {F.X, F.Z, F.Yaw}, F.X, F.Z, F.Nr}); for (const MapPlace& P : Places) L.push_back({P.Sort, P.Name, P.Own.value_or(Map.OnRoad(P.Point, P.Side)), P.X, P.Z, 0}); if (L.empty()) return Asks::Nothing; const int N = int(L.size()); int At = K == Key::Next ? -1 : N; for (int I = 0; I < N; I++) if (Held && Held->Name == L[size_t(I)].Name) At = I; Hold(L[size_t((At + (K == Key::Next ? 1 : N - 1)) % N)], true); return Asks::Nothing;
	}
	MapView::Asks MapView::Mouse(double X, double Y, bool bDown, double Wheel)
	{
		if (!bOpen) return Asks::Nothing; const bool bPress = bDown && !bWas, bLoose = !bDown && bWas; bWas = bDown; if (std::hypot(X - Pointer.X, Y - Pointer.Y) > .5 || bPress || Wheel != 0) bMouse = true; const Spot2 Old = Pointer; Pointer = {X, Y}; if (Wheel != 0) Zoom(Wheel * .5, &Pointer);
		if (bPress) { Down = Pointer; bMoved = false; } if (bDown && (bMoved || std::hypot(X - Down.X, Y - Down.Y) > High * .006)) { if (!bMoved) { Cx -= (X - Down.X) / Scale; Cz -= (Y - Down.Y) / Scale; } else { Cx -= (X - Old.X) / Scale; Cz -= (Y - Old.Y) / Scale; } bMoved = true; bGlides = Fixed.bOn = false; Around(); return Asks::Nothing; }
		const bool bButton = Held && X > Button.X0 && X < Button.X1 && Y > Button.Y0 && Y < Button.Y1; if (bMouse) Over = bButton ? std::nullopt : Near(Cx + (X - Mid.X) / Scale, Cz + (Y - Mid.Y) / Scale, High * .026 / Scale); if (!bLoose || bMoved) return Asks::Nothing;
		if (bButton) return Asks::Go; if (Over && Held && Over->X == Held->X && Over->Z == Held->Z) return Asks::Go; Hold(Over, false); return Asks::Nothing; // a second click on the same place goes there
	}
	void MapView::Stick(double X, double Y, double In, double Dt)
	{
		if (!bOpen) return; const double D = std::hypot(X, Y); if (std::abs(In) > .15) { Want = Clamp(Want * std::pow(2, In * Dt * 2.4), 1, 24); bMouse = false; }
		if (D > .15) { const double V = High * 1.1 * D / Scale * Dt; Cx += X / D * V; Cz += Y / D * V; bGlides = Fixed.bOn = false; bMouse = false; Around(); const auto N = Near(Cx, Cz, High * .045 / Scale); if (!N || !Held || N->Sort != MapSort::Road) Hold(N, false); else Held = N; } else if (!bMouse && Held && Held->Sort != MapSort::Road && !bGlides) { Gx = Held->X; Gz = Held->Z; bGlides = true; } // let go near a place, and it draws the cursor in
	}

	// ---- signs and words
	void MapView::Pin(Sheet& S, const MapPlace& P, Spot2 At, double R, double On) const
	{
		const Ink Face_ = MapMix({.055, .064, .078, .96}, MapOrange, On); S.Band({At.X, At.Y + R * .12}, 0, 360, 0, R * 1.28, MapDark.Faded(.35)); S.Band(At, 0, 360, 0, R, Face_); S.Band(At, 0, 360, R * .87, R * 1.02, MapWhite.Faded(Mix(.82, 1, On))); const double X = At.X, Y = At.Y, K = R * .62;
		if (P.Sort == MapSort::Gas) { S.Box(X - K * .62, Y - K * .82, K * .92, K * 1.60, MapWhite, K * .16); S.Box(X - K * .46, Y - K * .62, K * .60, K * .46, Face_, K * .06); S.Box(X - K * .78, Y + K * .70, K * 1.24, K * .20, MapWhite, K * .05); S.Line({{X + K * .30, Y + K * .02}, {X + K * .58, Y + K * .06}, {X + K * .60, Y + K * .50}, {X + K * .84, Y + K * .48}, {X + K * .84, Y - K * .36}, {X + K * .56, Y - K * .66}}, K * .17, MapWhite); }
		else if (P.Sort == MapSort::Photo) { S.Box(X - K * .92, Y - K * .48, K * 1.84, K * 1.22, MapWhite, K * .22); S.Box(X - K * .38, Y - K * .74, K * .76, K * .40, MapWhite, K * .12); S.Band({X, Y + K * .12}, 0, 360, 0, K * .44, Face_); S.Band({X, Y + K * .12}, 0, 360, 0, K * .24, MapWhite); }
		else { for (const double E : {-1., 0., 1.}) S.Box(X - K * .52 + E * K * .20 - K * .055, Y - K * .86, K * .11, K * .62, MapWhite, K * .05); S.Band({X - K * .52, Y - K * .28}, 180, 360, 0, K * .27, MapWhite); S.Box(X - K * .61, Y - K * .3, K * .18, K * 1.16, MapWhite, K * .08); S.Fill({{X + K * .34, Y + K * .12}, {X + K * .34, Y - K * .55}, {X + K * .50, Y - K * .84}, {X + K * .64, Y - K * .86}, {X + K * .64, Y + K * .12}}, MapWhite); S.Box(X + K * .46, Y - K * .1, K * .18, K * .96, MapWhite, K * .08); }
	}
	static void MapArrow(Sheet& S, Spot2 At, double Yaw, double R, const Ink& C, const Ink& Rim)
	{
		const double Cs = std::cos(-Yaw), Sn = std::sin(-Yaw); const auto Ring = [&](double Grow, bool bRight) { const double F = R * Grow; const auto Q = [&](double X, double Y) { return Spot2{At.X + (X * Cs - Y * Sn) * F, At.Y + (X * Sn + Y * Cs) * F}; }; return bRight ? std::vector<Spot2>{Q(0, -1.25), Q(.86, 1), Q(0, .52)} : std::vector<Spot2>{Q(0, -1.25), Q(0, .52), Q(-.86, 1)}; };
		for (const bool b : {false, true}) S.Fill(Ring(1.42, b), Rim); for (const bool b : {false, true}) S.Fill(Ring(1, b), b ? C : MapMix(C, MapWhite, .16));
	}
	static void MapWord(Sheet& S, Face F, double X, double Y, double Size, const std::string& T, const Ink& C, double Align, bool bLight = false) { if (!bLight) S.Text(F, X, Y, Size, T, MapDark.Faded(.38 * C.A), Align, 1, Size * .34); S.Text(F, X, Y, Size, T, MapDark.Faded((bLight ? .88 : .72) * C.A), Align, 1, Size * (bLight ? .21 : .17)); S.Text(F, X, Y, Size, T, C, Align); } // readable on any ground
	static std::string MapFar(double Metres, bool bMiles) { char B[24]; const double V = bMiles ? Metres / 1609.34 : Metres / 1000; std::snprintf(B, sizeof B, V < 10 ? "%.1f %s" : "%.0f %s", V, bMiles ? "mi" : "km"); return B; }
	void MapView::Card(Sheet& S, const MapState& M, double U, double Dt)
	{
		Came = std::min(1., Came + Dt / .28); Button = {0, 0, 0, 0}; if (!Held) return; const double E = 1 - std::pow(1 - Came, 3), Was = S.Fade; S.Fade = Was * E; const std::string& T = Held->Name; const double Size = std::min(4.4 * U, 4.4 * U * 33 * U / std::max(1., Sheet::Width(Face::Strong, 4.4 * U, T))), W = std::max(30 * U, Sheet::Width(Face::Strong, Size, T) + 9 * U), H = 17.4 * U, X = S.Wide - 4 * U - W + (1 - E) * 3 * U, Y = S.High - 10.5 * U - H;
		static const char* const Kinds[] = {"GAS STATION", "PHOTO SPOT", "FOOD AND DRINK", "FRIEND", "ROAD"}; const Ink Top{.095, .106, .125, .95}, Low{.035, .040, .050, .97}; S.Shade(X, Y, W, H, Top, Top, Low, Low); S.Box(X, Y, .45 * U, H, MapOrange); S.Text(Face::Medium, X + 2.4 * U, Y + 3.3 * U, 1.7 * U, Kinds[size_t(Held->Sort)], MapOrange, 0, 1, 0, 0, .09); S.Text(Face::Strong, X + 2.2 * U, Y + 7.6 * U, Size, T, MapWhite);
		const double Dx = Held->X - M.X, Dz = Held->Z - M.Z, D = std::hypot(Dx, Dz); static const char* const Ways[] = {"north", "north-east", "east", "south-east", "south", "south-west", "west", "north-west"}; S.Text(Face::Plain, X + 2.4 * U, Y + 10.3 * U, 2 * U, D < 60 ? "You are here" : MapFar(D, M.bMiles) + " to the " + Ways[size_t(std::lround(std::atan2(Dx, -Dz) / (Pi / 4)) + 8) % 8], MapWhite.Faded(.72));
		const double By = Y + H - 5.3 * U, Bh = 3.7 * U, Bx = X + 2.4 * U, Bw = W - 4.8 * U; if (!M.bMayGo) { S.Text(Face::Plain, Bx, By + 2.5 * U, 1.9 * U, M.Why.empty() ? "Not just now" : M.Why, MapWhite.Faded(.6)); S.Fade = Was; return; }
		Button = {Bx, By, Bx + Bw, By + Bh}; const bool bOver = bMouse && Pointer.X > Bx && Pointer.X < Bx + Bw && Pointer.Y > By && Pointer.Y < By + Bh; const Ink B0 = bOver ? MapMix(MapOrange, MapWhite, .18) : MapOrange, B1 = MapMix(B0, MapDark, .22); S.Shade(Bx, By, Bw, Bh, B0, B0, B1, B1); S.Text(Face::Strong, Bx + Bw / 2, By + 2.62 * U, 2.35 * U, Held->Sort == MapSort::Friend ? "GO TO " + T : "GO THERE", MapWhite, .5); const std::string K = M.bPad ? "A" : "Enter"; const double Kw = Sheet::Width(Face::Medium, 1.5 * U, K) + 1.2 * U; S.Box(Bx + Bw - Kw - .8 * U, By + .85 * U, Kw, 2 * U, MapDark.Faded(.30), .35 * U); S.Text(Face::Medium, Bx + Bw - Kw / 2 - .8 * U, By + 2.38 * U, 1.5 * U, K, MapWhite, .5); S.Fade = Was;
	}

	void MapView::Draw(Sheet& S, const MapState& M, double Dt)
	{
		Shown = Clamp(Shown + (bOpen ? Dt : -Dt) / .18, 0, 1); if (Shown <= 0) return; Round++; Time += Dt; Crew = M.Friends; Mx = M.X; Mz = M.Z; Wide = S.Wide; High = S.High; const double U = High / 100, Was = S.Fade; S.Fade = Was * Shown * Shown * (3 - 2 * Shown);
		Mid = {Wide / 2, High * .515}; Fit = std::min((Wide - 16 * U) / (X1 - X0), High * .74 / (Z1 - Z0)); Now_ *= std::pow(Want / Now_, 1 - std::exp(-Dt * 11)); if (std::abs(Now_ / Want - 1) < .002) Now_ = Want; Scale = Fit * Now_; if (bGlides) Fixed.bOn = false; if (Fixed.bOn) { Cx = Fixed.X - (Fixed.At.X - Mid.X) / Scale; Cz = Fixed.Z - (Fixed.At.Y - Mid.Y) / Scale; Fixed.bOn = Now_ != Want; } if (bGlides) { const double K = 1 - std::exp(-Dt * 11); Cx += (Gx - Cx) * K; Cz += (Gz - Cz) * K; if (std::hypot(Gx - Cx, Gz - Cz) * Scale < .3) { Cx = Gx; Cz = Gz; bGlides = false; } } Around();
		if (Held && Held->Sort == MapSort::Friend) for (const MapFriend& F : Crew) if (F.Nr == Held->Friend) { Held->X = F.X; Held->Z = F.Z; Held->At = {F.X, F.Z, F.Yaw}; }
		S.Box(-2, -2, Wide + 4, High + 4, {.022, .030, .038, 1}); int L = 0; while (L < MapTop && MapBase * double(1 << L) * Scale < .85 * U) L++; Land(S, L, bGlides || Now_ != Want ? 3 : 6); Roads(S, U);

		// What stands on it: the names go where there is still room, the most important first.
		struct Room { double X0, Y0, X1, Y1; }; std::vector<Room> Taken{{0, 0, Wide, 13 * U}, {0, High - 7 * U, Wide, High}}; const auto Name_ = [&](Spot2 At, double Off, Face F, double Size, const std::string& T, const Ink& C, bool bMust) { const double W = Sheet::Width(F, Size, T), H = Size * .8; for (const auto& [Dx, Dy, A] : {std::array<double, 3>{0, Off + H * 1.05, .5}, {Off * 1.15, H * .42, 0}, {-Off * 1.15, H * .42, 1}, {0, -Off - H * .25, .5}}) { const double X = At.X + Dx, Y = At.Y + Dy; const Room R{X - W * A - .4 * U, Y - H - .2 * U, X + W * (1 - A) + .4 * U, Y + .3 * U}; if (R.X0 < U || R.X1 > Wide - U) continue; bool bFree = true; for (const Room& O : Taken) bFree &= R.X1 < O.X0 || R.X0 > O.X1 || R.Y1 < O.Y0 || R.Y0 > O.Y1; if (!bFree) continue; Taken.push_back(R); MapWord(S, F, X, Y, Size, T, C, A, Places.size() > 20 && !bMust); return; } if (bMust) MapWord(S, F, At.X, At.Y + Off + H * 1.05, Size, T, C, .5); };
		const auto Seen = [&](Spot2 P, double By) { return P.X > -By && P.X < Wide + By && P.Y > -By && P.Y < High + By; }; const double Big = Mix(1.45, 1.95, Clamp((Now_ - 1) / 4, 0, 1)) * U; const Spot2 Me = To(M.X, M.Z); const auto Block = [&](Spot2 P, double R) { Taken.push_back({P.X - R, P.Y - R, P.X + R, P.Y + R}); }; Block(Me, 1.6 * U);
		if (Held) Taken.push_back({Wide - 42 * U, High - 28.5 * U, Wide, High}); for (const MapPlace& P : Places) Block(To(P.X, P.Z), Big); for (const MapFriend& F : Crew) Block(To(F.X, F.Z), 1.3 * U);
		const auto Is = [](const std::optional<Aim>& A, double X, double Z) { return A && A->X == X && A->Z == Z; }; for (const bool bTop : {false, true}) for (const MapPlace& P : Places) { const bool bHeld = Is(Held, P.X, P.Z), bOver = Is(Over, P.X, P.Z); const Spot2 At = To(P.X, P.Z); if ((bHeld || bOver) != bTop || !Seen(At, 4 * U)) continue; if (bHeld) { const double T = std::fmod(Time / 1.5, 1.); S.Band(At, 0, 360, Big * (1.2 + T * 1.3), Big * (1.34 + T * 1.3), MapOrange.Faded((1 - T) * .8)); } Pin(S, P, At, Big * (bHeld ? 1.22 : bOver ? 1.14 : 1), bHeld ? 1 : bOver ? .55 : 0); }
		if (const auto& A = Held && Held->Sort == MapSort::Road ? Held : Over; A && A->Sort == MapSort::Road) { const Spot2 At = To(A->X, A->Z); S.Band(At, 0, 360, 0, .95 * U, MapDark.Faded(.5)); S.Band(At, 0, 360, 0, .62 * U, MapOrange); S.Band(At, 0, 360, .62 * U, .84 * U, MapWhite); }
		if (M.bFinish) if (const Spot2 At = To(M.Fx, M.Fz); Seen(At, U)) { S.Line({{At.X, At.Y}, {At.X, At.Y - 3 * U}}, .42 * U, MapWhite); for (int K = 0; K < 8; K++) S.Box(At.X + K % 4 * .72 * U, At.Y - (3 - K / 4 * .72) * U, .74 * U, .74 * U, (K + K / 4) % 2 ? (Ink{.03, .035, .045, 1}) : MapWhite); } // the finish of a race
		for (const auto& C : M.Police) { const Spot2 At = To(C[0], C[1]); const bool bRed = std::fmod(Time, .5) < .25; const Ink I = bRed ? Ink{1, .20, .16, 1} : Ink{.20, .46, 1, 1}; if (!Seen(At, U)) continue; S.Band(At, 0, 360, 0, 2.6 * U, I.Faded(.16)); MapArrow(S, At, C[2], .95 * U, I, MapWhite); }
		for (const MapFriend& F : Crew)
		{
			Spot2 At = To(F.X, F.Z); const Ink C = MapInk(F.Paint); const double X = Clamp(At.X, 3 * U, Wide - 3 * U), Y = Clamp(At.Y, 14 * U, High - 9 * U); if (X != At.X || Y != At.Y) { const double A = std::atan2(At.X - X, -(At.Y - Y)); At = {X, Y}; S.Band(At, 0, 360, 0, 1.2 * U, C); S.Band(At, 0, 360, 1.05 * U, 1.3 * U, MapWhite); MapArrow(S, {X + std::sin(A) * 2.1 * U, Y - std::cos(A) * 2.1 * U}, -A, .42 * U, MapWhite, MapDark); Name_(At, 1.5 * U, Face::Strong, 1.8 * U, F.Name, MapWhite, true); continue; } // out of view: on the edge, in its direction
			if (Is(Held, F.X, F.Z)) { const double T = std::fmod(Time / 1.5, 1.); S.Band(At, 0, 360, 1.7 * U + T * 2 * U, 1.9 * U + T * 2 * U, MapOrange.Faded((1 - T) * .8)); } if (F.bTalks) S.Band(At, 0, 360, 1.9 * U, 2.1 * U, MapOrange); MapArrow(S, At, F.Yaw, 1.05 * U, C, MapWhite); Name_(At, 1.75 * U, Face::Strong, 2 * U, F.Name, MapWhite, true);
		}
		{ const double A = -M.Yaw * 180 / Pi + 90; S.Band(Me, 0, 360, 0, 2.5 * U, MapOrange.Faded(.16 + .06 * std::sin(Time * 3))); for (int K = 0; K < 5; K++) S.Band(Me, A - 26 + K * 1.5, A + 26 - K * 1.5, 1.2 * U, (6.2 - K * .9) * U, MapOrange.Faded(.055)); MapArrow(S, Me, M.Yaw, 1.32 * U, MapOrange, MapWhite); }
		for (const bool bTop : {true, false}) for (const MapPlace& P : Places) if (const Spot2 At = To(P.X, P.Z); Seen(At, 0) && (Is(Held, P.X, P.Z) || Is(Over, P.X, P.Z)) == bTop) Name_(At, Big * 1.25, bTop ? Face::Strong : Face::Medium, (bTop ? 2.2 : 1.85) * U, P.Name, bTop ? MapWhite : MapWhite.Faded(.92), bTop);
		for (const RideMap::Name& N : Areas) if (const Spot2 At = To(N.X, N.Z); Seen(At, 0)) Name_(At, -.6 * U, Face::Medium, 1.75 * U, N.Is, {.80, .88, 1, .80}, false); /* neighborhoods */ if (Areas.empty() || Now_ > 1.7) /* on the big map only from closer by */ for (const auto& [T, Point_] : Names) if (!T.empty()) { const RoadPoint& P = Map.Points()[size_t(Point_)]; const Spot2 At = To(double(P.X), double(P.Z)); if (Seen(At, 0)) Name_(At, .9 * U, Face::Plain, 1.6 * U, T, {1, .86, .70, .85}, false); }
		if (M.bPad && !bMouse && !Held) { const Spot2 C = Mid; for (const double A : {0., 90., 180., 270.}) S.Band(C, A + 18, A + 72, 1.7 * U, 1.95 * U, MapWhite.Faded(.9)); S.Band(C, 0, 360, 0, .22 * U, MapWhite); } // the cursor of the stick

		// Round about it: where one is, what there is, how far a mile is, and the keys.
		const Ink None = MapDark.Faded(0); S.Shade(0, 0, Wide, 17 * U, MapDark.Faded(.86), MapDark.Faded(.86), None, None); S.Shade(0, High - 15 * U, Wide, 15 * U, None, None, MapDark.Faded(.90), MapDark.Faded(.90)); S.Shade(0, 0, 9 * U, High, MapDark.Faded(.45), None, MapDark.Faded(.45), None); S.Shade(Wide - 9 * U, 0, 9 * U, High, None, MapDark.Faded(.45), None, MapDark.Faded(.45));
		std::string Title = Name == "world" ? "open world" : Name; for (char& C : Title) C = char(std::toupper(uint8_t(C))); S.Box(4 * U, 4.3 * U, .5 * U, 6.1 * U, MapOrange, 0, .5 * U); S.Text(Face::Strong, 6 * U, 8.1 * U, 5.4 * U, Title.empty() ? "MAP" : Title, MapWhite); char Long[48]; const int Mi = int(std::lround(M.bMiles ? Miles : Miles * 1.60934)), Nm = int(Places.size()); std::snprintf(Long, sizeof Long, "%d %s of road,  %d %s to stop", Mi, M.bMiles ? "miles" : "km", Nm, Nm == 1 ? "place" : "places"); S.Text(Face::Plain, 6.1 * U, 10.7 * U, 1.9 * U, Long, MapWhite.Faded(.72)); if (!M.Says.empty()) S.Text(Face::Strong, Wide - 4 * U, 7.6 * U, 2.7 * U, M.Says, MapWhite, 1);
		{ const Spot2 C{Wide - 5.4 * U, 12.4 * U}; S.Fill({{C.X, C.Y - 1.9 * U}, {C.X + .75 * U, C.Y + .1 * U}, {C.X - .75 * U, C.Y + .1 * U}}, MapOrange); S.Text(Face::Strong, C.X - .1 * U, C.Y + 2.1 * U, 2.1 * U, "N", MapWhite, .5); }
		{ const double One = M.bMiles ? 1609.34 : 1000; double Step = One * 2; while (Step * Scale > 22 * U) Step /= 2; const double W = Step * Scale, X = 4 * U, Y = High - 10.4 * U; S.Box(X, Y, W, .22 * U, MapWhite.Faded(.9)); S.Box(X, Y - .7 * U, .22 * U, .92 * U, MapWhite.Faded(.9)); S.Box(X + W - .22 * U, Y - .7 * U, .22 * U, .92 * U, MapWhite.Faded(.9)); char B[24]; const double V = Step / One; std::snprintf(B, sizeof B, V >= .95 ? "%.0f %s" : V > .2 ? "%.2g %s" : "%.2f %s", V, M.bMiles ? "mi" : "km"); S.Text(Face::Medium, X + .1 * U, Y - 1.2 * U, 1.6 * U, B, MapWhite.Faded(.85)); }
		{ const std::vector<std::pair<const char*, const char*>> Keys = M.bPad ? std::vector<std::pair<const char*, const char*>>{{"Left stick", "Move"}, {"Right stick", "Zoom"}, {"Left Right", "Next place"}, {"Y", "Where am I"}, {"B", "Close"}} : std::vector<std::pair<const char*, const char*>>{{"Wheel", "Zoom"}, {"Drag", "Move"}, {"Tab", "Next place"}, {"Space", "Where am I"}, {"G", "Close"}}; double X = 4 * U; const double Y = High - 3.2 * U; for (const auto& [A, B] : Keys) { const double W = Sheet::Width(Face::Medium, 1.6 * U, A) + 1.3 * U; S.Box(X, Y - 1.65 * U, W, 2.3 * U, MapWhite.Faded(.14), .4 * U); S.Text(Face::Medium, X + .65 * U, Y, 1.6 * U, A, MapWhite); X += W + .7 * U; X += S.Text(Face::Plain, X, Y, 1.75 * U, B, MapWhite.Faded(.75)) + 2.2 * U; } }
		Card(S, M, U, Dt); S.Fade = Was;
	}
}
