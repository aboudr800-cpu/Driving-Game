#include "Spots.h"
#include <algorithm>
#include <cmath>

namespace Ride
{
	const CarSpots* SpotsOf(const CarSpec& Car) { const CarSpots* S = Car.bTurbos ? FindSpots(Car.Id + "_twin") : nullptr; return S ? S : FindSpots(Car.Id); }
	const CarSpots* FindSpots(const std::string& Id)
	{
		static const std::vector<CarSpots> All = {
#include "Spots.inc"
#include "PrizeSpots.inc"
		}; for (const CarSpots& S : All) if (S.Id == Id) return &S; return nullptr;
	}
	CarFrame CarFrame::From(const CarPhysics& C, double Between)
	{
		CarFrame F; const Quat &A = C.PrevRot, &B = C.Rot; const double S = A.X * B.X + A.Y * B.Y + A.Z * B.Z + A.W * B.W < 0 ? -1 : 1, K = Clamp(Between, 0, 1); F.Turn = Quat{Mix(A.X * S, B.X, K), Mix(A.Y * S, B.Y, K), Mix(A.Z * S, B.Z, K), Mix(A.W * S, B.W, K)}.Unit();
		F.At = C.PrevPos + (C.Pos - C.PrevPos) * K + F.Turn.Turn({0, -C.S.CgHeight - C.S.Drop, C.S.Wheelbase * (C.S.FrontWeight - .5)}); return F;
	}
	Quat CarFrame::Turned(const Vec& R, const Vec& U, const Vec& B)
	{
		const double T = R.X + U.Y + B.Z; if (T > 0) { const double S = .5 / std::sqrt(T + 1); return Quat{(U.Z - B.Y) * S, (B.X - R.Z) * S, (R.Y - U.X) * S, .25 / S}.Unit(); }
		if (R.X > U.Y && R.X > B.Z) { const double S = 2 * std::sqrt(1 + R.X - U.Y - B.Z); return Quat{.25 * S, (U.X + R.Y) / S, (B.X + R.Z) / S, (U.Z - B.Y) / S}.Unit(); } if (U.Y > B.Z) { const double S = 2 * std::sqrt(1 + U.Y - R.X - B.Z); return Quat{(U.X + R.Y) / S, .25 * S, (B.Y + U.Z) / S, (B.X - R.Z) / S}.Unit(); } const double S = 2 * std::sqrt(1 + B.Z - R.X - U.Y); return Quat{(B.X + R.Z) / S, (B.Y + U.Z) / S, .25 * S, (R.Y - U.X) / S}.Unit();
	}
	TyreSpot TyreSpot::From(const CarPhysics& C, int Wheel, double Stands)
	{
		const WheelState& W = C.Wheels[Wheel]; TyreSpot T; T.At = W.Contact; if (Stands > 0) T.At += C.Right * (Sign(W.X) * Stands - W.X); T.Normal = W.Normal; T.Vel = C.Vel; T.bOn = W.bGrounded; T.bPaved = W.bPaved; T.bFront = W.bFront; T.Slide = W.Slide; T.Slip = W.Slip;
		const double A = W.bFront ? C.Facing : 0; T.Ahead = C.Fwd * std::cos(A) + C.Right * std::sin(A); T.Across = C.Right * std::cos(A) - C.Fwd * std::sin(A); T.Spin = W.Omega * W.Radius - C.Vel.Dot(T.Ahead); T.Load = Clamp(W.Load / std::max(1., C.S.Mass * Gravity / 4), 0, 2.5); T.Half = (W.bFront ? .125 : .15) * C.S.Tires[W.bFront ? 0 : 1].Broad; return T;
	}
	std::vector<HazardLamp> HazardLamps(const CarSpots& Car, const CarFrame& F, const Vec& Eye)
	{
		std::vector<HazardLamp> L; for (size_t E = 0; E < Car.Hazard.size(); E++) for (const double S : {1., -1.}) { HazardLamp H; const Vec& P = Car.Hazard[E]; H.At = F.Of({P.X * S, P.Y, P.Z}); H.Out = F.Dir(Vec{-S * .55, .05, E ? 1. : -1.}.Unit()); const Vec To = Eye - H.At; const double Far = To.Length(); H.See = Far > 700 ? 0 : Clamp(To.Dot(H.Out) / std::max(Far, .01) * 2.4 + .35, 0, 1); L.push_back(H); } return L;
	}
	std::array<GlowStrip, 4> GlowStrips(double Width, double Length)
	{
		const double X = Width / 2 - .2, Z = Length / 2 - .38, Bend = X * .72; return {{{{X * .97, .2, 0}, {1, 0, 0}, 2 * (Z - Bend * .7)}, {{-X * .97, .2, 0}, {-1, 0, 0}, 2 * (Z - Bend * .7)}, {{0, .2, -Z}, {0, 0, -1}, 1.5 * X}, {{0, .2, Z}, {0, 0, 1}, 1.5 * X}}};
	}
	double GlowPower(double Far, double Dark) { return (.35 + 1.25 * Clamp(Dark, 0, 1)) * Clamp(1 - (Far - 150) / 50, 0, 1); }
}
