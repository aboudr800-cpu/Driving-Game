#include "Wheels/WheelFit.h"
#include "Driving/CarSpec.h"
#include <algorithm>
#include <cmath>

namespace Ride
{
	struct FitEnd { double R, Size, Width, Lean; std::array<double, 2> Out; double Hub; std::array<double, 9> Lip; double Gap, Wall, Disc, Back, Big, Fore; double Skin[4][9]; };
	struct FitCar { std::string Id; FitEnd End[2]; };
	static const std::vector<FitCar>& Fits() { static const std::vector<FitCar> L = {
#define FIT_ENDS
#include "Fit.inc"
#include "PrizeFit.inc"
#undef FIT_ENDS
	}; return L; }
	static const double Thick[][18] = {
#define FIT_THICK
#include "Fit.inc"
#undef FIT_THICK
	};
	const std::vector<RimStyle>& RimStyles() { static const std::vector<RimStyle> L = {
#define FIT_STYLES
#include "Fit.inc"
#undef FIT_STYLES
	}; return L; }
	const std::vector<RimFinish>& RimFinishes() { static const std::vector<RimFinish> L = {
#define FIT_FINISHES
#include "Fit.inc"
#undef FIT_FINISHES
	}; return L; }
	const std::vector<BodyKit>& Kits() { static const std::vector<BodyKit> L = {
#define FIT_KITS
#include "Fit.inc"
#undef FIT_KITS
	}; return L; }
	int StyleNamed(const std::string& Id) { const auto& L = RimStyles(); for (size_t K = 0; K < L.size(); K++) if (L[K].Id == Id) return int(K); return -1; }
	int CarNr(const std::string& Id) { const auto& L = Fits(); for (size_t K = 0; K < L.size(); K++) if (L[K].Id == Id) return int(K); return -1; }

	static constexpr double In = .0254, Turn = 3.14159265358979323846, Show = .015, Drop = .035;
	struct Span { double Min, Max, Step; }; static constexpr Span SizeSpan{15, 23, 1}, WidthSpan{7, 14, .5}, DeepSpan{0, 1, .05}, OutSpan{-10, 60, 1}, LeanSpan{-14, 0, .1}, PullSpan{0, 1, .05};
	static double Hold(double X, double A, double B) { return std::max(A, std::min(B, X)); }
	static double Mix(double A, double B, double T) { return A + (B - A) * T; }
	static double Round(double X) { return std::floor(X + .5); }
	static double Tidy(double X, double Step) { return Round(Round(X / Step) * Step * 1000) / 1000 + 0.; }
	static const RimStyle& StyleOf(int Nr) { static const RimStyle Any{"", "", "", 0, 1.7, .109, 0, .071, .243, .012, false, false, false}; return Nr >= 0 && size_t(Nr) < RimStyles().size() ? RimStyles()[size_t(Nr)] : Any; }

	// The brake at its own size: where its front lies at each radius, from the middle of the disc. First the bolts of the hat, then the caliper.
	static constexpr double Hat[][2] = {{.106, .0262}, {.116, .0262}, {.1245, .0262}}, Brake[][2] = {{.1325, .0416}, {.135, .0444}, {.138, .0464}, {.147, .0514}, {.155, .0545}, {.162, .0557}, {.1635, .0567}, {.176, .0567}, {.1775, .0558}, {.185, .0539}, {.190, .0515}, {.195, .0481}, {.205, .0409}, {.2148, .0343}};
	static constexpr double Air = .004, Slim = .004, Outer = .2148, SeatR = .254, Bore = .07, Edge = .2625, Flange = .0118, LipOut = .0075, Fold = .012, Thinnest = .024;
	static double Seat(double Size) { return Size * In / 2; }
	static double Grow(double Size) { return (Seat(Size) + Edge - SeatR - Bore) / (Edge - Bore); }
	static double BarrelR(double Size) { return Bore + (.224 - Bore) * Grow(Size); }
	static double Section(double Width, double Stretch) { return Width * In + Mix(.033, -.004, Stretch); }
	static double BrakeOf(const FitEnd& E, double Size) { return std::min(E.Big, (BarrelR(Size) - Air) / Outer); }
	static double Tallest(const FitEnd& E) { return std::min(SizeSpan.Max, std::floor((E.R - Thinnest - Flange) / (In / 2) + 1e-9)); }
	static double Smallest(const FitEnd& E) { return std::min(17., E.Size); }

