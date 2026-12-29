// Smoke of sliding tyres, dust off the road and the spray of wet ones: soft cards, each with a picture of real smoke on it that comes apart as it ages (tools/unreal/make_smoke.py). A chirp leaves thin cold wisps by the wheel; a tyre that has spun for a second or two is hot and builds a wall. It is thrown back by the tread, hugs the road at first, rises when it has cooled the air under it, and goes with the wind and with the air that cars drag along.
// Plain C++, no Unreal; tested by unreal/Tests/Effects.cpp. How much of it there may be is limited by how much of the screen it covers, so that a burnout seen from inside costs no more than one across the road.
#pragma once
#include <vector>
#include "Spots.h"

namespace Ride
{
	enum class SmokeKind : uint8_t { Rubber, Dust, Spray };
	struct SmokeCard { Vec At; double Size = 1, Roll = 0, Thick = 0, Picture = 0, Broken = 0, Seed = 0, Far = 0, Fills = 0; bool bWisp = false, bMirror = false; SmokeKind Kind = SmokeKind::Rubber; }; // Size: metres across; Thick: 0 to 1; Picture: 0 to 1 through its 64; Broken: how far noise has eaten into it, 0 to 1; Fills: how much of the screen
	struct SmokeWake { CarFrame Car; Vec Vel; double Width = 1.9, Length = 4.6, Height = 1.3; };
	struct SmokeEye { Vec At, Ahead{0, 0, -1}; double Tan = 1, Aspect = 1.78; }; // Tan: of half the angle that the picture is wide

	class TyreSmoke
	{
	public:
		static constexpr size_t Most = 700; static constexpr double Budget = 7; // cards; and screens full of them, one over the other
		struct Heat { double Hot = 0, Owed = 0, OwedSpray = 0; Vec Was; bool bWas = false; }; // one for each wheel, kept by whoever owns the car
		void Tyre(Heat& H, const TyreSpot& S, double Dt, double Wet, double Level = 1); // Level: the player's choice of how much, 1 as usual
		void Spray(double& Owed, const Vec& At, const Vec& Vel, double Dt, double Wet, bool bHeavy); // for cars without a driving model: At is the road behind them
		void Step(double Dt, const Vec& Wind, const std::vector<SmokeWake>& Cars); void Cards(const SmokeEye& Eye, std::vector<SmokeCard>& Out); // Cards: far ones first
		size_t Count() const { return On.size(); } double Covered() const { return Paint; } double Eased() const { return Ease; } void Clear() { On.clear(); }
	private:
		struct Bit { Vec At, Vel; double Age = 0, Life = 1, Start = .4, Grow = 1, Size = .4, Roll = 0, Turn = 0, Amount = .2, Hot = 0, Floor = 0, Seed = 0; bool bWisp = false, bMirror = false; SmokeKind Kind = SmokeKind::Rubber; }; Bit& New(const Vec& At, const Vec& Vel, double Amount, double Early); double Random() { Seed = Seed * 1664525u + 1013904223u; return Seed / 4294967296.; }
		std::vector<Bit> On; double Cover = 0, Paint = 0, Ease = 1, Clock = 0; uint32_t Seed = 31; SmokeEye Seen;
	};
}
