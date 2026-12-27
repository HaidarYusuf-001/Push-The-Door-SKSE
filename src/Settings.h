#pragma once

// Dideklarasikan manual: meng-include <Windows.h> bisa bentrok dengan CommonLibSSE.
extern "C" __declspec(dllimport) unsigned int __stdcall GetPrivateProfileIntW(
	const wchar_t* a_section, const wchar_t* a_key, int a_default, const wchar_t* a_file);

// Semua nilai punya default, jadi mod tetap jalan walau file INI tidak ada.
struct Settings
{
	bool enabled{ true };
	bool affectNPCs{ true };
	bool affectLoadDoors{ false };

	void Load()
	{
		constexpr auto path = L".\\Data\\SKSE\\Plugins\\AdaptiveDoors.ini";
		const auto read = [&](const wchar_t* a_key, bool a_default) {
			return GetPrivateProfileIntW(L"General", a_key, a_default ? 1 : 0, path) != 0;
		};
		enabled = read(L"bEnabled", enabled);
		affectNPCs = read(L"bAffectNPCs", affectNPCs);
		affectLoadDoors = read(L"bAffectLoadDoors", affectLoadDoors);
	}
};
