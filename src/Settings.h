#pragma once

#include <algorithm>

// Declared manually: including <Windows.h> can clash with CommonLibSSE.
extern "C" __declspec(dllimport) unsigned int __stdcall GetPrivateProfileIntW(
	const wchar_t* a_section, const wchar_t* a_key, int a_default, const wchar_t* a_file);

// Every value has a default, so the mod works even without the INI file.
struct Settings
{
	// door direction
	bool enabled{ true };
	bool affectNPCs{ true };
	bool affectLoadDoors{ false };
	// automatic opening (optional, off by default)
	bool autoOpen{ false };
	bool autoOpenNPCs{ true };
	bool autoOpenWhileSneaking{ false };
	float autoOpenDistance{ 200.0f };
	// free NPCs that keep walking into an open door
	bool unstuckNPCs{ true };

	void Load()
	{
		constexpr auto path = L".\\Data\\SKSE\\Plugins\\PushTheDoor.ini";
		const auto read = [&](const wchar_t* a_section, const wchar_t* a_key, int a_default) {
			return static_cast<int>(GetPrivateProfileIntW(a_section, a_key, a_default, path));
		};
		const auto flag = [&](const wchar_t* a_section, const wchar_t* a_key, bool a_default) {
			return read(a_section, a_key, a_default ? 1 : 0) != 0;
		};
		enabled = flag(L"General", L"bEnabled", enabled);
		affectNPCs = flag(L"General", L"bAffectNPCs", affectNPCs);
		affectLoadDoors = flag(L"General", L"bAffectLoadDoors", affectLoadDoors);
		autoOpen = flag(L"AutoOpen", L"bAutoOpen", autoOpen);
		autoOpenNPCs = flag(L"AutoOpen", L"bAutoOpenNPCs", autoOpenNPCs);
		autoOpenWhileSneaking = flag(L"AutoOpen", L"bAutoOpenWhileSneaking", autoOpenWhileSneaking);
		const int distance = read(L"AutoOpen", L"iAutoOpenDistance", static_cast<int>(autoOpenDistance));
		autoOpenDistance = static_cast<float>(std::clamp(distance, 100, 400));
		unstuckNPCs = flag(L"Unstuck", L"bUnstuckNPCs", unstuckNPCs);
	}
};
