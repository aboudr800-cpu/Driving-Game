#include "Force/CardMemory.h"
#if defined(_WIN32)
// In Unreal its own types step aside for all of this file.
#if __has_include("Windows/AllowWindowsPlatformTypes.h") && defined(PLATFORM_WINDOWS)
#include "Windows/AllowWindowsPlatformTypes.h"
#define RIDE_IN_UNREAL 1
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <dxgi1_4.h>
#include <cwchar>

namespace Ride
{
	bool CardMemory(const wchar_t* Card, double& Used, double& Budget)
	{
		static IDXGIAdapter3* Found = nullptr; static bool bLooked = false;
		if (!bLooked)
		{
			bLooked = true; IDXGIFactory1* All = nullptr; if (FAILED(CreateDXGIFactory1(__uuidof(IDXGIFactory1), reinterpret_cast<void**>(&All)))) return false; IDXGIAdapter1* One = nullptr;
			for (UINT K = 0; !Found && All->EnumAdapters1(K, &One) != DXGI_ERROR_NOT_FOUND; K++) { DXGI_ADAPTER_DESC1 D; if (SUCCEEDED(One->GetDesc1(&D)) && std::wcscmp(D.Description, Card) == 0) One->QueryInterface(__uuidof(IDXGIAdapter3), reinterpret_cast<void**>(&Found)); One->Release(); }
			All->Release();
		}
		DXGI_QUERY_VIDEO_MEMORY_INFO I; if (!Found || FAILED(Found->QueryVideoMemoryInfo(0, DXGI_MEMORY_SEGMENT_GROUP_LOCAL, &I))) return false; constexpr double Gb = 1024. * 1024. * 1024.; Used = double(I.CurrentUsage) / Gb; Budget = double(I.Budget) / Gb; return true;
	}
}
#ifdef RIDE_IN_UNREAL
#include "Windows/HideWindowsPlatformTypes.h"
#endif
#else
namespace Ride { bool CardMemory(const wchar_t*, double&, double&) { return false; } }
#endif