	struct Place { FitEnd E; int I; int Car; double X, More, Down; std::array<double, 9> Lip; double Gap, Room; };
	static Place PlaceOf(int Car, int I, const FitWith& W)
	{
		const FitEnd& E = Fits()[size_t(Car)].End[size_t(I)]; const BodyKit* K = W.Kit >= 0 && size_t(W.Kit) < Kits().size() ? &Kits()[size_t(W.Kit)] : nullptr; const double Half = Section(E.Width, 0) / 2, Was = E.Out[0] - Half;
		Place P{E, I, Car, E.Out[W.bWide ? 1 : 0] - Half, K ? Hold(K->Flare[size_t(I)], 0, .15) : 0, W.bLowered ? Drop : 0, E.Lip, E.Gap - (W.bLowered ? Drop : 0), Was - Half - Hold(Was - Half - E.Wall - .012, .025, .09)};
		if (P.More != 0)
		{
			for (double& V : P.Lip) V += P.More;
			if (K->Room > 0 && E.Fore != 0) P.E.Fore = E.Fore + Hold(K->Room, 0, .04); }
		return P;
	}

	// How far the outside stands past the arch, and how much room is left inside, both with the rim's middle at X. A leaning wheel turns about its hub: the top goes in, the bottom out.
	struct Reached { double Poke, Inner; };
	static Reached Reach(const Place& P, const RimEnd& S, double X)
	{
		const double A = S.Camber * Turn / 180, C = std::cos(A), N = std::sin(A), B = Section(S.Width, S.Stretch) / 2, F = Seat(S.Size) + Flange; Reached O{-9, 9};
		const double Line[3][2] = {{F, S.Width * In / 2 + LipOut}, {(F + P.E.R) / 2, B}, {P.E.R - .012, B - Mix(.006, .014, S.Stretch)}};
		for (const auto& L : Line) { for (int K = 0; K < 9; K++) O.Poke = std::max(O.Poke, X + L[1] * C + L[0] * std::cos((K * 10 - 40) * Turn / 180) * N - P.Lip[size_t(K)]); O.Inner = std::min(O.Inner, X - L[1] * C + L[0] * N - P.Room); }
		return O;
	}

	// Whether the rim itself comes up past the edge of the arch, and if so how far its outer edge then stands out of the bodywork there. -9: it stays below.
	static double Metal(const Place& P, const RimEnd& S, double X, double Down)
	{
		const double A = S.Camber * Turn / 180, C = std::cos(A), N = std::sin(A), F = Seat(S.Size) + Flange, Z = S.Width * In / 2 + LipOut, Twenty = Turn / 9; double Out = -9;
		for (int K = 0; K < 17; K++)
		{
			const double Across = std::sin((K - 8) * Twenty / 2), Up = std::cos((K - 8) * Twenty / 2), Y = F * Up * C - Z * N + Down, B = F * Across, R = std::hypot(Y, B) * 1000, Q = Hold(std::atan2(B, Y) / Twenty + 4, 0, 7.999); const size_t M = size_t(std::floor(Q));
			const auto At = [&](size_t L) { const double* const V = P.E.Skin[L]; return V[M] + (V[M + 1] - V[M]) * (Q - double(M)); }; const double Over = R - At(0); if (Over < -5) continue;
			const size_t I = Over < 36 ? 0 : 1; const double T = std::max(0., (Over - (I ? 36 : 8)) / 28); Out = std::max(Out, X + Z * C + F * Up * N - P.More - Mix(At(1 + I), At(2 + I), T) / 1000 + Fold);
		}
		return Out;
	}

