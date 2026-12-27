#include "DoorSwing.h"
#include "Settings.h"

Settings g_settings;

SKSE_PLUGIN_LOAD(const SKSE::LoadInterface* a_skse)
{
	SKSE::Init(a_skse);  // sekaligus menyiapkan log
	g_settings.Load();
	SKSE::log::info("Runtime {}, enabled={}, npc={}, loadDoors={}", REL::Module::get().version().string(),
		g_settings.enabled, g_settings.affectNPCs, g_settings.affectLoadDoors);

	if (g_settings.enabled) {
		DoorSwing::Install();
		DoorSwing::RegisterSaving();
	}
	return true;
}
