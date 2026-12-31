#include "Force/WheelLoop.h"
#include "Force/PadLoop.h"
#if defined(_WIN32)
#include <cmath>
// In Unreal its own types step aside for all of this file.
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
#include <cstdio>
#include <mutex>
#include <thread>

namespace Ride
{
	static double Clock() { static const double Tick = [] { LARGE_INTEGER F; QueryPerformanceFrequency(&F); return 1.0 / double(F.QuadPart); }(); LARGE_INTEGER N; QueryPerformanceCounter(&N); return double(N.QuadPart) * Tick; }
	static std::string Plain(const wchar_t* W) { char B[600]; const int N = WideCharToMultiByte(CP_UTF8, 0, W, -1, B, int(sizeof B), nullptr, nullptr); return N > 0 ? std::string(B) : std::string(); }

	static bool Says(HRESULT R, long long What) { return DWORD(R) == DWORD(What); }

	struct Device { IDirectInputDevice8W* Dev = nullptr; IDirectInputEffect* Push = nullptr; GamePart Now; DWORD Axis = DIJOFS_X; bool bRestart = false, bLost = false; };

	struct WheelLoop::Inside
	{
		std::thread Thread; std::atomic<bool> bStop{false}, bLook{false}, bCheck{false}; mutable std::mutex Lock; // Lock guards what both sides touch, and is never held while the driver is asked
		std::vector<Beat> Beats; RimWants Wants; WheelTaste Taste; std::optional<Bind> Steering; bool bOn = false, bNew = false; std::vector<GamePart> Seen; WheelNews Told; std::string KnownId; bool bKnownTurned = false; double KnownLag = .012;

		IDirectInput8W* Input8 = nullptr; HWND Window = nullptr; std::vector<Device> Devices; int Main = -1; std::string Trouble;
		struct Listed { GUID Id, Kind; std::string Name; DWORD Type; };
		static BOOL CALLBACK OnDevice(const DIDEVICEINSTANCEW* D, void* Out) { static_cast<std::vector<Listed>*>(Out)->push_back({D->guidInstance, D->guidProduct, Plain(D->tszProductName), D->dwDevType}); return DIENUM_CONTINUE; }
		static BOOL CALLBACK OnAxis(const DIDEVICEOBJECTINSTANCEW* O, void* Out) { if (O->dwFlags & DIDOI_FFACTUATOR) { *static_cast<DWORD*>(Out) = O->dwOfs; return DIENUM_STOP; } return DIENUM_CONTINUE; }

		static void Drop(Device& D) { if (D.Push) { D.Push->Stop(); D.Push->Release(); D.Push = nullptr; } if (D.Dev) { D.Dev->Unacquire(); D.Dev->Release(); D.Dev = nullptr; } }
		void DropAll() { for (Device& D : Devices) Drop(D); Devices.clear(); Main = -1; }

		static HRESULT Force(Device& D, double Part) // Part of the most the motor can do. Windows counts a push to the left as positive
		{
			DICONSTANTFORCE C = {LONG(std::lround(Clamp(-Part, -1, 1) * DI_FFNOMINALMAX))}; DIEFFECT E = {}; E.dwSize = sizeof E; E.cbTypeSpecificParams = sizeof C; E.lpvTypeSpecificParams = &C;
			// Only the force itself is new, so the effect should go on playing. A driver that cannot do that says so, and is then left to start it again its own way.
			HRESULT R = D.Push->SetParameters(&E, DIEP_TYPESPECIFICPARAMS | (D.bRestart ? 0u : DWORD(DIEP_NORESTART))); if (FAILED(R) && !D.bRestart && (Says(R, DIERR_EFFECTPLAYING) || Says(R, DIERR_INVALIDPARAM) || Says(R, DIERR_UNSUPPORTED))) { D.bRestart = true; R = D.Push->SetParameters(&E, DIEP_TYPESPECIFICPARAMS); }
			return R;
		}
		bool Send(Device& D, double Part)
		{
			if (!D.Push) return false;
			const HRESULT R = Force(D, Part); if (SUCCEEDED(R)) return true;
			return (Says(R, DIERR_INPUTLOST) || Says(R, DIERR_NOTACQUIRED) || Says(R, DIERR_NOTEXCLUSIVEACQUIRED) || Says(R, DIERR_NOTDOWNLOADED)) && SUCCEEDED(D.Dev->Acquire()) && SUCCEEDED(Force(D, Part)) && SUCCEEDED(D.Push->Start(1, 0));
		}

