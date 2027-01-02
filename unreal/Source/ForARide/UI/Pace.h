// How fast the game runs and what holds it up: the graphics card, its memory, the game's own sums or the drawing thread. Also what the game gives up by itself while one drives, and how loud a setting is to the ear. Plain C++, no Unreal; tested by unreal/Tests/Pace.cpp.
#pragma once
#include <algorithm>
#include <cstdio>
#include <string>
#include <string_view>
#include "Casino/Burns.h"

namespace Ride
{
	inline double Heard(double Setting) { const double V = std::clamp(Setting, 0., 1.); return V * V; } // half way sounds half as loud; as a plain number half is hardly quieter than all

	struct Pace
	{
		enum class Slow : unsigned char { Nothing, Card, Memory, Game, Drawing, Waits }; static constexpr double Limit = 17.2;
		double Frame = 0, Card = 0, Game = 0, Draw = 0, Used = 0, Budget = 0; // milliseconds, evened out over half a second; gigabytes of the card that this game takes and that Windows lets it have
		double Worst = 0, Time = 0, Sum = 0; int Pictures = 0, Late = 0; // since the last Fresh()

		void Step(double Dt, double CardMs, double GameMs, double DrawMs)
		{
			if (!(Dt > 0) || Dt > 1) return; const double Ms = Dt * 1000, K = Frame > 0 ? std::min(1., Dt * 2) : 1; const auto Ease = [K](double& V, double To) { V += (std::clamp(To, 0., 200.) - V) * K; }; Ease(Frame, Ms); Ease(Card, CardMs); Ease(Game, GameMs); Ease(Draw, DrawMs); Worst = std::max(Worst, Ms); Time += Dt; Sum += Ms; Pictures++; Late += Ms > 20;
		}
		void Fresh() { Worst = Time = Sum = 0; Pictures = Late = 0; }
		bool Tight() const { return Budget > .5 && Used > Budget * .94; } // the card begins to push pictures out to the computer's memory and back: everything stutters while it seems to do nothing
		Slow Why() const
		{
			if (Frame < Limit) return Slow::Nothing; if (Tight()) return Slow::Memory; const double Most = std::max({Card, Game, Draw}); if (Most < Frame * .55) return Slow::Waits; return Most == Card ? Slow::Card : Most == Game ? Slow::Game : Slow::Drawing;
		}
		static const char* Name(Slow S) { static const char* const N[] = {"", "graphics card", "graphics memory", "processor, game", "processor, drawing", "waiting"}; return N[size_t(S)]; }
		std::string Line() const
		{
			char B[160]; std::snprintf(B, sizeof B, "%.0f fps   card %.1f   game %.1f   drawing %.1f ms", Frame > 0 ? 1000 / Frame : 0., Card, Game, Draw); std::string S = B; if (Budget > .5) { std::snprintf(B, sizeof B, "   %.1f of %.1f GB", Used, Budget); S += B; } if (const Slow W = Why(); W != Slow::Nothing) S += std::string("   held up by: ") + Name(W); return S;
		}
	};

	// What is given up while one drives where the card cannot keep up, step by step, what is missed least first. Below 0: as the project has it.
	struct Spares { const char* What; double At[Casino::Thrift::Most + 1]; };
	constexpr Spares RoadSpares[] = {{"r.Shadow.Virtual.ResolutionLodBiasDirectional", {-1, 1, 1, 1.5, 1.5}}, {"r.VolumetricFog.GridPixelSize", {-1, 16, 16, 16, 20}}, {"r.Nanite.MaxPixelsPerEdge", {-1, -1, 2, 2, 2.5}}, {"r.Lumen.ScreenProbeGather.DownsampleFactor", {-1, -1, -1, 32, 32}}, {"r.Lumen.Reflections.DownsampleFactor", {-1, -1, -1, -1, 2}}, {"r.DynamicRes.MinScreenPercentage", {-1, -1, -1, -1, 50}}};

