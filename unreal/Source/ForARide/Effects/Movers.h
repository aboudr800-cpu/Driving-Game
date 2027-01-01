// Which of many equal small things move right now. Cards, chips, dice and reels lie in one batch each, and a batch does not tell the graphics card how a single one of them moves: the picture of the frame before is then laid over it where it no longer is, and it dissolves. So whatever moves is taken out of its batch and is a thing of its own (a slot) until it has lain still for a moment.
// Plain C++, no Unreal; tested by unreal/Tests/AtBar.cpp.
#pragma once
#include <array>
#include <cmath>
#include <cstddef>
#include <vector>

namespace Ride
{
	class Movers
	{
	public:
		static constexpr int Most = 64; struct Item { std::array<double, 3> At{}; std::array<double, 4> Turn{0, 0, 0, 1}; float Which = 0; };
		// For each of them the slot it is in, or -1 while it rests with the others. Places in metres.
		const std::vector<int>& Sort(const std::vector<Item>& Now, double Dt)
		{
			Of.assign(Now.size(), -1); std::array<bool, size_t(Most)> Has{}; std::vector<size_t> Goes; const bool bFirst = Was.empty(); std::ptrdiff_t Shift = 0; // where in the last list the same one was: others may have come or gone before it
			for (size_t K = 0; K < Now.size(); K++)
			{
				bool bStill = bFirst; if (const std::ptrdiff_t I = std::ptrdiff_t(K) + Shift; !bStill && I >= 0 && size_t(I) < Was.size()) bStill = Same(Now[K], Was[size_t(I)]); for (size_t I = 0; !bStill && I < Was.size(); I++) if (Same(Now[K], Was[I])) { bStill = true; Shift = std::ptrdiff_t(I) - std::ptrdiff_t(K); }
				if (!bStill) { Goes.push_back(K); continue; } for (size_t S = 0; S < Slots.size(); S++) if (Slots[S].bOn && !Has[S] && Same(Now[K], Slots[S].Is)) { Has[S] = true; if ((Slots[S].Rest += Dt) < .25) Of[K] = int(S); else Slots[S].bOn = false; break; }
			}
			for (const size_t K : Goes) // the one that was closest a picture ago is the same one
			{
				int Best = -1; double Least = .6; for (size_t S = 0; S < Slots.size(); S++) if (Slots[S].bOn && !Has[S] && Slots[S].Is.Which == Now[K].Which) if (const double Far = Away(Now[K], Slots[S].Is); Far < Least) { Least = Far; Best = int(S); }
				for (size_t S = 0; Best < 0 && S < Slots.size(); S++) if (!Slots[S].bOn && !Has[S]) Best = int(S); if (Best < 0) continue; Slot& S = Slots[size_t(Best)]; S.bOn = true; S.Is = Now[K]; S.Rest = 0; Has[size_t(Best)] = true; Of[K] = Best;
			}
			for (size_t S = 0; S < Slots.size(); S++) if (!Has[S]) Slots[S].bOn = false; Was = Now; return Of;
		}
	private:
		struct Slot { bool bOn = false; Item Is; double Rest = 0; }; std::array<Slot, size_t(Most)> Slots{}; std::vector<Item> Was; std::vector<int> Of;
		static double Away(const Item& A, const Item& B) { return std::hypot(A.At[0] - B.At[0], A.At[1] - B.At[1], A.At[2] - B.At[2]); }
		static bool Same(const Item& A, const Item& B) { if (A.Which != B.Which || Away(A, B) > 1e-5) return false; double Dot = 0; for (size_t K = 0; K < 4; K++) Dot += A.Turn[K] * B.Turn[K]; return std::abs(Dot) > 1 - 1e-8; }
	};
}
