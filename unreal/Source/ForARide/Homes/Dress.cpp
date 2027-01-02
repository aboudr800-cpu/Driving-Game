#include "Homes/Dress.h"
#include <cmath>
#include <sstream>

namespace Ride::Homes
{
	// ---- places in places
	static Vec DressTurned(const Pose& P, const Vec& V) { const Vec Q{P.Qx, P.Qy, P.Qz}, T = Q.Cross(V) * 2; return V + T * P.Qw + Q.Cross(T); }
	Vec Pose::Point(const Vec& P) const { return Vec{X, Y, Z} + DressTurned(*this, {P.X * Sx, P.Y * Sy, P.Z * Sz}); }
	Pose Pose::operator*(const Pose& B) const
	{
		const Vec P = Point({B.X, B.Y, B.Z}); return {P.X, P.Y, P.Z, Qw * B.Qx + Qx * B.Qw + Qy * B.Qz - Qz * B.Qy, Qw * B.Qy - Qx * B.Qz + Qy * B.Qw + Qz * B.Qx, Qw * B.Qz + Qx * B.Qy - Qy * B.Qx + Qz * B.Qw, Qw * B.Qw - Qx * B.Qx - Qy * B.Qy - Qz * B.Qz, Sx * B.Sx, Sy * B.Sy, Sz * B.Sz};
	}
	static Pose DressYaw(double A) { Pose P; P.Qz = std::sin(A / 2); P.Qw = std::cos(A / 2); return P; } static Pose DressAt(double X, double Y, double Z) { Pose P; P.X = X; P.Y = Y; P.Z = Z; return P; }
	Pose Standing(double X, double Z, double Y, double Turn) { Pose P = DressYaw(-Turn); P.X = -Z; P.Y = X; P.Z = Y; return P; }

	// ---- light
	Tone ToneOf(const Glow& G)
	{
		const double B = std::pow(Clamp(G.Bright, .05, 1) / .8, 1.7); if (G.Tint >= 0) { const auto Of = [&](int Off) { const double H = std::fmod(G.Tint / 60. + Off, 6.); return .05 + .95 * Clamp(std::abs(H - 3) - 1, 0, 1); }; return {Of(0), Of(4), Of(2), B * 1.25}; }
		const double W = Clamp(G.Warm, 0, 1) * 2 - 1; return W < 0 ? Tone{1, 1 + W * .20, 1 + W * .46, B} : Tone{1 - W * .10, 1 + W * .03, 1 + W * .22, B}; // half way is the light as each lamp was made
	}

	// ---- the file
	static bool DressPose(std::istream& In, Pose& P) { In >> P.X >> P.Y >> P.Z >> P.Qx >> P.Qy >> P.Qz >> P.Qw >> P.Sx >> P.Sy >> P.Sz; const double Q = std::hypot(std::hypot(P.Qx, P.Qy), std::hypot(P.Qz, P.Qw)); if (!In || !(Q > .5) || !(std::abs(P.X) + std::abs(P.Y) + std::abs(P.Z) < 1e4) || !(std::abs(P.Sx) + std::abs(P.Sy) + std::abs(P.Sz) < 1e3)) return false; P.Qx /= Q; P.Qy /= Q; P.Qz /= Q; P.Qw /= Q; return true; }
	bool Parts::Read(const std::string& Text)
	{
		*this = Parts(); std::istringstream Lines(Text); std::string L, W; Group* On = nullptr;
		while (std::getline(Lines, L))
		{
			std::istringstream In(L); if (!(In >> W) || W[0] == '#') continue;
			if (W == "wear") { std::string P, C, M; if (!(In >> P >> C >> M)) return false; Skins[P + " " + C] = M; }
			else if (W == "group") { std::string N; int B = 0; if (!(In >> N >> B)) return false; On = &Groups[N]; On->bMesh = B != 0; if (B) All.insert(N); }
			else if (W == "prop") { Thing T; if (!On || !(In >> T.Mesh) || !DressPose(In, T.At)) return false; All.insert(T.Mesh); On->In.Things.push_back(std::move(T)); }
			else if (W == "lamp") { Bulb B; std::string K; if (!On || !(In >> K >> B.At.X >> B.At.Y >> B.At.Z >> B.Way.X >> B.Way.Y >> B.Way.Z >> B.Up.X >> B.Up.Y >> B.Up.Z >> B.Sx >> B.Sy >> B.Power >> B.Red >> B.Green >> B.Blue >> B.Angle)) return false; B.bSpot = K == "spot"; On->In.Bulbs.push_back(B); }
			else if (W == "thing") { std::string H, P; Row R; if (!(In >> H >> P >> R.Choice >> R.Mesh) || !DressPose(In, R.At)) return false; int K = 0, Q = 0; while (K < int(Kind::Count) && H != IdOf(Kind(K))) K++; while (Q < int(Part::Count) && P != IdOf(Part(Q))) Q++; if (K == int(Kind::Count) || Q == int(Part::Count)) return false; Rows[{K, Q}].push_back(std::move(R)); }
			else if (W == "letter") { int C = 0; double A = 0; if (!(In >> C >> A)) return false; if (C >= 0 && C < 128) Wide[size_t(C)] = Clamp(A, 0, 3); }
			else return false;
		}
		return Groups.count("glass_body") && Groups.count("tower_body") && Groups.count("estate_body") && Groups.count("shop_body");
	}