	// How deep the face can go in front of the brake.
	struct Behind { double K, Face, Own, In; std::array<std::array<double, 2>, 18> Out; }; // Out: how much of the depth is felt at each radius, and what is needed there
	static Behind BehindOf(const Place& P, const RimEnd& S, const RimStyle& Y, double X)
	{
		Behind B; B.K = BrakeOf(P.E, S.Size); const double G = Grow(S.Size); B.Face = S.Width * In / 2 + LipOut - (Y.bMulti ? .028 : Y.Inset); B.Own = P.E.Disc - X; B.In = B.Own - P.E.Back; size_t N = 0; const double* const T0 = Thick[Y.Thick];
		const auto At = [&](double Rho, double Front, double More) { const double R = Rho <= Bore ? Rho : Bore + (Rho - Bore) / G, T = Hold((R - Y.R0) / (Y.R1 - Y.R0), 0, 1), Q = Hold((R - .07) * 100, 0, 16.999); const int M = int(std::floor(Q)); B.Out[N++] = {std::pow(1 - T, Y.P), Mix(T0[M], T0[M + 1], Q - M) / 1000 + Front + More}; };
		At(Bore, .012, 0); for (const auto& H : Hat) At(H[0] * B.K, H[1], Air + .0005); for (const auto& H : Brake) At(H[0] * B.K, P.I ? H[1] - Slim : H[1], Air + .0005); return B;
	}
	static double Shallow(const RimStyle& Y) { return Y.bMulti ? .030 : .006; }
	static double Deepest(const RimStyle& Y) { return Y.bMulti ? .110 : Y.Deep; }
	static double RoomFor(const Behind& B) { double D = 9; for (const auto& O : B.Out) { const double Free = B.Face - B.In - O[1]; D = std::min(D, O[0] > 1e-6 ? Free / O[0] : Free < 0 ? -9 : 9); } return D; }
	static double LipRoom(const Behind& B) { double D = 9; for (const auto& O : B.Out) D = std::min(D, B.Face + .028 - B.In - O[1] - .030 * O[0]); return D; }

	enum Why { Fine, Arch, Rim, Road, Inner, Brakes, Wall }; static const char* const Touch[] = {nullptr, "The tire would stick out too far", "The rim would touch the arch", "The rim would touch the road", "The tire would touch the inner fender", "The spokes would touch the brake", "The sidewall would get too thin"};
	struct Spaces { double Lo, Hi; Why WhyLo, WhyHi; };
	static Spaces Spacings(const Place& P, const RimEnd& S, const RimStyle& Y)
	{
		const double Lean = std::abs(S.Camber) * Turn / 180; if (P.E.R - (Seat(S.Size) + Flange) * std::cos(Lean) - (S.Width * In / 2 + LipOut) * std::sin(Lean) < .008) return {99, -99, Road, Road};
		const Reached R = Reach(P, S, P.X); const Behind B = BehindOf(P, S, Y, P.X); double Br = -9; for (const auto& O : B.Out) Br = std::max(Br, Y.bMulti ? O[1] + B.In + .030 * O[0] + .028 - (B.Face + .028) : O[1] + B.In + Shallow(Y) * O[0] - B.Face);
		const double Cut = -Metal(P, S, P.X, P.Down), Low = std::max(-R.Inner, Br) * 1000, High = std::min(Show - R.Poke, Cut) * 1000;
		return {std::max(OutSpan.Min, std::ceil(Low - 1e-6)) + 0., std::min(OutSpan.Max, std::floor(High + 1e-6)) + 0., Low > OutSpan.Min ? -R.Inner > Br ? Inner : Brakes : Fine, High < OutSpan.Max ? Cut < Show - R.Poke ? Rim : Arch : Fine};
	}
	static Why Wrong(const Place& P, const RimEnd& S, const RimStyle& Y)
	{
		if (S.Size > Tallest(P.E)) return Wall;
		const Spaces Q = Spacings(P, S, Y); if (S.Spacing < Q.Lo) return Q.WhyLo ? Q.WhyLo : Inner;
		if (S.Spacing > Q.Hi) return Q.WhyHi ? Q.WhyHi : Q.WhyLo ? Q.WhyLo : Arch;
		return Fine;
	}

