// A PlayStation controller as Windows describes it, and what the game hears of it.  pad
#include <cstdio>
#include <cstring>
#include "Force/PadLoop.h"
using namespace Ride;
static int Bad = 0, Checks = 0; static void Must(bool bOk, const char* What) { Checks++; if (!bOk) { Bad++; std::printf("  WRONG %s\n", What); } }
int main()
{
	const std::array<float, 6> Rest = {.01f, -.012f, .004f, -1, -1, .009f}; bool None[14] = {}; const PadState Zero = FromSony(Rest, None, 0, 0, {}); Must(Zero.Buttons == 0 && PadChanges({}, Zero).empty(), "a pad at rest says nothing");
	static const char* const Names[14] = {"Gamepad_FaceButton_Left", "Gamepad_FaceButton_Bottom", "Gamepad_FaceButton_Right", "Gamepad_FaceButton_Top", "Gamepad_LeftShoulder", "Gamepad_RightShoulder", nullptr, nullptr, "Gamepad_Special_Left", "Gamepad_Special_Right", "Gamepad_LeftThumbstick", "Gamepad_RightThumbstick", nullptr, "Gamepad_Special_Left"};
	for (int K = 0; K < 14; K++) { bool B[14] = {}; B[K] = true; const PadState S = FromSony(Rest, B, 0, 0, Zero); const auto C = PadChanges(Zero, S); Must(Names[K] ? C.size() == 1 && C[0].bDown && !std::strcmp(C[0].Key, Names[K]) : C.empty(), "each button by its own name"); const auto Up = PadChanges(S, Zero); Must(Up.size() == C.size() && (Up.empty() || !Up[0].bDown), "and let go again"); }
	{ auto A = Rest; A[3] = 1; const PadState S = FromSony(A, None, 0, 0, Zero); Must(S.Axes[4] == 1 && S.Axes[5] == 0 && S.Buttons == 1u << 6, "left trigger"); A = Rest; A[4] = 0; Must(FromSony(A, None, 0, 0, Zero).Axes[5] == .5f, "right trigger half way"); }
	{ auto A = Rest; A[0] = 1; A[1] = -1; const PadState S = FromSony(A, None, 0, 0, Zero); Must(S.Axes[0] == 1 && S.Axes[1] == 1, "stick right and up"); A[0] = .4f; A[1] = 0; Must((FromSony(A, None, 0, 0, S).Buttons >> 19 & 1) && !(FromSony(A, None, 0, 0, Zero).Buttons >> 19 & 1), "a stick at the edge does not flutter"); }
	{ const PadState S = FromSony(Rest, None, 1, -1, Zero); Must(S.Buttons == ((1u << 12) | (1u << 15)), "the cross, up and right"); }
	Must(IsSonyPad(0x054c, 0x0ce6) && IsSonyPad(0x054c, 0x09cc) && !IsSonyPad(0x045e, 0x0b12) && !IsSonyPad(0x046d, 0xc266), "which pads are Sony's");
	{ PadTwin T; T.Step(false, false, false, 0); T.Step(true, false, false, .1); Must(!T.Is(), "alone it always counts"); T.Step(false, true, false, 1); Must(T.Is(), "beside an Xbox controller it waits"); T.Step(true, true, false, 2); T.Step(false, true, true, 2.02); T.Step(false, true, false, 3); Must(T.Is(), "Steam shows it twice: silent"); T.Step(true, true, false, 4); T.Step(false, true, false, 4.2); Must(!T.Is(), "two different pads: heard"); T.Step(true, true, false, 5); T.Step(false, true, false, 5.05); Must(!T.Is(), "and goes on being heard"); }
	std::printf("pad: %d checks, %d wrong\n", Checks, Bad); return Bad ? 1 : 0;
}