	// ---- what stands where
	void Parts::Add(Set& To, const std::string& Name, const Pose& At) const
	{
		const auto G = Groups.find(Name); if (G == Groups.end()) return; if (G->second.bMesh) To.Things.push_back({Name, At}); for (const Thing& T : G->second.In.Things) To.Things.push_back({T.Mesh, At * T.At});
		for (Bulb B : G->second.In.Bulbs) { B.At = At.Point(B.At); B.Way = DressTurned(At, B.Way); B.Up = DressTurned(At, B.Up); To.Bulbs.push_back(B); }
	}
	Set Parts::Bare(Kind K) const { Set S; Add(S, std::string(IdOf(K)) + "_body", {}); return S; }
	Set Parts::Of(Kind K, Part P, const Look& L, const std::string& Name, int Logo) const
	{
		Set S; const auto& C = ChoicesOf(P); if (!Homes::Has(K, P) || L.Of[size_t(P)] >= C.size()) return S; const std::string Id = C[L.Of[size_t(P)]].Id; if (P != Part::GarageDoor) Add(S, std::string(IdOf(K)) + "_" + IdOf(P) + "_" + Id, {}); // the garage doors move
		if (const auto R = Rows.find({int(K), int(P)}); R != Rows.end()) for (const Row& T : R->second) if (T.Choice == Id)
		{
			if (T.Mesh.rfind("letters_", 0) != 0) { Add(S, T.Mesh, T.At); continue; }
			const bool bNeon = Id == "neon"; const double High = .75; const Pose At = T.At * DressAt(0, 0, 1.35); const std::string Style = T.Mesh.substr(8), Mark = "logo" + Style + std::to_string(Logo); const bool bLogo = Logo > 0 && All.count(Mark); auto W = Write(Name, Style, High, bLogo ? 4.2 : 5); if (W.empty()) continue; double Half = std::abs(W.front().At.Y) + .2;
			if (bLogo) { const double Em = W.front().At.Sz, Size = Em * .95, Room = Size + Em * .22; for (Thing& Q : W) Q.At.Y += Room / 2; Thing M{Mark, DressAt(0, -Half + .2 + Room / 2 - Em * .22 - Size / 2, Em * .35)}; M.At.Sx = M.At.Sy = M.At.Sz = Size; W.push_back(std::move(M)); Half += Room / 2; } // a little higher than the letters, its middle at theirs
			 for (Thing& Q : W) { Q.At = At * Q.At; S.Things.push_back(std::move(Q)); }
			for (const double Up : {-.35, 1.}) { Bulb B; B.At = At.Point({-.35, 0, .28}); B.Way = DressTurned(At, {bNeon && Up < 0 ? -.9285 : 1., 0, bNeon && Up < 0 ? -.3714 : 0.}); B.Up = DressTurned(At, {0, 1, 0}); B.Sx = Half * 2; B.Sy = .4; B.Power = bNeon ? 26 : 15; B.Red = 1; B.Green = bNeon ? .25 : .72; B.Blue = bNeon ? .05 : .42; if (bNeon || Up > 0) S.Bulbs.push_back(B); }
		}
		return S;
	}
	Set Parts::Cups(Kind K, const Look& L, const Feats& Won) const
	{
		Set S; const auto& C = ChoicesOf(Part::Lounge); const auto R = Rows.find({int(K), int(Part::Lounge)}); if (!Homes::Has(K, Part::Lounge) || L.Of[size_t(Part::Lounge)] >= C.size() || std::string(C[L.Of[size_t(Part::Lounge)]].Id) != "trophies" || R == Rows.end()) return S;
		for (const Row& T : R->second) if (T.Choice == "trophies") for (int F = 0; F < int(Feat::Count); F++) for (int M = 0; M < 3; M++) // gold on the top shelf, at the height of the eyes the silver ones
		{
			const Pose At = T.At * DressAt(0, -2.3 + F * .575, .785 + .6 * M); if (M < Won.Level(Feat(F))) Add(S, std::string("cup_") + InfoOf(Feat(F)).Id + "_" + MetalNames[size_t(M)], At * DressAt(-.18, 0, 0)); Add(S, "cup_plate", At * DressAt(-.345, 0, 0));
			Pose Back; Back.Qy = std::sin(7.5 * Pi / 180); Back.Qw = std::cos(7.5 * Pi / 180); const Pose Face = At * DressAt(-.352, 0, 0) * Back; const auto Lines = Won.Plate(Feat(F), M); const auto Put = [&](const std::string& Says, double High, double Up) { for (Thing& Q : Write(Says, "ink", High, .39)) { Q.At = Face * DressAt(0, 0, Up) * Q.At; S.Things.push_back(std::move(Q)); } }; Put(Lines[0], .026, Lines[1].empty() ? .024 : .036); Put(Lines[1], .019, .013);
		}
		return S;
	}
	const std::string& Parts::Wears(const std::string& Slot, const Look& L) const
	{
		if (Slot.empty() || Slot[0] != '@') return Slot; for (int P = 0; P < int(Part::Count); P++) if (Slot.compare(1, std::string::npos, IdOf(Part(P))) == 0) if (const auto& C = ChoicesOf(Part(P)); L.Of[size_t(P)] < C.size()) if (const auto S = Skins.find(Slot.substr(1) + " " + C[L.Of[size_t(P)]].Id); S != Skins.end()) return S->second;
		return Slot;
	}
	std::vector<Thing> Parts::Write(const std::string& Text, const std::string& Style, double High, double Most) const
	{
		std::vector<Thing> R; double W = 0; for (const char C : Text) if (C >= 32 && C < 127) W += Wide[size_t(C)]; if (W <= 0) return R; const double S = std::min(High, Most / W); double At = -W * S / 2;
		for (const char C : Text) if (C >= 32 && C < 127) { const std::string N = Style + std::to_string(int(C)); if (C != 32 && All.count(N)) { Thing T{N, DressAt(0, At, 0)}; T.At.Sx = T.At.Sy = T.At.Sz = S; R.push_back(std::move(T)); } At += Wide[size_t(C)] * S; }
		return R;
	}
	Set Parts::Place(Kind K, int Nr, const Parked& Is, const std::string& Line, const std::string& Under) const
	{
		Set S; const auto& A = SpotsOf(K); if (Nr < 0 || Nr >= int(A.size())) return S; const Spot& P = A[size_t(Nr)]; const double Y = GarageOf(K); const Pose At = Standing(P.X, P.Z, Y, P.Yaw);
		if (P.bCanTurn) Add(S, "TurntableRing", At); else if (Is.On == Stand::Lift) Add(S, "LiftPosts", At); else if (Is.On == Stand::Plinth) Add(S, "Stage", At);
		if (!Is.bPlate || Is.Car.empty() || Line.empty()) return S;
		const double Out = P.bCanTurn ? 3.35 : 1.62, Ahead = P.bCanTurn ? 0 : 2.05; const Pose Stand_ = Standing(P.X, P.Z, Y, P.bCanTurn ? 0 : P.Yaw) * (P.bCanTurn ? DressAt(-Out, 0, 0) : DressAt(-Ahead, -Out, 0)); Add(S, "PlateStand", Stand_); // before the turntable, at the nose of the others
		Pose Tilt; Tilt.Qy = std::sin(-32 * Pi / 360); Tilt.Qw = std::cos(32 * Pi / 360); const Pose Face = Stand_ * DressAt(-.02, 0, .16) * Tilt; // the letters stand upright by nature: they are laid down on the plate
		Pose Flat; Flat.Qy = std::sin(Pi / 4); Flat.Qw = std::cos(Pi / 4); const auto Lay = [&](const std::string& T, double High, double Down) { for (Thing& Q : Write(T, "ink", High, .5)) { Q.At = Face * DressAt(-Down, 0, .002) * Flat * Q.At; S.Things.push_back(std::move(Q)); } };
		Lay(Line, .075, Under.empty() ? .02 : -.015); Lay(Under, .05, .075); return S;
	}