	static RimEnd Own(const FitEnd& E) { RimEnd S; S.Size = E.Size; S.Width = E.Width; S.Camber = E.Lean; return S; }
	static RimEnd FitOne(const Place& P, const RimEnd& Asked, const RimStyle& Y)
	{
		RimEnd S; const auto In_ = [](double V, const Span& L) { return Tidy(Hold(V, L.Min, L.Max), L.Step); }; S.Size = Hold(In_(Asked.Size, SizeSpan), Asked.Kind == Tire::Slick ? std::min(15., P.E.Size) : Smallest(P.E), Tallest(P.E)); /* slicks come with small brakes and small rims */ S.Width = In_(Asked.Width, WidthSpan); S.Concave = In_(Asked.Concave, DeepSpan); S.Spacing = In_(Asked.Spacing, OutSpan); S.Camber = In_(Asked.Camber, LeanSpan); S.Stretch = In_(Asked.Stretch, PullSpan); S.Kind = Asked.Kind;
		Spaces Q = Spacings(P, S, Y); if (Q.Lo > Q.Hi) // no spacing helps: lean it as little more or less as will do, and only then change the width
		{
			const double Lean = S.Camber, Wide = S.Width; bool bOk = false;
			for (int W = 0; W <= 14 && !bOk; W++) for (int U = 0; U < (W ? 2 : 1); U++)
			{
				const double Width = Wide + (U ? W : -W) * WidthSpan.Step; if (bOk || Width < WidthSpan.Min || Width > WidthSpan.Max) continue; S.Width = Width;
				for (int C = 0; C <= 140 && !bOk; C++) for (int V = 0; V < (C ? 2 : 1); V++) { const double Camber = Lean + (V ? -C : C) * .1; if (Camber > LeanSpan.Max + .01 || Camber < LeanSpan.Min - .01) continue; S.Camber = Tidy(Camber, .1); Q = Spacings(P, S, Y); if (Q.Lo <= Q.Hi) { bOk = true; break; } }
			}
			if (!bOk) { RimEnd O = Own(P.E); O.Concave = S.Concave; O.Kind = S.Kind; S = O; Q = Spacings(P, S, Y); } // never so far: the car's own always fits
		}
		S.Spacing = Hold(S.Spacing, Q.Lo, Q.Hi) + 0.; return S;
	}

	static const double Arches[][2][2] = {
#define FIT_ARCHES
#include "Fit.inc"
#include "PrizeFit.inc"
#undef FIT_ARCHES
	};
	std::array<double, 2> ArchOf(int Car, int End) { const double* const A = Arches[Car][End]; return {Fits()[size_t(Car)].End[End].R + A[0], A[1]}; }
	std::array<Corner, 2> OwnCorners(int Car)
	{
		struct Stood { const char* Id; double At[2]; }; static constexpr Stood Lean[] = {{"svj", {2.1, 2.8}}, {"trackhawk", {1.6, 1.1}}, {"mclaren", {2.5, 2.}}, {"nismo", {1.5, 1.5}}, {"huracan", {1., 1.5}}}; // degrees, as car_parts.py measures them; the calipers of the models lean by them too
		std::array<Corner, 2> O; for (int E = 0; E < 2; E++) { O[size_t(E)] = CornerOf(Car, nullptr, E); O[size_t(E)].Camber = 0; for (const Stood& L : Lean) if (Fits()[size_t(Car)].Id == L.Id) O[size_t(E)].Camber = -L.At[E] * 3.14159265358979 / 180; } return O;
	}
	std::array<RimEnd, 2> StockEnds(int Car) { const FitEnd* const E = Fits()[size_t(Car)].End; return {Own(E[0]), Own(E[1])}; }
	RimSet CleanRims(int Car, const RimSet& Asked, const FitWith& With) { RimSet O; O.Style = Asked.Style >= 0 && size_t(Asked.Style) < RimStyles().size() ? Asked.Style : -1; for (int I = 0; I < 2; I++) O.End[size_t(I)] = FitOne(PlaceOf(Car, I, With), Asked.End[size_t(I)], StyleOf(O.Style)); return O; }

	// Where a steered front tyre first meets the wheel well, and how much air it has at full lock (below 0: it rubs).
	static std::array<double, 2> Steering(const Place& P, const RimEnd& S, double X)
	{
		const FitEnd& E = P.E; const CarSpec* Spec = FindCar(Fits()[size_t(P.Car)].Id); const double Lock = Spec ? Spec->SteerLock : .6, R = E.R - .012; const auto Sweep = [&](double O, double B, double A) { return std::array<double, 2>{E.Hub + (O - B) * std::cos(A) - R * std::sin(A), R * std::cos(A) + (O + B) * std::sin(A)}; };
		const double B0 = Section(E.Width, 0) / 2 - .006; const auto F0 = Sweep(E.Out[0] - B0 - .006 - E.Hub, B0, Lock); const double Wi = std::min(E.Wall, F0[0] - .004), Wf = std::max(E.Fore, F0[1] + .004), B = Section(S.Width, S.Stretch) / 2 - Mix(.006, .014, S.Stretch);
		const auto AirAt = [&](double A) { const auto V = Sweep(X - E.Hub, B, A); return std::min(V[0] - Wi, Wf - V[1]); }; double Free = Lock; if (AirAt(Lock) < 0) for (Free = 0; Free < Lock && AirAt(Free) >= 0;) Free += .01; return {AirAt(Lock), std::min(Free, Lock)};
	}