		bool Take(const Listed& L, Device& D)
		{
			if (FAILED(Input8->CreateDevice(L.Id, &D.Dev, nullptr))) return false;
			D.Now.Name = L.Name; char Id[24]; std::snprintf(Id, sizeof Id, "%04x:%04x", unsigned(LOWORD(L.Kind.Data1)), unsigned(HIWORD(L.Kind.Data1))); D.Now.Id = Id; for (int N = 2;; N++) { bool bTwice = false; for (const Device& O : Devices) bTwice |= O.Now.Id == D.Now.Id; if (!bTwice) break; D.Now.Id = std::string(Id) + "#" + std::to_string(N); }
			DIDEVCAPS Caps = {}; Caps.dwSize = sizeof Caps; D.Dev->GetCapabilities(&Caps); const bool bForce = (Caps.dwFlags & DIDC_FORCEFEEDBACK) != 0; D.Now.bWheel = GET_DIDEVICE_TYPE(L.Type) == DI8DEVTYPE_DRIVING;
			if (FAILED(D.Dev->SetDataFormat(&c_dfDIJoystick2)) || FAILED(D.Dev->SetCooperativeLevel(Window, DWORD(DISCL_BACKGROUND | (bForce ? DISCL_EXCLUSIVE : DISCL_NONEXCLUSIVE))))) { Drop(D); return false; }
			for (const DWORD Of : {DWORD(DIJOFS_X), DWORD(DIJOFS_Y), DWORD(DIJOFS_Z), DWORD(DIJOFS_RX), DWORD(DIJOFS_RY), DWORD(DIJOFS_RZ), DWORD(DIJOFS_SLIDER(0)), DWORD(DIJOFS_SLIDER(1))}) { DIPROPRANGE S = {{sizeof(DIPROPRANGE), sizeof(DIPROPHEADER), Of, DIPH_BYOFFSET}, -32767, 32767}; D.Dev->SetProperty(DIPROP_RANGE, &S.diph); DIPROPDWORD W = {{sizeof(DIPROPDWORD), sizeof(DIPROPHEADER), Of, DIPH_BYOFFSET}, 0}; D.Dev->SetProperty(DIPROP_DEADZONE, &W.diph); W.dwData = 10000; D.Dev->SetProperty(DIPROP_SATURATION, &W.diph); }
			if (!bForce) { D.Dev->Acquire(); return true; }
			DIPROPDWORD P = {{sizeof(DIPROPDWORD), sizeof(DIPROPHEADER), 0, DIPH_DEVICE}, DIPROPAUTOCENTER_OFF}; D.Dev->SetProperty(DIPROP_AUTOCENTER, &P.diph); P.dwData = DI_FFNOMINALMAX; D.Dev->SetProperty(DIPROP_FFGAIN, &P.diph); D.Dev->EnumObjects(OnAxis, &D.Axis, DIDFT_AXIS); // another game may have left it turned down
			HRESULT R = D.Dev->Acquire(); if (SUCCEEDED(R))
			{
				D.Dev->SendForceFeedbackCommand(DISFFC_RESET); D.Dev->SendForceFeedbackCommand(DISFFC_SETACTUATORSON); LONG Along = 1; DICONSTANTFORCE C = {0}; DIEFFECT E = {}; E.dwSize = sizeof E; E.dwFlags = DIEFF_CARTESIAN | DIEFF_OBJECTOFFSETS; E.dwDuration = INFINITE; E.dwGain = DI_FFNOMINALMAX; E.dwTriggerButton = DIEB_NOTRIGGER; E.cAxes = 1; E.rgdwAxes = &D.Axis; E.rglDirection = &Along; E.cbTypeSpecificParams = sizeof C; E.lpvTypeSpecificParams = &C;
				if (SUCCEEDED(R = D.Dev->CreateEffect(GUID_ConstantForce, &E, &D.Push, nullptr)) && SUCCEEDED(R = D.Push->Start(1, 0))) { D.Now.bForce = true; return true; }
			}
			char Why[300]; std::snprintf(Why, sizeof Why, "%s would not take forces (Windows code %08lx). Is another game or tuning program using it?", L.Name.c_str(), static_cast<unsigned long>(R)); Trouble = Why; if (D.Push) { D.Push->Release(); D.Push = nullptr; } return true; // it can still steer
		}

