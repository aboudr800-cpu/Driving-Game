// What driving earns, as one sees it: the pot with its multiplier high on the right, what went into it, how long until it is safe; then what was paid out and what is in the pockets now, or what a crash has just cost. Plain C++; painted by unreal/Tests/Hud.cpp. The rules are in Money/Skills.
#pragma once
#include "UI/Sheet.h"

namespace Ride
{
	class Skills;
	class MoneyView { public: void Draw(Sheet& S, const Skills& M, double Cash, double Dt); private: double In = 0, Shown = 0, Jolt = 0, Now = -1, Was = 1; };
}
