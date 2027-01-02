#pragma once

#include <algorithm>
#include <string>

// Declared manually: including <Windows.h> can clash with CommonLibSSE.
extern "C" __declspec(dllimport) unsigned int __stdcall GetPrivateProfileIntW(
	const wchar_t* a_section, const wchar_t* a_key, int a_default, const wchar_t* a_file);

extern "C" __declspec(dllimport) unsigned long __stdcall GetPrivateProfileStringA(
	const char* a_section, const char* a_key, const char* a_default, char* a_out, unsigned long a_size, const char* a_file);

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
	// pull instead of pushing into something, and let the pulled door pass through actors
	bool preventBlockedPush{ true };
	bool noCollisionWhilePulling{ true };
	int maxGroundRise{ 20 };

	// doors that keep their vanilla direction (cabinets, wardrobes, ...)
	std::string excludeKeywords{ "cabinet,cupboard,wardrobe,armoire,dresser,hutch,showcase,display case" };
	std::string includeKeywords;
	std::string excludeForms;
	int minDoorHeight{ 96 };
	bool requireNavmeshLink{ false };
	bool logDoors{ false };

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
		preventBlockedPush = flag(L"Obstacles", L"bPreventBlockedPush", preventBlockedPush);
		noCollisionWhilePulling = flag(L"Obstacles", L"bNoCollisionWhilePulling", noCollisionWhilePulling);
		maxGroundRise = std::clamp(read(L"Obstacles", L"iMaxGroundRise", maxGroundRise), 4, 80);

		// Read as bytes, so a UTF-8 INI matches the game's UTF-8 names.
		const auto text = [](const char* a_key, std::string& a_value) {
			char buffer[4096]{};
			GetPrivateProfileStringA("Exclusions", a_key, a_value.c_str(), buffer, sizeof(buffer),
				".\\Data\\SKSE\\Plugins\\PushTheDoor.ini");
			a_value = buffer;
		};
		text("sExcludeKeywords", excludeKeywords);
		text("sIncludeKeywords", includeKeywords);
		text("sExcludeForms", excludeForms);
		minDoorHeight = std::clamp(read(L"Exclusions", L"iMinDoorHeight", minDoorHeight), 0, 1000);
		requireNavmeshLink = flag(L"Exclusions", L"bRequireNavmeshLink", requireNavmeshLink);
		logDoors = flag(L"Exclusions", L"bLogDoors", logDoors);
	}
};