	Corner CornerOf(int Car, const RimSet* Rims, int End, const FitWith& With)
	{
		const Place P = PlaceOf(Car, End, With); const RimStyle& Y = StyleOf(Rims ? Rims->Style : -1); const FitEnd& E = P.E; const RimEnd S = FitOne(P, Rims ? Rims->End[size_t(End)] : Own(E), Y); Corner O;
		const double X = P.X + S.Spacing / 1000, RimR = Seat(S.Size), Lip = S.Width * In / 2 + LipOut; const Behind B = BehindOf(P, S, Y, X); const Reached R = Reach(P, S, X);
		double Inset = Y.Inset; if (Y.bMulti) { const double Max = Hold(LipRoom(B), .028, .110); O.Depth = Mix(.014, .030, S.Concave); Inset = Mix(.028, Max, S.Concave); } else O.Depth = Mix(Shallow(Y), std::max(Shallow(Y), std::min(Deepest(Y), RoomFor(B))), S.Concave);
		O.Face = Lip - Inset; double Z = B.Own, Clear = 9; for (const auto& Q : B.Out) Z = std::min(Z, O.Face - O.Depth * Q[0] - Q[1]); Z = std::max(Z, B.In); for (size_t I = 1; I < B.Out.size(); I++) Clear = std::min(Clear, O.Face - O.Depth * B.Out[I][0] - B.Out[I][1] - Z + Air);
		while (O.Drop < .07 && Metal(P, S, X, P.Down + O.Drop + .002) <= Fold - .001) O.Drop += .002;
		const double WallH = E.R - RimR; const std::string Which = End ? "rear" : "front"; const auto Mm = [](double V) { return std::to_string(int(Round(std::abs(V) * 1000))); }; auto& Say = O.Notes; const double Poke = R.Poke; if (!End) { const auto T = Steering(P, S, X); O.ClearSteer = T[0]; O.Lock = T[1]; }
		if (Round(std::abs(Poke) * 1000) != 0 && Poke > 0) Say.push_back("Show stance: the " + Which + " tires sit " + Mm(Poke) + " mm outside the arches"); else if (Poke > -.006) Say.push_back("The " + Which + " tires sit flush with the arches"); else if (Poke < -.03) Say.push_back("The " + Which + " tires sit " + Mm(Poke) + " mm inside the arches");
		if (!End && O.ClearSteer < -.006) Say.push_back("The front tires rub at full lock");
		if (WallH - Flange < .034) Say.push_back("Very thin sidewall: a harsh ride and easy to damage a rim");
		if (S.Kind == Tire::Drag && WallH < .09) Say.push_back("Drag tires work best with a taller sidewall");
		if (B.K < E.Big - .02) Say.push_back("Smaller brakes, to fit inside these rims");
		if (S.Concave > .5 && (Y.bMulti ? LipRoom(B) < .110 : RoomFor(B) < Y.Deep * .9)) Say.push_back(Y.bMulti ? "The brake sets how deep the lip can be" : "The brake sets how deep the face can go");
		if (S.Stretch >= .7) Say.push_back("Stretched tires grip less and lose air more easily");
		if (S.Camber <= -6) Say.push_back("This much camber wears the inside of the tire");
		const auto Least = [&](size_t L) { double M = 1e9; for (size_t K = 1; K < 8; K++) M = std::min(M, E.Skin[L][K]); return M / 1000 - .010; }; const BodyKit* K = With.Kit >= 0 && size_t(With.Kit) < Kits().size() ? &Kits()[size_t(With.Kit)] : nullptr;
		O.Well = {Least(1) + P.More, Least(3) + (P.More != 0 ? .012 : 0), K ? K->Arch[size_t(End)][0] : 0, K ? K->Arch[size_t(End)][1] : 0}; O.R = E.R; O.TireWidth = Section(S.Width, S.Stretch); O.TireWall = WallH; O.RimR = RimR; O.Size = S.Size; O.RimWidth = S.Width * In; O.Lip = Lip; O.Hub = O.Face - O.Depth; O.X = X; O.Camber = S.Camber * Turn / 180; O.BrakeScale = B.K; O.BrakeZ = Z;
		O.ClearArch = -Poke; O.ClearInner = R.Inner; O.ClearBrake = std::min(Clear, BarrelR(S.Size) - Outer * B.K); O.Poke = Poke; O.Gap = P.Gap; O.Drop = std::min(.07, O.Drop); return O;
	}