		void Find()
		{
			DropAll(); Trouble = "Windows lists no wheel with force feedback. Check that it is on, plugged in, and set up in its own software."; std::vector<Listed> List; Input8->EnumDevices(DI8DEVCLASS_GAMECTRL, OnDevice, &List, DIEDFL_ATTACHEDONLY); Devices.reserve(List.size());
			for (const Listed& L : List) { if (GET_DIDEVICE_TYPE(L.Type) == DI8DEVTYPE_GAMEPAD || IsSonyPad(LOWORD(L.Kind.Data1), HIWORD(L.Kind.Data1))) continue; Device D; if (Take(L, D)) Devices.push_back(D); } // game pads are read by Unreal and by Force/PadLoop
			for (int Pass = 0; Pass < 2 && Main < 0; Pass++) for (size_t I = 0; I < Devices.size() && Main < 0; I++) if (Devices[I].Push && (Pass || Devices[I].Now.bWheel)) Main = int(I);
			if (Main >= 0) Trouble.clear();
		}

		static bool Read(Device& D)
		{
			if (!D.Dev) return false;
			D.Dev->Poll(); DIJOYSTATE2 J; HRESULT R = D.Dev->GetDeviceState(sizeof J, &J); if (Says(R, DIERR_INPUTLOST) || Says(R, DIERR_NOTACQUIRED)) { D.Dev->Acquire(); R = D.Dev->GetDeviceState(sizeof J, &J); } if (FAILED(R)) return false;
			const LONG A[8] = {J.lX, J.lY, J.lZ, J.lRx, J.lRy, J.lRz, J.rglSlider[0], J.rglSlider[1]}; for (size_t I = 0; I < 8; I++) D.Now.Axes[I] = float(double(A[I]) / 32767); for (size_t I = 0; I < 128; I++) D.Now.Buttons[I] = (J.rgbButtons[I] & 128) != 0;
			const DWORD H = J.rgdwPOV[0]; D.Now.Hat = {0, 0}; if (LOWORD(H) != 0xFFFF) { const double T = double(H) / 100 * Pi / 180; D.Now.Hat = {int(std::lround(std::sin(T) * 1.2)), -int(std::lround(std::cos(T) * 1.2))}; } return true;
		}

