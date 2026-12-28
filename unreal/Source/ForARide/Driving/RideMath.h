// Points, turns and the few sums the driving model needs. Plain C++ in metres with x right, y up and -z forward, exactly as in the browser game,
// so that both can be compared number for number. RideUnits.h turns the results into Unreal's centimetres.
#pragma once
#include <algorithm>
#include <cmath>

namespace Ride
{
	constexpr double Pi = 3.14159265358979323846;
	constexpr double Gravity = 9.81;

	inline double Clamp(double X, double Low, double High) { return std::max(Low, std::min(High, X)); }
	inline double Mix(double A, double B, double T) { return A + (B - A) * T; }
	inline double Sign(double X) { return X > 0 ? 1.0 : X < 0 ? -1.0 : 0.0; }
	inline double Rpm(double RadiansPerSecond) { return RadiansPerSecond * 60 / (2 * Pi); }

	struct Vec
	{
		double X = 0, Y = 0, Z = 0;
		Vec operator+(const Vec& B) const { return {X + B.X, Y + B.Y, Z + B.Z}; }
		Vec operator-(const Vec& B) const { return {X - B.X, Y - B.Y, Z - B.Z}; }
		Vec operator-() const { return {-X, -Y, -Z}; }
		Vec operator*(double S) const { return {X * S, Y * S, Z * S}; }
		Vec& operator+=(const Vec& B) { X += B.X; Y += B.Y; Z += B.Z; return *this; }
		Vec& operator*=(double S) { X *= S; Y *= S; Z *= S; return *this; }
		double Dot(const Vec& B) const { return X * B.X + Y * B.Y + Z * B.Z; }
		Vec Cross(const Vec& B) const { return {Y * B.Z - Z * B.Y, Z * B.X - X * B.Z, X * B.Y - Y * B.X}; }
		double Length() const { return std::sqrt(X * X + Y * Y + Z * Z); }
		Vec Unit() const { const double L = Length(); return *this * (1 / (L > 0 ? L : 1)); }
	};

	struct Quat
	{
		double X = 0, Y = 0, Z = 0, W = 1;
		Quat operator*(const Quat& B) const
		{
			return {X * B.W + W * B.X + Y * B.Z - Z * B.Y, Y * B.W + W * B.Y + Z * B.X - X * B.Z,
				Z * B.W + W * B.Z + X * B.Y - Y * B.X, W * B.W - X * B.X - Y * B.Y - Z * B.Z};
		}
		Quat Unit() const
		{
			const double L = std::sqrt(X * X + Y * Y + Z * Z + W * W);
			if (L == 0) return {};
			return {X * (1 / L), Y * (1 / L), Z * (1 / L), W * (1 / L)};
		}
		Vec Turn(const Vec& V) const
		{
			const double Tx = 2 * (Y * V.Z - Z * V.Y), Ty = 2 * (Z * V.X - X * V.Z), Tz = 2 * (X * V.Y - Y * V.X);
			return {V.X + W * Tx + Y * Tz - Z * Ty, V.Y + W * Ty + Z * Tx - X * Tz, V.Z + W * Tz + X * Ty - Y * Tx};
		}
		// The car's own axes: right, up and backwards.
		void Axes(Vec& Right, Vec& Up, Vec& Back) const
		{
			const double X2 = X + X, Y2 = Y + Y, Z2 = Z + Z, Xx = X * X2, Xy = X * Y2, Xz = X * Z2, Yy = Y * Y2, Yz = Y * Z2, Zz = Z * Z2, Wx = W * X2, Wy = W * Y2, Wz = W * Z2;
			Right = {1 - (Yy + Zz), Xy + Wz, Xz - Wy}; Up = {Xy - Wz, 1 - (Xx + Zz), Yz + Wx}; Back = {Xz + Wy, Yz - Wx, 1 - (Xx + Yy)};
		}
		static Quat About(const Vec& Axis, double Angle) { const double S = std::sin(Angle / 2); return {Axis.X * S, Axis.Y * S, Axis.Z * S, std::cos(Angle / 2)}; }
		static Quat Between(const Vec& From, const Vec& To)
		{
			const double R = From.Dot(To) + 1;
			if (R < 1e-8) return std::abs(From.X) > std::abs(From.Z) ? Quat{-From.Y, From.X, 0, 0}.Unit() : Quat{0, -From.Z, From.Y, 0}.Unit();
			const Vec C = From.Cross(To); return Quat{C.X, C.Y, C.Z, R}.Unit();
		}
	};

	double Smooth(double From, double To, double X);
	double Noise(double X, double Z); // smooth random hills, 0 to 1, the same everywhere for everyone
}