	EndLimits LimitsOf(int Car, const RimSet& Rims, int End, const FitWith& With)
	{
		const Place P = PlaceOf(Car, End, With); const RimStyle& Y = StyleOf(Rims.Style); const RimEnd S = FitOne(P, Rims.End[size_t(End)], Y); EndLimits O;
		const auto Walk = [&](double RimEnd::* K, double Min, double Max, double Step) { const auto Go = [&](int Dir, double Stop, const char*& Why_) { double V = S.*K; for (;;) { const double Next = Tidy(V + Dir * Step, Step); if (Dir * (Next - Stop) > 1e-9) return V; RimEnd T = S; T.*K = Next; if (const Why W = Wrong(P, T, Y)) { Why_ = Touch[W]; return V; } V = Next; } }; Limit L; L.Min = Go(-1, Min, L.WhyMin); L.Max = Go(1, Max, L.WhyMax); return L; };
		O.Size = Walk(&RimEnd::Size, Smallest(P.E), Tallest(P.E), 1); if (!O.Size.WhyMax && O.Size.Max < SizeSpan.Max) O.Size.WhyMax = Touch[Wall];
		O.Width = Walk(&RimEnd::Width, WidthSpan.Min, WidthSpan.Max, .5); const Spaces Q = Spacings(P, S, Y); O.Spacing = {Q.Lo, Q.Hi, Touch[Q.WhyLo], Touch[Q.WhyHi]}; O.Camber = Walk(&RimEnd::Camber, LeanSpan.Min, LeanSpan.Max, .1); O.Stretch = Walk(&RimEnd::Stretch, 0, 1, .05);
		const Behind B = BehindOf(P, S, Y, P.X + S.Spacing / 1000); O.Concave = {0, 1, nullptr, (Y.bMulti ? LipRoom(B) < .110 : RoomFor(B) < Deepest(Y)) ? Y.bMulti ? "The brake sets how deep the lip can be" : "The brake sets how deep the face can go" : nullptr}; return O;
	}

	// ---- The rules of setups.js: how low a car can sit, and the ready-made setups.
	static double FlangeOver(const Corner& C) { return (C.RimR + .0118) * std::cos(C.Camber) + (C.RimWidth / 2 + .0075) * std::abs(std::sin(C.Camber)) - C.R - C.Gap; }
	static double LowOf(int Car, const Corner& C, int E) { const std::string& Id = Fits()[size_t(Car)].Id; const bool bFilled = Id == "rx7" || (Id == "mclaren" && !E); return std::max(-std::floor(C.Drop * 1000 + 1e-6), bFilled ? (FlangeOver(C) + .004) * 1000 : -99); }
	Limit RideLimits(int Car, const RimSet* Rims, const FitWith& With)
	{
		const double Down = With.bLowered ? .035 : 0; const CarSpec* Spec = FindCar(Fits()[size_t(Car)].Id); const double Nose = (With.Kit >= 0 ? Kits()[size_t(With.Kit)].Nose : Spec ? Spec->Nose : .1) - Down; Limit O{-60 + Down * 1000, 40}; const auto Stop = [&](double Mm, const char* Why_) { if (std::ceil(Mm - 1e-9) > O.Min) { O.Min = std::min(0., std::ceil(Mm - 1e-9)) + 0.; O.WhyMin = Why_; } };
		static const char* const Sit[] = {"The front arches would sit on the tires", "The rear arches would sit on the tires"}; static const char* const Hit[] = {"The front rims would touch the arches", "The rear rims would touch the arches"};
		Stop(-(Nose - .028) * 1000, "The nose would touch the road"); for (int E = 0; E < 2; E++) { const Corner C = CornerOf(Car, Rims, E, With); Stop(-(C.Gap + (C.Poke < -.006 ? .075 : 0)) * 1000, Sit[E]); if (Rims && Rims->Style >= 0) Stop(LowOf(Car, C, E), Hit[E]); } return O;
	}
	RimSet Flush(int Car, RimSet Rims, int End, double Poke, const FitWith& With) { const Corner C = CornerOf(Car, &Rims, End, With); const Limit L = LimitsOf(Car, Rims, End, With).Spacing; double& S = Rims.End[size_t(End)].Spacing; S = Hold(Tidy(S + Poke - C.Poke * 1000, 1), L.Min, L.Max); return Rims; }

