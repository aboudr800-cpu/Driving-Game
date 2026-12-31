#include "Force/PadLoop.h"
#include <algorithm>
#include <cmath>

namespace Ride
{
	enum : int { South, East, West, North, ShoulderL, ShoulderR, TriggerL, TriggerR, Create, Options, ThumbL, ThumbR, Up, Down, Left, Right, LUp, LDown, LLeft, LRight, RUp, RDown, RLeft, RRight };
	const std::array<const char*, 26>& PadNames()
	{
		static const std::array<const char*, 26> N = {"Gamepad_FaceButton_Bottom", "Gamepad_FaceButton_Right", "Gamepad_FaceButton_Left", "Gamepad_FaceButton_Top", "Gamepad_LeftShoulder", "Gamepad_RightShoulder", "Gamepad_LeftTrigger", "Gamepad_RightTrigger", "Gamepad_Special_Left", "Gamepad_Special_Right", "Gamepad_LeftThumbstick", "Gamepad_RightThumbstick", "Gamepad_DPad_Up", "Gamepad_DPad_Down", "Gamepad_DPad_Left", "Gamepad_DPad_Right",
			"Gamepad_LeftStick_Up", "Gamepad_LeftStick_Down", "Gamepad_LeftStick_Left", "Gamepad_LeftStick_Right", "Gamepad_RightStick_Up", "Gamepad_RightStick_Down", "Gamepad_RightStick_Left", "Gamepad_RightStick_Right", "", ""}; return N;
	}
	const std::array<const char*, 6>& PadAxes() { static const std::array<const char*, 6> N = {"Gamepad_LeftX", "Gamepad_LeftY", "Gamepad_RightX", "Gamepad_RightY", "Gamepad_LeftTriggerAxis", "Gamepad_RightTriggerAxis"}; return N; }
	bool IsSonyPad(unsigned Vendor, unsigned Product) { if (Vendor != 0x054c) return false; for (const unsigned P : {0x05c4u, 0x09ccu, 0x0ba0u, 0x0ce6u, 0x0df2u}) if (P == Product) return true; return false; } // DualShock 4, its second make, its wireless adapter, DualSense, DualSense Edge

	PadState FromSony(const std::array<float, 6>& A, const bool* B, int HatX, int HatY, const PadState& Was)
	{
		PadState S; const auto Even = [](float V) { return std::fabs(V) < .02f ? 0.f : std::clamp(V, -1.f, 1.f); }; const auto Pull = [](float V) { const float P = std::clamp((V + 1) / 2, 0.f, 1.f); return P < .02f ? 0.f : P; };
		S.Axes = {Even(A[0]), Even(-A[1]), Even(A[2]), Even(-A[5]), Pull(A[3]), Pull(A[4])}; const auto Set = [&S](int K, bool bIs) { if (bIs) S.Buttons |= 1u << K; }; const auto Past = [&Was](int K, float V, float On) { return V > (Was.Buttons >> K & 1 ? On * .7f : On); };
		static constexpr int Of[] = {West, South, East, North, ShoulderL, ShoulderR, -1, -1, Create, Options, ThumbL, ThumbR, -1, Create}; for (int K = 0; K < 14; K++) if (Of[K] >= 0) Set(Of[K], B[K]); // square, cross, circle, triangle, L1, R1, L2, R2, create, options, L3, R3, PS, the touchpad pressed
		Set(TriggerL, Past(TriggerL, S.Axes[4], .12f)); Set(TriggerR, Past(TriggerR, S.Axes[5], .12f)); Set(Up, HatY < 0); Set(Down, HatY > 0); Set(Left, HatX < 0); Set(Right, HatX > 0);
		Set(LUp, Past(LUp, S.Axes[1], .5f)); Set(LDown, Past(LDown, -S.Axes[1], .5f)); Set(LLeft, Past(LLeft, -S.Axes[0], .5f)); Set(LRight, Past(LRight, S.Axes[0], .5f)); Set(RUp, Past(RUp, S.Axes[3], .5f)); Set(RDown, Past(RDown, -S.Axes[3], .5f)); Set(RLeft, Past(RLeft, -S.Axes[2], .5f)); Set(RRight, Past(RRight, S.Axes[2], .5f)); return S;
	}
	std::vector<PadChange> PadChanges(const PadState& A, const PadState& B)
	{
		std::vector<PadChange> Out; for (size_t K = 0; K < 6; K++) if (A.Axes[K] != B.Axes[K]) Out.push_back({PadAxes()[K], true, false, B.Axes[K]});
		for (size_t K = 0; K < 24; K++) if ((A.Buttons ^ B.Buttons) >> K & 1) Out.push_back({PadNames()[K], false, (B.Buttons >> K & 1) != 0, 0}); return Out;
	}

