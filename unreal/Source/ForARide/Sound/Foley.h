// Puts the real recordings of small things (unreal/Sounds, a pack like the voices') on the shelves of StepSound. How loud each is stands before where it is from. Plain C++; tested by unreal/Tests/Foley.cpp.
#pragma once
#include <cstdlib>
#include "Foot/Steps.h"
#include "Sound/Voices.h"

namespace Ride
{
	inline int Stock(StepSound& Into, const VoicePack& Pack) { int Got = 0; for (size_t I = 0; I < Pack.Lines.size(); I++) if (const auto C = Pack.Take(int(I))) Got += Into.Fill(Pack.Lines[I].What, C->Data, C->Rate, std::strtod(Pack.Lines[I].Words.c_str(), nullptr)); return Got; }
}