	const char* const SetupNames[5] = {"Street", "Track", "Drift", "Drag", "Show"};
	const char* const SetupNotes[5] = {"Filled arches, a little lower, easy to live with", "Slicks on wide, light rims, and camber for the corners", "Lots of front camber and tires that let go gently", "Skinny fronts, and tall soft rears that bite off the line", "Big, deep, stretched, leaning in and as low as it goes"};
	Setup ReadySetup(int Car, int Which, const RimSet* Keep, const FitWith& With)
	{
		static const char* const Styles[] = {"duo-ten", "track-six", "split-seven", "beadlock", "terrace"}; static const double Rides[] = {-15, -22, -18, 0, -60}, Pokes[][2] = {{-7, -7}, {-7, -7}, {-7, -7}, {-12, -5}, {-7, -7}}; const auto Fin = [](const char* Id) { const auto& L = RimFinishes(); for (size_t K = 0; K < L.size(); K++) if (L[K].Id == Id) return int(K); return -1; };
		Setup O; const auto Has = StockEnds(Car); const double Down = With.bLowered ? 35 : 0; if (Keep && Keep->Style >= 0) O.Rims.Style = Keep->Style; else { O.Rims.Style = StyleNamed(Styles[Which]); if (Which == 0) O.Face = Fin("brushed"); if (Which == 1) { O.Face = Fin("bronze"); O.Bolts = Fin("red"); } if (Which == 2) O.Lip = Fin("polished"); if (Which == 4) { O.Face = O.Barrel = Fin("polished"); O.Lip = Fin("chrome"); } }
		for (size_t I = 0; I < 2; I++)
		{
			const RimEnd& H = Has[I]; RimEnd& E = O.Rims.End[I]; E = {}; switch (Which)
			{
			case 0: E = {H.Size, H.Width, .85, 0, I ? -1. : -1.2, Tire::Street, 0}; break;
			case 1: E = {std::max(18., H.Size - 1), H.Width + .5, .6, 0, I ? -2.2 : -3.2, Tire::Track, 0}; break;
			case 2: E = {18, I ? H.Width : std::max(9.5, H.Width), .9, 0, I ? -1.5 : -5.5, Tire::Drift, I ? .1 : .35}; break;
			case 3: E = I ? RimEnd{17, std::max(10., H.Width), .6, 0, 0, Tire::Drag, 0} : RimEnd{18, 7, .4, 0, 0, Tire::Street, 0}; break;
			default: E = {22, H.Width + (I ? 1 : .5), 1, 0, I ? -7. : -8., Tire::Street, .9};
			}
			E.Size = Hold(E.Size, 15, 23); E.Width = Hold(E.Width, WidthSpan.Min, WidthSpan.Max);
		}
		RimSet& R = O.Rims; R = CleanRims(Car, R, With); const auto Sit = [&] { for (int E = 0; E < 2; E++) R = Flush(Car, R, E, Pokes[Which][E], With); R = CleanRims(Car, R, With); }; Sit();
		if (With.Kit >= 0) for (int E = 0; E < 2; E++) { if (Which == 3 && !E) continue; for (int N = 0; N < 6 && R.End[size_t(E)].Width < 13.5 && CornerOf(Car, &R, E, With).Poke * 1000 < Pokes[Which][E] - 4; N++) { R.End[size_t(E)].Width += .5; R = CleanRims(Car, R, With); Sit(); } } // under the arches of a kit a wider rim fills them
		if (Which == 4) for (int E = 0; E < 2; E++) while (R.End[size_t(E)].Size > 18 && LowOf(Car, CornerOf(Car, &R, E, With), E) > Down - 26) { R.End[size_t(E)].Size -= 1; R = CleanRims(Car, R, With); Sit(); } // rather a smaller rim, and low
		O.Ride = std::max(Rides[Which] + Down, RideLimits(Car, &R, With).Min); return O;
	}
	RimSet Fresh(int Car, int Style, const FitWith& With) { RimSet R; R.Style = Style; R.End = StockEnds(Car); R = CleanRims(Car, R, With); for (int E = 0; E < 2; E++) { R.End[size_t(E)].Concave = .85; R = Flush(Car, R, E, -7, With); } return CleanRims(Car, R, With); }
}
