#include "Force/CardHealth.h"
#if defined(_WIN32)
#if __has_include("Windows/AllowWindowsPlatformTypes.h") && defined(PLATFORM_WINDOWS)
#include "Windows/AllowWindowsPlatformTypes.h"
#define RIDE_IN_UNREAL 1
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <type_traits>

namespace Ride
{
	// nvml.h, as far as it is needed. Every call says 0 when it went well.
	using CardHandle = void*; struct CardLibrary
	{
		int (*Number)(CardHandle, int, unsigned*) = nullptr; int (*Most)(CardHandle, int, unsigned*) = nullptr; int (*Heat)(CardHandle, int, unsigned*) = nullptr; int (*Power)(CardHandle, unsigned*) = nullptr; int (*Why)(CardHandle, unsigned long long*) = nullptr; CardHandle Card = nullptr;
		CardLibrary()
		{
			const HMODULE L = LoadLibraryExW(L"nvml.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32); if (!L) return; const auto Get = [L](auto& F, const char* Name) { F = reinterpret_cast<std::remove_reference_t<decltype(F)>>(reinterpret_cast<void*>(GetProcAddress(L, Name))); return F != nullptr; };
			int (*Begin)() = nullptr; int (*Of)(unsigned, CardHandle*) = nullptr; if (!Get(Begin, "nvmlInit_v2") || !Get(Of, "nvmlDeviceGetHandleByIndex_v2") || Begin() != 0 || Of(0, &Card) != 0) { Card = nullptr; return; }
			Get(Number, "nvmlDeviceGetClockInfo"); Get(Most, "nvmlDeviceGetMaxClockInfo"); Get(Heat, "nvmlDeviceGetTemperature"); Get(Power, "nvmlDeviceGetPowerUsage"); Get(Why, "nvmlDeviceGetCurrentClocksThrottleReasons");
		}
	};
	bool CardHealth(CardState& Is)
	{
		static const CardLibrary L; if (!L.Card) return false; unsigned V = 0; if (!L.Number || L.Number(L.Card, 0, &V) != 0) return false; Is.Clock = V; if (L.Most && L.Most(L.Card, 0, &V) == 0) Is.MostClock = V; if (L.Heat && L.Heat(L.Card, 0, &V) == 0) Is.Heat = V; if (L.Power && L.Power(L.Card, &V) == 0) Is.Watts = V / 1000.; // it says milliwatts
		if (unsigned long long Bits = 0; L.Why && L.Why(L.Card, &Bits) == 0) { Is.bHot = (Bits & (0x20 | 0x40)) != 0; Is.bPower = (Bits & (0x04 | 0x80)) != 0 || ((Bits & 0x08) != 0 && !Is.bHot); } return true;
	}
}
#ifdef RIDE_IN_UNREAL
#include "Windows/HideWindowsPlatformTypes.h"
#endif
#else
namespace Ride { bool CardHealth(CardState&) { return false; } }
#endif