	// The player's own choice, Settings, Graphics: 0 best looks (as the project has it), 1 balanced, 2 fast. Ray tracing by the card's own units is the dearest single thing there is, in time and with 2 GB of its memory.
	struct Level { const char* What; double At[3]; };
	constexpr Level CardLevels[] = {{"r.Lumen.HardwareRayTracing", {-1, -1, 0}}, {"r.RayTracing.ResidentGeometryMemoryPoolSizeInMB", {-1, 900, 400}}, {"r.Streaming.PoolSize", {-1, 2400, 1800}}, {"r.Shadow.Virtual.ResolutionLodBiasDirectional", {-1, 1, 1.5}}, {"r.VolumetricFog.GridPixelSize", {-1, 16, 20}}, {"r.Nanite.MaxPixelsPerEdge", {-1, -1, 2}}, {"r.Lumen.Reflections.DownsampleFactor", {-1, -1, 2}}, {"r.DynamicRes.MaxScreenPercentage", {-1, 77, 67}}, {"r.DynamicRes.MinScreenPercentage", {-1, 55, 50}}, {"r.DynamicRes.FrameTimeBudget", {-1, 11, 9}}};
	constexpr bool MoreIsCheaper(std::string_view What) { return What != "r.Lumen.HardwareRayTracing" && What != "r.RayTracing.ResidentGeometryMemoryPoolSizeInMB" && What != "r.Streaming.PoolSize" && What.substr(0, 13) != "r.DynamicRes."; }
	// What a setting is to be, from what the project has, what the player chose and what is being saved on the road: the cheapest of them, so that saving never makes anything dearer.
	inline double Asked(std::string_view What, double Base, int Chosen, int Step)
	{
		double V = Base; const auto Take = [&](double To) { if (To >= 0) V = MoreIsCheaper(What) ? std::max(V, To) : std::min(V, To); }; for (const Level& L : CardLevels) if (What == L.What) Take(L.At[std::clamp(Chosen, 0, 2)]); for (const Spares& S : RoadSpares) if (What == S.What) Take(S.At[std::clamp(Step, 0, int(Casino::Thrift::Most))]); return V;
	}

	// Textures give way where the card's memory runs out: half a gigabyte at a time, or at once as much as is missing, and they do not come back before a minute with a lot to spare.
	struct Pool
	{
		static constexpr int Least = 1500, Plain = 2000; bool bNoRays = false; /* textures this small and still too full: the card's own ray tracing goes, until the game is started again. In the player's city it freed 1.4 GB, half the textures only .25 */ int Full = 0, Is = 0; double Over = 0, Under = 0, Near = 0; // Near: almost full. Once it is full the picture drops from 80 to 18 a second and stays there until Windows has sorted it out, so textures give way a little before
		bool Step(const Pace& P, double Dt) { if (Full <= 0 || P.Budget <= .5) return false; Near = !P.Tight() && P.Used > P.Budget * .90 ? Near + Dt : 0; if (Near > 4 && Is > Plain) { Is = std::max(Plain, Is - 300); Near = Under = 0; return true; } Over = P.Tight() ? Over + Dt : std::min(Over, 0.); Under = P.Used < P.Budget * .78 ? Under + Dt : 0; if (Over > 2 && Is <= Plain && !bNoRays) { bNoRays = true; Over = -4; Under = 0; return true; } if (Over > 2 && Is > Least) { Is = std::max(bNoRays ? Least : Plain, Is - std::clamp(int((P.Used - P.Budget * .95) * 2 + .999) * 500, 500, 1500)); Over = Under = 0; return true; } if (Under > 60 && Is < Full) { Is = std::min(Full, Is + 500); Over = Under = 0; return true; } return false; }
	};
	// Every how many pictures a mirror is drawn anew: always evenly, or the pictures in between would be quick and slow by turns.
	inline int MirrorEvery(double FrameMs, int Most) { return Most <= 0 ? 0 : FrameMs > 25 ? 8 : FrameMs > 17.2 ? 4 : std::max(2, int(1000 / std::max(4., FrameMs) / Most + .999)); }
}