	// ---- what moves
	std::vector<Thing> Parts::Moving(const Site& S, const Home* H) const
	{
		std::vector<Thing> R; const Look& L = H ? H->Done : S.Wearing(); const std::string House = IdOf(S.Of); const auto Put = [&](const std::string& M, const Pose& At) { if (All.count(M)) R.push_back({M, At}); };
		for (size_t I = 0; I < S.Is.Doors.size(); I++)
		{
			const auto& D = S.Is.Doors[I]; const double Open = S.Open[I]; const Pose At = Standing(D.X, D.Z, D.Low, D.Uz != 0 ? Pi / 2 : 0); // along Y the door's own way
			if (D.Is == Plan::Slides) for (const double Way : {-1., 1.}) Put(House + (D.A > 1.1 ? "_slider12" : "_slider10"), At * DressAt(Open > 0 ? .07 * std::min(1., Open * 6) : 0, Way * D.A * (.5 + .94 * Open), 0));
			else if (D.Is == Plan::Rolls)
			{
				const std::string M = House + "_gdoor_" + ChoicesOf(Part::GarageDoor)[L.Of[size_t(Part::GarageDoor)]].Id; const Pose Way = Standing(D.X, D.Z, D.Low, D.Uz != 0 ? -Pi / 2 : 0);
				for (int N = 0; N < Panels; N++) { const Leaf E = LeafAt(Open, N, D.High - D.Low); Pose Tip; Tip.Qy = std::sin(E.Tip * Pi / 4); Tip.Qw = std::cos(E.Tip * Pi / 4); Put(M, Way * DressAt(E.In, 0, E.Up) * Tip); }
			}
			else for (const int Half : {0, 1}) Put("ElevatorDoor", At * DressAt(Half ? 0 : .07, 0, 1.75 * Half + (Half ? 1.75 : -1.75) * Open));
		}
		if (S.Is.Platform) { const auto& P = *S.Is.Platform; Put("Elevator", Standing((P.X0 + P.X1) / 2, (P.Z0 + P.Z1) / 2, S.Deck, 0)); }
		for (size_t I = 0; I < S.Is.Spots.size(); I++)
		{
			const Spot& P = S.Is.Spots[I]; const double Y = GarageOf(S.Of);
			if (P.bCanTurn) Put("Turntable", Standing(P.X, P.Z, Y, S.Turn[I])); else if (H && I < H->Garage.size() && H->Garage[I].On == Stand::Lift) Put("LiftDeck", Standing(P.X, P.Z, Y + .012 + S.Up[I], P.Yaw));
		}
		return R;
	}
	Tone PartyTone(double Clock, int Lamp, double Beat) // from violet over magenta to amber and back within a minute and a half, neighbors a little apart; one in four stays warm, so that faces keep their color
	{
		if (Lamp % 4 == 0) return {1, .74, .5, .45 + .1 * Beat}; const double A = .5 + .5 * std::sin(Clock * 2 * Pi / 90 + Lamp * .9), B = .5 + .5 * std::sin(Clock * 2 * Pi / 61 + Lamp * 1.7); return {Mix(.30, 1., A), Mix(.08, .34, A * B), Mix(1., .22, A * A), .5 + .3 * B + .35 * Clamp(Beat, 0, 1)};
	}
	bool IsFish(const std::string& Mesh) { return Mesh.rfind("_Fish_", 0) == 0; }
	Pose Swims(const Thing& F, int Nr, double Clock)
	{
		const bool bShoal = F.Mesh.find("neon") != std::string::npos; const double Own = bShoal ? .11 * std::sin(Nr * 2.4) : Nr * 1.7, W = bShoal ? .23 : .13 + .02 * (Nr % 4), A = W * Clock + Own, S = std::max(.01, F.At.Sx), Long = bShoal ? .20 : .11, Deep = .025; // in metres; the head is along Y
		const double Vy = -Long * std::sin(A), Vx = Deep * std::cos(A); Pose P = DressYaw(-std::atan2(Vx, Vy)); P.X = Deep * std::sin(A) / S; P.Y = Long * (std::cos(A) - 1) / S; P.Z = .018 * std::sin(Clock * (.5 + .07 * (Nr % 5)) + Nr) / S; const Pose Tail = DressYaw(.10 * std::sin(Clock * (bShoal ? 9 : 2.6) + Nr * 1.3)); return F.At * P * Tail;
	}
}
