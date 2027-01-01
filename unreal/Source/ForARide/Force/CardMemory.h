#pragma once
// How much of the graphics card's memory this game takes, and how much Windows lets it have, in gigabytes. Card: its name as Unreal says it. False where nobody can say. Plain C++ and Windows.
namespace Ride { bool CardMemory(const wchar_t* Card, double& Used, double& Budget); }