		void Run()
		{
			SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL); const HINSTANCE Me = GetModuleHandleW(nullptr); WNDCLASSW K = {}; K.lpfnWndProc = DefWindowProcW; K.hInstance = Me; K.lpszClassName = L"ForARideWheel"; RegisterClassW(&K); Window = CreateWindowW(K.lpszClassName, L"", WS_OVERLAPPEDWINDOW, 0, 0, 10, 10, nullptr, nullptr, Me, nullptr); // never shown: Windows hands a wheel only to a window
			if (FAILED(DirectInput8Create(Me, DIRECTINPUT_VERSION, IID_IDirectInput8W, reinterpret_cast<void**>(&Input8), nullptr))) { const std::lock_guard<std::mutex> G(Lock); Told.Trouble = "Windows game controllers are not available."; if (Window) DestroyWindow(Window); return; }
			HANDLE Timer = CreateWaitableTimerExW(nullptr, nullptr, 0x00000002 /* a precise one, Windows 10 and later */, TIMER_ALL_ACCESS); if (!Timer) Timer = CreateWaitableTimerExW(nullptr, nullptr, 0, TIMER_ALL_ACCESS);
			WheelPlayer Play; WheelGuard Guard; Guard.Shortest = .006; RimTrack Track; double Last = Clock(), Again = 0, Told_ = 0, Slow = 0, Flip = 1, Sent = 0, Took = 0, Bad = 0; int Loops = 0; std::string Is; bool bWas = false; Find(); std::vector<Beat> Mine; RimWants O; WheelTaste T; std::optional<Bind> By; bool bGo = false;
			while (!bStop)
			{
				LARGE_INTEGER Due; Due.QuadPart = -9000; if (Timer && SetWaitableTimer(Timer, &Due, 0, nullptr, nullptr, FALSE)) WaitForSingleObject(Timer, 20); else Sleep(1); // .9 ms, and the work takes the rest
				MSG M; while (PeekMessageW(&M, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&M);
				const double Now = Clock(), Gap = Now - Last, Dt = std::min(.02, Gap); Last = Now; Loops++;
				if (bLook.exchange(false) || (Main < 0 && Now > Again)) { Find(); Again = Clock() + 3; Is.clear(); Last = Clock(); continue; }
				Device* W = Main >= 0 ? &Devices[size_t(Main)] : nullptr; bool bHere = W && Read(*W); if (W && !bHere) { if (!(Bad > 0)) Bad = Now; if (Now - Bad > 1.5) { Find(); Again = Clock() + 1; Is.clear(); Bad = 0; continue; } } else Bad = 0; // it may stumble for a moment before it counts as gone
				if (Now - Slow > .004) { Slow = Now; for (size_t I = 0; I < Devices.size(); I++) if (int(I) != Main) Read(Devices[I]); }
				bool bHeard = false; { const std::lock_guard<std::mutex> G(Lock); if (bNew) { bNew = false; bHeard = true; Mine.swap(Beats); Beats.clear(); O = Wants; T = Taste; By = Steering; bGo = bOn; } Seen.resize(Devices.size()); for (size_t I = 0; I < Devices.size(); I++) Seen[I] = Devices[I].Now; if (W && Is != W->Now.Id) { Is = W->Now.Id; Play.Fresh(); Track = RimTrack(); if (KnownId == Is) { Guard.Trust(KnownLag); Flip = bKnownTurned ? -1 : 1; Play.Hand.Lag = KnownLag; } else { Guard.Fresh(); Flip = 1; } } }
				if (bHeard && bGo) Play.Hear(Mine.data(), Mine.size(), O, T, Now);
				Mine.clear(); if (bCheck.exchange(false)) Guard.Fresh();
				if (W && bHere)
				{
					const int Axis = By && By->bAxis && By->Id == W->Now.Id ? By->I : 0; const double Way = By && By->Id == W->Now.Id && By->Full < 0 ? -1 : 1, Angle = double(W->Now.Axes[size_t(Axis)]) * Way * T.Span / 2; if (Angle != Track.Angle) Track.See(Angle, Now); else Track.Rest(Now, Dt);
					double Part = 0; const double Most = std::max(.5, T.Most); if (!bGo || Play.Silent(Now)) { if (bWas) Play.Calm(); bWas = false; }
					else
					{
						bWas = true; double Pulse = 0; const bool bWasLeft = Guard.Left > 0; if (Guard.Update(Dt, Track.Speed, Most, [&] { Flip = -Flip; }, Gap, Sent, Track.Angle, T.Span / 2, Pulse)) { Part = Pulse; Play.Calm(); }
						else { if (bWasLeft) { Play.Hand.Lag = Guard.Lag; if (!Guard.bSure) Play.Hand.Trust = .6; } Part = Play.Update(Dt, Now, Track.Angle, Track.Speed) / Most; } // not certain which way it pushes: strength comes in slowly, so there is time to feel it
						if (bWasLeft && !Guard.Left && Guard.bSure) { const std::lock_guard<std::mutex> G(Lock); KnownId = Is; bKnownTurned = Flip < 0; KnownLag = Guard.Lag; }
					}
					Sent = Part; const double From = Clock(); if (!Send(*W, Part * Flip) && !(Bad > 0)) Bad = Now;
					Took += ((Clock() - From) * 1000 - Took) * .02;
				}
				if (Now - Told_ > .1) { const std::lock_guard<std::mutex> G(Lock); Told.bWheel = W != nullptr; Told.Id = W ? W->Now.Id : ""; Told.Name = W ? W->Now.Name : ""; Told.Trouble = Trouble; Told.bChecking = bWas && Guard.Left > 0; Told.bSure = Guard.bSure; Told.bTurned = Flip < 0; Told.Lag = Guard.Lag; Told.Nm = Sent * T.Most; Told.Clipped = Play.Hand.Clipped; Told.Rate = Loops / (Now - Told_); Told.Took = Took; Told_ = Now; Loops = 0; }
			}
			if (Main >= 0) Send(Devices[size_t(Main)], 0);
			DropAll(); Input8->Release(); Input8 = nullptr; if (Timer) CloseHandle(Timer); if (Window) DestroyWindow(Window);
		}
	};