	// As long as nothing speaks against it, an Xbox controller that stands beside a Sony one is taken for the same. A press that the other does not share within a tenth of a second says that there are two.
	void PadTwin::Step(bool bPressed, bool bOtherHere, bool bOtherPressed, double Now)
	{
		if (bOtherHere && !bOther) { bTwin = true; Mine = Theirs = -1; } bOther = bOtherHere; if (!bOther) return; if (bOtherPressed) Theirs = Now; if (bPressed && Mine < 0) Mine = Now;
		if (Mine >= 0) { if (Theirs >= 0 && std::fabs(Theirs - Mine) <= .1) { bTwin = true; Mine = -1; } else if (Now - Mine > .1) { bTwin = false; Mine = -1; } }
	}
}

#if defined(_WIN32)
// In Unreal its own types step aside for the rest of this file.
#if __has_include("Windows/AllowWindowsPlatformTypes.h") && defined(PLATFORM_WINDOWS)
#include "Windows/AllowWindowsPlatformTypes.h"
#define RIDE_IN_UNREAL 1
#endif
#ifndef DIRECTINPUT_VERSION
#define DIRECTINPUT_VERSION 0x0800
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <dinput.h>
#include <atomic>
#include <mutex>
#include <thread>

namespace Ride
{
	struct PadLoop::Inside
	{
		std::thread Thread; std::atomic<bool> bStop{false}; mutable std::mutex Lock; PadState Seen; PadNews Told; // Lock guards these two
		IDirectInput8W* Input8 = nullptr; HWND Window = nullptr; IDirectInputDevice8W* Dev = nullptr; std::string Name; PadState Now; bool bAwake = false;
		struct XPad { DWORD Packet; WORD Buttons; BYTE Lt, Rt; SHORT X[4]; }; using XGet = DWORD(WINAPI*)(DWORD, XPad*); XGet Ask = nullptr; bool bThere[4] = {}; WORD Held[4] = {}; double Looked = -9; // the same layout as XINPUT_STATE, asked without its library

