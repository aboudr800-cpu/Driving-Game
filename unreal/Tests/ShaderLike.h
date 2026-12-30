// Lets an ordinary compiler read unreal/Shaders/RideSurface.ush.
#pragma once
#include <algorithm>
#include <cmath>
struct float3 { float x, y, z; float3(float A = 0, float B = 0, float C = 0) : x(A), y(B), z(C) {} };
struct float4 { float x, y, z, w; float4() = default; float4(float X, float Y, float Z, float W) : x(X), y(Y), z(Z), w(W) {} float4(float3 V, float W) : x(V.x), y(V.y), z(V.z), w(W) {} };
inline float3 operator*(float3 A, float B) { return {A.x * B, A.y * B, A.z * B}; }
inline float3 operator*(float3 A, float3 B) { return {A.x * B.x, A.y * B.y, A.z * B.z}; }
inline float3 operator+(float3 A, float3 B) { return {A.x + B.x, A.y + B.y, A.z + B.z}; }
inline float lerp(float A, float B, float T) { return A + (B - A) * T; }
inline float3 lerp(float3 A, float3 B, float T) { return {lerp(A.x, B.x, T), lerp(A.y, B.y, T), lerp(A.z, B.z, T)}; }
inline float4 lerp(float4 A, float4 B, float T) { return {lerp(A.x, B.x, T), lerp(A.y, B.y, T), lerp(A.z, B.z, T), lerp(A.w, B.w, T)}; }
inline float saturate(float X) { return std::min(1.f, std::max(0.f, X)); }
inline float clamp(float X, float A, float B) { return std::min(B, std::max(A, X)); }
inline float max(float A, float B) { return std::max(A, B); }
inline float min(float A, float B) { return std::min(A, B); }
inline float3 normalize(float3 A) { return A * (1 / std::sqrt(A.x * A.x + A.y * A.y + A.z * A.z)); }
inline float frac(float X) { return X - std::floor(X); }
using std::abs; using std::cos; using std::exp; using std::floor; using std::sin;
#define OUT(T) T&
#define INOUT(T) T&
namespace Surface {
#include "../Shaders/RideSurface.ush"
}