	WheelLoop::WheelLoop() : In(std::make_unique<Inside>()) {}
	WheelLoop::~WheelLoop() { Stop(); }
	void WheelLoop::Start() { if (In->Thread.joinable()) return; In->bStop = false; In->Thread = std::thread([this] { In->Run(); }); }
	void WheelLoop::Stop() { In->bStop = true; if (In->Thread.joinable()) In->Thread.join(); }
	void WheelLoop::Known(const std::string& Id, bool bTurned, double Lag) { const std::lock_guard<std::mutex> G(In->Lock); In->KnownId = Id; In->bKnownTurned = bTurned; In->KnownLag = Clamp(Lag, .004, .15); }
	void WheelLoop::Check() { In->bCheck = true; } void WheelLoop::Look() { In->bLook = true; }
	std::vector<GamePart> WheelLoop::Parts() const { const std::lock_guard<std::mutex> G(In->Lock); return In->Seen; }
	WheelNews WheelLoop::News() const { const std::lock_guard<std::mutex> G(In->Lock); return In->Told; }
	void WheelLoop::Hear(const std::vector<Beat>& Beats, const RimWants& Wants, const WheelTaste& Taste, bool bOn, const std::optional<Bind>& Steering) { const std::lock_guard<std::mutex> G(In->Lock); if (In->Beats.size() < 200) In->Beats.insert(In->Beats.end(), Beats.begin(), Beats.end()); In->Wants = Wants; In->Taste = Taste; In->bOn = bOn; In->Steering = Steering; In->bNew = true; }
}
#ifdef RIDE_IN_UNREAL
#include "Windows/HideWindowsPlatformTypes.h"
#endif
#else
namespace Ride
{
	struct WheelLoop::Inside {}; WheelLoop::WheelLoop() : In(std::make_unique<Inside>()) {} WheelLoop::~WheelLoop() = default; void WheelLoop::Start() {} void WheelLoop::Stop() {} void WheelLoop::Known(const std::string&, bool, double) {} void WheelLoop::Check() {} void WheelLoop::Look() {}
	std::vector<GamePart> WheelLoop::Parts() const { return {}; } WheelNews WheelLoop::News() const { return {}; } void WheelLoop::Hear(const std::vector<Beat>&, const RimWants&, const WheelTaste&, bool, const std::optional<Bind>&) {}
}
#endif