		static BOOL CALLBACK OnDevice(const DIDEVICEINSTANCEW* D, void* Out) { if (!IsSonyPad(LOWORD(D->guidProduct.Data1), HIWORD(D->guidProduct.Data1))) return DIENUM_CONTINUE; *static_cast<DIDEVICEINSTANCEW*>(Out) = *D; return DIENUM_STOP; }
		void Drop() { if (Dev) { Dev->Unacquire(); Dev->Release(); Dev = nullptr; } Now = PadState(); bAwake = false; Name.clear(); }
		void Find()
		{
			Drop(); DIDEVICEINSTANCEW Is = {}; Input8->EnumDevices(DI8DEVCLASS_GAMECTRL, OnDevice, &Is, DIEDFL_ATTACHEDONLY); if (!Is.dwSize || FAILED(Input8->CreateDevice(Is.guidInstance, &Dev, nullptr))) { Dev = nullptr; return; }
			if (FAILED(Dev->SetDataFormat(&c_dfDIJoystick2)) || FAILED(Dev->SetCooperativeLevel(Window, DISCL_BACKGROUND | DISCL_NONEXCLUSIVE))) { Drop(); return; }
			for (const DWORD Of : {DWORD(DIJOFS_X), DWORD(DIJOFS_Y), DWORD(DIJOFS_Z), DWORD(DIJOFS_RX), DWORD(DIJOFS_RY), DWORD(DIJOFS_RZ)}) { DIPROPRANGE S = {{sizeof(DIPROPRANGE), sizeof(DIPROPHEADER), Of, DIPH_BYOFFSET}, -32767, 32767}; Dev->SetProperty(DIPROP_RANGE, &S.diph); DIPROPDWORD W = {{sizeof(DIPROPDWORD), sizeof(DIPROPHEADER), Of, DIPH_BYOFFSET}, 0}; Dev->SetProperty(DIPROP_DEADZONE, &W.diph); W.dwData = 10000; Dev->SetProperty(DIPROP_SATURATION, &W.diph); }
			Dev->Acquire(); Name = HIWORD(Is.guidProduct.Data1) == 0x0ce6 || HIWORD(Is.guidProduct.Data1) == 0x0df2 ? "PS5 controller" : "PS4 controller";
		}
		bool Read()
		{
			Dev->Poll(); DIJOYSTATE2 J; HRESULT R = Dev->GetDeviceState(sizeof J, &J); if (FAILED(R)) { Dev->Acquire(); R = Dev->GetDeviceState(sizeof J, &J); } if (FAILED(R)) return false;
			if (!bAwake) { if (!J.lRx || !J.lRy) return true; bAwake = true; } // until its first word Windows says 0 for everything, and that would be both triggers half pulled
			const auto Of = [](LONG V) { return float(double(V) / 32767); }; bool B[14]; for (int K = 0; K < 14; K++) B[K] = (J.rgbButtons[K] & 128) != 0; int X = 0, Y = 0; if (LOWORD(J.rgdwPOV[0]) != 0xFFFF) { const double T = double(J.rgdwPOV[0]) / 18000 * 3.14159265358979; X = int(std::lround(std::sin(T) * 1.2)); Y = -int(std::lround(std::cos(T) * 1.2)); }
			Now = FromSony({Of(J.lX), Of(J.lY), Of(J.lZ), Of(J.lRx), Of(J.lRy), Of(J.lRz)}, B, X, Y, Now); return true;
		}
		bool Others(double T, bool& bPressed) // is there an Xbox controller, and has one of its buttons just gone down? An empty place takes Windows long to answer for, so those are asked every two seconds
		{
			bPressed = false; if (!Ask) return false; const bool bAll = T - Looked > 2; if (bAll) Looked = T; bool bAny = false;
			for (DWORD K = 0; K < 4; K++) { if (!bThere[K] && !bAll) continue; XPad X = {}; const bool bWas = bThere[K]; bThere[K] = Ask(K, &X) == ERROR_SUCCESS; if (bThere[K] && bWas && (X.Buttons & ~Held[K])) bPressed = true; Held[K] = X.Buttons; bAny |= bThere[K]; } return bAny;
		}
		void Run()
		{
			const HINSTANCE Me = GetModuleHandleW(nullptr); WNDCLASSW K = {}; K.lpfnWndProc = DefWindowProcW; K.hInstance = Me; K.lpszClassName = L"ForARidePad"; RegisterClassW(&K); Window = CreateWindowW(K.lpszClassName, L"", WS_OVERLAPPEDWINDOW, 0, 0, 10, 10, nullptr, nullptr, Me, nullptr); // never shown
			if (FAILED(DirectInput8Create(Me, DIRECTINPUT_VERSION, IID_IDirectInput8W, reinterpret_cast<void**>(&Input8), nullptr))) { if (Window) DestroyWindow(Window); return; }
			HMODULE Lib = LoadLibraryW(L"xinput1_4.dll"); if (Lib) Ask = reinterpret_cast<XGet>(reinterpret_cast<void*>(GetProcAddress(Lib, "XInputGetState"))); const ULONGLONG From = GetTickCount64(); double Again = 0; PadTwin Twin;
			while (!bStop)
			{
				Sleep(4); MSG M; while (PeekMessageW(&M, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&M); const double T = double(GetTickCount64() - From) / 1000; const uint32_t Was = Now.Buttons;
				if (!Dev && T >= Again) { Find(); Again = T + 3; } if (Dev && !Read()) { Drop(); Again = T + 1; }
				bool bTheirs = false; const bool bXbox = Others(T, bTheirs); Twin.Step((Now.Buttons & 0xFF3F & ~Was) != 0, bXbox, bTheirs, T); // the buttons both kinds have, without triggers and sticks
				const std::lock_guard<std::mutex> G(Lock); Told = {Dev != nullptr, Dev && Twin.Is(), bXbox, Name}; Seen = Told.bTwin ? PadState() : Now;
			}
			Drop(); Input8->Release(); Input8 = nullptr; if (Lib) FreeLibrary(Lib); if (Window) DestroyWindow(Window);
		}
	};
	PadLoop::PadLoop() : In(std::make_unique<Inside>()) {}
	PadLoop::~PadLoop() { Stop(); }
	void PadLoop::Start() { if (In->Thread.joinable()) return; In->bStop = false; In->Thread = std::thread([this] { In->Run(); }); }
	void PadLoop::Stop() { In->bStop = true; if (In->Thread.joinable()) In->Thread.join(); }
	PadNews PadLoop::News() const { const std::lock_guard<std::mutex> G(In->Lock); return In->Told; }
	std::vector<PadChange> PadLoop::Take(bool bListens) { PadState Is; if (bListens) { const std::lock_guard<std::mutex> G(In->Lock); Is = In->Seen; } std::vector<PadChange> Out = PadChanges(Told, Is); Told = Is; return Out; }
}
#ifdef RIDE_IN_UNREAL
#include "Windows/HideWindowsPlatformTypes.h"
#endif
#else
namespace Ride
{
	struct PadLoop::Inside {}; PadLoop::PadLoop() : In(std::make_unique<Inside>()) {} PadLoop::~PadLoop() = default; void PadLoop::Start() {} void PadLoop::Stop() {} PadNews PadLoop::News() const { return {}; } std::vector<PadChange> PadLoop::Take(bool) { return {}; }
}
#endif
